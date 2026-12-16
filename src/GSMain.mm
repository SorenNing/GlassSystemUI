#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#import <notify.h>
extern "C" void *GSCreatePlatter(void);
extern "C" void GSConfigurePlatter(void *,double,double,double,double,double);
static NSDictionary *prefs;
static NSString *bundle;
static BOOL excluded;
static char glassKey;
static void reloadGS(void){
    NSString *domain=@"com.ning.glasssystemui";
    prefs=[[[NSUserDefaults alloc] initWithSuiteName:domain] persistentDomainForName:domain] ?: @{};
    excluded=NO;
    for(NSString *x in [prefs[@"Exclude"] componentsSeparatedByString:@","])
        if([[x stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet] isEqual:bundle]) excluded=YES;
}
static BOOL GSOn(NSString *key){
    return !excluded && !UIAccessibilityIsReduceTransparencyEnabled() && [prefs[@"Enabled"] ?: @YES boolValue] && [prefs[key] ?: @YES boolValue];
}
static double level(NSString *key,double def){
    NSNumber *n=prefs[key];return n ? fmin(100,fmax(0,n.doubleValue)) : def;
}
static void GSRemove(UIView *v){
    UIView *g=objc_getAssociatedObject(v,&glassKey);
    if(g){[g removeFromSuperview];objc_setAssociatedObject(v,&glassKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
}
static UIView *GSGlass(UIView *v,CGRect r,CGFloat radius){
    if(!v || CGRectIsEmpty(r) || !isfinite(r.size.width+r.size.height))return nil;
    UIView *g=objc_getAssociatedObject(v,&glassKey);
    if(!g){g=(__bridge_transfer UIView *)GSCreatePlatter();g.userInteractionEnabled=NO;
        objc_setAssociatedObject(v,&glassKey,g,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
    if(!CGRectEqualToRect(g.frame,r))g.frame=r;
    if(g.superview!=v)[v insertSubview:g atIndex:0];
    GSConfigurePlatter((__bridge void *)g,radius,level(@"Transparency",25),level(@"Glow",100),level(@"Shade",100),level(@"Shadow",100));
    return g;
}
static UIView *ancestorGS(UIView *v,Class cls){
    for(;v;v=v.superview)if([v isKindOfClass:cls])return v;
    return nil;
}
static void navGS(UIView *v){
    UINavigationBar *nav=(UINavigationBar *)ancestorGS(v,UINavigationBar.class);
    if(!nav || !v.window || !GSOn(@"Navigation") || ancestorGS(v,UISearchBar.class) || v.hidden || CGRectIsEmpty(v.bounds)){GSRemove(v);return;}
    CGRect r=v.bounds;
    if(GSOn(@"Merge") && !v.clipsToBounds){
        UIView *first=v;
        for(UIView *s in v.superview.subviews){
            if(s==v || s.hidden || ![s isKindOfClass:NSClassFromString(@"_UIButtonBarButton")] || s.alpha<.05)continue;
            CGRect f=[s convertRect:s.bounds toView:v];
            if(CGRectIntersectsRect(CGRectInset(r,-13,0),f) && fabs(CGRectGetMidY(f)-CGRectGetMidY(r))<4){
                r=CGRectUnion(r,f);if(s.frame.origin.x<first.frame.origin.x)first=s;
            }
        }
        if(first!=v){GSRemove(v);return;}
    }
    CGFloat h=MIN(38,CGRectGetHeight(nav.bounds)),w=MAX(h,r.size.width+(r.size.width>40?10:0));
    GSGlass(v,CGRectMake(CGRectGetMidX(r)-w/2,CGRectGetMidY(r)-h/2,w,h),h/2);
}
#include "Search.inc"
#include "ShareActions.inc"
#include "Share.inc"
static void afterLayoutGS(Class c,SEL sel,void (^action)(id)){
    Method m=class_getInstanceMethod(c,sel);if(!m)return;
    IMP orig=method_getImplementation(m);
    IMP next=imp_implementationWithBlock(^(id view){((void(*)(id,SEL))orig)(view,sel);action(view);});
    class_replaceMethod(c,sel,next,method_getTypeEncoding(m));
}
static void installGS(){
    static dispatch_once_t once;
    dispatch_once(&once,^{
        bundle=NSBundle.mainBundle.bundleIdentifier;
        if(!bundle.length)return;
        reloadGS();static int token;
        notify_register_dispatch("com.ning.glasssystemui.changed",&token,dispatch_get_main_queue(),^(__unused int t){reloadGS();});
        afterLayoutGS(UISearchTextField.class,@selector(layoutSubviews),^(id f){GSField(f);});
        afterLayoutGS(NSClassFromString(@"_UIButtonBarButton"),@selector(layoutSubviews),^(id v){navGS(v);});
        afterLayoutGS(UINavigationController.class,@selector(viewDidLayoutSubviews),^(id n){
            UINavigationController *nav=n;static char previous;
            GSUDock *prior=objc_getAssociatedObject(nav,&previous);
            UIViewController *top=nav.topViewController;
            if(prior && prior.owner!=top){if(prior.owner)dockGS(prior.owner,YES);else [prior restore];}
            if(top)dockGS(top,NO);
            objc_setAssociatedObject(nav,&previous,objc_getAssociatedObject(top,&dockKey),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        });
        afterLayoutGS(NSClassFromString(@"UIActivityContentViewController"),@selector(viewDidLayoutSubviews),^(id vc){actionsGS(vc);});
        SEL sel=@selector(presentViewController:animated:completion:);
        Method m=class_getInstanceMethod(UIViewController.class,sel);
        IMP orig=method_getImplementation(m);
        method_setImplementation(m,imp_implementationWithBlock(^(UIViewController *host,UIViewController *v,BOOL animated,void (^done)(void)){
            if(animated)prepareGS(v);
            ((void(*)(id,SEL,id,BOOL,void(^)(void)))orig)(host,sel,v,animated,done);
        }));
    });
}
__attribute__((constructor)) static void beginGS(){dispatch_async(dispatch_get_main_queue(),^{installGS();});}
