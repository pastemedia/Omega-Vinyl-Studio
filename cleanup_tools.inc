QList<Shape*> cleanupTargets(){
    bool selected=!items(true).isEmpty();
    QList<Shape*> result;
    for(auto *item:items(selected))
        if(item->isVisible()&&!item->locked&&!item->layered())result<<item;
    return result;
}
cleanup::Items cleanupSource(const QList<Shape*> &targets){
    cleanup::Items result;
    for(auto *item:targets)result.append(cleanup::Item{item->mapToScene(item->path()),item->brush().color(),item->batch,item->centreline});
    return result;
}
void applyCleanup(const QList<Shape*> &targets,const cleanup::Result &result){
    if(!result.error.isEmpty()||result.items.size()!=targets.size())return;
    busy=true;
    for(int i=0;i<targets.size();++i){
        auto *item=targets[i];auto &path=result.items[i].path;
        if(path.isEmpty())delete item;
        else if(path!=item->mapToScene(item->path())){
            item->setPath(path);item->setPos(0,0);
        }
    }
    busy=false;commit();
    statusBar()->showMessage("Vector cleanup    /    "+cleanup::stats(result.after).replace('\n',"    /    "),6500);
}
void cleanupVectors(bool quick=false){
    auto targets=cleanupTargets();
    if(targets.isEmpty())return warn("Select visible, unlocked paths. Use To paths on a copy of live lettering or signs first.");
    qint64 count=0;
    for(auto *item:targets)count+=item->path().elementCount();
    if(count>150000||targets.size()>10000)return warn("Select a smaller batch of paths for cleanup.");
    auto source=cleanupSource(targets);
    if(quick){
        auto result=cleanup::clean(source,{});
        if(!result.error.isEmpty())return warn(result.error);
        if(!result.after.crossings&&!result.after.limited&&!result.ambiguous)return applyCleanup(targets,result);
    }
    cleanup::Dialog dialog(source,this);
    if(dialog.exec()==QDialog::Accepted)applyCleanup(targets,dialog.result);
}
