QString saveTrialMaterial(QString label,const cutter::Profile &p,int passes,bool fine){
    if(label.isEmpty()||label.size()>48||label.contains('/')||label.contains('\\')||label=="."||label=="..")
        return QString("Enter a new material name without slashes.");
    QSettings store(QFileInfo(recovery).absolutePath()+"/materials.ini",QSettings::IniFormat);
    if(store.childGroups().contains(label,Qt::CaseInsensitive))return QString("Choose a new name to keep the existing preset.");
    store.beginGroup(label);store.setValue("speed",p.speed);store.setValue("force",p.force);
    store.setValue("pivotStep",p.pivotStep);
    store.setValue("offset",p.offset);store.setValue("overcut",p.overcut);store.setValue("passes",passes);store.setValue("fine",fine);
    store.endGroup();store.sync();
    if(store.status()!=QSettings::NoError)return QString("Could not save the new material.");
    materialName=label;materialSettings=p;defaultPasses=passes;
    return {};
}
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

// Save only calibration values. Restoring a trial must preserve the current
// connection, adapter binding, driver and transport policy.
static bool readCalibration(QJsonObject values,cutter::Profile &profile){
    auto p=profile;
    p.speed=values["speed"].toInt(-1);p.force=values["force"].toInt(-1);
    p.pivotStep=values.contains("pivotStep")?values["pivotStep"].toInt(-1):0;
    p.offset=values["offset"].toDouble(-1);p.overcut=values["overcut"].toDouble(-1);
    p.scaleX=values["scaleX"].toDouble(-1);p.scaleY=values["scaleY"].toDouble(-1);
    if(!p.valid())return false;
    profile=p;
    return true;
}
static QString calibrationValues(const cutter::Profile &p){
    return QString("Offset %1 mm   /   Overcut %2 mm\nVS %3   /   FS %4\nX × %5   /   Y × %6")
        .arg(p.offset,0,'f',2).arg(p.overcut,0,'f',2)
        .arg(p.speed?QString::number(p.speed):"device",p.force?QString::number(p.force):"device")
        .arg(p.scaleX,0,'f',5).arg(p.scaleY,0,'f',5)+(p.pivotStep?QString("    /    Corner step %1°").arg(p.pivotStep):QString());
}

