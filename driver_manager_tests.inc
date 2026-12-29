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
            list->setCurrentRow(0);
            passed=passed&&!preview->isEnabled()&&data->toPlainText().contains("ECN");
        }
        d->reject();
    });
    window.driverManager();window.profiles=original;
    if(!passed)return 879;
}
