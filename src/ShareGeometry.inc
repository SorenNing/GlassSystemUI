// Local action projection and host presentation can be in different processes.
// Use presentation APIs when reachable. Never resize a remote layer or the window.
static char gsPanelKey, gsSizeKey, gsSheetKey, gsHeightKey;
static BOOL customGS(UIPresentationController *pc){return [pc isKindOfClass:NSClassFromString(@"GSUCard")];}
static void shareHostGS(UIActivityViewController *vc){
    UIView *v=vc.viewIfLoaded;
    if(!v.window || !GSOn(@"Share") || !GSOn(@"Layout") || UIDevice.currentDevice.userInterfaceIdiom!=UIUserInterfaceIdiomPhone)return;
    UIPresentationController *pc=vc.presentationController;
    if(customGS(pc))return;
    if(![pc isKindOfClass:UISheetPresentationController.class])return;
    UISheetPresentationController *sheet=(UISheetPresentationController *)pc;
    if(sheet.preferredCornerRadius!=40)sheet.preferredCornerRadius=40;
    UIView *outer=pc.presentedView;
    if(!outer || outer==pc.containerView || [outer isKindOfClass:UIWindow.class] || outer.bounds.size.height<240 || outer.bounds.size.width<280)return;
    CGRect r=CGRectMake(9,0,outer.bounds.size.width-18,outer.bounds.size.height-10);
    CAShapeLayer *clip=objc_getAssociatedObject(outer,&gsPanelKey);
    if(outer.layer.mask && outer.layer.mask!=clip)return;
    if(!clip){clip=[CAShapeLayer layer];objc_setAssociatedObject(outer,&gsPanelKey,clip,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
    [CATransaction begin];[CATransaction setDisableActions:YES];
    clip.frame=outer.bounds;clip.path=[UIBezierPath bezierPathWithRoundedRect:r cornerRadius:40].CGPath;
    outer.layer.mask=clip;[CATransaction commit];
    outer.backgroundColor=UIColor.clearColor;v.backgroundColor=UIColor.clearColor;
    GSGlass(outer,r,40);
    for(UIView *s in pc.containerView.subviews){
        if([NSStringFromClass(s.class) containsString:@"Dimming"] && s.alpha>.24)s.alpha=.24;
    }
}
static void gsCompactShare(UIViewController *vc,CGFloat bottom){
    UIViewController *host=vc;
    while(host.parentViewController && ![host isKindOfClass:UIActivityViewController.class])host=host.parentViewController;
    if(![host isKindOfClass:UIActivityViewController.class] && host!=vc && ![host isKindOfClass:UINavigationController.class])host=vc;
    if(bottom<=0 && !objc_getAssociatedObject(host,&gsSizeKey))return;
    if(!host.viewIfLoaded.window || !vc.viewIfLoaded.window)return;
    if(bottom>0){
        CGFloat offset=[vc.view convertPoint:CGPointZero toView:host.view].y;
        if(offset<0 || offset>180)return;
        bottom=ceil(bottom+offset+MAX(12,host.view.safeAreaInsets.bottom));
        if(bottom>host.view.window.bounds.size.height-60 || bottom<200)return;
    }
    NSNumber *last=objc_getAssociatedObject(host,&gsHeightKey);
    if(last && fabs(last.doubleValue-bottom)<1)return;
    objc_setAssociatedObject(host,&gsHeightKey,@(bottom),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if(!objc_getAssociatedObject(host,&gsSizeKey))objc_setAssociatedObject(host,&gsSizeKey,[NSValue valueWithCGSize:host.preferredContentSize],OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UIViewController *target=host;
    dispatch_async(dispatch_get_main_queue(),^{
        UIViewController *v=target;if(!v || [objc_getAssociatedObject(v,&gsHeightKey) doubleValue]!=bottom)return;
        NSValue *prior=objc_getAssociatedObject(v,&gsSizeKey);
        UIPresentationController *pc=v.presentationController;
        if(bottom>0)v.preferredContentSize=CGSizeMake(v.view.bounds.size.width,bottom);
        else if(prior){v.preferredContentSize=prior.CGSizeValue;objc_setAssociatedObject(v,&gsSizeKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
        if([pc isKindOfClass:UISheetPresentationController.class] && pc.presentedViewController==v){
            UISheetPresentationController *sheet=(UISheetPresentationController *)pc;
            NSArray *original=objc_getAssociatedObject(v,&gsSheetKey);
            if(bottom>0){
                if(!original)objc_setAssociatedObject(v,&gsSheetKey,sheet.detents,OBJC_ASSOCIATION_COPY_NONATOMIC);
                CGFloat height=bottom-v.view.safeAreaInsets.bottom+10;
                UISheetPresentationControllerDetent *compact=[UISheetPresentationControllerDetent customDetentWithIdentifier:@"GSUCompact" resolver:^CGFloat(id<UISheetPresentationControllerDetentResolutionContext> ctx){return MIN(ctx.maximumDetentValue,height);}];
                sheet.detents=@[compact,UISheetPresentationControllerDetent.largeDetent];
                sheet.selectedDetentIdentifier=compact.identifier;
            }else if(original.count){sheet.detents=original;sheet.selectedDetentIdentifier=[(UISheetPresentationControllerDetent *)original.lastObject identifier];objc_setAssociatedObject(v,&gsSheetKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
        }
        if(customGS(pc))[pc.containerView setNeedsLayout];
    });
}
