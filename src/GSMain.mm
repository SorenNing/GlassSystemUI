#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <notify.h>
static NSDictionary *prefs;
static NSString *bundle;
static BOOL excluded;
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
static UIBlurEffect *gsNativeBlurEffectGS(void){
    // Direct same-instance native blur replacement. Never inserts an overlay
    // platter, never hides native backgrounds, and never guesses private recipes.
    static UIBlurEffect *effect;static dispatch_once_t once;
    dispatch_once(&once,^{effect=[UIBlurEffect effectWithStyle:UIBlurEffectStyleSystemUltraThinMaterial];});
    return effect;
}
static UIView *ancestorGS(UIView *v,Class cls){
    for(;v;v=v.superview)if([v isKindOfClass:cls])return v;
    return nil;
}
#include "Navigation.inc"
#include "Search.inc"
#include "Share.inc"
static char gsHooksKey;
static BOOL claimHookGS(Class c,SEL sel,NSUInteger arguments){
    if(!c)return NO;
    Method m=class_getInstanceMethod(c,sel);
    if(!m || method_getNumberOfArguments(m)!=arguments)return NO;
    char *returnType=method_copyReturnType(m);BOOL valid=returnType && returnType[0]=='v';free(returnType);
    if(!valid)return NO;
    NSMutableSet *keys=objc_getAssociatedObject(c,&gsHooksKey);
    if(!keys){keys=[NSMutableSet set];objc_setAssociatedObject(c,&gsHooksKey,keys,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
    NSString *key=NSStringFromSelector(sel);if([keys containsObject:key])return NO;
    [keys addObject:key];return YES;
}
static void afterLayoutGS(Class c,SEL sel,void (^action)(id)){
    if(!claimHookGS(c,sel,2))return;
    Method m=class_getInstanceMethod(c,sel);IMP orig=method_getImplementation(m);
    IMP next=imp_implementationWithBlock(^(id view){((void(*)(id,SEL))orig)(view,sel);action(view);});
    class_replaceMethod(c,sel,next,method_getTypeEncoding(m));
}
static void afterBoolGS(Class c,SEL sel,void (^action)(id)){
    if(!claimHookGS(c,sel,3))return;
    Method m=class_getInstanceMethod(c,sel);IMP orig=method_getImplementation(m);
    IMP next=imp_implementationWithBlock(^(id view,BOOL value){((void(*)(id,SEL,BOOL))orig)(view,sel,value);action(view);});
    class_replaceMethod(c,sel,next,method_getTypeEncoding(m));
}
static void installPhotoNavGS(void){
    static BOOL installed=NO;static id listener;
    if(installed)return;
    Class button=NSClassFromString(@"PXCuratedLibraryOverlayButton");
    if(button){
        installed=YES;
        afterLayoutGS(button,@selector(didMoveToWindow),^(id v){navGS(v);});
        afterLayoutGS(button,@selector(layoutSubviews),^(id v){navGS(v);});
        if(listener){[NSNotificationCenter.defaultCenter removeObserver:listener];listener=nil;}return;
    }
    if(!listener)listener=[NSNotificationCenter.defaultCenter addObserverForName:NSBundleDidLoadNotification object:nil queue:nil usingBlock:^(__unused NSNotification *n){dispatch_async(dispatch_get_main_queue(),^{installPhotoNavGS();});}];
}
static void installShareGS(void){
    static id listener;static BOOL contentReady=NO,groupReady=NO,cellReady=NO;
    if(contentReady && groupReady && cellReady)return;
    Class content=NSClassFromString(@"UIActivityContentViewController");
    Class groupCell=NSClassFromString(@"UIActivityActionGroupCell");
    Class cell=NSClassFromString(@"UIActivityActionCell");
    if(content && !contentReady){
        contentReady=YES;
        afterLayoutGS(content,@selector(viewDidLayoutSubviews),^(id vc){shareHostGS(vc);});
        afterBoolGS(content,@selector(viewDidDisappear:),^(UIViewController *vc){shareDetachGS(vc);});
    }
    if(groupCell && !groupReady){
        groupReady=YES;
        afterLayoutGS(groupCell,@selector(didMoveToWindow),^(id view){shareCellGS(view);});
        afterLayoutGS(groupCell,@selector(layoutSubviews),^(id view){shareCellGS(view);});
    }
    if(cell && !cellReady){
        cellReady=YES;
        afterLayoutGS(cell,@selector(didMoveToWindow),^(id view){shareCellGS(view);});
        afterLayoutGS(cell,@selector(layoutSubviews),^(id view){shareCellGS(view);});
    }
    if(contentReady && groupReady && cellReady){if(listener){[NSNotificationCenter.defaultCenter removeObserver:listener];listener=nil;}return;}
    if(!listener)listener=[NSNotificationCenter.defaultCenter addObserverForName:NSBundleDidLoadNotification object:nil queue:nil usingBlock:^(__unused NSNotification *note){dispatch_async(dispatch_get_main_queue(),^{installShareGS();});}];
}
static void installLibraryGS(void){
    static BOOL barReady=NO,fieldReady=NO;static id listener;
    if(barReady && fieldReady)return;
    Class bar=NSClassFromString(@"SBHSearchBar");
    Class field=NSClassFromString(@"SBHSearchTextField");
    if(bar && !barReady){
        barReady=YES;
        afterLayoutGS(bar,@selector(layoutSubviews),^(UIView *v){libraryGS(v,nil);});
        afterLayoutGS(bar,@selector(didMoveToWindow),^(UIView *v){libraryGS(v,nil);});
    }
    if(field && !fieldReady){
        fieldReady=YES;
        afterLayoutGS(field,@selector(layoutSubviews),^(UITextField *f){GSField(f);});
        afterLayoutGS(field,@selector(didMoveToWindow),^(UITextField *f){GSField(f);});
    }
    if(barReady && fieldReady){if(listener){[NSNotificationCenter.defaultCenter removeObserver:listener];listener=nil;}return;}
    if(!listener)listener=[NSNotificationCenter.defaultCenter addObserverForName:NSBundleDidLoadNotification object:nil queue:nil usingBlock:^(__unused NSNotification *n){dispatch_async(dispatch_get_main_queue(),^{installLibraryGS();});}];
}
static void installGS(void){
    static dispatch_once_t once;
    dispatch_once(&once,^{
        bundle=NSBundle.mainBundle.bundleIdentifier;
        if(!bundle.length)return;
        reloadGS();static int token;
        notify_register_dispatch("com.ning.glasssystemui.changed",&token,dispatch_get_main_queue(),^(__unused int t){
            reloadGS();
            navSettingsChangedGS();
            gsSearchSettingsChangedGS();
            shareSettingsChangedGS();
        });
        afterLayoutGS(UISearchTextField.class,@selector(layoutSubviews),^(id f){GSField(f);});
        afterLayoutGS(UISearchTextField.class,@selector(didMoveToWindow),^(id f){GSField(f);});
        if([bundle isEqual:@"com.apple.springboard"] || [bundle.lowercaseString containsString:@"spotlight"]){installLibraryGS();return;}
        afterLayoutGS(UINavigationBar.class,@selector(didMoveToWindow),^(id v){navGS(v);});
        afterLayoutGS(UINavigationBar.class,@selector(layoutSubviews),^(id v){navGS(v);});
        afterLayoutGS(NSClassFromString(@"_UIBarBackground"),@selector(didMoveToWindow),^(id v){navGS(v);});
        afterLayoutGS(NSClassFromString(@"_UIBarBackground"),@selector(layoutSubviews),^(id v){navGS(v);});
        if([bundle isEqual:@"com.apple.mobileslideshow"])installPhotoNavGS();
        afterLayoutGS(UISearchBar.class,@selector(didMoveToWindow),^(id v){registerBarGS(v);});
        afterLayoutGS(UISearchBar.class,@selector(layoutSubviews),^(id v){registerBarGS(v);});
        afterLayoutGS(UINavigationController.class,@selector(viewDidLayoutSubviews),^(id n){scheduleDockGS(n);});
        afterLayoutGS(UISearchController.class,@selector(viewDidLayoutSubviews),^(id sc){searchControllerGS(sc);});
        afterBoolGS(UISearchController.class,@selector(setActive:),^(id sc){searchControllerGS(sc);});
        afterBoolGS(UISearchController.class,@selector(viewDidAppear:),^(id sc){searchControllerGS(sc);});
        afterBoolGS(UISearchController.class,@selector(viewDidDisappear:),^(id sc){searchControllerGS(sc);});
        afterLayoutGS(UIActivityViewController.class,@selector(viewDidLayoutSubviews),^(id vc){shareActivityGS(vc);});
        afterBoolGS(UIActivityViewController.class,@selector(viewDidDisappear:),^(UIViewController *vc){shareDetachGS(vc);});
        installShareGS();
    });
}
__attribute__((constructor)) static void beginGS(void){dispatch_async(dispatch_get_main_queue(),^{installGS();});}
