// Only suppress background-only descendants. Never hide a wrapper containing the field.
static char fieldKey;
@interface GSUSearchSkin : NSObject
@property(nonatomic,strong) UIColor *original;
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
static void gsMuteSearch(UIView *surface,UISearchTextField *field,GSUSearchSkin *state,BOOL inside,BOOL library){
    if(!surface || surface==field || surface==objc_getAssociatedObject(field,&glassKey) || [field isDescendantOfView:surface])return;
    NSString *name=NSStringFromClass(surface.class);
    BOOL named=[name containsString:@"RoundedRectBackground"] || [name containsString:@"SearchFieldBackground"] ||
        [name containsString:@"SearchBarBackground"] || [name containsString:@"TextFieldBackground"] ||
        (library && ([name containsString:@"FeatherBlur"] || [name containsString:@"LibrarySearchSimplifiedBackground"]));
    BOOL geom=surface.bounds.size.width>=field.bounds.size.width*.78 && surface.bounds.size.height>=field.bounds.size.height*.75 && surface.bounds.size.height<=field.bounds.size.height*1.6;
    BOOL filling=geom && ([surface isKindOfClass:UIVisualEffectView.class] || [name containsString:@"MaterialView"] ||
        (inside && [surface isKindOfClass:UIImageView.class] && surface!=field.leftView && surface!=field.rightView));
    if(!(named || (filling && (inside||library))) || gsHasControls(surface,5))return;
    if(![state.hidden objectForKey:surface])[state.hidden setObject:@(surface.hidden) forKey:surface];
    if(!surface.hidden)surface.hidden=YES;
}
static void GSField(UISearchTextField *f){
    UIView *libraryBar=ancestorGS(f,NSClassFromString(@"SBHSearchBar"));
    BOOL library=libraryBar || [f isKindOfClass:NSClassFromString(@"SBHSearchTextField")];
    BOOL spotlight=[bundle.lowercaseString containsString:@"spotlight"] || [bundle isEqual:@"com.apple.springboard"];
    GSUSearchSkin *state=objc_getAssociatedObject(f,&fieldKey);
    if(!f.window || !GSOn(@"Search") || (library?!GSOn(@"Library"):(spotlight&&!GSOn(@"Spotlight")))){
        if(state){[state restore];f.backgroundColor=state.original;objc_setAssociatedObject(f,&fieldKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);GSRemove(f);}return;
    }
    if(f.bounds.size.width<48 || f.bounds.size.height<16)return;
    if(!state){state=[GSUSearchSkin new];state.original=f.backgroundColor;objc_setAssociatedObject(f,&fieldKey,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
    if(f.backgroundColor && ![f.backgroundColor isEqual:UIColor.clearColor])f.backgroundColor=UIColor.clearColor;
    for(UIView *s in f.subviews)gsMuteSearch(s,f,state,YES,library);
    UIView *stop=libraryBar ?: ancestorGS(f,UISearchBar.class);
    UIView *branch=f;
    for(int n=0;stop && branch && branch!=stop && n<6;n++){
        for(UIView *s in branch.superview.subviews)if(s!=branch)gsMuteSearch(s,f,state,NO,library);
        branch=branch.superview;
    }
    UIView *g=GSGlass(f,f.bounds,f.bounds.size.height/2);
    if(g && f.subviews.firstObject!=g)[f sendSubviewToBack:g];
}
