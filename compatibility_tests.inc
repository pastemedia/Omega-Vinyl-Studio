{
    Studio station;station.recovery=scratch.filePath("compat/document");QDir().mkpath(QFileInfo(station.recovery).absolutePath());
    station.profileFile=scratch.filePath("compat/drivers.json");station.profiles=cutter::Profiles{};
    station.calibrationLog("Measured 100 mm");
    if(station.calibrationLog({},true).size()!=1)return 727;
    if(!cutter::dmpl2("IN;PA;PU1,2;PD2,3;PU;PD4,5;PU;").isEmpty()||
       !cutter::dmpl2("IN;PA;PU1,2;PD2,3;PU3,4;PU;").isEmpty())return 728;
    bool checked=false;
    QTimer::singleShot(100,&station,[&]{
        auto *d=qobject_cast<QDialog*>(app.activeModalWidget());if(!d)return;
        auto combo=[&](QString id){return d->findChild<QComboBox*>("compat"+id);};
        auto *create=d->findChild<QPushButton*>("compatCreate");
        auto *confirm=d->findChild<QCheckBox*>("compatConfirm");
        auto *sample=d->findChild<QLabel*>("compatSample");
        auto *models=d->findChild<QListWidget*>("libraryModels");
        auto *filter=d->findChild<QLineEdit*>("librarySearch");
        auto *preset=d->findChild<QComboBox*>("libraryPreset");
        auto *width=d->findChild<QDoubleSpinBox*>("libraryWidth");
        filter->setText("graphtec ce8000 130");
        int matches85=0;for(int i=0;i<models->count();++i)if(!models->item(i)->isHidden())++matches85;
        if(matches85!=1){d->reject();return;}
        filter->setText("redsail rs720");
        int found=0;
        for(int i=0;i<models->count();++i)if(!models->item(i)->isHidden()){models->setCurrentRow(i);++found;}
        preset->setCurrentIndex(2);width->setValue(600);
        bool library=found==1&&combo("Model")->currentText()=="RS720C"&&sample->text().contains("32 B blocks")&&
            sample->text().contains("20 ms")&&!create->isEnabled();
        confirm->setChecked(true);width->setValue(550);
        library=library&&!create->isEnabled()&&!confirm->isChecked();
        filter->clear();models->scrollToItem(models->currentItem(),QAbstractItemView::PositionAtCenter);
        app.processEvents();
        if(app.arguments().contains("--capture"))d->grab().save("library72.png");
        combo("Model")->setEditText("Custom 720");
        library=library&&models->currentRow()==-1&&!confirm->isChecked()&&!width->value();
        combo("Maker")->setCurrentText("Mimaki");
        library=library&&models->currentItem()&&models->currentItem()->text().startsWith("Mimaki");
        library=library&&combo("Language")->currentIndex()==0&&!width->value()&&!preset->currentIndex();
        combo("Maker")->setCurrentText("Graphtec");
        combo("Language")->setCurrentIndex(3);combo("Units")->setCurrentIndex(4);
        combo("Baud")->setCurrentText("9600");combo("Flow")->setCurrentIndex(0);
        checked=library&&!create->isEnabled()&&!confirm->isEnabled()&&sample->text().contains("Unsupported");
        combo("Language")->setCurrentIndex(2);
        checked=checked&&sample->text().contains("U400,200");
        confirm->setChecked(true);combo("Language")->setCurrentIndex(1);
        checked=checked&&!create->isEnabled()&&sample->text().contains("PU400,200;");
        app.processEvents();
        if(app.arguments().contains("--capture"))d->grab().save("compat63.png");
        width->setValue(530.25);confirm->setChecked(true);
        bool reviewed=false;
        QTimer::singleShot(40,d,[&]{
            auto *test=dynamic_cast<cutter::DriverBench*>(app.activeModalWidget());
            if(!test)return;
            test->checks.tests.setCurrentCell(9,0);
            test->swap.click();test->reverseY.click();test->delay.setValue(20);test->block.setValue(32);
            test->timeout.setValue(14);app.processEvents();
            test->ports.setText(cutter::DriverBench::inventorySummary({{"COM4",{"A",""}},{"COM7",{"B",""}}}));
            reviewed=test->checks.passed&&test->checks.tests.currentRow()==9&&
                test->reference.text().contains("X -200, Y 400")&&test->checks.transfer.text().contains("34 writes")&&test->checks.transfer.text().contains("660 ms");
            if(app.arguments().contains("--capture"))test->grab().save("drivers96.png");
            test->apply.isEnabled()?test->apply.click():test->reject();
        });
        d->findChild<QPushButton*>("testDraft")->click();
        checked=checked&&reviewed&&!confirm->isChecked()&&!create->isEnabled()&&sample->text().contains("PU-200,400;");
        confirm->setChecked(true);create->click();
        checked=checked&&!create->isEnabled()&&sample->text().contains("saved and active");d->reject();
    });
    station.compatibilityCentre();
    cutter::Profiles saved;
    if(!checked||!saved.load(station.profileFile)||saved.list.size()!=2||saved.active!=1)return 729;
    auto p=saved.current();
    if(!p.driver.swapAxes||!p.driver.reverseY||p.driver.block!=32||p.delayMs!=20||p.timeout!=14)return 1055;
    if(p.driver.maxWidth!=530.25||p.maker!="Graphtec"||p.dmpl||p.speed||p.force||p.allowTap||!p.port.isEmpty()||
       !station.calibrationLog({},true).isEmpty()||station.calibrationLog().isEmpty())return 730;
}
