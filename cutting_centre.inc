void cutterConnections(QWidget *owner){
    cutter::Connectivity centre(profiles,owner);
    centre.save=[&](int index,cutter::Profile p){
        auto next=profiles;
        next.list[index]=p;
        if(!next.save(profileFile)){warn("Could not save the cutter connection.");return false;}
        profiles=next;displayProfile();return true;
    };
    centre.exec();
}
void connectionWizard(){
    cutter::ConnectionWizard wizard(profiles.current(),this,profiles.list);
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
    QHBoxLayout layout(&dialog);
    auto *form=new QFormLayout;
    auto *right=new QVBoxLayout;
    layout.addLayout(form);layout.addLayout(right);
    auto note=[](QString text){
        auto *label=new QLabel(text);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);
        label->setFixedWidth(420);return label;
    };
    auto heading=[&](QString text){
        auto *label=note(text);
        label->setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:11px;");
        return label;
    };
    const auto base=jobProfile();
    form->addRow(heading("01    /    TRIAL SETTINGS"));
    form->addRow(note("Set blade depth on scrap. Disable cutter compensation or keep software offset at zero. Use a fresh origin for each test."));
    QDoubleSpinBox offset,extra;
    for(auto *box:{&offset,&extra}){box->setSingleStep(.05);box->setSuffix(" mm");}
    offset.setRange(0,2);offset.setValue(base.offset);
    extra.setRange(0,5);extra.setObjectName("trialOvercut");
    QComboBox pattern,pivot;
    pattern.setObjectName("bladePattern");pivot.setObjectName("bladePivot");
    pattern.addItems({"Square + triangle","Star + triangular opening","Lettering AE   /   5 mm","Lettering AE   /   3 mm",
                      "Figure 8   /   3 mm","Circle + diamond","Stepped corners"});
    cutter::pivotChoices(pivot);
    pivot.setCurrentIndex(pivot.findData(base.pivotStep));
    form->addRow("Test pattern",&pattern);form->addRow("Trial offset",&offset);
    form->addRow("Overcut",&extra);form->addRow("Corner step",&pivot);
    QCheckBox fine("Fine detail");fine.setObjectName("bladeFine");fine.setChecked(materialFine());form->addRow(&fine);
    QPushButton test("Preview test cut...");
    test.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:9px;");
    form->addRow(&test);
    form->addRow(heading("02    /    INSPECT THE CUT"));
    QComboBox rating;rating.setObjectName("bladeRating");
    rating.addItems({"Choose result","Clean cut, liner intact","Rounded corners","Hooks or spurs","Liner scored or lifting",
                     "Open seam","Seam cut too far"});
    form->addRow("Result",&rating);
    auto *advice=note("");advice->setMinimumHeight(68);
    advice->setStyleSheet("background:#e4f2f2;color:#104f54;padding:10px;");form->addRow(advice);
    QPushButton next("Set suggested offset");next.setObjectName("nextOffset");form->addRow(&next);
    right->addWidget(heading("DEVICE PATH    /    ONE PASS"));
    auto *source=note(base.name+QString("    /    %1 units per mm").arg(base.driver.resolution));right->addWidget(source);
    QLabel map;map.setFixedSize(420,260);right->addWidget(&map);
    auto *summary=note("");summary->setObjectName("bladeSummary");summary->setMinimumHeight(55);
    summary->setStyleSheet("background:#e4f2f2;color:#104f54;padding:8px;");right->addWidget(summary);
    right->addWidget(heading("03    /    SAVE A CLEAN TRIAL"));
    right->addWidget(note("Save offset changes only the active offset. A new material keeps all trial settings, including one pass and the current speed and pressure."));
    QLineEdit name;name.setObjectName("bladeMaterial");name.setPlaceholderText("New material name");name.setMaxLength(48);
    right->addWidget(&name);
    QPushButton saveMaterial("Save new material and apply");saveMaterial.setObjectName("saveBladeMaterial");right->addWidget(&saveMaterial);
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto *apply=buttons.addButton("Save offset",QDialogButtonBox::AcceptRole);apply->setObjectName("saveOffset");
    right->addWidget(&buttons);
    for(auto *button:{apply,&next,&saveMaterial,&test})button->setAutoDefault(false);
    auto candidate=[&]{
        auto p=base;p.offset=offset.value();p.overcut=extra.value();p.pivotStep=pivot.currentData().toInt();
        return p;
    };
    QJSValue job;
    bool valid=false;
    auto seam=[&]{return rating.currentIndex()>=5;};
    auto suggestion=[&]{
        int result=rating.currentIndex();
        return (qRound((seam()?extra.value():offset.value())*100)+((result==2||result==5)?5:-5))/100.;
    };
    auto inspect=[&]{
        int result=rating.currentIndex();
        bool adjust=result==2||result==3||seam();
        bool inRange=suggestion()>=0&&suggestion()<=(seam()?5:2);
        next.setText(seam()?"Set suggested overcut":"Set suggested offset");
        next.setEnabled(valid&&adjust&&inRange);
        apply->setEnabled(valid&&result==1);
        saveMaterial.setEnabled(valid&&result==1&&!name.text().trimmed().isEmpty());
        advice->setText(!result?"Cut on scrap, weed the openings and inspect corners, seams and liner before rating.":
            result==1?"Use the smallest overcut that closes the seam. Check the liner again on production stock.":
            result==4?"Stop and check exposure, pressure and blade condition before testing again.":
            !inRange?"Adjustment outside the allowed range. Check the blade and cutter settings.":
            seam()?QString("Check blade rotation and feed slip. Test %1 mm overcut on fresh scrap. Fine detail may limit it.").arg(suggestion(),0,'f',2):
            QString("Try %1 mm offset on fresh scrap. Check for double compensation first.").arg(suggestion(),0,'f',2));
    };
    auto reset=[&]{
        valid=false;rating.setCurrentIndex(0);map.clear();
        auto p=candidate();auto opts=p.options();opts["fine"]=fine.isChecked();
        const int ids[]={0,8,6,7,9,1,2};
        double w=widthMM.value(),h=heightMM.value();
        job=js.globalObject().property("testPattern").call({w,h,js.toScriptValue(opts),ids[pattern.currentIndex()]});
        try{
            if(job.isError())throw job.toString();
            cutting::Plan plan(job,h);
            auto bytes=p.driver.encode(plan.output(1),w,h);
            p.name=profiles.current().name;
            auto path=spool::Job{"Blade trial",bytes,p,w,h,1}.inspect();
            QPainterPath design;
            for(const auto &part:plan.paths)if(!part.nominal.isEmpty())design.addPolygon(part.nominal);
            auto rect=path.boundingRect().united(design.boundingRect());
            if(rect.isEmpty()||p.wire(bytes).isEmpty())throw QString("Unsupported cutter geometry.");
            QPixmap image(map.size());image.fill(Qt::white);
            QPainter painter(&image);painter.setRenderHint(QPainter::Antialiasing);
            double scale=qMin(380/rect.width(),220/rect.height());
            painter.translate(210,130);painter.scale(scale,scale);painter.translate(-rect.center());
            painter.setPen(QPen(QColor("#64788d"),1.3/scale,Qt::DashLine));painter.drawPath(design);
            painter.setPen(QPen(QColor("#087870"),1.8/scale));painter.drawPath(path);
            painter.setPen(Qt::NoPen);painter.setBrush(QColor("#cf580d"));
            for(int i=0;i<path.elementCount();++i)if(path.elementAt(i).isMoveTo())
                painter.drawEllipse(QPointF(path.elementAt(i)),4/scale,4/scale);
            painter.end();map.setPixmap(image);
            auto detail=job.property("detail");
            summary->setText(QString("%1 contours   /   %2 B   /   Orange dots mark entries\n%3 shifted starts   /   %4 refined turns   /   %5 overcut limits")
                .arg(plan.order.size()).arg(p.wire(bytes).size()).arg(detail.property("starts").toInt())
                .arg(detail.property("pivots").toInt()).arg(detail.property("limited").toInt()));
            if(!design.isEmpty())summary->setText("Dashed design    /    Teal carriage path\n"+summary->text());
            valid=true;
        }catch(const QString &error){summary->setText(error);}
        test.setEnabled(valid);rating.setEnabled(valid);inspect();
    };
    connect(&rating,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,inspect);
    connect(&name,&QLineEdit::textChanged,&dialog,inspect);
    for(auto *box:{&offset,&extra})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,reset);
    for(auto *box:{&pattern,&pivot})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,reset);
    connect(&fine,&QCheckBox::toggled,&dialog,reset);
    connect(&next,&QPushButton::clicked,&dialog,[&]{(seam()?extra:offset).setValue(suggestion());});
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(&test,&QPushButton::clicked,&dialog,[&]{
        rating.setCurrentIndex(0);
        auto p=candidate();
        showJob(job,true,{},heightMM.value(),"offset-test.plt",0,false,&p,false,pattern.currentText());
    });
    connect(apply,&QPushButton::clicked,&dialog,[&]{
        if(storeBladeOffset(offset.value()))dialog.accept();
        else warn("Offset could not be saved.");
    });
    connect(&saveMaterial,&QPushButton::clicked,&dialog,[&]{
        auto error=saveTrialMaterial(name.text().trimmed(),candidate(),1,fine.isChecked());
        if(!error.isEmpty())return warn(error);
        displayProfile();dialog.accept();
    });
    reset();dialog.exec();
}
cutter::Profile penProfile() const{
    auto p=profiles.current();
    p.offset=p.overcut=0;
    p.speed=p.force=0;
    return p;
}
void cuttingCentre(){
    QDialog dialog(this);
    dialog.setWindowTitle("Plotter Control Centre");
    desktop::fitScreen(&dialog,1190,740);
    QGridLayout layout(&dialog);layout.setColumnStretch(0,1);layout.setRowStretch(3,1);
    auto *header=new QHBoxLayout;layout.addLayout(header,0,0,1,2);
    auto *title=new QLabel;title->setTextFormat(Qt::PlainText);title->setWordWrap(true);
    title->setStyleSheet("background:#18364d;color:white;font-weight:bold;padding:11px;");
    auto *link=new QLabel;link->setTextFormat(Qt::PlainText);link->setObjectName("dashboardLink");
    auto *monitor=new QPushButton("Live status...");
    auto *expand=new QPushButton;cutter::fullScreenButton(&dialog,expand);
    header->addWidget(title,1);header->addWidget(link);header->addWidget(monitor);header->addWidget(expand);
    auto *stats=new QHBoxLayout;layout.addLayout(stats,1,0,1,2);
    QLabel reach,area,length,duration;
    reach.setObjectName("dashReach");duration.setObjectName("dashTime");
    for(auto *card:{&reach,&area,&length,&duration}){
        card->setStyleSheet("background:#e3edf4;color:#193850;padding:9px;font-weight:bold;border-bottom:3px solid #16877e;");
        card->setTextFormat(Qt::PlainText);card->setWordWrap(true);stats->addWidget(card,1);
    }
    auto *right=new QVBoxLayout;layout.addLayout(right,2,1,3,1);
    auto *tabs=new QTabWidget;right->addWidget(tabs,1);
    auto *operation=new QWidget,*setup=new QWidget;
    tabs->setObjectName("controlTabs");
    auto *control=new QWidget;
    tabs->addTab(operation,"Machine");tabs->addTab(control,"Status && queue");tabs->addTab(setup,"Setup");
    auto *controls=new QVBoxLayout(operation),*options=new QVBoxLayout(setup);
    auto heading=[](QString text){
        auto *label=new QLabel(text);label->setTextFormat(Qt::PlainText);
        label->setStyleSheet("background:#19334c;color:white;padding:8px;font-weight:bold;");
        return label;
    };
    auto *overview=new QVBoxLayout(control);
    overview->addWidget(heading("ACTIVE CUTTER QUEUE"));
    auto card=[&](QString id){
        auto *label=new QLabel;label->setObjectName(id);
        label->setFixedWidth(320);label->setWordWrap(true);label->setTextFormat(Qt::PlainText);
        label->setStyleSheet("background:#e3edf4;color:#193850;padding:8px;");
        overview->addWidget(label);return label;
    };
    auto *queueInfo=card("controlQueue");
    auto *queueActions=new QHBoxLayout;overview->addLayout(queueActions);
    auto *jobs=new QPushButton("Manage jobs...");
    auto *inspect=new QPushButton("Inspect transfers...");
    inspect->setObjectName("inspectTransfers");
    queueActions->addWidget(jobs);queueActions->addWidget(inspect);
    overview->addWidget(heading("COMMANDS    /    PROFILE SETTINGS"));
    auto *capabilities=card("controlCapabilities");
    auto *tools=new QHBoxLayout;overview->addLayout(tools);
    auto *positionCheck=new QPushButton("Jog and verify...");
    auto *trackingCheck=new QPushButton("Feed and return...");
    tools->addWidget(positionCheck);tools->addWidget(trackingCheck);
    auto *readStatus=new QPushButton("Monitor serial status...");
    overview->addWidget(readStatus);
    auto *guide=card("controlGuide");
    guide->setText("Check support in the machine manual. Transfer progress measures host bytes. Inspect partial cuts before restarting from the beginning.");
    overview->addStretch();
    auto refreshQueue=[&]{
        if(tabs->currentWidget()!=control)return;
        try{
            const auto row=spool::Board::snapshot(desktop::folder()+"/transfers.sqlite",profiles);
            auto state=!row.sending.isEmpty()?row.sending+" · verify at cutter":row.paused?QString("Paused"):row.ready?QString("Waiting"):row.inspect?QString("Inspect"):row.scheduled?QString("Scheduled"):QString("Idle");
            queueInfo->setText(QString("%1    /    %2\n%3 waiting     %4 scheduled     %5 to inspect\n%6")
                .arg(state,QTime::currentTime().toString("HH:mm:ss")).arg(row.ready).arg(row.scheduled).arg(row.inspect)
                .arg(row.next.isEmpty()?QString("No waiting job"):"Next    "+row.next.left(45)));
            inspect->setStyleSheet(row.inspect?"background:#903b21;color:white;font-weight:bold;":"");
        }catch(const QString &){
            inspect->setStyleSheet("");
            queueInfo->setText("Queue unavailable. Open Manage jobs to check the database.");
        }
    };
    auto openQueue=[&](bool review){
        cuttingManager(&dialog,nullptr,false,false,nullptr,review,spool::station(profiles.current()));
        refreshQueue();
    };
    connect(jobs,&QPushButton::clicked,&dialog,[&]{openQueue(false);});
    connect(inspect,&QPushButton::clicked,&dialog,[&]{openQueue(true);});
    connect(tabs,&QTabWidget::currentChanged,&dialog,refreshQueue);
    auto *device=new QLabel,*settings=new QLabel;
    for(auto *label:{device,settings}){
        label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setFixedWidth(321);
    }
    options->addWidget(heading("SERIAL CONNECTION"));options->addWidget(device);
    auto *connectPort=new QPushButton("Connection wizard...");
    auto *edit=new QPushButton("Cutter profiles...");
    auto *connections=new QPushButton("All cutter connections...");
    auto *diagnose=new QPushButton("Diagnostics...");
    auto *links=new QHBoxLayout;links->addWidget(connectPort);links->addWidget(diagnose);
    options->addLayout(links);options->addWidget(edit);options->addWidget(connections);
    options->addWidget(heading("MATERIAL SETTINGS"));options->addWidget(settings);
    auto *presets=new QPushButton("Material presets...");
    auto *blade=new QPushButton("Blade offset calibration...");
    for(auto *button:{presets,blade})options->addWidget(button);
    options->addStretch();
    auto *stopInfo=new QLabel("F12 stops further sending during transfer. Use the physical stop for buffered motion.");
    stopInfo->setWordWrap(true);stopInfo->setFixedWidth(330);
    stopInfo->setStyleSheet("background:#ffedd7;color:#743814;padding:8px;font-weight:bold;");
    right->addWidget(stopInfo);
    auto *step=new QComboBox;
    for(double mm:{0.1,1.,10.,50.,100.,500.})step->addItem(QString::number(mm)+" mm",mm);
    step->setCurrentIndex(2);
    auto *padTitle=new QHBoxLayout;controls->addLayout(padTitle);
    padTitle->addWidget(heading("STAGE TARGET"),1);padTitle->addWidget(step);
    auto *pad=new QGridLayout;controls->addLayout(pad);
    auto *manual=new QPushButton("Jog controls...");
    auto *feed=new QPushButton("Roll tracking...");
    auto *moves=new QHBoxLayout;moves->addWidget(manual);moves->addWidget(feed);controls->addLayout(moves);
    auto *feedback=new QLabel("Staging changes the target only. Confirm motion in Jog controls.");
    feedback->setObjectName("stageNotice");feedback->setWordWrap(true);feedback->setFixedWidth(320);
    feedback->setStyleSheet("color:#164c66;background:#e2eef4;padding:7px;");controls->addWidget(feedback);
    controls->addWidget(heading("TEST AND PRODUCTION"));
    QComboBox patterns;patterns.setObjectName("testPatterns");
    patterns.addItems({"15 mm square + triangle","15 mm circle + diamond","15 mm corner ladder","Axis steps","Diagonal cross","Lettering AE 8 mm","Lettering AE 5 mm"});
    controls->addWidget(&patterns);
    auto *trial=new QPushButton("Preview test cut...");
    auto *roll=new QPushButton("Roll production...");
    auto *trialRow=new QHBoxLayout;trialRow->addWidget(trial);trialRow->addWidget(roll);controls->addLayout(trialRow);
    auto *estimate=new QSpinBox;estimate->setObjectName("estimateRate");
    estimate->setRange(1,2000);estimate->setValue(100);estimate->setSuffix(" mm/s");
    estimate->setToolTip("Estimate only. Travel 300 mm/s and 150 ms per lift. No commands change.");
    auto *rateRow=new QHBoxLayout;controls->addLayout(rateRow);
    rateRow->addWidget(new QLabel("Estimate speed"));rateRow->addWidget(estimate,1);
    controls->addStretch();
    auto *run=new QPushButton("Simulate and review...");
    run->setStyleSheet("QPushButton{background:#087870;color:white;padding:10px;font-weight:bold;} QPushButton:disabled{background:#768797;}");
    auto *close=new QPushButton("Close");
    auto *finish=new QHBoxLayout;finish->addWidget(run,1);finish->addWidget(close);right->addLayout(finish);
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
    layout.addLayout(bar,2,0);
    QGraphicsScene canvas;consoleui::RollView screen(&canvas);
    screen.setObjectName("rollMap");screen.setCursor(Qt::CrossCursor);
    screen.setToolTip("Click to stage a target. The machine will not move.");
    screen.setRenderHint(QPainter::Antialiasing);screen.setBackgroundBrush(QColor("#dce5ed"));
    screen.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);screen.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout.addWidget(&screen,3,0);
    QLabel report;report.setWordWrap(true);report.setTextFormat(Qt::PlainText);
    auto *foot=new QVBoxLayout;layout.addLayout(foot,4,0);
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
    auto *stage=new QPushButton("Position tool...");stage->setObjectName("positionTool");stage->setToolTip("Open manual control, connect, then choose Stage console target.");coords->addWidget(stage);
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
    QJSValue job;
    QRectF boundary;
    auto openControls=[&](bool tracking){
        auto p=profiles.current();if(p.dmpl)return;
        cutter::JogPanel panel(p,widthMM.value(),heightMM.value(),&dialog,stage->isEnabled()?target():QPointF());
        panel.boundarySource="Dashboard selection";
        panel.setBoundary(boundary,heightMM.value());
        if(tracking)panel.action.setCurrentIndex(cutter::JogPanel::Tracking);
        panel.exec();
    };
    for(auto *button:{manual,stage})connect(button,&QPushButton::clicked,&dialog,[&]{openControls(false);});
    connect(feed,&QPushButton::clicked,&dialog,[&]{openControls(true);});
    connect(positionCheck,&QPushButton::clicked,&dialog,[&]{openControls(false);});
    connect(trackingCheck,&QPushButton::clicked,&dialog,[&]{openControls(true);});
    connect(readStatus,&QPushButton::clicked,monitor,&QPushButton::click);
    auto direction=[&](QString label,int row,int col,QPoint axis){
        auto *button=new QPushButton(label);
        button->setAutoDefault(false);button->setMinimumHeight(47);
        button->setStyleSheet("QPushButton{background:#17506b;color:white;font-size:15px;font-weight:bold;border:0;border-radius:4px;}"
            "QPushButton:hover{background:#087870;}QPushButton:pressed{background:#102f46;}QPushButton:disabled{background:#8999a6;}");
        pad->addWidget(button,row,col);pad->setColumnStretch(col,1);
        connect(button,&QPushButton::clicked,&dialog,[&,axis]{
            auto next=axis.isNull()?QPointF():target()+QPointF(axis)*step->currentData().toDouble();
            auto driver=profiles.current().driver;
            if(next.x()<-1e-7||next.y()<-1e-7||next.x()>driver.usableWidth(widthMM.value())+1e-7||next.y()>heightMM.value()+1e-7){
                feedback->setText("Outside cutter limits. Target unchanged.");return;
            }
            screen.stage(next);
        });
    };
    direction("+Y",0,1,{0,1});direction("−X",1,0,{-1,0});direction("Origin",1,1,{});
    direction("+X",1,2,{1,0});direction("−Y",2,1,{0,-1});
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
    options->insertLayout(7,tuning);resetTool();
    auto outputProfile=[&]{
        if(tool.currentIndex()==1)return penProfile();
        auto p=jobProfile();p.speed=speed.value();p.force=force.value();return p;
    };
    auto portState=[&]{
        auto p=profiles.current();
        QString state="NO SERIAL PORT",colour="#506779";
        if(!p.port.isEmpty()){
            state=p.port+"   /   OFFLINE";colour="#933d19";
            for(const auto &port:QSerialPortInfo::availablePorts())if(port.portName()==p.port){
                bool match=p.adapter.isEmpty()||cutter::matchesAdapter(p,cutter::connectedAdapter(p.port));
                state=p.port+(match?"   /   LISTED":"   /   USB MISMATCH");
                if(match)colour="#17506b";
                break;
            }
        }
        link->setText(state);link->setStyleSheet("color:white;background:"+colour+";font-weight:bold;padding:11px;");
    };
    link->setToolTip("Serial port availability only. Use Live status on an idle cutter for supported HP-GL queries.");
    QTimer ports;ports.setInterval(2000);
    connect(&ports,&QTimer::timeout,&dialog,[&]{if(QApplication::activeModalWidget()==&dialog){portState();refreshQueue();}});
    ports.start();portState();
    cutter::RunInfo planned;
    auto timing=[&]{
        planned.rate=estimate->value();
        duration.setText(planned.path.isEmpty()?"MOTION ESTIMATE\n—":"MOTION ESTIMATE\n"+cutter::durationText(planned.seconds()));
    };
    connect(estimate,QOverload<int>::of(&QSpinBox::valueChanged),&dialog,timing);
    auto updateStage=[&]{
        const auto p=profiles.current();
        const auto pt=target();
        int u=p.driver.resolution;
        bool valid=pt.x()<=p.driver.usableWidth(widthMM.value())+1e-7&&
            qRound(pt.x()*u)<=qFloor(p.driver.usableWidth(widthMM.value())*u+1e-7)&&
            qRound(pt.y()*u)<=qFloor(heightMM.value()*u+1e-7);
        stage->setEnabled(!p.dmpl&&valid);
        feedback->setText(p.dmpl?"Artwork placement only. Manual motion requires HP-GL.":
            !valid?"Target outside cutter travel. Choose a point inside the usable sheet.":
            pt.isNull()?"Origin selected. The pad stages targets only. Verify zero at the cutter.":
            "Target staged only. Use Position tool to review and confirm motion.");
    };
    auto refresh=[&]{
        bool pen=tool.currentIndex()==1;
        auto p=outputProfile();speed.setEnabled(!pen&&!p.dmpl);force.setEnabled(!pen&&!p.dmpl);
        manual->setEnabled(!p.dmpl);updateStage();
        fine.setEnabled(!pen);roll->setEnabled(!pen);patterns.setEnabled(!pen);
        for(auto *b:{presets,blade,trial})b->setEnabled(!pen);
        run->setText(pen?"Review pen plot...":"Simulate and review...");
        title->setText("PLOTTER CONTROL    /    "+p.name+"    /    "+p.language());
        feed->setEnabled(!p.dmpl);monitor->setEnabled(!p.dmpl);
        for(auto *button:{positionCheck,trackingCheck,readStatus})button->setEnabled(!p.dmpl);
        const auto machine=profiles.current();
        capabilities->setText(p.dmpl?"DMPL mode 2    /    Experimental\nManual motion and HP-GL queries disabled. Speed and force use device settings.":
            QString("HP-GL    /    %1 units per mm\nPU / PA    Jog, feed and return\nOA / OS    Manual opt-in queries\nTool tap    %2    /    VS %3    FS %4")
                .arg(machine.driver.resolution).arg(machine.allowTap&&!machine.delayMs?"Allowed":"Locked",
                    machine.speed?QString::number(machine.speed):"off",machine.force?QString::number(machine.force):"off"));
        refreshQueue();
        device->setText(profiles.current().name+"   /   "+p.language()+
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
        planned=cutter::RunInfo();boundary={};
        reach.setText("ROLL FROM ORIGIN\n—");area.setText("FULL-WIDTH AREA\n—");length.setText("TOOL DOWN\n—");
        QStringList results;
        bool review=false;
        if(error.isEmpty()){
            cutting::Plan plan(job,heightMM.value());
            if(plan.order.isEmpty()||plan.points*(pen?1:defaultPasses)>500000)error="Reduce passes or simplify the artwork.";
            else{
                int passes=pen?1:defaultPasses;
                if(fine.isChecked()&&!pen)cutting::optimiseDetail(plan);
                double w=widthMM.value(),h=heightMM.value();
                auto bytes=p.driver.encode(plan.output(passes),w,h);
                if(bytes.isEmpty())error="A path collapses or exceeds the sheet at this device resolution.";
                else try{
                    auto copy=p;copy.name=copy.name.left(60);
                    auto path=spool::Job{"Dashboard",bytes,copy,w,h,passes}.inspect();
                    auto bounds=path.boundingRect();
                    double m=margin.value();
                    if(bounds.left()+1e-7<m||bounds.top()+1e-7<m||bounds.right()>w-m+1e-7||bounds.bottom()>h-m+1e-7)
                        error="A tool path enters the edge margin. Reposition artwork or adjust clearance.";
                    else{
                        planned=cutter::RunInfo(path,w,h);boundary=bounds;
                        double used=h-bounds.top();
                        reach.setText(QString("ROLL FROM ORIGIN\n%1 mm   /   %2 mm left").arg(used,0,'f',2).arg(h-used,0,'f',2));
                        area.setText(QString("FULL-WIDTH AREA\n%1 m²").arg(used*w/1e6,0,'f',4));
                        length.setText(QString("TOOL DOWN\n%1 mm   /   %2 lifts").arg(planned.cut,0,'f',1).arg(planned.lifts));
                    }
                }catch(const QString &reason){error=reason;}
            }
            int duplicates=job.property("duplicates").toInt(),open=job.property("open").toInt(),shared=job.property("shared").toInt();
            cutting::SmartCut audit(plan);
            int deviceMatches=job.property("deviceRepeats").toInt();
            review=duplicates||open||shared||audit.affected||deviceMatches;
            if(deviceMatches)results<<QString("Check %1 matching paths at %2 units/mm. Both retained. Source order %3")
                .arg(deviceMatches).arg(p.driver.resolution).arg(job.property("deviceExamples").toVariant().toStringList().join(", "));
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
        timing();run->setEnabled(error.isEmpty());
        report.setStyleSheet(QString("padding:11px;color:white;background:%1;").arg(!error.isEmpty()?"#9c3636":review?"#80521c":"#12625e"));
        report.setText(error.isEmpty()?QString(review?"PREFLIGHT    /    Review artwork\n":"PREFLIGHT    /    Geometry checked\n")+results.join("\n"):
            "PREFLIGHT    /    Output blocked\n"+error);
        QTimer::singleShot(0,&dialog,[&]{screen.fitInView(canvas.sceneRect(),Qt::KeepAspectRatio);});
    };
    auto updateTarget=[&]{
        updateStage();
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
    connect(monitor,&QPushButton::clicked,&dialog,[&]{
        cutter::Terminal terminal(profiles.current(),&dialog);
        terminal.mode.setCurrentIndex(int(cutter::Inquiry::Status));
        terminal.save.hide();terminal.inspect.hide();terminal.diagnostics.hide();terminal.calibrate.hide();
        terminal.exec();
    });
    connect(diagnose,&QPushButton::clicked,&dialog,[&]{diagnostics();portState();refresh();});
    connect(connections,&QPushButton::clicked,&dialog,[&]{cutterConnections(&dialog);portState();refresh();});
    connect(connectPort,&QPushButton::clicked,&dialog,[&]{connectionWizard();portState();refresh();});
    connect(edit,&QPushButton::clicked,&dialog,[&]{editProfiles();resetTool();portState();refresh();});
    connect(presets,&QPushButton::clicked,&dialog,[&]{materials();resetTool();refresh();});
    connect(blade,&QPushButton::clicked,&dialog,[&]{bladeCalibration();refresh();});
    connect(trial,&QPushButton::clicked,&dialog,[&]{
        auto p=outputProfile();
        auto options=p.options();options["fine"]=fine.isChecked();
        auto pattern=js.globalObject().property("testPattern").call({widthMM.value(),heightMM.value(),js.toScriptValue(options),patterns.currentIndex()});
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
