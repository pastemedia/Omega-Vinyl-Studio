QAction *lines=nullptr;
QString materialName;
cutter::Profile materialSettings;
int defaultPasses=1;

cutter::Profile jobProfile() const{
    auto p=profiles.current();
    if(!materialName.isEmpty()){
        if(!p.dmpl){p.speed=materialSettings.speed;p.force=materialSettings.force;}
        p.pivotStep=materialSettings.pivotStep;p.offset=materialSettings.offset;p.overcut=materialSettings.overcut;
        p.station=p.name;p.name+=" / "+materialName;
    }
    return p;
}

bool materialFine() const{
    if(materialName.isEmpty())return false;
    QSettings store(QFileInfo(recovery).absolutePath()+"/materials.ini",QSettings::IniFormat);
    return store.value(materialName+"/fine",false).toBool();
}
void materials(){
    QSettings store(QFileInfo(recovery).absolutePath()+"/materials.ini",QSettings::IniFormat);
    QDialog dialog(this);dialog.setWindowTitle("Material presets");
    QFormLayout form(&dialog);
    QComboBox names;names.setEditable(true);names.addItems(store.childGroups());
    names.setCurrentText(materialName);
    form.addRow("Material name",&names);
    QComboBox starter;starter.setObjectName("materialStarter");
    starter.addItems({"Choose starting settings...","Adhesive vinyl","Heat transfer film","Stencil film","Cardstock","Small lettering"});
    form.addRow("Start from",&starter);
    QLabel tips;tips.setWordWrap(true);tips.setMaximumWidth(390);form.addRow(&tips);
    QSpinBox speed,force,passes;
    for(auto *box:{&speed,&force}){box->setRange(0,100);box->setSpecialValueText("Device default");}
    passes.setRange(1,8);
    QDoubleSpinBox offset,overcut;
    offset.setMaximum(2);overcut.setMaximum(5);
    for(auto *box:{&offset,&overcut}){box->setSuffix(" mm");box->setSingleStep(.05);}
    form.addRow("VS speed",&speed);form.addRow("FS pressure",&force);
    form.addRow("Blade offset",&offset);form.addRow("Overcut",&overcut);
    QComboBox pivot;cutter::pivotChoices(pivot);form.addRow("Corner step",&pivot);
    form.addRow("Passes per path",&passes);
    QCheckBox fine("Fine detail for vinyl cutting");
    fine.setObjectName("materialFine");form.addRow(&fine);
    auto load=[&](QString name){
        auto p=jobProfile();
        auto key=name+"/";
        speed.setValue(store.value(key+"speed",p.speed).toInt());
        force.setValue(store.value(key+"force",p.force).toInt());
        offset.setValue(store.value(key+"offset",p.offset).toDouble());
        overcut.setValue(store.value(key+"overcut",p.overcut).toDouble());
        pivot.setCurrentIndex(qMax(0,pivot.findData(store.value(key+"pivotStep",0).toInt())));
        passes.setValue(store.value(key+"passes",defaultPasses).toInt());
        fine.setChecked(store.value(key+"fine",false).toBool());
    };
    connect(&starter,QOverload<int>::of(&QComboBox::activated),&dialog,[&](int i){
        if(!i)return;
        auto p=profiles.current();
        names.setCurrentText(starter.currentText());
        speed.setValue(0);force.setValue(0);offset.setValue(p.offset);overcut.setValue(0);
        pivot.setCurrentIndex(pivot.findData(i==5?5:p.pivotStep));
        passes.setValue(i==4?2:1);fine.setChecked(i==5);
        const QStringList notes={"","Kiss cut the face film. Check that the liner stays intact.",
            "Check the carrier side and mirror setting before cutting.",
            "Test small bridges and corners before weeding.",
            "Two passes. Use a cutting mat and test on scrap first.",
            "Use a calibrated offset. Test a small letter and weed its inner openings."};
        tips.setText(notes.at(i)+" Speed and force use device defaults. Save under a new name to keep earlier settings.");
    });
    if(!materialName.isEmpty())load(materialName);
    else{
        auto p=profiles.current();
        speed.setValue(p.speed);force.setValue(p.force);
        pivot.setCurrentIndex(pivot.findData(p.pivotStep));
        offset.setValue(p.offset);overcut.setValue(p.overcut);passes.setValue(1);
    }
    connect(&names,QOverload<int>::of(&QComboBox::activated),&dialog,[&](int){starter.setCurrentIndex(0);tips.clear();load(names.currentText());});
    form.addRow(new QLabel("Check VS and FS support on your cutter before enabling them."));
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto *apply=buttons.addButton("Save and apply",QDialogButtonBox::AcceptRole);
    apply->setObjectName("applyMaterial");
    auto *reset=buttons.addButton("Use cutter defaults",QDialogButtonBox::ResetRole);
    form.addRow(&buttons);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(reset,&QPushButton::clicked,&dialog,[&]{materialName.clear();defaultPasses=1;dialog.accept();});
    connect(apply,&QPushButton::clicked,&dialog,[&]{
        auto name=names.currentText().trimmed();
        if(name.isEmpty()||name.size()>48||name.contains('/')||name.contains('\\')||name=="."||name=="..")
            return warn("Enter a material name up to 48 characters without slashes.");
        auto key=name+"/";
        store.setValue(key+"speed",speed.value());store.setValue(key+"force",force.value());
        store.setValue(key+"offset",offset.value());store.setValue(key+"overcut",overcut.value());
        store.setValue(key+"pivotStep",pivot.currentData());
        store.setValue(key+"fine",fine.isChecked());store.setValue(key+"passes",passes.value());store.sync();
        if(store.status()!=QSettings::NoError)return warn("Could not save this preset.");
        materialSettings.speed=speed.value();materialSettings.force=force.value();
        materialSettings.pivotStep=pivot.currentData().toInt();
        materialSettings.offset=offset.value();materialSettings.overcut=overcut.value();
        materialName=name;defaultPasses=passes.value();dialog.accept();
    });
    if(dialog.exec()==QDialog::Accepted)displayProfile();
}

