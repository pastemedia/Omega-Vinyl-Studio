{
    cutter::Editor editor(presets,nullptr);
    editor.resolution.setCurrentIndex(editor.resolution.findData(100));
    editor.block.setValue(64);editor.reverseX.setChecked(true);editor.swapAxes.setChecked(true);
    editor.allowTap.setChecked(true);editor.capture();
    auto file=scratch.filePath("test-driver.json");
    cutter::Profiles restored;
    if(!editor.draft.save(file)||!restored.load(file))return 631;
    auto profile=restored.current();
    if(!profile.allowTap)return 827;
    editor.delay.setValue(1);
    if(editor.allowTap.isChecked()||editor.allowTap.isEnabled())return 828;
    editor.delay.setValue(0);
    auto driver=profile.driver;
    if(driver.resolution!=100||driver.block!=64||!driver.reverseX||!driver.swapAxes||driver.reverseY)return 632;
    auto legacy=profile.json();
    for(auto field:{"resolution","block","swapAxes","reverseX","reverseY"})legacy.remove(field);
    auto old=cutter::Profile::fromJson(legacy);
    if(!old.valid()||old.driver.block!=256||old.driver.resolution!=40||old.driver.reverseX)return 633;
    legacy["resolution"]=0;
    if(cutter::Profile::fromJson(legacy).valid())return 634;
    QByteArray raw="IN;PA;VS12;PU400,200;PD800,1200;PU;";
    auto mapped=driver.encode(raw,100,100);
    if(mapped!="IN;PA;VS12;PU500,-1000;PD3000,-2000;PU;"||old.driver.encode(raw,100,100)!=raw)return 635;
    cutter::Jog jog(100,100,driver);
    if(!jog.stage({1000,500})||jog.command()!="PU;PA;PU500,-1000;PU;")return 636;
    spool::Job job{"Driver",mapped,profile,100,100,1};
    try{
        if(job.inspect().boundingRect()!=QRectF(10,70,10,25))return 637;
        spool::Queue db(scratch.filePath("mapped.sqlite"));
        int id=db.add(job);
        if(db.read(id).data!=mapped)return 638;
        old.port="COM1";
        try{db.start(id,old);return 639;}catch(const QString &){}
    }catch(const QString &){return 640;}
    driver.resolution=10;
    if(!driver.encode("IN;PA;PU0,0;PD1,1;PU;",100,100).isEmpty())return 641;
    if(!driver.encode("IN;PA;PU0,0;PD43,40;PU;",1.075,2).isEmpty())return 643;
    auto bad=profile.json();bad["block"]=2048;
    if(cutter::Profile::fromJson(bad).valid())return 644;
    for(bool sx:{false,true})for(bool sy:{false,true})for(bool swap:{false,true}){
        cutter::Driver d{20,256,swap,sx,sy};
        auto pt=d.axes({30,40});
        if(d.sheet(pt.x(),pt.y())!=QPointF(1.5,2))return 642;
    }
    editor.findChild<QTabWidget*>()->setCurrentIndex(1);
    if(app.arguments().contains("--capture"))editor.grab().save("driver49.png");
}
{
    cutter::Profile p;
    p.driver.maxWidth=20;
    auto data=QByteArray("IN;PA;PU400,200;PD800,200;PU;");
    if(p.driver.encode(data,100,100)!=data||!p.driver.encode("IN;PA;PU801,200;PU;",100,100).isEmpty())return 930;
    for(bool swap:{false,true})for(bool reverse:{false,true}){
        p.driver.swapAxes=swap;p.driver.reverseX=reverse;
        auto mapped=p.driver.encode(data,100,100);
        if(mapped.isEmpty())return 931;
        cutter::Jog jog(100,100,p.driver);
        if(!jog.stage({800,400})||jog.stage({801,400}))return 932;
        auto narrower=p;narrower.driver.maxWidth=19.99;
        if(!narrower.driver.encode(data,100,100).isEmpty())return 933;
        spool::Job job{"Limit",mapped,narrower,100,100,1};
        try{job.inspect();return 934;}catch(const QString &){}
    }
    auto file=scratch.filePath("limit72.json");cutter::Profiles library;
    if(!cutter::exportDriver(p,file)||!cutter::importDriver(library,file)||library.current().driver.maxWidth!=20)return 935;
    auto invalid=p.json();invalid["maxWidth"]=-1;
    if(cutter::Profile::fromJson(invalid).valid())return 936;
    invalid.remove("maxWidth");
    if(cutter::Profile::fromJson(invalid).driver.maxWidth!=0)return 937;
    cutter::Editor editor(library,nullptr);editor.capture();
    if(editor.draft.current().driver.maxWidth!=20)return 938;
}
{
    QByteArray valid="IN;PA;PU0,0;PD40,40;PU;";
    QByteArray stationary=valid+"PU50,50;PD50,50;PU;";
    for(int resolution:{10,40,100}){
        cutter::Driver d;
        d.resolution=resolution;
        for(const auto &cmd:QList<QByteArray>{stationary,"IN;PA;PU0,0;PD401,40;PU;","IN;PA;PU0,0;PD40,401;PU;",
            "IN;PA;PD40,40;PU;","IN;PA;VS101;PU0,0;PU;","IN;PA;FS-2;PU0,0;PU;","IN;PA;PU0,0;PD40,40;",
            "IN;PA;PU0,0;PD40,40;PU1,1;PU;","IN;PA;PU0,0;FS12;PD40,40;PU;","IN;PA;PU0,0;PD40,40;SP2;PU;"})
            if(!d.encode(cmd,10,10).isEmpty())return 1470;
        if(d.encode("IN;PA;PU;PU400,400;PU0,0;PU;",10,10).isEmpty()||
           d.encode("IN;PA;VS5;FS40;PU0,0;PD0,0;PD20,20;PD0,0;PU;",10,10).isEmpty())return 1471;
    }
    cutter::Profiles fleet;
    spool::Job job{"Preflight",valid,fleet.current(),10,10,1};
    spool::Queue q(scratch.filePath("preflight.sqlite"));
    int damaged=q.add(job),good=q.add(job);
    q.query("UPDATE transfers SET plot=? WHERE id=?",{stationary,damaged});
    try{q.start(damaged,job.profile,"Simulated output");return 1472;}catch(const QString &){}
    spool::Manager panel(q,fleet,nullptr);
    panel.refresh(damaged);
    if(panel.send.isEnabled()||panel.copy.isEnabled()||!panel.cancel.isEnabled()||
       !panel.note.text().contains("Stationary cut"))return 1473;
    panel.cancel.click();panel.refresh(good);
    if(panel.selected!=good||!panel.send.isEnabled()||q.read(good).data!=valid)return 1474;
}
