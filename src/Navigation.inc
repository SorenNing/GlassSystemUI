// Navigation bar (global across all apps — welded synchronously, zero delay, zero fallback):
// 1. Weld full-width GlassPlatter onto _UIBarBackground (with FlexibleWidth|FlexibleHeight).
// 2. Place all nav button GlassPlatter pills/circles inside a dedicated GSUNavPillsHost
//    inserted in UINavigationBar strictly BETWEEN _UIBarBackground and _UINavigationBarContentView,
//    so button text/icons are physically always above glass and can NEVER be covered.
// 3. Plan 1: Lock navigation bar & button tint/title/text color to adaptive UIColor.labelColor
//    (pure black in light mode, pure white in dark mode) at both layout and setter level
//    so UIKit system blue never flashes back.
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

@interface GSUNavPillsHost : UIView
@end
@implementation GSUNavPillsHost
- (UIView *)hitTest:(__unused CGPoint)point withEvent:(__unused UIEvent *)event { return nil; }
@end

@interface GSUNavButtonPlatter : NSObject
@property(nonatomic,weak) UIView *button;
@property(nonatomic,strong) UIView *pill;
@property(nonatomic) BOOL tinted;
@property(nonatomic) BOOL inBarHost;
@end
@implementation GSUNavButtonPlatter
@end

@interface GSUNavState : NSObject
@property(nonatomic,weak) UIView *owner;
@property(nonatomic,weak) UIView *barBgHost;
@property(nonatomic,strong) GSUNavPillsHost *pillsHost;
@property(nonatomic,strong) NSMutableArray<GSUNavMaterial *> *materials;
@property(nonatomic,strong) NSMutableArray<GSUNavButtonPlatter *> *buttons;
@end
@implementation GSUNavState
- (void)dealloc {
    NSArray<GSUNavMaterial *> *mlist=[_materials copy];
    NSArray<GSUNavButtonPlatter *> *blist=[_buttons copy];
    UIView *bg=_barBgHost;
    UIView *ph=_pillsHost;
    void (^cleanup)(void)=^{
        for(GSUNavMaterial *m in mlist)releaseNavMaterialGS(m);
        for(GSUNavButtonPlatter *b in blist){
            if(b.pill)[b.pill removeFromSuperview];
            if(!b.inBarHost && b.button)GSPlatterRemove(b.button);
        }
        if(ph)[ph removeFromSuperview];
        if(bg)GSPlatterRemove(bg);
    };
    if(NSThread.isMainThread)cleanup();
    else if(mlist.count || blist.count || bg || ph)dispatch_async(dispatch_get_main_queue(),cleanup);
}
@end

