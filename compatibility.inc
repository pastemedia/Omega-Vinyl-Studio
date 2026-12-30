void compatibilityCentre(){
    QDialog dialog(this);dialog.setWindowTitle("Plotter Driver Library");dialog.resize(1210,710);
    QGridLayout layout(&dialog);layout.setColumnStretch(0,2);layout.setColumnStretch(1,4);layout.setColumnStretch(2,5);
    auto title=[](QString text){
        auto *l=new QLabel(text);l->setTextFormat(Qt::PlainText);
        l->setStyleSheet("background:#183850;color:white;font-weight:bold;padding:10px;");return l;
    };
    layout.addWidget(title("02    NEW PROFILE    /    SERIAL  8N1"),0,1);
    layout.addWidget(title("03    ACTIVE PROFILE    /    VERIFICATION"),0,2);
    auto *left=new QVBoxLayout;auto *right=new QVBoxLayout;
    layout.addLayout(left,1,1);layout.addLayout(right,1,2);
    auto *browser=new QVBoxLayout;layout.addLayout(browser,1,0);
    layout.addWidget(title("01    DRIVER LIBRARY"),0,0);
    QLineEdit search;search.setObjectName("librarySearch");search.setClearButtonEnabled(true);
    search.setPlaceholderText("Search maker or model");
    QListWidget models;models.setObjectName("libraryModels");models.setMinimumWidth(210);
    models.setStyleSheet("QListWidget{background:#f4f8fb;color:#19334c;border:1px solid #d8e2ed;}"
                         "QListWidget::item{padding:7px 8px;}QListWidget::item:selected{background:#087870;color:white;}");
    QLabel count;browser->addWidget(&search);browser->addWidget(&models,1);browser->addWidget(&count);
    QPushButton bench("Test draft settings...");bench.setObjectName("testDraft");
    browser->addWidget(&bench);
    auto *custom=new QPushButton("Custom machine");browser->addWidget(custom);
    auto catalog=cutter::machineCatalog();
    for(const auto &p:profiles.list)
        if(!p.maker.isEmpty()&&!p.model.isEmpty()&&!catalog[p.maker].contains(p.model))catalog[p.maker]<<p.model;
    for(auto it=catalog.cbegin();it!=catalog.cend();++it)for(const auto &modelName:it.value()){
        auto *item=new QListWidgetItem(it.key()+"\n"+modelName,&models);
        item->setData(Qt::UserRole,it.key());item->setData(Qt::UserRole+1,modelName);
    }
    QComboBox maker,model,language,units,baud,flow;
    auto syncSelection=[&]{
        QSignalBlocker guard(models);
        int selected=-1;
        for(int i=0;i<models.count();++i){
            auto *item=models.item(i);
            if(!item->isHidden()&&item->data(Qt::UserRole).toString()==maker.currentText()&&
               item->data(Qt::UserRole+1).toString()==model.currentText()){selected=i;break;}
        }
        models.setCurrentRow(selected);
    };
    auto filter=[&]{
        QSignalBlocker guard(models);
        int matches=0;
        auto compact=[](QString text){
            return text.toCaseFolded().remove(QRegularExpression("[\\s_\\-]+"));
        };
        auto query=compact(search.text());
        for(int i=0;i<models.count();++i){
            auto *item=models.item(i);
            auto label=compact(item->text());
            bool match=label.contains(query);
            item->setHidden(!match);matches+=match;
        }
        syncSelection();
        count.setText(QString("%1 of %2 model entries").arg(matches).arg(models.count()));
    };
    connect(&search,&QLineEdit::textChanged,&dialog,filter);filter();

    auto *form=new QFormLayout;left->addLayout(form);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    baud.setObjectName("compatBaud");flow.setObjectName("compatFlow");
    QLineEdit name;name.setMaxLength(60);
    QComboBox preset;preset.setObjectName("libraryPreset");
    preset.addItems({"Manual settings","HP-GL / standard serial","HP-GL / small buffer","DMPL 2 / experimental"});
    preset.setToolTip("Example values only. Check language, resolution, baud and flow against your machine.");
    QDoubleSpinBox width;cutter::widthField(width);width.setObjectName("libraryWidth");
    maker.setEditable(true);maker.lineEdit()->setPlaceholderText("Enter manufacturer");maker.lineEdit()->setMaxLength(60);maker.addItems(catalog.keys());maker.setObjectName("compatMaker");
    model.setObjectName("compatModel");model.setEditable(true);model.lineEdit()->setPlaceholderText("Enter model");model.lineEdit()->setMaxLength(60);
    language.addItems({"Check cutter panel","HP-GL","DMPL mode 2","GP-GL","Other / unknown"});
    language.setObjectName("compatLanguage");units.setObjectName("compatUnits");
    units.addItem("Check step size",0);
    for(int n=10;n<=1000;n+=10)units.addItem(QString("%1 units/mm").arg(n),n);
    baud.addItems(cutter::rates());flow.addItems(cutter::flows());
    form->addRow("Manufacturer",&maker);form->addRow("Model",&model);form->addRow("Profile name",&name);
    form->addRow("Setup template",&preset);
    form->addRow("Usable X width",&width);
    form->addRow("Panel language",&language);form->addRow("Resolution",&units);
    form->addRow("Baud",&baud);form->addRow("Flow control",&flow);
    QLabel advice,sample,active,checks,help;
    for(auto *label:{&advice,&sample,&active,&checks,&help}){
        label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setStyleSheet("background:#e6eef5;color:#16364e;padding:9px;");
    }
    sample.setObjectName("compatSample");
    left->addWidget(&advice);left->addWidget(&sample);
    QCheckBox confirmed("I checked these settings against the cutter");
    confirmed.setObjectName("compatConfirm");left->addWidget(&confirmed);
    QPushButton create("Save and activate new profile");create.setAutoDefault(false);create.setObjectName("compatCreate");
    create.setStyleSheet("QPushButton{background:#087870;color:white;font-weight:bold;padding:10px;}QPushButton:disabled{background:#738698;}");
    left->addWidget(&create);
    auto *notice=new QLabel("Activation clears the material preset. Profiles are saved locally. Model names do not certify compatibility.");
    notice->setWordWrap(true);notice->setStyleSheet("color:#40596c;padding:6px;");left->addWidget(notice);left->addStretch();
    right->addWidget(&active);right->addWidget(&checks);
    auto *steps=new QLabel("1. Check port and adapter.   2. Plot a pen reference.\n3. Test on scrap and record the result in Driver Manager.");
    steps->setWordWrap(true);right->addWidget(steps);
    QPushButton connectPort("Connection wizard..."),manage("Driver Manager..."),diagnose("Diagnostics...");
    auto *actions=new QHBoxLayout;
    for(auto *button:{&connectPort,&manage,&diagnose})actions->addWidget(button);
    right->addLayout(actions);
    right->addWidget(title("04    TROUBLESHOOTING"));
    QComboBox symptom;symptom.addItems({"No COM port","Port busy or blocked","No response","Wrong size or direction","Stops partway","Unexpected blade motion"});
    right->addWidget(&symptom);right->addWidget(&help);
    right->addWidget(title("05    CALIBRATION    /    ACTIVE CUTTER"));
    QListWidget records;records.setWordWrap(true);records.setAlternatingRowColors(true);right->addWidget(&records,1);
    QPushButton scale("Calibrate travel..."),blade("Machine Calibration Studio..."),close("Close");
    auto *bottom=new QHBoxLayout;bottom->addWidget(&scale);bottom->addWidget(&blade);bottom->addStretch();bottom->addWidget(&close);
    right->addLayout(bottom);
    for(auto *button:dialog.findChildren<QPushButton*>())button->setAutoDefault(false);
    auto troubleshoot=[&]{
        QStringList hints={
            "In Connection wizard, refresh before and after attaching the idle adapter. Check Windows Device Manager for a COM number. For compatible RAW printer queues, use Output in job setup.",
            "Close other cutter software and unplug only when idle. Recheck the COM number and bound USB serial number. Do not bypass an adapter mismatch.",
            "Verify online mode, 8N1, baud, flow and language. Check TX/RX wiring. "+QString(profiles.current().dmpl?"DMPL 2 has no identification query here.":"Try OI only if documented. Silence does not prove a fault."),
            "Compare steps per mm and axis mapping with the manual. Verify travel with a pen before applying small scale corrections.",
            "Stop at the machine and clear buffered work. Check hardware or software flow control at both ends. Try a smaller write block on fresh scrap.",
            "Use the physical stop. Clear buffered work and verify tool lift. Check protocol, origin, reversed axes and supported commands before testing again."};
        help.setText(hints.at(symptom.currentIndex()));
    };
    auto refresh=[&]{
        auto p=profiles.current();
        auto ports=cutter::serialInventory();
        auto match=cutter::matchPort(p,ports);
        active.setText(p.name+"    /    "+p.language()+"\n"+p.driver.description()+
            QString("\n%1    /    %2 baud    /    %3 flow").arg(p.port.isEmpty()?"No port selected":p.port).arg(p.baud).arg(cutter::flows().at(p.flow)));
        auto job=js.globalObject().property("testPattern").call({100,100,js.toScriptValue(p.options()),0});
        QString state;
        try{
            if(job.isError())throw job.toString();
            auto data=p.driver.encode(cutting::Plan(job,100).output(1),100,100);
            spool::Job trial{"Check",data,p,100,100,1};trial.inspect();
            state=QString("Local test encoded    /    %1 bytes    /    No motion sent").arg(p.wire(data).size());
        }catch(const QString &e){state="Local test blocked    /    "+e;}
        state+="\nSerial    /    "+match.state+(match.moved?"    /    "+match.port:QString());
        checks.setToolTip(match.advice+(match.port.isEmpty()?QString():"\n"+ports.value(match.port).description));
        state+=p.dmpl?"\nExperimental DMPL 2    /    No jog or OI query":QString("\nVS %1    /    FS %2    /    Tool tap %3").arg(p.speed?QString::number(p.speed):"off",p.force?QString::number(p.force):"off",p.allowTap&&!p.delayMs?"enabled":"off");
        checks.setText(state);
        records.clear();records.addItems(calibrationLog({},true));
        if(!records.count())records.addItem("No measurements recorded for this setup.");
        troubleshoot();
    };
    cutter::Profile tuning;
    auto draft=[&]{
        cutter::Profile p;p.maker=maker.currentText().trimmed();p.model=model.currentText().trimmed();p.name=name.text().trimmed();
        p.dmpl=language.currentIndex()==2;p.driver.resolution=units.currentData().toInt();
        p.driver.maxWidth=width.value();
        p.driver.swapAxes=tuning.driver.swapAxes;p.driver.reverseX=tuning.driver.reverseX;p.driver.reverseY=tuning.driver.reverseY;
        p.driver.block=tuning.driver.block;p.delayMs=tuning.delayMs;p.timeout=tuning.timeout;
        p.baud=baud.currentText().toInt();p.flow=flow.currentIndex();return p;
    };
    bool justSaved=false;
    auto validate=[&]{
        auto p=draft();bool supported=language.currentIndex()==1||language.currentIndex()==2;
        bool duplicate=false;for(const auto &existing:profiles.list)duplicate|=existing.name.compare(p.name,Qt::CaseInsensitive)==0;
        QString issue;
        if(justSaved)issue="Profile saved and active. Use Connection wizard to select the serial port.";
        else if((p.isArc()||cutter::artCutTemplate(p.maker,p.model))&&!cutter::artCutWidth(p.driver.maxWidth))issue="Enter a usable width above zero and at most 1219.2 mm.";
        else if(p.driver.maxWidth>0&&p.driver.maxWidth<10)issue="The reference move needs 10 mm of usable width.";
        else if(!supported)issue=language.currentIndex()==0?"Choose the command language shown on the cutter.":"Unsupported command mode. Verify a supported emulation before creating a profile.";
        else if(!p.valid()||p.maker.isEmpty()||p.model.isEmpty())issue="Enter manufacturer, model, profile name, resolution, baud and flow.";
        else if(duplicate)issue="Choose a unique profile name.";
        else if(profiles.list.size()>=100)issue="Profile limit reached.";
        auto data=issue.isEmpty()?p.wire(p.driver.encode("IN;PA;PU400,200;PU;",20,20)):QByteArray();
        if(data.isEmpty()&&issue.isEmpty())issue="Cannot encode the reference move.";
        sample.setText(issue.isEmpty()?"Offline sample    /    X 10 mm   Y 5 mm\n"+QString::fromLatin1(data)+QString("\n%1 B blocks   /   %2 ms delay   /   VS, FS, tap off").arg(p.driver.block).arg(p.delayMs):issue);
        sample.setStyleSheet(QString("background:%1;color:%2;padding:9px;").arg(justSaved?"#daf2eb":"#e6eef5",justSaved?"#08584e":"#16364e"));
        bench.setEnabled(issue.isEmpty());confirmed.setEnabled(issue.isEmpty());create.setEnabled(issue.isEmpty()&&confirmed.isChecked());
    };
    auto changed=[&]{justSaved=false;confirmed.setChecked(false);validate();};
    auto reset=[&]{
        syncSelection();
        tuning=cutter::Profile();width.setValue(0);preset.setCurrentIndex(0);language.setCurrentIndex(0);units.setCurrentIndex(0);baud.setCurrentIndex(-1);flow.setCurrentIndex(-1);
        name.setText(maker.currentText()+" "+model.currentText());changed();
    };
    auto choose=[&]{
        QSignalBlocker block(model);model.clear();model.addItems(catalog.value(maker.currentText()));
        advice.setText(cutter::machineGuide(maker.currentText()));reset();
    };
    connect(&maker,&QComboBox::currentTextChanged,&dialog,choose);
    auto select=[&](QListWidgetItem *item){
        if(!item||item->isHidden())return;
        QSignalBlocker guard(models);
        maker.setCurrentText(item->data(Qt::UserRole).toString());
        model.setCurrentText(item->data(Qt::UserRole+1).toString());
    };
    connect(&models,&QListWidget::currentItemChanged,&dialog,select);
    connect(&models,&QListWidget::itemClicked,&dialog,select);
    connect(custom,&QPushButton::clicked,&dialog,[&]{
        search.clear();maker.setEditText("");model.setEditText("");maker.setFocus();
    });
    connect(&preset,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[&](int index){
        tuning=cutter::Profile();
        if(index==2){tuning.driver.block=32;tuning.delayMs=20;}
        if(index){
            language.setCurrentIndex(index==3?2:1);units.setCurrentIndex(units.findData(40));
            baud.setCurrentText("9600");flow.setCurrentIndex(0);
        }else{
            language.setCurrentIndex(0);units.setCurrentIndex(0);baud.setCurrentIndex(-1);flow.setCurrentIndex(-1);
        }
        changed();
    });
    connect(&width,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,changed);

    connect(&model,&QComboBox::currentTextChanged,&dialog,reset);
    for(auto *box:{&language,&units,&baud,&flow})connect(box,&QComboBox::currentTextChanged,&dialog,changed);
    connect(&name,&QLineEdit::textChanged,&dialog,changed);
    connect(&confirmed,&QCheckBox::toggled,&dialog,validate);
    connect(&symptom,&QComboBox::currentTextChanged,&dialog,troubleshoot);
    connect(&bench,&QPushButton::clicked,&dialog,[&]{
        cutter::DriverBench review(draft(),js,&dialog);
        if(review.exec()!=QDialog::Accepted||!review.checks.passed)return;
        tuning=review.draft;
        QSignalBlocker guard(preset);preset.setCurrentIndex(0);changed();
    });
    connect(&create,&QPushButton::clicked,&dialog,[&]{
        validate();if(!create.isEnabled())return;
        auto next=profiles;next.active=next.list.size();next.list<<draft();
        if(!next.save(profileFile))return warn("Cannot save the new profile.");
        profiles=next;materialName.clear();defaultPasses=1;displayProfile();refresh();justSaved=true;confirmed.setChecked(false);validate();
    });
    connect(&connectPort,&QPushButton::clicked,&dialog,[&]{connectionWizard();refresh();if(justSaved&&!profiles.current().port.isEmpty())sample.setText("Profile active. Check scale and direction with a pen before installing a blade.");});
    connect(&manage,&QPushButton::clicked,&dialog,[&]{driverManager();refresh();changed();});
    connect(&diagnose,&QPushButton::clicked,&dialog,[&]{diagnostics();refresh();});
    connect(&scale,&QPushButton::clicked,&dialog,[&]{calibrate();refresh();});
    connect(&blade,&QPushButton::clicked,&dialog,[&]{calibrationLab();refresh();});
    connect(&close,&QPushButton::clicked,&dialog,&QDialog::reject);
    choose();models.setCurrentRow(0);refresh();dialog.exec();
}
