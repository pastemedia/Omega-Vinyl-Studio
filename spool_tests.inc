{
    using namespace spool;
    const auto file=scratch.filePath("transfers.sqlite");
    cutter::Profiles routes;
    auto &p=routes.list[0];p.port="COM3";p.name="Studio 01";
    auto other=p;other.port="COM5";other.name="Studio 02";
    auto different=other;different.offset=.5;
    Job job{"Window graphics","IN;PA;PU400,400;PD3200,400;PD3200,2200;PD400,2200;PD400,400;PU;PU800,800;PD1500,1650;PD1850,1150;PD2250,1780;PD2850,800;PD800,800;PU;",p,90,65,1};
    routes.list<<other<<different;
    {
        auto file99=scratch.filePath("service99.sqlite");
        auto key=station(job.profile);
        Queue db(file99);
        auto pen=job.profile;pen.driver.swapAxes=true;pen.driver.reverseX=true;pen.driver.resolution=80;pen.speed=5;pen.force=20;
        auto proof=accuracyPattern(pen);
        if(proof.inspect().length()!=300||proof.profile.speed||proof.profile.force||pen.speed!=5)return 1401;
        pen.driver.maxWidth=90;
        try{accuracyPattern(pen);return 1402;}catch(const QString &){}
        if(!accuracyResult({2480,2500,2520,2500,2500,2500},20).startsWith("CHECK")||
           !accuracyResult({2480,2500,2500,2500,2500,2500},20).startsWith("PASS")||
           !accuracyResult({0,2500,2500,2500,2500,2500},20).isEmpty())return 1403;
        ServicePlan plan;plan.blade="Carbide 45";plan.bladeM=100;plan.stripM=500;plan.days=30;plan.save(db,key);
        int later=db.add(job),first=db.add(job);db.prioritize(first);
        db.start(first,job.profile);db.finish(first,Sent);
        db.recordUsage(first,1,"PVC",600,400,plan.blade,120000);
        ServicePlan::record(db,key,"Blade","New insert");
        db.recordUsage(first,1,"PVC",600,400,plan.blade,121000);
        db.start(later,job.profile);db.finish(later,Sent);
        db.recordUsage(later,1,"PVC",600,400,plan.blade,103500);
        auto state=ServicePlan::load(db).value(key);
        if(state.bladeMm!=103500||state.stripMm!=224500||state.due()!=QStringList{"Blade"}||
           !state.due(QDate::currentDate().addDays(30)).contains("Service"))return 1404;
        ServicePlan::record(db,key,"Inspection","Rollers cleaned and pinch pressure checked");
        saveAccuracy(db,key,{2521,2500,2521,2500,2521,2500},20);
        if(!previousAccuracy(db,other.name).isEmpty()||
           !accuracyResult({2500,2500,2500,2500,2500,2500},20,previousAccuracy(db,key)).startsWith("CHECK"))return 1408;
        db.query("UPDATE service_plan SET since='2001-01-01' WHERE machine=?",{key});
        if(!ServicePlan::load(db).value(key).due().contains("Service"))return 1409;
        ServicePlan::record(db,key,"Service","Guide rails cleaned");
        if(ServicePlan::load(db).value(key).due().contains("Service"))return 1410;
        Manager m(db,routes,nullptr);m.refresh();m.show();app.processEvents();
        if(!m.maintenance.text().contains("due"))return 1405;
        bool guarded=false;
        QTimer::singleShot(80,&m,[&]{
            if(auto *page=qobject_cast<QDialog*>(app.activeModalWidget())){
                if(app.arguments().contains("--capture"))page->grab().save("maintenance99.png");
                auto *tabs=page->findChild<QTabWidget*>();
                if(tabs){
                    tabs->setCurrentIndex(1);
                    for(auto *b:tabs->currentWidget()->findChildren<QPushButton*>())
                        if(b->text()=="Save readings")guarded=!b->isEnabled();
                    for(auto *box:tabs->currentWidget()->findChildren<QDoubleSpinBox*>())if(box->maximum()==50)box->setValue(25);
                    if(app.arguments().contains("--capture"))page->grab().save("accuracy99.png");
                    for(auto *b:tabs->currentWidget()->findChildren<QPushButton*>())if(b->text()=="Queue pen test"){b->click();return;}
                }
                page->reject();
            }
        });
        m.maintenance.click();
        if(!guarded||m.selected!=3||db.read(3).inspect().length()!=300||!m.send.isEnabled())return 1406;
        ServicePlan::record(db,key,"Strip","Replaced");
        state=ServicePlan::load(db).value(key);
        if(state.stripMm!=0||state.bladeMm!=103500)return 1407;
    }
    {
        Queue db(scratch.filePath("copies98.sqlite"));
        int id=db.add(job);
        auto hold=Queue::clockNow()+3600;
        db.plan(id,other,hold);db.prioritize(id);
        Manager m(db,routes,nullptr);m.refresh(id);m.copies.setValue(2);m.copy.click();
        if(m.selected!=2||m.send.isEnabled()||m.board.rows[other.name].scheduled!=3||
           db.one("SELECT count(*) FROM transfers JOIN work ON job=id WHERE due=? AND priority=0 AND source=?",{hold,id}).value(0).toInt()!=2)return 1374;
        int panel=db.addRun({job},200);
        try{db.duplicateWaiting(panel,1);return 1375;}catch(const QString &){}
        db.plan(id,other,0);db.start(id,other);db.finish(id,Sent);
        db.recordUsage(id,1,"Gloss",100,80,"A");
        m.refresh(id);
        bool checked=false;
        QTimer::singleShot(80,&m,[&]{
            if(auto *page=qobject_cast<QDialog*>(app.activeModalWidget())){
                auto *result=page->findChild<QComboBox*>();
                auto *box=page->findChild<QDialogButtonBox*>();
                if(result&&box){
                    auto *save=box->button(QDialogButtonBox::Save);
                    checked=save->isEnabled();
                    result->setCurrentIndex(result->findData(2));
                    checked=checked&&!save->isEnabled();
                }
                page->reject();
            }
        });
        m.measure.click();
        if(!checked)return 1377;
        db.recordUsage(id,3,{},0,0);
        if(Daily(db,QDate::currentDate(),{}).totalMm!=0)return 1376;
    }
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
        auto live=Board::snapshot(file,routes);
        if(live.sending.isEmpty()||live.inspect||db.one("SELECT state FROM transfers WHERE id=?",{pending}).value(0).toInt()!=Sending)return 1021;
        auto alternate=routes;alternate.active=1;
        auto failed=Board::snapshot(file,alternate);
        if(!failed.sending.isEmpty()||failed.inspect!=1)return 1022;
    }
    {
        Queue db(file);
        if(db.one("SELECT state FROM transfers WHERE id=?",{pending}).value(0).toInt()!=Interrupted)return 231;
        int key=db.add(job);
        auto next=job;next.title="Shop sign";db.add(next);
        auto view=Board::snapshot(file,routes);
        if(view.ready!=2||view.inspect!=1||!view.next.contains(job.title)||!view.sending.isEmpty())return 1023;
        Manager manager(db,routes,nullptr);
        manager.show();app.processEvents();
        if(!manager.send.isEnabled()||manager.route.count()!=2||manager.selected!=key)return 232;
        if(app.arguments().contains("--capture"))manager.grab().save("cutting-manager.png");
        manager.table.selectRow(1);
        manager.first.click();
        if(manager.table.currentRow()!=0||manager.selected!=key+1)return 235;
        manager.cancel.click();manager.filter.setCurrentIndex(2);
        if(manager.table.rowCount()!=2||manager.send.isEnabled()||!manager.copy.isEnabled())return 233;
        if(db.needsRecovery(manager.selected)){
            bool guarded=false;
            QTimer::singleShot(30,&manager,[&]{
                auto *d=qobject_cast<QDialog*>(app.activeModalWidget());
                if(!d||d->objectName()!="recoveryCheck")return;
                auto *report=d->findChild<QPlainTextEdit*>("recoveryReport");
                if(!report||report->toPlainText().isEmpty()||!report->isReadOnly()){d->reject();return;}
                auto *buttons=d->findChild<QDialogButtonBox*>();
                for(auto *b:buttons->buttons())if(buttons->buttonRole(b)==QDialogButtonBox::AcceptRole){
                    guarded=!b->isEnabled();
                    for(auto *box:d->findChildren<QCheckBox*>())box->setChecked(true);
                    if(b->isEnabled())b->click();else d->reject();
                    return;
                }
                d->reject();
            });
            manager.copy.click();
            if(!guarded)return 940;
        }else manager.copy.click();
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
        db.recordUsage(1,1,"Matte",610,100,"Old",560);
        db.recordUsage(1,1,"Matte",610,200,"Blade 45");
        try{db.recordUsage(2,2,"Matte",610,50,"Blade 60");return 1371;}catch(const QString &){}
        db.recordUsage(2,2,"=sample, blue",610,50,"Blade 60",152.25);
        try{db.recordUsage(pending,1,"Gloss",300,900);return 892;}catch(const QString &){}
        try{db.recordUsage(4,1,"Gloss",300,900);return 893;}catch(const QString &){}
    }
    {
        Queue db(file);
        try{db.start(4,other);return 894;}catch(const QString &){}
        Daily report(db,QDate::currentDate(),other.name);
        if(report.bladeMm.size()!=2||report.bladeMm.value("Blade 60")!=152.25||report.waste()!="20.0%"||
           qAbs(report.bladeMm.value("Blade 45")-db.read(1).inspect().length())>.001||
           !report.csv().contains("Planned")||!report.csv().contains("Entered")||report.csv().contains("Old"))return 1372;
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
                if(app.arguments().contains("--capture"))page->grab().save("report98.png");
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
{
    using namespace spool;
    QString file=scratch.filePath("fleet73.sqlite");
    cutter::Profiles fleet;
    auto a=fleet.current();a.name="Lettering";a.port="COM31";
    auto b=a;b.name="Window graphics";b.port="COM32";
    auto c=a;c.name="Roll production";c.port="COM33";
    fleet.list={a,b,c};
    Job job{"Shop hours","IN;PA;PU400,400;PD3200,400;PD3200,2200;PD400,2200;PD400,400;PU;PU800,800;PD1500,1650;PD1850,1150;PD2250,1780;PD2850,800;PD800,800;PU;",a,90,65,1};
    int paused=0,lost=0;
    {
        Queue db(file);
        int sent=db.add(job);db.start(sent,a);db.finish(sent,Sent);
        paused=db.add(job);
        job.title="Door lettering";int priority=db.add(job);db.prioritize(priority);
        db.setPaused(a.name,true);
        try{db.start(paused,a);return 941;}catch(const QString &){}
        try{db.start(paused,b);return 942;}catch(const QString &){}
        job.profile=b;job.title="Frosted panel";
        auto second=db.add(job);
        try{db.start(second,a);return 943;}catch(const QString &){}
        db.start(second,b);db.finish(second,Sent);
        if(station(db.read(db.repeatLast(1,a.name)).profile)!=a.name)return 944;
        job.title="Window logo";int future=db.add(job);db.plan(future,b,Queue::clockNow()+3600);
        job.profile=c;job.title="Fleet stripes";lost=db.add(job);db.start(lost,c);
        Board board(db,fleet);board.reload();
        if(board.rows[c.name].sending.isEmpty()||board.rows[b.name].scheduled!=1)return 945;
    }
    {
        Queue db(file);
        if(!db.paused(a.name)||db.paused(b.name)||!db.needsRecovery(lost))return 946;
        try{db.repeatCopies(lost,1);return 947;}catch(const QString &){}
        job.profile=b;job.title="Entrance graphics";db.add(job);
        Manager m(db,fleet,nullptr);m.show();app.processEvents();
        if(m.board.rows[a.name].ready!=3||!m.board.rows[a.name].next.contains("Door lettering")||
           m.board.rows[c.name].inspect!=1||m.board.rowCount()!=3)return 948;
        if(app.arguments().contains("--capture"))m.grab().save("production98.png");
        if(qAbs(m.board.rows[a.name].seconds-3*cutter::RunInfo(job.inspect(),job.width,job.height).seconds())>.001||
           m.board.rows[b.name].seconds!=cutter::RunInfo(job.inspect(),job.width,job.height).seconds())return 1373;
        auto selectCard=[&](int mode){
            for(auto *button:m.counters)if(button->property("mode").toInt()==mode)button->click();
            return m.filter.currentIndex()==mode;
        };
        if(!selectCard(Manager::Paused)||m.table.rowCount()!=3||m.send.isEnabled())return 961;
        if(!selectCard(Manager::Scheduled)||m.table.rowCount()!=1||m.send.isEnabled())return 962;
        if(!selectCard(Manager::Check)||m.selected!=lost||m.send.isEnabled()||!m.copy.isEnabled())return 963;
        if(!selectCard(Manager::Unverified)||m.table.rowCount()!=2||!m.measure.isEnabled())return 964;
        db.recordUsage(m.selected,1,"Frosted",610,1500);m.refresh();
        if(m.table.rowCount()!=1||!m.stats.text().contains("0.9150 m² used"))return 965;
        auto partial=db.add(job);db.start(partial,b);db.finish(partial,Failed);
        db.recordUsage(partial,2,"Frosted",610,100);
        m.refresh();
        if(!m.stats.text().contains("0.9760 m² used")||!m.stats.text().contains("0.0610 m² scrap"))return 966;
        m.machine.setCurrentIndex(m.machine.findData(a.name));
        if(!m.stats.text().contains("0.0000 m² used")||m.table.rowCount()!=1)return 967;
        m.machine.setCurrentIndex(0);selectCard(Manager::All);
        m.table.selectRow(3);app.processEvents();
        if(!m.note.text().contains("Planned reach")||m.note.text().contains("Sent means")||!m.send.isEnabled())return 968;
        if(app.arguments().contains("--capture"))m.grab().save("dashboard84.png");
        m.expand.click();if(!m.isFullScreen())return 974;
        m.expand.click();if(m.isFullScreen())return 975;
        m.filter.setCurrentIndex(1);
        if(m.table.rowCount()!=1||m.table.item(0,3)->text()!=b.name)return 951;
        m.filter.setCurrentIndex(0);
        m.machine.setCurrentIndex(m.machine.findData(a.name));
        if(m.send.isEnabled()||!m.hold.isEnabled()||m.table.rowCount()!=4)return 949;
        m.hold.click();
        if(db.paused(a.name)||!m.send.isEnabled())return 950;
        db.start(paused,a);db.finish(paused,Sent);
        m.reject();
    }
}
