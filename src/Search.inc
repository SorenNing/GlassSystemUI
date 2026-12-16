#include "SearchSurface.inc"
static char queuedDock, previousDock;
static BOOL keepTop(UIViewController *vc){
    if(!GSOn(@"Search") || !GSOn(@"Floating") || !vc || !vc.viewIfLoaded.window || vc.traitCollection.userInterfaceIdiom!=UIUserInterfaceIdiomPhone)return YES;
    if([@[@"com.apple.springboard",@"com.apple.AppStore",@"com.apple.mobileslideshow",@"com.apple.mobilesafari"] containsObject:bundle] || [bundle.lowercaseString containsString:@"spotlight"])return YES;
    for(UITabBarItem *item in vc.tabBarController.tabBar.items){
        NSString *name=[NSString stringWithFormat:@"%@ %@ %@ %@",item.title,item.accessibilityLabel,item.accessibilityIdentifier,item.image];
        for(NSString *term in @[@"搜索",@"搜尋",@"search",@"magnifyingglass",@"検索",@"suche",@"buscar",@"recherche"])if([name localizedCaseInsensitiveContainsString:term])return YES;
        if(!item.title.length && !item.accessibilityLabel.length && ![bundle isEqual:@"com.apple.DocumentsApp"])return YES;
    }
    return NO;
}
// Native UISearchBar stays in its UIKit hierarchy, even during presentation.
// This guide supplies a bottom rect and redirects only taps inside that rect.
static char gsDockLink;
@class GSUDockGuide;
@interface GSUDockLink : NSObject
@property(nonatomic,weak) GSUDockGuide *guide;
@end
@implementation GSUDockLink
@end
@interface GSUDockGuide : UIView
@property(nonatomic,weak) UINavigationController *navigation;
@property(nonatomic,weak) UIViewController *owner;
@property(nonatomic,weak) UINavigationItem *item;
@property(nonatomic,weak) UISearchController *controller;
@property(nonatomic,weak) UISearchBar *bar;
@property(nonatomic,strong) NSLayoutConstraint *rest;
@property(nonatomic,strong) NSArray<NSLayoutConstraint *> *rules;
@property(nonatomic,strong) NSHashTable<UIView *> *unclipped;
@property(nonatomic) BOOL adjusting,applied,wasCollapsing,stopped,scheduled,reserved;
@property(nonatomic) CGAffineTransform original,last;
@property(nonatomic) CGFloat originalInset;
- (void)place;
- (void)stop;
- (void)refresh;
- (void)attach:(UIView *)root;
@end
static BOOL gsNear(CGFloat a, CGFloat b){return fabs(a-b)<.2;}
@implementation GSUDockGuide
- (void)restorePosition {
    UISearchBar *bar=self.bar;
    if(self.applied && bar && CGAffineTransformEqualToTransform(bar.transform,self.last))bar.transform=self.original;
    if(bar && objc_getAssociatedObject(bar.searchTextField,&gsDockSource)){
        objc_setAssociatedObject(bar.searchTextField,&gsDockSource,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [bar.searchTextField setNeedsLayout];
    }
    self.applied=NO;
    for(UIView *v in self.unclipped)if(!v.clipsToBounds)v.clipsToBounds=YES;
    [self.unclipped removeAllObjects];
    if(self.reserved){
        self.reserved=NO;
        UIViewController *owner=self.owner;
        UIEdgeInsets inset=owner.additionalSafeAreaInsets;
        if(owner && gsNear(inset.bottom,self.originalInset+68)){
            inset.bottom=self.originalInset;owner.additionalSafeAreaInsets=inset;
        }
    }
}
- (void)stop {
    if(self.stopped)return;
    self.stopped=YES;
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [self restorePosition];
    UISearchBar *b=self.bar;
    if(b){
        objc_setAssociatedObject(b,&gsDockLink,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(b.searchTextField,&gsDockSource,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [b.searchTextField setNeedsLayout];
    }
    if(self.item && self.item.searchController==self.controller && self.wasCollapsing)self.item.hidesSearchBarWhenScrolling=YES;
    [NSLayoutConstraint deactivateConstraints:self.rules];self.rules=nil;
    [self removeFromSuperview];
}
- (void)attach:(UIView *)root {
    if(!root.window || self.stopped || self.superview==root || [root isKindOfClass:UIScrollView.class])return;
    [NSLayoutConstraint deactivateConstraints:self.rules];
    [self removeFromSuperview];
    self.translatesAutoresizingMaskIntoConstraints=NO;
    [root addSubview:self];
    UILayoutGuide *safe=root.safeAreaLayoutGuide;
    self.rest=[self.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-8];self.rest.priority=749;
    NSLayoutConstraint *keyboard=[self.bottomAnchor constraintLessThanOrEqualToAnchor:root.keyboardLayoutGuide.topAnchor constant:-8];
    keyboard.priority=999;
    self.rules=@[[self.centerXAnchor constraintEqualToAnchor:safe.centerXAnchor],
        [self.widthAnchor constraintEqualToAnchor:safe.widthAnchor constant:-32],
        [self.heightAnchor constraintEqualToConstant:52],self.rest,keyboard,
        [self.topAnchor constraintGreaterThanOrEqualToAnchor:safe.topAnchor constant:4]];
    [NSLayoutConstraint activateConstraints:self.rules];
    [root setNeedsLayout];
}
- (void)refresh {
    if(self.stopped || self.scheduled)return;
    self.scheduled=YES;
    __weak GSUDockGuide *weakSelf=self;
    dispatch_async(dispatch_get_main_queue(),^{GSUDockGuide *g=weakSelf;g.scheduled=NO;[g place];});
}
- (void)editing:(NSNotification *)note {
    (void)note;
    [self refresh];
    __weak GSUDockGuide *weakSelf=self;
    id<UIViewControllerTransitionCoordinator> tx=self.controller.transitionCoordinator;
    if(tx)[tx animateAlongsideTransition:nil completion:^(__unused id<UIViewControllerTransitionCoordinatorContext> c){[weakSelf refresh];}];
}
- (void)keyboard:(NSNotification *)note {
    if(self.stopped || !self.window)return;
    NSTimeInterval duration=[note.userInfo[UIKeyboardAnimationDurationUserInfoKey] doubleValue];
    UIViewAnimationOptions curve=(UIViewAnimationOptions)([note.userInfo[UIKeyboardAnimationCurveUserInfoKey] unsignedIntegerValue]<<16);
    [UIView animateWithDuration:MIN(.45,duration) delay:0 options:curve|UIViewAnimationOptionBeginFromCurrentState animations:^{
        [self.superview layoutIfNeeded];[self place];
    } completion:^(__unused BOOL ok){[self refresh];}];
}
- (void)layoutSubviews {[super layoutSubviews];[self place];}
- (void)setCenter:(CGPoint)p {
    CGPoint old=self.center;[super setCenter:p];
    if(!CGPointEqualToPoint(p,old) && self.window && !self.adjusting)[self refresh];
}
- (UIView *)hitTest:(CGPoint)p withEvent:(UIEvent *)event {
    UISearchBar *b=self.bar;
    if(self.stopped || !self.applied || self.hidden || self.alpha<.01 || ![self pointInside:p withEvent:event] || !b.window || b.window!=self.window || b.hidden || !b.userInteractionEnabled)return nil;
    CGPoint local=[self convertPoint:p toView:b];
    UIView *hit=[b hitTest:local withEvent:event];
    if(hit && hit!=b)return hit;
    CGRect field=[b.searchTextField convertRect:b.searchTextField.bounds toView:self];
    return CGRectContainsPoint(CGRectInset(field,0,-10),p)?b.searchTextField:nil;
}
- (void)place {
    if(self.stopped || self.adjusting)return;
    UISearchBar *b=self.bar;UIView *parent=b.superview;
    UINavigationController *nav=self.navigation;UIView *root=nav.viewIfLoaded;
    UISearchController *sc=self.controller;
    if(!b || !parent || !root.window || b.window!=root.window || nav.topViewController!=self.owner || !sc || self.item.searchController!=sc || b.showsScopeBar){[self restorePosition];return;}
    if(sc.active && sc.viewIfLoaded.window==root.window && sc.viewIfLoaded.bounds.size.height>400 && ![sc.viewIfLoaded isKindOfClass:UIScrollView.class] && [b isDescendantOfView:sc.viewIfLoaded])root=sc.viewIfLoaded;
    if(root!=self.superview){[self attach:root];[self refresh];return;}
    if(!self.window || self.bounds.size.width<120 || self.bounds.size.height<44 || b.hidden || b.alpha<.02 || b.searchTextField.bounds.size.height<20){[self restorePosition];return;}
    self.adjusting=YES;
    UITabBar *tab=self.owner.tabBarController.tabBar;
    CGFloat safe=CGRectGetMaxY(root.safeAreaLayoutGuide.layoutFrame),bottom=safe-8;
    if(tab.window==root.window && !tab.hidden && tab.alpha>.05 && tab.bounds.size.height>1){
        CGFloat top=CGRectGetMinY([tab convertRect:tab.bounds toView:root]);
        if(top>root.bounds.size.height*.45 && top<root.bounds.size.height){
            top=MIN(top,CGRectGetMaxY(root.bounds)-root.window.safeAreaInsets.bottom-64);
            bottom=MIN(bottom,top-10);
        }
    }
    if(!gsNear(self.rest.constant,bottom-safe))self.rest.constant=bottom-safe;
    CGRect rect=[self convertRect:self.bounds toView:self.window];
    if(rect.origin.y<self.window.safeAreaInsets.top+4 || CGRectGetMaxY(rect)>self.window.bounds.size.height+1){[self restorePosition];self.adjusting=NO;return;}
    CGAffineTransform t=b.transform;
    if(!self.applied || !CGAffineTransformEqualToTransform(t,self.last))self.original=t;
    if(!gsNear(t.a,1) || !gsNear(t.d,1) || fabs(t.b)+fabs(t.c)>.01){[self restorePosition];self.adjusting=NO;return;}
    // Recalculate from the current presentation hierarchy, not the previous offset.
    CGPoint current=[b.searchTextField convertPoint:CGPointMake(CGRectGetMidX(b.searchTextField.bounds),CGRectGetMidY(b.searchTextField.bounds)) toView:parent];
    CGPoint target=[self convertPoint:CGPointMake(CGRectGetMidX(self.bounds),CGRectGetMidY(self.bounds)) toView:parent];
    CGFloat dy=target.y-current.y;
    if(!isfinite(dy) || fabs(t.ty+dy)>self.window.bounds.size.height*1.2){[self restorePosition];self.adjusting=NO;return;}
    for(UIView *s in self.unclipped.allObjects)if(s!=b && ![b isDescendantOfView:s]){s.clipsToBounds=YES;[self.unclipped removeObject:s];}
    for(UIView *v=b;v && v!=root && v!=self.window;v=v.superview){
        if([v isKindOfClass:UIScrollView.class] || v.layer.mask){[self restorePosition];self.adjusting=NO;return;}
        if(v.clipsToBounds && v.bounds.size.height<root.bounds.size.height*.6){[self.unclipped addObject:v];v.clipsToBounds=NO;}
    }
    if(fabs(dy)>.25){t.ty+=dy;b.transform=t;}
    self.last=b.transform;self.applied=YES;
    UIViewController *owner=self.owner;
    if(owner && !self.reserved){
        UIEdgeInsets inset=owner.additionalSafeAreaInsets;
        self.originalInset=inset.bottom;self.reserved=YES;
        inset.bottom+=68;owner.additionalSafeAreaInsets=inset;
    }
    if(!objc_getAssociatedObject(b.searchTextField,&gsDockSource)){
        objc_setAssociatedObject(b.searchTextField,&gsDockSource,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [b.searchTextField setNeedsLayout];
    }
    self.adjusting=NO;
}
@end
static void updateDockGS(UINavigationController *nav){
    UIViewController *vc=nav.topViewController;
    UINavigationItem *item=nav.navigationBar.topItem ?: vc.navigationItem;
    if(!item.searchController && vc.navigationItem.searchController)item=vc.navigationItem;
    UISearchController *sc=item.searchController;
    GSUDockGuide *g=objc_getAssociatedObject(nav,&previousDock);
    BOOL valid=sc && vc && nav.viewIfLoaded.window && nav.viewIfLoaded.bounds.size.height>400 && !keepTop(vc) && !shareBranch(nav.navigationBar);
    if(g && (!valid || g.owner!=vc || g.item!=item || g.controller!=sc)){
        [g stop];objc_setAssociatedObject(nav,&previousDock,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);g=nil;
    }
    if(!valid)return;
    if(g){[g place];return;}
    UISearchBar *b=sc.searchBar;
    if(!b.window || b.window!=nav.view.window || sc.active || b.showsScopeBar || b.scopeButtonTitles.count>1 || ![b isDescendantOfView:nav.navigationBar] || b.bounds.size.width<nav.view.bounds.size.width*.6 || b.hidden)return;
    g=[GSUDockGuide new];g.owner=vc;g.navigation=nav;g.item=item;g.bar=b;g.controller=sc;
    g.unclipped=[NSHashTable weakObjectsHashTable];g.accessibilityElementsHidden=YES;
    objc_setAssociatedObject(nav,&previousDock,g,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    GSUDockLink *link=[GSUDockLink new];link.guide=g;objc_setAssociatedObject(b,&gsDockLink,link,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    g.wasCollapsing=item.hidesSearchBarWhenScrolling;
    if(g.wasCollapsing)item.hidesSearchBarWhenScrolling=NO;
    [g attach:nav.view];
    NSNotificationCenter *center=NSNotificationCenter.defaultCenter;
    for(NSString *note in @[UITextFieldTextDidBeginEditingNotification,UITextFieldTextDidEndEditingNotification])
        [center addObserver:g selector:@selector(editing:) name:note object:b.searchTextField];
    for(NSString *note in @[UIKeyboardWillChangeFrameNotification,UIKeyboardDidChangeFrameNotification,UIKeyboardDidHideNotification])
        [center addObserver:g selector:@selector(keyboard:) name:note object:nil];
    [g refresh];
}
static void scheduleDockGS(UINavigationController *nav){
    if(!nav || objc_getAssociatedObject(nav,&queuedDock))return;
    objc_setAssociatedObject(nav,&queuedDock,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UINavigationController *weakNav=nav;
    void (^finish)(void)=^{
        UINavigationController *n=weakNav;if(!n)return;
        updateDockGS(n);
        objc_setAssociatedObject(n,&queuedDock,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    };
    dispatch_async(dispatch_get_main_queue(),^{
        id<UIViewControllerTransitionCoordinator> coordinator=weakNav.transitionCoordinator;
        if(coordinator && [coordinator animateAlongsideTransition:nil completion:^(__unused id<UIViewControllerTransitionCoordinatorContext> context){dispatch_async(dispatch_get_main_queue(),finish);}])return;
        finish();
    });
}
static void registerBarGS(UISearchBar *bar){
    GSUDockLink *link=objc_getAssociatedObject(bar,&gsDockLink);
    if(link.guide){[link.guide refresh];return;}
    if(!bar.window || !GSOn(@"Floating") || !GSOn(@"Search"))return;
    UINavigationBar *host=(UINavigationBar *)ancestorGS(bar,UINavigationBar.class);
    if(!host)return;
    for(UIResponder *r=host;r;r=r.nextResponder){
        if([r isKindOfClass:UINavigationController.class]){scheduleDockGS((UINavigationController *)r);break;}
    }
}
