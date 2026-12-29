// One numbered coupon per confirmed test. Row zero is physically nearest the origin.
static cutter::Profile couponProfile(cutter::Profile p,bool pressure,int cell,int vsStep,int fsStep,double offsetStep,double extraStep){
    int col=cell%3,row=cell/3;
    if(pressure){
        if(p.speed)p.speed-=(2-col)*vsStep;
        if(p.force)p.force-=(2-row)*fsStep;
    }else{
        // Slide the whole range at the limits to keep all three values distinct.
        p.offset=qMin(2.,qBound(0.,p.offset-offsetStep,2.-2*offsetStep)+col*offsetStep);
        p.overcut=qMin(5.,qBound(0.,p.overcut-extraStep,5.-2*extraStep)+row*extraStep);
    }
    return p;
}

static QString machineLogKey(const cutter::Profile &p){
    QJsonArray fields{p.name,p.maker,p.model,p.port,p.adapter,p.dmpl,p.driver.resolution,
                      p.driver.swapAxes,p.driver.reverseX,p.driver.reverseY};
    return "machines/"+QString::fromLatin1(QCryptographicHash::hash(
        QJsonDocument(fields).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());
}
QStringList calibrationLog(QString entry={},bool currentOnly=false){
    QSettings log(QFileInfo(recovery).absolutePath()+"/calibration.ini",QSettings::IniFormat);
    auto key=machineLogKey(profiles.current());
    auto machine=log.value(key).toStringList();
    auto entries=log.value("trials").toStringList();
    if(!entry.isEmpty()){
        entries.prepend(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm")+"   /   "+entry);
        while(entries.size()>200)entries.removeLast();
        machine.prepend(entries.first());
        while(machine.size()>100)machine.removeLast();
        log.setValue(key,machine);
        log.setValue("trials",entries);log.sync();
        if(log.status()!=QSettings::NoError)warn("Calibration history could not be saved.");
    }
    return currentOnly?machine:entries;
}

void calibrationLab(){
    const auto base=jobProfile();
    QDialog d(this);d.setWindowTitle("Cutter calibration   /   Omega Vinyl Studio");d.resize(930,610);
    QVBoxLayout body(&d);
    QLabel title("CALIBRATION     /     "+base.name+"     /     "+base.language());
    title.setTextFormat(Qt::PlainText);title.setWordWrap(true);
    title.setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:12px");
    body.addWidget(&title);
    QTabWidget tabs;body.addWidget(&tabs);
    auto *sheet=new QWidget;tabs.addTab(sheet,"Test grid");
    auto *history=new QListWidget;history->setWordWrap(true);history->addItems(calibrationLog());
    tabs.addTab(history,"Saved results");
    auto *grid=new QGridLayout(sheet);grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
    QComboBox mode,pattern;
    mode.setObjectName("trialMode");
    mode.addItems({"Blade offset × overcut","Speed × pressure"});
    pattern.addItems({"Square + triangle","Circle + diamond","Stepped corners"});
    grid->addWidget(&mode,0,0);grid->addWidget(&pattern,0,1);
    QTableWidget table(3,3);table.setObjectName("couponGrid");
    table.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table.verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table.horizontalHeader()->hide();table.verticalHeader()->hide();
    table.setEditTriggers(QAbstractItemView::NoEditTriggers);
    table.setSelectionMode(QAbstractItemView::SingleSelection);
    table.setStyleSheet("QTableWidget{background:#f2f6fa;gridline-color:#c4d2df;color:#18364d;font-weight:bold;}"
                        "QTableWidget::item:selected{background:#087870;color:white;}");
    table.setMinimumSize(425,255);
    for(int r=0;r<3;r++)for(int c=0;c<3;c++){
        auto *item=new QTableWidgetItem;item->setTextAlignment(Qt::AlignCenter);table.setItem(r,c,item);
    }
    table.setCurrentCell(1,1);grid->addWidget(&table,1,0);
    auto *form=new QFormLayout;grid->addLayout(form,1,1);
    QDoubleSpinBox offset,extra;
    for(auto *box:{&offset,&extra}){
        box->setRange(.01,.5);box->setSingleStep(.05);box->setSuffix(" mm");
    }
    offset.setValue(.05);extra.setValue(.1);
    QSpinBox vs,fs;vs.setObjectName("speedStep");
    for(auto *box:{&vs,&fs})box->setRange(1,49);
    form->addRow("Offset step",&offset);form->addRow("Overcut step",&extra);
    form->addRow("Speed step",&vs);form->addRow("Pressure step",&fs);
    QLabel help;help.setWordWrap(true);help.setMaximumWidth(310);form->addRow(&help);
    QLineEdit notes;notes.setMaxLength(160);notes.setPlaceholderText("Weeding, corners, liner condition...");
    form->addRow("Result",&notes);
    QLineEdit name;name.setMaxLength(48);name.setPlaceholderText("New preset name");
    form->addRow("Material",&name);
    QPushButton record("Record result"),savePreset("Save new material and apply");
    record.setObjectName("recordTrial");savePreset.setObjectName("saveTrial");
    name.setObjectName("trialMaterial");notes.setObjectName("trialNotes");
    form->addRow(&record);form->addRow(&savePreset);
    QLabel status;status.setWordWrap(true);status.setTextFormat(Qt::PlainText);
    status.setStyleSheet("background:#e4f2f2;color:#104f54;padding:9px;");
    grid->addWidget(&status,2,0,1,2);
    QPushButton preview("Preview selected test..."),travel("Pen travel and tracking..."),close("Close");
    preview.setObjectName("previewTrial");
    preview.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:9px;");
    auto *bar=new QHBoxLayout;body.addLayout(bar);bar->addWidget(&travel);bar->addStretch();
    bar->addWidget(&preview);bar->addWidget(&close);
    for(auto *b:{&preview,&travel,&close,&record,&savePreset})b->setAutoDefault(false);
    auto cell=[&]{return (2-table.currentRow())*3+table.currentColumn();};
    auto candidate=[&](int n){
        return couponProfile(base,mode.currentIndex()==1,n,vs.value(),fs.value(),offset.value(),extra.value());
    };
    auto setting=[](int n){return n?QString::number(n):QString("device");};
    auto summary=[&]{
        auto p=candidate(cell());
        return QString("Cell %1   /   %2   /   VS %3   FS %4   /   Offset %5 mm   Overcut %6 mm")
              .arg(cell()+1).arg(pattern.currentText(),setting(p.speed),setting(p.force))
              .arg(p.offset,0,'f',2).arg(p.overcut,0,'f',2);
    };
    QSet<int> reviewed;
    QHash<QString,QString> drafts;
    auto key=[&]{return summary();};
    auto refresh=[&]{
        bool pressure=mode.currentIndex()==1;
        offset.setEnabled(!pressure);extra.setEnabled(!pressure);
        vs.setEnabled(pressure&&base.speed);fs.setEnabled(pressure&&base.force);
        help.setText(pressure?"Columns increase speed. Rows increase pressure upward. The highest values come from the active preset. Check VS and FS support.":"Columns increase blade offset. Rows increase overcut upward. Rounded corners suggest more offset, hooks suggest less. Disable hardware compensation first.");
        for(int n=0;n<9;n++){
            auto p=candidate(n);
            auto *item=table.item(2-n/3,n%3);
            auto label=pressure?QString("VS %1\nFS %2").arg(setting(p.speed),setting(p.force)):
                QString("Offset %1 mm\nOvercut %2 mm").arg(p.offset,0,'f',2).arg(p.overcut,0,'f',2);
            if(pressure&&(p.speed<1||p.force<1))label="Unavailable";
            item->setText(QString::number(n+1)+(reviewed.contains(n)?"   /   Previewed":"")+"\n"+label);
        }
        QString error;
        if(pressure&&(base.dmpl||!base.speed||!base.force))error="Enable both VS and FS in a supported HP-GL profile or material first.";
        else if(pressure&&(base.speed<=2*vs.value()||base.force<=2*fs.value()))error="Reduce the step. All nine speed and pressure values must be positive.";
        else if(widthMM.value()<85||heightMM.value()<85)error="Set media to at least 85 × 85 mm for the grid.";
        status.setText(error.isEmpty()?summary()+"\nOrigin at lower left. Keep it fixed for this grid. Use fresh scrap for each new grid.":error);
        preview.setEnabled(error.isEmpty());record.setEnabled(error.isEmpty());savePreset.setEnabled(error.isEmpty());
    };
    connect(&notes,&QLineEdit::textEdited,&d,[&](QString text){drafts[key()]=text;});
    auto changed=[&]{notes.setText(drafts.value(key()));refresh();};
    connect(&table,&QTableWidget::currentCellChanged,&d,changed);
    for(auto *box:{&mode,&pattern})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),&d,changed);
    for(auto *box:{&vs,&fs})connect(box,QOverload<int>::of(&QSpinBox::valueChanged),&d,changed);
    for(auto *box:{&offset,&extra})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&d,changed);
    connect(&preview,&QPushButton::clicked,&d,[&]{
        if(reviewed.contains(cell())&&QMessageBox::question(&d,"Check scrap",
           "This position was previewed earlier. Is the position unused or the scrap replaced?",
           QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        auto p=candidate(cell());
        auto result=js.globalObject().property("testPattern").call({85,85,js.toScriptValue(p.options()),pattern.currentIndex(),cell()});
        if(!result.isError()){reviewed.insert(cell());refresh();}
        showJob(result,true,{},85,QString("trial-%1.plt").arg(cell()+1),85,false,&p,false,summary());
    });
    auto log=[&](QString suffix){
        history->clear();history->addItems(calibrationLog(base.name+"   /   "+summary()+"   /   "+notes.text().trimmed()+suffix));
    };
    connect(&record,&QPushButton::clicked,&d,[&]{
        if(notes.text().trimmed().isEmpty())return warn("Enter a result after inspecting the sample.");
        log({});tabs.setCurrentIndex(1);
    });
    connect(&savePreset,&QPushButton::clicked,&d,[&]{
        auto label=name.text().trimmed();
        if(label.isEmpty()||label.contains('/')||label.contains('\\')||label=="."||label=="..")
            return warn("Enter a new material name without slashes.");
        QSettings store(QFileInfo(recovery).absolutePath()+"/materials.ini",QSettings::IniFormat);
        if(store.childGroups().contains(label,Qt::CaseInsensitive))return warn("Choose a new name to keep the existing preset.");
        auto p=candidate(cell());
        store.beginGroup(label);store.setValue("speed",p.speed);store.setValue("force",p.force);
        store.setValue("offset",p.offset);store.setValue("overcut",p.overcut);store.setValue("passes",1);
        store.endGroup();store.sync();
        if(store.status()!=QSettings::NoError)return warn("Could not save the new material.");
        materialName=label;materialSettings=p;defaultPasses=1;
        log("   /   Saved as "+label);displayProfile();d.accept();
    });
    connect(&tabs,&QTabWidget::currentChanged,&d,[&](int index){preview.setVisible(!index);});
    connect(&travel,&QPushButton::clicked,&d,[&]{d.done(2);});
    connect(&close,&QPushButton::clicked,&d,&QDialog::reject);
    refresh();
    if(d.exec()==2)calibrate();
}