static char navStateKey,navMaterialKey,navBreakerKey;
static BOOL gNavRestoringColor=NO;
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
static BOOL gsIsNavButtonScopeGS(UIView *v){
    if(!v || gNavRestoringColor || !GSOn(@"Navigation") || gsIsPlatterViewGS(v))return NO;
    BOOL inBtn=NO;
    UIView *cur=v;
    for(NSInteger i=0;i<8 && cur;i++,cur=cur.superview){
        if([cur isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")])return NO;
        if([cur isKindOfClass:UISearchBar.class] || [cur isKindOfClass:UISegmentedControl.class])return NO;
        if([cur isKindOfClass:NSClassFromString(@"_UIButtonBarButton")] ||
           [cur isKindOfClass:NSClassFromString(@"_UIButtonBarStackView")] ||
           [cur isKindOfClass:NSClassFromString(@"_UIModernBarButton")]){
            inBtn=YES;
        }
        if([cur isKindOfClass:UINavigationBar.class]){
            if(shareBranch(cur))return NO;
            return inBtn || (cur==v);
        }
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
    BOOL prev=gNavRestoringColor;gNavRestoringColor=YES;
    if(v.tintColor && [v.tintColor isEqual:UIColor.labelColor])v.tintColor=nil;
    if([v isKindOfClass:UIButton.class]){
        UIButton *b=(UIButton *)v;
        if([[b titleColorForState:UIControlStateNormal] isEqual:UIColor.labelColor])[b setTitleColor:nil forState:UIControlStateNormal];
        if([[b titleColorForState:UIControlStateHighlighted] isEqual:UIColor.labelColor])[b setTitleColor:nil forState:UIControlStateHighlighted];
    }else if([v isKindOfClass:UILabel.class]){
        UILabel *l=(UILabel *)v;
        if([l.textColor isEqual:UIColor.labelColor])l.textColor=nil;
    }
    gNavRestoringColor=prev;
    for(UIView *c in v.subviews)gsNavRestoreLabelColorGS(c,depth-1);
}
static void restoreNavGS(UIView *owner){
    GSUNavState *state=objc_getAssociatedObject(owner,&navStateKey);
    if(!state)return;
    for(GSUNavMaterial *m in state.materials)releaseNavMaterialGS(m);
    [state.materials removeAllObjects];
    for(GSUNavButtonPlatter *b in state.buttons){
        if(b.pill){[b.pill removeFromSuperview];b.pill=nil;}
        if(b.button){
            if(!b.inBarHost)GSPlatterRemove(b.button);
            if(b.tinted)gsNavRestoreLabelColorGS(b.button,6);
        }
    }
    [state.buttons removeAllObjects];
    if(state.pillsHost){[state.pillsHost removeFromSuperview];state.pillsHost=nil;}
    if(state.barBgHost){GSPlatterRemove(state.barBgHost);state.barBgHost=nil;}
    if([owner isKindOfClass:UINavigationBar.class])gsNavRestoreLabelColorGS(owner,1);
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
// Ensure GSUNavPillsHost lives in UINavigationBar strictly behind _UINavigationBarContentView
// and above _UIBarBackground so button glass NEVER obscures labels or icons.
static GSUNavPillsHost *ensureNavPillsHostGS(UINavigationBar *bar,GSUNavState *state){
    if(!bar || !state)return nil;
    GSUNavPillsHost *host=state.pillsHost;
    if(!host){
        host=[[GSUNavPillsHost alloc] initWithFrame:bar.bounds];
        host.backgroundColor=UIColor.clearColor;
        host.userInteractionEnabled=NO;
        host.clipsToBounds=NO;
        host.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
        state.pillsHost=host;
    }
    UIView *barBg=nil,*contentView=nil;
    for(UIView *sub in bar.subviews){
        if(!barBg && [sub isKindOfClass:NSClassFromString(@"_UIBarBackground")])barBg=sub;
        if(!contentView && [sub isKindOfClass:NSClassFromString(@"_UINavigationBarContentView")])contentView=sub;
    }
    [UIView performWithoutAnimation:^{
        if(!CGRectEqualToRect(host.frame,bar.bounds))host.frame=bar.bounds;
        if(host.superview!=bar){
            [host removeFromSuperview];
            if(contentView)[bar insertSubview:host belowSubview:contentView];
            else if(barBg)[bar insertSubview:host aboveSubview:barBg];
            else [bar insertSubview:host atIndex:0];
        }else{
            NSUInteger hIdx=[bar.subviews indexOfObjectIdenticalTo:host];
            NSUInteger bgIdx=barBg?[bar.subviews indexOfObjectIdenticalTo:barBg]:NSNotFound;
            NSUInteger cvIdx=contentView?[bar.subviews indexOfObjectIdenticalTo:contentView]:NSNotFound;
            if(cvIdx!=NSNotFound && hIdx>cvIdx){
                [bar insertSubview:host belowSubview:contentView];
            }else if(bgIdx!=NSNotFound && hIdx<bgIdx){
                [bar insertSubview:host aboveSubview:barBg];
            }
        }
    }];
    return host;
}
// Suppress native blur inside a view so GlassPlatter never stacks double blur.
static void suppressNavVevGS(UIView *root,UIView *owner,GSUNavState *state,NSInteger depth){
    if(!root || depth<=0 || gsIsPlatterViewGS(root) || [root isKindOfClass:GSUNavPillsHost.class])return;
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
    if(!v || depth<=0 || gsIsPlatterViewGS(v) || [v isKindOfClass:GSUNavPillsHost.class])return;
    UIColor *fg=UIColor.labelColor;
    if(!v.tintColor || ![v.tintColor isEqual:fg])v.tintColor=fg;
    if([v isKindOfClass:UIButton.class]){
        UIButton *b=(UIButton *)v;
        if(![[b titleColorForState:UIControlStateNormal] isEqual:fg])[b setTitleColor:fg forState:UIControlStateNormal];
        if(![[b titleColorForState:UIControlStateHighlighted] isEqual:fg])[b setTitleColor:fg forState:UIControlStateHighlighted];
        if(![[b titleColorForState:UIControlStateSelected] isEqual:fg])[b setTitleColor:fg forState:UIControlStateSelected];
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
    if(!v || depth<=0 || v.hidden || gsIsPlatterViewGS(v) || [v isKindOfClass:GSUNavPillsHost.class])return;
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
static GSUNavButtonPlatter *ensureNavButtonEntryGS(UIView *btn,GSUNavState *state,BOOL tinted,BOOL inBarHost){
    for(GSUNavButtonPlatter *b in state.buttons){
        if(b.button==btn){
            if(tinted)b.tinted=YES;
            b.inBarHost=inBarHost;
            return b;
        }
    }
    GSUNavButtonPlatter *b=[GSUNavButtonPlatter new];
    b.button=btn;b.tinted=tinted;b.inBarHost=inBarHost;
    [state.buttons addObject:b];
    return b;
}
static void pruneStaleNavPillsGS(UINavigationBar *bar,GSUNavState *state){
    NSMutableIndexSet *dead=[NSMutableIndexSet indexSet];
    [state.buttons enumerateObjectsUsingBlock:^(GSUNavButtonPlatter *b,NSUInteger idx,__unused BOOL *stop){
        if(!b.inBarHost)return;
        UIView *btn=b.button;
        if(!btn || !btn.window || ![btn isDescendantOfView:bar]){
            if(b.pill){[b.pill removeFromSuperview];b.pill=nil;}
            [dead addIndex:idx];
        }else if(btn.hidden || btn.alpha<0.01){
            if(b.pill && b.pill.alpha>0.0)[UIView performWithoutAnimation:^{b.pill.alpha=0.0;}];
        }
    }];
    if(dead.count)[state.buttons removeObjectsAtIndexes:dead];
}
static void applyBarBgGS(UIView *bg,UINavigationBar *bar,GSUNavState *state){
    if(!bg || !bar || !navRectGS(bg.bounds) || bg.bounds.size.width<20 || bg.bounds.size.height<20)return;
    suppressNavVevGS(bg,bar,state,6);
    UIView *glass=GSPlatterApply(bg,bg.bounds,0.0,22.0,75.0,58.0,45.0);
    if(glass)glass.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    state.barBgHost=bg;
}
static void applyNavButtonGS(UIView *btn,UINavigationBar *bar,GSUNavState *state){
    if(!btn || !bar)return;
    BOOL isPhotoOverlay=[btn isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")];
    if(!isPhotoOverlay)gsNavApplyLabelColorGS(btn,6);
    GSUNavPillsHost *pillsHost=ensureNavPillsHostGS(bar,state);
    if(!pillsHost)return;
    GSUNavButtonPlatter *entry=ensureNavButtonEntryGS(btn,state,!isPhotoOverlay,YES);
    if(btn.hidden || btn.alpha<0.01 || !navRectGS(btn.bounds) || btn.bounds.size.width<8 || btn.bounds.size.height<8){
        if(entry.pill && entry.pill.alpha>0.0)[UIView performWithoutAnimation:^{entry.pill.alpha=0.0;}];
        return;
    }
    // Remove any legacy in-button platter if ever attached.
    GSPlatterRemove(btn);
    CGRect box=CGRectZero;BOOL hasLabel=NO,hasNativeBg=NO;
    gsNavContentBoxGS(btn,btn,6,&box,&hasLabel,&hasNativeBg);
    CGRect rectInBtn=CGRectZero;
    if(hasNativeBg){
        suppressNavVevGS(btn,bar,state,6);
        UIView *sysBg=nil;
        for(UIView *c in btn.subviews){
            if([c isKindOfClass:NSClassFromString(@"_UISystemBackgroundView")]){sysBg=c;break;}
        }
        if(sysBg && navRectGS(sysBg.bounds) && sysBg.bounds.size.width>=16 && sysBg.bounds.size.height>=16){
            GSPlatterRemove(sysBg);
            rectInBtn=[sysBg convertRect:sysBg.bounds toView:btn];
        }
    }
    if(CGRectIsEmpty(rectInBtn)){
        if(CGRectIsEmpty(box)){
            if(entry.pill && entry.pill.alpha>0.0)[UIView performWithoutAnimation:^{entry.pill.alpha=0.0;}];
            return;
        }
        CGRect barInBtn=[bar convertRect:bar.bounds toView:btn];
        rectInBtn=gsNavButtonPlatterRectGS(box,barInBtn,hasLabel);
    }
    if(!navRectGS(rectInBtn))return;
    CGRect frameInHost=[btn convertRect:rectInBtn toView:pillsHost];
    if(!navRectGS(frameInHost) || frameInHost.size.width<16 || frameInHost.size.height<16)return;
    CGFloat radius=MIN(frameInHost.size.width,frameInHost.size.height)*0.5;
    if(!entry.pill){
        UIView *glass=(__bridge_transfer UIView *)GSCreatePlatter();
        glass.userInteractionEnabled=NO;
        entry.pill=glass;
    }
    UIView *pill=entry.pill;
    // Compute effective alpha from button up to navigation bar so fade transitions track smoothly.
    CGFloat effAlpha=btn.alpha;
    for(UIView *p=btn.superview;p && p!=bar;p=p.superview){
        if(p.hidden){effAlpha=0.0;break;}
        effAlpha*=p.alpha;
    }
    [UIView performWithoutAnimation:^{
        if(pill.superview!=pillsHost){
            [pill removeFromSuperview];
            [pillsHost addSubview:pill];
        }
        if(!CGRectEqualToRect(pill.frame,frameInHost))pill.frame=frameInHost;
        if(fabs(pill.alpha-effAlpha)>0.01)pill.alpha=effAlpha;
        GSConfigurePlatter((__bridge void *)pill,radius,24.0,85.0,68.0,55.0);
    }];
}
static void scanNavButtonsGS(UIView *view,UINavigationBar *bar,GSUNavState *state,NSInteger depth){
    if(!view || depth<=0 || view.hidden || gsIsPlatterViewGS(view) || [view isKindOfClass:GSUNavPillsHost.class])return;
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
        ensureNavButtonEntryGS(host,state,NO,NO);
    }
}
static void renderNavGS(UINavigationBar *bar,UIView *trigger){
    if(!bar)return;
    if(!GSOn(@"Navigation") || shareBranch(bar)){restoreNavGS(bar);return;}
    if(!bar.window)return;
    // Never tear down on circuit-break; only pause redundant writes briefly.
    if(!gsCircuitCheckGS(bar,&navBreakerKey,240,1.0,@"nav"))return;
    GSUNavState *state=ensureNavStateGS(bar);
    // Plan 1: Lock bar tintColor so UIKit never flashes system blue on buttons.
    if(!bar.tintColor || ![bar.tintColor isEqual:UIColor.labelColor])bar.tintColor=UIColor.labelColor;
    ensureNavPillsHostGS(bar,state);
    // Fast direct path when triggered by _UIBarBackground or _UIButtonBarButton directly.
    if(trigger && [trigger isKindOfClass:NSClassFromString(@"_UIBarBackground")]){
        applyBarBgGS(trigger,bar,state);
        ensureNavPillsHostGS(bar,state);
        return;
    }
    if(trigger && ([trigger isKindOfClass:NSClassFromString(@"_UIButtonBarButton")] ||
                   [trigger isKindOfClass:NSClassFromString(@"PXCuratedLibraryOverlayButton")])){
        applyNavButtonGS(trigger,bar,state);
        pruneStaleNavPillsGS(bar,state);
        return;
    }
    for(UIView *branch in bar.subviews){
        if([branch isKindOfClass:NSClassFromString(@"_UIBarBackground")]){
            applyBarBgGS(branch,bar,state);
        }else if([branch isKindOfClass:NSClassFromString(@"_UINavigationBarContentView")]){
            scanNavButtonsGS(branch,bar,state,6);
        }
    }
    ensureNavPillsHostGS(bar,state);
    pruneStaleNavPillsGS(bar,state);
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
