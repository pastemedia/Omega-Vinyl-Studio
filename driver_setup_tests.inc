{
    cutter::Profiles fleet;
    cutter::GuidedSetup setup(js,fleet,nullptr);
    setup.show();app.processEvents();
    setup.source.setCurrentIndex(1);
    if(setup.maker.currentText()!="Generic"||setup.model.currentText()!="Other serial plotter"||!setup.validateCurrentPage())return 989;
    setup.maker.setCurrentText("Liyu");setup.model.setCurrentText("SC631");
    setup.language.setCurrentIndex(3);
    if(setup.validateCurrentPage())return 941;
    setup.language.setCurrentIndex(1);
    if(setup.validateCurrentPage())return 942;
    setup.units.setCurrentIndex(setup.units.findData(40));setup.baud.setCurrentText("9600");
    setup.flow.setCurrentIndex(0);setup.width.setValue(600);setup.slow.setChecked(true);
    setup.next();app.processEvents();
    if(setup.currentId()!=1||!setup.check.passed||setup.validateCurrentPage()||setup.check.payloads.size()!=8||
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
    connection.selectPort("COM17");
    if(connection.port.currentIndex()!=-1||!connection.details.text().contains("Duplicate"))return 981;
    connection.port.setItemData(0,"other",Qt::UserRole+1);
    connection.selectPort("COM17");
    if(connection.port.currentText()!="COM18"||!connection.bindAdapter.isChecked()||!connection.details.text().contains("moved"))return 982;
    connection.port.setItemData(1,"different",Qt::UserRole+1);
    connection.selectPort("COM17");
    if(connection.port.currentIndex()!=-1||connection.validateCurrentPage())return 983;
    p.name="Shop cutter";p.maker="Graphtec";p.model="CE8000-130";
    p.baud=38400;p.flow=2;p.timeout=18;p.driver={100,64,true,false,true,1200};
    p.speed=10;p.force=20;p.offset=.25;p.scaleX=1.01;
    fleet.list[0]=p;
    cutter::GuidedSetup clone(js,fleet,nullptr);
    clone.show();app.processEvents();
    clone.source.setCurrentIndex(1);
    if(clone.source.currentIndex()!=1||clone.model.currentText()!=p.model||clone.name.text()==p.name)return 984;
    if(app.arguments().contains("--capture"))clone.grab().save("setup85.png");
    clone.next();app.processEvents();
    auto draft=clone.draft;
    if(!clone.check.passed||draft.driver.block!=64||!draft.driver.swapAxes||!draft.driver.reverseY||
        draft.driver.maxWidth!=1200||draft.timeout!=18||draft.flow!=2||draft.baud!=38400||
        draft.scaleX!=1||draft.speed||draft.force||draft.offset||draft.allowTap||!draft.port.isEmpty()||
        !draft.adapter.isEmpty()||!draft.station.isEmpty()||clone.confirm.isChecked())return 985;
    clone.check.stream.setCurrentIndex(1);
    for(int i=0;i<8;++i){
        clone.check.tests.setCurrentCell(i,0);
        auto bytes=clone.check.sample.toPlainText();
        if(!bytes.startsWith("IN;PA;PU;PU-")||bytes.contains("PD")||!bytes.endsWith("PU0,0;PU;"))return 986;
    }
    app.processEvents();
    auto &grid85=clone.check.tests;
    if(!grid85.viewport()->rect().intersects(grid85.visualItemRect(grid85.item(7,0))))return 990;
    if(app.arguments().contains("--capture"))clone.grab().save("checks85.png");
    clone.back();clone.language.setCurrentIndex(2);clone.next();
    if(!clone.check.passed||clone.check.stream.currentIndex()!=0)return 987;
    for(const auto &route:clone.check.routes)
        if(!route.startsWith(" ;:ECN A L0 U-")||route.contains(" D")||!route.endsWith("U0,0 "))return 988;
    clone.reject();
}
