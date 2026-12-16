// Navigation bar (global across all apps — welded synchronously, zero delay, zero fallback):
// 1. Weld full-width GlassPlatter directly onto _UIBarBackground (with FlexibleWidth|FlexibleHeight)
//    so it appears on first frame (including large-title state) and never vanishes on scroll/dark mode.
// 2. Weld GlassPlatter pills/circles directly onto _UIButtonBarButton & PXCuratedLibraryOverlayButton
//    using non-hidden foreground bounds (never skipping fading-in text during back transitions).
// 3. Plan 1: Recolor navigation bar buttons (text + icons) to adaptive UIColor.labelColor
//    (pure black in light mode, pure white in dark mode), scoped strictly to nav bar buttons.
@class GSUNavMaterial;
static void navGS(UIView *view);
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
@end
@implementation GSUNavMaterial
@end

@interface GSUNavButtonPlatter : NSObject
@property(nonatomic,weak) UIView *host;
@property(nonatomic) BOOL tinted;
@end
@implementation GSUNavButtonPlatter
@end

@interface GSUNavState : NSObject
@property(nonatomic,weak) UIView *owner;
@property(nonatomic,weak) UIView *barBgHost;
@property(nonatomic,strong) NSMutableArray<GSUNavMaterial *> *materials;
@property(nonatomic,strong) NSMutableArray<GSUNavButtonPlatter *> *buttons;
@end
@implementation GSUNavState
- (void)dealloc {
    NSArray<GSUNavMaterial *> *mlist=[_materials copy];
    NSArray<GSUNavButtonPlatter *> *blist=[_buttons copy];
    UIView *bg=_barBgHost;
    void (^cleanup)(void)=^{
        for(GSUNavMaterial *m in mlist)releaseNavMaterialGS(m);
        for(GSUNavButtonPlatter *b in blist)if(b.host)GSPlatterRemove(b.host);
        if(bg)GSPlatterRemove(bg);
    };
    if(NSThread.isMainThread)cleanup();
    else if(mlist.count || blist.count || bg)dispatch_async(dispatch_get_main_queue(),cleanup);
}
@end

