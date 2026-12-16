#include "SearchSurface.inc"
static char queuedDock, previousDock, candidateKey;
static BOOL keepTop(UIViewController *vc){
    if(!GSOn(@"Search") || !GSOn(@"Floating") || !vc || !vc.viewIfLoaded.window || vc.traitCollection.userInterfaceIdiom!=UIUserInterfaceIdiomPhone)return YES;
    if([@[@"com.apple.springboard",@"com.apple.AppStore",@"com.apple.mobileslideshow",@"com.apple.mobilesafari"] containsObject:bundle] || [bundle.lowercaseString containsString:@"spotlight"])return YES;
    for(UITabBarItem *item in vc.tabBarController.tabBar.items){
        NSString *name=[NSString stringWithFormat:@"%@ %@ %@ %@",item.title,item.accessibilityLabel,item.accessibilityIdentifier,item.image];
        for(NSString *term in @[@"搜索",@"搜尋",@"search",@"magnifyingglass",@"検索",@"suche",@"buscar",@"recherche"])if([name localizedCaseInsensitiveContainsString:term])return YES;
        if(!item.title.length && !item.accessibilityLabel.length && ![bundle isEqual:@"com.apple.DocumentsApp"])return YES;
    }
    return NO;
}
@interface GSUDock : NSObject
@property(nonatomic,weak) UIViewController *owner;
@property(nonatomic,weak) UITableView *table;
@property(nonatomic,weak) UINavigationItem *item;
@property(nonatomic,strong) UISearchController *controller;
@property(nonatomic,strong) UIView *header;
@property(nonatomic,weak) UIView *originalParent;
@property(nonatomic,strong) NSArray<NSLayoutConstraint *> *saved;
@property(nonatomic,strong) NSLayoutConstraint *rest;
@property(nonatomic) BOOL wasHidden;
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
    if(self.bar.superview==self.dock)[self.bar removeFromSuperview];
    self.bar.translatesAutoresizingMaskIntoConstraints=self.autoMask;self.bar.backgroundImage=self.background;
    if(!self.bar.superview){self.bar.frame=self.initial;self.bar.hidden=self.wasHidden;}
    if(self.header && self.table && !self.table.tableHeaderView){
        if(self.header!=self.bar && self.originalParent && !self.bar.superview){
            [self.originalParent addSubview:self.bar];[NSLayoutConstraint activateConstraints:self.saved];
        }
        self.table.tableHeaderView=self.header;
    }
    if(self.controller && !self.item.searchController)self.item.searchController=self.controller;
    UIEdgeInsets i=vc.additionalSafeAreaInsets;if(fabs(i.bottom-self.original.bottom-60)<.1){i.bottom-=60;vc.additionalSafeAreaInsets=i;}
}
@end
static void gsInsets(GSUDock *state, UIView *root){
    UITabBar *tab=state.owner.tabBarController.tabBar;
    CGFloat safeBottom=CGRectGetMaxY(root.safeAreaLayoutGuide.layoutFrame),bottom=safeBottom-8;
    if(tab && !tab.hidden && tab.window==root.window && tab.bounds.size.height>1){
        CGRect frame=[tab convertRect:tab.bounds toView:root];
        if(CGRectGetMinY(frame)>root.bounds.size.height*.45){
            CGFloat top=MIN(CGRectGetMinY(frame),CGRectGetMaxY(root.bounds)-root.window.safeAreaInsets.bottom-64);
            bottom=MIN(bottom,top-10);
        }
    }
    if(fabs(state.rest.constant-(bottom-safeBottom))>.25)state.rest.constant=bottom-safeBottom;
}
static UISearchBar *gsFindBar(UIView *v,int depth){
    if([v isKindOfClass:UISearchBar.class])return (UISearchBar *)v;
    if(depth>0)for(UIView *s in v.subviews){UISearchBar *b=gsFindBar(s,depth-1);if(b)return b;}
    return nil;
}
static void updateDockGS(UINavigationController *nav){
    UIViewController *vc=nav.topViewController;
    GSUDock *state=objc_getAssociatedObject(nav,&previousDock);
    UIView *root=nav.viewIfLoaded;
    BOOL valid=vc && root.window && !keepTop(vc) && root.bounds.size.height>400 && !shareBranch(nav.navigationBar);
    if(state){
        BOOL changed=state.item.searchController && state.item.searchController!=state.controller;
        if(state.owner==vc && valid && !changed){
            if(state.controller.active || state.bar.searchTextField.isFirstResponder)return;
            if(state.bar.superview==state.dock){gsInsets(state,root);return;}
        }
        objc_setAssociatedObject(nav,&previousDock,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [state restore];
    }
    if(!valid)return;
    UINavigationItem *item=nav.navigationBar.topItem ?: vc.navigationItem;
    if(!item.searchController && vc.navigationItem.searchController)item=vc.navigationItem;
    UISearchController *sc=item.searchController;
    UISearchBar *b=sc.searchBar ?: gsFindBar(nav.navigationBar,7);
    NSHashTable *registered=objc_getAssociatedObject(nav,&candidateKey);
    if(!b)for(UISearchBar *candidate in registered){
        if(candidate.window && [candidate isDescendantOfView:vc.viewIfLoaded] && !candidate.hidden){b=candidate;break;}
    }
    if(!b || sc.active || b.searchTextField.isFirstResponder || (b.window && b.window!=root.window) || b.showsScopeBar)return;
    UITableView *table=(UITableView *)ancestorGS(b,UITableView.class);
    UIView *header=table.tableHeaderView;
    BOOL headerMatch=header && (header==b || ([b isDescendantOfView:header] && header.bounds.size.height<=b.bounds.size.height+20 && header.subviews.count==1));
    if(!sc && !headerMatch)return;
    state=[GSUDock new];state.owner=vc;state.bar=b;state.initial=b.frame;state.autoMask=b.translatesAutoresizingMaskIntoConstraints;
    state.original=vc.additionalSafeAreaInsets;state.background=b.backgroundImage;state.wasHidden=b.hidden;
    state.controller=sc;state.item=item;
    objc_setAssociatedObject(nav,&previousDock,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if(headerMatch){
        state.table=table;state.header=header;state.originalParent=b.superview;
        if(header!=b){NSMutableArray *cs=[NSMutableArray array];for(NSLayoutConstraint *c in b.superview.constraints){
            if(c.firstItem==b || c.secondItem==b)[cs addObject:c];}
            state.saved=cs;}
        table.tableHeaderView=nil;
    }
    if(sc)item.searchController=nil;
    [b removeFromSuperview];b.hidden=NO;
    UIView *dock=[UIView new];state.dock=dock;dock.translatesAutoresizingMaskIntoConstraints=NO;
    [root addSubview:dock];[dock addSubview:b];b.backgroundImage=[UIImage new];b.translatesAutoresizingMaskIntoConstraints=NO;
    NSLayoutConstraint *rest=[dock.bottomAnchor constraintEqualToAnchor:root.safeAreaLayoutGuide.bottomAnchor constant:-8];rest.priority=749;
    NSMutableArray *cs=[@[[dock.centerXAnchor constraintEqualToAnchor:root.centerXAnchor],[dock.widthAnchor constraintEqualToAnchor:root.safeAreaLayoutGuide.widthAnchor constant:-26],[dock.heightAnchor constraintEqualToConstant:52],rest,[dock.bottomAnchor constraintLessThanOrEqualToAnchor:root.keyboardLayoutGuide.topAnchor constant:-8],[b.leadingAnchor constraintEqualToAnchor:dock.leadingAnchor],[b.trailingAnchor constraintEqualToAnchor:dock.trailingAnchor],[b.topAnchor constraintEqualToAnchor:dock.topAnchor],[b.bottomAnchor constraintEqualToAnchor:dock.bottomAnchor]] mutableCopy];
    state.rest=rest;state.constraints=cs;gsInsets(state,root);[NSLayoutConstraint activateConstraints:cs];
    UIEdgeInsets i=state.original;i.bottom+=60;vc.additionalSafeAreaInsets=i;
    NSLog(@"[GlassSystemUI] dock=%@ controller=%@",headerMatch?@"header":@"navigation",NSStringFromClass(vc.class));
}
static void scheduleDockGS(UINavigationController *nav){
    if(!nav || objc_getAssociatedObject(nav,&queuedDock))return;
    objc_setAssociatedObject(nav,&queuedDock,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UINavigationController *weakNav=nav;
    void (^finish)(void)=^{
        UINavigationController *n=weakNav;if(!n)return;
        updateDockGS(n);
        objc_setAssociatedObject(n,&queuedDock,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    };
    dispatch_async(dispatch_get_main_queue(),^{
        id<UIViewControllerTransitionCoordinator> coordinator=weakNav.transitionCoordinator;
        if(coordinator && [coordinator animateAlongsideTransition:nil completion:^(__unused id<UIViewControllerTransitionCoordinatorContext> context){dispatch_async(dispatch_get_main_queue(),finish);}])return;
        finish();
    });
}
static void registerBarGS(UISearchBar *bar){
    if(!bar.window || !GSOn(@"Floating") || !GSOn(@"Search"))return;
    for(UIResponder *r=bar;r;r=r.nextResponder){
        if(![r isKindOfClass:UIViewController.class])continue;
        UINavigationController *nav=[r isKindOfClass:UINavigationController.class]?(UINavigationController *)r:((UIViewController *)r).navigationController;
        if(!nav)continue;
        NSHashTable *bars=objc_getAssociatedObject(nav,&candidateKey);
        if(!bars){bars=[NSHashTable weakObjectsHashTable];objc_setAssociatedObject(nav,&candidateKey,bars,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
        [bars addObject:bar];scheduleDockGS(nav);break;
    }
}
