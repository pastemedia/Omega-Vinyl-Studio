{
    using namespace printstudio;
    Dialog designer(window.js,{},&window);
    if(!designer.typography.isEnabled()||encode(designer.d).contains("typography"))return 470;
    auto old=decode(window.js,encode(designer.d));
    if(old.layers.first().font.enabled)return 471;
    designer.setCsv("Name,SKU\nGARDEN TEA,TEA-01\nMINT TEA,TEA-02");
    designer.value.setText("{Name}");
    designer.active().font.ink=QColor("#086a60");
    bool applied=false;
    QTimer::singleShot(100,&designer,[&]{
        auto *editor=dynamic_cast<TypeEditor*>(app.activeModalWidget());
        if(!editor)return;
        editor->mode.setCurrentIndex(lettering::Arch);editor->tracking.setValue(6);
        editor->height.setValue(19);editor->outline.setValue(4);editor->dx.setValue(6);editor->dy.setValue(8);
        editor->refresh();
        if(app.arguments().contains("--capture"))editor->grab().save("typography.png");
        applied=editor->apply.isEnabled();
        if(applied)editor->apply.click();else editor->reject();
    });
    designer.editType();
    if(!applied||!designer.active().font.enabled||!designer.next.isEnabled())return 472;
    designer.history(false);if(designer.active().font.enabled)return 473;
    designer.history(true);
    auto saved=encode(designer.d);
    auto roundtrip=decode(window.js,saved);
    if(roundtrip.layers[0].font.json()!=designer.active().font.json())return 474;
    auto f=designer.active().font;
    auto source=batch(roundtrip,designer.csv);
    if(source.records.size()!=2||source.records.first().art.size()!=6||
       source.records.first().art[3].colour!=f.ink||source.records[0].art[3].path==source.records[1].art[3].path)return 475;
    sticker::Options settings;settings.width=source.bounds.width();settings.offset=0;
    auto sheet=sticker::recordPage(source,settings,0);
    if(sheet.contour.toSubpathPolygons().size()!=2||!sticker::pdf(scratch.filePath("type.pdf"),source,sheet))return 476;
    f.outline=f.dx=f.dy=0;f.bold=false;f.italic=true;f.underline=true;
    for(int baseline=0;baseline<=3;baseline++){
        f.mode=baseline;
        auto art=f.draw("GARDEN TEA",40);
        if(art.size()!=1||material::bounds(art).width()>40.001||material::bounds(art).height()>19.001)return 477;
    }
    try{f.draw("One\nTwo",40);return 478;}catch(const QString &){}
    f.mode=0;f.alignment=0;
    auto left=f.draw("GARDEN\nTEA",40).first().path;
    f.alignment=2;
    if(left==f.draw("GARDEN\nTEA",40).first().path)return 479;
    auto json=f.json();json["leading"]=-1;
    try{LabelType::read(json);return 480;}catch(const QString &){}
    designer.active().font.family="Omega Missing Font Test 42";designer.render();
    if(!designer.status.text().contains("in place of"))return 483;
    designer.layers.setCurrentRow(1);if(designer.typography.isEnabled())return 481;
    designer.layers.setCurrentRow(0);designer.locked.setChecked(true);
    if(designer.typography.isEnabled())return 482;
}
