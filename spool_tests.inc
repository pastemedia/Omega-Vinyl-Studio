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
}
