// Native-material-only navigation. Never insert a view, resize a control,
// suppress a background, or manufacture per-button glass where UIKit has none.
@class GSUNavMaterial;
static void navGS(UIView *view);
static void queueNavGS(UIView *owner);
static void releaseNavMaterialGS(GSUNavMaterial *material);
@interface GSUNavMaterial : NSObject
@property(nonatomic,weak) UIView *owner;
@property(nonatomic,weak) UIView *root;
@property(nonatomic,weak) UIView *parent;
@property(nonatomic,weak) UIView *rootParent;
@property(nonatomic,weak) UIVisualEffectView *view;
@property(nonatomic,strong) UIVisualEffect *original;
@property(nonatomic,strong) UIVisualEffect *applied;
@property(nonatomic) BOOL seen;
@end
@implementation GSUNavMaterial
@end
@interface GSUNavState : NSObject
@property(nonatomic,weak) UIView *parent;
@property(nonatomic,weak) UIWindow *window;
@property(nonatomic,strong) NSMutableArray<GSUNavMaterial *> *materials;
@end
@implementation GSUNavState
- (void)dealloc {
    NSArray<GSUNavMaterial *> *list=[_materials copy];
    if(NSThread.isMainThread){for(GSUNavMaterial *m in list)releaseNavMaterialGS(m);}
    else if(list.count){dispatch_async(dispatch_get_main_queue(),^{for(GSUNavMaterial *m in list)releaseNavMaterialGS(m);});}
}
@end
@interface GSUNavOwner : NSObject
@property(nonatomic,weak) UIView *view;
@end
@implementation GSUNavOwner
@end
static char navStateKey,navQueuedKey,navOwnerKey,navMaterialKey;
static NSHashTable<UIView *> *navManagedGS(void){
    static NSHashTable<UIView *> *owners;static dispatch_once_t once;
    dispatch_once(&once,^{owners=[NSHashTable weakObjectsHashTable];});
    return owners;
}
static void navSettingsChangedGS(void){
    for(UIView *owner in navManagedGS().allObjects)navGS(owner);
}
static BOOL navRectGS(CGRect r){
    return !CGRectIsNull(r) && !CGRectIsInfinite(r) && !CGRectIsEmpty(r) &&
        isfinite(r.origin.x) && isfinite(r.origin.y) && isfinite(r.size.width) && isfinite(r.size.height);
}
static BOOL navVisibleGS(UIView *v){
    UIWindow *window=v.window;if(!window)return NO;
    // A negative LOCAL origin is not an offscreen test. Clip only in the
    // common window space, and only where native ancestors actually clip.
    CGRect r=[v convertRect:v.bounds toView:window];
    if(!navRectGS(r))return NO;
    for(UIView *p=v;p;p=p.superview){
        if(p.hidden || p.alpha<.02)return NO;
        if(p.clipsToBounds || p==window){
            CGRect clip=[p convertRect:p.bounds toView:window];
            if(!navRectGS(clip))return NO;
            r=CGRectIntersection(r,clip);
            if(!navRectGS(r))return NO;
        }
    }
    return YES;
}
static BOOL shareBranch(UIView *v){
    for(UIResponder *r=v;r;r=r.nextResponder){
        if([r isKindOfClass:UIActivityViewController.class] || [r isKindOfClass:NSClassFromString(@"UIActivityContentViewController")])return YES;
        if([r isKindOfClass:UIWindow.class])break;
    }
    return NO;
}
static void trackNavGS(UIView *view,UIView *owner){
    GSUNavOwner *previous=objc_getAssociatedObject(view,&navOwnerKey);
    if(previous.view==owner)return;
    if(previous.view)queueNavGS(previous.view);
    if(!owner){objc_setAssociatedObject(view,&navOwnerKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);return;}
    if(!previous){previous=[GSUNavOwner new];objc_setAssociatedObject(view,&navOwnerKey,previous,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
    previous.view=owner;
}
static void releaseNavMaterialGS(GSUNavMaterial *material){
    UIVisualEffectView *view=material.view;
    // Restore only our own assignment. A later UIKit/app effect (including nil
    // or vibrancy) wins; never clobber it with an obsolete captured baseline.
    if(view && view.effect==material.applied && view.effect!=material.original){
        [UIView performWithoutAnimation:^{view.effect=material.original;}];
    }
    if(view && objc_getAssociatedObject(view,&navMaterialKey)==material)
        objc_setAssociatedObject(view,&navMaterialKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    material.view=nil;material.owner=nil;material.root=nil;
    material.parent=nil;material.rootParent=nil;material.original=nil;material.applied=nil;
}
static void restoreNavGS(UIView *owner){
    GSUNavState *state=objc_getAssociatedObject(owner,&navStateKey);
    for(GSUNavMaterial *m in state.materials)releaseNavMaterialGS(m);
    [state.materials removeAllObjects];
    objc_setAssociatedObject(owner,&navStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void applyNavMaterialGS(UIVisualEffectView *view,UIView *root,UIView *owner,GSUNavState *__strong *state){
    GSUNavMaterial *m=objc_getAssociatedObject(view,&navMaterialKey);
    if(m && (m.owner!=owner || m.root!=root || m.parent!=view.superview || m.rootParent!=root.superview)){
        releaseNavMaterialGS(m);m=nil;
    }
    UIVisualEffect *current=view.effect;
    // An effectless placeholder is not an existing material. Do not invent
    // one, and do not replace a foreground UIVibrancyEffect or unknown effect.
    if(![current isKindOfClass:UIBlurEffect.class])return;
    if(!*state){
        *state=[GSUNavState new];(*state).parent=owner.superview;(*state).window=owner.window;
        (*state).materials=[NSMutableArray array];
        objc_setAssociatedObject(owner,&navStateKey,*state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if(!m){
        m=[GSUNavMaterial new];m.view=view;m.owner=owner;m.root=root;
        m.parent=view.superview;m.rootParent=root.superview;m.original=current;
        objc_setAssociatedObject(view,&navMaterialKey,m,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [(*state).materials addObject:m];
    }else if(current!=m.applied){
        // UIKit changed its native recipe while enabled: capture the new
        // baseline before reapplying, so disable/reuse restores the latest one.
        m.original=current;
    }
    m.seen=YES;
    if(current==m.applied)return; // unchanged layout: zero effect assignments
    UIBlurEffect *replacement=gsNativeBlurEffectGS();
    if(current!=replacement)[UIView performWithoutAnimation:^{view.effect=replacement;}];
    m.applied=view.effect; // read back the setter's retained/copied instance
    trackNavGS(view,owner);
}
static void scanNavMaterialGS(UIView *view,UIView *root,UIView *owner,GSUNavState *__strong *state,NSInteger depth){
    if(!view || depth<=0 || view.hidden || view.alpha<.02)return;
    if([view isKindOfClass:UIVisualEffectView.class]){
        if(navVisibleGS(view))applyNavMaterialGS((UIVisualEffectView *)view,root,owner,state);
        return; // never descend into an effect's content/vibrancy/foreground
    }
    if([view isKindOfClass:UIControl.class] || [view isKindOfClass:UILabel.class] || [view isKindOfClass:UIImageView.class])return;
    for(UIView *child in view.subviews)scanNavMaterialGS(child,root,owner,state,depth-1);
}
static GSUNavState *beginNavGS(UIView *owner){
    GSUNavState *state=objc_getAssociatedObject(owner,&navStateKey);
    if(state && (state.parent!=owner.superview || state.window!=owner.window)){restoreNavGS(owner);state=nil;}
    for(GSUNavMaterial *m in state.materials)m.seen=NO;
    return state;
}
static void pruneNavGS(UIView *owner,GSUNavState *state){
    for(NSUInteger i=state.materials.count;i>0;i--){
        GSUNavMaterial *m=state.materials[i-1];
        if(!m.seen){releaseNavMaterialGS(m);[state.materials removeObjectAtIndex:i-1];}
    }
    if(state && !state.materials.count)objc_setAssociatedObject(owner,&navStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void renderNavGS(UINavigationBar *bar){
    if(!bar.window || !GSOn(@"Navigation") || shareBranch(bar) || !navVisibleGS(bar)){restoreNavGS(bar);return;}
    GSUNavState *state=beginNavGS(bar);
    for(UIView *branch in bar.subviews){
        // Only the EXISTING native background. _UINavigationBarContentView,
        // 42/65x44 button hit areas, titles, images and masks are untouched.
        if(![branch isKindOfClass:NSClassFromString(@"_UIBarBackground")])continue;
        trackNavGS(branch,bar);scanNavMaterialGS(branch,branch,bar,&state,8);
    }
    pruneNavGS(bar,state);
}
static BOOL photoNavContextGS(UIView *button){
    if(![bundle isEqual:@"com.apple.mobileslideshow"] || ancestorGS(button,UINavigationBar.class))return NO;
    for(UIView *p=button.superview;p;p=p.superview){
        if([p isKindOfClass:NSClassFromString(@"_PXUIScrollView")] ||
           [p isKindOfClass:NSClassFromString(@"MTKView")] ||
           [p isKindOfClass:NSClassFromString(@"PXGView")])return YES;
    }
    return NO;
}
static void scanPhotoNavGS(UIView *view,UIView *button,GSUNavState *__strong *state,NSInteger depth){
    if(!view || depth<=0 || view.hidden || view.alpha<.02)return;
    if([view isKindOfClass:NSClassFromString(@"_UISystemBackgroundView")]){
        trackNavGS(view,button);scanNavMaterialGS(view,view,button,state,8);return;
    }
    if(view!=button && ([view isKindOfClass:UIControl.class] || [view isKindOfClass:UILabel.class] ||
        [view isKindOfClass:UIImageView.class] || [view isKindOfClass:UIVisualEffectView.class]))return;
    for(UIView *child in view.subviews)scanPhotoNavGS(child,button,state,depth-1);
}
static void renderPhotoNavGS(UIView *button){
    if(![button isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")] ||
        !photoNavContextGS(button) || !GSOn(@"Navigation") || !navVisibleGS(button)){restoreNavGS(button);return;}
    GSUNavState *state=beginNavGS(button);scanPhotoNavGS(button,button,&state,8);pruneNavGS(button,state);
}
static void queueNavGS(UIView *owner){
    if(!owner || objc_getAssociatedObject(owner,&navQueuedKey))return;
    objc_setAssociatedObject(owner,&navQueuedKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UIView *weakOwner=owner;
    dispatch_async(dispatch_get_main_queue(),^{
        UIView *v=weakOwner;if(!v)return;
        if([v isKindOfClass:UINavigationBar.class])renderNavGS((UINavigationBar *)v);
        else renderPhotoNavGS(v);
        objc_setAssociatedObject(v,&navQueuedKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    });
}
static void navGS(UIView *view){
    if(!view)return;
    UIView *photo=ancestorGS(view,NSClassFromString(@"PXCuratedLibraryOverlayButton"));
    UIView *owner=photo ?: ancestorGS(view,UINavigationBar.class);
    trackNavGS(view,owner); // also queues the OLD owner after reuse/reparent
    if(!owner)return;
    NSHashTable<UIView *> *owners=navManagedGS();
    if(![owners containsObject:owner])[owners addObject:owner];
    queueNavGS(owner);
}
