QVector<spool::Job> workspaceJobs(const rollstudio::Layout &model,const cutter::Profile &profile,bool fine=false){
    QVector<spool::Job> jobs;
    const auto run=QDateTime::currentDateTime().toString("yyMMdd-hhmmss");
    double width=model.settings.width;
    qint64 total=0;
    for(int i=0;i<model.plan.sheets.size();++i){
        const auto &sheet=model.plan.sheets[i];
        for(auto colour:model.colours(i)){
            QString title=QString("Run %1  P%2  %3  %4").arg(run).arg(i+1).arg(colour,sheet.label);
            try{
                if(jobs.size()>=500)throw QString("Split runs over 500 colour jobs.");
                auto result=prepareArt(model.pass(i,colour),{},sheet.length,true,width,false,0,false,&profile,-1,false,fine);
                if(result.isError())throw result.toString();
                cutting::Plan route(result,sheet.length);
                if(fine)cutting::optimiseDetail(route);
                if(route.order.isEmpty()||route.points*defaultPasses>500000)throw QString("Check paths and pass count.");
                auto bytes=profile.driver.encode(route.output(defaultPasses),width,sheet.length);
                total+=bytes.size();
                if(total>64*1024*1024)throw QString("Split runs over 64 MB.");
                spool::Job job{title,bytes,profile,width,sheet.length,defaultPasses};
                job.inspect();jobs<<job;
            }catch(const QString &error){throw title+"   /   "+error;}
        }
    }
    if(jobs.isEmpty())throw QString("No colour jobs to queue.");
    return jobs;
}

