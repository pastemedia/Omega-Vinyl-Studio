{
    auto sample62=js.evaluate("prepare([[[4,16],[9,4],[12,4],[17,16],[14,16],[13,13],[8,13],[7,16],[4,16]],[[9,11],[10.5,7],[12,11],[9,11]]],24,20,1,0,false,false,40,null,{fine:true,offset:.35,overcut:.3})");
    if(sample62.isError())return 716;
    cutting::Plan plan(sample62,20);
    if(plan.paths.size()!=2||!plan.paths.last().box.contains(plan.paths.first().box)||plan.optimize())return 717;
    auto data=plan.output(2);
    cutting::Preview preview(plan,24,false,true);
    preview.resize(970,600);preview.show();app.processEvents();
    preview.inspect.setChecked(true);
    if(preview.travelLines->isVisible()||preview.inspectRow()!=0||preview.head->pos()!=plan.paths.first().points.first())return 718;
    preview.slider.setValue(10000);
    if(preview.head->pos()!=plan.paths.first().points.last())return 719;
    preview.list.setCurrentRow(1);preview.slider.setValue(4100);app.processEvents();
    if(preview.design->path().isEmpty()||preview.entry->pos()!=plan.paths.last().points.first())return 720;
    if(app.arguments().contains("--capture"))preview.grab().save("lettering62.png");
    preview.passes.setValue(2);preview.slider.setValue(10000);
    if(preview.head->pos()!=plan.paths.last().points.last()||!preview.position.text().contains("Pass 2 of 2"))return 721;
    preview.inspect.setChecked(false);
    if(!preview.travelLines->isVisible()||preview.head->pos()!=QPointF(0,20))return 722;
    if(plan.output(2)!=data)return 723;
}
