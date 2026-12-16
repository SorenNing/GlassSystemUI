// 0.1.2: accent a bounded sheet only. No presentation interception, no masks,
// no changes to item geometry, scrolling, selection, or service-owned layers.
static char shareStateKey;
@interface GSUShareSurface : UIView
@property(nonatomic,weak) UIView *body;
@property(nonatomic,strong) UIColor *savedColor;
@property(nonatomic,strong) UIColor *listColor;
@property(nonatomic,weak) UICollectionView *list;
- (void)detach;
@end
@implementation GSUShareSurface
- (void)detach {
    if(self.body && [self.body.backgroundColor isEqual:UIColor.clearColor])self.body.backgroundColor=self.savedColor;
    if(self.list && [self.list.backgroundColor isEqual:UIColor.clearColor])self.list.backgroundColor=self.listColor;
    [self removeFromSuperview];
}
@end
static BOOL boundedSheetGS(UIView *body){
    UIWindow *w=body.window;
    if(!w || body==w || !body.superview || [body isKindOfClass:UIScrollView.class])return NO;
    CGRect b=[body convertRect:body.bounds toView:w];
    CGFloat screenH=w.bounds.size.height;
    return isfinite(b.size.height+b.size.width+b.origin.x+b.origin.y) && b.size.width>=270 &&
        b.size.height>=170 && b.size.height<screenH*.85 &&
        CGRectGetMinY(b)>=MAX(w.safeAreaInsets.top+20,screenH*.15) &&
        fabs(CGRectGetMaxY(b)-CGRectGetMaxY(w.bounds))<=64 &&
        fabs(b.size.height-body.bounds.size.height)<1;
}
static UICollectionView *activityListGS(UIView *view,int depth,Class cell){
    if(!view || !depth || view.hidden || [view isKindOfClass:GSUShareSurface.class])return nil;
    if([view isKindOfClass:UICollectionView.class]){
        UICollectionView *cv=(UICollectionView *)view;
        for(UICollectionViewCell *v in cv.visibleCells)if([v isKindOfClass:cell])return cv;
        return nil;
    }
    for(UIView *s in view.subviews){UICollectionView *cv=activityListGS(s,depth-1,cell);if(cv)return cv;}
    return nil;
}
static void shareHostGS(UIViewController *vc){
    GSUShareSurface *base=objc_getAssociatedObject(vc,&shareStateKey);
    UIView *body=vc.viewIfLoaded;
    // Only render inside ShareSheet's actual content controller, which may run
    // in the extension. Never decorate the presenting app's full-screen proxy.
    if(!GSOn(@"Share") || !boundedSheetGS(body) || vc.isBeingDismissed ||
       ![vc isKindOfClass:NSClassFromString(@"UIActivityContentViewController")]){
        if(base){[base detach];objc_setAssociatedObject(vc,&shareStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}return;
    }
    UICollectionView *list=base.list;
    if(!list || ![list isDescendantOfView:body])list=activityListGS(body,8,NSClassFromString(@"UIActivityActionCell"));
    BOOL eligible=list && list!=body && list.window==body.window && !list.hidden &&
        list.bounds.size.width>=body.bounds.size.width*.75;
    if(base && (!eligible || base.body!=body || base.list!=list)){
        [base detach];objc_setAssociatedObject(vc,&shareStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);base=nil;
    }
    if(!eligible)return;
    if(!base){
        base=[GSUShareSurface new];base.userInteractionEnabled=NO;base.accessibilityElementsHidden=YES;
        base.body=body;base.savedColor=body.backgroundColor;base.list=list;base.listColor=list.backgroundColor;
        objc_setAssociatedObject(vc,&shareStateKey,base,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if(body.subviews.firstObject!=base)[body insertSubview:base atIndex:0];
    if(!CGRectEqualToRect(base.frame,body.bounds))base.frame=body.bounds;
    CGFloat r=body.layer.cornerRadius;
    if(r<1)r=body.superview.layer.cornerRadius;
    if(GSGlass(base,base.bounds,MIN(40,MAX(r,16)))){
        if(body.backgroundColor && ![body.backgroundColor isEqual:UIColor.clearColor])body.backgroundColor=UIColor.clearColor;
        if(list.backgroundColor && ![list.backgroundColor isEqual:UIColor.clearColor])list.backgroundColor=UIColor.clearColor;
    }
}
