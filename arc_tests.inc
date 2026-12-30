{
    cutter::Profiles fleet;
    cutter::GuidedSetup wizard(js,fleet,nullptr,"ARC Sign");
    wizard.show();app.processEvents();
    if(app.arguments().contains("--capture"))wizard.grab().save("arc-setup104.png");
    if(wizard.language.currentIndex()!=0||wizard.units.currentData().toInt()!=0||wizard.baud.isEnabled()||
       wizard.width.value()!=0||wizard.validateCurrentPage())return 1801;
    wizard.language.setCurrentIndex(1);wizard.units.setCurrentIndex(wizard.units.findData(40));
    if(wizard.validateCurrentPage())return 1802;
    wizard.width.setValue(1100);
    wizard.serial.setChecked(true);if(wizard.validateCurrentPage())return 1803;
    wizard.serial.setChecked(false);
    wizard.next();app.processEvents();
    if(wizard.currentId()!=1||!wizard.check.passed||wizard.configure.isChecked()||wizard.validateCurrentPage())return 1804;
    wizard.confirm.click();
    if(!wizard.validateCurrentPage())return 1805;
    auto profile=wizard.draft;wizard.reject();
    fleet.list<<profile;fleet.active=1;
    auto file=scratch.filePath("arc104.json");
    if(!fleet.save(file)||!fleet.load(file)||!fleet.current().isArc()||!fleet.current().serialPending||
       profile.driver.resolution!=40||profile.scaleX!=1||profile.scaleY!=1)return 1806;
    QSerialPort device;
    if(!cutter::openPort(device,"fake",profile).contains("inactive")||device.isOpen())return 1807;
    cutter::ConnectionWizard connection(profile,nullptr);
    connection.port.clear();connection.port.addItem("COM77");
    if(connection.validateCurrentPage())return 1808;
    connection.baud.setCurrentText("19200");connection.flow.setCurrentIndex(0);
    if(!connection.validateCurrentPage()||connection.draft.serialPending)return 1809;
    QNetworkAddressEntry local;local.setIp(QHostAddress("192.168.1.2"));local.setPrefixLength(24);
    if(!arc::networkReport(QHostAddress("192.168.1.20"),{local}).contains("match")||
       !arc::networkReport(QHostAddress("192.168.2.20"),{local}).startsWith("No matching")||
       !arc::networkReport(local.ip(),{local}).contains("conflict"))return 1810;
    arc::Station offline(fleet.list.first(),nullptr);
    if(offline.test.isEnabled()||offline.address.text()!="192.168.1.20"||offline.port.value()!=0)return 1811;
    profile.name="ARC Sign X1200TF "+QUuid::createUuid().toString(QUuid::WithoutBraces);
    arc::Station panel(profile,nullptr);
    panel.show();app.processEvents();
    if(app.arguments().contains("--capture")){
        offline.show();app.processEvents();offline.grab().save("arc104.png");offline.reject();
    }
    QTcpServer server;
    if(!server.listen(QHostAddress::LocalHost,0))return 1812;
    panel.address.setText("127.0.0.1");panel.port.setValue(server.serverPort());panel.test.click();
    if(!panel.save.isEnabled()||(!server.hasPendingConnections()&&!server.waitForNewConnection(1000)))return 1813;
    auto *peer=server.nextPendingConnection();
    if(peer->bytesAvailable()||peer->waitForReadyRead(100))return 1814;
    panel.port.setValue(0);if(panel.test.isEnabled()||panel.save.isEnabled())return 1815;
    plotout::Selector dest(nullptr,spool::destinationKey(profile),profile.language(),{},true);
    dest.mode.setCurrentIndex(plotout::Tcp);
    if(dest.port.value()!=0||dest.test.isEnabled()||dest.address.text()!="192.168.1.20")return 1816;
    panel.reject();
    spool::Job job{"Offline",wizard.check.payloads.first(),profile,100,100,1};
    try{
        for(bool dmpl:{false,true}){
            job.profile.dmpl=dmpl;
            auto name=udisk::writeFile(scratch.path(),"JOB001",job);
            QFile f(name);
            if(!name.endsWith(dmpl?".DMPL":".PLT")||!f.open(QIODevice::ReadOnly)||
               f.readAll()!=job.profile.wire(job.data))return 1817;
            f.close();
            for(auto bad:{"JOB001","../job","CON","LONGER123","a.b"}){
                try{udisk::writeFile(scratch.path(),bad,job);return 1818;}catch(const QString &){}
            }
        }
        job.data="IN;PA;PU0,0;PD99999,0;PU;";
        try{udisk::writeFile(scratch.path(),"BAD",job);return 1819;}catch(const QString &){}
    }catch(const QString &e){qWarning()<<e;return 1820;}
    if(udisk::nextFreeName(scratch.path(),false)!="JOB002"||
       udisk::nextFreeName(scratch.path(),true)!="JOB002"||
       udisk::validateName("JOB001",scratch.path(),false).isEmpty()||
       !udisk::validateName("JOB002",scratch.path(),false).isEmpty())return 1821;
    if(cutter::matchPort(fleet.current(),{}).state!="Serial inactive"||
       !cutter::settingConflicts(fleet,1,{}).isEmpty())return 1822;
    {
        cutter::Editor editor(fleet,nullptr);
        if(editor.port.isEnabled()||editor.baud.isEnabled()||editor.flow.isEnabled()||editor.serialNotice.isHidden())return 1823;
        editor.capture();
        if(!editor.draft.current().serialPending||!editor.draft.current().valid())return 1824;
        editor.copy.click();
        const QString firstCopy=editor.draft.current().name;
        editor.profiles.setCurrentIndex(1);
        editor.copy.click();
        if(editor.draft.current().name==firstCopy||!editor.draft.current().valid())return 1825;
    }
    {
        QTemporaryDir uiScratch;
        if(!uiScratch.isValid())return 1826;
        Studio window;
        window.recovery=uiScratch.filePath("arc-recovery.cutproj");
        auto menus=window.menuBar()->actions();
        if(menus.isEmpty()||menus.first()->text()!="&Studio"||menus.last()->text()!="&Help")return 1826;
        QStringList cuttingSubs,helpItems;
        for(auto *a:menus){
            if(a->text()=="&Cutting"&&a->menu())
                for(auto *item:a->menu()->actions())if(item->menu())cuttingSubs<<item->text();
            if(a->text()=="&Help"&&a->menu())
                for(auto *item:a->menu()->actions())if(!item->isSeparator())helpItems<<item->text();
        }
        if(!cuttingSubs.contains("Advanced production")||!cuttingSubs.contains("Cutter setup && drivers")||
           !cuttingSubs.contains("Calibration && diagnostics")||!helpItems.contains("Release notes")||
           !window.commands.contains("Plotter Control Centre...")||!window.commands.contains("Guided cutter setup...")||
           !window.commands.contains("Plotter Control Panel..."))return 1833;
        cutter::DriverReview qual(nullptr);
        QSettings emptyRec(uiScratch.filePath("qual.ini"),QSettings::IniFormat);
        qual.run(js,fleet,1,120,90,emptyRec,Studio::testRecordKey);
        if(!qual.reportText().contains("HARDWARE QUALIFICATION CHECKLIST")||!qual.reportText().contains("Environment"))return 1834;
        window.newDocument();
        QPainterPath rect;rect.addRect(10,10,40,20);
        window.place(rect,"ClipRect");
        auto savedPath=uiScratch.filePath("inplace.cutproj");
        if(!window.saveDocument(savedPath))return 1827;
        window.place(rect,"SecondRect");
        if(!window.saveCurrent()||window.documents[window.activeTab].saved!=window.history[window.cursor])return 1828;
        window.copySelection();
        window.newDocument();
        if(!window.items().isEmpty())return 1829;
        window.pasteSelection();
        if(window.items().size()!=1||window.items().first()->data(0).toString()!="SecondRect")return 1830;
        const QPointF basePos=window.items().first()->pos();
        window.cutSelection();
        if(!window.items().isEmpty())return 1831;
        window.pasteSelection();
        if(window.items().size()!=1||window.items().first()->pos()!=basePos+QPointF(5,5))return 1832;
        window.pasteSelection();
        if(window.items().size()!=2||window.items(true).size()!=1||
           window.items(true).first()->pos()!=basePos+QPointF(10,10))return 1835;
        window.documents[window.activeTab].saved=window.history[window.cursor];
        window.closeTab(window.activeTab);
        window.documents[window.activeTab].saved=window.history[window.cursor];
        window.closeTab(window.activeTab);
    }
}