void productionWorkspace(){
    auto profile=jobProfile();profile.name=profile.name.left(60);
    const auto art=visibleArt();
    QSet<QString> inks;for(const auto &part:art)inks.insert(part.colour.name());
    rollstudio::Layout model;
    QDialog dialog(this);dialog.setWindowTitle("Production workspace");dialog.resize(1090,660);
    QGridLayout grid(&dialog);grid.setColumnStretch(0,1);grid.setRowStretch(2,1);
    QLabel header(QString("PRODUCTION      /      %1     •     %2     •     %3     •     %4 mm stock     •     Passes per path  %5")
        .arg(profile.name,profile.dmpl?"DMPL":"HP-GL",profile.port.isEmpty()?"Choose port at send":profile.port)
        .arg(widthMM.value()).arg(defaultPasses));
    header.setWordWrap(true);header.setTextFormat(Qt::PlainText);header.setStyleSheet("background:#142f48;color:white;padding:13px;font-weight:bold;");
    grid.addWidget(&header,0,0,1,2);
    auto *tabs=new QHBoxLayout;grid.addLayout(tabs,1,0);
    QComboBox panel,colour;colour.setObjectName("productionColour");tabs->addWidget(new QLabel("Panel"));tabs->addWidget(&panel,1);
    tabs->addWidget(new QLabel("Vinyl layer"));tabs->addWidget(&colour);
    rollstudio::Map map(model);map.setObjectName("rollMap");grid.addWidget(&map,2,0);
    auto *form=new QFormLayout;grid.addLayout(form,1,1,4,1);
    auto section=[&](QString title){
        auto *label=new QLabel(title);label->setStyleSheet("background:#244761;color:white;font-weight:bold;padding:8px;");
        form->addRow(label);
    };
    section("01    LAYOUT");
    QComboBox mode,marks;
    mode.addItem("Grouped copies",material::Copies);
    if(inks.size()==1)mode.addItem("Separate objects",material::Objects);
    mode.addItem("Overlapping tiles",material::Tiles);
    form->addRow("Arrange",&mode);
    QSpinBox qty;qty.setObjectName("productionQty");qty.setRange(1,500);qty.setValue(copies.value());form->addRow("Copies",&qty);
    QDoubleSpinBox feed,margin,spacing,overlap,x,y;
    auto mm=[](QDoubleSpinBox &box,double value,double maximum){
        box.setDecimals(3);box.setRange(0,maximum);box.setValue(value);box.setSuffix(" mm");box.setKeyboardTracking(false);
    };
    mm(feed,heightMM.value(),heightMM.value());feed.setMinimum(1);
    mm(margin,5,50000);mm(spacing,gap.value(),50000);mm(overlap,10,50000);
    form->addRow("Max feed",&feed);form->addRow("Edge margin",&margin);form->addRow("Piece gap",&spacing);form->addRow("Overlap",&overlap);
    QCheckBox rotate("Allow 90° rotation"),flip("Mirror vinyl");
    rotate.setChecked(true);flip.setChecked(mirror.isChecked());form->addRow(&rotate);form->addRow(&flip);
    QCheckBox detail("Fine detail");detail.setObjectName("workspaceFine");
    detail.setChecked(materialFine());
    detail.setToolTip("Protect small lettering and reduce travel on each layer. Review the blade path before queueing.");
    form->addRow(&detail);
    section("02    REGISTRATION");
    marks.addItems({"Off","Squares  /  6 mm","Diamonds  /  6 mm"});marks.setCurrentIndex(inks.size()>1?1:0);
    form->addRow("Marks",&marks);
    QPushButton nest("Auto nest"),undo("Undo move"),apply("Move"),preview("Preview layer..."),queue("Queue all layers..."),
        manager("Cutting Manager..."),jog("Plotter..."),close("Close");
    for(auto *b:{&nest,&undo,&apply,&preview,&queue,&manager,&jog,&close})b->setAutoDefault(false);
    preview.setObjectName("productionPreview");queue.setObjectName("productionQueue");nest.setObjectName("productionNest");undo.setObjectName("productionUndo");
    nest.setStyleSheet("background:#116e70;color:white;font-weight:bold;padding:9px;");form->addRow(&nest);
    section("03    PLOTTER");
    form->addRow(&jog,&manager);
    auto *positions=new QHBoxLayout;grid.addLayout(positions,3,0);
    QLabel piece;positions->addWidget(&piece);positions->addStretch();
    x.setObjectName("productionX");mm(x,0,widthMM.value());mm(y,0,heightMM.value());
    positions->addWidget(new QLabel("X"));positions->addWidget(&x);positions->addWidget(new QLabel("Y"));positions->addWidget(&y);
    positions->addWidget(&apply);positions->addWidget(&undo);
    QLabel status;status.setTextFormat(Qt::PlainText);status.setWordWrap(true);grid.addWidget(&status,4,0);
    auto *actions=new QHBoxLayout;grid.addLayout(actions,5,0,1,2);actions->addWidget(&close);actions->addStretch();
    actions->addWidget(&preview);actions->addWidget(&queue);
    queue.setStyleSheet("QPushButton{background:#096e6c;color:white;padding:10px;font-weight:bold;}QPushButton:disabled{background:#8194a0;}");
    auto refresh=[&](QString message){
        QSignalBlocker blockX(x),blockY(y);
        bool ready=!model.plan.sheets.isEmpty(),movable=ready&&model.settings.mode!=material::Tiles;
        x.setEnabled(movable);y.setEnabled(movable);apply.setEnabled(movable);undo.setEnabled(!model.undo.isEmpty());
        jog.setEnabled(ready&&!profile.dmpl);preview.setEnabled(ready&&!map.colour.isEmpty());queue.setEnabled(ready);
        piece.setText(ready?"Tile locked":"No placement");
        if(ready){
            const auto &sheet=model.plan.sheets[map.panel];
            if(movable){
                auto box=sheet.boxes[map.piece];x.setValue(box.left());y.setValue(model.settings.height-box.bottom());
                piece.setText(QString("Piece %1 of %2").arg(map.piece+1).arg(sheet.boxes.size()));
            }
            if(message.isEmpty()){
                int jobs=0;double length=0;
                for(int i=0;i<model.plan.sheets.size();++i){
                    int layers=model.colours(i).size();jobs+=layers;length+=layers*model.plan.sheets[i].length;
                }
                message=QString("Panel feed %1 mm    /    Panels  %2    /    Colour jobs  %3    /    Total feed %4 mm\n%5")
                    .arg(sheet.length).arg(panel.count()).arg(jobs).arg(length)
                    .arg(movable?"Drag a piece or enter X and Y from the lower left. Auto nest resets moves.":"Tile positions preserve overlap. Load the matching vinyl for each job.");
            }
        }
        status.setText(message);status.setStyleSheet("background:#e4eef3;color:#173d54;padding:9px;");
        map.update();
    };
    map.changed=refresh;
    for(auto *field:{&x,&y}){
        field->setKeyboardTracking(true);
        connect(field,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,[&]{
            queue.setEnabled(false);preview.setEnabled(false);jog.setEnabled(false);
            status.setText("Position pending. Choose Move to apply it or select a piece to discard it.");
        });
    }
    auto selectPanel=[&]{
        map.dragging=false;map.unsetCursor();map.panel=qMax(0,panel.currentIndex());map.piece=0;
        QSignalBlocker lock(colour);colour.clear();map.colour.clear();
        if(panel.count()){
            auto layers=model.colours(map.panel);
            if(layers.size()>1){
                QPixmap swatch(16,16);swatch.fill(Qt::white);
                QPainter paint(&swatch);
                int count=qMin(4,layers.size());
                for(int j=0;j<count;++j)paint.fillRect(16*j/count,0,16*(j+1)/count-16*j/count,16,QColor(layers[j]));
                paint.end();colour.addItem(QIcon(swatch),"All colours");
            }
            for(auto ink:layers){QPixmap chip(16,16);chip.fill(QColor(ink));colour.addItem(QIcon(chip),ink,ink);}
            map.colour=colour.currentData().toString();
        }
        refresh(model.plan.error);
    };
    auto invalidate=[&]{
        bool tiled=mode.currentData().toInt()==material::Tiles;
        spacing.setEnabled(!tiled);rotate.setEnabled(!tiled);overlap.setEnabled(tiled);
        model=rollstudio::Layout();model.plan.error="Select Auto nest to apply the new settings.";
        QSignalBlocker lock(panel);panel.clear();selectPanel();
    };
    auto build=[&]{
        invalidate();
        material::Settings s;s.width=widthMM.value();s.height=feed.value();s.copies=qty.value();s.margin=margin.value();
        s.gap=spacing.value();s.overlap=overlap.value();s.mirror=flip.isChecked();s.rotate=rotate.isChecked();
        s.mode=material::Mode(mode.currentData().toInt());
        double clearance=material::roundUp((profile.offset+.025)/qMin(1.,qMin(profile.scaleX,profile.scaleY)));
        if(s.margin<clearance||(marks.currentIndex()&&2*clearance>3))
            model.plan.error="Check blade offset, registration clearance and edge margin.";
        else if(s.mode!=material::Tiles&&(s.copies>1||s.mode==material::Objects)&&s.gap<2*clearance)
            model.plan.error=QString("Use at least %1 mm piece gap for this blade offset.").arg(2*clearance);
        else model.nest(art,s,marks.currentIndex());
        QSignalBlocker lock(panel);
        for(int i=0;i<model.plan.sheets.size();++i)panel.addItem(s.mode==material::Tiles?QString("%1   /   %2").arg(i+1).arg(model.plan.sheets[i].label):QString("%1 of %2").arg(i+1).arg(model.plan.sheets.size()));
        selectPanel();
    };
    for(auto *box:{&feed,&margin,&spacing,&overlap})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,invalidate);
    for(auto *box:{&mode,&marks})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,invalidate);
    for(auto *box:{&rotate,&flip})connect(box,&QCheckBox::toggled,&dialog,invalidate);
    connect(&qty,QOverload<int>::of(&QSpinBox::valueChanged),&dialog,invalidate);
    connect(&panel,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,selectPanel);
    connect(&colour,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[&]{map.colour=colour.currentData().toString();refresh({});});
    connect(&nest,&QPushButton::clicked,&dialog,build);
    connect(&apply,&QPushButton::clicked,&dialog,[&]{
        auto box=model.plan.sheets[map.panel].boxes[map.piece];
        bool ok=model.move(map.panel,map.piece,{x.value(),model.settings.height-y.value()-box.height()});
        refresh(ok?QString():"Move rejected. Check panel margins and spacing.");
    });
    connect(&undo,&QPushButton::clicked,&dialog,[&]{
        auto step=model.undo.takeLast();panel.setCurrentIndex(step.panel);map.piece=step.piece;
        model.move(step.panel,step.piece,step.position,false);refresh({});
    });
    connect(&jog,&QPushButton::clicked,&dialog,[&]{
        auto box=model.plan.sheets[map.panel].boxes[map.piece];
        cutter::JogPanel control(profile,model.settings.width,model.plan.sheets[map.panel].length,&dialog,
            QPointF(box.left()*profile.scaleX,(model.settings.height-box.bottom())*profile.scaleY));
        double w=model.settings.width,h=model.plan.sheets[map.panel].length;
        try{
            control.boundarySource=QString("Panel %1    %2").arg(map.panel+1).arg(map.colour.isEmpty()?"All colours":map.colour);
            auto layers=map.colour.isEmpty()?model.colours(map.panel):QStringList{map.colour};
            if(layers.size()>500)throw QString("Choose one vinyl layer.");
            QRectF extent;
            for(const auto &ink:layers){
                auto result=prepareArt(model.pass(map.panel,ink),{},h,true,w,false,0,false,&profile,-1,false,detail.isChecked());
                extent|=inspectedBounds(result,profile,w,h);
            }
            control.setBoundary(extent,h);
        }catch(const QString &error){control.setBoundary({},h,error);}
        control.exec();
    });
    connect(&manager,&QPushButton::clicked,&dialog,[&]{cuttingManager(&dialog);});
    connect(&preview,&QPushButton::clicked,&dialog,[&]{
        double height=model.plan.sheets[map.panel].length,width=model.settings.width;
        auto result=prepareArt(model.pass(map.panel,map.colour),{},height,true,width,false,0,false,&profile,-1,false,detail.isChecked());
        showJob(result,false,QString("Panel %1  ").arg(map.panel+1)+map.colour,height,panelName(map.panel,map.colour),width,false,&profile,false,{},detail.isChecked());
    });
    connect(&queue,&QPushButton::clicked,&dialog,[&]{
        try{auto jobs=workspaceJobs(model,profile,detail.isChecked());cuttingManager(&dialog,nullptr,false,false,&jobs);}
        catch(const QString &error){refresh(error);}
    });
    connect(&close,&QPushButton::clicked,&dialog,&QDialog::reject);
    build();dialog.exec();
}
