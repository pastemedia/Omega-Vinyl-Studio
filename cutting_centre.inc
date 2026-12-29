void connectionWizard(){
    cutter::ConnectionWizard wizard(profiles.current(),this);
    if(wizard.exec()!=QDialog::Accepted||!wizard.passed)return;
    auto next=profiles;
    next.list[next.active]=wizard.draft;
    if(!next.save(profileFile))return warn("Could not save the connection.");
    profiles=next;displayProfile();
}
bool storeBladeOffset(double value){
    if(!std::isfinite(value)||value<0||value>2)return false;
    if(materialName.isEmpty()){
        auto next=profiles;
        next.list[next.active].offset=value;
        if(!next.save(profileFile))return false;
        profiles=next;
    }else{
        QSettings store(QFileInfo(recovery).absolutePath()+"/materials.ini",QSettings::IniFormat);
        store.setValue(materialName+"/offset",value);store.sync();
        if(store.status()!=QSettings::NoError)return false;
        materialSettings.offset=value;
    }
    displayProfile();return true;
}
void bladeCalibration(){
    QDialog dialog(this);dialog.setWindowTitle("Blade offset calibration");
    auto *form=new QFormLayout(&dialog);
    auto note=[&](QString text){
        auto *label=new QLabel(text);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);
        label->setFixedWidth(440);form->addRow(label);
    };
    const auto base=jobProfile();
    note("Target   /   "+(materialName.isEmpty()?"Cutter profile   "+base.name:"Material preset   "+materialName));
    note("Use scrap and check blade depth first. Set software offset to zero if the cutter already compensates. Move the origin to fresh material before each trial.");
    QDoubleSpinBox offset;offset.setRange(0,2);offset.setSingleStep(.05);offset.setSuffix(" mm");offset.setValue(base.offset);
    form->addRow("Trial offset",&offset);
    auto *test=new QPushButton("Preview square and triangle...");
    form->addRow(test);
    note("Rounded corners usually need more offset. Hooks or spurs usually need less. Adjust in 0.05 mm steps. Each trial uses one pass and zero overcut.");
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto *apply=buttons.addButton("Save offset",QDialogButtonBox::AcceptRole);form->addRow(&buttons);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(test,&QPushButton::clicked,&dialog,[&]{
        auto p=base;p.offset=offset.value();p.overcut=0;
        auto job=js.globalObject().property("testPattern").call({widthMM.value(),heightMM.value(),js.toScriptValue(p.options())});
        showJob(job,true,{},heightMM.value(),"offset-test.plt",0,false,&p);
    });
    connect(apply,&QPushButton::clicked,&dialog,[&]{
        if(storeBladeOffset(offset.value()))dialog.accept();
        else warn("Offset could not be saved.");
    });
    dialog.exec();
}
cutter::Profile penProfile() const{
    auto p=profiles.current();
    p.offset=p.overcut=0;
    p.speed=p.force=0;
    return p;
}
void cuttingCentre(){
    QDialog dialog(this);
    dialog.setWindowTitle("Cutting Console   /   Omega Vinyl Studio");
    dialog.resize(1060,650);
    QGridLayout layout(&dialog);layout.setColumnStretch(0,1);layout.setRowStretch(1,1);
    auto *controls=new QVBoxLayout;
    layout.addLayout(controls,0,1,3,1);
    auto heading=[&](QString text){
        auto *label=new QLabel(text);
        label->setStyleSheet("background:#19334c;color:white;padding:9px;font-weight:bold;");
        controls->addWidget(label);
    };
    auto detail=[&]{
        auto *label=new QLabel;label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setFixedWidth(295);
        label->setStyleSheet("padding:4px;");controls->addWidget(label);return label;
    };
    heading("01    CUTTER");
    auto *device=detail();
    auto *connectPort=new QPushButton("Connection wizard...");
    auto *edit=new QPushButton("Cutter profiles...");
    auto *diagnose=new QPushButton("Diagnostics...");
    auto *links=new QHBoxLayout;links->addWidget(connectPort);links->addWidget(diagnose);
    controls->addLayout(links);controls->addWidget(edit);
    connect(diagnose,&QPushButton::clicked,&dialog,[&]{diagnostics();});
    auto *manual=new QPushButton("Manual plotter control...");controls->addWidget(manual);

    heading("02    MATERIAL");
    auto *settings=detail();
    auto *presets=new QPushButton("Material presets...");
    auto *blade=new QPushButton("Blade offset calibration...");
    auto *trial=new QPushButton("Preview test cut...");
    for(auto *button:{presets,blade})controls->addWidget(button);
    heading("03    TEST AND PRODUCTION");
    QComboBox patterns;patterns.setObjectName("testPatterns");
    patterns.addItems({"15 mm square + triangle","15 mm circle + diamond","15 mm corner ladder"});
    controls->addWidget(&patterns);controls->addWidget(trial);
    auto *roll=new QPushButton("Roll production...");controls->addWidget(roll);
    controls->addStretch();
    auto *run=new QPushButton("Simulate and review...");
    run->setStyleSheet("background:#087870;color:white;padding:10px;font-weight:bold;");
    controls->addWidget(run);
    auto *close=new QPushButton("Close");controls->addWidget(close);
    auto art=visibleArt();
    QComboBox colour;
    QStringList colours;
    for(auto &part:art){
        QString name=part.colour.name();
        if(colours.contains(name))continue;
        colours<<name;
        QPixmap chip(16,16);chip.fill(part.colour);
        colour.addItem(QIcon(chip),"Vinyl   "+name,name);
    }
    if(colours.size()!=1)colour.addItem("All visible colours",QString());
    auto *bar=new QHBoxLayout;
    QComboBox tool;tool.setObjectName("outputTool");
    tool.addItems({"Vinyl blade","Pen plot"});
    bar->addWidget(&tool);
    bar->addWidget(new QLabel("OUTPUT"));bar->addWidget(&colour);
    bar->addStretch();
    bar->addWidget(new QLabel(QString("%1 × %2 mm   /   Copies %3%4").arg(widthMM.value()).arg(heightMM.value())
        .arg(copies.value()).arg(mirror.isChecked()?"   /   Mirrored":"")));
    layout.addLayout(bar,0,0);
    QGraphicsScene canvas;consoleui::RollView screen(&canvas);
    screen.setObjectName("rollMap");screen.setCursor(Qt::CrossCursor);
    screen.setToolTip("Click to stage a target. The machine will not move.");
    screen.setRenderHint(QPainter::Antialiasing);screen.setBackgroundBrush(QColor("#dce5ed"));
    screen.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);screen.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout.addWidget(&screen,1,0);
    QLabel report;report.setWordWrap(true);report.setTextFormat(Qt::PlainText);
    auto *foot=new QVBoxLayout;layout.addLayout(foot,2,0);
    auto *caption=new QLabel("ROLL MAP     /     Click to stage a target from the lower-left origin");
    caption->setStyleSheet("background:#19334c;color:white;padding:8px;font-weight:bold;");
    foot->addWidget(caption);
    QDoubleSpinBox tx,ty,margin;
    auto *coords=new QHBoxLayout;foot->addLayout(coords);
    for(auto *box:{&tx,&ty,&margin}){
        box->setKeyboardTracking(false);box->setSuffix(" mm");
        box->setMaximum(box==&tx?widthMM.value():box==&ty?heightMM.value():qMin(widthMM.value(),heightMM.value())/2);
        coords->addWidget(box,1);
    }
    tx.setPrefix("X   ");ty.setPrefix("Y   ");margin.setPrefix("Margin   ");
    margin.setObjectName("clearance");margin.setToolTip("Minimum clearance from every sheet edge for production paths.");
    auto *stage=new QPushButton("Position tool...");stage->setToolTip("Open manual control, connect, then choose Stage console target.");coords->addWidget(stage);
    QCheckBox place("Place artwork at target");place.setObjectName("placeAtTarget");
    place.setToolTip("Move the lower-left of all visible artwork for this job. Leave room for blade compensation and weed borders.");
    auto *actions=new QHBoxLayout;foot->addLayout(actions);
    QCheckBox fine("Fine detail");fine.setObjectName("fineDetail");
    fine.setToolTip("Protect small loops up to 25 mm, limit overcut, refine blade pivots and reduce travel in preview.");
    actions->addWidget(&place);actions->addWidget(&fine);actions->addStretch();
    auto *history=new QPushButton("Queue and history...");
    auto *repeat=new QPushButton("Queue last cut again...");
    actions->addWidget(history);actions->addWidget(repeat);
    foot->addWidget(&report);
    for(auto *b:dialog.findChildren<QPushButton*>())b->setAutoDefault(false);
    connect(history,&QPushButton::clicked,&dialog,[&]{cuttingManager(&dialog);});
    connect(repeat,&QPushButton::clicked,&dialog,[&]{cuttingManager(&dialog,nullptr,false,true);});
    auto target=[&]{return QPointF(tx.value(),ty.value());};
    connect(manual,&QPushButton::clicked,&dialog,[&]{manualPlotter();});
    connect(stage,&QPushButton::clicked,&dialog,[&]{
        cutter::JogPanel panel(profiles.current(),widthMM.value(),heightMM.value(),&dialog,target());
        panel.exec();
    });
    QJSValue job;
    QSpinBox speed,force;
    auto resetTool=[&]{
        QSignalBlocker a(speed),b(force);
        QSignalBlocker guard(fine);fine.setChecked(materialFine());
        auto p=jobProfile();speed.setValue(p.speed);force.setValue(p.force);
    };
    auto *tuning=new QHBoxLayout;
    for(auto *box:{&speed,&force}){
        box->setRange(0,100);box->setSpecialValueText("Device");box->setKeyboardTracking(false);
        box->setToolTip("This session only. Use values supported by the cutter. Zero omits the command.");
        tuning->addWidget(new QLabel(box==&speed?"VS speed":"FS force"));
        tuning->addWidget(box,1);
    }
    controls->insertLayout(7,tuning);resetTool();
    auto outputProfile=[&]{
        if(tool.currentIndex()==1)return penProfile();
        auto p=jobProfile();p.speed=speed.value();p.force=force.value();return p;
    };
    auto refresh=[&]{
        bool pen=tool.currentIndex()==1;
        auto p=outputProfile();speed.setEnabled(!pen&&!p.dmpl);force.setEnabled(!pen&&!p.dmpl);
        manual->setEnabled(!p.dmpl);stage->setEnabled(!p.dmpl);
        fine.setEnabled(!pen);roll->setEnabled(!pen);patterns.setEnabled(!pen);
        for(auto *b:{presets,blade,trial})b->setEnabled(!pen);
        run->setText(pen?"Review pen plot...":"Simulate and review...");
        bool found=false;
        for(auto port:QSerialPortInfo::availablePorts())if(port.portName()==p.port)found=true;
        device->setText(profiles.current().name+"   /   "+p.language()+"\n"+(p.port.isEmpty()?QString("Choose port when sending"):p.port+(found?"   /   Listed":"   /   Offline"))+
            QString("\n%1 baud   /   8N1   /   Flow %2").arg(p.baud).arg(cutter::flows().at(p.flow))+"\n"+p.driver.description());
        settings->setText((materialName.isEmpty()?"Cutter defaults":materialName)+
            QString("\nOffset %1 mm   /   Overcut %2 mm\nSpeed %3   /   Force %4   /   Passes %5").arg(p.offset).arg(p.overcut)
            .arg(p.speed?QString::number(p.speed):"device").arg(p.force?QString::number(p.force):"device").arg(defaultPasses));
        if(pen)settings->setText("Pen plot   /   One pass by default\nDevice speed and pressure. No blade compensation, overcut or weed borders.");
        screen.target=target();screen.margin=margin.value();
        caption->setText(place.isChecked()?"ROLL MAP     /     Artwork anchored at the orange target":"ROLL MAP     /     Click to stage a target from the lower-left origin");
        auto prepared=place.isChecked()?consoleui::placed(art,heightMM.value(),target()):art;
        job=prepareArt(prepared,colour.currentData().toString(),heightMM.value(),false,0,false,0,pen,&p,-1,false,fine.isChecked());
        canvas.clear();canvas.setSceneRect(0,0,widthMM.value(),heightMM.value());
        canvas.addRect(canvas.sceneRect(),QPen(Qt::gray,0),QBrush(Qt::white));
        QString error=job.isError()?job.toString():QString();
        QStringList results;
        bool review=false;
        if(error.isEmpty()){
            cutting::Plan plan(job,heightMM.value());
            if(plan.order.isEmpty()||plan.points*(pen?1:defaultPasses)>500000)error="Reduce passes or simplify the artwork.";
            else{
                auto bytes=p.driver.encode(plan.output(1),widthMM.value(),heightMM.value());
                if(bytes.isEmpty())error="A path collapses or exceeds the sheet at this device resolution.";
                else if(!consoleui::fits({"Console",bytes,p,widthMM.value(),heightMM.value(),1},margin.value()))
                    error="A tool path enters the edge margin. Reposition artwork or adjust clearance.";
            }
            int duplicates=job.property("duplicates").toInt(),open=job.property("open").toInt(),shared=job.property("shared").toInt();
            cutting::SmartCut audit(plan);
            review=duplicates||open||shared||audit.affected;
            results<<QString("Paths %1   /   Open contours %2   /   Duplicates removed %3").arg(plan.paths.size()).arg(open).arg(duplicates);
            if(fine.isChecked()&&!pen){
                auto info=job.property("detail");
                results<<QString("Fine detail   /   %1 small loops   /   %2 starts moved   /   %3 sharp pivots   /   %4 overcuts limited")
                    .arg(info.property("small").toInt()).arg(info.property("starts").toInt())
                    .arg(info.property("pivots").toInt()).arg(info.property("limited").toInt());
            }
            if(duplicates)results<<"Source contours   "+job.property("examples").toVariant().toStringList().join(", ");
            if(audit.affected)results<<QString("Red edges repeat %1 mm per pass. Review in simulation.").arg(audit.repeated,0,'f',2);
            else if(shared)results<<QString("Repeated segments retained   %1. Check overlapping edges.").arg(shared);
            if(open)results<<"Open paths may be intentional for plotting. Check before weeding.";
            QPainterPath cuts,weeds;
            for(auto &path:plan.paths)(path.kind=="Art"?cuts:weeds).addPolygon(path.points);
            canvas.addPath(cuts,QPen(QColor("#087870"),0));
            canvas.addPath(weeds,QPen(QColor("#8556ba"),0));
            QPen repeated(QColor("#e13356"),3.5);repeated.setCosmetic(true);
            canvas.addPath(audit.marks,repeated);
        }
        run->setEnabled(error.isEmpty());
        report.setStyleSheet(QString("padding:11px;color:white;background:%1;").arg(!error.isEmpty()?"#9c3636":review?"#80521c":"#12625e"));
        report.setText(error.isEmpty()?QString(review?"PREFLIGHT    /    Review artwork\n":"PREFLIGHT    /    Geometry checked\n")+results.join("\n"):
            "PREFLIGHT    /    Output blocked\n"+error);
        QTimer::singleShot(0,&dialog,[&]{screen.fitInView(canvas.sceneRect(),Qt::KeepAspectRatio);});
    };
    auto updateTarget=[&]{
        screen.target=target();screen.viewport()->update();
        if(place.isChecked())refresh();
    };
    for(auto *box:{&tx,&ty})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,updateTarget);
    screen.stage=[&](QPointF point){
        QSignalBlocker a(tx),b(ty);tx.setValue(point.x());ty.setValue(point.y());updateTarget();
    };
    connect(&place,&QCheckBox::toggled,&dialog,[&]{refresh();});
    connect(&fine,&QCheckBox::toggled,&dialog,[&]{refresh();});
    connect(&margin,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,[&]{refresh();});
    for(auto *box:{&speed,&force})
        connect(box,QOverload<int>::of(&QSpinBox::valueChanged),&dialog,[&]{refresh();});
    connect(&tool,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[&]{refresh();});
    connect(&colour,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[&]{refresh();});
    connect(connectPort,&QPushButton::clicked,&dialog,[&]{connectionWizard();refresh();});
    connect(edit,&QPushButton::clicked,&dialog,[&]{editProfiles();resetTool();refresh();});
    connect(presets,&QPushButton::clicked,&dialog,[&]{materials();resetTool();refresh();});
    connect(blade,&QPushButton::clicked,&dialog,[&]{bladeCalibration();refresh();});
    connect(trial,&QPushButton::clicked,&dialog,[&]{
        auto p=outputProfile();
        auto pattern=js.globalObject().property("testPattern").call({widthMM.value(),heightMM.value(),js.toScriptValue(p.options()),patterns.currentIndex()});
        showJob(pattern,true,{},heightMM.value(),"test.plt",0,false,&p,false,patterns.currentText());
    });
    connect(roll,&QPushButton::clicked,&dialog,[&]{rollProduction(outputProfile(),colour.currentData().toString());});
    connect(run,&QPushButton::clicked,&dialog,[&]{
        bool pen=tool.currentIndex()==1;
        auto profile=outputProfile();
        showJob(job,false,colour.currentData().toString(),heightMM.value(),pen?"pen.plt":"job.plt",0,false,&profile,pen,{},fine.isChecked()&&!pen);
    });
    connect(close,&QPushButton::clicked,&dialog,&QDialog::reject);
    refresh();dialog.exec();
}
