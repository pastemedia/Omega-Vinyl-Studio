{
    auto job=js.evaluate("prepare([[[20,20],[100,20],[100,100],[20,100],[20,20]],[[100,40],[165,40],[165,80],[100,80],[100,40]]],185,120,1,0,false,true,40,null,{speed:15,force:8})");
    if(job.isError())return 341;
    cutting::Plan plan(job,120);
    auto raw=plan.output(1);
    cutting::Preview sim(plan,185,false);
    if(sim.audit.affected!=1||std::abs(sim.audit.repeated-40)>.001||!sim.trim.isEnabled())return 342;
    sim.resize(940,540);sim.show();app.processEvents();
    sim.screen.fitInView(sim.scene.sceneRect(),Qt::KeepAspectRatio);
    if(app.arguments().contains("--capture"))sim.grab().save("smart.png");
    sim.trim.click();
    if(app.arguments().contains("--capture"))sim.grab().save("smart-after.png");
    auto out=plan.output(1);
    if(out==raw||!out.startsWith("IN;PA;VS15;FS8;")||!out.endsWith(sim.original.paths.last().code)||
       std::abs(cutting::Motion(sim.original,1).cut-cutting::Motion(plan,1).cut-40)>.001)return 343;
    sim.passes.setValue(2);
    if(plan.output(2).count("PU;")!=plan.paths.size()*2||sim.savings.text().isEmpty())return 344;
    sim.trim.click();
    if(plan.output(1)!=raw)return 345;
    sim.hide();
    cutting::Preview locked(plan,185,false,true);
    if(locked.trim.isEnabled())return 346;
    auto protectedResult=js.evaluate("prepare([[[10,10],[50,10],[50,50],[10,50],[10,10]],[[50,20],[65,20],[65,40],[50,40],[50,20]]],80,80,1,0,false,false,40,null,{offset:0.3,overcut:1})");
    cutting::Plan protectedPlan(protectedResult,80);
    cutting::SmartCut protectedAudit(protectedPlan);
    if(!protectedAudit.compensated||protectedAudit.repeated!=20||
       protectedAudit.reduced.output(1)!=protectedPlan.output(1))return 349;
    auto lines=js.evaluate("prepare([[[10,10],[40,40]],[[50,50],[30,30]],[[25,25],[15,15]],[[10,40],[40,10]],[[10,10.025],[40,40.025]]],80,80,1,0,false,false,40)");
    cutting::Plan diagonals(lines,80);
    cutting::SmartCut check(diagonals);
    if(std::abs(check.repeated-20*std::sqrt(2.))>.001||cutting::SmartCut(check.reduced).affected||
       std::abs(cutting::Motion(diagonals,1).cut-cutting::Motion(check.reduced,1).cut-check.repeated)>.001)return 347;
    auto separated=js.evaluate("prepare([[[10,5],[20,5]],[[30,5],[40,5]],[[50,5],[0,5]]],60,20,1,0,false,false,40)");
    cutting::Plan segments(separated,20);
    // Equal-area open lines may arrive in any order from the Qt JavaScript engine.
    std::sort(segments.paths.begin(),segments.paths.end(),[](const cutting::Path &a,const cutting::Path &b){
        return a.box.width()<b.box.width();
    });
    cutting::SmartCut split(segments);
    if(split.reduced.paths.size()!=5||split.repeated!=20||cutting::Motion(split.reduced,1).cut!=50)return 348;
}
{
    auto output=js.evaluate("prepare([[[6,5],[10,5],[10,9],[6,9],[6,5]],[[5,4],[12,4],[12,11],[5,11],[5,4]],[[10,75],[20,75],[20,85],[10,85],[10,75]],[[7,45],[19,45],[19,57],[7,57],[7,45]]],30,100,1,0,false,false,40,null,{offset:.25,fine:true})");
    if(output.isError())return 850;
    cutting::Plan plan(output,100);
    if(plan.canSwap(0,1)||!plan.canSwap(1,2))return 851;
    auto raw=plan.output(1);
    cutting::Preview sim(plan,30,false);
    auto before=cutting::Motion(plan,1);
    sim.rewindLimit.setValue(60);
    if(!sim.blocked||before.upReverse<60)return 852;
    sim.findChild<QPushButton*>("reduceRewind")->click();
    auto after=cutting::Motion(plan,1);
    if(sim.blocked||after.upReverse>=before.upReverse||plan.order.indexOf(0)>plan.order.indexOf(1))return 853;
    for(auto path:plan.paths)if(!plan.output(1).contains(path.code))return 854;
    if(raw==plan.output(1)||after.seconds(100,300,150,20)<=after.seconds(100,300,150,0))return 855;
    sim.passes.setValue(2);
    if(!sim.blocked||cutting::Motion(plan,2).reverse<=after.reverse)return 856;
    auto line=js.evaluate("prepare([[[1,90],[1,30],[6,30]]],30,100,1,0,false,false,40)");
    cutting::Plan straight(line,100);cutting::Motion twice(straight,2);
    if(qAbs(twice.reverse-60)>1e-6||qAbs(twice.turns-2)>1e-6)return 857;
    {
        auto labels=js.evaluate("(function(){var lines=[];for(var i=0;i<8;i++){var x=8+(i%4)*40,y=8+Math.floor(i/4)*40,r=4+i;var ring=[];for(var j=0;j<64;j++)ring.push([x+15+r*Math.cos(j*Math.PI/32),y+15+r*Math.sin(j*Math.PI/32)]);ring.push(ring[0]);lines.push(ring,[[x,y],[x+30,y],[x+30,y+30],[x,y+30],[x,y]]);}return prepare(lines,166,86,1,0,false,false,40,null,{fine:true,offset:.25});})()");
        cutting::Plan sample(labels,86);
        if(labels.isError()||sample.paths.size()!=16)return 858;
        double initial=sample.rewind(sample.order);
        cutting::Preview demo(sample,166,false);
        demo.resize(1000,585);demo.show();app.processEvents();
        demo.findChild<QPushButton*>("reduceRewind")->click();
        if(sample.rewind(sample.order)>=initial-1)return 859;
        for(int i=0;i<8;++i)for(int j=8;j<16;++j)
            if(sample.paths[i].box.intersects(sample.paths[j].box)&&sample.order.indexOf(i)>sample.order.indexOf(j))return 860;
        demo.rewindLimit.setValue(500);
        demo.screen.fitInView(demo.scene.sceneRect(),Qt::KeepAspectRatio);
        if(app.arguments().contains("--capture"))demo.grab().save("engine56.png");
    }
}
{
    auto job=js.evaluate("(function(){var a=[];for(var row=0;row<4;row++)for(var col=0;col<3;col++){var x=10+col*42,y=6+row*40; a.push([[x,y],[x+34,y],[x+34,y+28],[x,y+28],[x,y]],[[x+6,y+22],[x+17,y+5],[x+28,y+22],[x+6,y+22]]);}return prepare(a,140,160,1,0,false,false,40,null,{fine:true,offset:.3,overcut:.2});})()");
    if(job.isError())return 870;
    cutting::Plan plan(job,160);
    auto before=plan.output(1);
    cutting::Preview sim(plan,140,false,true);
    sim.resize(1050,640);sim.show();app.processEvents();
    sim.section.setValue(40);
    sim.findChild<QPushButton*>("sectionOrder")->click();
    if(plan.travel(plan.order)+4*plan.rewind(plan.order)>plan.travel(sim.original.order)+4*plan.rewind(sim.original.order))return 878;
    if(sim.bands.size()!=24||!sim.stock.text().contains("4 sections")||before==plan.output(1))return 871;
    int previous=-1;
    for(int id:plan.order){
        if(sim.bands[id]<previous||!plan.output(1).contains(plan.paths[id].code))return 872;
        previous=sim.bands[id];
        for(int k=0;k<id;++k)
            if(plan.paths[id].box.intersects(plan.paths[k].box)&&plan.order.indexOf(k)>plan.order.indexOf(id))return 873;
    }
    sim.screen.fitInView(sim.scene.sceneRect(),Qt::KeepAspectRatio);
    sim.slider.setValue(3750);
    if(app.arguments().contains("--capture"))sim.grab().save("engine70.png");
    sim.passes.setValue(2);sim.cutRate.setValue(65);sim.travelRate.setValue(230);
    sim.liftTime.setValue(123);sim.turnTime.setValue(19);
    double expected=cutting::Motion(plan,2).seconds(65,230,123,19);
    if(qAbs(sim.seconds()-expected)>1e-6||!sim.position.text().contains("Lift"))return 874;
    sim.slider.setValue(10000);
    if(sim.head->pos()!=plan.paths[plan.order.last()].points.last())return 875;
    sim.section.setValue(70);
    if(!sim.bands.isEmpty())return 876;
    auto span=js.evaluate("prepare([[[5,10],[25,10],[25,90],[5,90],[5,10]],[[10,75],[15,75],[15,80],[10,80],[10,75]]],30,100,1,0,false,true,40)");
    cutting::Plan cross(span,100);
    auto sections=cross.bySection(25);
    if(sections!=QVector<int>({0,3,-1})||cross.order!=QVector<int>({0,1,2})||cross.output(1)!=span.property("hpgl").toString().toLatin1())return 877;
}
{
    auto source=js.evaluate("prepare([[[5,10],[25,10],[25,90],[5,90],[5,10]],[[10,75],[15,75],[15,80],[10,80],[10,75]]],30,100,1,0,false,true,40,null,{speed:12,force:8})");
    cutting::Plan plan(source,100);
    auto bands=plan.bySection(25);
    cutter::Profile profile;profile.speed=12;profile.force=8;profile.driver={100,64,true,false,true};
    spool::Job job{"Tracking trial",profile.driver.encode(plan.output(2),30,100),profile,30,100,2};
    try{
        cutting::RollDialog d(job,plan,bands);
        auto &check=d.check;
        if(check.jobs.size()!=3||check.labels!=QStringList({"S1","S4","Finish"})||!check.motion.isEmpty()||d.feed.isEnabled())return 907;
        QByteArray joined=plan.header;
        for(auto part:check.jobs){
            if(part.passes!=2||!part.data.startsWith(plan.header)||part.data.count("PU;")!=2)return 908;
            joined+=part.data.mid(plan.header.size());
        }
        if(joined!=job.data||qAbs(check.reach-93)>.001)return 909;
        d.clearance.setValue(3);d.grip.setValue(4);
        if(check.motion!="PU;PA;PU-9600,0;PU0,0;PU;"||!d.feed.isEnabled()||d.queue.isEnabled())return 910;
        d.drift.setValue(0);
        if(d.verified.isEnabled()||d.record.isEnabled())return 922;
        d.slip.setValue(0);d.verified.click();if(d.queue.isEnabled())return 911;
        d.fixed.click();if(!d.queue.isEnabled())return 912;
        d.slip.setValue(-.51);d.verified.click();
        if(!d.record.isEnabled()||d.queue.isEnabled())return 913;
        QString log;d.log=[&](QString s){log=s;};d.record.click();
        if(!log.contains("Retest"))return 914;
        d.slip.setValue(.5);d.drift.setValue(-.25);
        if(d.queue.isEnabled()||d.record.isEnabled())return 915;
        d.verified.click();
        if(!d.queue.isEnabled())return 916;
        QByteArray motion;d.send=[&](QByteArray data,QString){motion=data;};d.feed.click();
        if(motion!=check.motion||d.verified.isChecked()||d.queue.isEnabled()||d.measured())return 917;
        d.grip.setValue(4.01);if(!check.motion.isEmpty())return 918;
        cutting::RollCheck single(job,plan,{});
        if(single.jobs.size()!=1||single.jobs[0].data!=job.data)return 920;
        d.clearance.setValue(.01);d.grip.setValue(0);
        if(check.motion!="PU;PA;PU-9301,0;PU0,0;PU;")return 923;
        QTemporaryDir store83;
        if(!store83.isValid())return 942;
        const auto file83=store83.filePath("limits.ini");
        d.configureLimits(file83,"one");
        d.limit.setValue(93);if(d.feed.isEnabled())return 931;
        d.limit.setValue(100);d.drift.setValue(.25);d.slip.setValue(.1);
        d.saveLimits.click();
        cutting::RollDialog saved83(job,plan,bands),other83(job,plan,bands);
        saved83.configureLimits(file83,"one");other83.configureLimits(file83,"two");
        if(saved83.limit.value()!=100||saved83.clearance.value()!=.01||saved83.grip.value()!=0||
           saved83.measured()||saved83.queue.isEnabled()||other83.limit.value()!=0)return 943;
        d.correct.click();d.verified.click();d.fixed.click();
        if(!d.canQueue()||d.pendingJobs().size()!=3)return 932;
        auto tracked=d.pendingJobs();
        for(int i=0;i<tracked.size();++i){
            auto a=check.jobs[i].inspect(),b=tracked[i].inspect();
            if(a.elementCount()!=b.elementCount()||tracked[i].passes!=2||!tracked[i].data.startsWith(plan.header))return 933;
            for(int k=0;k<a.elementCount();++k){
                auto p=a.elementAt(k),q=b.elementAt(k);
                if(p.y!=q.y||p.type!=q.type||qAbs(q.x-p.x-.25*(100-p.y)/check.target)>.005001)return 934;
            }
        }
        d.first.setValue(2);
        if(d.feed.isEnabled()||d.canQueue())return 935;
        d.verified.click();d.fixed.click();if(d.canQueue())return 936;
        d.resume.click();
        if(!d.canQueue()||d.pendingJobs().size()!=2||d.pendingJobs().first().data!=tracked[1].data)return 937;
        d.drift.setValue(-.2);
        if(d.correct.isChecked()||d.canQueue()||d.resume.isChecked()||!d.adjusted.isEmpty())return 938;
        try{check.aligned(.5);return 939;}catch(const QString &){}
        auto edge=js.evaluate("prepare([[[0,1],[1,5]]],30,100,1,0,false,false,40)");
        cutting::Plan line(edge,100);
        cutting::RollCheck left({"Left edge",line.output(1),{},30,100,1},line,{});
        left.prepare(0,0);
        try{left.aligned(-.2);return 940;}catch(const QString &){}
        if(left.aligned(0).first().data!=line.output(1))return 941;
        auto bad=bands;bad[plan.order.first()]=10;
        try{cutting::RollCheck stale(job,plan,bad);return 924;}catch(const QString &){}
        auto other=job;other.profile.dmpl=true;
        try{cutting::RollCheck dmpl(other,plan,{});return 925;}catch(const QString &){}
        if(app.arguments().contains("--capture")){
            auto longRun=js.evaluate("prepare([[[10,60],[80,120]],[[20,350],[110,430]],[[20,510],[180,600]],[[20,850],[90,900]],[[40,1020],[140,1180]]],610,1200,1,0,false,true,40)");
            cutting::Plan route(longRun,1200);
            auto ordered=route.bySection(250);
            cutting::RollDialog preview({"Shop window lettering",route.output(1),{},610,1200,1},route,ordered);
            preview.drift.setValue(-.32);preview.slip.setValue(.12);
            preview.verified.click();preview.fixed.click();
            preview.show();app.processEvents();preview.grab().save("roll77.png");
            preview.configureLimits(file83,"demo");
            preview.limit.setValue(1500);preview.drift.setValue(-.32);preview.slip.setValue(.12);
            preview.correct.click();preview.first.setValue(2);preview.fixed.click();preview.verified.click();
            preview.resume.click();preview.saveLimits.click();
            app.processEvents();preview.grab().save("tracking83.png");
        }
    }catch(const QString &message){qWarning()<<message;return 921;}
}
{
    // Long roll, nested details, multiple passes, calibrated blade and a final weed box.
    auto job=js.evaluate("(function(){var a=[];for(var i=0;i<18;i++){var x=10+i%3*48,y=10+Math.floor(i/3)*160; a.push([[x,y],[x+32,y],[x+32,y+32],[x,y+32],[x,y]],[[x+6,y+22],[x+16,y+5],[x+26,y+22],[x+6,y+22]]);}return prepare(a,150,950,1,0,false,true,40,null,{fine:true,offset:.3,overcut:.2});})()");
    if(job.isError())return 1011;
    cutting::Plan plan(job,950);
    auto original=plan.output(2);
    cutting::RouteOptions choices(plan,{},160,2,80,280,130,15,0);
    if(choices.rows.size()!=8||choices.lettering!=7||choices.groups!=18||choices.fastest<0||choices.leastFeed<0)return 1012;
    if(choices.rows[choices.lettering].travel>choices.rows[4].travel+1e-6)return 1444;
    if(choices.rows[5].reverse>choices.rows[4].reverse+1e-6)return 1021;
    for(const auto &r:choices.rows){
        auto sorted=r.order;std::sort(sorted.begin(),sorted.end());
        if(sorted!=plan.order||r.order.last()!=36)return 1013;
        auto copy=plan;copy.order=r.order;
        cutting::Motion actual(copy,2);
        if(qAbs(actual.travel-r.travel)>1e-6||qAbs(actual.reverse-r.reverse)>1e-6||
           qAbs(actual.seconds(80,280,130,15)-r.seconds)>1e-6||
           r.seconds<choices.rows[choices.fastest].seconds-1e-6||
           r.reverse<choices.rows[choices.leastFeed].reverse-1e-6)return 1014;
        for(int i=0;i<18;++i)for(int j=18;j<36;++j)if(plan.paths[j].box.contains(plan.paths[i].box)){
            int gap=r.order.indexOf(j)-r.order.indexOf(i);
            if(gap<=0||((r.name=="Grouped roll feed"||r.name=="Keep details together"||r.name=="Smart lettering")&&gap!=1))return 1015;
        }
    }
    if(plan.output(2)!=original||choices.rows.first().reverse<=choices.rows[choices.leastFeed].reverse)return 1016;
    if(app.arguments().contains("--capture")){
        cutting::RouteDialog review(choices,0,2,nullptr);
        review.table.setCurrentCell(choices.lettering,0);review.show();app.processEvents();review.grab().save("routes101.png");
    }
    cutting::RouteOptions denied(plan,{},160,2,80,280,130,15,1);
    if(denied.fastest!=-1||denied.leastFeed!=-1)return 1017;
    cutting::Preview demo(plan,150,false,true);
    demo.passes.setValue(2);demo.section.setValue(160);
    demo.cutRate.setValue(80);demo.travelRate.setValue(280);demo.liftTime.setValue(130);
    double limit=(choices.rows.first().reverse+choices.rows[choices.leastFeed].reverse)/2;
    demo.rewindLimit.setValue(limit);
    bool checked=false;
    QTimer::singleShot(60,&demo,[&]{
        auto *review=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!review)return;
        auto *table=review->findChild<QTableWidget*>("routeTable");
        auto *apply=review->findChild<QPushButton*>("applyRoute");
        if(!table||!apply){review->reject();return;}
        table->setCurrentCell(0,0);
        if(apply->isEnabled()||table->item(0,4)->text()!="Blocked"){review->reject();return;}
        table->setCurrentCell(choices.leastFeed,0);
        checked=apply->isEnabled();
        if(app.arguments().contains("--capture")){app.processEvents();review->grab().save("routes89.png");}
        if(checked)apply->click();else review->reject();
    });
    demo.findChild<QPushButton*>("compareRoutes")->click();
    if(!checked||demo.blocked||plan.order!=choices.rows[choices.leastFeed].order||plan.output(2)==original)return 1018;
    cutting::Preview automatic(plan,150,false,true);
    if(automatic.baseline.output(2)!=original||automatic.original.order!=plan.order)return 1019;
    auto keep=plan.output(2);
    QTimer::singleShot(60,&demo,[&]{if(auto *d=qobject_cast<QDialog*>(app.activeModalWidget()))d->reject();});
    demo.findChild<QPushButton*>("compareRoutes")->click();
    if(plan.output(2)!=keep)return 1020;
}

{
    // Open strokes have distinct entry and exit points. Reversing group order
    // must preserve the original direction and bytes of every stroke.
    auto job=js.evaluate("prepare([[[10,90],[11,90]],[[10,75],[11,75]],[[12,45],[13,45]],[[35,85],[36,85]],[[80,75],[81,75]],[[85,50],[86,50]],[[42,30],[43,30]]],100,100,1,0,false,false,40)");
    if(job.isError())return 1446;
    cutting::Plan plan(job,100);
    cutting::RouteOptions options(plan,{},80,1,100,300,100,0,0);
    if(options.lettering<0)return 1447;
    auto smart=options.rows[options.lettering];
    if(smart.travel>=options.rows[4].travel-.01)return 1448;
    auto raw=plan.output(1);
    cutting::optimiseDetail(plan);
    for(auto &path:plan.paths)if(!raw.contains(path.code)||!plan.output(1).contains(path.code))return 1449;
}
