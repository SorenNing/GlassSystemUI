// Only suppress background-only descendants. Never hide a wrapper containing the field.
static char fieldKey;
@interface GSUSearchSkin : NSObject
@property(nonatomic,strong) UIColor *original;
@property(nonatomic) BOOL unclip;
@property(nonatomic,strong) NSMapTable<UIView *,NSNumber *> *hidden;
@end
@implementation GSUSearchSkin
- (instancetype)init {if((self=[super init]))_hidden=[NSMapTable weakToStrongObjectsMapTable];return self;}
- (void)restore {
    for(UIView *v in _hidden)v.hidden=[[_hidden objectForKey:v] boolValue];
    [_hidden removeAllObjects];
}
@end
static BOOL gsHasControls(UIView *v,NSInteger maxDepth){
    if([v isKindOfClass:UIControl.class] || [v isKindOfClass:UILabel.class])return YES;
    if(maxDepth<=0)return v.subviews.count>0;
    for(UIView *s in v.subviews)if(gsHasControls(s,maxDepth-1))return YES;
    return NO;
}
static void gsMuteSearch(UIView *surface,UISearchTextField *field,GSUSearchSkin *state,BOOL inside){
    if(!surface || surface==field || surface==objc_getAssociatedObject(field,&glassKey) || [field isDescendantOfView:surface])return;
    NSString *name=NSStringFromClass(surface.class);
    BOOL named=[name containsString:@"RoundedRectBackground"] || [name containsString:@"SearchFieldBackground"] ||
        [name containsString:@"SearchBarBackground"] || [name containsString:@"TextFieldBackground"];
    BOOL geom=surface.bounds.size.width>=field.bounds.size.width*.78 && surface.bounds.size.height>=field.bounds.size.height*.75 && surface.bounds.size.height<=field.bounds.size.height*1.6;
    BOOL filling=geom && ([surface isKindOfClass:UIVisualEffectView.class] || [name containsString:@"MaterialView"] ||
        (inside && [surface isKindOfClass:UIImageView.class] && surface!=field.leftView && surface!=field.rightView));
    if(!(named || (filling && inside)) || gsHasControls(surface,5))return;
    if(![state.hidden objectForKey:surface])[state.hidden setObject:@(surface.hidden) forKey:surface];
    if(!surface.hidden)surface.hidden=YES;
}
// Background-only adapter: never change SpringBoard layout, hidden flags or insets.
@protocol GSULibraryBar <NSObject>
@property(nonatomic,readonly) UIView *backgroundView;
@end
static char gsLibraryKey;
static void libraryGS(UIView *bar,UISearchTextField *field){
    if(!bar || ![bar respondsToSelector:@selector(backgroundView)])return;
    UIView *bg=[(id<GSULibraryBar>)bar backgroundView];
    NSHashTable *previous=objc_getAssociatedObject(bar,&gsLibraryKey);
    for(UIView *prior in previous)if(prior!=bg)GSRemove(prior);
    if(![bg isKindOfClass:UIView.class] || bg==field || ![bg isDescendantOfView:bar] || [field isDescendantOfView:bg])return;
    CGRect draw=[bg convertRect:bg.bounds toView:field.window];
    if(!field.window || bg.window!=field.window || !GSOn(@"Search") || !GSOn(@"Library") ||
       bg.bounds.size.height<28 || bg.bounds.size.height>68 || bg.bounds.size.width<130 ||
       CGRectGetMinY(draw)<field.window.safeAreaInsets.top-1 || gsHasControls(bg,6)){
        GSRemove(bg);return;
    }
    if(!previous){previous=[NSHashTable weakObjectsHashTable];objc_setAssociatedObject(bar,&gsLibraryKey,previous,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
    if(![previous containsObject:bg])[previous addObject:bg];
    CGFloat radius=bg.layer.cornerRadius>0?bg.layer.cornerRadius:bg.bounds.size.height/2;
    UIView *g=gsMaterialGS(bg,bg.bounds,radius,100);
    // Keep the native blur and its scroll animation. Add only the transparent rim.
    if(g && bg.subviews.lastObject!=g)[bg bringSubviewToFront:g];
}
static char gsDockSource;
static void GSField(UISearchTextField *f){
    UIView *libraryBar=ancestorGS(f,NSClassFromString(@"SBHSearchBar"));
    BOOL library=libraryBar || [f isKindOfClass:NSClassFromString(@"SBHSearchTextField")];
    if(library){libraryGS(libraryBar,f);return;}
    BOOL spotlight=[bundle.lowercaseString containsString:@"spotlight"] || [bundle isEqual:@"com.apple.springboard"];
    GSUSearchSkin *state=objc_getAssociatedObject(f,&fieldKey);
    if(!f.window || !GSOn(@"Search") || (spotlight&&!GSOn(@"Spotlight"))){
        if(state){[state restore];if(state.unclip)f.clipsToBounds=YES;f.backgroundColor=state.original;objc_setAssociatedObject(f,&fieldKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);GSRemove(f);}return;
    }
    if(f.bounds.size.width<48 || f.bounds.size.height<16)return;
    if(!state){state=[GSUSearchSkin new];state.original=f.backgroundColor;objc_setAssociatedObject(f,&fieldKey,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
    if(f.backgroundColor && ![f.backgroundColor isEqual:UIColor.clearColor])f.backgroundColor=UIColor.clearColor;
    for(UIView *s in f.subviews)gsMuteSearch(s,f,state,YES);
    UIView *stop=ancestorGS(f,UISearchBar.class);
    UIView *branch=f;
    for(int n=0;stop && branch && branch!=stop && n<6;n++){
        for(UIView *s in branch.superview.subviews)if(s!=branch)gsMuteSearch(s,f,state,NO);
        branch=branch.superview;
    }
    BOOL docked=objc_getAssociatedObject(f,&gsDockSource)!=nil;
    if(docked && f.clipsToBounds){state.unclip=YES;f.clipsToBounds=NO;}
    if(!docked && state.unclip){state.unclip=NO;f.clipsToBounds=YES;}
    CGRect capsule=f.bounds;
    if(docked && capsule.size.height<52) capsule=CGRectInset(capsule,0,(capsule.size.height-52)/2);
    UIView *g=GSGlass(f,capsule,capsule.size.height/2);
    if(g && f.subviews.firstObject!=g)[f sendSubviewToBack:g];
}
