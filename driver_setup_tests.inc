{
    cutter::UsbSnapshot first,attached;
    first.ports.insert("COM1",{"","Onboard"});
    attached=first;
    attached.ports.insert("COM7",{"0403:6001:unit","USB serial"});
    attached.devices.insert("instance1","Bridge");
    if(attached.changes(first).size()!=2||first.changes(attached).size()!=2)return 1701;
    cutter::UsbFinder finder(nullptr,true);
    finder.timer.stop();finder.baseline=first;finder.refresh(attached);
    if(finder.choose.isEnabled()||finder.ports.currentIndex()!=-1)return 1702;
    finder.ports.setCurrentText("COM7");finder.refresh(attached);
    if(!finder.choose.isEnabled()||finder.ports.currentText()!="COM7")return 1703;
    auto replaced=attached;replaced.ports["COM7"].identity="0403:6001:other";
    finder.refresh(replaced);
    if(finder.choose.isEnabled()||replaced.changes(attached).size()!=1)return 1704;
    finder.ports.setCurrentText("COM7");finder.refresh(first);
    if(finder.choose.isEnabled())return 1705;

    finder.refresh(attached);finder.ports.setCurrentText("COM7");finder.refresh(attached,true);
    if(finder.choose.isEnabled()||finder.ports.currentIndex()!=-1||!finder.inventory.toPlainText().startsWith("No changes"))return 1712;
    auto failed=attached;failed.error="Scan failed";finder.refresh(failed,true);finder.refresh(attached);
    if(!finder.inventory.toPlainText().contains("Set a new baseline"))return 1713;
    cutter::ConnectionWizard ports(cutter::Profile{},nullptr);
    ports.refreshPorts(attached.ports);ports.port.setCurrentText("COM7");ports.bindAdapter.setChecked(true);
    ports.refreshPorts(attached.ports);
    if(!ports.bindAdapter.isChecked()||ports.port.currentText()!="COM7")return 1714;
    ports.refreshPorts(replaced.ports);
    if(ports.port.currentIndex()!=-1||ports.validateCurrentPage())return 1715;
    ports.port.setCurrentText("COM7");ports.bindAdapter.setChecked(true);
    auto ambiguous=replaced.ports;ambiguous["COM8"]=ambiguous.value("COM7");
    ports.refreshPorts(ambiguous);
    if(ports.port.currentIndex()!=-1||ports.validateCurrentPage())return 1716;

    cutter::Profiles fleet;
    for(QString brand:{"Bravo","MyCut"}){
        cutter::GuidedSetup setup(js,fleet,nullptr,brand);
        setup.show();app.processEvents();
        if(setup.maker.currentText()!=brand||!setup.model.currentText().contains(brand=="Bravo"?"BX":"MC")||
           setup.source.isEnabled()||setup.language.currentIndex()||setup.units.currentIndex()||
           setup.baud.currentIndex()!=-1||setup.flow.currentIndex()!=-1||setup.width.value()!=0)return 1706;
        // Synthetic values exercise independent persistence, never manufacturer defaults.
        setup.language.setCurrentIndex(1);setup.units.setCurrentIndex(setup.units.findData(40));
        setup.baud.setCurrentText(brand=="Bravo"?"19200":"38400");setup.flow.setCurrentIndex(1);
        if(setup.validateCurrentPage())return 1707;
        setup.width.setValue(1219.21);if(setup.validateCurrentPage())return 1708;
        setup.width.setValue(brand=="Bravo"?1190:1200);setup.next();app.processEvents();
        if(setup.currentId()!=1||!setup.check.passed||setup.draft.allowTap||setup.draft.force||
           setup.draft.speed||!setup.draft.adapter.isEmpty()||!setup.draft.port.isEmpty())return 1709;
        setup.confirm.click();if(!setup.validateCurrentPage())return 1710;
        auto json=setup.draft.json();json.remove("maxWidth");
        if(cutter::Profile::fromJson(json).valid())return 1717;
        json["maxWidth"]=1219.21;json["maker"]=brand.toLower();
        if(cutter::Profile::fromJson(json).valid())return 1718;
        json["maxWidth"]=1219.2;
        if(!cutter::Profile::fromJson(json).valid())return 1719;
        fleet.list<<setup.draft;setup.reject();
    }
    auto local=fleet;local.active=1;
    auto &original=local.list[1];original.port="COM7";original.station="Test";original.adapter="Bridge";original.allowTap=true;
    cutter::Editor editor(local,nullptr);editor.copy.click();
    const auto duplicate=editor.draft.current();
    if(!duplicate.adapter.isEmpty()||!duplicate.port.isEmpty()||!duplicate.station.isEmpty()||duplicate.allowTap||
       duplicate.driver.maxWidth!=1190||editor.draft.list[1].adapter!="Bridge"||!editor.draft.list[1].allowTap)return 1720;
    QTemporaryDir temp;
    cutter::Profiles loaded;
    auto path=temp.filePath("fleet.json");
    if(!temp.isValid()||!fleet.save(path)||!loaded.load(path)||loaded.list.size()!=3||
       loaded.list[1].baud!=19200||loaded.list[2].baud!=38400||loaded.list[1].driver.maxWidth!=1190||
       loaded.list[2].driver.maxWidth!=1200||loaded.list[1].name==loaded.list[2].name)return 1711;
}
{
    if(cutter::writeSize("PU;PA;",0,32,0,false)!=6||cutter::writeSize("PU;PA;",0,32,20,false)!=3||
       cutter::writeSize("U1,2 D3,4 ",0,32,20,true)!=5||cutter::writeSize("PU12345;",0,4,20,false)!=4)return 1056;
    if(!cutter::bridgeHint(0x0403,0x6010).contains("multi-interface")||
       !cutter::machineCatalog().value("Liyu").contains("SC631-A"))return 1057;
    cutter::SerialInventory adapters{{"COM3",{"A",""}},{"COM4",{"A",""}},{"COM5",{"B",""}}};
    if(!cutter::DriverBench::inventorySummary(adapters).contains("Duplicate")||
       !cutter::DriverBench::inventorySummary(adapters).contains("1 unique"))return 1060;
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
    if(setup.currentId()!=1||!setup.check.passed||setup.validateCurrentPage()||setup.check.payloads.size()!=10||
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
    cutter::ConnectionWizard temporary(cutter::portableProfile(p),nullptr,{},true);
    if(temporary.baud.isEnabled()||temporary.flow.isEnabled()||temporary.timeout.isEnabled()||
       !temporary.bindAdapter.isHidden()||temporary.passed)return 1058;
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
    for(int i=0;i<clone.check.routes.size();++i){
        clone.check.tests.setCurrentCell(i,0);
        auto bytes=clone.check.sample.toPlainText();
        if(!bytes.startsWith("IN;PA;PU;PU-")||bytes.contains("PD")||!bytes.endsWith("PU0,0;PU;"))return 986;
    }
    app.processEvents();
    auto &grid85=clone.check.tests;
    if(!grid85.viewport()->rect().intersects(grid85.visualItemRect(grid85.item(grid85.rowCount()-1,0))))return 990;
    if(app.arguments().contains("--capture"))clone.grab().save("checks85.png");
    clone.back();clone.language.setCurrentIndex(2);clone.next();
    if(!clone.check.passed||clone.check.stream.currentIndex()!=0)return 987;
    for(const auto &route:clone.check.routes)
        if(!route.startsWith(" ;:ECN A L0 U-")||route.contains(" D")||!route.endsWith("U0,0 "))return 988;
    clone.reject();
}

{
    cutter::Profiles collection;
    collection.list.clear();
    auto add=[&](QString name,QString model,QString port,QString serial){
        cutter::Profile p;p.name=name;p.maker="Liyu";p.model=model;p.port=port;
        p.adapter=serial.isEmpty()?QString():"0403:6001:"+serial;
        collection.list<<p;
    };
    add("Vinyl bench","SC631","COM3","A");
    add("Roll station","SC801","COM6","B");
    add("Lettering","SC631","COM8","C");
    add("Sticker bench","SC631","COM9","D");
    add("Pen plotter","SC631","COM11","");
    collection.list[2].baud=19200;collection.list[2].flow=1;collection.list[2].timeout=22;
    collection.list[3].dmpl=true;
    cutter::SerialInventory ports;
    for(auto pair:QList<QPair<QString,QString>>{{"COM12","A"},{"COM6","B"},{"COM8","X"},{"COM9","D"},{"COM10","D"},{"COM11",""}}){
        ports[pair.first]={pair.second.isEmpty()?QString():"0403:6001:"+pair.second,
            "Simulated USB serial bridge    /    "+pair.first+"\nVID 0403    PID 6001    /    S/N "+pair.second};
    }
    cutter::Connectivity centre(collection,nullptr);
    centre.timer.stop();centre.refresh(ports);
    if(centre.table.item(0,3)->text()!="COM12"||centre.table.item(1,4)->text()!="Matched"||
       centre.table.item(2,4)->text()!="Wrong adapter"||centre.table.item(3,4)->text()!="Ambiguous"||
       centre.table.item(4,4)->text()!="Unbound"||centre.fleet.current().port!="COM3")return 1025;
    centre.show();app.processEvents();
    if(app.arguments().contains("--capture"))centre.grab().save("connections91.png");
    auto p=collection.current();
    cutter::ConnectionWizard wizard(p,nullptr,collection.list);
    wizard.show();app.processEvents();
    if(wizard.templates.count()!=3)return 1026;
    wizard.templates.setCurrentIndex(1);wizard.templates.activated(1);
    wizard.port.clear();wizard.port.addItem("COM12",ports["COM12"].description);
    wizard.port.setItemData(0,p.adapter,Qt::UserRole+1);wizard.selectPort(p.port);
    if(wizard.baud.currentText()!="19200"||wizard.flow.currentIndex()!=1||wizard.timeout.value()!=22||
       !wizard.guidance.text().contains("RTS/CTS")||!wizard.validateCurrentPage()||wizard.draft.port!="COM12"||
       wizard.draft.adapter!=p.adapter||wizard.draft.name!=p.name||!wizard.stillPresent(ports))return 1027;
    if(app.arguments().contains("--capture")){app.processEvents();wizard.grab().save("wizard91.png");}
    ports["COM13"]=ports.value("COM12");
    if(wizard.stillPresent(ports)||!cutter::matchPort(p,ports).blocked)return 1028;
    ports.remove("COM13");ports.remove("COM12");centre.refresh(ports);
    if(wizard.stillPresent(ports)||centre.table.item(0,4)->text()!="Missing"||
        centre.detected.currentIndex()!=-1||centre.description.text().contains("COM12"))return 1029;
    cutter::ConnectionWizard unbound(collection.list.last(),nullptr);
    unbound.port.clear();unbound.port.addItem("COM11",ports["COM11"].description);
    if(!unbound.validateCurrentPage()||!unbound.stillPresent(ports))return 1030;
    ports["COM11"].description="Replacement USB serial bridge";
    if(unbound.stillPresent(ports))return 1031;
    wizard.reject();centre.reject();
}
