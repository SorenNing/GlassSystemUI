// Stable navigation decoration: the glass surface is a sibling of UINavigationBar.
// UIKit-owned button views and their frames are never modified or reparented.
@interface GSUNavOverlay : UIView
@end
@implementation GSUNavOverlay
- (BOOL)pointInside:(CGPoint)p withEvent:(UIEvent *)e { return NO; }
@end
@interface GSUNavState : NSObject
@property(nonatomic,weak) UINavigationBar *bar;
@property(nonatomic,weak) UIView *parent;
@property(nonatomic,strong) GSUNavOverlay *overlay;
@property(nonatomic,strong) NSMutableArray<UIView *> *surfaces;
@end
@implementation GSUNavState
@end
static char navStateKey,navQueuedKey;
static void navInkGS(UIView *v, UIView *space, NSInteger depth, CGRect *ink, BOOL *text){
    if(!v || depth<=0 || v.hidden || v.alpha<.02)return;
    if([v isKindOfClass:UILabel.class]){
        NSString *s=[[(UILabel *)v text] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if(!s.length)return;
        if(![@[@"…",@"...",@"⋯",@"+",@"＋",@"×",@"‹",@"›"] containsObject:s])*text=YES;
        CGRect r=[v convertRect:v.bounds toView:space];
        if(!CGRectIsEmpty(r))*ink=CGRectUnion(*ink,r);
        return;
    }
    if([v isKindOfClass:UIImageView.class]){
        if([(UIImageView *)v image] && v.bounds.size.width<=52 && v.bounds.size.height<=52){
            CGRect r=[v convertRect:v.bounds toView:space];
            if(!CGRectIsEmpty(r))*ink=CGRectUnion(*ink,r);
            return;
        }
    }
    for(UIView *s in v.subviews)navInkGS(s,space,depth-1,ink,text);
}
static void navButtonsGS(UIView *v, Class button, NSInteger depth, NSMutableArray<UIView *> *out){
    if(!v || depth<=0 || v.hidden || v.alpha<.02 || [v isKindOfClass:GSUNavOverlay.class])return;
    if([v isKindOfClass:UISearchBar.class])return;
    if([v isKindOfClass:button]){[out addObject:v];return;}
    for(UIView *s in v.subviews)navButtonsGS(s,button,depth-1,out);
}
static void restoreNavGS(GSUNavState *state){
    if(!state)return;
    [state.surfaces makeObjectsPerformSelector:@selector(removeFromSuperview)];
    [state.surfaces removeAllObjects];
    [state.overlay removeFromSuperview];
    state.overlay=nil;
}
static BOOL shareBranch(UIView *v){
    for(UIResponder *r=v;r;r=r.nextResponder){
        if([r isKindOfClass:UIActivityViewController.class] || [r isKindOfClass:NSClassFromString(@"UIActivityContentViewController")])return YES;
        if([r isKindOfClass:UIWindow.class])break;
    }
    return NO;
}
static void renderNavGS(UINavigationBar *bar){
    GSUNavState *state=objc_getAssociatedObject(bar,&navStateKey);
    NSMutableArray<UIView *> *items=[NSMutableArray array];
    Class button=NSClassFromString(@"_UIButtonBarButton");
    if(!button || !bar.window || !GSOn(@"Navigation") || shareBranch(bar) || bar.hidden || bar.alpha<.02 || bar.bounds.size.height<28 || !bar.superview || [bar.superview isKindOfClass:UIStackView.class]){
        restoreNavGS(state);objc_setAssociatedObject(bar,&navStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);return;
    }
    navButtonsGS(bar,button,9,items);
    if(!items.count){restoreNavGS(state);objc_setAssociatedObject(bar,&navStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);return;}
    UIView *parent=bar.superview;
    if(!parent){return;}
    if(!state){
        state=[GSUNavState new];state.bar=bar;state.parent=parent;state.surfaces=[NSMutableArray array];
        objc_setAssociatedObject(bar,&navStateKey,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if(state.parent!=parent){restoreNavGS(state);state.parent=parent;}
    if(!state.overlay){
        state.overlay=[GSUNavOverlay new];state.overlay.userInteractionEnabled=NO;state.overlay.accessibilityElementsHidden=YES;
    }
    if(state.overlay.superview!=parent || [parent.subviews indexOfObjectIdenticalTo:state.overlay]>[parent.subviews indexOfObjectIdenticalTo:bar])
        [parent insertSubview:state.overlay belowSubview:bar];
    CGRect rect=[bar convertRect:bar.bounds toView:parent];
    if(!CGRectEqualToRect(state.overlay.frame,rect))state.overlay.frame=rect;
    state.overlay.alpha=bar.alpha;
    // Never invalidate the bar's appearance from inside its own layout cycle.
    [items sortUsingComparator:^NSComparisonResult(UIView *a,UIView *b){
        CGFloat ax=CGRectGetMidX([a convertRect:a.bounds toView:bar]);
        CGFloat bx=CGRectGetMidX([b convertRect:b.bounds toView:bar]);
        return ax<bx?NSOrderedAscending:ax>bx?NSOrderedDescending:NSOrderedSame;
    }];
    NSUInteger used=0;CGFloat h=MIN(38,MAX(24,bar.bounds.size.height-2));
    for(NSUInteger i=0;i<items.count;i++){
        UIView *item=items[i];
        CGRect ink=CGRectNull;BOOL text=NO;navInkGS(item,bar,7,&ink,&text);
        if(CGRectIsNull(ink)||!CGRectIntersectsRect(ink,bar.bounds))continue;
        BOOL group=NO;
        while(GSOn(@"Merge") && i+1<items.count && items[i+1].superview==item.superview){
            CGRect next=CGRectNull;BOOL other=NO;navInkGS(items[i+1],bar,7,&next,&other);
            if(CGRectIsNull(next) || CGRectGetMinX(next)<CGRectGetMaxX(ink) || CGRectGetMinX(next)-CGRectGetMaxX(ink)>27 || fabs(CGRectGetMidY(next)-CGRectGetMidY(ink))>4)break;
            ink=CGRectUnion(ink,next);i++;group=YES;
        }
        CGFloat width=(text||group)?MAX(h,ceil(CGRectGetWidth(ink))+20):h;
        CGFloat minX=CGRectGetMinX(bar.bounds)+bar.safeAreaInsets.left+7,maxX=CGRectGetMaxX(bar.bounds)-bar.safeAreaInsets.right-7-width;
        if(maxX<minX)continue;
        CGFloat x=MAX(minX,MIN(maxX,CGRectGetMidX(ink)-width/2));
        CGRect target=[bar convertRect:CGRectMake(x,CGRectGetMidY(ink)-h/2,width,h) toView:state.overlay];
        if(used==state.surfaces.count){
            UIView *surface=[UIView new];surface.userInteractionEnabled=NO;surface.accessibilityElementsHidden=YES;
            [state.surfaces addObject:surface];[state.overlay addSubview:surface];
        }
        UIView *surface=state.surfaces[used++];if(!CGRectEqualToRect(surface.frame,target))surface.frame=target;
        GSGlass(surface,surface.bounds,h/2);
    }
    while(state.surfaces.count>used){[state.surfaces.lastObject removeFromSuperview];[state.surfaces removeLastObject];}
}
static void navGS(UIView *view){
    UINavigationBar *bar=(UINavigationBar *)ancestorGS(view,UINavigationBar.class);
    if(!bar || objc_getAssociatedObject(bar,&navQueuedKey))return;
    objc_setAssociatedObject(bar,&navQueuedKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UINavigationBar *weakBar=bar;
    dispatch_async(dispatch_get_main_queue(),^{
        UINavigationBar *b=weakBar;if(b)renderNavGS(b);
        if(b)objc_setAssociatedObject(b,&navQueuedKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    });
}
