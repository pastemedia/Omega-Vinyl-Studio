void applySign(Shape *item,signs::Object object){
    if(!object.active())return;
    QPointF anchor(10,10);
    if(item){
        anchor=item->path().boundingRect().topLeft();
        if(item->sign.active())object.transform(item->sign.placement);
    }
    auto footprint=object.footprint();
    auto d=anchor-footprint.boundingRect().topLeft();
    object.transform(QTransform::fromTranslate(d.x(),d.y()));
    footprint.translate(d);
    if(!item){scene.clearSelection();item=add(footprint,"Sign");}
    item->sign=object;item->setBrush(object.style.inks[signs::Face]);item->setPath(footprint);
    item->setData(0,object.style.text.isEmpty()?"Sign artwork":"Sign   "+object.style.text.left(32));
    item->update();commit();
}
void signDesigner(bool fresh=false){
    auto selected=items(true);
    if(!fresh&&selected.size()>1)return warn("Select one closed path or sign, or choose New sign.");
    auto *item=fresh||selected.isEmpty()?nullptr:selected.first();
    signs::Style style;
    if(item){
        if(item->sign.active())style=item->sign.style;
        else{
            if(item->type.active())return warn("Use To paths first to apply sign effects to existing lettering, or choose New sign for editable sign text.");
            if(item->centreline||!curves::closed(item->path()))return warn("Select a closed vector shape.");
            style.text.clear();style.source=item->path();
        }
        style.inks[signs::Face]=item->brush().color();
    }
    signs::Dialog dialog(style,this);
    if(dialog.exec()==QDialog::Accepted)applySign(item,dialog.preview.result.object);
}
