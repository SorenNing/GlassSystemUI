#include "SearchSurface.inc"
#include "SearchDock.inc"
static char queuedDock,previousDock,candidateKey;
static void scheduleDockGS(UINavigationController *nav);
static NSHashTable<UINavigationController *> *gsDockedNavsGS(void){
    static NSHashTable<UINavigationController *> *navs;static dispatch_once_t once;
    dispatch_once(&once,^{navs=[NSHashTable weakObjectsHashTable];});
    return navs;
}
static void gsSearchSettingsChangedGS(void){
    for(UITextField *field in gsSearchFieldsGS().allObjects)GSField(field);
    for(UINavigationController *nav in gsDockedNavsGS().allObjects)scheduleDockGS(nav);
}
static BOOL keepTop(UIViewController *vc){
    if(!GSOn(@"Search") || !GSOn(@"Floating") || !vc || (!vc.viewIfLoaded.window && !vc.navigationController.viewIfLoaded.window) || vc.traitCollection.userInterfaceIdiom!=UIUserInterfaceIdiomPhone)return YES;
    if([@[@"com.apple.springboard",@"com.apple.AppStore",@"com.apple.mobileslideshow",@"com.apple.mobilesafari"] containsObject:bundle] || [bundle.lowercaseString containsString:@"spotlight"])return YES;
    for(UITabBarItem *item in vc.tabBarController.tabBar.items){
        NSString *name=[NSString stringWithFormat:@"%@ %@ %@ %@",item.title,item.accessibilityLabel,item.accessibilityIdentifier,item.image];
        for(NSString *term in @[@"搜索",@"搜尋",@"search",@"magnifyingglass",@"検索",@"suche",@"buscar",@"recherche"])
            if([name localizedCaseInsensitiveContainsString:term])return YES;
    }
    return NO;
}
static UISearchBar *candidateBarGS(UINavigationController *nav,UIViewController *owner){
    NSHashTable<UISearchBar *> *bars=objc_getAssociatedObject(nav,&candidateKey);
    UISearchBar *found=nil;
    for(UISearchBar *b in bars){
        if(!b.window || b.window!=nav.view.window || b.bounds.size.width<160)continue;
        if(![b isDescendantOfView:owner.viewIfLoaded] && ![b isDescendantOfView:nav.navigationBar])continue;
        if(found && found!=b)return nil;found=b;
    }
    return found;
}
static void updateDockGS(UINavigationController *nav){
    UIViewController *vc=nav.topViewController;
    UINavigationItem *item=nav.navigationBar.topItem ?: vc.navigationItem;
    if(!item.searchController && vc.navigationItem.searchController)item=vc.navigationItem;
    UISearchController *sc=item.searchController;
    GSUDockHost *g=objc_getAssociatedObject(nav,&previousDock);
    if(g && g.adjusting)return;
    BOOL valid=vc && nav.viewIfLoaded.window && nav.viewIfLoaded.bounds.size.height>300 && !keepTop(vc) && !shareBranch(nav.navigationBar);
    UISearchBar *current=sc.searchBar ?: g.bar;
    valid=valid && !current.showsScopeBar && current.scopeButtonTitles.count<=1;
    if(g && (g.stopped || !valid || g.owner!=vc || (g.item && (g.item!=item || g.controller!=sc)))){
        [g stop];objc_setAssociatedObject(nav,&previousDock,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);g=nil;
    }
    if(!valid){
        if(GSDiagOn() && sc)GSLog(@"dock",@"skip-invalid",[NSString stringWithFormat:@"vc=%@ keepTop=%d",NSStringFromClass(vc.class),keepTop(vc)]);
        return;
    }
    if(g){[g place];return;}
    UISearchBar *b=sc.searchBar ?: candidateBarGS(nav,vc);
    if(!b || dockRejectedGS(b)){
        if(GSDiagOn() && sc)GSLog(@"dock",@"skip-no-bar",[NSString stringWithFormat:@"rej=%d",b?dockRejectedGS(b):0]);
        return;
    }
    if(b.showsScopeBar || b.scopeButtonTitles.count>1){
        GSLog(@"dock",@"skip-scope",NSStringFromClass(b.class));
        return;
    }
    if(!sc && (!b.window || b.window!=nav.view.window || b.bounds.size.width<160 || b.hidden)){
        GSLog(@"dock",@"skip-bare-hidden",[NSString stringWithFormat:@"cls=%@ w=%.0f h=%d",NSStringFromClass(b.class),b.bounds.size.width,b.hidden]);
        return;
    }
    if(!sc && ![b isDescendantOfView:nav.navigationBar]){
        UITableView *table=(UITableView *)ancestorGS(b,UITableView.class);UIView *head=table.tableHeaderView;
        if(!head || !(head==b || ([b isDescendantOfView:head] && head.bounds.size.height<=b.bounds.size.height+24)))return;
    }
    g=[GSUDockHost new];g.owner=vc;g.navigation=nav;g.item=sc?item:nil;g.bar=b;g.controller=sc;
    g.nativeRules=[NSMutableArray array];g.backgroundColor=UIColor.clearColor;
    objc_setAssociatedObject(nav,&previousDock,g,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    NSHashTable<UINavigationController *> *navs=gsDockedNavsGS();
    if(![navs containsObject:nav])[navs addObject:nav];
    GSUDockLink *link=[GSUDockLink new];link.host=g;
    objc_setAssociatedObject(b,&gsDockLink,link,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    NSNotificationCenter *center=NSNotificationCenter.defaultCenter;
    for(NSString *note in @[UITextFieldTextDidBeginEditingNotification,UITextFieldTextDidEndEditingNotification])
        [center addObserver:g selector:@selector(editing:) name:note object:b.searchTextField];
    for(NSString *note in @[UIKeyboardWillChangeFrameNotification,UIKeyboardDidChangeFrameNotification,UIKeyboardDidHideNotification])
        [center addObserver:g selector:@selector(keyboard:) name:note object:nil];
    [g place];
}
static void scheduleDockGS(UINavigationController *nav){
    if(!nav || objc_getAssociatedObject(nav,&queuedDock))return;
    GSUDockHost *existing=objc_getAssociatedObject(nav,&previousDock);
    if(existing && existing.adjusting)return;
    objc_setAssociatedObject(nav,&queuedDock,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UINavigationController *weakNav=nav;
    dispatch_async(dispatch_get_main_queue(),^{
        UINavigationController *n=weakNav;if(!n)return;
        objc_setAssociatedObject(n,&queuedDock,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);updateDockGS(n);
        id<UIViewControllerTransitionCoordinator> tx=n.transitionCoordinator;
        [tx animateAlongsideTransition:nil completion:^(__unused id<UIViewControllerTransitionCoordinatorContext> context){updateDockGS(weakNav);}];
    });
}
static void registerBarGS(UISearchBar *bar){
    GSField(bar.searchTextField);
    if(dockRejectedGS(bar))return;
    GSUDockHost *g=dockHostGS(bar);
    if(g){
        if(!g.adjusting && (bar.superview!=g || !CGRectEqualToRect(bar.frame,g.bounds)))[g refresh];
        return;
    }
    if(!bar.window || !GSOn(@"Floating") || !GSOn(@"Search"))return;
    for(UIResponder *r=bar;r;r=r.nextResponder){
        if(![r isKindOfClass:UIViewController.class])continue;
        UIViewController *v=(UIViewController *)r;
        UINavigationController *nav=[v isKindOfClass:UINavigationController.class]?(UINavigationController *)v:v.navigationController;
        if(!nav)nav=v.presentingViewController.navigationController;
        if(!nav)continue;
        NSHashTable *bars=objc_getAssociatedObject(nav,&candidateKey);
        if(!bars){bars=[NSHashTable weakObjectsHashTable];objc_setAssociatedObject(nav,&candidateKey,bars,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
        [bars addObject:bar];scheduleDockGS(nav);return;
    }
}
static void searchControllerGS(UISearchController *sc){
    GSUDockHost *g=dockHostGS(sc.searchBar);if(g && !g.adjusting){[g place];[g refresh];}
}
