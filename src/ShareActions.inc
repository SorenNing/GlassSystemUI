// Only visible, local ShareSheet action cells. Never infer an action from text.
static char actionKey,expandedKey;
static UIView *findGS(UIView *v,Class cls,int depth){
    if([v isKindOfClass:cls])return v;
    if(depth>0)for(UIView *s in v.subviews){UIView *hit=findGS(s,cls,depth-1);if(hit)return hit;}
    return nil;
}
static void actionsGS(UIViewController *vc){
    UIView *root=vc.viewIfLoaded;
    UIView *old=objc_getAssociatedObject(vc,&actionKey);
    if(!GSOn(@"Share") || !GSOn(@"Layout") || !root.window || UIAccessibilityIsVoiceOverRunning() || objc_getAssociatedObject(vc,&expandedKey)){[old removeFromSuperview];return;}
    Class action=NSClassFromString(@"UIActivityActionCell");
    UICollectionView *cv=(UICollectionView *)ancestorGS(findGS(root,action,8),UICollectionView.class);
    if(!cv || cv.delegate!=(id)vc || cv.dragging || cv.decelerating || root.bounds.size.width<300){[old removeFromSuperview];return;}
    NSMutableArray<NSIndexPath *> *paths=[NSMutableArray array];
    for(NSIndexPath *p in cv.indexPathsForVisibleItems)if([[cv cellForItemAtIndexPath:p] isKindOfClass:action])[paths addObject:p];
    [paths sortUsingSelector:@selector(compare:)];
    if(!paths.count || [paths.firstObject item]!=0){[old removeFromSuperview];return;}
    CGFloat y=CGRectGetMinY([[cv cellForItemAtIndexPath:paths.firstObject] convertRect:[cv cellForItemAtIndexPath:paths.firstObject].bounds toView:root]);
    CGFloat h=root.bounds.size.height-y;
    if(h<110 || y<100){[old removeFromSuperview];return;}
    CGRect frame=CGRectMake(0,y,root.bounds.size.width,h);
    if(old.superview && CGRectEqualToRect(old.frame,frame))return;
    [old removeFromSuperview];
    UIView *row=[[UIView alloc] initWithFrame:frame];row.backgroundColor=UIColor.secondarySystemBackgroundColor;
    NSInteger count=MIN(3,(NSInteger)paths.count);CGFloat w=frame.size.width/(count+1);
    __weak UIViewController *owner=vc;__weak UICollectionView *list=cv;__weak UIView *weakRow=row;
    for(NSInteger i=0;i<=count;i++){
        NSIndexPath *p=i<count?paths[i]:nil;
        UICollectionViewCell *cell=p?[cv cellForItemAtIndexPath:p]:nil;
        UILabel *title=(UILabel *)findGS(cell,UILabel.class,6);
        NSString *name=p?title.text:@"查看更多";
        UIImage *icon=p?[(UIImageView *)findGS(cell,UIImageView.class,6) image]:[UIImage systemImageNamed:@"chevron.down"];
        if(!icon || !name.length || (p && !cell.userInteractionEnabled))return;
        __weak UICollectionViewCell *original=cell;
        UIAction *tap=[UIAction actionWithHandler:^(__unused UIAction *sender){
            UICollectionView *l=list;UIViewController *host=owner;
            if(!host)return;
            UICollectionViewCell *live=p?[l cellForItemAtIndexPath:p]:nil;
            if(!p || !live || live!=original || l.delegate!=(id)host || !live.userInteractionEnabled || ![[(UILabel *)findGS(live,UILabel.class,6) text] isEqual:name]){
                objc_setAssociatedObject(host,&expandedKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);[weakRow removeFromSuperview];return;
            }
            if([l.delegate respondsToSelector:@selector(collectionView:shouldSelectItemAtIndexPath:)] && ![l.delegate collectionView:l shouldSelectItemAtIndexPath:p])return;
            if([l.delegate respondsToSelector:@selector(collectionView:didSelectItemAtIndexPath:)])[l.delegate collectionView:l didSelectItemAtIndexPath:p];
        }];
        UIButton *b=[UIButton buttonWithType:UIButtonTypeCustom primaryAction:tap];b.frame=CGRectMake(i*w,4,w,102);b.accessibilityLabel=name;
        CGFloat d=MIN(62,w-10);GSGlass(b,CGRectMake((w-d)/2,3,d,d),d/2);
        UIImageView *img=[[UIImageView alloc] initWithImage:icon];img.frame=CGRectMake(w/2-14,d/2-11,28,28);img.contentMode=UIViewContentModeScaleAspectFit;img.tintColor=UIColor.labelColor;[b addSubview:img];
        UILabel *label=[[UILabel alloc] initWithFrame:CGRectMake(3,d+5,w-6,34)];label.numberOfLines=2;label.font=[UIFont systemFontOfSize:12];label.textAlignment=NSTextAlignmentCenter;label.text=name;[b addSubview:label];[row addSubview:b];
    }
    objc_setAssociatedObject(vc,&actionKey,row,OBJC_ASSOCIATION_RETAIN_NONATOMIC);[root addSubview:row];
}
