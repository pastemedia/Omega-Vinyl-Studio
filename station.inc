// Workspace controls only stage settings. The existing dialogs own all device I/O.
QToolBar *stationBar=nullptr,*gridBar=nullptr;
QDockWidget *stationDock=nullptr;
QComboBox *stationCutter=nullptr,*stationStock=nullptr;
QLabel *stationDevice=nullptr,*stationReport=nullptr;
QProgressBar *stationFeed=nullptr;
QPushButton *stationJog=nullptr;

void resetStationReport(){
    if(!stationReport)return;
    stationFeed->setValue(0);
    stationReport->setText(QString("Sheet   %1 × %2 mm\nCheck all visible colours together.\nNo data will be sent.")
        .arg(widthMM.value()).arg(heightMM.value()));
}

void syncStation(){
    if(!stationBar)return;
    QSignalBlocker a(stationCutter),b(stationStock);
    stationCutter->clear();
    for(const auto &profile:profiles.list)stationCutter->addItem(profile.name);
    stationCutter->setCurrentIndex(profiles.active);
    stationStock->clear();stationStock->addItem("Cutter defaults",QString());
    QSettings store(QFileInfo(recovery).absolutePath()+"/materials.ini",QSettings::IniFormat);
    for(auto name:store.childGroups())stationStock->addItem(name,name);
    stationStock->setCurrentIndex(materialName.isEmpty()?0:stationStock->findData(materialName));
    auto p=jobProfile();
    stationCutter->setToolTip(p.summary());
    stationStock->setToolTip(p.summary(false));
    const QString portLabel=p.serialPending?QString("Serial inactive"):p.port.isEmpty()?QString("Port unset"):p.port.left(15);
    stationDevice->setText(QString("%1   /   %2   /   %3 pass%4")
        .arg(p.dmpl?"DMPL 2":"HP-GL",portLabel)
        .arg(defaultPasses).arg(defaultPasses==1?"":"es"));
    stationDevice->setText(stationDevice->text()+QString("\nOffset %1 mm   /   Overcut %2 mm").arg(p.offset).arg(p.overcut));
    stationDevice->setToolTip(p.summary()+"\n"+(p.serialPending?QString("USB serial inactive (LAN / UDisk)"):p.port));
    stationJog->setEnabled(!p.dmpl&&!p.serialPending);
    stationJog->setToolTip(p.dmpl?"Jog requires HP-GL.":p.serialPending?"Jog requires an active USB serial connection. Configure in Connection wizard.":"Open Plotter Control Panel");
    resetStationReport();
}

bool selectStock(QString name){
    if(name.isEmpty()){materialName.clear();defaultPasses=1;displayProfile();return true;}
    QSettings store(QFileInfo(recovery).absolutePath()+"/materials.ini",QSettings::IniFormat);
    if(name.size()>48||!store.childGroups().contains(name))return false;
    store.beginGroup(name);
    bool speed,force,offset,overcut,passes;
    cutter::Profile preset;
    preset.speed=store.value("speed").toInt(&speed);
    preset.force=store.value("force").toInt(&force);
    preset.offset=store.value("offset").toDouble(&offset);
    preset.overcut=store.value("overcut").toDouble(&overcut);
    bool validStep=false;
    preset.pivotStep=store.value("pivotStep",0).toInt(&validStep);
    if(!validStep)return false;
    int count=store.value("passes").toInt(&passes);
    if(!speed||!force||!offset||!overcut||!passes||!preset.valid()||count<1||count>8||store.status()!=QSettings::NoError)return false;
    materialSettings=preset;materialName=name;defaultPasses=count;displayProfile();
    return true;
}

