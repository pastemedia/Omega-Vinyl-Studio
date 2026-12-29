{
    Studio shop;shop.widthMM.setValue(500);shop.heightMM.setValue(320);shop.gap.setValue(12);
    QPainterPath badge;badge.addRoundedRect(0,0,132,76,10,10);badge.addRoundedRect(4,4,124,68,7,7);
    QFont font("DejaVu Sans");font.setPixelSize(21);font.setBold(true);
    QPainterPath textPath;textPath.addText(0,0,font,"NORTH");
    textPath.translate(QPointF(66,49)-textPath.boundingRect().center());badge.addPath(textPath);
    QPainterPath peak;peak.moveTo(41,33);peak.lineTo(57,14);peak.lineTo(65,24);peak.lineTo(74,12);
    peak.lineTo(91,33);peak.closeSubpath();
    shop.add(badge,"Decal",QColor("#124366"));shop.add(peak,"Peak",QColor("#e87531"));shop.commit();
    auto original=shop.state();
    rollstudio::Layout model;material::Settings s;s.width=500;s.height=320;s.copies=2;s.rotate=false;
    model.nest(shop.visibleArt(),s,1);
    if(model.plan.sheets.size()!=1||model.colours(0).size()!=2)return 706;
    auto boxes=model.plan.sheets.first().boxes;
    if(model.move(0,0,{0,0})||model.move(0,0,boxes.last().topLeft())||!model.move(0,0,{30,30}))return 707;
    auto navy=model.pass(0,"#124366"),orange=model.pass(0,"#e87531");
    if(navy.size()!=3||orange.size()!=3||navy.last().path!=orange.last().path||
        navy.first().path.boundingRect().center().x()!=orange.first().path.boundingRect().center().x())return 708;
    auto jobs=shop.workspaceJobs(model,shop.jobProfile());
    auto fineJobs=shop.workspaceJobs(model,shop.jobProfile(),true);
    if(fineJobs.size()!=2||fineJobs.first().inspect().isEmpty()||fineJobs.last().inspect().isEmpty())return 725;
    for(int j=0;j<fineJobs.size();++j){
        const auto &queued=fineJobs.at(j);
        auto colour=model.colours(0).at(j);
        auto result=shop.prepareArt(model.pass(0,colour),{},queued.height,true,queued.width,false,0,false,&queued.profile,-1,false,true);
        cutting::Plan preview(result,queued.height);
        cutting::optimiseDetail(preview);
        if(queued.data!=queued.profile.driver.encode(preview.output(queued.passes),queued.width,queued.height))return 726;
    }
    if(jobs.size()!=2||jobs.first().height!=jobs.last().height||jobs.first().data==jobs.last().data)return 709;
    auto traceProfile=shop.jobProfile();traceProfile.driver={100,64,true,true,false};
    auto pass=shop.prepareArt(navy,{},jobs.first().height,true,s.width,false,0,false,&traceProfile);
    auto traceBounds=shop.inspectedBounds(pass,traceProfile,s.width,jobs.first().height);
    cutter::Jog trace(s.width,jobs.first().height,traceProfile.driver);
    auto frame=trace.corners(traceBounds,jobs.first().height);
    if(frame.size()!=5||trace.outline(frame).contains("PD")||!traceBounds.contains(navy.first().path.boundingRect()))return 714;
    s.mode=material::Tiles;s.width=110;s.copies=1;model.nest(shop.visibleArt(),s,2);
    if(model.plan.sheets.size()!=2||model.move(0,0,{14,14}))return 710;
    bool ok=false;
    QTimer::singleShot(120,&shop,[&]{
        auto *d=qobject_cast<QDialog*>(app.activeModalWidget());if(!d)return;
        auto *map=static_cast<rollstudio::Map*>(d->findChild<QWidget*>("rollMap"));
        auto *queue=d->findChild<QPushButton*>("productionQueue");
        d->findChild<QSpinBox*>("productionQty")->setValue(8);
        bool stale=!queue->isEnabled()&&map->layout.plan.sheets.isEmpty();
        d->findChild<QPushButton*>("productionNest")->click();app.processEvents();
        if(stale&&queue->isEnabled()){
            auto first=map->layout.plan.sheets.first().boxes.first();
            QKeyEvent key(QEvent::KeyPress,Qt::Key_Up,Qt::NoModifier);
            QKeyEvent down(QEvent::KeyPress,Qt::Key_Down,Qt::NoModifier);
            app.sendEvent(map,&key);if(map->layout.undo.isEmpty())app.sendEvent(map,&down);
            ok=!map->layout.undo.isEmpty();
            d->findChild<QPushButton*>("productionUndo")->click();
            ok=ok&&map->layout.plan.sheets.first().boxes.first()==first;
            auto *preview=d->findChild<QPushButton*>("productionPreview");
            auto *colour=d->findChild<QComboBox*>("productionColour");
            ok=ok&&!preview->isEnabled()&&colour->count()==3;
            colour->setCurrentIndex(1);
            ok=ok&&preview->isEnabled();
            d->findChild<QDoubleSpinBox*>("productionX")->setValue(0);
            ok=ok&&!queue->isEnabled()&&!preview->isEnabled();
            colour->setCurrentIndex(0);
            ok=ok&&queue->isEnabled()&&map->layout.plan.sheets.first().boxes.first()==first;
        }
        if(app.arguments().contains("--capture"))d->grab().save("workspace60.png");
        d->reject();
    });
    shop.productionWorkspace();
    if(!ok||shop.state()!=original)return 711;
}
