{
    auto original=window.profiles;
    cutter::Profiles fleet;
    cutter::Editor editor(fleet,nullptr);
    editor.maker.setCurrentText("Roland");
    if(editor.models.findText("CAMM-1 GS-24")<0)return 870;
    editor.models.setCurrentIndex(0);editor.name.setText("Vinyl station");editor.capture();
    auto p=editor.draft.current();
    if(p.machine()!="Roland CAMM-1 GS-24"||p.dmpl||p.speed||p.force||p.allowTap)return 871;
    p.port="COM99";p.adapter="1234:ABCD:sample";p.allowTap=true;
    if(cutter::matchesAdapter(p,"")||cutter::matchesAdapter(p,"1234:ABCD:other")||!cutter::matchesAdapter(p,p.adapter))return 872;
    auto invalid=p.json();invalid["adapter"]=false;
    if(cutter::Profile::fromJson(invalid).valid())return 880;
    cutter::ConnectionWizard wizard(p,nullptr);
    wizard.port.clear();wizard.port.addItem("COM99");
    wizard.port.setItemData(0,"1234:ABCD:other",Qt::UserRole+1);wizard.updateAdapter();
    if(!wizard.bindAdapter.isChecked()||wizard.validateCurrentPage())return 881;
    wizard.port.setItemData(0,p.adapter,Qt::UserRole+1);wizard.updateAdapter();
    if(!wizard.validateCurrentPage()||wizard.draft.adapter!=p.adapter)return 882;
    auto file=scratch.filePath("one-driver.json");
    fleet.list[0]=p;
    if(!fleet.save(file)||!fleet.load(file)||fleet.current().adapter!=p.adapter||fleet.current().machine()!=p.machine())return 873;
    if(!cutter::exportDriver(p,file)||!cutter::importDriver(fleet,file))return 874;
    auto copy=fleet.current();
    if(!copy.port.isEmpty()||!copy.adapter.isEmpty()||copy.allowTap||copy.name==p.name||copy.machine()!=p.machine())return 875;
    if(!fleet.save(file)||cutter::importDriver(fleet,file)||fleet.list.size()!=2)return 876;
    cutter::Profiles portable;
    if(!cutter::exportLibrary(fleet,file)||!portable.load(file)||portable.list.size()!=2||
       portable.active!=fleet.active||!portable.list[0].adapter.isEmpty()||!portable.list[0].port.isEmpty()||
       portable.list[0].allowTap||fleet.list[0].port!="COM99"||portable.list[0].machine()!=p.machine())return 1059;
    auto key=window.testRecordKey(copy,0,"PU;");
    if(window.testRecordKey(copy,1,"PU;")==key||window.testRecordKey(copy,0,"PD;")==key)return 877;
    copy.driver.swapAxes=true;
    if(window.testRecordKey(copy,0,"PU;")==key)return 878;
    fleet.list[0].name="Roll cutter";fleet.list[0].dmpl=true;fleet.list[0].allowTap=false;
    fleet.list[0].maker.clear();fleet.list[0].model.clear();
    fleet.list[1].name="Vinyl station";
    window.profiles=fleet;
    bool passed=false;
    QTimer::singleShot(80,&window,[&]{
        auto *d=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!d)return;
        auto *list=d->findChild<QListWidget*>("driverList");
        auto *preview=d->findChild<QPushButton*>("driverTest");
        auto *data=d->findChild<QPlainTextEdit*>();
        if(list&&preview&&data){
            passed=preview->isEnabled()&&data->toPlainText().startsWith("IN;PA;");
            if(app.arguments().contains("--capture"))d->grab().save("drivers57.png");
            auto *setup=d->findChild<QPushButton*>("driverReview");
            bool penPreview=false;
            QTimer::singleShot(55,d,[&]{
                auto *page=dynamic_cast<cutter::DriverReview*>(app.activeModalWidget());
                if(!page)return;
                page->checks.tests.setCurrentCell(2,0);
                QTimer::singleShot(55,page,[&]{
                    auto *trial=qobject_cast<QDialog*>(app.activeModalWidget());
                    if(!trial)return;
                    penPreview=trial->windowTitle().startsWith("Pen plot")&&trial->windowTitle().contains("Stepped corners");
                    trial->reject();
                });
                page->pen.click();page->reject();
            });
            if(setup)setup->click();
            passed=passed&&penPreview;
            list->setCurrentRow(0);
            passed=passed&&!preview->isEnabled()&&data->toPlainText().contains("ECN");
        }
        d->reject();
    });
    window.driverManager();window.profiles=original;
    if(!passed)return 879;
}
{
    cutter::Profiles fleet;
    auto p=fleet.current();
    p.name="Window lettering";p.maker="Graphtec";p.model="FC8600-60";
    p.adapter="0403:6001:Sample";p.port="COM4";p.speed=15;p.force=22;p.offset=.25;p.overcut=.2;
    auto other=p;other.name="Old settings";other.baud=19200;other.flow=2;other.driver.reverseX=true;
    fleet.list={p,other};
    cutter::SerialInventory ports{{p.port,{p.adapter,"FTDI USB serial family"}}};
    auto diff=cutter::settingConflicts(fleet,0,ports);
    if(diff.size()!=1||!diff.first().contains("baud, flow, axes")||
       !cutter::machineCatalog()["Graphtec"].contains(p.model))return 1460;
    auto pen=cutter::penTrial(p);
    if(pen.speed||pen.force||pen.offset||pen.overcut||pen.allowTap||pen.adapter!=p.adapter||
       pen.driver.resolution!=p.driver.resolution||p.speed!=15)return 1461;
    QSettings records(scratch.filePath("review102.ini"),QSettings::IniFormat);
    cutter::DriverReview review(nullptr);
    review.run(js,fleet,0,120,90,records,Studio::testRecordKey);
    if(!review.checks.passed||!review.checks.status.text().contains("120 × 90"))return 1462;
    auto key=Studio::testRecordKey(p,0,review.checks.payloads[0]);
    records.setValue(key,"Operator   /   Passed   /   Sample inspection");
    records.setValue(Studio::testRecordKey(p,1,review.checks.payloads[1]),"Operator   /   Failed   /   Check corners");
    review.run(js,fleet,0,120,90,records,Studio::testRecordKey);
    review.scan(fleet,0,ports);review.show();app.processEvents();
    if(!review.cut.isEnabled()||!review.pen.isEnabled()||!review.conflict.isVisible()||
       review.checks.tests.item(0,5)->text()!="Passed"||!review.reportText().contains("Check corners")||
       !review.reportText().contains("9600    vs    19200")||!review.totals.text().contains("8 unrecorded"))return 1463;
    if(app.arguments().contains("--capture"))review.grab().save("drivers102.png");
    ports.insert("COM5",ports.take("COM4"));review.scan(fleet,0,ports);
    if(review.cut.isEnabled()||review.pen.isEnabled()||!review.connection.text().contains("Port changed"))return 1464;
    ports.insert("COM4",ports.value("COM5"));review.scan(fleet,0,ports);
    if(review.pen.isEnabled()||!review.connection.text().contains("Ambiguous"))return 1465;
    fleet.list[0].driver.reverseY=true;
    review.run(js,fleet,0,120,90,records,Studio::testRecordKey);
    if(review.reportText().contains("Sample inspection"))return 1466;
    review.run(js,fleet,1,120,90,records,Studio::testRecordKey);
    if(review.wizard.isEnabled()||review.pen.isEnabled()||review.log.isEnabled())return 1467;
    review.run(js,fleet,0,10,10,records,Studio::testRecordKey);
    if(review.checks.passed||review.cut.isEnabled()||review.log.isEnabled())return 1468;
    review.reject();
}