static char navStateKey,navMaterialKey,navBreakerKey;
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
static BOOL shareBranch(UIView *v){
    for(UIResponder *r=v;r;r=r.nextResponder){
        if([r isKindOfClass:UIActivityViewController.class] || [r isKindOfClass:NSClassFromString(@"UIActivityContentViewController")])return YES;
        if([r isKindOfClass:UIWindow.class])break;
    }
    return NO;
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
static void gsNavRestoreLabelColorGS(UIView *v,NSInteger depth){
    if(!v || depth<=0 || gsIsPlatterViewGS(v))return;
    if(v.tintColor && [v.tintColor isEqual:UIColor.labelColor])v.tintColor=nil;
    if([v isKindOfClass:UIButton.class]){
        UIButton *b=(UIButton *)v;
        if([[b titleColorForState:UIControlStateNormal] isEqual:UIColor.labelColor])[b setTitleColor:nil forState:UIControlStateNormal];
        if([[b titleColorForState:UIControlStateHighlighted] isEqual:UIColor.labelColor])[b setTitleColor:nil forState:UIControlStateHighlighted];
    }else if([v isKindOfClass:UILabel.class]){
        UILabel *l=(UILabel *)v;
        if([l.textColor isEqual:UIColor.labelColor])l.textColor=nil;
    }
    for(UIView *c in v.subviews)gsNavRestoreLabelColorGS(c,depth-1);
}
static void restoreNavGS(UIView *owner){
    GSUNavState *state=objc_getAssociatedObject(owner,&navStateKey);
    if(!state)return;
    for(GSUNavMaterial *m in state.materials)releaseNavMaterialGS(m);
    [state.materials removeAllObjects];
    for(GSUNavButtonPlatter *b in state.buttons){
        if(b.host){
            GSPlatterRemove(b.host);
            if(b.tinted)gsNavRestoreLabelColorGS(b.host,6);
        }
    }
    [state.buttons removeAllObjects];
    if(state.barBgHost){GSPlatterRemove(state.barBgHost);state.barBgHost=nil;}
    objc_setAssociatedObject(owner,&navStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static GSUNavState *ensureNavStateGS(UIView *owner){
    GSUNavState *state=objc_getAssociatedObject(owner,&navStateKey);
    if(!state){
        state=[GSUNavState new];
        state.owner=owner;
        state.materials=[NSMutableArray array];
        state.buttons=[NSMutableArray array];
        objc_setAssociatedObject(owner,&navStateKey,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return state;
}
// Suppress native blur inside a view so GlassPlatter never stacks double blur.
static void suppressNavVevGS(UIView *root,UIView *owner,GSUNavState *state,NSInteger depth){
    if(!root || depth<=0 || gsIsPlatterViewGS(root))return;
    if([root isKindOfClass:UIVisualEffectView.class]){
        UIVisualEffectView *vev=(UIVisualEffectView *)root;
        BOOL hasDirectBlur=[vev.effect isKindOfClass:UIBlurEffect.class];
        BOOL supportsBg=[vev respondsToSelector:@selector(backgroundEffects)] && [vev respondsToSelector:@selector(setBackgroundEffects:)];
        NSArray<UIVisualEffect *> *bgArr=supportsBg?vev.backgroundEffects:nil;
        BOOL hasBgBlur=navArrayHasBlurGS(bgArr);
        if(hasDirectBlur || hasBgBlur){
            GSUNavMaterial *m=objc_getAssociatedObject(vev,&navMaterialKey);
            if(!m){
                m=[GSUNavMaterial new];
                m.owner=owner;m.view=vev;m.host=nil;
                objc_setAssociatedObject(vev,&navMaterialKey,m,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
                [state.materials addObject:m];
            }
            if(hasBgBlur){m.usedBgEffects=YES;if(!m.originalBgEffects)m.originalBgEffects=bgArr;}
            else if(hasDirectBlur){m.usedBgEffects=NO;if(!m.originalEffect)m.originalEffect=vev.effect;}
            [UIView performWithoutAnimation:^{
                if(m.usedBgEffects && [vev respondsToSelector:@selector(setBackgroundEffects:)]){
                    if(vev.backgroundEffects.count)vev.backgroundEffects=@[];
                }
                if(vev.effect)vev.effect=nil;
            }];
        }
        return;
    }
    for(UIView *c in root.subviews)suppressNavVevGS(c,owner,state,depth-1);
}
// Plan 1: Adaptive black/white (labelColor) for navigation bar buttons (text + icons).
static void gsNavApplyLabelColorGS(UIView *v,NSInteger depth){
    if(!v || depth<=0 || gsIsPlatterViewGS(v))return;
    UIColor *fg=UIColor.labelColor;
    if(!v.tintColor || ![v.tintColor isEqual:fg])v.tintColor=fg;
    if([v isKindOfClass:UIButton.class]){
        UIButton *b=(UIButton *)v;
        if(![[b titleColorForState:UIControlStateNormal] isEqual:fg])[b setTitleColor:fg forState:UIControlStateNormal];
        if(![[b titleColorForState:UIControlStateHighlighted] isEqual:fg])[b setTitleColor:fg forState:UIControlStateHighlighted];
    }else if([v isKindOfClass:UILabel.class]){
        UILabel *l=(UILabel *)v;
        if(!l.textColor || ![l.textColor isEqual:fg])l.textColor=fg;
    }else if([v isKindOfClass:UIImageView.class]){
        UIImageView *iv=(UIImageView *)v;
        if(!iv.tintColor || ![iv.tintColor isEqual:fg])iv.tintColor=fg;
    }
    for(UIView *c in v.subviews)gsNavApplyLabelColorGS(c,depth-1);
}
// Compute tight foreground content rect inside a nav button (does NOT skip fading-in alpha<0.02
// labels/images so pop transitions never render half-width capsules).
static void gsNavContentBoxGS(UIView *v,UIView *btn,NSInteger depth,CGRect *box,BOOL *hasLabel,BOOL *hasNativeBg){
    if(!v || depth<=0 || v.hidden || gsIsPlatterViewGS(v))return;
    if([v isKindOfClass:NSClassFromString(@"_UISystemBackgroundView")] || [v isKindOfClass:UIVisualEffectView.class]){
        *hasNativeBg=YES;return;
    }
    if([v isKindOfClass:UILabel.class]){
        UILabel *l=(UILabel *)v;
        if(l.text.length || l.attributedText.length){
            CGRect r=[l convertRect:l.bounds toView:btn];
            if(navRectGS(r) && r.size.width>1 && r.size.height>1){
                *box=CGRectIsEmpty(*box)?r:CGRectUnion(*box,r);
                *hasLabel=YES;
            }
        }
        return;
    }
    if([v isKindOfClass:UIImageView.class]){
        UIImageView *iv=(UIImageView *)v;
        if(iv.image){
            CGRect r=[iv convertRect:iv.bounds toView:btn];
            if(navRectGS(r) && r.size.width>1 && r.size.height>1){
                *box=CGRectIsEmpty(*box)?r:CGRectUnion(*box,r);
            }
        }
        return;
    }
    for(UIView *c in v.subviews)gsNavContentBoxGS(c,btn,depth-1,box,hasLabel,hasNativeBg);
}
static CGRect gsNavButtonPlatterRectGS(CGRect contentBox,CGRect barBoundsInBtn,BOOL hasLabel){
    if(!navRectGS(contentBox))return CGRectZero;
    CGFloat minH=36.0;
    CGFloat h=MAX(minH,MIN(40.0,ceil(contentBox.size.height+12.0)));
    CGFloat w;
    if(!hasLabel && contentBox.size.width<=contentBox.size.height+8.0){
        w=h;
    }else{
        w=MAX(h,ceil(contentBox.size.width+22.0));
    }
    CGFloat cx=CGRectGetMidX(contentBox);
    CGFloat cy=CGRectGetMidY(contentBox);
    CGFloat x=round(cx-w*0.5);
    CGFloat y=round(cy-h*0.5);
    if(navRectGS(barBoundsInBtn)){
        CGFloat minX=CGRectGetMinX(barBoundsInBtn)+6.0;
        CGFloat maxX=CGRectGetMaxX(barBoundsInBtn)-6.0;
        if(w>(maxX-minX))w=MAX(h,maxX-minX);
        if(x<minX)x=minX;
        if(x+w>maxX)x=maxX-w;
    }
    return CGRectMake(x,y,w,h);
}
static void recordNavButtonHostGS(UIView *host,GSUNavState *state,BOOL tinted){
    for(GSUNavButtonPlatter *b in state.buttons){
        if(b.host==host){if(tinted)b.tinted=YES;return;}
    }
    GSUNavButtonPlatter *b=[GSUNavButtonPlatter new];
    b.host=host;b.tinted=tinted;
    [state.buttons addObject:b];
}
static void applyBarBgGS(UIView *bg,UINavigationBar *bar,GSUNavState *state){
    if(!bg || !bar || !navRectGS(bg.bounds) || bg.bounds.size.width<20 || bg.bounds.size.height<20)return;
    suppressNavVevGS(bg,bar,state,6);
    UIView *glass=GSPlatterApply(bg,bg.bounds,0.0,22.0,75.0,58.0,45.0);
    if(glass)glass.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    state.barBgHost=bg;
}
static void applyNavButtonGS(UIView *btn,UINavigationBar *bar,GSUNavState *state){
    if(!btn || !bar || btn.hidden || !navRectGS(btn.bounds) || btn.bounds.size.width<8 || btn.bounds.size.height<8)return;
    BOOL isPhotoOverlay=[btn isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")];
    CGRect box=CGRectZero;BOOL hasLabel=NO,hasNativeBg=NO;
    gsNavContentBoxGS(btn,btn,6,&box,&hasLabel,&hasNativeBg);
    if(!isPhotoOverlay)gsNavApplyLabelColorGS(btn,6);
    if(hasNativeBg){
        suppressNavVevGS(btn,bar,state,6);
        UIView *sysBg=nil;
        for(UIView *c in btn.subviews){
            if([c isKindOfClass:NSClassFromString(@"_UISystemBackgroundView")]){sysBg=c;break;}
        }
        UIView *targetHost=sysBg ?: btn;
        if(navRectGS(targetHost.bounds) && targetHost.bounds.size.width>=16 && targetHost.bounds.size.height>=16){
            CGFloat r=MIN(targetHost.bounds.size.width,targetHost.bounds.size.height)*0.5;
            if(targetHost.clipsToBounds)targetHost.clipsToBounds=NO;
            GSPlatterApply(targetHost,targetHost.bounds,r,24.0,85.0,68.0,55.0);
            recordNavButtonHostGS(targetHost,state,!isPhotoOverlay);
            return;
        }
    }
    if(CGRectIsEmpty(box))return;
    CGRect barInBtn=[bar convertRect:bar.bounds toView:btn];
    CGRect target=gsNavButtonPlatterRectGS(box,barInBtn,hasLabel);
    if(!navRectGS(target))return;
    if(btn.clipsToBounds)btn.clipsToBounds=NO;
    GSPlatterApply(btn,target,target.size.height*0.5,24.0,85.0,68.0,55.0);
    recordNavButtonHostGS(btn,state,!isPhotoOverlay);
}
static void scanNavButtonsGS(UIView *view,UINavigationBar *bar,GSUNavState *state,NSInteger depth){
    if(!view || depth<=0 || view.hidden || gsIsPlatterViewGS(view))return;
    if([view isKindOfClass:NSClassFromString(@"_UIBarBackground")] || [view isKindOfClass:UISearchBar.class] || [view isKindOfClass:UISegmentedControl.class])return;
    if([view isKindOfClass:NSClassFromString(@"_UIButtonBarButton")] ||
       [view isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")]){
        applyNavButtonGS(view,bar,state);
        return;
    }
    if([view isKindOfClass:UIButton.class] && [view.superview isKindOfClass:NSClassFromString(@"_UIButtonBarStackView")]){
        applyNavButtonGS(view,bar,state);
        return;
    }
    for(UIView *child in view.subviews)scanNavButtonsGS(child,bar,state,depth-1);
}
static void renderPhotoNavGS(UIView *button){
    if(![button isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")])return;
    if(!GSOn(@"Navigation")){restoreNavGS(button);return;}
    if(!button.window || !navRectGS(button.bounds))return;
    if(!gsCircuitCheckGS(button,&navBreakerKey,180,1.0,@"nav-photo"))return;
    GSUNavState *state=ensureNavStateGS(button);
    suppressNavVevGS(button,button,state,6);
    UIView *sysBg=nil;
    for(UIView *c in button.subviews){
        if([c isKindOfClass:NSClassFromString(@"_UISystemBackgroundView")]){sysBg=c;break;}
    }
    UIView *host=sysBg ?: button;
    if(navRectGS(host.bounds) && host.bounds.size.width>=16 && host.bounds.size.height>=16){
        CGFloat r=MIN(host.bounds.size.width,host.bounds.size.height)*0.5;
        if(host.clipsToBounds)host.clipsToBounds=NO;
        GSPlatterApply(host,host.bounds,r,24.0,85.0,68.0,55.0);
        recordNavButtonHostGS(host,state,NO);
    }
}
static void renderNavGS(UINavigationBar *bar,UIView *trigger){
    if(!bar)return;
    if(!GSOn(@"Navigation") || shareBranch(bar)){restoreNavGS(bar);return;}
    if(!bar.window)return;
    // Never tear down on circuit-break; only pause redundant writes briefly.
    if(!gsCircuitCheckGS(bar,&navBreakerKey,240,1.0,@"nav"))return;
    GSUNavState *state=ensureNavStateGS(bar);
    // Fast direct path when triggered by _UIBarBackground or _UIButtonBarButton directly.
    if(trigger && [trigger isKindOfClass:NSClassFromString(@"_UIBarBackground")]){
        applyBarBgGS(trigger,bar,state);
        return;
    }
    if(trigger && ([trigger isKindOfClass:NSClassFromString(@"_UIButtonBarButton")] ||
                   [trigger isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")])){
        applyNavButtonGS(trigger,bar,state);
        return;
    }
    for(UIView *branch in bar.subviews){
        if([branch isKindOfClass:NSClassFromString(@"_UIBarBackground")]){
            applyBarBgGS(branch,bar,state);
        }else if([branch isKindOfClass:NSClassFromString(@"_UINavigationBarContentView")]){
            scanNavButtonsGS(branch,bar,state,6);
        }
    }
}
static void navGS(UIView *view){
    if(!view)return;
    UINavigationBar *bar=(UINavigationBar *)ancestorGS(view,UINavigationBar.class);
    if(bar){
        NSHashTable<UIView *> *owners=navManagedGS();
        if(![owners containsObject:bar])[owners addObject:bar];
        renderNavGS(bar,view==bar?nil:view);
        return;
    }
    UIView *photo=ancestorGS(view,NSClassFromString(@"PXCuratedLibraryOverlayButton"));
    if(photo){
        NSHashTable<UIView *> *owners=navManagedGS();
        if(![owners containsObject:photo])[owners addObject:photo];
        renderPhotoNavGS(photo);
    }
}
