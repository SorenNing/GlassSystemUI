// Evidence-scoped native discovery for ShareSheet. No overlay views, no hidden
// backgrounds, no layout ISA changes, and no mutations of remote/service layers.
static char shareStateKey,shareMaterialKey,shareQueuedKey;
static BOOL shareClassGS(id object,NSString *name){
    Class cls=NSClassFromString(name);return cls && [object isKindOfClass:cls];
}
static BOOL shareNativeListGS(UIView *view){
    return [view isKindOfClass:UICollectionView.class] && shareClassGS(view,@"_UIActivityContentCollectionView");
}
static BOOL shareNativeGroupGS(UIView *view){
    return [view isKindOfClass:UICollectionViewCell.class] &&
        (shareClassGS(view,@"UIActivityActionGroupCell") || shareClassGS(view,@"UIActivityActionCell"));
}
static BOOL shareRemoteGS(UIView *view){
    if(!view)return NO;
    NSString *name=NSStringFromClass(view.class);
    return [name containsString:@"Remote"] || [name containsString:@"Hosting"] ||
        [NSStringFromClass(view.layer.class) isEqualToString:@"CALayerHost"];
}
static BOOL shareRectGS(CGRect r){
    return !CGRectIsNull(r) && !CGRectIsInfinite(r) && !CGRectIsEmpty(r) &&
        isfinite(r.origin.x) && isfinite(r.origin.y) && isfinite(r.size.width) && isfinite(r.size.height);
}
static BOOL shareVisibleGS(UIView *v){
    UIWindow *window=v.window;if(!window)return NO;
    CGRect r=[v convertRect:v.bounds toView:window];
    if(!shareRectGS(r))return NO;
    for(UIView *p=v;p;p=p.superview){
        if(p.hidden || p.alpha<.02 || shareRemoteGS(p))return NO;
        if(p.clipsToBounds || p==window){
            CGRect clip=[p convertRect:p.bounds toView:window];
            if(!shareRectGS(clip))return NO;
            r=CGRectIntersection(r,clip);
            if(!shareRectGS(r))return NO;
        }
    }
    return YES;
}
static BOOL sharePureLayersGS(CALayer *layer,NSInteger depth,NSUInteger *budget){
    if(!layer || depth<0 || !*budget)return NO;
    --*budget;
    NSString *name=NSStringFromClass(layer.class);
    if([name containsString:@"LayerHost"] || [name containsString:@"Remote"] || layer.contents)return NO;
    if(layer.mask && !sharePureLayersGS(layer.mask,depth-1,budget))return NO;
    for(CALayer *child in layer.sublayers)if(!sharePureLayersGS(child,depth-1,budget))return NO;
    return YES;
}
static BOOL sharePureEffectGS(UIVisualEffectView *view){
    if(![view isKindOfClass:UIVisualEffectView.class] || shareRemoteGS(view))return NO;
    if(![view.effect isKindOfClass:UIBlurEffect.class])return NO;
    if(view.isAccessibilityElement)return NO;
    NSUInteger layers=192;
    return sharePureLayersGS(view.layer,10,&layers);
}
