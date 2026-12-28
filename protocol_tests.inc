{
    cutter::Profiles saved;
    cutter::Editor setup(saved,nullptr);
    setup.model.setText("Workshop plotter");
    setup.name.setText("Vinyl station");
    setup.useSpeed.setChecked(true);
    setup.protocol.setCurrentIndex(1);setup.delay.setValue(15);
    setup.capture();
    auto file=scratch.filePath("protocol.json");
    if(!setup.draft.save(file)||!saved.load(file))return 681;
    const auto dm=saved.current();
    if(!dm.dmpl||dm.delayMs!=15||dm.model!="Workshop plotter"||dm.speed||dm.force)return 682;
    auto json=dm.json();json["protocol"]="unknown";
    if(cutter::Profile::fromJson(json).valid())return 683;
    json=dm.json();json.remove("protocol");json.remove("delayMs");json.remove("model");
    auto hp=cutter::Profile::fromJson(json);
    if(!hp.valid()||hp.dmpl||hp.delayMs||hp.options()==dm.options())return 684;
    const QByteArray data="IN;PA;PU40,80;PD120,160;PU;PU200,240;PD280,320;PU;";
    const QByteArray wire=" ;:ECN A L0 U40,80 D120,160 U120,160 U200,240 D280,320 U280,320 ";
    if(hp.wire(data)!=data||dm.wire(data)!=wire||dm.outputName("cut.plt")!="cut.dmpl")return 685;
    if(!dm.wire("IN;PA;VS3;PU0,0;PD1,1;PU;").isEmpty()||!dm.wire("IN;PA;PD0,0;PU;").isEmpty())return 686;
    try{
        spool::Job job{"Sample",data,dm,50,50,1};
        spool::Queue db(scratch.filePath("protocol.sqlite"));
        auto key=db.add(job);
        auto other=hp;other.port="COM9";
        try{db.start(key,other);return 687;}catch(const QString &){}
        if(db.read(key).profile.wire(db.read(key).data)!=wire)return 688;
        auto dir=window.saveRollSet(scratch.path(),{job},{{0,50,2,"Copy 1"}},0,{});
        QFile plot(dir+"/panel-001-all.dmpl");
        if(!plot.open(QIODevice::ReadOnly)||plot.readAll()!=wire)return 689;
    }catch(const QString &){return 690;}
    for(int n=0;n<5;++n){
        auto test=js.globalObject().property("testPattern").call({100,100,js.toScriptValue(dm.options()),n});
        cutting::Plan plan(test,100);
        cutting::TravelCheck check(plan,100,1);
        if(!check.valid()||!dm.wire(plan.output(1)).contains(" D")||dm.wire(check.route).isEmpty()||dm.wire(check.route).contains(" D"))return 691;
    }
    if(app.arguments().contains("--capture")){
        setup.findChild<QTabWidget*>()->setCurrentIndex(1);setup.grab().save("protocol52.png");
    }
    auto before=window.profiles;window.profiles=saved;
    bool reviewed=false;
    QTimer::singleShot(120,&window,[&]{
        if(auto *dlg=qobject_cast<QDialog*>(app.activeModalWidget())){
            auto *tabs=dlg->findChild<QTabWidget*>();
            auto *report=tabs?qobject_cast<QPlainTextEdit*>(tabs->widget(0)):nullptr;
            reviewed=report&&report->toPlainText().contains("DMPL mode 2")&&report->toPlainText().contains("Encoding passed");
            if(app.arguments().contains("--capture"))dlg->grab().save("diagnostics52.png");
            dlg->reject();
        }
    });
    window.diagnostics();window.profiles=before;
    if(!reviewed)return 692;
}
