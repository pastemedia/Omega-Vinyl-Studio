{
    QPainterPath box;box.addRect(10,10,40,40);
    stones::Layout sample(box);
    sample.pattern=stones::Grid;sample.generate();
    if(sample.points.size()!=100||sample.sheet(5)!=QSizeF(49.2,49.2))return 361;
    sample.pattern=stones::Honeycomb;sample.generate();
    if(sample.points.size()!=105)return 362;
    for(int i=0;i<sample.points.size();++i)
        for(int j=0;j<i;++j)
            if(QLineF(sample.points[i],sample.points[j]).length()<3.999999)return 363;
    QPainterPath hollow=box;hollow.addRect(23,23,14,14);
    stones::Layout fill(hollow);
    fill.pattern=stones::Grid;fill.generate();
    if(fill.points.isEmpty()||fill.fits({22,25})||fill.fits({30,30})||!fill.fits({20,25}))return 364;
    QPainterPath dot=box;dot.addRect(25,25,.25,.25);
    stones::Layout smallHole(dot);smallHole.pattern=stones::Grid;
    if(smallHole.fits({24.5,25}))return 365;
    QPainterPath strip;strip.addRect(0,0,3.3,40);
    stones::Layout slim(strip);slim.pattern=stones::Honeycomb;slim.generate();
    if(slim.points.size()!=10)return 366;
    QPainterPath line;line.moveTo(10,10);line.lineTo(90,10);
    stones::Layout along(line);along.generate();
    if(along.points.size()!=21)return 367;
    along.pattern=stones::Grid;along.generate();
    if(along.error.isEmpty()||!along.points.isEmpty())return 368;
    QPainterPath large;large.addRect(0,0,400,400);
    stones::Layout limit(large);limit.pattern=stones::Grid;limit.generate();
    if(limit.error.isEmpty()||!limit.points.isEmpty())return 369;

    window.newDocument();window.widthMM.setValue(610);window.heightMM.setValue(420);
    auto *source=window.add(hollow,"Ring");window.commit();
    auto before=window.state();
    int quantity=0;
    QTimer::singleShot(80,&window,[&]{
        auto *d=dynamic_cast<stones::Dialog*>(app.activeModalWidget());
        if(!d)return;
        d->sizePreset.setCurrentIndex(9);
        bool ok=d->diameter.value()==8.7;
        d->sizePreset.setCurrentIndex(3);d->pattern.setCurrentIndex(stones::Grid);
        auto initial=d->model.points;
        if(initial.isEmpty()){d->reject();return;}
        auto p=initial.first();
        d->board.edit(p,false);
        ok=ok&&d->model.points==initial&&d->notice.text().contains("Too close");
        d->board.edit(p,true);
        ok=ok&&d->model.points.size()==initial.size()-1;
        d->undo.click();ok=ok&&d->model.points==initial;
        d->redo.click();d->board.edit(p,false);
        d->reserve.setValue(10);d->margin.setValue(7);
        ok=ok&&d->model.points.size()==initial.size()&&d->count.text().contains(QString::number(initial.size()+(initial.size()+9)/10));
        if(ok){quantity=initial.size();d->accept();}else d->reject();
    });
    window.effects(2);
    if(!quantity||source->isVisible()||window.visibleArt().size()!=1)return 370;
    auto plan=window.prepareArt(window.visibleArt(),"",420,false);
    if(plan.isError()||plan.property("open").toInt()||plan.property("duplicates").toInt()||
       plan.property("paths").toVariant().toList().size()!=quantity)return 371;
    window.undo(-1);
    if(window.state()!=before)return 372;
}
