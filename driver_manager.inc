void guidedSetup(QString presetMaker={}){
    cutter::GuidedSetup wizard(js,profiles,this,presetMaker);
    if(wizard.exec()!=QDialog::Accepted||!wizard.check.passed||!wizard.confirm.isChecked())return;
    auto next=profiles;next.active=next.list.size();next.list<<wizard.draft;
    if(!next.save(profileFile))return warn("Cannot save the new cutter profile.");
    profiles=next;materialName.clear();defaultPasses=1;displayProfile();
    if(wizard.configure.isChecked())connectionWizard();
}

// Operator observations belong to one exact machine setup and generated test.
static QString testRecordKey(const cutter::Profile &p,int pattern,const QByteArray &wire){
    QByteArray identity=QJsonDocument(p.json()).toJson(QJsonDocument::Compact);
    identity+='\n';identity+=QByteArray::number(pattern);identity+='\n';identity+=wire;
    return "tests/"+QString::fromLatin1(QCryptographicHash::hash(identity,QCryptographicHash::Sha256).toHex());
}

void driverManager(){
    QDialog dlg(this);dlg.resize(1000,655);dlg.setWindowTitle("Plotter Driver Manager   /   Omega Vinyl Studio");
    QGridLayout layout(&dlg);layout.setColumnStretch(1,1);layout.setRowStretch(1,1);
    auto heading=[](QString text){
        auto *label=new QLabel(text);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);
        label->setStyleSheet("background:#19334c;color:white;padding:11px;font-weight:bold;");
        return label;
    };
    auto *title=heading("PLOTTER DRIVERS");layout.addWidget(title,0,0,1,2);
    auto *left=new QVBoxLayout;layout.addLayout(left,1,0);
    QListWidget list;list.setMinimumWidth(225);list.setObjectName("driverList");
    list.setStyleSheet("QListWidget{background:#f3f7fa;border:1px solid #c7d5e2;} QListWidget::item{padding:9px;} QListWidget::item:selected{background:#087870;color:white;}");
    left->addWidget(new QLabel("SAVED PROFILES"));left->addWidget(&list,1);
    QPushButton apply("Make active"),edit("Edit profile..."),create("New profile..."),load("Import one..."),saveOne("Export one...");
    left->addWidget(&apply);left->addWidget(&edit);left->addWidget(&create);
    auto *setup=new QPushButton("Setup review...");setup->setObjectName("driverReview");
    setup->setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:8px;");left->addWidget(setup);
    auto *audit=new QPushButton("Check all patterns...");left->addWidget(audit);
    auto *files=new QHBoxLayout;files->addWidget(&load);files->addWidget(&saveOne);left->addLayout(files);
    auto *portable=new QPushButton("Export portable library...");
    portable->setToolTip("All saved profiles without COM ports, USB bindings or tap permission.");
    left->addWidget(portable);
    QPushButton backup("Local backup..."),restore("Restore...");
    auto *library=new QHBoxLayout;library->addWidget(&backup);library->addWidget(&restore);left->addLayout(library);
    backup.setToolTip("Includes saved ports, adapter IDs and tool tap permissions. Keep this file private.");
    connect(&backup,&QPushButton::clicked,&dlg,[&]{
        auto file=QFileDialog::getSaveFileName(&dlg,"Back up local cutter settings including USB bindings","omega-cutters.json","Profiles (*.json)");
        if(!file.isEmpty()&&!profiles.save(file))warn("Could not save the local cutter backup.");
    });
    connect(portable,&QPushButton::clicked,&dlg,[&]{
        auto file=QFileDialog::getSaveFileName(&dlg,"Export all portable cutter settings","omega-drivers.json","Driver library (*.json)");
        if(!file.isEmpty()&&!cutter::exportLibrary(profiles,file))warn("Cannot export the cutter library.");
    });
    auto *right=new QVBoxLayout;layout.addLayout(right,1,1);
    QLabel connection,capabilities,encoding,record;
    for(auto *label:{&connection,&capabilities,&encoding,&record}){
        label->setWordWrap(true);label->setTextFormat(Qt::PlainText);
    }
    right->addWidget(heading("01    CONNECTION"));right->addWidget(&connection);
    QPushButton refresh("Refresh ports"),wizard("Connection wizard..."),inspect("Diagnostics...");
    auto *ports=new QHBoxLayout;ports->addWidget(&refresh);ports->addWidget(&wizard);ports->addWidget(&inspect);
    right->addLayout(ports);right->addWidget(heading("02    COMMAND SETTINGS"));right->addWidget(&capabilities);
    right->addWidget(heading("03    TEST CUT    /    ONE PASS"));
    QComboBox pattern;pattern.addItems(cutter::driverPatterns());
    QPushButton preview("Preview test...");preview.setObjectName("driverTest");
    preview.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:8px;");
    auto *trial=new QHBoxLayout;trial->addWidget(&pattern,1);trial->addWidget(&preview);right->addLayout(trial);
    right->addWidget(&encoding);
    QPlainTextEdit bytes;bytes.setReadOnly(true);bytes.setMinimumHeight(55);
    bytes.setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    bytes.setStyleSheet("background:#f2f7fa;color:#16344b;padding:5px;");right->addWidget(&bytes,1);
    QPushButton log("Record inspection..."),close("Close");
    auto *result=new QHBoxLayout;result->addWidget(&record,1);result->addWidget(&log);right->addLayout(result);
    layout.addWidget(&close,2,1,Qt::AlignRight);
    auto *hint=new QLabel("Profile changes clear the active material preset.");hint->setWordWrap(true);layout.addWidget(hint,2,0);
    for(auto *b:dlg.findChildren<QPushButton*>())b->setAutoDefault(false);
    QSettings records(QFileInfo(recovery).absolutePath()+"/driver-tests.ini",QSettings::IniFormat);
    QJSValue job;
    QString key;
    auto selected=[&]{return profiles.list.at(list.currentRow());};
    auto update=[&]{
        if(list.currentRow()<0)return;
        auto p=selected();bool active=list.currentRow()==profiles.active;
        apply.setEnabled(!active);wizard.setEnabled(active);inspect.setEnabled(active);
        create.setEnabled(profiles.list.size()<100);load.setEnabled(create.isEnabled());
        title->setText("PLOTTER DRIVER MANAGER    /    "+(p.machine().isEmpty()?QString("Model unspecified"):p.machine())+
                       "    /    "+p.language());
        QString desc=p.port.isEmpty()?"Choose port when sending":p.port+"   /   Offline";
        QString adapter;
        for(auto info:QSerialPortInfo::availablePorts())if(info.portName()==p.port){
            adapter=cutter::adapterId(info);
            desc=p.port+"   /   "+info.description()+"   "+info.manufacturer();
            if(info.hasVendorIdentifier()&&info.hasProductIdentifier())
                desc+=QString("   /   VID %1   PID %2").arg(info.vendorIdentifier(),4,16,QChar('0')).arg(info.productIdentifier(),4,16,QChar('0')).toUpper();
            if(!info.serialNumber().isEmpty())desc+="   S/N "+info.serialNumber();
            break;
        }
        if(!p.adapter.isEmpty()&&!adapter.isEmpty()&&cutter::connectedAdapter(p.port).isEmpty()){
            desc+="   /   Duplicate or disconnected USB identity";adapter.clear();
        }
        bool match=cutter::matchesAdapter(p,adapter);
        if(match&&!p.adapter.isEmpty())desc+="   /   Adapter matched";
        if(!match)desc+="\nExpected USB "+p.adapter+". Check the adapter in Connection wizard.";
        if(p.serialPending)connection.setText("USB serial inactive. Configure in Connection wizard or use LAN / UDisk.");
        else connection.setText(desc+QString("\n%1 baud   /   8N1   /   %2 flow   /   %3 s timeout   /   %4 ms delay")
                           .arg(p.baud).arg(cutter::flows()[p.flow]).arg(p.timeout).arg(p.delayMs));
        connection.setStyleSheet(match?"color:#19334c;":"color:#a22b28;font-weight:bold;");
        capabilities.setText(p.driver.description()+QString("   /   %1 B blocks\n").arg(p.driver.block)+
            (p.dmpl?QString("Experimental DMPL 2. Device speed and pressure. No manual motion."):
             QString("HP-GL jog   /   VS %1   /   FS %2   /   PD–PU test %3")
                .arg(p.speed?QString::number(p.speed):"off",p.force?QString::number(p.force):"off",
                     p.allowTap&&!p.delayMs?"enabled":"off")));
        job=js.globalObject().property("testPattern").call({widthMM.value(),heightMM.value(),js.toScriptValue(p.options()),pattern.currentIndex()});
        QByteArray wire;
        if(!job.isError())wire=p.wire(p.driver.encode(cutting::Plan(job,heightMM.value()).output(1),widthMM.value(),heightMM.value()));
        key=testRecordKey(p,pattern.currentIndex(),wire);
        bytes.setPlainText(QString::fromLatin1(wire));
        bytes.setLineWrapMode(QPlainTextEdit::NoWrap);
        preview.setEnabled(active&&match&&!wire.isEmpty());
        log.setEnabled(active&&!p.model.isEmpty()&&!wire.isEmpty());
        encoding.setText(wire.isEmpty()?"Encoding blocked. Check sheet dimensions, scale and protocol.":
            !active?"Make this profile active to connect or test.":
            !match?"Test blocked. Restore the required USB adapter.":
            QString("Local encoding passed    /    %1 bytes. Confirm language and units on the cutter.").arg(wire.size()));
        record.setText(records.value(key,p.model.isEmpty()?"Specify a model to record a result.":"No operator inspection recorded.").toString());
    };
    auto populate=[&]{
        QSignalBlocker lock(list);list.clear();
        for(int i=0;i<profiles.list.size();++i){
            const auto &p=profiles.list.at(i);
            list.addItem(p.name+"\n"+(i==profiles.active?"Active   /   ":"")+(p.dmpl?"DMPL 2":"HP-GL"));
        }
        list.setCurrentRow(profiles.active);update();
    };
    auto commitDriver=[&](const cutter::Profiles &next){
        if(!next.save(profileFile))return warn("Cannot save profiles. Check names and driver settings.");
        profiles=next;materialName.clear();defaultPasses=1;displayProfile();populate();
    };
    auto review=[&](cutter::Profiles next){
        cutter::Editor editor(next,&dlg);editor.findChild<QTabWidget*>()->setCurrentIndex(1);
        if(editor.exec()==QDialog::Accepted)commitDriver(editor.draft);
    };
    connect(&restore,&QPushButton::clicked,&dlg,[&]{
        auto file=QFileDialog::getOpenFileName(&dlg,"Restore cutter profiles",{},"Profiles (*.json)");
        if(file.isEmpty())return;
        cutter::Profiles imported;
        if(!QFileInfo(file).isFile()||!imported.load(file))return warn("Invalid cutter profile backup.");
        cutter::RestoreProfiles choose(profiles,imported,&dlg);
        if(choose.exec()==QDialog::Accepted&&choose.apply.isEnabled())review(choose.result);
    });
    connect(&list,&QListWidget::currentRowChanged,&dlg,update);
    connect(&pattern,QOverload<int>::of(&QComboBox::currentIndexChanged),&dlg,update);
    connect(audit,&QPushButton::clicked,&dlg,[&]{
        QDialog review(&dlg);review.setWindowTitle("Offline command checks");review.resize(805,550);
        QVBoxLayout body(&review);cutter::CommandCheck checks;body.addWidget(&checks);
        checks.run(js,selected());review.exec();
    });
    connect(&refresh,&QPushButton::clicked,&dlg,update);
    connect(&apply,&QPushButton::clicked,&dlg,[&]{auto next=profiles;next.active=list.currentRow();commitDriver(next);});
    connect(&edit,&QPushButton::clicked,&dlg,[&]{auto next=profiles;next.active=list.currentRow();review(next);});
    connect(&create,&QPushButton::clicked,&dlg,[&]{
        auto next=profiles;cutter::Profile p;p.name="New plotter";next.active=next.list.size();next.list<<p;review(next);
    });
    connect(&load,&QPushButton::clicked,&dlg,[&]{
        auto file=QFileDialog::getOpenFileName(&dlg,"Import one driver",{},"Driver (*.json)");
        if(file.isEmpty())return;
        auto next=profiles;
        if(!cutter::importDriver(next,file))return warn("Choose a valid single-profile JSON file. Use Restore profiles for a full backup.");
        review(next);
    });
    connect(&saveOne,&QPushButton::clicked,&dlg,[&]{
        auto file=QFileDialog::getSaveFileName(&dlg,"Export without port, USB binding or tool-test permission","plotter.json","Driver (*.json)");
        if(!file.isEmpty()&&!cutter::exportDriver(selected(),file))warn("Could not export this driver.");
    });
    connect(&wizard,&QPushButton::clicked,&dlg,[&]{connectionWizard();populate();});
    connect(&inspect,&QPushButton::clicked,&dlg,[&]{diagnostics();populate();});
    connect(&preview,&QPushButton::clicked,&dlg,[&]{
        auto p=selected();
        showJob(job,true,{},heightMM.value(),"driver-test.plt",0,false,&p,false,p.machine()+"   /   "+pattern.currentText());
        update();
    });
    connect(&log,&QPushButton::clicked,&dlg,[&]{
        bool ok=false;
        auto verdict=QInputDialog::getItem(&dlg,"Physical test inspection",selected().machine()+"   /   "+pattern.currentText()+
            "\nAfter inspecting the physical sample, record your result.",{"Failed","Passed"},0,false,&ok);
        if(!ok)return;
        auto note=QInputDialog::getText(&dlg,"Inspection notes","Scale, direction and cut quality",QLineEdit::Normal,{},&ok);
        if(!ok)return;
        records.setValue(key,"Operator   /   "+verdict+"   /   "+QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm")+"   "+note.left(150));
        records.sync();if(records.status()!=QSettings::NoError)return warn("Could not save the inspection.");
        update();
    });
    connect(setup,&QPushButton::clicked,&dlg,[&]{
        cutter::DriverReview page(&dlg);
        auto reload=[&]{
            int row=page.checks.tests.currentRow();
            page.run(js,profiles,list.currentRow(),widthMM.value(),heightMM.value(),records,testRecordKey);
            if(row>=0)page.checks.tests.setCurrentCell(row,0);
        };
        auto scan=[&]{page.scan(profiles,list.currentRow(),cutter::serialInventory());};
        connect(&page.rescan,&QPushButton::clicked,&page,scan);
        connect(&page.wizard,&QPushButton::clicked,&page,[&]{
            if(list.currentRow()!=profiles.active)return;
            connectionWizard();populate();reload();
        });
        auto test=[&](bool withPen){
            scan();
            if(!page.cut.isEnabled())return;
            int row=page.checks.tests.currentRow();
            pattern.setCurrentIndex(row);update();
            if(!preview.isEnabled()||bytes.toPlainText().toLatin1()!=page.checks.payloads.value(row))return;
            if(withPen){
                auto p=cutter::penTrial(selected());
                auto sample=js.globalObject().property("testPattern").call({widthMM.value(),heightMM.value(),js.toScriptValue(p.options()),row});
                showJob(sample,true,pattern.currentText(),heightMM.value(),"driver-pen.plt",0,false,&p,true);
            }else preview.click();
            reload();
        };
        connect(&page.pen,&QPushButton::clicked,&page,[&]{test(true);});
        connect(&page.cut,&QPushButton::clicked,&page,[&]{test(false);});
        connect(&page.log,&QPushButton::clicked,&page,[&]{
            pattern.setCurrentIndex(page.checks.tests.currentRow());update();
            if(log.isEnabled()&&bytes.toPlainText().toLatin1()==page.checks.payloads.value(pattern.currentIndex()))log.click();
            reload();
        });
        reload();page.exec();update();
    });
    connect(&close,&QPushButton::clicked,&dlg,&QDialog::reject);
    populate();dlg.exec();
}
