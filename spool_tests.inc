{
    using namespace spool;
    const auto file=scratch.filePath("transfers.sqlite");
    cutter::Profiles routes;
    auto &p=routes.list[0];p.port="COM3";p.name="Studio 01";
    auto other=p;other.port="COM5";other.name="Studio 02";
    auto different=other;different.offset=.5;
    Job job{"Window graphics","IN;PA;PU400,400;PD3200,400;PD3200,2200;PD400,2200;PD400,400;PU;PU800,800;PD1500,1650;PD1850,1150;PD2250,1780;PD2850,800;PD800,800;PU;",p,90,65,1};
    routes.list<<other<<different;
    int pending=0;
    {
        Queue db(file);
        auto invalid=job;invalid.data+="SP1;PU;";
        try{db.add(invalid);return 226;}catch(const QString &){}
        invalid=job;invalid.width=50;
        try{db.add(invalid);return 227;}catch(const QString &){}
        int one=db.add(job);
        try{db.start(one,different);return 228;}catch(const QString &){}
        db.start(one,other);db.finish(one,Sent);
        if(db.read(one).profile.port!="COM5")return 229;
        try{db.start(one,other);return 230;}catch(const QString &){}
        auto second=job;second.title="Door numbers";
        auto two=db.add(second);db.start(two,other);db.finish(two,Failed,"Serial error. Inspect the cut before retrying.");
        second.title="Frosted panels";pending=db.add(second);db.start(pending,job.profile);
    }
    {
        Queue db(file);
        if(db.one("SELECT state FROM transfers WHERE id=?",{pending}).value(0).toInt()!=Interrupted)return 231;
        int key=db.add(job);
        auto next=job;next.title="Shop sign";db.add(next);
        Manager manager(db,routes,nullptr);
        manager.show();app.processEvents();
        if(!manager.send.isEnabled()||manager.route.count()!=2||manager.selected!=key)return 232;
        if(app.arguments().contains("--capture"))manager.grab().save("cutting-manager.png");
        manager.table.selectRow(1);
        manager.first.click();
        if(manager.table.currentRow()!=0||manager.selected!=key+1)return 235;
        manager.cancel.click();manager.filter.setCurrentIndex(2);
        if(manager.table.rowCount()!=2||manager.send.isEnabled()||!manager.copy.isEnabled())return 233;
        manager.copy.click();
        if(manager.selected<=pending||db.read(manager.selected).data!=job.data||!manager.send.isEnabled())return 234;
        db.finish(manager.selected,Failed,"No serial ports found.");
        if(db.one("SELECT state FROM transfers WHERE id=?",{manager.selected}).value(0).toInt()!=Failed)return 236;
        try{db.finish(key,Sent);return 237;}catch(const QString &){}
        auto prepared=js.globalObject().property("testPattern").call({110,90,js.toScriptValue(job.profile.options())});
        job.data=cutting::Plan(prepared,90).output(2);job.width=110;job.height=90;job.passes=2;
        if(job.data.isEmpty()||db.read(db.add(job)).data!=job.data)return 238;
    }
    {
        Queue db(file);
        try{db.plan(1,other,0);return 890;}catch(const QString &){}
        try{db.plan(4,different,0);return 891;}catch(const QString &){}
        db.plan(4,other,Queue::clockNow()+3600);
        db.recordUsage(1,1,"Matte",610,100);
        db.recordUsage(1,1,"Matte",610,200);
        db.recordUsage(2,2,"=sample, blue",610,50);
        try{db.recordUsage(pending,1,"Gloss",300,900);return 892;}catch(const QString &){}
        try{db.recordUsage(4,1,"Gloss",300,900);return 893;}catch(const QString &){}
    }
    {
        Queue db(file);
        try{db.start(4,other);return 894;}catch(const QString &){}
        Daily report(db,QDate::currentDate(),other.name);
        if(report.rows.size()!=2||report.completed!=1||qAbs(report.area-.1525)>.00001||
           qAbs(report.scrap-.0305)>.00001||report.feed!=250||!report.csv().contains("'=sample, blue"))return 895;
        Manager manager(db,routes,nullptr);
        manager.show();manager.refresh(4);app.processEvents();
        if(manager.send.isEnabled()||!manager.schedule.isEnabled()||manager.selected!=4)return 896;
        if(manager.send.text()!="On hold"||!report.csv().contains("0.152500"))return 902;
        if(app.arguments().contains("--capture"))manager.grab().save("production58.png");
        bool verifiedReport=false;
        QTimer::singleShot(80,&manager,[&]{
            if(auto *page=qobject_cast<QDialog*>(app.activeModalWidget())){
                auto *rows=page->findChild<QTableWidget*>();
                verifiedReport=rows&&rows->rowCount()==5;
                if(app.arguments().contains("--capture"))page->grab().save("daily58.png");
                page->reject();
            }
        });
        manager.report.click();
        if(!verifiedReport)return 903;
        manager.machine.setCurrentIndex(manager.machine.findData(other.name));
        manager.filter.setCurrentIndex(4);
        if(manager.table.rowCount()!=1||manager.selected!=4)return 897;
        db.plan(4,other,Queue::clockNow()-10);manager.refresh();
        if(manager.table.rowCount()!=0)return 898;
        manager.filter.setCurrentIndex(1);
        if(manager.selected!=4||!manager.send.isEnabled())return 899;
        db.start(4,other);db.finish(4,Cancelled);
        manager.filter.setCurrentIndex(2);
        if(manager.table.rowCount()!=1||manager.selected!=4)return 900;
        db.recordUsage(4,3,{},0,0);manager.refresh();
        if(manager.table.rowCount()!=0)return 901;
    }
}
{
    spool::Queue db(scratch.filePath("raw71.sqlite"));
    cutter::Profile p;
    spool::Job job{"Network sample","IN;PA;PU400,400;PD800,800;PU;",p,30,30,1};
    int id=db.add(job);
    try{db.start(id,p);return 917;}catch(const QString &){}
    db.start(id,p,"TCP 127.0.0.1:9100");
    if(!db.read(id).profile.port.isEmpty())return 918;
    db.finish(id,spool::Sent,"TCP test");
}
