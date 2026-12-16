@interface GSUCard : UIPresentationController
@property(nonatomic,strong) UIControl *outside;
@end
@implementation GSUCard
- (CGRect)frameOfPresentedViewInContainerView {
    UIView *c=self.containerView;CGRect b=c.bounds;
    CGFloat h=self.presentedViewController.preferredContentSize.height;
    if(h<300)h=MAX(460,b.size.height*.55);
    h=MIN(h,b.size.height-c.safeAreaInsets.top-20);
    return CGRectMake(9,b.size.height-h-10,b.size.width-18,h);
}
- (void)closeCard {
    UIViewController *v=self.presentedViewController;
    if(v.modalInPresentation || v.presentedViewController || v.isBeingDismissed)return;
    if([self.delegate respondsToSelector:@selector(presentationControllerShouldDismiss:)] && ![self.delegate presentationControllerShouldDismiss:self])return;
    [v dismissViewControllerAnimated:YES completion:nil];
}
- (void)presentationTransitionWillBegin {
    [super presentationTransitionWillBegin];
    self.outside=[[UIControl alloc] initWithFrame:self.containerView.bounds];
    self.outside.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    [self.outside addTarget:self action:@selector(closeCard) forControlEvents:UIControlEventTouchUpInside];
    [self.containerView insertSubview:self.outside atIndex:0];
    UISwipeGestureRecognizer *pan=[[UISwipeGestureRecognizer alloc] initWithTarget:self action:@selector(closeCard)];pan.direction=UISwipeGestureRecognizerDirectionDown;pan.cancelsTouchesInView=NO;
    [self.presentedView addGestureRecognizer:pan];
}
- (void)containerViewWillLayoutSubviews {
    [super containerViewWillLayoutSubviews];UIView *v=self.presentedView;
    if(CGAffineTransformIsIdentity(v.transform))v.frame=self.frameOfPresentedViewInContainerView;
    v.backgroundColor=UIColor.clearColor;v.clipsToBounds=YES;v.layer.cornerCurve=kCACornerCurveContinuous;v.layer.cornerRadius=40;
    GSGlass(v,v.bounds,40);
}
@end
@interface GSUTransition : NSObject <UIViewControllerTransitioningDelegate,UIViewControllerAnimatedTransitioning>
@property(nonatomic) BOOL opening;
@end
@implementation GSUTransition
- (UIPresentationController *)presentationControllerForPresentedViewController:(UIViewController *)p presentingViewController:(UIViewController *)v sourceViewController:(UIViewController *)s {
    return [[GSUCard alloc] initWithPresentedViewController:p presentingViewController:v];
}
- (id<UIViewControllerAnimatedTransitioning>)animationControllerForPresentedController:(UIViewController *)p presentingController:(UIViewController *)v sourceController:(UIViewController *)s {self.opening=YES;return self;}
- (id<UIViewControllerAnimatedTransitioning>)animationControllerForDismissedController:(UIViewController *)v {self.opening=NO;return self;}
- (NSTimeInterval)transitionDuration:(id<UIViewControllerContextTransitioning>)ctx {return self.opening?.25:.20;}
- (void)animateTransition:(id<UIViewControllerContextTransitioning>)ctx {
    BOOL show=self.opening;
    UIView *card=[ctx viewForKey:show?UITransitionContextToViewKey:UITransitionContextFromViewKey];
    if(!card){[ctx completeTransition:NO];return;}
    CGAffineTransform small=UIAccessibilityIsReduceMotionEnabled()?CGAffineTransformIdentity:CGAffineTransformMakeScale(.05,.05);
    if(show){card.frame=[ctx finalFrameForViewController:[ctx viewControllerForKey:UITransitionContextToViewControllerKey]];[ctx.containerView addSubview:card];[ctx.containerView layoutIfNeeded];card.alpha=0;card.transform=small;}
    [UIView animateWithDuration:[self transitionDuration:ctx] delay:0 options:show?UIViewAnimationOptionCurveEaseOut:UIViewAnimationOptionCurveEaseIn animations:^{
        card.alpha=show?1:0;card.transform=show?CGAffineTransformIdentity:small;
    } completion:^(__unused BOOL finished){
        BOOL ok=!ctx.transitionWasCancelled;if(show!=ok)[card removeFromSuperview];
        card.transform=CGAffineTransformIdentity;card.alpha=1;[ctx completeTransition:ok];
    }];
}
@end
static char transKey;
static void prepareGS(UIViewController *v){
    if(![v isKindOfClass:UIActivityViewController.class] || !GSOn(@"Share") || !GSOn(@"Layout") || v.transitioningDelegate || v.traitCollection.userInterfaceIdiom==UIUserInterfaceIdiomPad || UIDevice.currentDevice.userInterfaceIdiom!=UIUserInterfaceIdiomPhone)return;
    UIModalPresentationStyle style=v.modalPresentationStyle;
    if(style!=UIModalPresentationAutomatic && style!=UIModalPresentationPageSheet && style!=UIModalPresentationFormSheet)return;
    GSUTransition *t=[GSUTransition new];objc_setAssociatedObject(v,&transKey,t,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    v.modalPresentationStyle=UIModalPresentationCustom;v.transitioningDelegate=t;
}