QString stationCheck(){
    stationFeed->setValue(0);
    const double w=widthMM.value(),h=heightMM.value();
    auto result=sheetCut();
    if(result.isError())return result.toString();
    cutting::Plan plan(result,h);
    auto p=jobProfile();p.name=p.name.left(60);
    auto bytes=p.driver.encode(plan.output(defaultPasses),w,h);
    if(bytes.isEmpty())return "Check passes, limits and cutter resolution.";
    try{
        auto path=spool::Job{"Sheet check",bytes,p,w,h,defaultPasses}.inspect();
        cutter::RunInfo run(path,w,h);
        double reach=h-path.boundingRect().top();
        stationFeed->setValue(qBound(0,qRound(1000*reach/h),1000));
        return QString("Feed   %1 mm   /   %2 mm left\nCut   %3 mm   /   %4 lifts\nMotion   ~%8 at 100 mm/s\nOpen %5   ·   Shared %6   ·   Removed %7")
            .arg(reach,0,'f',1).arg(h-reach,0,'f',1).arg(run.cut,0,'f',1).arg(run.lifts)
            .arg(result.property("open").toInt()).arg(result.property("shared").toInt()).arg(result.property("duplicates").toInt())
            .arg(cutter::durationText(run.seconds()));
    }catch(const QString &error){return error;}
}

void installStation(){
    stationBar=addToolBar("Production controls");stationBar->setObjectName("stationBar");
    auto chooser=[&](QString label){
        stationBar->addWidget(new QLabel("  "+label+"  "));
        struct Selector:QComboBox{
            void wheelEvent(QWheelEvent *event) override{event->ignore();}
        };
        auto *box=new Selector;box->setFixedWidth(170);
        stationBar->addWidget(box);return box;
    };
    stationCutter=chooser("CUTTER");
    stationBar->addAction("Set up",this,[this]{editProfiles();});
    stationBar->addAction("Serial link",this,[this]{communicationTerminal();});
    stationBar->addSeparator();
    stationStock=chooser("MATERIAL");
    stationBar->addAction("Presets",this,[this]{materials();});
    stationBar->addSeparator();
    stationBar->addAction("Cut && Plot",this,[this]{cutPlot();});
    stationBar->addAction("Roll planner",this,[this]{rollProduction(jobProfile(),{});});
    stationBar->addAction("Production workspace",this,[this]{productionWorkspace();});
    stationBar->hide();
    stationDock=new QDockWidget("Machine",this);stationDock->setObjectName("stationDock");
    auto *panel=new QWidget;auto *layout=new QVBoxLayout(panel);
    stationDevice=new QLabel;stationDevice->setObjectName("section");
    stationDevice->setTextFormat(Qt::PlainText);layout->addWidget(stationDevice);
    stationReport=new QLabel;stationReport->setTextFormat(Qt::PlainText);
    stationReport->setWordWrap(true);stationReport->setMinimumWidth(215);
    stationReport->setToolTip("All visible colours at the current sheet settings. Feed is measured from the bottom origin. Removed counts duplicate paths.");
    stationFeed=new QProgressBar;stationFeed->setRange(0,1000);
    stationFeed->setFixedHeight(6);stationFeed->setTextVisible(false);
    stationFeed->setStyleSheet("QProgressBar{background:#879caf;border:0} QProgressBar::chunk{background:#0db59c}");
    stationFeed->setToolTip("Feed as a share of sheet length");
    layout->addWidget(stationFeed);
    layout->addWidget(stationReport,1);
    auto *row=new QHBoxLayout;layout->addLayout(row);
    auto *check=new QPushButton("Check sheet");check->setObjectName("checkSheet");
    check->setStyleSheet("background:#087870;color:white;font-weight:bold;padding:6px");
    stationJog=new QPushButton("Jog / frame");
    row->addWidget(check);row->addWidget(stationJog);
    connect(check,&QPushButton::clicked,this,[this]{stationReport->setText(stationCheck());});
    connect(stationJog,&QPushButton::clicked,this,[this]{manualPlotter();});
    stationDock->setWidget(panel);addDockWidget(Qt::RightDockWidgetArea,stationDock);stationDock->hide();
    connect(stationCutter,QOverload<int>::of(&QComboBox::activated),this,[this](int index){
        if(index==profiles.active)return;
        auto next=profiles;next.active=index;
        if(!next.save(profileFile)){syncStation();return warn("Could not save the cutter selection.");}
        profiles=next;selectStock({});
    });
    connect(stationStock,QOverload<int>::of(&QComboBox::activated),this,[this](int index){
        if(!selectStock(stationStock->itemData(index).toString())){
            syncStation();warn("Invalid material settings. Review the preset before applying.");
        }
    });
    syncStation();
}
