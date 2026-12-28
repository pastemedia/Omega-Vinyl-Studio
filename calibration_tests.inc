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
        if(app.arguments().contains("--capture"))dialog->grab().save("calibration55.png");
        dialog->findChild<QLineEdit*>("trialNotes")->setText("Liner intact");
        dialog->findChild<QLineEdit*>("trialMaterial")->setText("Trial vinyl");
        dialog->findChild<QPushButton*>("saveTrial")->click();
    });
    window.calibrationLab();
    if(!gridChecked||window.materialName!="Trial vinyl"||qAbs(window.jobProfile().offset-.25)>.001||
       window.defaultPasses!=1||!window.calibrationLog().value(0).contains("Liner intact"))return 832;
    savedMaterials.sync();
    if(savedMaterials.value("Trial vinyl/force").toInt()!=24||savedMaterials.value("Gloss vinyl/offset").toDouble()!=.3)return 833;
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
    window.profiles=before;window.profiles.save(window.profileFile);window.displayProfile();
}
