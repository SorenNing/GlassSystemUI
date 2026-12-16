// Direct native material replacement for ShareSheet action cells only.
// Never insert overlays, hide native labels/images, or mutate layout classes.
static void shareScanCellSystemBgGS(UIView *view,UIView *root,UIView *owner,GSUShareState *__strong *state,NSInteger depth,NSInteger *budget){
    if(!view || depth<=0 || --*budget<0 || view.hidden || view.alpha<.02 || shareRemoteGS(view))return;
    if([view isKindOfClass:UIVisualEffectView.class]){
        if(shareVisibleGS(view))applyShareMaterialGS((UIVisualEffectView *)view,root,owner,state);
        return;
    }
    if([view isKindOfClass:UIControl.class] || [view isKindOfClass:UILabel.class] || [view isKindOfClass:UIImageView.class])return;
    for(UIView *child in view.subviews){
        if(*budget<=0)break;
        shareScanCellSystemBgGS(child,root,owner,state,depth-1,budget);
    }
}
static void shareScanCellGS(UIView *view,UIView *cell,GSUShareState *__strong *state,NSInteger depth,NSInteger *budget){
    if(!view || depth<=0 || --*budget<0 || view.hidden || view.alpha<.02 || shareRemoteGS(view))return;
    if(shareClassGS(view,@"_UISystemBackgroundView")){
        shareScanCellSystemBgGS(view,view,cell,state,6,budget);
        return;
    }
    if(view!=cell && ([view isKindOfClass:UIControl.class] || [view isKindOfClass:UILabel.class] ||
        [view isKindOfClass:UIImageView.class] || [view isKindOfClass:UIVisualEffectView.class]))return;
    for(UIView *child in view.subviews){
        if(*budget<=0)break;
        shareScanCellGS(child,cell,state,depth-1,budget);
    }
}
static void renderShareCellGS(UICollectionViewCell *cell){
    if(!shareNativeGroupGS(cell) || !cell.window || !GSOn(@"Share") || !shareVisibleGS(cell)){
        restoreShareGS(cell);return;
    }
    GSUShareState *state=beginShareGS(cell);
    NSInteger budget=48;
    shareScanCellGS(cell,cell,&state,5,&budget);
    pruneShareGS(cell,state);
}
static void shareCellGS(UICollectionViewCell *cell){
    if(!shareNativeGroupGS(cell))return;
    NSHashTable<UIView *> *owners=shareManagedGS();
    if(![owners containsObject:cell])[owners addObject:cell];
    queueShareGS(cell);
}
