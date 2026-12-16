// A layout-only host for the actual native bar. Never supplies material.
static char gsDockLink;
static BOOL gsNear(CGFloat a,CGFloat b){return fabs(a-b)<.01;}
// GS_DOCK_GEOMETRY_BEGIN
static CGFloat gsDockInsetBaseGS(CGFloat current,CGFloat base,CGFloat added){
    if(fabs(current-(base+added))<.01)return base;
    // Preserve additive app changes; a smaller absolute replacement relinquishes
    // our old reservation rather than manufacturing a negative bottom inset.
    return current>=added?current-added:current;
}
static BOOL gsDockTargetGS(CGRect root,CGRect safe,CGRect tab,CGRect keyboard,CGRect *target,CGFloat *reserve){
    safe=CGRectIntersection(root,safe);if(!gsSearchFiniteGS(safe))return NO;
    CGFloat left=CGRectGetMinX(safe)+16,right=CGRectGetMaxX(safe)-16;
    CGFloat boundary=CGRectGetMaxY(safe),gap=8;
    if(gsSearchFiniteGS(tab) && CGRectIntersectsRect(tab,root) && CGRectGetMinY(tab)>CGRectGetMidY(root)){
        boundary=MIN(boundary,CGRectGetMinY(tab));gap=10;
    }
    CGRect resting=CGRectMake(left,boundary-gap-52,right-left,52);
    CGRect overlap=CGRectIntersection(keyboard,root);
    if(gsSearchFiniteGS(overlap) && CGRectGetMaxX(overlap)>left && CGRectGetMinX(overlap)<right && CGRectGetMaxY(overlap)>CGRectGetMinY(resting) && CGRectGetMinY(overlap)<boundary){
        boundary=MIN(boundary,CGRectGetMinY(overlap));gap=8;
    }
    *target=CGRectMake(left,boundary-gap-52,right-left,52);*reserve=52+gap;
    return gsSearchFiniteGS(*target) && target->size.width>=160 && CGRectGetMinY(*target)>=CGRectGetMinY(safe)+4;
}
// GS_DOCK_GEOMETRY_END
@interface GSUDockHost : UIView
@property(nonatomic,weak) UINavigationController *navigation;
@property(nonatomic,weak) UIViewController *owner;
@property(nonatomic,weak) UINavigationItem *item;
@property(nonatomic,weak) UISearchController *controller;
@property(nonatomic,strong) UISearchBar *bar;
@property(nonatomic,strong) UIView *nativeParent;
@property(nonatomic) NSUInteger nativeIndex;
@property(nonatomic) CGRect nativeFrame;
@property(nonatomic) BOOL nativeMask,adjusting,stopped,scheduled,reserved,captured,rejected;
@property(nonatomic,strong) NSMutableArray<NSLayoutConstraint *> *nativeRules;
@property(nonatomic,weak) UITableView *table;
@property(nonatomic,strong) UIView *header;
@property(nonatomic,weak) UIViewController *insetOwner;
@property(nonatomic) CGFloat insetBase,insetAdded;
@property(nonatomic) CGRect keyboardFrame;
@property(nonatomic) BOOL keyboardKnown,keyboardAnimating;
- (void)refresh;
- (void)place;
- (void)stop;
@end
@interface GSUDockLink : NSObject
@property(nonatomic,weak) GSUDockHost *host;
@property(nonatomic,weak) UIViewController *owner;
@property(nonatomic,weak) UISearchController *controller;
@property(nonatomic) BOOL rejected,active;
@end
@implementation GSUDockLink
@end
static GSUDockHost *dockHostGS(UISearchBar *bar){
    GSUDockLink *link=objc_getAssociatedObject(bar,&gsDockLink);return link.host;
}
static UIView *gsDockViewGS(id item){
    if([item isKindOfClass:UILayoutGuide.class])return [(UILayoutGuide *)item owningView];
    return [item isKindOfClass:UIView.class]?item:nil;
}
static BOOL gsDockInsideGS(UIView *view,UISearchBar *bar){return view==bar || [view isDescendantOfView:bar];}
static BOOL gsDockConstraintValid(NSLayoutConstraint *c){
    UIView *a=gsDockViewGS(c.firstItem),*b=gsDockViewGS(c.secondItem);
    if(!a)return NO;if(!b)return c.secondItem==nil;
    for(UIView *v=a;v;v=v.superview)if(v==b || [b isDescendantOfView:v])return YES;
    return NO;
}
@implementation GSUDockHost
- (void)dealloc {[NSNotificationCenter.defaultCenter removeObserver:self];}
- (void)captureNativePlacement {
    UISearchBar *b=self.bar;UIView *parent=b.superview;
    if(self.captured || !parent || parent==self)return;
    self.captured=YES;self.nativeParent=parent;self.nativeIndex=[parent.subviews indexOfObjectIdenticalTo:b];
    self.nativeFrame=b.frame;self.nativeMask=b.translatesAutoresizingMaskIntoConstraints;
    for(UIView *v=b;v && ![v isKindOfClass:UIWindow.class];v=v.superview){
        for(NSLayoutConstraint *c in v.constraints){
            UIView *first=gsDockViewGS(c.firstItem),*second=gsDockViewGS(c.secondItem);
            // Leave bar-to-field/internal layout rules native. Only detach the
            // real bar's external placement and its own fixed-size rules.
            BOOL touches=first==b || second==b;
            BOOL internal=first && second && gsDockInsideGS(first,b) && gsDockInsideGS(second,b);
            if(c.active && touches && !internal){[self.nativeRules addObject:c];c.active=NO;}
        }
    }
    UITableView *table=(UITableView *)ancestorGS(b,UITableView.class);UIView *head=table.tableHeaderView;
    if(head && (head==b || ([b isDescendantOfView:head] && head.bounds.size.height<=b.bounds.size.height+24))){self.table=table;self.header=head;table.tableHeaderView=nil;}
}
- (UIView *)hostRoot {
    UIView *root=self.navigation.viewIfLoaded;UISearchController *sc=self.controller;
    if((sc.active || sc.isBeingPresented) && !sc.isBeingDismissed){
        UIView *presented=sc.presentationController.containerView;
        if(!presented.window)presented=sc.viewIfLoaded;
        if(presented.window && presented.window==root.window && presented.bounds.size.height>240 && ![presented isKindOfClass:UIScrollView.class] && ![presented isKindOfClass:UIWindow.class])root=presented;
    }
    return root;
}
- (void)releaseInset {
    UIViewController *vc=self.insetOwner;
    if(self.reserved && vc){
        UIEdgeInsets insets=vc.additionalSafeAreaInsets;CGFloat base=gsDockInsetBaseGS(insets.bottom,self.insetBase,self.insetAdded);
        if(!gsNear(insets.bottom,base)){insets.bottom=base;vc.additionalSafeAreaInsets=insets;}
    }
    self.reserved=NO;self.insetOwner=nil;self.insetAdded=0;
}
- (void)reserveInset:(CGFloat)extra {
    UIViewController *vc=self.controller.active?self.controller.searchResultsController:nil;
    if(!vc.viewIfLoaded.window || vc.viewIfLoaded.window!=self.window)vc=self.owner;
    if(self.insetOwner!=vc)[self releaseInset];
    if(!vc)return;
    UIEdgeInsets insets=vc.additionalSafeAreaInsets;
    CGFloat base=self.reserved?gsDockInsetBaseGS(insets.bottom,self.insetBase,self.insetAdded):insets.bottom;
    self.insetBase=base;self.insetAdded=extra;self.insetOwner=vc;self.reserved=YES;
    if(!gsNear(insets.bottom,base+extra)){insets.bottom=base+extra;vc.additionalSafeAreaInsets=insets;}
}
- (void)stop {
    if(self.stopped)return;self.stopped=YES;self.adjusting=YES;
    [NSNotificationCenter.defaultCenter removeObserver:self];[self releaseInset];UISearchBar *b=self.bar;
    GSUDockLink *link=objc_getAssociatedObject(b,&gsDockLink);
    if(link.host==self){
        if(self.rejected){link.host=nil;link.rejected=YES;link.owner=self.owner;link.controller=self.controller;link.active=self.controller.active;}
        else objc_setAssociatedObject(b,&gsDockLink,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    objc_setAssociatedObject(b.searchTextField,&gsDockSource,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if(b.superview==self){
        b.translatesAutoresizingMaskIntoConstraints=self.nativeMask;
        if(self.nativeParent){[self.nativeParent insertSubview:b atIndex:MIN(self.nativeIndex,self.nativeParent.subviews.count)];b.frame=self.nativeFrame;}
        else [b removeFromSuperview];
        if(self.header && self.table && !self.table.tableHeaderView)self.table.tableHeaderView=self.header;
    }
    // If UIKit reclaimed the bar elsewhere, never drag it back or activate
    // constraints from a stale parent. Native navigation/controller stay owners.
    if(b.superview==self.nativeParent)for(NSLayoutConstraint *c in self.nativeRules)if(gsDockConstraintValid(c))c.active=YES;
    [self removeFromSuperview];[self.navigation.viewIfLoaded setNeedsLayout];GSField(b.searchTextField);
    self.nativeRules=nil;self.nativeParent=nil;self.header=nil;self.bar=nil;self.adjusting=NO;
}
- (void)refresh {
    if(self.stopped || self.adjusting || self.scheduled)return;self.scheduled=YES;
    __weak GSUDockHost *weakSelf=self;
    dispatch_async(dispatch_get_main_queue(),^{GSUDockHost *g=weakSelf;g.scheduled=NO;[g place];});
}
- (void)editing:(NSNotification *)note {
    (void)note;[self refresh];__weak GSUDockHost *weakSelf=self;
    id<UIViewControllerTransitionCoordinator> tx=self.controller.transitionCoordinator;
    [tx animateAlongsideTransition:nil completion:^(__unused id<UIViewControllerTransitionCoordinatorContext> context){[weakSelf refresh];}];
}
- (void)keyboard:(NSNotification *)note {
    if(self.stopped || !self.window)return;
    NSValue *end=note.userInfo[UIKeyboardFrameEndUserInfoKey];
    if(end){self.keyboardFrame=end.CGRectValue;self.keyboardKnown=YES;}
    if([note.name isEqual:UIKeyboardDidHideNotification])self.keyboardKnown=NO;
    NSTimeInterval duration=MIN(.45,MAX(0,[note.userInfo[UIKeyboardAnimationDurationUserInfoKey] doubleValue]));
    UIViewAnimationOptions curve=(UIViewAnimationOptions)([note.userInfo[UIKeyboardAnimationCurveUserInfoKey] unsignedIntegerValue]<<16);
    [UIView animateWithDuration:duration delay:0 options:curve|UIViewAnimationOptionBeginFromCurrentState animations:^{[self place];} completion:^(__unused BOOL finished){[self refresh];}];
}
- (void)layoutSubviews {[super layoutSubviews];[self place];}
- (void)place {
    if(self.stopped || self.adjusting)return;
    UINavigationController *nav=self.navigation;UISearchBar *b=self.bar;
    UIView *root=[self hostRoot];
    if(!root.window || nav.topViewController!=self.owner || !GSOn(@"Search") || !GSOn(@"Floating"))return;
    if(self.item && self.item.searchController!=self.controller)return;
    if(b.showsScopeBar || b.scopeButtonTitles.count>1)return;
    self.adjusting=YES;
    // Use the window safe area, not the controller's extra bottom inset. The
    // latter is our content reservation and must never feed back into docking.
    UIWindow *w=root.window;
    CGRect safe=[w convertRect:UIEdgeInsetsInsetRect(w.bounds,w.safeAreaInsets) toView:root];
    safe=CGRectIntersection(safe,root.bounds);
    CGFloat uncovered=CGRectGetMaxY(safe);
    CGRect tabRect=CGRectZero;
    UITabBar *tab=self.owner.tabBarController.tabBar;
    if(tab.window==w && !tab.hidden && tab.alpha>.02){
        CGRect tr=[tab convertRect:tab.bounds toView:root];
        if(CGRectGetMinY(tr)>CGRectGetMidY(root.bounds) && CGRectIntersectsRect(tr,root.bounds)){
            tabRect=tr;uncovered=MIN(uncovered,CGRectGetMinY(tr));
        }
    }
    // The layout guide follows interactive keyboard movement; the notification
    // end frame supplies the same target before the system animation begins.
    CGRect kbRect=CGRectZero;
    CGRect kb=root.keyboardLayoutGuide.layoutFrame;
    if(kb.size.height>80 && CGRectIntersectsRect(kb,root.bounds))kbRect=kb;
    if(self.keyboardKnown){
        CGRect k=[w convertRect:self.keyboardFrame fromCoordinateSpace:w.screen.coordinateSpace];
        k=[root convertRect:k fromView:w];
        CGRect overlap=CGRectIntersection(k,root.bounds);
        if(!CGRectIsNull(overlap) && overlap.size.width>safe.size.width*.6 && overlap.size.height>80){
            if(!gsSearchFiniteGS(kbRect) || CGRectGetMinY(k)<CGRectGetMinY(kbRect))kbRect=k;
        }
    }
    CGRect target=CGRectZero;CGFloat reserve=60;
    if(!gsDockTargetGS(root.bounds,safe,tabRect,kbRect,&target,&reserve)){self.adjusting=NO;[self stop];return;}
    if(self.superview!=root){[self removeFromSuperview];[root addSubview:self];}
    if(b.superview!=self){
        [self captureNativePlacement];[b removeFromSuperview];[self addSubview:b];
        b.translatesAutoresizingMaskIntoConstraints=YES;
    }
    if(!CGRectEqualToRect(self.frame,target))self.frame=target;
    CGRect barRect=self.bounds;
    if(!CGRectEqualToRect(b.frame,barRect))b.frame=barRect;
    if(root.subviews.lastObject!=self)[root bringSubviewToFront:self];
    if(!objc_getAssociatedObject(b.searchTextField,&gsDockSource)){
        objc_setAssociatedObject(b.searchTextField,&gsDockSource,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [b.searchTextField setNeedsLayout];
    }
    // Reserve the real host footprint above the native toolbar. Never add the
    // keyboard's full height a second time to UIKit's own keyboard avoidance.
    CGFloat extra=MAX(reserve,MIN(78,uncovered-CGRectGetMinY(target)));
    [self reserveInset:extra];self.adjusting=NO;
}
@end
