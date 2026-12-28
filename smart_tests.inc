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
