    // The target is always absolute sheet steps. The selector changes only the editor.
    QComboBox basis;
    QPushButton setup{"Motion preset..."},lockPanel{"Lock panel   F12"};
    QLabel session;
    int verified=0;
    double verifiedMm=0;
    QPoint basePoint()const{
        return basis.currentIndex()==1?zero:basis.currentIndex()==2?jog.confirmed:QPoint();
    }
    void editTarget(){
        QSignalBlocker bx(x),by(y);
        const double u=profile.driver.resolution;
        auto base=basePoint();
        x.setRange(-base.x()/u,(jog.limit.x()-base.x())/u);
        y.setRange(-base.y()/u,(jog.limit.y()-base.y())/u);
        x.setValue((jog.target.x()-base.x())/u);
        y.setValue((jog.target.y()-base.y())/u);
    }
    double motionMm()const{
        QVector<QPoint> path;
        switch(action.currentIndex()){
        case Trace:path=map.boundary;path<<jog.confirmed;break;
        case Tracking:path={feedEnd(),jog.confirmed};break;
        case Travel:case Checkpoints:path<<jog.target;break;
        default:return 0;
        }
        QPoint from=jog.confirmed;
        double distance=0;
        for(auto pt:path){distance+=QLineF(from,pt).length();from=pt;}
        return distance/profile.driver.resolution;
    }
    void lockMotion(){
        if(busy&&!querying)return; // The modal transfer panel owns F12 while writing.
        resetLink("Panel locked. Use the physical stop for buffered motion.",true);
        basis.setCurrentIndex(0);
    }
    QString presetFile=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/motion.ini";
    QString presetKey()const{
        // Bind saved values to the machine, driver and supported settings.
        auto &p=profile;
        QJsonArray identity{p.name,p.station,p.maker,p.model,p.port,p.adapter,p.dmpl,p.driver.resolution,
                            p.driver.swapAxes,p.driver.reverseX,p.driver.reverseY,p.speed,p.force};
        return QString::fromLatin1(QJsonDocument(identity).toJson(QJsonDocument::Compact).toHex());
    }
    void motionSetup(){
        if(!canStage())return;
        ready.setChecked(false);
        QDialog d(this);d.setWindowTitle("Motion preset");d.setMinimumWidth(470);
        QFormLayout form(&d);
        QLabel title(profile.name+"    /    "+QString::number(profile.driver.resolution)+" units/mm");
        title.setTextFormat(Qt::PlainText);title.setWordWrap(true);
        title.setStyleSheet("background:#18364d;color:white;padding:12px;font-weight:bold");form.addRow(&title);
        QSpinBox increment,vs,fs;
        increment.setObjectName("jogSteps");increment.setRange(1,500*profile.driver.resolution);
        increment.setValue(step.currentData().toInt());
        QDoubleSpinBox rollMm;rollMm.setObjectName("rollDistance");rollMm.setDecimals(3);
        rollMm.setRange(feed.minimum(),feed.maximum());rollMm.setValue(feed.value());rollMm.setSuffix(" mm");
        for(auto *box:{&vs,&fs}){
            int value=box==&vs?profile.speed:profile.force;
            box->setRange(value?1:0,value?100:0);box->setEnabled(value);
            if(!value)box->setSpecialValueText("Disabled in profile");
        }
        vs.setValue(speed.value());fs.setValue(force.value());
        form.addRow("Jog increment in steps",&increment);form.addRow("Feed / reverse",&rollMm);
        form.addRow("Speed   VS",&vs);form.addRow("Force   FS",&fs);
        QLabel actual;actual.setStyleSheet("background:#d8efed;color:#105753;padding:9px;font-weight:bold;");
        form.addRow(&actual);
        auto update=[&]{
            double u=profile.driver.resolution;
            actual.setText(QString("Step   %1 mm     /     Roll   %2 mm").arg(increment.value()/u,0,'f',5)
                           .arg(qRound(rollMm.value()*u)/u,0,'f',5));
        };
        connect(&increment,QOverload<int>::of(&QSpinBox::valueChanged),&d,update);
        connect(&rollMm,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&d,update);
        update();
        QLabel info("Applying clears the target. Speed and force require a separate Speed / force command. Check the units in the machine manual.");
        info.setWordWrap(true);form.addRow(&info);
        QSettings store(presetFile,QSettings::IniFormat);
        auto key=presetKey();
        auto values=store.value(key).toList();
        QPushButton recallValues("Load saved values");
        bool valid=values.size()==4;
        for(int i=0;valid&&i<4;++i){
            bool ok=false;int n=values[i].toInt(&ok);
            auto *box=i==0?&increment:i==2?&vs:&fs;
            valid=ok&&(i==1?(n>=1&&n<=5000*profile.driver.resolution):(n>=box->minimum()&&n<=box->maximum()));
        }
        recallValues.setEnabled(valid);recallValues.setAutoDefault(false);
        connect(&recallValues,&QPushButton::clicked,&d,[&]{
            increment.setValue(values[0].toInt());rollMm.setValue(values[1].toInt()/double(profile.driver.resolution));
            vs.setValue(values[2].toInt());fs.setValue(values[3].toInt());
        });
        QCheckBox save("Save for this machine");form.addRow(&recallValues,&save);
        QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        buttons.button(QDialogButtonBox::Ok)->setText("Apply to panel");
        form.addRow(&buttons);
        connect(&buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
        if(d.exec()!=QDialog::Accepted||!canStage()||key!=presetKey())return;
        int units=increment.value(),rollUnits=qRound(rollMm.value()*profile.driver.resolution);
        if(save.isChecked()){
            store.setValue(key,QVariantList{units,rollUnits,vs.value(),fs.value()});store.sync();
            if(store.status()!=QSettings::NoError){
                QMessageBox::warning(this,"Motion preset","Unable to save settings. Panel unchanged.");return;
            }
        }
        propose(jog.confirmed);
        if(customStep>=0)step.removeItem(customStep);
        customStep=-1;
        int index=step.findData(units);
        if(index<0){
            customStep=index=step.count()-1;
            step.insertItem(index,QString("%1 mm").arg(units/double(profile.driver.resolution),0,'f',5),units);
        }
        step.setCurrentIndex(index);feed.setValue(rollUnits/double(profile.driver.resolution));
        speed.setValue(vs.value());force.setValue(fs.value());
        record("Preset applied   /   "+actual.text()+"   /   No command sent");
        refresh();
    }
    int customStep=-1;
