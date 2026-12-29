{
    cutter::Profiles fleet;
    cutter::GuidedSetup setup(js,fleet,nullptr);
    setup.show();app.processEvents();
    setup.maker.setCurrentText("Liyu");setup.model.setCurrentText("SC631");
    setup.language.setCurrentIndex(3);
    if(setup.validateCurrentPage())return 941;
    setup.language.setCurrentIndex(1);
    if(setup.validateCurrentPage())return 942;
    setup.units.setCurrentIndex(setup.units.findData(40));setup.baud.setCurrentText("9600");
    setup.flow.setCurrentIndex(0);setup.width.setValue(600);setup.slow.setChecked(true);
    setup.next();app.processEvents();
    if(setup.currentId()!=1||!setup.check.passed||setup.validateCurrentPage()||setup.check.payloads.size()!=7||
       setup.draft.driver.block!=32||setup.draft.delayMs!=20||!setup.check.sample.toPlainText().startsWith("IN;PA;"))return 943;
    setup.confirm.click();
    if(!setup.validateCurrentPage()||!setup.button(QWizard::FinishButton)->isEnabled())return 944;
    if(app.arguments().contains("--capture"))setup.grab().save("guided78.png");
    setup.back();setup.language.setCurrentIndex(2);setup.next();app.processEvents();
    if(setup.confirm.isChecked()||!setup.check.passed||!setup.check.payloads.first().contains("ECN"))return 945;
    setup.back();setup.width.setValue(10);setup.next();setup.confirm.click();
    if(setup.check.passed||setup.validateCurrentPage())return 946;
    setup.back();setup.model.setCurrentText("SC801");
    if(setup.units.currentIndex()||setup.language.currentIndex()||setup.flow.currentIndex()!=-1)return 947;
    setup.reject();
    auto p=fleet.current();p.adapter="0403:6001:Unit";p.port="COM17";p.allowTap=true;p.station="Station";
    cutter::Profiles backup;backup.list[0]=p;
    cutter::RestoreProfiles restore(fleet,backup,nullptr);
    if(restore.apply.isEnabled())return 948;
    restore.table.item(0,0)->setCheckState(Qt::Checked);
    const auto added=restore.result.list.last();
    if(restore.result.active!=0||restore.result.list.size()!=2||added.allowTap||!added.port.isEmpty()||
       !added.adapter.isEmpty()||!added.station.isEmpty()||added.name==p.name)return 949;
    restore.replace.click();
    if(restore.result.list.size()!=1||restore.result.current().adapter!=p.adapter||!restore.result.current().allowTap)return 950;
    if(!cutter::bridgeHint(0x1a86,0x7523).contains("CH340")||!cutter::bridgeHint(0,0).isEmpty())return 951;
    cutter::ConnectionWizard connection(p,nullptr);
    connection.port.clear();
    for(auto name:{"COM17","COM18"}){
        connection.port.addItem(name);connection.port.setItemData(connection.port.count()-1,p.adapter,Qt::UserRole+1);
    }
    connection.port.setCurrentIndex(0);connection.updateAdapter();
    if(connection.validateCurrentPage()||!connection.details.text().contains("Duplicate"))return 952;
}