void calibrationLab(){
    const auto base=jobProfile();
    QDialog d(this);d.setWindowTitle("Machine Calibration Studio   /   Omega Vinyl Studio");d.resize(1120,720);
    QVBoxLayout body(&d);
    QLabel title("MACHINE CALIBRATION     /     "+base.name+"     /     "+base.language());
    title.setTextFormat(Qt::PlainText);title.setWordWrap(true);
    title.setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:12px");
    body.addWidget(&title);
    QTabWidget tabs;body.addWidget(&tabs);
    auto *sheet=new QWidget;tabs.addTab(sheet,"Test grid");
    auto *history=new QListWidget;history->setWordWrap(true);history->addItems(calibrationLog());
    tabs.addTab(history,"Saved results");
    QSettings library(QFileInfo(recovery).absolutePath()+"/calibration.ini",QSettings::IniFormat);
    const auto storage=machineLogKey(profiles.current())+"/presets";
    auto presets=QJsonDocument::fromJson(library.value(storage).toByteArray()).object();
    auto *saved=new QWidget;tabs.addTab(saved,"Machine presets");
    auto *pane=new QGridLayout(saved);
    QListWidget list;list.setObjectName("machinePresets");list.addItems(presets.keys());
    pane->addWidget(&list,0,0,4,1);
    QLabel machine("Active cutter    /    "+profiles.current().name+"\n"+base.driver.description());
    machine.setTextFormat(Qt::PlainText);machine.setWordWrap(true);pane->addWidget(&machine,0,1);
    QLabel savedInfo;savedInfo.setTextFormat(Qt::PlainText);savedInfo.setWordWrap(true);
    savedInfo.setStyleSheet("background:#e4f2f2;color:#104f54;padding:14px;");pane->addWidget(&savedInfo,1,1);
    auto *explain=new QLabel("Apply replaces the cutter defaults, clears the material override and resets passes to one. Connection settings and prepared jobs stay unchanged. No motion is sent.");
    explain->setWordWrap(true);pane->addWidget(explain,2,1);
    QPushButton apply("Apply to this cutter"),remove("Delete preset");
    apply.setObjectName("applyCalibration");
    auto *buttons=new QHBoxLayout;buttons->addWidget(&remove);buttons->addWidget(&apply);pane->addLayout(buttons,3,1);
    auto selected=[&]{return list.currentItem()?list.currentItem()->text():QString();};
    auto inspect=[&]{
        auto p=profiles.current();
        bool ok=readCalibration(presets.value(selected()).toObject(),p);
        apply.setEnabled(ok);remove.setEnabled(!selected().isEmpty());
        const auto data=presets.value(selected()).toObject();
        QString trial=data.contains("pattern")?QString("\nTrial    %1    /    %2    /    %3")
            .arg(data["pattern"].toString(),data["fine"].toBool()?"Fine detail":"Standard",data["inspection"].toString()):QString();
        if(data.contains("passes"))trial+=QString("\nTested passes per contour    %1    /    Save a material to reuse the pass count.").arg(data["passes"].toInt());
        if(data["fine"].toBool())trial+="\nEnable Fine detail separately or use a matching material preset.";
        savedInfo.setText(ok?"SAVED SETTINGS\n"+calibrationValues(p)+trial+"\n\nCURRENT DEFAULTS\n"+calibrationValues(profiles.current()):
            presets.isEmpty()?"Choose a test cell and save a named machine preset to compare it here.":"Invalid or missing calibration. Select another preset.");
    };
    connect(&list,&QListWidget::currentRowChanged,&d,inspect);
    list.setCurrentRow(0);inspect();
    auto persist=[&](QJsonObject next){
        library.setValue(storage,QJsonDocument(next).toJson(QJsonDocument::Compact));library.sync();
        if(library.status()!=QSettings::NoError){warn("Could not update machine presets.");return false;}
        presets=next;list.clear();list.addItems(presets.keys());list.setCurrentRow(0);inspect();
        return true;
    };
    connect(&remove,&QPushButton::clicked,&d,[&]{
        if(QMessageBox::question(&d,"Delete preset","Delete the selected machine preset?",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        auto next=presets;next.remove(selected());persist(next);
    });
    connect(&apply,&QPushButton::clicked,&d,[&]{
        auto next=profiles;
        auto &p=next.list[next.active];
        if(!readCalibration(presets.value(selected()).toObject(),p))return warn("Invalid calibration.");
        if(QMessageBox::question(&d,"Apply calibration","Replace cutter defaults and clear the active material?\n\n"+calibrationValues(p),
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        if(!next.save(profileFile))return warn("Could not save cutter settings.");
        profiles=next;materialName.clear();defaultPasses=1;displayProfile();
        calibrationLog(p.name+"   /   Applied "+selected()+"   /   "+calibrationValues(p));d.accept();
    });
    auto *grid=new QGridLayout(sheet);grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
    QComboBox mode,pattern;
    mode.setObjectName("trialMode");
    mode.addItems({"Blade offset × overcut","Speed × pressure","Passes × pressure","Blade offset × passes"});
    pattern.setObjectName("trialPattern");
    pattern.addItems({"Square + triangle","Circle + diamond","Stepped corners","Lettering AE   /   8 mm","Lettering AE   /   5 mm","Lettering AE   /   3 mm","Star + triangular opening","Figure 8   /   3 mm"});
    QCheckBox fine("Fine detail");fine.setObjectName("trialFine");fine.setChecked(materialFine());
    QComboBox verdict;verdict.setObjectName("trialInspection");
    verdict.addItems({"Unrated","Clean cut","Rounded corners","Hooked corners","Open seam","Lifting detail","Liner scored","Incomplete cut"});
    const QStringList guidance={
        "", "Check the inner opening and liner before saving.",
        "Check blade depth. In the blade grid, test a slightly higher offset on fresh scrap.",
        "Check for double compensation. In the blade grid, test a slightly lower offset.",
        "Check blade rotation and slip before increasing overcut in the blade grid.",
        "Check blade sharpness. Try lower speed and less overcut.",
        "Stop. Reduce blade exposure or pressure before another test.",
        "Check blade condition, depth and support before adjusting pressure."
    };
    grid->addWidget(&mode,0,0);grid->addWidget(&pattern,0,1);
    QTableWidget table(3,3);table.setObjectName("couponGrid");
    table.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table.verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table.horizontalHeader()->hide();table.verticalHeader()->hide();
    table.setEditTriggers(QAbstractItemView::NoEditTriggers);
    table.setSelectionMode(QAbstractItemView::SingleSelection);
    table.setStyleSheet("QTableWidget{background:#f2f6fa;gridline-color:#c4d2df;color:#18364d;font-weight:bold;}"
                        "QTableWidget::item:selected{background:#087870;color:white;}");
    table.setMinimumSize(615,255);table.setIconSize(QSize(44,44));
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
    QComboBox pivot;cutter::pivotChoices(pivot);pivot.setObjectName("trialPivot");
    pivot.setCurrentIndex(pivot.findData(base.pivotStep));form->addRow("Corner step",&pivot);
    QSpinBox firstPass;firstPass.setRange(1,6);firstPass.setSuffix("×");firstPass.setObjectName("firstPass");
    firstPass.setToolTip("Left column. Each column to the right adds one pass per contour.");
    QLabel firstLabel("First column");
    auto *passRow=new QHBoxLayout;passRow->addWidget(&fine);passRow->addWidget(&firstLabel);passRow->addWidget(&firstPass);
    form->addRow(passRow);
    QLabel workload;workload.setObjectName("trialWorkload");workload.setWordWrap(true);
    workload.setMinimumHeight(64);
    workload.setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:10px;");
    form->addRow(&workload);
    QLabel help;help.setWordWrap(true);help.setFixedWidth(305);form->addRow(&help);
    QLineEdit notes;notes.setMaxLength(160);notes.setPlaceholderText("Add a note...");
    form->addRow("Inspection",&verdict);
    form->addRow("Notes",&notes);
    QLineEdit name;name.setMaxLength(48);name.setPlaceholderText("New preset name");
    form->addRow("Preset name",&name);
    QPushButton snapshot("Save machine preset");
    snapshot.setObjectName("snapshotTrial");
    QPushButton record("Record result"),savePreset("Save new material and apply");
    record.setObjectName("recordTrial");savePreset.setObjectName("saveTrial");
    name.setObjectName("trialMaterial");notes.setObjectName("trialNotes");
    form->addRow(&record);form->addRow(&snapshot);form->addRow(&savePreset);
    QLabel status;status.setWordWrap(true);status.setTextFormat(Qt::PlainText);
    status.setStyleSheet("background:#e4f2f2;color:#104f54;padding:9px;");
    grid->addWidget(&status,2,0,1,2);
    QPushButton preview("Preview selected test..."),travel("Pen travel and tracking..."),close("Close");
    preview.setObjectName("previewTrial");
    preview.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:9px;");
    auto *bar=new QHBoxLayout;body.addLayout(bar);bar->addWidget(&travel);bar->addStretch();
    bar->addWidget(&preview);bar->addWidget(&close);
    for(auto *b:{&preview,&travel,&close,&record,&savePreset,&snapshot,&apply,&remove})b->setAutoDefault(false);
    auto cell=[&]{return (2-table.currentRow())*3+table.currentColumn();};
    auto bladePasses=[&]{return mode.currentIndex()==3;};
    auto passesFor=[&](int n){return bladePasses()?firstPass.value()+n/3:mode.currentIndex()==2?firstPass.value()+n%3:1;};
    auto candidate=[&](int n){
        auto p=couponProfile(base,!bladePasses()&&mode.currentIndex()!=0,n,mode.currentIndex()==1?vs.value():0,fs.value(),offset.value(),extra.value());
        if(bladePasses())p.overcut=base.overcut;
        p.pivotStep=pivot.currentData().toInt();
        return p;
    };
    auto setting=[](int n){return n?QString::number(n):QString("device");};
    auto trialPath=[&](const cutter::Profile &p,int n){
        auto options=p.options();options["fine"]=fine.isChecked();
        // Pattern IDs 3 and 4 are open pen tests, outside the blade grid.
        int id=pattern.currentIndex();
        return js.globalObject().property("testPattern").call({85,85,js.toScriptValue(options),id<3?id:id+2,n});
    };
    auto summary=[&](int n){
        auto p=candidate(n);
        return QString("Cell %1   /   %2   /   VS %3   FS %4   /   Offset %5 mm   Overcut %6 mm")
              .arg(n+1).arg(pattern.currentText(),setting(p.speed),setting(p.force))
              .arg(p.offset,0,'f',2).arg(p.overcut,0,'f',2)+QString("   /   Passes %1").arg(passesFor(n))+(fine.isChecked()?"   /   Fine detail":"   /   Standard")+(p.pivotStep?QString("   /   Pivot %1°").arg(p.pivotStep):QString());
    };
    QSet<int> reviewed;
    QHash<QString,QString> drafts;
    QHash<QString,int> inspections;
    auto key=[&]{return summary(cell());};
    // Record the inspection against the actual test parameters, not just the tile.
    auto trialKey=[&](int n){
        return QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(candidate(n).options()))
            .toJson(QJsonDocument::Compact))+summary(n);
    };
    auto refresh=[&]{
        bool multi=mode.currentIndex()==2,pressure=multi||mode.currentIndex()==1;
        firstLabel.setText(bladePasses()?"Bottom row":"First column");
        firstPass.setToolTip(bladePasses()?"Each row above adds one pass per contour.":"Each column to the right adds one pass per contour.");
        firstPass.setEnabled(multi||bladePasses());
        firstPass.setVisible(multi||bladePasses());firstLabel.setVisible(multi||bladePasses());

        auto showField=[&](QWidget &field,bool on){
            field.setVisible(on);form->labelForField(&field)->setVisible(on);
        };
        showField(offset,!pressure);showField(extra,!pressure&&!bladePasses());
        showField(vs,pressure&&!multi);showField(fs,pressure);
        workload.setVisible(bladePasses());workload.setText("Check the selected test");
        offset.setEnabled(!pressure);extra.setEnabled(!pressure&&!bladePasses());
        vs.setEnabled(pressure&&!multi&&base.speed);fs.setEnabled(pressure&&base.force);
        help.setText(pressure?"Columns increase speed. Rows increase pressure upward. The highest values come from the active preset. Check VS and FS support.":"Columns increase blade offset. Rows increase overcut upward. Rounded corners suggest more offset, hooks suggest less. Disable hardware compensation first.");
        if(multi)help.setText("Passes increase to the right. Pressure increases upward. Start at cell 1 on fresh scrap. Stop if the liner is scored.");
        if(bladePasses())help.setText("Offset increases to the right. Passes increase upward. Pressure and overcut stay fixed. Start at the bottom. Check the liner before adding a pass.");
        if(verdict.currentIndex()>0)help.setText(guidance.at(verdict.currentIndex()));
        QString geometryError,detailInfo;
        for(int n=0;n<9;n++){
            auto p=candidate(n);
            auto *item=table.item(2-n/3,n%3);
            auto label=pressure?QString("VS %1\nFS %2").arg(setting(p.speed),setting(p.force)):
                QString("Offset %1 mm\nOvercut %2 mm").arg(p.offset,0,'f',2).arg(p.overcut,0,'f',2);
            if(bladePasses())label=QString("Offset %1 mm\nPasses %2").arg(p.offset,0,'f',2).arg(passesFor(n));
            if(multi)label=QString("Passes %1\nFS %2").arg(passesFor(n)).arg(setting(p.force));
            if(pressure&&((!multi&&p.speed<1)||p.force<1))label="Unavailable";
            int resultIndex=inspections.value(trialKey(n));
            QString mark=resultIndex?"   /   "+verdict.itemText(resultIndex):reviewed.contains(n)?"   /   Previewed":"";
            item->setBackground(QColor(resultIndex==1?"#c1efdf":resultIndex>1?"#ffe0c7":"#f2f6fa"));
            item->setToolTip(summary(n)+"\n"+guidance.at(resultIndex));
            item->setText(QString::number(n+1)+mark+"\n"+label);
            item->setIcon(QIcon());
            if(p.speed<0||p.force<0||label=="Unavailable")continue;
            // Draw the actual device-grid geometry, including compensation.
            p.name=profiles.current().name;
            auto result=trialPath(p,n);
            try{
                if(result.isError())throw result.toString();
                if(n==cell()&&fine.isChecked()){
                    auto stats=result.property("detail");
                    detailInfo=QString("   /   %1 shifted starts, %2 refined turns, %3 overcut limits")
                        .arg(stats.property("starts").toInt()).arg(stats.property("pivots").toInt()).arg(stats.property("limited").toInt());
                }
                cutting::Plan plan(result,85);
                auto bytes=p.driver.encode(plan.output(passesFor(n)),85,85);
                spool::Job job{"Calibration",bytes,p,85,85,passesFor(n)};
                auto path=job.inspect();
                auto rect=path.boundingRect();
                auto wire=p.wire(bytes);
                if(rect.isEmpty()||wire.isEmpty())throw QString("Unsupported test geometry.");
                if(bladePasses()&&n==cell()){
                    workload.setText(QString("CELL %1    /    %2 knife lifts    /    %3 B\n%4 contours × %5 passes")
                        .arg(n+1).arg(plan.order.size()*passesFor(n)).arg(wire.size()).arg(plan.order.size()).arg(passesFor(n)));
                }
                QPixmap image(88,88);image.fill(QColor("#ffffff"));
                QPainter painter(&image);painter.setRenderHint(QPainter::Antialiasing);
                painter.translate(44,44);double scale=74/qMax(rect.width(),rect.height());
                painter.scale(scale,scale);painter.translate(-rect.center());
                painter.setPen(QPen(QColor("#087870"),2/scale));painter.drawPath(path);
                painter.setBrush(QColor("#d55d13"));painter.setPen(Qt::NoPen);
                painter.drawEllipse(path.pointAtPercent(0),4/scale,4/scale);painter.end();
                item->setIcon(QIcon(image));
            }catch(const QString &message){
                item->setText("Unavailable");
                if(n==cell())geometryError=message;
            }
        }
        QString error=geometryError;
        if(multi&&(base.dmpl||!base.force))error="Enable FS in a supported HP-GL profile or material first.";
        else if(multi&&base.force<=2*fs.value())error="Reduce the pressure step. All three pressure values must be positive.";
        else if(!multi&&pressure&&(base.dmpl||!base.speed||!base.force))error="Enable both VS and FS in a supported HP-GL profile or material first.";
        else if(!multi&&pressure&&(base.speed<=2*vs.value()||base.force<=2*fs.value()))error="Reduce the step. All nine speed and pressure values must be positive.";
        else if(widthMM.value()<85||heightMM.value()<85)error="Set media to at least 85 × 85 mm for the grid.";
        status.setText(error.isEmpty()?key()+"\nFixed lower-left origin. Use fresh scrap for each grid."+detailInfo:error);
        preview.setEnabled(error.isEmpty());record.setEnabled(error.isEmpty());
        verdict.setEnabled(error.isEmpty());
        bool repeated=passesFor(cell())>1;
        if(error.isEmpty()&&(bladePasses()||repeated)&&!verdict.currentIndex())status.setText(status.text()+"\nCheck the liner and rate a clean cut before saving this trial.");
        const bool canSave=error.isEmpty()&&(verdict.currentIndex()==1||(!bladePasses()&&!repeated&&!verdict.currentIndex()));
        savePreset.setEnabled(canSave);snapshot.setEnabled(canSave);
    };
    connect(&notes,&QLineEdit::textEdited,&d,[&](QString text){drafts[trialKey(cell())]=text;});
    connect(&verdict,QOverload<int>::of(&QComboBox::currentIndexChanged),&d,[&](int index){
        inspections[trialKey(cell())]=index;refresh();
    });
    auto changed=[&]{
        QSignalBlocker guard(verdict);
        verdict.setCurrentIndex(inspections.value(trialKey(cell())));
        notes.setText(drafts.value(trialKey(cell())));refresh();
    };
    connect(&fine,&QCheckBox::toggled,&d,changed);
    connect(&table,&QTableWidget::currentCellChanged,&d,changed);
    for(auto *box:{&mode,&pattern,&pivot})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),&d,changed);
    for(auto *box:{&vs,&fs,&firstPass})connect(box,QOverload<int>::of(&QSpinBox::valueChanged),&d,changed);
    for(auto *box:{&offset,&extra})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&d,changed);
    connect(&preview,&QPushButton::clicked,&d,[&]{
        if(reviewed.contains(cell())&&QMessageBox::question(&d,"Check scrap",
           "This position was previewed earlier. Is the position unused or the scrap replaced?",
           QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        auto p=candidate(cell());
        auto result=trialPath(p,cell());
        if(!result.isError()){reviewed.insert(cell());refresh();}
        showJob(result,true,{},85,QString("trial-%1.plt").arg(cell()+1),85,false,&p,false,key(),false,passesFor(cell()));
    });
    auto log=[&](QString suffix){
        history->clear();history->addItems(calibrationLog(base.name+"   /   "+key()+"   /   "+verdict.currentText()+"   /   "+notes.text().trimmed()+suffix));
    };
    connect(&record,&QPushButton::clicked,&d,[&]{
        if(!verdict.currentIndex()&&notes.text().trimmed().isEmpty())return warn("Choose an inspection result or enter notes.");
        log({});tabs.setCurrentIndex(1);
    });
    connect(&snapshot,&QPushButton::clicked,&d,[&]{
        auto label=name.text().trimmed();
        if(label.isEmpty()||presets.keys().contains(label,Qt::CaseInsensitive))
            return warn("Enter a unique preset name for this cutter.");
        if(presets.size()>=100)return warn("Delete a machine preset before adding another.");
        auto p=candidate(cell());
        QJsonObject values{{"offset",p.offset},{"overcut",p.overcut},{"speed",p.speed},
                           {"force",p.force},{"scaleX",p.scaleX},{"scaleY",p.scaleY},
                           {"pivotStep",p.pivotStep},{"passes",passesFor(cell())},{"pattern",pattern.currentText()},{"fine",fine.isChecked()},{"inspection",verdict.currentText()}};
        auto next=presets;next.insert(label,values);
        if(!persist(next))return;
        list.setCurrentRow(presets.keys().indexOf(label));log("   /   Machine preset "+label);
        tabs.setCurrentWidget(saved);
    });
    connect(&savePreset,&QPushButton::clicked,&d,[&]{
        auto label=name.text().trimmed();
        auto error=saveTrialMaterial(label,candidate(cell()),passesFor(cell()),fine.isChecked());
        if(!error.isEmpty())return warn(error);
        log("   /   Saved as "+label);displayProfile();d.accept();
    });
    connect(&tabs,&QTabWidget::currentChanged,&d,[&](int index){preview.setVisible(!index);});
    connect(&travel,&QPushButton::clicked,&d,[&]{d.done(2);});
    connect(&close,&QPushButton::clicked,&d,&QDialog::reject);
    refresh();
    int action=d.exec();
    if(action==2)calibrate();
}
