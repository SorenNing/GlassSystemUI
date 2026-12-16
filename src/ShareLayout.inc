// Share sheet hierarchy classification: excludes remote/CALayerHost views while
// allowing safe in-place native UIVisualEffectView blur replacement.
static BOOL shareKindGS(id obj,NSString *name){
    Class cls=NSClassFromString(name);return cls && [obj isKindOfClass:cls];
}
static BOOL shareRemoteViewGS(UIView *v){
    if(!v)return NO;
    if(shareKindGS(v,@"_UIRemoteView") || shareKindGS(v,@"_UISizeTrackingView"))return YES;
    NSString *clsName=NSStringFromClass(v.class);
    if([clsName containsString:@"Remote"] || [clsName containsString:@"Hosting"])return YES;
    Class hostLayer=NSClassFromString(@"CALayerHost");
    if(hostLayer && [v.layer isKindOfClass:hostLayer])return YES;
    return NO;
}
static BOOL shareHasRemoteGS(UIView *v,NSInteger depth){
    if(!v || depth<0)return NO;
    if(shareRemoteViewGS(v))return YES;
    for(UIView *child in v.subviews)if(shareHasRemoteGS(child,depth-1))return YES;
    return NO;
}
static BOOL sharePureEffectGS(UIVisualEffectView *vev){
    if(!vev || vev.hidden || vev.alpha<.02)return NO;
    if(![vev.effect isKindOfClass:UIBlurEffect.class])return NO;
    if(shareHasRemoteGS(vev,4))return NO;
    return YES;
}
static BOOL shareCellTargetGS(UIView *view){
    return shareKindGS(view,@"UIActivityActionGroupCell") || shareKindGS(view,@"UIActivityActionCell");
}
static BOOL shareCollectionTargetGS(UIView *view){
    return shareKindGS(view,@"_UIActivityContentCollectionView") || [view isKindOfClass:UICollectionView.class];
}
