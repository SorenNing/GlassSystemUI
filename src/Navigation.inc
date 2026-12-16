// A separate passive plane, never a subview of a UIKit button or stack.
@interface GSUNavBase : UIView
@end
@implementation GSUNavBase
@end
static char navKey,navQueued;
static void navInk(UIView *v, UIView *space, int depth, CGRect *ink, BOOL *text){
    if(depth<=0 || v.hidden || v.alpha<.02)return;
    BOOL glyph=NO;
    if([v isKindOfClass:UILabel.class]){
        NSString *s=[[(UILabel *)v text] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if(!s.length)return;
        if(![@[@"…",@"...",@"⋯",@"+",@"＋",@"×",@"‹",@"›"] containsObject:s])*text=YES;
        glyph=YES;
    }else if([v isKindOfClass:UIImageView.class]){
        glyph=[(UIImageView *)v image]!=nil && v.bounds.size.width<=48 && v.bounds.size.height<=48;
    }
    if(glyph && !CGRectIsEmpty(v.bounds)){
        CGRect rect=[v convertRect:v.bounds toView:space];
        CGSize size=v.intrinsicContentSize;
        if(size.width>0 && size.width<rect.size.width)rect=CGRectInset(rect,(rect.size.width-size.width)/2,0);
        *ink=CGRectUnion(*ink,rect);return;
    }
    for(UIView *child in v.subviews)navInk(child,space,depth-1,ink,text);
}
static void navItems(UIView *v,Class button,int depth,NSMutableArray<UIView *> *items){
    if(!depth || v.hidden || v.alpha<.02 || [v isKindOfClass:GSUNavBase.class] || [v isKindOfClass:UISearchBar.class])return;
    if([v isKindOfClass:button]){[items addObject:v];return;}
    for(UIView *s in v.subviews)navItems(s,button,depth-1,items);
}
static BOOL shareBranch(UIView *v){
    for(UIResponder *r=v;r;r=r.nextResponder){
        if([r isKindOfClass:UIActivityViewController.class] || [r isKindOfClass:NSClassFromString(@"UIActivityContentViewController")])return YES;
        if([r isKindOfClass:UIWindow.class])break;
    }
    return NO;
}
static void renderNavGS(UINavigationBar *nav){
    NSMutableArray<UIView *> *pool=objc_getAssociatedObject(nav,&navKey);
    NSMutableArray<UIView *> *items=[NSMutableArray array];
    if(nav.window && nav.bounds.size.height>=30 && GSOn(@"Navigation") && !shareBranch(nav))
        navItems(nav,NSClassFromString(@"_UIButtonBarButton"),8,items);
    if(!items.count){for(UIView *s in pool)[s removeFromSuperview];[pool removeAllObjects];return;}
    if(!pool){pool=[NSMutableArray array];objc_setAssociatedObject(nav,&navKey,pool,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
    [items sortUsingComparator:^NSComparisonResult(UIView *a,UIView *b){
        CGFloat x=CGRectGetMidX([a convertRect:a.bounds toView:nav]),y=CGRectGetMidX([b convertRect:b.bounds toView:nav]);
        return x<y?NSOrderedAscending:x>y?NSOrderedDescending:NSOrderedSame;
    }];
    CGRect safe=CGRectIntersection(nav.bounds,[nav.window convertRect:nav.window.safeAreaLayoutGuide.layoutFrame toView:nav]);
    CGFloat left=CGRectGetMinX(safe)+7,right=CGRectGetMaxX(safe)-7;
    CGFloat h=MIN(38,nav.bounds.size.height-2);
    NSUInteger used=0;
    for(NSUInteger i=0;i<items.count;i++){
        UIView *button=items[i];
        CGRect ink=CGRectNull;BOOL text=NO;
        navInk(button,nav,6,&ink,&text);
        if(CGRectIsNull(ink)|| !CGRectIntersectsRect(ink,nav.bounds))continue;
        BOOL group=NO;
        while(GSOn(@"Merge") && i+1<items.count && items[i+1].superview==button.superview){
            CGRect next=CGRectNull;BOOL hasText=NO;navInk(items[i+1],nav,6,&next,&hasText);
            if(CGRectIsNull(next)||fabs(CGRectGetMidY(next)-CGRectGetMidY(ink))>4 || CGRectGetMinX(next)-CGRectGetMaxX(ink)>28 || CGRectIntersectsRect(next,ink))break;
            ink=CGRectUnion(ink,next);group=YES;i++;
        }
        CGFloat w=(text||group)?MAX(h,ceil(ink.size.width)+20):h;
        if(right-left<w || h<24)continue;
        CGFloat x=MAX(left,MIN(right-w,CGRectGetMidX(ink)-w/2));
        CGRect r=CGRectMake(x,CGRectGetMidY(ink)-h/2,w,h);
        UIView *branch=button;
        while(branch.superview && branch.superview!=nav)branch=branch.superview;
        if(branch.superview!=nav)continue;
        if(used==pool.count){
            GSUNavBase *surface=[GSUNavBase new];surface.userInteractionEnabled=NO;surface.accessibilityElementsHidden=YES;
            [pool addObject:surface];
        }
        UIView *base=pool[used++];
        if(base.superview!=nav || [nav.subviews indexOfObjectIdenticalTo:base]>[nav.subviews indexOfObjectIdenticalTo:branch])
            [nav insertSubview:base belowSubview:branch];
        if(!CGRectEqualToRect(base.frame,r))base.frame=r;
        GSGlass(base,base.bounds,h/2);
    }
    while(pool.count>used){[pool.lastObject removeFromSuperview];[pool removeLastObject];}
}
static void navGS(UIView *view){
    UINavigationBar *bar=(UINavigationBar *)ancestorGS(view,UINavigationBar.class);
    if(!bar || objc_getAssociatedObject(bar,&navQueued))return;
    objc_setAssociatedObject(bar,&navQueued,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UINavigationBar *weak=bar;
    dispatch_async(dispatch_get_main_queue(),^{UINavigationBar *b=weak;if(!b)return;
        renderNavGS(b);objc_setAssociatedObject(b,&navQueued,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);});
}
