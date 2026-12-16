static char fieldKey,dockKey;
static void GSField(UISearchTextField *f){
    BOOL library=ancestorGS(f,NSClassFromString(@"SBHSearchBar"))!=nil;
    BOOL spotlight=[bundle.lowercaseString containsString:@"spotlight"] || [bundle isEqual:@"com.apple.springboard"];
    id saved=objc_getAssociatedObject(f,&fieldKey);
    if(!f.window || !GSOn(@"Search") || (library?!GSOn(@"Library"):(spotlight&&!GSOn(@"Spotlight")))){
        if(saved){f.backgroundColor=saved==NSNull.null?nil:saved;objc_setAssociatedObject(f,&fieldKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);GSRemove(f);}return;
    }
    if(CGRectIsEmpty(f.bounds))return;
    if(!saved){objc_setAssociatedObject(f,&fieldKey,f.backgroundColor?:NSNull.null,OBJC_ASSOCIATION_RETAIN_NONATOMIC);f.backgroundColor=UIColor.clearColor;}
    GSGlass(f,f.bounds,f.bounds.size.height/2);
}
static BOOL keepTop(UIViewController *vc){
    if(!GSOn(@"Search") || !GSOn(@"Floating") || !vc || !vc.viewIfLoaded.window || vc.traitCollection.userInterfaceIdiom!=UIUserInterfaceIdiomPhone)return YES;
    if([@[@"com.apple.springboard",@"com.apple.AppStore",@"com.apple.mobileslideshow",@"com.apple.mobilesafari"] containsObject:bundle] || [bundle.lowercaseString containsString:@"spotlight"])return YES;
    for(UITabBarItem *item in vc.tabBarController.tabBar.items){
        NSString *name=[NSString stringWithFormat:@"%@ %@ %@ %@",item.title,item.accessibilityLabel,item.accessibilityIdentifier,item.image];
        for(NSString *term in @[@"搜索",@"搜尋",@"search",@"magnifyingglass",@"検索",@"suche",@"buscar",@"recherche"])if([name localizedCaseInsensitiveContainsString:term])return YES;
        if(!item.title.length && !item.accessibilityLabel.length)return YES;
    }
    return NO;
}
@interface GSUDock : NSObject
@property(nonatomic,weak) UIViewController *owner;
@property(nonatomic,weak) UITableView *table;
@property(nonatomic,strong) UISearchBar *bar;
@property(nonatomic,strong) UIView *dock;
@property(nonatomic,strong) UIImage *background;
@property(nonatomic) UIEdgeInsets original;
@property(nonatomic) CGRect initial;
@property(nonatomic) BOOL autoMask;
@property(nonatomic,strong) NSArray *constraints;
@end
@implementation GSUDock
- (void)restore {
    UIViewController *vc=self.owner;
    [NSLayoutConstraint deactivateConstraints:self.constraints];
    [self.dock removeFromSuperview];
    if(self.bar.superview==self.dock){[self.bar removeFromSuperview];self.bar.translatesAutoresizingMaskIntoConstraints=self.autoMask;self.bar.frame=self.initial;self.bar.backgroundImage=self.background;
        if(self.table && !self.table.tableHeaderView)self.table.tableHeaderView=self.bar;
        else if(vc.navigationItem.searchController.searchBar==self.bar){UISearchController *s=vc.navigationItem.searchController;vc.navigationItem.searchController=nil;vc.navigationItem.searchController=s;}}
    UIEdgeInsets i=vc.additionalSafeAreaInsets;if(fabs(i.bottom-self.original.bottom-60)<.1){i.bottom-=60;vc.additionalSafeAreaInsets=i;}
}
@end
static void dockGS(UIViewController *vc,BOOL leaving){
    static BOOL busy=NO;if(busy)return;
    GSUDock *state=objc_getAssociatedObject(vc,&dockKey);
    UISearchController *sc=vc.navigationItem.searchController;
    UITableView *table=[vc.viewIfLoaded isKindOfClass:UITableView.class]?(UITableView *)vc.viewIfLoaded:nil;
    UISearchBar *b=sc.searchBar ?: (state.bar ?: ([table.tableHeaderView isKindOfClass:UISearchBar.class]?(UISearchBar *)table.tableHeaderView:nil));
    if(!b&&!state)return;
    UIView *root=vc.navigationController.viewIfLoaded;
    BOOL valid=!leaving && b && root.window && vc.navigationController.topViewController==vc && !keepTop(vc) && root.bounds.size.height>400 && !b.scopeButtonTitles.count && !b.inputAccessoryView;
    if(state){
        if(valid && state.bar==b && b.superview==state.dock)return;
        if(sc.active && !leaving)return;
        busy=YES;objc_setAssociatedObject(vc,&dockKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);[state restore];busy=NO;return;
    }
    if(!valid || sc.active || b.searchTextField.isFirstResponder || !b.window || b.window!=root.window || vc.transitionCoordinator)return;
    if(sc && !ancestorGS(b,UINavigationBar.class))return;
    if(!sc && table.tableHeaderView!=b)return;
    busy=YES;
    state=[GSUDock new];state.owner=vc;state.bar=b;state.initial=b.frame;state.autoMask=b.translatesAutoresizingMaskIntoConstraints;
    state.original=vc.additionalSafeAreaInsets;state.background=b.backgroundImage;
    objc_setAssociatedObject(vc,&dockKey,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if(!sc){state.table=table;table.tableHeaderView=nil;}
    UIView *dock=[UIView new];state.dock=dock;dock.translatesAutoresizingMaskIntoConstraints=NO;
    [root addSubview:dock];[dock addSubview:b];b.backgroundImage=[UIImage new];b.translatesAutoresizingMaskIntoConstraints=NO;
    NSLayoutConstraint *rest=[dock.bottomAnchor constraintEqualToAnchor:root.safeAreaLayoutGuide.bottomAnchor constant:-8];rest.priority=749;
    NSMutableArray *cs=[@[[dock.centerXAnchor constraintEqualToAnchor:root.centerXAnchor],[dock.widthAnchor constraintEqualToAnchor:root.safeAreaLayoutGuide.widthAnchor constant:-26],[dock.heightAnchor constraintEqualToConstant:52],rest,[dock.bottomAnchor constraintLessThanOrEqualToAnchor:root.keyboardLayoutGuide.topAnchor constant:-8],[b.leadingAnchor constraintEqualToAnchor:dock.leadingAnchor],[b.trailingAnchor constraintEqualToAnchor:dock.trailingAnchor],[b.topAnchor constraintEqualToAnchor:dock.topAnchor],[b.bottomAnchor constraintEqualToAnchor:dock.bottomAnchor]] mutableCopy];
    UITabBar *tab=vc.tabBarController.tabBar;
    if(tab && tab.window==root.window && !tab.hidden && [tab isDescendantOfView:root.window]) [cs addObject:[dock.bottomAnchor constraintLessThanOrEqualToAnchor:tab.topAnchor constant:-10]];
    state.constraints=cs;[NSLayoutConstraint activateConstraints:cs];
    UIEdgeInsets i=state.original;i.bottom+=60;vc.additionalSafeAreaInsets=i;busy=NO;
}
