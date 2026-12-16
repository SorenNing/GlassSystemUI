// Share card floating geometry (0.1.4): 12pt side margin, safe-area bottom float,
// compact height when horizontal quick-actions row is collapsed, full height when expanded.
// GS_SHARE_GEOMETRY_BEGIN
static CGRect gsShareCardFrameGS(CGRect bounds,UIEdgeInsets safe,CGFloat preferredHeight,CGFloat compactHeight,BOOL expanded){
    CGFloat marginX=12.0;
    CGFloat bottomFloat=MAX(12.0,safe.bottom);
    CGFloat topLimit=MAX(16.0,safe.top+12.0);
    CGFloat width=MAX(260.0,bounds.size.width-marginX*2.0);
    CGFloat maxH=MAX(280.0,bounds.size.height-topLimit-bottomFloat);
    CGFloat h;
    if(!expanded && isfinite(compactHeight) && compactHeight>=220.0){
        h=MIN(MAX(280.0,compactHeight),maxH);
    }else{
        h=(isfinite(preferredHeight) && preferredHeight>=300.0)?preferredHeight:MAX(460.0,bounds.size.height*0.56);
        h=MIN(MAX(300.0,h),maxH);
    }
    return CGRectMake(marginX,bounds.size.height-bottomFloat-h,width,h);
}
// GS_SHARE_GEOMETRY_END