#include "calibration.inc"
void calibrate(){
    QWizard wizard(this);
    wizard.setWindowTitle("Calibrate cutter travel");
    auto *start=new QWizardPage;start->setTitle("Plot a pen reference");
    auto *layout=new QVBoxLayout(start);
    auto p=profiles.current();
    auto *note=new QLabel(p.summary()+"\n\nLoad scrap 120 mm wide with 20 mm extra feed. Fit a pen. The reference bypasses calibration, material presets and knife compensation. Set safe device defaults first.");
    note->setWordWrap(true);layout->addWidget(note);
    QComboBox span;
    for(int mm:{100,250,500,1000,2000,5000})span.addItem(QString("100 × %1 mm reference").arg(mm),mm);
    layout->addWidget(&span);
    auto *guide=new QLabel("For long runs, check the gap between the left rail and the vinyl edge at each 250 mm mark. Subtract the starting gap from the final gap. Check roller alignment if the gap changes.");
    guide->setWordWrap(true);layout->addWidget(guide);
    auto *plot=new QPushButton("Preview pen reference...");layout->addWidget(plot);
    connect(plot,&QPushButton::clicked,&wizard,[&]{
        int h=span.currentData().toInt()+20;
        if(widthMM.value()<120||heightMM.value()<h)return warn(QString("Set media to at least 120 × %1 mm.").arg(h));
        auto result=js.globalObject().property("travelReference").call({h-20});
        showJob(result,true,"Travel reference",h,"calibration.plt",120,true,nullptr,true);
    });
    wizard.addPage(start);
    auto *measure=new QWizardPage;measure->setTitle("Measure the pen lines centre to centre");
    auto *form=new QFormLayout(measure);
    QDoubleSpinBox horizontal,vertical;
    for(auto *box:{&horizontal,&vertical}){
        box->setRange(91,111);box->setSuffix(" mm");box->setValue(100);
    }
    form->addRow("Measured width",&horizontal);form->addRow("Measured height",&vertical);
    QDoubleSpinBox drift;drift.setRange(-500,500);drift.setSuffix(" mm");drift.setObjectName("sideDrift");
    QCheckBox measured("I measured the change in edge gap");
    measured.setObjectName("driftMeasured");
    form->addRow(&measured);form->addRow("End gap minus start gap",&drift);
    drift.setEnabled(false);
    QCheckBox logOnly("Record measurements only, keep current scale");
    logOnly.setObjectName("recordOnly");
    form->addRow(&logOnly);
    QLineEdit tracking;tracking.setMaxLength(120);tracking.setPlaceholderText("Side drift or return gap in mm");
    form->addRow("Tracking notes",&tracking);
    QLabel factors;factors.setObjectName("correction");form->addRow(&factors);
    auto reading=[&]{
        return measured.isChecked()?QString("Edge drift %1 mm   /   %2 mm per metre")
            .arg(drift.value(),0,'f',2).arg(drift.value()*1000/span.currentData().toInt(),0,'f',2):QString("Edge drift unmeasured");
    };
    connect(&span,QOverload<int>::of(&QComboBox::currentIndexChanged),&wizard,[&]{
        int n=span.currentData().toInt();
        vertical.setRange(n*.91,n*1.11);vertical.setValue(n);horizontal.setValue(100);tracking.clear();drift.setValue(0);measured.setChecked(false);
    });
    auto show=[&]{
        drift.setEnabled(measured.isChecked());
        factors.setText(reading()+"\n"+(logOnly.isChecked()?"Finish saves a record only.":
            QString("X × %1     Y × %2\nFinish replaces this cutter's scale. Nominal sizes reset it.\nScale correction cannot remove sideways drift.")
            .arg(100/horizontal.value(),0,'f',5).arg(span.currentData().toInt()/vertical.value(),0,'f',5)));
    };
    connect(&span,QOverload<int>::of(&QComboBox::currentIndexChanged),&wizard,show);
    connect(&drift,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&wizard,show);
    connect(&measured,&QCheckBox::toggled,&wizard,show);
    connect(&logOnly,&QCheckBox::toggled,&wizard,show);
    for(auto *box:{&horizontal,&vertical})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&wizard,show);
    show();wizard.addPage(measure);
    if(wizard.exec()!=QDialog::Accepted)return;
    if(logOnly.isChecked()){
        calibrationLog(p.name+"   /   "+span.currentText()+QString("   /   Measured %1 × %2 mm   /   Scale unchanged   /   ")
            .arg(horizontal.value()).arg(vertical.value())+reading()+"   /   "+tracking.text());
        return;
    }
    auto next=profiles;auto &profile=next.list[next.active];
    profile.scaleX=100/horizontal.value();profile.scaleY=span.currentData().toInt()/vertical.value();
    if(!next.save(profileFile))return warn("Could not save calibration.");
    profiles=next;displayProfile();
    calibrationLog(p.name+"   /   "+span.currentText()+QString("   /   Measured %1 × %2 mm   /   X × %3   Y × %4   /   ")
        .arg(horizontal.value()).arg(vertical.value()).arg(profile.scaleX).arg(profile.scaleY)+reading()+"   /   "+tracking.text());
}
QRectF inspectedBounds(QJSValue result,const cutter::Profile &profile,double width,double height){
    if(result.isError())throw result.toString();
    cutting::Plan route(result,height);
    auto bytes=profile.driver.encode(route.output(defaultPasses),width,height);
    spool::Job job{"Trace preview",bytes,profile,width,height,defaultPasses};
    return job.inspect().boundingRect();
}
void manualPlotter(){
    if(profiles.current().dmpl)return warn("Manual positioning requires HP-GL. Use the cutter panel in DMPL mode.");
    if(profiles.current().serialPending)return warn("Manual positioning requires an active HP-GL serial connection. Configure USB serial in Connection wizard first.");
    auto profile=jobProfile();profile.name=profile.name.left(60);
    double w=widthMM.value(),h=heightMM.value();
    cutter::JogPanel panel(profiles.current(),w,h,this);
    try{
        auto result=sheetCut();
        panel.setBoundary(inspectedBounds(result,profile,w,h),h);
    }catch(const QString &error){panel.setBoundary({},h,error);}
    panel.exec();
}
void cuttingTools(){
    auto *menu=menuBar()->addMenu("&Cutting");
    menu->addAction("Preview and cut...",this,[this]{preview();});
    menu->addAction("Cut && Plot...",this,[this]{cutPlot();},QKeySequence("Ctrl+Alt+X"));
    menu->addSeparator();
    auto *advanced=menu->addMenu("Advanced production");
    advanced->addAction("Plotter Control Centre...",this,[this]{cuttingCentre();},QKeySequence("Ctrl+Alt+C"));
    advanced->addAction("Production workspace...",this,[this]{productionWorkspace();},QKeySequence("Ctrl+Alt+W"));
    advanced->addAction("Print && Cut Registration Studio...",this,[this]{printCut();},QKeySequence("Ctrl+Alt+R"));
    advanced->addAction("Multi-colour production...",this,[this]{multiColour();},QKeySequence("Ctrl+Alt+M"));
    advanced->addAction("Roll production...",this,[this]{rollProduction(jobProfile(),{});});
    advanced->addAction("Weeding Studio...",this,[this]{weedingStudio();});
    auto *setup=menu->addMenu("Cutter setup && drivers");
    setup->addAction("ARC Sign X1200TF...",this,[this]{
        for(;;){
            arc::Station station(profiles.current(),this);
            switch(station.exec()){
                case arc::Station::Create:guidedSetup("ARC Sign");continue;
                case arc::Station::Connect:connectionWizard();continue;
                case arc::Station::Review:driverManager();continue;
                case arc::Station::Preview:preview();return;
                default:return;
            }
        }
    });
    auto *artCutMenu=setup->addMenu("USB and ArtCut setup");
    artCutMenu->addAction("Detect USB devices...",this,[this]{cutter::UsbFinder finder(this,false);finder.exec();});
    artCutMenu->addSeparator();
    const auto families=cutter::artCutModels();
    for(const auto &brand:families.keys())
        artCutMenu->addAction("New "+brand+" "+families.value(brand)+"...",this,[this,brand]{guidedSetup(brand);});
    setup->addAction("Guided cutter setup...",this,[this]{guidedSetup();},QKeySequence("Ctrl+Alt+U"));
    setup->addAction("Plotter Driver Manager...",this,[this]{driverManager();});
    setup->addAction("Plotter Driver Library...",this,[this]{compatibilityCentre();},QKeySequence("Ctrl+Alt+K"));
    setup->addAction("Cutter profiles...",this,[this]{editProfiles();});
    setup->addAction("Cutter connections...",this,[this]{cutterConnections(this);});
    setup->addAction("Connection wizard...",this,[this]{connectionWizard();});
    auto *diagnosticsMenu=menu->addMenu("Calibration && diagnostics");
    diagnosticsMenu->addAction("Plotter Control Panel...",this,[this]{manualPlotter();},QKeySequence("Ctrl+Alt+H"));
    diagnosticsMenu->addAction("Communication terminal...",this,[this]{communicationTerminal();},QKeySequence("Ctrl+Alt+T"));
    diagnosticsMenu->addAction("Plotter diagnostics...",this,[this]{diagnostics();});
    diagnosticsMenu->addSeparator();
    diagnosticsMenu->addAction("Machine Calibration Studio...",this,[this]{calibrationLab();},QKeySequence("Ctrl+Alt+F"));
    diagnosticsMenu->addAction("Blade offset calibration...",this,[this]{bladeCalibration();});
    diagnosticsMenu->addAction("Calibrate cutter...",this,[this]{calibrate();});
    menu->addSeparator();
    menu->addAction("Material presets...",this,[this]{materials();});
    lines=menu->addAction("Automatic weed lines inside 3 mm boxes");
    lines->setCheckable(true);
    connect(lines,&QAction::toggled,this,[this](bool enabled){
        if(enabled&&!weed.isChecked()){weed.setChecked(true);commit();}
    });
    connect(&weed,&QCheckBox::toggled,this,[this](bool on){if(!on)lines->setChecked(false);});
}
