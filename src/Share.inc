// Native-material-only ShareSheet. Directly mutates verified native
// UIVisualEffectView instances (outer sheet, nested _UIActivityContentCollectionView,
// share navigation _UIBarBackground, and action cell _UISystemBackgroundView)
// without inserting overlays, hiding native layers, or replacing presentation.
#include "ShareLayout.inc"
#include "ShareGeometry.inc"
@class GSUShareMaterial;
static void releaseShareMaterialGS(GSUShareMaterial *material);
static void queueShareGS(UIView *owner);
@interface GSUShareMaterial : NSObject
@property(nonatomic,weak) UIView *owner;
@property(nonatomic,weak) UIView *root;
@property(nonatomic,weak) UIView *parent;
@property(nonatomic,weak) UIView *rootParent;
@property(nonatomic,weak) UIVisualEffectView *view;
@property(nonatomic,strong) UIVisualEffect *original;
@property(nonatomic,strong) UIVisualEffect *applied;
@property(nonatomic) BOOL seen;
@end
@implementation GSUShareMaterial
@end
@interface GSUShareState : NSObject
@property(nonatomic,weak) UIView *parent;
@property(nonatomic,weak) UIWindow *window;
@property(nonatomic,strong) NSMutableArray<GSUShareMaterial *> *materials;
@end
@implementation GSUShareState
- (void)dealloc {
    NSArray<GSUShareMaterial *> *list=[_materials copy];
    if(NSThread.isMainThread){for(GSUShareMaterial *m in list)releaseShareMaterialGS(m);}
    else if(list.count){dispatch_async(dispatch_get_main_queue(),^{for(GSUShareMaterial *m in list)releaseShareMaterialGS(m);});}
}
@end
static NSHashTable<UIView *> *shareManagedGS(void){
    static NSHashTable<UIView *> *owners;static dispatch_once_t once;
    dispatch_once(&once,^{owners=[NSHashTable weakObjectsHashTable];});
    return owners;
}
static void releaseShareMaterialGS(GSUShareMaterial *material){
    UIVisualEffectView *view=material.view;
    if(view && view.effect==material.applied && view.effect!=material.original){
        [UIView performWithoutAnimation:^{view.effect=material.original;}];
    }
    if(view && objc_getAssociatedObject(view,&shareMaterialKey)==material)
        objc_setAssociatedObject(view,&shareMaterialKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    material.view=nil;material.owner=nil;material.root=nil;
    material.parent=nil;material.rootParent=nil;material.original=nil;material.applied=nil;
}
static void restoreShareGS(UIView *owner){
    if(!owner)return;
    GSUShareState *state=objc_getAssociatedObject(owner,&shareStateKey);
    for(GSUShareMaterial *m in state.materials)releaseShareMaterialGS(m);
    [state.materials removeAllObjects];
    objc_setAssociatedObject(owner,&shareStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static GSUShareState *beginShareGS(UIView *owner){
    GSUShareState *state=objc_getAssociatedObject(owner,&shareStateKey);
    if(state && (state.parent!=owner.superview || state.window!=owner.window)){restoreShareGS(owner);state=nil;}
    for(GSUShareMaterial *m in state.materials)m.seen=NO;
    return state;
}
static void pruneShareGS(UIView *owner,GSUShareState *state){
    for(NSUInteger i=state.materials.count;i>0;i--){
        GSUShareMaterial *m=state.materials[i-1];
        if(!m.seen){releaseShareMaterialGS(m);[state.materials removeObjectAtIndex:i-1];}
    }
    if(state && !state.materials.count)objc_setAssociatedObject(owner,&shareStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void applyShareMaterialGS(UIVisualEffectView *view,UIView *root,UIView *owner,GSUShareState *__strong *state){
    if(!sharePureEffectGS(view))return;
    GSUShareMaterial *m=objc_getAssociatedObject(view,&shareMaterialKey);
    if(m && m.owner && m.owner!=owner){
        // Another active owner (e.g. content VC or action cell) already owns this exact view.
        if(m.view==view && m.parent==view.superview)return;
        releaseShareMaterialGS(m);m=nil;
    }else if(m && (m.root!=root || m.parent!=view.superview || m.rootParent!=root.superview)){
        releaseShareMaterialGS(m);m=nil;
    }
    UIVisualEffect *current=view.effect;
    if(![current isKindOfClass:UIBlurEffect.class])return;
    if(!*state){
        *state=[GSUShareState new];(*state).parent=owner.superview;(*state).window=owner.window;
        (*state).materials=[NSMutableArray array];
        objc_setAssociatedObject(owner,&shareStateKey,*state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if(!m){
        m=[GSUShareMaterial new];m.view=view;m.owner=owner;m.root=root;
        m.parent=view.superview;m.rootParent=root.superview;m.original=current;
        objc_setAssociatedObject(view,&shareMaterialKey,m,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [(*state).materials addObject:m];
    }else if(current!=m.applied){
        m.original=current;
    }
    m.seen=YES;
    if(current==m.applied)return;
    UIBlurEffect *replacement=gsNativeBlurEffectGS();
    if(current!=replacement)[UIView performWithoutAnimation:^{view.effect=replacement;}];
    m.applied=view.effect;
}
#include "ShareActions.inc"
static void shareScanHostGS(UIView *view,UIView *owner,GSUShareState *__strong *state,NSInteger depth,NSInteger *budget){
    if(!view || depth<=0 || --*budget<0 || view.hidden || view.alpha<.02 || shareRemoteGS(view))return;
    if(shareNativeGroupGS(view))return; // Action cells manage their own _UISystemBackgroundView.
    if([view isKindOfClass:UIVisualEffectView.class]){
        if(shareVisibleGS(view))applyShareMaterialGS((UIVisualEffectView *)view,view,owner,state);
        // Never descend into effect contentView foreground/vibrancy layers.
        return;
    }
    if([view isKindOfClass:UIControl.class] || [view isKindOfClass:UILabel.class] || [view isKindOfClass:UIImageView.class])return;
    // Allow descending into known ShareSheet structural containers and nested
    // _UIActivityContentCollectionView layers observed in device hierarchies.
    BOOL container=(view==owner) || shareNativeListGS(view) ||
        shareClassGS(view,@"_UIBarBackground") ||
        [view isKindOfClass:UINavigationBar.class] ||
        shareClassGS(view,@"UILayoutContainerView") ||
        shareClassGS(view,@"UINavigationTransitionView") ||
        shareClassGS(view,@"UIViewControllerWrapperView") ||
        view.class==UIView.class;
    if(!container)return;
    for(UIView *child in view.subviews){
        if(*budget<=0)break;
        shareScanHostGS(child,owner,state,depth-1,budget);
    }
}
static void renderShareOwnerGS(UIView *owner){
    if(shareNativeGroupGS(owner)){renderShareCellGS((UICollectionViewCell *)owner);return;}
    if(!owner.window || !GSOn(@"Share") || !shareVisibleGS(owner)){restoreShareGS(owner);return;}
    GSUShareState *state=beginShareGS(owner);
    NSInteger budget=128;
    shareScanHostGS(owner,owner,&state,8,&budget);
    pruneShareGS(owner,state);
}
static void queueShareGS(UIView *owner){
    if(!owner || objc_getAssociatedObject(owner,&shareQueuedKey))return;
    objc_setAssociatedObject(owner,&shareQueuedKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UIView *weakOwner=owner;
    dispatch_async(dispatch_get_main_queue(),^{
        UIView *v=weakOwner;if(!v)return;
        renderShareOwnerGS(v);
        objc_setAssociatedObject(v,&shareQueuedKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    });
}
static void shareDetachGS(UIViewController *vc){
    UIView *body=vc.viewIfLoaded;
    if(body && !body.window)restoreShareGS(body);
}
static void shareHostGS(UIViewController *vc){
    UIView *body=vc.viewIfLoaded;
    if(!body)return;
    if(!GSOn(@"Share") || !body.window || vc.isBeingDismissed){restoreShareGS(body);return;}
    NSHashTable<UIView *> *owners=shareManagedGS();
    if(![owners containsObject:body])[owners addObject:body];
    queueShareGS(body);
}
static void shareActivityGS(UIActivityViewController *vc){
    UIView *body=vc.viewIfLoaded;
    if(!body)return;
    if(!GSOn(@"Share") || !body.window || vc.isBeingDismissed){restoreShareGS(body);return;}
    NSHashTable<UIView *> *owners=shareManagedGS();
    if(![owners containsObject:body])[owners addObject:body];
    queueShareGS(body);
}
static void shareSettingsChangedGS(void){
    for(UIView *owner in shareManagedGS().allObjects)queueShareGS(owner);
}
