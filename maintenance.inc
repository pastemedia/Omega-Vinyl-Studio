    QPushButton maintenance{"Maintenance..."};
    void serviceCentre(){
        QDialog d(this);d.setWindowTitle("Plotter maintenance & accuracy");d.resize(960,680);
        QVBoxLayout layout(&d);
        QComboBox target;
        for(int i=0;i<profiles.list.size();++i)target.addItem(station(profiles.list[i]),i);
        target.setCurrentIndex(machine.currentIndex()>0?target.findText(machine.currentText()):profiles.active);
        if(target.currentIndex()<0)target.setCurrentIndex(profiles.active);
        auto name=[&]{return target.currentText();};
        auto *bar=new QHBoxLayout;bar->addWidget(new QLabel("Saved cutter"));bar->addWidget(&target);
        QLabel status;status.setStyleSheet(stats.styleSheet());bar->addWidget(&status,1);layout.addLayout(bar);
        QTabWidget tabs;layout.addWidget(&tabs);tabs.setMinimumHeight(365);
        QWidget care,accuracy;tabs.addTab(&care,"Maintenance plan");tabs.addTab(&accuracy,"Pen accuracy check");
        QVBoxLayout plan(&care),test(&accuracy);
        QLineEdit blade;blade.setPlaceholderText("Match Record usage");blade.setMaxLength(48);
        QDoubleSpinBox bladeM,stripM;
        for(auto *box:{&bladeM,&stripM}){
            box->setRange(0,1000000);box->setSuffix(" m");box->setSpecialValueText("Off");box->setSingleStep(10);
        }
        QSpinBox days;days.setRange(0,3650);days.setSuffix(" days");days.setSpecialValueText("Off");
        QPushButton save("Save plan");
        auto *limits=new QGridLayout;
        QStringList headings{"Tracked blade ID","Blade distance","Strip distance","Service interval"};
        for(int i=0;i<4;++i)limits->addWidget(new QLabel(headings[i]),0,i);
        limits->addWidget(&blade,1,0);limits->addWidget(&bladeM,1,1);limits->addWidget(&stripM,1,2);
        limits->addWidget(&days,1,3);limits->addWidget(&save,1,4);plan.addLayout(limits);
        QLabel usageText;usageText.setTextFormat(Qt::PlainText);usageText.setWordWrap(true);
        usageText.setStyleSheet("background:#e0f2ef;color:#105d54;font-weight:bold;padding:12px;");
        plan.addWidget(&usageText);
        auto *hint=new QLabel("Use your supplier’s limits. Strip wear uses all logged blade distances on this cutter. "
                              "Inspect the strip for grooves. Only record work once it is complete.");
        hint->setWordWrap(true);plan.addWidget(hint);
        QComboBox task;task.addItems({"Blade replaced","Strip replaced","Service completed","Inspection note"});
        QLineEdit note;note.setMaxLength(180);note.setPlaceholderText("Technician, part number or findings");
        QPushButton log("Record work...");
        auto *actions=new QHBoxLayout;actions->addWidget(&task);actions->addWidget(&note,1);actions->addWidget(&log);plan.addLayout(actions);
        plan.addStretch();
        auto *guide=new QLabel("Fit a pen and set pen pressure on the device. Load 95 × 35 mm or larger. "
            "Queue three 25 mm squares with raw axis mapping and no software correction. Confirm the cutter and origin before sending. "
            "Measure between line centres, left to right. Error, spread and any shift from the last saved run must each meet the limit.");
        guide->setWordWrap(true);test.addWidget(guide);
        auto *grid=new QGridLayout;
        QVector<QDoubleSpinBox*> readings;
        for(int i=0;i<3;++i){
            grid->addWidget(new QLabel(QString("Square %1").arg(i+1)),i,0);
            for(int axis:{0,1}){
                auto *box=new QDoubleSpinBox;box->setRange(0,50);box->setSingleStep(.01);
                box->setPrefix(axis?"Y   ":"X   ");box->setSuffix(" mm");box->setSpecialValueText(axis?"Enter Y":"Enter X");
                readings<<box;grid->addWidget(box,i,axis+1);
            }
        }
        QDoubleSpinBox tolerance;tolerance.setRange(.01,5);tolerance.setValue(.2);tolerance.setSingleStep(.01);
        tolerance.setSuffix(" mm");tolerance.setPrefix("Limit   ");grid->addWidget(&tolerance,0,3);
        QPushButton queue("Queue pen test"),record("Save readings");
        grid->addWidget(&queue,1,3);grid->addWidget(&record,2,3);test.addLayout(grid);
        QLabel result;result.setStyleSheet(usageText.styleSheet());result.setWordWrap(true);
        result.setMinimumHeight(3*result.fontMetrics().height()+26);test.addWidget(&result);
        QVector<int> previous;
        auto measurements=[&]{
            QVector<int> values;for(auto *box:readings)values<<qRound(box->value()*100);
            return values;
        };
        auto evaluate=[&]{
            auto text=accuracyResult(measurements(),qRound(tolerance.value()*100),previous);
            record.setEnabled(!text.isEmpty());
            if(text.isEmpty())text=previous.isEmpty()?"Enter six measurements to check size error and spread. This will be the first saved run.":
                "Enter six measurements. Shift compares each reading with the previous saved run on this cutter.";
            result.setText(text);
        };
        for(auto *box:readings)connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&d,evaluate);
        connect(&tolerance,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&d,evaluate);
        layout.addWidget(new QLabel("Cutter history   /   Latest 100 entries"));
        QTableWidget history;history.setColumnCount(3);history.setHorizontalHeaderLabels({"Recorded","Work","Details"});
        history.setEditTriggers(QAbstractItemView::NoEditTriggers);history.setAlternatingRowColors(true);
        history.verticalHeader()->hide();history.horizontalHeader()->setStretchLastSection(true);
        history.setStyleSheet("QHeaderView::section{background:#254965;color:white;padding:6px;border:none;}");
        history.setColumnWidth(0,195);history.setColumnWidth(1,125);layout.addWidget(&history,1);
        QDialogButtonBox buttons(QDialogButtonBox::Close);layout.addWidget(&buttons);
        connect(&buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
        for(auto *b:{&save,&log,&record,&queue})b->setAutoDefault(false);
        ServicePlan current;
        auto dirty=[&]{
            bool changed=blade.text().trimmed()!=current.blade||bladeM.value()!=current.bladeM||
                         stripM.value()!=current.stripM||days.value()!=current.days;
            save.setEnabled(changed);log.setEnabled(!changed&&(task.currentIndex()!=0||!current.blade.isEmpty()));
        };
        connect(&blade,&QLineEdit::textChanged,&d,dirty);
        for(auto *box:{&bladeM,&stripM})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&d,dirty);
        connect(&days,QOverload<int>::of(&QSpinBox::valueChanged),&d,dirty);
        connect(&task,QOverload<int>::of(&QComboBox::currentIndexChanged),&d,dirty);
        auto load=[&]{
            current=ServicePlan::load(db).value(name());
            previous=previousAccuracy(db,name());evaluate();
            auto alerts=current.due();
            status.setStyleSheet(stats.styleSheet()+(alerts.isEmpty()?QString():QString("background:#953c17;")));
            status.setText(alerts.isEmpty()?"MAINTENANCE    /    No reminders due":"DUE    /    "+alerts.join("    •    "));
            blade.setText(current.blade);bladeM.setValue(current.bladeM);stripM.setValue(current.stripM);days.setValue(current.days);
            dirty();
            usageText.setText(QString("Blade   %1    /    Strip   %2 m    /    Service due   %3\n%4 material records without blade distance since strip change")
                .arg(current.blade.isEmpty()?QString("Unassigned"):QString::number(current.bladeMm/1000,'f',3)+" m")
                .arg(current.stripMm/1000,0,'f',3).arg(current.days?current.since.addDays(current.days).toString(Qt::ISODate):QString("Off"))
                .arg(current.missing));
            auto rows=db.query("SELECT stamp,task,blade,note FROM service_log WHERE machine=? ORDER BY id DESC LIMIT 100",{name()});
            history.setRowCount(0);
            while(rows.next()){
                int r=history.rowCount();history.insertRow(r);
                for(int c=0;c<3;++c){
                    QString text=rows.value(c).toString();
                    if(c==2)text+=(text.isEmpty()?QString():QString("   /   "))+rows.value(3).toString();
                    auto *cell=new QTableWidgetItem(text);cell->setToolTip(text);history.setItem(r,c,cell);
                }
            }
            history.resizeRowsToContents();
        };
        connect(&target,QOverload<int>::of(&QComboBox::currentIndexChanged),&d,[&]{safe([&]{
            note.clear();for(auto *box:readings)box->setValue(0);
            load();
        });});
        connect(&save,&QPushButton::clicked,&d,[&]{safe([&]{
            ServicePlan p;p.blade=blade.text().trimmed();p.bladeM=bladeM.value();p.stripM=stripM.value();p.days=days.value();
            p.save(db,name());load();
        });});
        connect(&log,&QPushButton::clicked,&d,[&]{safe([&]{
            int i=task.currentIndex();
            if(i==3&&note.text().trimmed().isEmpty())throw QString("Enter inspection findings.");
            if(i!=3&&QMessageBox::question(&d,"Confirm completed work",task.currentText()+" on "+name()+
                "? This resets only the selected counter.",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            ServicePlan::record(db,name(),QStringList{"Blade","Strip","Service","Inspection"}[i],note.text());note.clear();load();
        });});
        int queued=0;
        connect(&queue,&QPushButton::clicked,&d,[&]{safe([&]{
            queued=db.add(accuracyPattern(profiles.list.at(target.currentIndex())));d.accept();
        });});
        connect(&record,&QPushButton::clicked,&d,[&]{safe([&]{
            saveAccuracy(db,name(),measurements(),qRound(tolerance.value()*100));
            for(auto *box:readings)box->setValue(0);
            load();
        });});
        evaluate();load();d.exec();
        if(queued){QSignalBlocker guard(roll);roll.setCurrentIndex(0);showAll(queued);}
        else refresh(selected);
    }
