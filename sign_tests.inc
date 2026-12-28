{
    using namespace signs;
    auto check=[](bool ok,QString stage){if(!ok)qWarning()<<"Sign designer:"<<stage;return ok;};
    Style base;base.text="OMEGA";
    window.newDocument();window.widthMM.setValue(610);window.heightMM.setValue(420);
    window.materialName.clear();window.profiles=cutter::Profiles{};window.copies.setValue(1);window.weed.setChecked(false);
    Dialog dlg(base,&window);
    dlg.show();app.processEvents();
    if(!check(dlg.preview.result.object.active(),dlg.status.text()))return 201;
    if(app.arguments().contains("--capture"))dlg.grab().save("sign-designer.png");
    for(int i=1;i<=5;++i){
        dlg.applyPreset(i);
        if(!check(dlg.buttons.button(QDialogButtonBox::Ok)->isEnabled(),dlg.status.text()))return 202;
        auto layers=dlg.preview.result.object.art;
        auto bounds=material::bounds(layers);
        for(auto &part:layers)part.path.translate(QPointF(15,15)-bounds.topLeft());
        for(auto &part:layers){
            auto job=window.prepareArt(layers,part.colour.name(),420,true);
            if(!check(!job.isError()&&!job.property("open").toInt()&&!cutting::Plan(job,420).output(1).isEmpty(),
                      QString("Preset %1 %2 %3").arg(i).arg(part.colour.name(),job.toString())))return 216;
        }
    }
    dlg.applyPreset(2);
    dlg.preview.change(4,{.5,-.15});dlg.preview.change(1,{.95,.02});
    auto vehicle=dlg.preview.result.object;
    if(!check(vehicle.style.top==-.15&&vehicle.style.corners[1]==QPointF(.95,.02),"Drag"))return 203;
    dlg.close();
    base.corners[1]={0,1};
    if(!check(!signs::render(base).error.isEmpty(),"Crossed corners"))return 204;
    Style graphic;graphic.text.clear();graphic.top=graphic.bottom=0;
    graphic.source.addRect(10,20,120,80);graphic.source.addEllipse(50,40,40,40);
    graphic.inlineWidth=1;
    auto result=signs::render(graphic);
    if(!check(result.error.isEmpty()&&result.object.art.size()==6,result.error))return 205;
    auto &art=result.object.art;
    if(!check(art[0].path.contains({126,82})&&!art[0].path.contains({60,40}),"Swept backing"))return 206;
    if(!check(art[4].path.contains({1.7,15})&&!art[4].path.contains({8,15}),"Inline"))return 207;
    window.newDocument();window.widthMM.setValue(610);window.heightMM.setValue(420);
    window.applySign(nullptr,vehicle);
    auto *sign=window.items().first();
    if(!check(sign->sign.active()&&window.visibleArt().size()==vehicle.art.size(),"Layers"))return 208;
    window.view.applySelection(QTransform::fromScale(1.1,1.1));
    auto original=window.state();
    auto file=scratch.filePath("sign.cutproj");
    if(!window.saveDocument(file))return 209;
    window.closeTab(window.activeTab);window.newDocument(file);
    sign=window.items().first();
    if(!check(window.state()==original&&sign->sign.style.italic&&sign->sign.style.top==-.15,"Round trip"))return 210;
    auto cut=window.prepareArt(window.visibleArt(),sign->brush().color().name(),420,false);
    if(!check(!cut.isError()&&!cutting::Plan(cut,420).output(1).isEmpty(),cut.toString()))return 211;
    auto updated=sign->sign.style;updated.dx=8;
    window.applySign(sign,signs::render(updated).object);
    if(!check(sign->sign.placement.m11()==1.1&&sign->sign.style.dx==8,"Edit"))return 212;
    window.undo(-1);
    if(!check(window.state()==original,"Undo"))return 213;
    window.items().first()->setSelected(true);
    if(!check(window.artworkForExport(true).size()>=vehicle.art.size(),"Export"))return 214;
    window.toPaths();
    if(!check(window.items().size()==vehicle.art.size()&&!window.items().first()->layered(),"To paths"))return 215;
}
