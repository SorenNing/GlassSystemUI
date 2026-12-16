#include "ShareGeometry.inc"
#include "ShareLayout.inc"
#include "ShareActions.inc"

@class GSUShareMaterial;
static void releaseShareMaterialGS(GSUShareMaterial *m);
static void shareApplyTreeGS(UIView *root,id owner);
static void shareRestoreOwnerGS(id owner);

@interface GSUShareMaterial : NSObject
@property(nonatomic,weak) UIVisualEffectView *view;
@property(nonatomic,strong) UIVisualEffect *original;
@property(nonatomic) BOOL seen;
@end
@implementation GSUShareMaterial
@end

@interface GSUShareState : NSObject
@property(nonatomic,strong) NSMutableArray<GSUShareMaterial *> *materials;
@end
@implementation GSUShareState
- (void)dealloc {
    NSArray<GSUShareMaterial *> *list=[_materials copy];
    if(NSThread.isMainThread){for(GSUShareMaterial *m in list)releaseShareMaterialGS(m);}
    else if(list.count){dispatch_async(dispatch_get_main_queue(),^{for(GSUShareMaterial *m in list)releaseShareMaterialGS(m);});}
}
@end

static char shareStateKey,shareMatKey,shareTransKey,shareBreakerKey;
static NSHashTable<id> *shareOwnersGS(void){
    static NSHashTable<id> *owners;static dispatch_once_t once;
    dispatch_once(&once,^{owners=[NSHashTable weakObjectsHashTable];});
    return owners;
}
static void releaseShareMaterialGS(GSUShareMaterial *m){
    UIVisualEffectView *v=m.view;
    if(v && !v.effect && m.original){
        [UIView performWithoutAnimation:^{v.effect=m.original;}];
    }
    if(v && objc_getAssociatedObject(v,&shareMatKey)==m)
        objc_setAssociatedObject(v,&shareMatKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    m.view=nil;m.original=nil;
}
static void shareRestoreOwnerGS(id owner){
    if(!owner)return;
    GSUShareState *state=objc_getAssociatedObject(owner,&shareStateKey);
    for(GSUShareMaterial *m in state.materials)releaseShareMaterialGS(m);
    [state.materials removeAllObjects];
    objc_setAssociatedObject(owner,&shareStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void shareScanEffectsGS(UIView *view,GSUShareState *state,NSInteger depth,NSUInteger *hits){
    if(!view || depth<=0 || view.hidden || view.alpha<.02 || shareRemoteViewGS(view) || gsIsPlatterViewGS(view))return;
    if([view isKindOfClass:UIVisualEffectView.class]){
        UIVisualEffectView *vev=(UIVisualEffectView *)view;
        if(sharePureEffectGS(vev)){
            GSUShareMaterial *m=objc_getAssociatedObject(vev,&shareMatKey);
            if(!m){
                m=[GSUShareMaterial new];m.view=vev;m.original=vev.effect;
                objc_setAssociatedObject(vev,&shareMatKey,m,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
                [state.materials addObject:m];
            }else if(vev.effect){
                m.original=vev.effect;
            }
            m.seen=YES;
            if(hits)(*hits)++;
            if(vev.effect)[UIView performWithoutAnimation:^{vev.effect=nil;}];
        }
        return;
    }
    if([view isKindOfClass:UIControl.class] || [view isKindOfClass:UILabel.class] || [view isKindOfClass:UIImageView.class])return;
    for(UIView *child in view.subviews)shareScanEffectsGS(child,state,depth-1,hits);
}
static void shareApplyTreeGS(UIView *root,id owner){
    if(!root || !owner)return;
    if(!GSOn(@"Share") || !root.window){shareRestoreOwnerGS(owner);return;}
    if(!gsCircuitCheckGS(owner,&shareBreakerKey,90,1.0,@"share")){shareRestoreOwnerGS(owner);return;}
    NSHashTable *owners=shareOwnersGS();
    if(![owners containsObject:owner])[owners addObject:owner];
    GSUShareState *state=objc_getAssociatedObject(owner,&shareStateKey);
    if(!state){
        state=[GSUShareState new];state.materials=[NSMutableArray array];
        objc_setAssociatedObject(owner,&shareStateKey,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    for(GSUShareMaterial *m in state.materials)m.seen=NO;
    NSUInteger hits=0;
    shareScanEffectsGS(root,state,8,&hits);
    NSMutableArray<GSUShareMaterial *> *kept=[NSMutableArray array];
    for(GSUShareMaterial *m in state.materials){
        if(m.seen && m.view && m.view.window==root.window)[kept addObject:m];
        else releaseShareMaterialGS(m);
    }
    state.materials=kept;
    if(!kept.count)objc_setAssociatedObject(owner,&shareStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if(GSDiagOn()){
        GSLog(@"share",hits?@"inner-blur-cleared":@"no-inner-blur",
            [NSString stringWithFormat:@"owner=%@ hits=%lu",NSStringFromClass([owner class]),(unsigned long)hits]);
    }
}

@interface GSUCard : UIPresentationController
@property(nonatomic,strong) UIControl *outside;
@end
@implementation GSUCard
- (CGRect)frameOfPresentedViewInContainerView {
    UIView *c=self.containerView;
    if(!c)return CGRectZero;
    UIViewController *vc=self.presentedViewController;
    NSNumber *compact=objc_getAssociatedObject(vc,&shareCompactHeightKey);
    BOOL expanded=[objc_getAssociatedObject(vc,&shareExpandedKey) boolValue];
    return gsShareCardFrameGS(c.bounds,c.safeAreaInsets,vc.preferredContentSize.height,compact?compact.doubleValue:0.0,expanded);
}
- (void)closeCard {
    UIViewController *v=self.presentedViewController;
    if(v.modalInPresentation || v.presentedViewController || v.isBeingDismissed)return;
    if([self.delegate respondsToSelector:@selector(presentationControllerShouldDismiss:)] && ![self.delegate presentationControllerShouldDismiss:self])return;
    UIActivityViewControllerCompletionWithItemsHandler handler=nil;
    if([v isKindOfClass:UIActivityViewController.class]){
        handler=[(UIActivityViewController *)v completionWithItemsHandler];
    }
    [v dismissViewControllerAnimated:YES completion:^{
        if(handler)handler(nil,NO,nil,nil);
    }];
}
- (void)presentationTransitionWillBegin {
    [super presentationTransitionWillBegin];
    self.outside=[[UIControl alloc] initWithFrame:self.containerView.bounds];
    self.outside.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    [self.outside addTarget:self action:@selector(closeCard) forControlEvents:UIControlEventTouchUpInside];
    [self.containerView insertSubview:self.outside atIndex:0];
    UISwipeGestureRecognizer *pan=[[UISwipeGestureRecognizer alloc] initWithTarget:self action:@selector(closeCard)];
    pan.direction=UISwipeGestureRecognizerDirectionDown;pan.cancelsTouchesInView=NO;
    [self.presentedView addGestureRecognizer:pan];
}
- (void)containerViewWillLayoutSubviews {
    [super containerViewWillLayoutSubviews];
    UIView *v=self.presentedView;
    if(!v)return;
    CGRect target=[self frameOfPresentedViewInContainerView];
    if(CGAffineTransformIsIdentity(v.transform) && !CGRectEqualToRect(v.frame,target))v.frame=target;
    v.clipsToBounds=YES;
    v.layer.cornerCurve=kCACornerCurveContinuous;
    v.layer.cornerRadius=38.0;
    GSPlatterApply(v,v.bounds,38.0,22.0,85.0,70.0,75.0);
    shareApplyTreeGS(v,self.presentedViewController);
}
@end

static void shareNotifyCardLayoutGS(UIViewController *vc){
    UIPresentationController *pc=vc.presentationController;
    if([pc isKindOfClass:GSUCard.class] && pc.containerView){
        [UIView animateWithDuration:0.22 delay:0 options:UIViewAnimationOptionCurveEaseOut animations:^{
            [pc.containerView setNeedsLayout];
            [pc.containerView layoutIfNeeded];
        } completion:nil];
    }
}

@interface GSUTransition : NSObject <UIViewControllerTransitioningDelegate,UIViewControllerAnimatedTransitioning>
@property(nonatomic) BOOL opening;
@end
@implementation GSUTransition
- (UIPresentationController *)presentationControllerForPresentedViewController:(UIViewController *)p presentingViewController:(UIViewController *)v sourceViewController:(__unused UIViewController *)s {
    return [[GSUCard alloc] initWithPresentedViewController:p presentingViewController:v];
}
- (id<UIViewControllerAnimatedTransitioning>)animationControllerForPresentedController:(__unused UIViewController *)p presentingController:(__unused UIViewController *)v sourceController:(__unused UIViewController *)s {
    self.opening=YES;return self;
}
- (id<UIViewControllerAnimatedTransitioning>)animationControllerForDismissedController:(__unused UIViewController *)v {
    self.opening=NO;return self;
}
- (NSTimeInterval)transitionDuration:(__unused id<UIViewControllerContextTransitioning>)ctx {
    return self.opening?0.25:0.20;
}
- (void)animateTransition:(id<UIViewControllerContextTransitioning>)ctx {
    BOOL show=self.opening;
    UIView *card=[ctx viewForKey:show?UITransitionContextToViewKey:UITransitionContextFromViewKey];
    if(!card){[ctx completeTransition:NO];return;}
    CGAffineTransform small=UIAccessibilityIsReduceMotionEnabled()?CGAffineTransformIdentity:CGAffineTransformMakeScale(0.05,0.05);
    if(show){
        card.frame=[ctx finalFrameForViewController:[ctx viewControllerForKey:UITransitionContextToViewControllerKey]];
        [ctx.containerView addSubview:card];
        [ctx.containerView layoutIfNeeded];
        card.alpha=0;card.transform=small;
    }
    [UIView animateWithDuration:[self transitionDuration:ctx] delay:0 options:show?UIViewAnimationOptionCurveEaseOut:UIViewAnimationOptionCurveEaseIn animations:^{
        card.alpha=show?1:0;card.transform=show?CGAffineTransformIdentity:small;
    } completion:^(__unused BOOL finished){
        BOOL ok=!ctx.transitionWasCancelled;
        if(show!=ok)[card removeFromSuperview];
        card.transform=CGAffineTransformIdentity;card.alpha=1;
        [ctx completeTransition:ok];
    }];
}
@end

static void prepareShareGS(UIViewController *v){
    if(![v isKindOfClass:UIActivityViewController.class])return;
    if(!GSOn(@"Share") || !GSOn(@"Layout") || v.traitCollection.userInterfaceIdiom==UIUserInterfaceIdiomPad || UIDevice.currentDevice.userInterfaceIdiom!=UIUserInterfaceIdiomPhone){
        GSLog(@"share",@"card-skip-gate",[NSString stringWithFormat:@"cls=%@",NSStringFromClass(v.class)]);
        return;
    }
    if([v.transitioningDelegate isKindOfClass:GSUTransition.class])return;
    if(v.transitioningDelegate && !shareDelegateSystemGS(v.transitioningDelegate)){
        GSLog(@"share",@"card-skip-del",[NSString stringWithFormat:@"cls=%@ del=%@",NSStringFromClass(v.class),NSStringFromClass([v.transitioningDelegate class])]);
        return;
    }
    UIModalPresentationStyle style=v.modalPresentationStyle;
    BOOL styleOk=(style==UIModalPresentationAutomatic || style==UIModalPresentationPageSheet || style==UIModalPresentationFormSheet || style==UIModalPresentationPopover || (style==UIModalPresentationCustom && shareDelegateSystemGS(v.transitioningDelegate)));
    if(!styleOk){
        GSLog(@"share",@"card-skip-style",[NSString stringWithFormat:@"cls=%@ style=%ld",NSStringFromClass(v.class),(long)style]);
        return;
    }
    GSUTransition *t=[GSUTransition new];
    objc_setAssociatedObject(v,&shareTransKey,t,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    v.modalPresentationStyle=UIModalPresentationCustom;
    v.transitioningDelegate=t;
    GSLog(@"share",@"card-prepared",[NSString stringWithFormat:@"cls=%@ oldStyle=%ld",NSStringFromClass(v.class),(long)style]);
}
static void shareActivityGS(UIViewController *vc){
    if(!vc)return;
    shareApplyTreeGS(vc.viewIfLoaded,vc);
}
static void shareHostGS(UIViewController *vc){
    if(!vc)return;
    shareApplyTreeGS(vc.viewIfLoaded,vc);
    shareActionsGS(vc);
}
static void shareCellGS(UIView *cell){
    if(!cell || !shareCellTargetGS(cell))return;
    shareApplyTreeGS(cell,cell);
}
static void shareDetachGS(UIViewController *vc){
    if(!vc)return;
    shareActionsClearGS(vc);
    shareRestoreOwnerGS(vc);
}
static void shareSettingsChangedGS(void){
    for(id owner in shareOwnersGS().allObjects){
        if([owner isKindOfClass:UIViewController.class])shareApplyTreeGS([(UIViewController *)owner viewIfLoaded],owner);
        else if([owner isKindOfClass:UIView.class])shareApplyTreeGS((UIView *)owner,owner);
    }
}
