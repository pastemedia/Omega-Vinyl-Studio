{
    auto base=window.jobProfile();base.speed=15;base.force=24;
    auto low=window.couponProfile(base,true,0,2,3,.05,.1);
    auto high=window.couponProfile(base,true,8,2,3,.05,.1);
    if(low.speed!=11||low.force!=18||high.speed!=15||high.force!=24)return 830;
    base.offset=2;base.overcut=5;
    auto corner=window.couponProfile(base,false,8,2,3,.05,.1);
    if(!qFuzzyCompare(corner.offset,2.)||!qFuzzyCompare(corner.overcut,5.))return 831;
    bool gridChecked=false;
    auto oldMaterial=window.materialSettings;
    window.materialSettings.speed=15;window.materialSettings.force=24;
    QTimer::singleShot(60,&window,[&]{
        auto *dialog=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!dialog)return;
        auto *table=dialog->findChild<QTableWidget*>("couponGrid");
        if(!table){dialog->reject();return;}
        auto *mode=dialog->findChild<QComboBox*>("trialMode");
        auto *step=dialog->findChild<QSpinBox*>("speedStep");
        auto *preview=dialog->findChild<QPushButton*>("previewTrial");
        mode->setCurrentIndex(1);
        step->setValue(9);
        bool blocked=!preview->isEnabled();
        step->setValue(2);
        auto *notes=dialog->findChild<QLineEdit*>("trialNotes");
        notes->textEdited("Clean corners");
        table->setCurrentCell(2,0);
        bool clean=notes->text().isEmpty();
        table->setCurrentCell(1,1);
        gridChecked=blocked&&clean&&notes->text()=="Clean corners"&&preview->isEnabled()&&table->item(2,0)->text().contains("VS 11");
        mode->setCurrentIndex(0);
        table->setCurrentCell(2,0);
        gridChecked=gridChecked&&!table->item(2,0)->icon().isNull();
        if(app.arguments().contains("--capture"))dialog->grab().save("calibration68.png");
        auto *pattern=dialog->findChild<QComboBox*>("trialPattern");
        auto *fine=dialog->findChild<QCheckBox*>("trialFine");
        auto *inspection=dialog->findChild<QComboBox*>("trialInspection");
        auto *save=dialog->findChild<QPushButton*>("saveTrial");
        auto *snapshot=dialog->findChild<QPushButton*>("snapshotTrial");
        pattern->setCurrentIndex(4);fine->setChecked(true);
        inspection->setCurrentIndex(2);
        gridChecked=gridChecked&&!save->isEnabled()&&!snapshot->isEnabled();
        table->setCurrentCell(2,1);inspection->setCurrentIndex(3);
        table->setCurrentCell(2,0);
        gridChecked=gridChecked&&inspection->currentIndex()==2;
        fine->setChecked(false);
        gridChecked=gridChecked&&inspection->currentIndex()==0;
        fine->setChecked(true);
        gridChecked=gridChecked&&inspection->currentIndex()==2;
        inspection->setCurrentIndex(1);
        notes->setText("Liner intact");
        gridChecked=gridChecked&&save->isEnabled()&&snapshot->isEnabled()&&preview->isEnabled()
            &&!table->item(2,0)->icon().isNull()&&table->item(2,1)->text().contains("Hooked");
        if(app.arguments().contains("--capture"))dialog->grab().save("blade76.png");
        if(!gridChecked){dialog->reject();return;}
        dialog->findChild<QLineEdit*>("trialMaterial")->setText("Trial vinyl");
        dialog->findChild<QPushButton*>("snapshotTrial")->click();
        dialog->findChild<QTabWidget*>()->setCurrentIndex(0);
        dialog->findChild<QPushButton*>("saveTrial")->click();
    });
    window.calibrationLab();
    if(!gridChecked||window.materialName!="Trial vinyl"||qAbs(window.jobProfile().offset-.25)>.001||
       window.defaultPasses!=1||!window.calibrationLog().value(0).contains("Liner intact"))return 832;
    savedMaterials.sync();
    if(!window.materialFine()||!window.calibrationLog().first().contains("Clean cut")||
       !window.calibrationLog().first().contains("5 mm"))return 906;
    if(savedMaterials.value("Trial vinyl/force").toInt()!=24||savedMaterials.value("Gloss vinyl/offset").toDouble()!=.3)return 833;
    {
        auto profile=window.jobProfile();
        auto options=profile.options();options["fine"]=true;
        auto sample=window.js.globalObject().property("testPattern").call({85,85,window.js.toScriptValue(options),7,4});
        if(sample.isError())return 851;
        cutting::Plan route(sample,85);
        auto encoded=route.header;
        for(int index:route.order)encoded+=route.paths[index].code.repeated(8);
        if(route.order.size()!=3||route.output(8)!=encoded||!route.output(9).isEmpty())return 852;
    }
    bool checkedPasses=false;
    QTimer::singleShot(60,&window,[&]{
        auto *dialog=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!dialog)return;
        auto *table=dialog->findChild<QTableWidget*>("couponGrid");
        auto *start=dialog->findChild<QSpinBox*>("firstPass");
        auto *save=dialog->findChild<QPushButton*>("saveTrial");
        auto *rating=dialog->findChild<QComboBox*>("trialInspection");
        dialog->findChild<QComboBox*>("trialMode")->setCurrentIndex(2);
        dialog->findChild<QComboBox*>("trialPattern")->setCurrentIndex(5);
        dialog->findChild<QCheckBox*>("trialFine")->setChecked(true);
        if(save->isEnabled()||!start->isEnabled()){dialog->reject();return;}
        rating->setCurrentIndex(1);
        start->setValue(6);
        if(!table->item(0,2)->text().contains("Passes 8")||rating->currentIndex()!=0){dialog->reject();return;}
        start->setValue(1);
        if(!save->isEnabled()||rating->currentIndex()!=1){dialog->reject();return;}
        dialog->findChild<QLineEdit*>("trialMaterial")->setText("Precision vinyl");
        if(app.arguments().contains("--capture"))dialog->grab().save("precision82.png");
        QTimer::singleShot(60,dialog,[&]{
            auto *sim=qobject_cast<QDialog*>(app.activeModalWidget());
            if(!sim||sim==dialog)return;
            for(auto *label:sim->findChildren<QLabel*>())
                if(label->text().contains("6 knife lifts"))checkedPasses=true;
            if(auto *inspect=sim->findChild<QCheckBox*>("inspectPath"))inspect->click();
            if(app.arguments().contains("--capture"))sim->grab().save("corner82.png");
            sim->reject();
        });
        dialog->findChild<QPushButton*>("previewTrial")->click();
        if(!checkedPasses){dialog->reject();return;}
        save->click();
    });
    window.calibrationLab();
    if(!checkedPasses||window.defaultPasses!=2||window.materialName!="Precision vinyl"||
        window.jobProfile().force!=23||!window.materialFine()||window.sheetCut().isError())return 850;
    {
        auto p=window.profiles.current();p.pivotStep=5;
        if(cutter::Profile::fromJson(p.json()).pivotStep!=5||!p.summary().contains("5°"))return 1007;
        auto invalid=p.json();invalid["pivotStep"]=4;
        if(cutter::Profile::fromJson(invalid).valid())return 1008;
        auto priorMaterial=window.materialName;
        auto priorSettings=window.materialSettings;
        int priorPasses=window.defaultPasses;
        bool guided=false;
        QTimer::singleShot(60,&window,[&]{
            auto *d=qobject_cast<QDialog*>(app.activeModalWidget());
            if(!d)return;
            auto *rating=d->findChild<QComboBox*>("bladeRating");
            auto *box=d->findChild<QDoubleSpinBox*>();
            auto *apply=d->findChild<QPushButton*>("saveOffset");
            auto *next=d->findChild<QPushButton*>("nextOffset");
            box->setValue(.25);rating->setCurrentIndex(2);
            if(app.arguments().contains("--capture")){app.processEvents();d->grab().save("blade88.png");}
            next->click();
            guided=qAbs(box->value()-.30)<.001&&!rating->currentIndex()&&!apply->isEnabled();
            rating->setCurrentIndex(3);next->click();
            guided=guided&&qAbs(box->value()-.25)<.001;
            rating->setCurrentIndex(1);guided=guided&&apply->isEnabled();
            rating->setCurrentIndex(4);guided=guided&&!next->isEnabled()&&!apply->isEnabled();
            auto *extra=d->findChild<QDoubleSpinBox*>("trialOvercut");
            auto *save=d->findChild<QPushButton*>("saveBladeMaterial");
            auto *step=d->findChild<QComboBox*>("bladePivot");
            rating->setCurrentIndex(6);guided=guided&&!next->isEnabled();
            rating->setCurrentIndex(5);next->click();
            guided=guided&&extra->value()==.05&&box->value()==.25&&!rating->currentIndex();
            d->findChild<QComboBox*>("bladePattern")->setCurrentIndex(4);
            d->findChild<QCheckBox*>("bladeFine")->setChecked(true);
            d->findChild<QLineEdit*>("bladeMaterial")->setText("Teal precision");
            step->setCurrentIndex(step->findData(10));
            rating->setCurrentIndex(1);step->setCurrentIndex(step->findData(5));
            guided=guided&&!save->isEnabled()&&!rating->currentIndex()&&
                d->findChild<QLabel*>("bladeSummary")->text().contains("3 shifted starts");
            rating->setCurrentIndex(1);
            if(app.arguments().contains("--capture")){app.processEvents();d->grab().save("blade94.png");}
            if(save->isEnabled()){save->click();return;}
            d->reject();
        });
        window.bladeCalibration();
        if(!guided||window.materialName!="Teal precision"||window.jobProfile().pivotStep!=5||
           window.jobProfile().overcut!=.05||!window.materialFine()||window.defaultPasses!=1)return 1009;
        if(!window.selectStock("")||!window.selectStock("Teal precision")||window.jobProfile().pivotStep!=5||
           window.jobProfile().overcut!=.05||!window.materialFine()||window.defaultPasses!=1)return 1049;
        if(window.saveTrialMaterial("TEAL PRECISION",priorSettings,1,false).isEmpty())return 1048;
        window.materialName=priorMaterial;window.materialSettings=priorSettings;window.defaultPasses=priorPasses;
        window.displayProfile();
        window.materialSettings.force=0;window.materialSettings.speed=0;
        bool checked=false;
        QTimer::singleShot(60,&window,[&]{
            auto *d=qobject_cast<QDialog*>(app.activeModalWidget());
            if(!d)return;
            auto *table=d->findChild<QTableWidget*>("couponGrid");
            auto *save=d->findChild<QPushButton*>("saveTrial");
            auto *rating=d->findChild<QComboBox*>("trialInspection");
            auto *pivot=d->findChild<QComboBox*>("trialPivot");
            d->findChild<QComboBox*>("trialMode")->setCurrentIndex(3);
            d->findChild<QComboBox*>("trialPattern")->setCurrentIndex(6);
            pivot->setCurrentIndex(pivot->findData(5));
            table->setCurrentCell(2,0);rating->setCurrentIndex(2);
            table->setCurrentCell(1,2);rating->setCurrentIndex(3);
            table->setCurrentCell(1,1);
            if(save->isEnabled()||!d->findChild<QPushButton*>("previewTrial")->isEnabled()||
               !table->item(0,0)->text().contains("Passes 3")||table->item(1,1)->icon().isNull()){d->reject();return;}
            rating->setCurrentIndex(1);
            pivot->setCurrentIndex(0);
            if(save->isEnabled()||rating->currentIndex()){d->reject();return;}
            pivot->setCurrentIndex(pivot->findData(5));
            d->findChild<QLineEdit*>("trialMaterial")->setText("Thick vinyl test");
            checked=save->isEnabled()&&rating->currentIndex()==1&&
                d->findChild<QLabel*>("trialWorkload")->text().contains("4 knife lifts")&&
                !d->findChild<QSpinBox*>("speedStep")->isVisible();
            if(app.arguments().contains("--capture")){app.processEvents();d->grab().save("vinyl88.png");}
            if(checked)save->click();else d->reject();
        });
        window.calibrationLab();
        if(!checked||window.materialName!="Thick vinyl test"||!window.selectStock("")||
           !window.selectStock("Thick vinyl test")||window.jobProfile().pivotStep!=5||
           window.defaultPasses!=2||window.jobProfile().force||window.sheetCut().isError())return 1010;
    }
    if(!window.selectStock("Trial vinyl"))return 853;
    bool restored=false;
    auto originalMachine=window.profiles;
    auto corrupted=originalMachine.current();
    if(window.readCalibration(QJsonObject{{"speed",42}},corrupted)||corrupted.speed!=originalMachine.current().speed)return 840;
    auto changedMachine=corrupted;changedMachine.port="COM999";
    if(window.machineLogKey(changedMachine)==window.machineLogKey(corrupted))return 841;
    QTimer::singleShot(60,&window,[&]{
        auto *dialog=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!dialog)return;
        auto *list=dialog->findChild<QListWidget*>("machinePresets");
        if(!list||list->count()!=1){dialog->reject();return;}
        dialog->findChild<QTabWidget*>()->setCurrentIndex(2);
        if(app.arguments().contains("--capture"))dialog->grab().save("presets68.png");
        auto *apply=dialog->findChild<QPushButton*>("applyCalibration");
        if(!apply->isEnabled()){dialog->reject();return;}
        QTimer::singleShot(20,&window,[&]{
            if(auto *box=qobject_cast<QMessageBox*>(app.activeModalWidget()))box->button(QMessageBox::Yes)->click();
        });
        apply->click();restored=true;
    });
    window.calibrationLab();
    if(!restored||!window.materialName.isEmpty()||window.profiles.current().force!=24||
       qAbs(window.profiles.current().offset-.25)>.001||window.profiles.current().port!=originalMachine.current().port)return 842;
    window.profiles=originalMachine;window.profiles.save(window.profileFile);
    window.materialName="Gloss vinyl";window.materialSettings=oldMaterial;
    auto before=window.profiles;
    QTimer::singleShot(60,&window,[&]{
        auto *wizard=qobject_cast<QWizard*>(app.activeModalWidget());
        if(!wizard)return;
        wizard->currentPage()->findChild<QComboBox*>()->setCurrentIndex(2);
        wizard->next();
        for(auto *box:wizard->currentPage()->findChildren<QDoubleSpinBox*>())
            if(box->maximum()>400)box->setValue(495);
        wizard->accept();
    });
    window.calibrate();
    if(qAbs(window.profiles.current().scaleY-500./495)>.00001||!window.calibrationLog().value(0).contains("495"))return 834;
    auto scale=window.profiles.current().scaleY;
    QTimer::singleShot(60,&window,[&]{
        auto *wizard=qobject_cast<QWizard*>(app.activeModalWidget());
        if(!wizard)return;
        wizard->currentPage()->findChild<QComboBox*>()->setCurrentIndex(4);
        wizard->next();
        wizard->findChild<QCheckBox*>("driftMeasured")->setChecked(true);
        wizard->findChild<QDoubleSpinBox*>("sideDrift")->setValue(-3);
        wizard->findChild<QCheckBox*>("recordOnly")->setChecked(true);
        wizard->accept();
    });
    window.calibrate();
    if(window.profiles.current().scaleY!=scale||!window.calibrationLog().value(0).contains("-1.50 mm per metre"))return 843;
    window.profiles=before;window.profiles.save(window.profileFile);window.displayProfile();
}
