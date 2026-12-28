QAction *lines=nullptr;
QString materialName;
cutter::Profile materialSettings;
int defaultPasses=1;

cutter::Profile jobProfile() const{
    auto p=profiles.current();
    if(!materialName.isEmpty()){
        if(!p.dmpl){p.speed=materialSettings.speed;p.force=materialSettings.force;}
        p.offset=materialSettings.offset;p.overcut=materialSettings.overcut;
        p.name+=" / "+materialName;
    }
    return p;
}

void materials(){
    QSettings store(QFileInfo(recovery).absolutePath()+"/materials.ini",QSettings::IniFormat);
    QDialog dialog(this);dialog.setWindowTitle("Material presets");
    QFormLayout form(&dialog);
    QComboBox names;names.setEditable(true);names.addItems(store.childGroups());
    names.setCurrentText(materialName);
    form.addRow("Material name",&names);
    QComboBox starter;starter.setObjectName("materialStarter");
    starter.addItems({"Choose starting settings...","Adhesive vinyl","Heat transfer film","Stencil film","Cardstock"});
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
    form.addRow("Passes per path",&passes);
    auto load=[&](QString name){
        auto p=jobProfile();
        auto key=name+"/";
        speed.setValue(store.value(key+"speed",p.speed).toInt());
        force.setValue(store.value(key+"force",p.force).toInt());
        offset.setValue(store.value(key+"offset",p.offset).toDouble());
        overcut.setValue(store.value(key+"overcut",p.overcut).toDouble());
        passes.setValue(store.value(key+"passes",defaultPasses).toInt());
    };
    connect(&starter,QOverload<int>::of(&QComboBox::activated),&dialog,[&](int i){
        if(!i)return;
        auto p=profiles.current();
        names.setCurrentText(starter.currentText());
        speed.setValue(0);force.setValue(0);offset.setValue(p.offset);overcut.setValue(0);
        passes.setValue(i==4?2:1);
        const QStringList notes={"","Kiss cut the face film. Check that the liner stays intact.",
            "Check the carrier side and mirror setting before cutting.",
            "Test small bridges and corners before weeding.",
            "Two passes. Use a cutting mat and test on scrap first."};
        tips.setText(notes.at(i)+" Speed and force use device defaults. Save under a new name to keep earlier settings.");
    });
    if(!materialName.isEmpty())load(materialName);
    else{
        auto p=profiles.current();
        speed.setValue(p.speed);force.setValue(p.force);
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
        store.setValue(key+"passes",passes.value());store.sync();
        if(store.status()!=QSettings::NoError)return warn("Could not save this preset.");
        materialSettings.speed=speed.value();materialSettings.force=force.value();
        materialSettings.offset=offset.value();materialSettings.overcut=overcut.value();
        materialName=name;defaultPasses=passes.value();dialog.accept();
    });
    if(dialog.exec()==QDialog::Accepted)displayProfile();
}

void calibrate(){
    QWizard wizard(this);
    wizard.setWindowTitle("Calibrate cutter travel");
    auto *start=new QWizardPage;start->setTitle("Plot a reference square");
    auto *layout=new QVBoxLayout(start);
    auto p=profiles.current();
    auto *note=new QLabel(p.summary()+"\n\nLoad at least 120 × 120 mm of scrap. Fit a pen. The reference bypasses calibration, material presets and knife compensation. Set safe device defaults first.");
    note->setWordWrap(true);layout->addWidget(note);
    auto *plot=new QPushButton("Preview 100 mm reference...");layout->addWidget(plot);
    connect(plot,&QPushButton::clicked,&wizard,[&]{
        if(widthMM.value()<120||heightMM.value()<120)return warn("Set the media to at least 120 × 120 mm.");
        auto result=js.evaluate("prepare([[[10,10],[110,10],[110,110],[10,110],[10,10]]],120,120,1,0,false,false,40)");
        showJob(result,true,"",120,"calibration.plt",120,true);
    });
    wizard.addPage(start);
    auto *measure=new QWizardPage;measure->setTitle("Measure the pen lines centre to centre");
    auto *form=new QFormLayout(measure);
    QDoubleSpinBox horizontal,vertical;
    for(auto *box:{&horizontal,&vertical}){
        box->setRange(91,111);box->setSuffix(" mm");box->setValue(100);
    }
    form->addRow("Measured width",&horizontal);form->addRow("Measured height",&vertical);
    QLabel factors;form->addRow(&factors);
    auto show=[&]{
        factors.setText(QString("X × %1     Y × %2\nFinish replaces this cutter's calibration.\nEnter 100 for both to reset to factory scale.")
            .arg(100/horizontal.value(),0,'f',5).arg(100/vertical.value(),0,'f',5));
    };
    for(auto *box:{&horizontal,&vertical})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&wizard,show);
    show();wizard.addPage(measure);
    if(wizard.exec()!=QDialog::Accepted)return;
    auto next=profiles;auto &profile=next.list[next.active];
    profile.scaleX=100/horizontal.value();profile.scaleY=100/vertical.value();
    if(!next.save(profileFile))return warn("Could not save calibration.");
    profiles=next;displayProfile();
}
void manualPlotter(){
    if(profiles.current().dmpl)return warn("Manual positioning requires HP-GL. Use the cutter panel in DMPL mode.");
    cutter::JogPanel panel(profiles.current(),widthMM.value(),heightMM.value(),this);
    panel.exec();
}
void cuttingTools(){
    auto *menu=menuBar()->addMenu("&Cutting");
    menu->addAction("Cutting Console...",this,[this]{cuttingCentre();},QKeySequence("Ctrl+Alt+C"));
    menu->addAction("Roll production...",this,[this]{rollProduction(jobProfile(),{});});
    menu->addAction("Manual plotter control...",this,[this]{manualPlotter();});
    menu->addAction("Multi-colour production...",this,[this]{multiColour();},QKeySequence("Ctrl+Alt+M"));
    menu->addAction("Plotter diagnostics...",this,[this]{diagnostics();});
    menu->addAction("Cutter profiles...",this,[this]{editProfiles();});
    menu->addAction("Connection wizard...",this,[this]{connectionWizard();});
    menu->addAction("Blade offset calibration...",this,[this]{bladeCalibration();});
    menu->addAction("Preview and cut...",this,[this]{preview();});
    menu->addAction("Material presets...",this,[this]{materials();});
    menu->addAction("Calibrate cutter...",this,[this]{calibrate();});
    lines=menu->addAction("Automatic weed lines inside 3 mm boxes");
    lines->setCheckable(true);
    connect(lines,&QAction::toggled,this,[this](bool enabled){
        if(enabled&&!weed.isChecked()){weed.setChecked(true);commit();}
    });
    connect(&weed,&QCheckBox::toggled,this,[this](bool on){if(!on)lines->setChecked(false);});
}
