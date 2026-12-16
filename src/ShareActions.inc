// Only visible, local ShareSheet action cells. Never infer an action from text.
static char actionKey,expandedKey;
@interface GSUActionRow : UIView
@property(nonatomic,weak) UICollectionView *list;
@property(nonatomic,strong) UIView *touchGuard;
@property(nonatomic,strong) CAShapeLayer *clip;
@property(nonatomic,strong) UIColor *savedColor;
@property(nonatomic,strong) UIColor *savedRootColor;
@property(nonatomic) BOOL scrolling;
@property(nonatomic,copy) NSArray<NSIndexPath *> *paths;
@end
@implementation GSUActionRow
- (void)willMoveToSuperview:(UIView *)parent {
    if(!parent && self.superview){
        [self.touchGuard removeFromSuperview];
        if(self.list.layer.mask==self.clip)self.list.layer.mask=nil;
        self.list.scrollEnabled=self.scrolling;
        self.list.backgroundColor=self.savedColor;
        self.superview.backgroundColor=self.savedRootColor;
    }
    [super willMoveToSuperview:parent];
}
@end
static void restoreRowGS(UIViewController *vc){
    UIView *old=objc_getAssociatedObject(vc,&actionKey);
    if(!old)return;
    [old removeFromSuperview];objc_setAssociatedObject(vc,&actionKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    gsCompactShare(vc,0);
}
static UIView *findGS(UIView *v,Class cls,int depth){
    if([v isKindOfClass:cls])return v;
    if(depth>0)for(UIView *s in v.subviews){UIView *hit=findGS(s,cls,depth-1);if(hit)return hit;}
    return nil;
}
static void actionsGS(UIViewController *vc){
    UIView *root=vc.viewIfLoaded;
    GSUActionRow *old=objc_getAssociatedObject(vc,&actionKey);
    if(!GSOn(@"Share") || !GSOn(@"Layout") || !root.window || UIAccessibilityIsVoiceOverRunning() || objc_getAssociatedObject(vc,&expandedKey)){restoreRowGS(vc);return;}
    Class action=NSClassFromString(@"UIActivityActionCell");
    UICollectionView *cv=(UICollectionView *)ancestorGS(findGS(root,action,8),UICollectionView.class);
    if(!cv || cv.delegate!=(id)vc || cv.dragging || cv.decelerating || root.bounds.size.width<300){restoreRowGS(vc);return;}
    NSMutableArray<NSIndexPath *> *paths=[NSMutableArray array];
    for(NSIndexPath *p in cv.indexPathsForVisibleItems)if([[cv cellForItemAtIndexPath:p] isKindOfClass:action])[paths addObject:p];
    [paths sortUsingSelector:@selector(compare:)];
    if(!paths.count || [paths.firstObject item]!=0){restoreRowGS(vc);return;}
    CGFloat y=CGRectGetMinY([[cv cellForItemAtIndexPath:paths.firstObject] convertRect:[cv cellForItemAtIndexPath:paths.firstObject].bounds toView:root]);
    if(root.bounds.size.height-y<106 || y<100 || root==cv || (cv.layer.mask && cv.layer.mask!=old.clip)){restoreRowGS(vc);return;}
    CGRect frame=CGRectMake(12,y,root.bounds.size.width-24,106);
    if(old.superview && old.list==cv && cv.layer.mask==old.clip && CGRectEqualToRect(old.frame,frame) && [old.paths isEqualToArray:paths]){
        gsCompactShare(vc,CGRectGetMaxY(frame));return;
    }
    GSUActionRow *row=[[GSUActionRow alloc] initWithFrame:frame];row.backgroundColor=UIColor.clearColor;
    UIView *separator=[[UIView alloc] initWithFrame:CGRectMake(15,0,frame.size.width-30,.5)];
    separator.backgroundColor=UIColor.separatorColor;[row addSubview:separator];
    NSInteger count=MIN(3,(NSInteger)paths.count);CGFloat w=frame.size.width/(count+1);
    __weak UIViewController *owner=vc;__weak UICollectionView *list=cv;
    for(NSInteger i=0;i<=count;i++){
        NSIndexPath *p=i<count?paths[i]:nil;
        UICollectionViewCell *cell=p?[cv cellForItemAtIndexPath:p]:nil;
        UILabel *title=(UILabel *)findGS(cell,UILabel.class,6);
        NSString *name=p?title.text:@"查看更多";
        UIImage *icon=p?[(UIImageView *)findGS(cell,UIImageView.class,6) image]:[UIImage systemImageNamed:@"chevron.down"];
        if(!icon || !name.length || (p && !cell.userInteractionEnabled)){restoreRowGS(vc);return;}
        __weak UICollectionViewCell *original=cell;
        UIAction *tap=[UIAction actionWithHandler:^(__unused UIAction *sender){
            UICollectionView *l=list;UIViewController *host=owner;
            if(!host)return;
            UICollectionViewCell *live=p?[l cellForItemAtIndexPath:p]:nil;
            if(!p || !live || live!=original || l.delegate!=(id)host || !live.userInteractionEnabled || ![[(UILabel *)findGS(live,UILabel.class,6) text] isEqual:name]){
                objc_setAssociatedObject(host,&expandedKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);restoreRowGS(host);return;
            }
            if([l.delegate respondsToSelector:@selector(collectionView:shouldSelectItemAtIndexPath:)] && ![l.delegate collectionView:l shouldSelectItemAtIndexPath:p])return;
            if([l.delegate respondsToSelector:@selector(collectionView:didSelectItemAtIndexPath:)])[l.delegate collectionView:l didSelectItemAtIndexPath:p];
        }];
        UIButton *b=[UIButton buttonWithType:UIButtonTypeCustom primaryAction:tap];b.frame=CGRectMake(i*w,4,w,102);b.accessibilityLabel=name;
        CGFloat d=MIN(62,w-10);GSGlass(b,CGRectMake((w-d)/2,3,d,d),d/2);
        UIImageView *img=[[UIImageView alloc] initWithImage:icon];img.frame=CGRectMake(w/2-14,d/2-11,28,28);img.contentMode=UIViewContentModeScaleAspectFit;img.tintColor=UIColor.labelColor;[b addSubview:img];
        UILabel *label=[[UILabel alloc] initWithFrame:CGRectMake(3,d+5,w-6,34)];label.numberOfLines=2;label.font=[UIFont systemFontOfSize:12];label.textAlignment=NSTextAlignmentCenter;label.text=name;[b addSubview:label];[row addSubview:b];
    }
    [old removeFromSuperview];
    row.paths=paths;row.list=cv;row.scrolling=cv.scrollEnabled;
    row.savedColor=cv.backgroundColor;row.savedRootColor=root.backgroundColor;
    CGRect cut=[root convertRect:CGRectMake(0,0,root.bounds.size.width,y) toView:cv];
    CAShapeLayer *clip=[CAShapeLayer layer];clip.frame=cv.bounds;
    clip.path=[UIBezierPath bezierPathWithRect:CGRectOffset(cut,-cv.bounds.origin.x,-cv.bounds.origin.y)].CGPath;
    row.clip=clip;cv.layer.mask=clip;cv.scrollEnabled=NO;
    root.backgroundColor=UIColor.clearColor;cv.backgroundColor=UIColor.clearColor;
    row.touchGuard=[[UIView alloc] initWithFrame:CGRectMake(0,y,root.bounds.size.width,root.bounds.size.height-y)];
    row.touchGuard.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    row.touchGuard.accessibilityElementsHidden=YES;
    [root addSubview:row.touchGuard];
    gsCompactShare(vc,CGRectGetMaxY(frame));
    objc_setAssociatedObject(vc,&actionKey,row,OBJC_ASSOCIATION_RETAIN_NONATOMIC);[root addSubview:row];
}
