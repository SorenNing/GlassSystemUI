// Optimized 0.1.0 local horizontal quick-actions row for all ShareSheets:
// transparent background, circular GlassPlatter buttons, compact height feedback,
// compatible with iOS 17 UIActivityActionGroupCell & independent UICollectionView delegate.
static char shareActionKey,shareExpandedKey,shareCompactHeightKey,shareHiddenCellsKey;
static void shareNotifyCardLayoutGS(UIViewController *vc);
static void shareRestoreHiddenCellsGS(UIViewController *vc){
    NSHashTable<UIView *> *hidden=objc_getAssociatedObject(vc,&shareHiddenCellsKey);
    if(hidden){
        for(UIView *c in hidden.allObjects){
            if(c.alpha<0.99)[UIView performWithoutAnimation:^{c.alpha=1.0;}];
        }
        [hidden removeAllObjects];
        objc_setAssociatedObject(vc,&shareHiddenCellsKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
}
static UIView *shareFindGS(UIView *v,Class cls,int depth){
    if(!v)return nil;
    if([v isKindOfClass:cls])return v;
    if(depth>0)for(UIView *s in v.subviews){UIView *hit=shareFindGS(s,cls,depth-1);if(hit)return hit;}
    return nil;
}
static UIViewController *shareActivityOwnerGS(UIViewController *vc){
    for(UIViewController *cur=vc;cur;cur=cur.parentViewController){
        if([cur isKindOfClass:UIActivityViewController.class])return cur;
    }
    return vc;
}
static void shareActionsClearGS(UIViewController *vc){
    UIView *old=objc_getAssociatedObject(vc,&shareActionKey);
    if(old){[old removeFromSuperview];objc_setAssociatedObject(vc,&shareActionKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
    shareRestoreHiddenCellsGS(vc);
    UIViewController *owner=shareActivityOwnerGS(vc);
    if(objc_getAssociatedObject(owner,&shareCompactHeightKey)){
        objc_setAssociatedObject(owner,&shareCompactHeightKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        shareNotifyCardLayoutGS(owner);
    }
}
static void shareActionsGS(UIViewController *vc){
    UIView *root=vc.viewIfLoaded;
    UIView *old=objc_getAssociatedObject(vc,&shareActionKey);
    UIViewController *owner=shareActivityOwnerGS(vc);
    if(!GSOn(@"Share") || !GSOn(@"Layout") || !root.window || UIAccessibilityIsVoiceOverRunning() ||
       objc_getAssociatedObject(owner,&shareExpandedKey)){
        shareActionsClearGS(vc);return;
    }
    Class actionCls=NSClassFromString(@"UIActivityActionCell");
    Class groupCls=NSClassFromString(@"UIActivityActionGroupCell");
    UIView *sample=shareFindGS(root,actionCls,8) ?: shareFindGS(root,groupCls,8);
    UICollectionView *cv=(UICollectionView *)ancestorGS(sample,UICollectionView.class);
    if(!cv || !shareCollectionTargetGS(cv) || !cv.delegate || cv.dragging || cv.decelerating || root.bounds.size.width<260){
        [old removeFromSuperview];
        if(GSDiagOn())GSLog(@"share",@"actions-skip",[NSString stringWithFormat:@"cv=%@ del=%d w=%.0f",cv?NSStringFromClass(cv.class):@"nil",cv.delegate!=nil,root.bounds.size.width]);
        return;
    }
    NSMutableArray<NSIndexPath *> *paths=[NSMutableArray array];
    BOOL inService=shareIsServiceProcessGS();
    for(NSIndexPath *p in cv.indexPathsForVisibleItems){
        UICollectionViewCell *c=[cv cellForItemAtIndexPath:p];
        if(!c || (!inService && shareHasRemoteGS(c,4)))continue;
        if((actionCls && [c isKindOfClass:actionCls]) || (groupCls && [c isKindOfClass:groupCls]))[paths addObject:p];
    }
    [paths sortUsingSelector:@selector(compare:)];
    if(!paths.count || [paths.firstObject item]!=0){[old removeFromSuperview];shareRestoreHiddenCellsGS(vc);return;}
    UICollectionViewCell *firstCell=[cv cellForItemAtIndexPath:paths.firstObject];
    CGFloat y=CGRectGetMinY([firstCell convertRect:firstCell.bounds toView:root]);
    if(y<90 || root.bounds.size.height-y<96){[old removeFromSuperview];shareRestoreHiddenCellsGS(vc);return;}
    CGFloat rowH=110.0;
    CGRect frame=CGRectMake(0,y,root.bounds.size.width,rowH);
    CGFloat compactH=y+118.0;
    NSNumber *prevCompact=objc_getAssociatedObject(owner,&shareCompactHeightKey);
    if(!prevCompact || fabs(prevCompact.doubleValue-compactH)>2.0){
        objc_setAssociatedObject(owner,&shareCompactHeightKey,@(compactH),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        shareNotifyCardLayoutGS(owner);
    }
    if(old.superview && CGRectEqualToRect(old.frame,frame)){
        NSHashTable<UIView *> *hidden=objc_getAssociatedObject(vc,&shareHiddenCellsKey);
        if(!hidden){hidden=[NSHashTable weakObjectsHashTable];objc_setAssociatedObject(vc,&shareHiddenCellsKey,hidden,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
        for(NSIndexPath *hp in paths){
            UIView *hc=[cv cellForItemAtIndexPath:hp];
            if(hc){[hidden addObject:hc];if(hc.alpha>0.01)[UIView performWithoutAnimation:^{hc.alpha=0.0;}];}
        }
        return;
    }
    [old removeFromSuperview];
    UIView *row=[[UIView alloc] initWithFrame:frame];
    row.backgroundColor=UIColor.clearColor;
    NSInteger count=MIN(3,(NSInteger)paths.count);
    CGFloat w=frame.size.width/(count+1);
    __weak UIViewController *weakOwner=owner;
    __weak UIViewController *weakVC=vc;
    __weak UICollectionView *list=cv;
    __weak UIView *weakRow=row;
    for(NSInteger i=0;i<=count;i++){
        NSIndexPath *p=i<count?paths[i]:nil;
        UICollectionViewCell *cell=p?[cv cellForItemAtIndexPath:p]:nil;
        UILabel *title=(UILabel *)shareFindGS(cell,UILabel.class,6);
        NSString *kvcTitle=p?(NSString *)shareSafeKVCGS(cell,@"title"):nil;
        NSString *name=p?(title.text.length?title.text:([kvcTitle isKindOfClass:NSString.class]?kvcTitle:nil)):@"查看更多";
        UIImage *imgFound=p?[(UIImageView *)shareFindGS(cell,UIImageView.class,6) image]:nil;
        if(p && !imgFound){
            id kvcImg=shareSafeKVCGS(cell,@"image");
            if([kvcImg isKindOfClass:UIImage.class])imgFound=(UIImage *)kvcImg;
        }
        UIImage *icon=p?imgFound:[UIImage systemImageNamed:@"chevron.down"];
        if(!icon || !name.length || (p && !cell.userInteractionEnabled)){shareRestoreHiddenCellsGS(vc);return;}
        __weak UICollectionViewCell *original=cell;
        UIAction *tap=[UIAction actionWithHandler:^(__unused UIAction *sender){
            UICollectionView *l=list;UIViewController *top=weakOwner;UIViewController *hostVC=weakVC;
            if(!top)return;
            UICollectionViewCell *live=p?[l cellForItemAtIndexPath:p]:nil;
            id<UICollectionViewDelegate> del=l.delegate;
            if(!p || !live || live!=original || !del || !live.userInteractionEnabled){
                objc_setAssociatedObject(top,&shareExpandedKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
                objc_setAssociatedObject(top,&shareCompactHeightKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
                [weakRow removeFromSuperview];
                if(hostVC)shareRestoreHiddenCellsGS(hostVC);
                shareNotifyCardLayoutGS(top);
                GSLog(@"share",@"expanded",@"user-tapped-more");
                return;
            }
            if([del respondsToSelector:@selector(collectionView:shouldSelectItemAtIndexPath:)] && ![del collectionView:l shouldSelectItemAtIndexPath:p])return;
            if([del respondsToSelector:@selector(collectionView:didSelectItemAtIndexPath:)])[del collectionView:l didSelectItemAtIndexPath:p];
        }];
        UIButton *b=[UIButton buttonWithType:UIButtonTypeCustom primaryAction:tap];
        b.frame=CGRectMake(i*w,2,w,104);b.accessibilityLabel=name;
        CGFloat d=MIN(60,w-12);
        GSPlatterApply(b,CGRectMake((w-d)/2,3,d,d),d/2,24.0,85.0,68.0,55.0);
        UIImageView *img=[[UIImageView alloc] initWithImage:icon];
        img.frame=CGRectMake(w/2-13,d/2-10,26,26);
        img.contentMode=UIViewContentModeScaleAspectFit;img.tintColor=UIColor.labelColor;
        [b addSubview:img];
        UILabel *label=[[UILabel alloc] initWithFrame:CGRectMake(3,d+5,w-6,34)];
        label.numberOfLines=2;label.font=[UIFont systemFontOfSize:12 weight:UIFontWeightMedium];
        label.textAlignment=NSTextAlignmentCenter;label.textColor=UIColor.labelColor;
        label.text=name;[b addSubview:label];
        [row addSubview:b];
    }
    NSHashTable<UIView *> *hidden=[NSHashTable weakObjectsHashTable];
    for(NSIndexPath *hp in paths){
        UIView *hc=[cv cellForItemAtIndexPath:hp];
        if(hc){[hidden addObject:hc];if(hc.alpha>0.01)[UIView performWithoutAnimation:^{hc.alpha=0.0;}];}
    }
    objc_setAssociatedObject(vc,&shareHiddenCellsKey,hidden,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(vc,&shareActionKey,row,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [root addSubview:row];
    GSLog(@"share",@"actions-row",[NSString stringWithFormat:@"cnt=%ld y=%.0f compact=%.0f",(long)count,y,compactH]);
}
