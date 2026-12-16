// Navigation bar (global across all apps):
// 1. Keep _UIBarBackground full-width GlassPlatter (iOS 17 backgroundEffects + .effect).
// 2. Add GlassPlatter pills/circles to all visible navigation bar buttons (_UIButtonBarButton)
//    computed from real foreground label/image bounds (never oversized touch rects, never offscreen).
// 3. Replace existing native blur inside _UISystemBackgroundView / PXCuratedLibraryOverlayButton
//    whether floating over scroll content or hosted inside UINavigationBar.
@class GSUNavMaterial;
static void navGS(UIView *view);
static void queueNavGS(UIView *owner);
static void releaseNavMaterialGS(GSUNavMaterial *material);

@interface UIVisualEffectView (GSUBackgroundEffects)
@property(nonatomic,copy) NSArray<UIVisualEffect *> *backgroundEffects;
@end

@interface GSUNavMaterial : NSObject
@property(nonatomic,weak) UIView *owner;
@property(nonatomic,weak) UIView *host;
@property(nonatomic,weak) UIVisualEffectView *view;
@property(nonatomic,strong) UIVisualEffect *originalEffect;
@property(nonatomic,copy) NSArray<UIVisualEffect *> *originalBgEffects;
@property(nonatomic) BOOL usedBgEffects;
@property(nonatomic) BOOL seen;
@end
@implementation GSUNavMaterial
@end

@interface GSUNavButtonPlatter : NSObject
@property(nonatomic,weak) UIView *host;
@property(nonatomic) BOOL seen;
@end
@implementation GSUNavButtonPlatter
@end

@interface GSUNavState : NSObject
@property(nonatomic,weak) UIView *parent;
@property(nonatomic,weak) UIWindow *window;
@property(nonatomic,strong) NSMutableArray<GSUNavMaterial *> *materials;
@property(nonatomic,strong) NSMutableArray<GSUNavButtonPlatter *> *buttons;
@end
@implementation GSUNavState
- (void)dealloc {
    NSArray<GSUNavMaterial *> *mlist=[_materials copy];
    NSArray<GSUNavButtonPlatter *> *blist=[_buttons copy];
    void (^cleanup)(void)=^{
        for(GSUNavMaterial *m in mlist)releaseNavMaterialGS(m);
        for(GSUNavButtonPlatter *b in blist)if(b.host)GSPlatterRemove(b.host);
    };
    if(NSThread.isMainThread)cleanup();
    else if(mlist.count || blist.count)dispatch_async(dispatch_get_main_queue(),cleanup);
}
@end

@interface GSUNavOwner : NSObject
@property(nonatomic,weak) UIView *view;
@end
@implementation GSUNavOwner
@end

