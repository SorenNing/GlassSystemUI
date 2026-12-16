// Existing native material only. No replacement view, hidden background, or
// guessed MTMaterialView recipe. Public blur is not the GlassPlatter renderer.
static char fieldKey,gsLibraryKey,gsDockSource,gsSearchBreakerKey;
static void GSField(UITextField *field);
// GS_SEARCH_GEOMETRY_BEGIN
static BOOL gsSearchFiniteGS(CGRect r){
    return isfinite(r.origin.x) && isfinite(r.origin.y) && isfinite(r.size.width) && isfinite(r.size.height) && r.size.width>0 && r.size.height>0;
}
static BOOL gsSearchFieldRectGS(CGRect r,CGRect field){
    // Matches Settings field backgrounds (+6.33pt Y) and App Library field
    // material (-3.67pt X, +2.67pt Y), while rejecting the 430x147 feather bar.
    return gsSearchFiniteGS(r) && gsSearchFiniteGS(field) &&
        fabs(r.size.width-field.size.width)<=4 && fabs(r.size.height-field.size.height)<=4 &&
        fabs(CGRectGetMidX(r)-CGRectGetMidX(field))<=8 && fabs(CGRectGetMidY(r)-CGRectGetMidY(field))<=10;
}
// GS_SEARCH_GEOMETRY_END
static BOOL gsSearchKindGS(id object,NSString *name){
    Class cls=NSClassFromString(name);return cls && [object isKindOfClass:cls];
}
static BOOL gsSearchNamedBackgroundGS(UIView *v){
    for(NSString *name in @[@"_UISearchBarSearchFieldBackgroundView",@"_UITextFieldRoundedRectBackgroundViewNeue",@"_UITextFieldRoundedRectBackgroundView",@"UISearchBarBackground",@"_UISearchBarBackground"])
        if(gsSearchKindGS(v,name))return YES;
    return NO;
}
static BOOL gsSearchPureBackgroundGS(UIView *v,NSInteger depth,NSInteger *budget){
    if(!v || --*budget<0 || [v isKindOfClass:UIControl.class] || [v isKindOfClass:UILabel.class] || [v isKindOfClass:UITextView.class] || v.isAccessibilityElement)return NO;
    BOOL known=gsSearchNamedBackgroundGS(v) || [v isKindOfClass:UIVisualEffectView.class] || gsSearchKindGS(v,@"MTMaterialView") || v.class==UIView.class;
    for(NSString *name in @[@"_UIVisualEffectBackdropView",@"_UIVisualEffectContentView",@"_UIVisualEffectSubview",@"MTMaterialLayerView",@"_MTBackdropView",@"_MTContentView"])
        if(gsSearchKindGS(v,name))known=YES;
    if(!known || (depth<=0 && v.subviews.count))return NO;
    for(UIView *child in v.subviews)if(!gsSearchPureBackgroundGS(child,depth-1,budget))return NO;
    return YES;
}
@interface GSUNativeSearchEffect : NSObject
@property(nonatomic,strong) UIVisualEffect *original,*applied;
@end
@implementation GSUNativeSearchEffect
@end
@interface GSUNativeSearchState : NSObject
@property(nonatomic,weak) UITextField *field;
@property(nonatomic,weak) UIView *parent,*context;
@property(nonatomic,weak) UIWindow *window;
@property(nonatomic,strong) NSMapTable<UIVisualEffectView *,GSUNativeSearchEffect *> *effects;
- (void)restore;
@end
@implementation GSUNativeSearchState
- (instancetype)init {if((self=[super init]))_effects=[NSMapTable weakToStrongObjectsMapTable];return self;}
- (void)restore {
    for(UIVisualEffectView *v in _effects.keyEnumerator.allObjects){
        GSUNativeSearchEffect *s=[_effects objectForKey:v];
        if(gsEffectMatchesGS(v.effect,s.applied) && !gsEffectMatchesGS(v.effect,s.original))
            [UIView performWithoutAnimation:^{v.effect=s.original;}];
    }
    [_effects removeAllObjects];
}
- (void)dealloc {
    if(!_effects.count)return;
    NSMapTable<UIVisualEffectView *,GSUNativeSearchEffect *> *copy=[_effects copy];
    void (^cleanup)(void)=^{
        for(UIVisualEffectView *v in copy.keyEnumerator.allObjects){
            GSUNativeSearchEffect *s=[copy objectForKey:v];
            if(gsEffectMatchesGS(v.effect,s.applied) && !gsEffectMatchesGS(v.effect,s.original))
                [UIView performWithoutAnimation:^{v.effect=s.original;}];
        }
    };
    if(NSThread.isMainThread)cleanup();
    else dispatch_async(dispatch_get_main_queue(),cleanup);
}
@end
static NSHashTable<UITextField *> *gsSearchFieldsGS(void){
    static NSHashTable<UITextField *> *fields;static dispatch_once_t once;
    dispatch_once(&once,^{fields=[NSHashTable weakObjectsHashTable];});
    return fields;
}
static void gsRestoreSearchFieldGS(UITextField *field){
    GSUNativeSearchState *state=objc_getAssociatedObject(field,&fieldKey);if(!state)return;
    if(objc_getAssociatedObject(state.context,&gsLibraryKey)==state)objc_setAssociatedObject(state.context,&gsLibraryKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [state restore];objc_setAssociatedObject(field,&fieldKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void gsTrackSearchFieldGS(UITextField *field){
    NSHashTable<UITextField *> *fields=gsSearchFieldsGS();
    if(field && ![fields containsObject:field])[fields addObject:field];
}
static void gsCollectSearchEffectsGS(UIView *node,UITextField *field,BOOL library,BOOL fieldBranch,UIView *materialRoot,NSInteger depth,NSInteger *budget,NSHashTable<UIVisualEffectView *> *matches,NSMutableArray<NSString *> *seen){
    if(!node || depth<0 || --*budget<0 || node==field || node==field.leftView || node==field.rightView || [field isDescendantOfView:node] || node.hidden || node.alpha<.02)return;
    BOOL same=gsSearchFieldRectGS([node convertRect:node.bounds toView:field],field.bounds);
    if(seen && same && seen.count<8){
        [seen addObject:[NSString stringWithFormat:@"%@(%.0fx%.0f)",NSStringFromClass(node.class),node.bounds.size.width,node.bounds.size.height]];
    }
    if(gsSearchNamedBackgroundGS(node) && same)fieldBranch=YES;
    if(gsSearchKindGS(node,@"MTMaterialView") && same && [node isDescendantOfView:field])materialRoot=node;
    if(same && [node isKindOfClass:UIVisualEffectView.class] && (library?materialRoot!=nil:fieldBranch)){
        NSInteger pureBudget=32;
        UIVisualEffectView *effect=(UIVisualEffectView *)node;
        if([effect.effect isKindOfClass:UIBlurEffect.class] && gsSearchPureBackgroundGS(node,6,&pureBudget))[matches addObject:effect];
    }
    if([node isKindOfClass:UIControl.class] || [node isKindOfClass:UILabel.class] || [node isKindOfClass:UITextView.class])return;
    for(UIView *s in node.subviews){if(*budget<=0)break;gsCollectSearchEffectsGS(s,field,library,fieldBranch,materialRoot,depth-1,budget,matches,seen);}
}
static UIView *gsLibraryHost(UIView *field){
    for(UIView *v=field;v;v=v.superview)
        if(gsSearchKindGS(v,@"SBHSearchBar") && [v.accessibilityIdentifier isEqual:@"dewey-search-bar"])return v;
    return nil;
}
static BOOL gsLibraryRootGS(UIView *bar){
    NSInteger budget=32;
    for(UIResponder *r=bar;r && budget-->0;r=r.nextResponder)if(gsSearchKindGS(r,@"SBHLibrarySearchController"))return YES;
    return NO;
}
static UITextField *gsLibraryField(UIView *v,NSInteger depth,NSInteger *budget){
    if(!v || depth<0 || --*budget<0)return nil;
    if([v isKindOfClass:UITextField.class] && gsSearchKindGS(v,@"SBHSearchTextField") && [v.accessibilityIdentifier isEqual:@"dewey-search-field"])return (UITextField *)v;
    for(UIView *s in v.subviews){UITextField *f=gsLibraryField(s,depth-1,budget);if(f)return f;}
    return nil;
}
static GSUNativeSearchState *gsApplySearchFieldGS(UITextField *field,UIView *context,BOOL library){
    if(!gsCircuitCheckGS(field,&gsSearchBreakerKey,24,1.0,library?@"search-lib":@"search")){
        gsRestoreSearchFieldGS(field);return nil;
    }
    GSUNativeSearchState *state=objc_getAssociatedObject(field,&fieldKey);
    if(state && (state.parent!=field.superview || state.window!=field.window || state.context!=context)){
        [state restore];state=nil;objc_setAssociatedObject(field,&fieldKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    NSHashTable<UIVisualEffectView *> *matches=[NSHashTable weakObjectsHashTable];
    NSMutableArray<NSString *> *seen=GSDiagOn()?[NSMutableArray array]:nil;
    NSInteger budget=128;
    for(UIView *s in field.subviews){if(budget<=0)break;gsCollectSearchEffectsGS(s,field,library,NO,nil,6,&budget,matches,seen);}
    if(!library && context && context!=field && ![context isKindOfClass:UIWindow.class]){
        for(UIView *s in context.subviews){if(budget<=0)break;gsCollectSearchEffectsGS(s,field,NO,NO,nil,4,&budget,matches,seen);}
    }
    if(GSDiagOn()){
        GSLog(library?@"search-lib":@"search",matches.count?@"applied":@"no-vev-blur",
            [NSString stringWithFormat:@"fld=%@ hits=%lu seen=[%@]",NSStringFromClass(field.class),(unsigned long)matches.count,[seen componentsJoinedByString:@","]]);
    }
    if(!matches.count){
        if(state)gsRestoreSearchFieldGS(field);
        return nil;
    }
    if(!state){
        state=[GSUNativeSearchState new];state.field=field;state.parent=field.superview;
        state.window=field.window;state.context=context;
        objc_setAssociatedObject(field,&fieldKey,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    for(UIVisualEffectView *v in state.effects.keyEnumerator.allObjects)if(![matches containsObject:v]){
        GSUNativeSearchEffect *s=[state.effects objectForKey:v];
        if(gsEffectMatchesGS(v.effect,s.applied) && !gsEffectMatchesGS(v.effect,s.original))
            [UIView performWithoutAnimation:^{v.effect=s.original;}];
        [state.effects removeObjectForKey:v];
    }
    for(UIVisualEffectView *v in matches){
        GSUNativeSearchEffect *s=[state.effects objectForKey:v];
        if(s && gsEffectMatchesGS(v.effect,s.applied))continue;
        if(!s){s=[GSUNativeSearchEffect new];[state.effects setObject:s forKey:v];}
        s.original=v.effect;
        UIBlurEffect *replacement=gsNativeBlurEffectGS();
        if(!gsEffectMatchesGS(v.effect,replacement))[UIView performWithoutAnimation:^{v.effect=replacement;}];
        s.applied=v.effect;
    }
    return state;
}
static void libraryGS(UIView *bar,UITextField *field){
    GSUNativeSearchState *old=objc_getAssociatedObject(bar,&gsLibraryKey);NSInteger budget=96;
    if(!field)field=gsLibraryField(bar,7,&budget);
    if(old && old.field!=field)gsRestoreSearchFieldGS(old.field);
    BOOL valid=bar && field && bar.window && field.window==bar.window && [field isDescendantOfView:bar] && gsLibraryHost(field)==bar &&
        gsSearchKindGS(field,@"SBHSearchTextField") && [field.accessibilityIdentifier isEqual:@"dewey-search-field"] && gsLibraryRootGS(bar);
    if(!valid || !GSOn(@"Search") || !GSOn(@"Library") || field.hidden || field.alpha<.02 || !gsSearchFiniteGS(field.bounds) || field.bounds.size.width<130 || field.bounds.size.height<24 || field.bounds.size.height>84){
        gsRestoreSearchFieldGS(field);gsRestoreSearchFieldGS(old.field);objc_setAssociatedObject(bar,&gsLibraryKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);return;
    }
    gsTrackSearchFieldGS(field);GSUNativeSearchState *state=gsApplySearchFieldGS(field,bar,YES);
    objc_setAssociatedObject(bar,&gsLibraryKey,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void GSField(UITextField *field){
    if(![field isKindOfClass:UITextField.class])return;
    gsTrackSearchFieldGS(field);UIView *libraryBar=gsLibraryHost(field);
    if(libraryBar || gsSearchKindGS(field,@"SBHSearchTextField")){libraryGS(libraryBar,field);return;}
    BOOL spotlight=[bundle.lowercaseString containsString:@"spotlight"] || [bundle isEqual:@"com.apple.springboard"];
    if(!field.window || !GSOn(@"Search") || (spotlight && !GSOn(@"Spotlight")) || field.hidden || field.alpha<.02 || !gsSearchFiniteGS(field.bounds) || field.bounds.size.width<48 || field.bounds.size.height<16){gsRestoreSearchFieldGS(field);return;}
    gsApplySearchFieldGS(field,ancestorGS(field,UISearchBar.class),NO);
}