static char navStateKey,navQueuedKey,navOwnerKey,navMaterialKey,navBreakerKey;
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
static BOOL navArrayHasBlurGS(NSArray<UIVisualEffect *> *arr){
    for(UIVisualEffect *e in arr)if([e isKindOfClass:UIBlurEffect.class])return YES;
    return NO;
}
static void releaseNavMaterialGS(GSUNavMaterial *m){
    UIVisualEffectView *v=m.view;
    if(v){
        [UIView performWithoutAnimation:^{
            if(m.usedBgEffects && [v respondsToSelector:@selector(setBackgroundEffects:)]){
                if(!v.backgroundEffects.count && m.originalBgEffects.count)v.backgroundEffects=m.originalBgEffects;
            }else if(!v.effect && m.originalEffect){
                v.effect=m.originalEffect;
            }
        }];
        if(objc_getAssociatedObject(v,&navMaterialKey)==m)
            objc_setAssociatedObject(v,&navMaterialKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if(m.host)GSPlatterRemove(m.host);
    m.view=nil;m.owner=nil;m.host=nil;m.originalEffect=nil;m.originalBgEffects=nil;
}
static void restoreNavGS(UIView *owner){
    GSUNavState *state=objc_getAssociatedObject(owner,&navStateKey);
    for(GSUNavMaterial *m in state.materials)releaseNavMaterialGS(m);
    [state.materials removeAllObjects];
    for(GSUNavButtonPlatter *b in state.buttons)if(b.host)GSPlatterRemove(b.host);
    [state.buttons removeAllObjects];
    objc_setAssociatedObject(owner,&navStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static GSUNavState *ensureNavStateGS(UIView *owner,GSUNavState *__strong *state){
    if(!*state){
        *state=[GSUNavState new];
        (*state).parent=owner.superview;
        (*state).window=owner.window;
        (*state).materials=[NSMutableArray array];
        (*state).buttons=[NSMutableArray array];
        objc_setAssociatedObject(owner,&navStateKey,*state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return *state;
}
static void applyNavPlatterGS(UIVisualEffectView *vev,UIView *host,UIView *owner,CGFloat radius,GSUNavState *__strong *state,NSUInteger *hits){
    GSUNavMaterial *m=objc_getAssociatedObject(vev,&navMaterialKey);
    if(m && (m.owner!=owner || m.host!=host)){releaseNavMaterialGS(m);m=nil;}
    BOOL hasDirectBlur=[vev.effect isKindOfClass:UIBlurEffect.class];
    BOOL supportsBg=[vev respondsToSelector:@selector(backgroundEffects)] && [vev respondsToSelector:@selector(setBackgroundEffects:)];
    NSArray<UIVisualEffect *> *bgArr=supportsBg?vev.backgroundEffects:nil;
    BOOL hasBgBlur=navArrayHasBlurGS(bgArr);
    if(!m && !hasDirectBlur && !hasBgBlur)return;
    ensureNavStateGS(owner,state);
    if(!m){
        m=[GSUNavMaterial new];m.view=vev;m.owner=owner;m.host=host;
        if(hasBgBlur){m.usedBgEffects=YES;m.originalBgEffects=bgArr;}
        else{m.usedBgEffects=NO;m.originalEffect=vev.effect;}
        objc_setAssociatedObject(vev,&navMaterialKey,m,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [(*state).materials addObject:m];
    }else{
        if(hasBgBlur)m.originalBgEffects=bgArr;
        else if(hasDirectBlur)m.originalEffect=vev.effect;
    }
    m.seen=YES;
    if(hits)(*hits)++;
    if(m.usedBgEffects && supportsBg && vev.backgroundEffects.count){
        [UIView performWithoutAnimation:^{vev.backgroundEffects=@[];}];
    }else if(!m.usedBgEffects && vev.effect){
        [UIView performWithoutAnimation:^{vev.effect=nil;}];
    }
    GSPlatterApply(host,host.bounds,radius,25.0,85.0,65.0,radius>0?55.0:0.0);
    trackNavGS(vev,owner);
}
static void scanNavMaterialGS(UIView *view,UIView *host,UIView *owner,CGFloat radius,GSUNavState *__strong *state,NSInteger depth,NSUInteger *hits,NSMutableArray<NSString *> *seen){
    if(!view || depth<=0 || view.hidden || view.alpha<.02 || gsIsPlatterViewGS(view))return;
    if([view isKindOfClass:UIVisualEffectView.class]){
        UIVisualEffectView *vev=(UIVisualEffectView *)view;
        if(seen && seen.count<8){
            NSUInteger bgCnt=[vev respondsToSelector:@selector(backgroundEffects)]?vev.backgroundEffects.count:0;
            [seen addObject:[NSString stringWithFormat:@"vev(e=%@,bg=%lu)",vev.effect?@"1":@"0",(unsigned long)bgCnt]];
        }
        if(navVisibleGS(view))applyNavPlatterGS(vev,host,owner,radius,state,hits);
        return;
    }
    if([view isKindOfClass:UIControl.class] || [view isKindOfClass:UILabel.class] ||
       [view isKindOfClass:UIImageView.class] || [view isKindOfClass:UITextField.class])return;
    for(UIView *child in view.subviews)scanNavMaterialGS(child,host,owner,radius,state,depth-1,hits,seen);
}
// GS_NAV_BUTTON_GEOMETRY_BEGIN
static CGRect gsNavButtonPlatterRectGS(CGRect content,CGRect barInHost,BOOL hasLabel){
    if(!navRectGS(content) || content.size.width<4.0 || content.size.height<4.0)return CGRectZero;
    CGFloat w,h;
    if(hasLabel){
        CGFloat maxW=MAX(60.0,barInHost.size.width*0.46);
        w=MIN(MAX(content.size.width+22.0,44.0),maxW);
        h=MIN(MAX(content.size.height+12.0,34.0),38.0);
    }else{
        CGFloat d=MIN(MAX(MAX(content.size.width,content.size.height)+14.0,34.0),38.0);
        w=d;h=d;
    }
    CGFloat x=CGRectGetMidX(content)-w*0.5;
    CGFloat y=CGRectGetMidY(content)-h*0.5;
    if(navRectGS(barInHost) && barInHost.size.width>80.0){
        CGFloat minX=CGRectGetMinX(barInHost)+8.0;
        CGFloat maxX=CGRectGetMaxX(barInHost)-8.0-w;
        if(maxX>=minX)x=MIN(MAX(x,minX),maxX);
    }
    return CGRectMake(x,y,w,h);
}
// GS_NAV_BUTTON_GEOMETRY_END
static void collectNavButtonContentGS(UIView *v,UIView *host,NSInteger depth,CGRect *box,BOOL *hasLabel,BOOL *hasNativeBg){
    if(!v || depth<=0 || v.hidden || v.alpha<.02 || gsIsPlatterViewGS(v))return;
    if([v isKindOfClass:NSClassFromString(@"_UISystemBackgroundView")] || [v isKindOfClass:UIVisualEffectView.class]){
        *hasNativeBg=YES;return;
    }
    if([v isKindOfClass:UILabel.class]){
        UILabel *lb=(UILabel *)v;
        if(lb.text.length || lb.attributedText.length){
            CGRect r=[lb convertRect:lb.bounds toView:host];
            if(navRectGS(r)){*box=CGRectIsEmpty(*box)?r:CGRectUnion(*box,r);*hasLabel=YES;}
        }
        return;
    }
    if([v isKindOfClass:UIImageView.class]){
        UIImageView *iv=(UIImageView *)v;
        if(iv.image){
            CGRect r=[iv convertRect:iv.bounds toView:host];
            if(navRectGS(r) && r.size.width>=4 && r.size.height>=4 && r.size.width<=60 && r.size.height<=44){
                *box=CGRectIsEmpty(*box)?r:CGRectUnion(*box,r);
            }
        }
        return;
    }
    for(UIView *child in v.subviews)collectNavButtonContentGS(child,host,depth-1,box,hasLabel,hasNativeBg);
}
static void recordNavButtonHostGS(UIView *host,UIView *owner,GSUNavState *__strong *state){
    ensureNavStateGS(owner,state);
    for(GSUNavButtonPlatter *bp in (*state).buttons){
        if(bp.host==host){bp.seen=YES;return;}
    }
    GSUNavButtonPlatter *bp=[GSUNavButtonPlatter new];
    bp.host=host;bp.seen=YES;
    [(*state).buttons addObject:bp];
}
static void applyNavButtonGS(UIView *btn,UINavigationBar *bar,GSUNavState *__strong *state,NSUInteger *btnHits){
    if(!btn || !navVisibleGS(btn) || btn.bounds.size.width<16 || btn.bounds.size.height<16)return;
    // Skip search bars, segmented controls, and text fields embedded in navigation bars.
    if([btn isKindOfClass:UISearchBar.class] || [btn isKindOfClass:UISegmentedControl.class] || [btn isKindOfClass:UITextField.class])return;
    CGRect box=CGRectZero;BOOL hasLabel=NO,hasNativeBg=NO;
    collectNavButtonContentGS(btn,btn,6,&box,&hasLabel,&hasNativeBg);
    if(hasNativeBg){
        // Native pill/circle button inside navigation bar (e.g. Photos album Select/More):
        // replace its existing _UISystemBackgroundView / UIVisualEffectView in-place.
        NSUInteger matHits=0;
        for(UIView *sub in btn.subviews){
            if([sub isKindOfClass:NSClassFromString(@"_UISystemBackgroundView")]){
                CGFloat r=MIN(sub.bounds.size.width,sub.bounds.size.height)*0.5;
                trackNavGS(sub,bar);
                scanNavMaterialGS(sub,sub,bar,r,state,6,&matHits,nil);
            }
        }
        if(!matHits){
            CGFloat r=MIN(btn.bounds.size.width,btn.bounds.size.height)*0.5;
            scanNavMaterialGS(btn,btn,bar,r,state,6,&matHits,nil);
        }
        if(matHits){if(btnHits)(*btnHits)++;return;}
    }
    if(CGRectIsEmpty(box))return;
    CGRect barInBtn=[bar convertRect:bar.bounds toView:btn];
    CGRect target=gsNavButtonPlatterRectGS(box,barInBtn,hasLabel);
    if(!navRectGS(target))return;
    if(btn.clipsToBounds)btn.clipsToBounds=NO;
    GSPlatterApply(btn,target,target.size.height*0.5,24.0,85.0,68.0,55.0);
    recordNavButtonHostGS(btn,bar,state);
    trackNavGS(btn,bar);
    if(btnHits)(*btnHits)++;
}
static void scanNavButtonsGS(UIView *view,UINavigationBar *bar,GSUNavState *__strong *state,NSInteger depth,NSUInteger *btnHits){
    if(!view || depth<=0 || view.hidden || view.alpha<.02 || gsIsPlatterViewGS(view))return;
    if([view isKindOfClass:NSClassFromString(@"_UIBarBackground")] || [view isKindOfClass:UISearchBar.class] || [view isKindOfClass:UISegmentedControl.class])return;
    if([view isKindOfClass:NSClassFromString(@"_UIButtonBarButton")] ||
       [view isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")]){
        applyNavButtonGS(view,bar,state,btnHits);
        return;
    }
    // Generic custom UIButton placed directly inside a bar stack view.
    if([view isKindOfClass:UIButton.class] && [view.superview isKindOfClass:NSClassFromString(@"_UIButtonBarStackView")]){
        applyNavButtonGS(view,bar,state,btnHits);
        return;
    }
    for(UIView *child in view.subviews)scanNavButtonsGS(child,bar,state,depth-1,btnHits);
}
static GSUNavState *beginNavGS(UIView *owner){
    GSUNavState *state=objc_getAssociatedObject(owner,&navStateKey);
    if(state && (state.parent!=owner.superview || state.window!=owner.window)){restoreNavGS(owner);state=nil;}
    for(GSUNavMaterial *m in state.materials)m.seen=NO;
    for(GSUNavButtonPlatter *b in state.buttons)b.seen=NO;
    return state;
}
static void pruneNavGS(UIView *owner,GSUNavState *state){
    if(!state)return;
    NSMutableArray<GSUNavMaterial *> *keptM=[NSMutableArray array];
    for(GSUNavMaterial *m in state.materials){
        if(m.seen && m.view && m.view.window==owner.window && m.owner==owner)[keptM addObject:m];
        else releaseNavMaterialGS(m);
    }
    state.materials=keptM;
    NSMutableArray<GSUNavButtonPlatter *> *keptB=[NSMutableArray array];
    for(GSUNavButtonPlatter *b in state.buttons){
        if(b.seen && b.host && b.host.window==owner.window)[keptB addObject:b];
        else if(b.host)GSPlatterRemove(b.host);
    }
    state.buttons=keptB;
    if(!keptM.count && !keptB.count)objc_setAssociatedObject(owner,&navStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void renderNavGS(UINavigationBar *bar){
    if(!bar || !GSOn(@"Navigation") || shareBranch(bar) || !navVisibleGS(bar)){restoreNavGS(bar);return;}
    if(!gsCircuitCheckGS(bar,&navBreakerKey,90,1.0,@"nav")){restoreNavGS(bar);return;}
    GSUNavState *state=beginNavGS(bar);
    NSUInteger hits=0,bgCount=0,btnHits=0;
    NSMutableArray<NSString *> *seen=GSDiagOn()?[NSMutableArray array]:nil;
    for(UIView *branch in bar.subviews){
        if([branch isKindOfClass:NSClassFromString(@"_UIBarBackground")]){
            bgCount++;
            trackNavGS(branch,bar);
            scanNavMaterialGS(branch,branch,bar,0.0,&state,8,&hits,seen);
        }else if([branch isKindOfClass:NSClassFromString(@"_UINavigationBarContentView")]){
            scanNavButtonsGS(branch,bar,&state,6,&btnHits);
        }
    }
    pruneNavGS(bar,state);
    if(GSDiagOn()){
        GSLog(@"nav",(hits || btnHits)?@"platter-applied":(bgCount?@"no-blur-in-bg":@"no-bar-bg"),
            [NSString stringWithFormat:@"bg=%lu bgHits=%lu btnHits=%lu seen=[%@]",(unsigned long)bgCount,(unsigned long)hits,(unsigned long)btnHits,[seen componentsJoinedByString:@","]]);
    }
}
static void scanPhotoNavGS(UIView *view,UIView *button,GSUNavState *__strong *state,NSInteger depth,NSUInteger *hits,NSMutableArray<NSString *> *seen){
    if(!view || depth<=0 || view.hidden || view.alpha<.02 || gsIsPlatterViewGS(view))return;
    if([view isKindOfClass:NSClassFromString(@"_UISystemBackgroundView")]){
        CGFloat r=MIN(view.bounds.size.width,view.bounds.size.height)*0.5;
        trackNavGS(view,button);
        scanNavMaterialGS(view,view,button,r,state,8,hits,seen);
        return;
    }
    if(view!=button && ([view isKindOfClass:UIControl.class] || [view isKindOfClass:UILabel.class] ||
        [view isKindOfClass:UIImageView.class] || [view isKindOfClass:UIVisualEffectView.class]))return;
    for(UIView *child in view.subviews)scanPhotoNavGS(child,button,state,depth-1,hits,seen);
}
static void renderPhotoNavGS(UIView *button){
    if(![button isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")] ||
        !GSOn(@"Navigation") || !navVisibleGS(button)){restoreNavGS(button);return;}
    if(!gsCircuitCheckGS(button,&navBreakerKey,90,1.0,@"nav-photo")){restoreNavGS(button);return;}
    GSUNavState *state=beginNavGS(button);
    NSUInteger hits=0;
    NSMutableArray<NSString *> *seen=GSDiagOn()?[NSMutableArray array]:nil;
    scanPhotoNavGS(button,button,&state,8,&hits,seen);
    pruneNavGS(button,state);
    if(GSDiagOn()){
        GSLog(@"nav-photo",hits?@"platter-applied":@"no-blur",
            [NSString stringWithFormat:@"hits=%lu seen=[%@]",(unsigned long)hits,[seen componentsJoinedByString:@","]]);
    }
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
    trackNavGS(view,owner);
    if(!owner)return;
    NSHashTable<UIView *> *owners=navManagedGS();
    if(![owners containsObject:owner])[owners addObject:owner];
    queueNavGS(owner);
}
