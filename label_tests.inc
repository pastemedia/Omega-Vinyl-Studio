{
    labelsheet::Settings spec;
    spec.count=14;spec.start=7;spec.step=3;
    if(labelsheet::expand("BOX-{number}",{},2,spec)!="BOX-0013")return 420;
    auto batch=labelsheet::compose(spec);
    if(!batch.error.isEmpty()||batch.sheets.size()!=2||batch.sheets[1].labels!=2||
       batch.sheets[0].cut.layers.size()!=12||batch.sheets[0].print.layers.size()!=48)return 421;
    try{
        auto folder=labelsheet::exportSet(batch,scratch.path());
        if(QFileInfo(folder+"/labels.pdf").size()<500||!QFileInfo::exists(folder+"/sheet-002-print.svg"))return 422;
        QFile cut(folder+"/sheet-002-cut.svg");
        if(!cut.open(QIODevice::ReadOnly)||cut.readAll().count("<path ")!=2)return 423;
    }catch(const QString &message){qWarning()<<message;return 424;}
    auto data=layoutjob::parseCsv("Name,Code\nTea,400638133393\nSalt,4006381333932");
    spec.kind=codes::Ean13;spec.value="{Code}";spec.title="{Name}";
    auto bad=labelsheet::compose(spec,data);
    if(!bad.sheets.isEmpty()||!bad.error.contains("Record 2"))return 425;
    data.rows[1][1]="4006381333931";spec.marks=false;
    auto valid=labelsheet::compose(spec,data);
    if(!valid.error.isEmpty()||valid.sheets.first().print.layers.size()!=6||
       valid.sheets.first().print.layers[1].path.elementCount()!=valid.sheets.first().print.layers[4].path.elementCount())return 426;
    spec.paper={30,30};if(labelsheet::compose(spec,data).error.isEmpty())return 427;
    labelsheet::Dialog d(&window,scratch.filePath("label-templates.ini"));
    d.sheet.setCurrentIndex(1);d.calculate();
    if(d.batch.columns!=3||d.batch.rows!=9)return 428;
    d.sheet.setCurrentIndex(2);d.paperW.setValue(200);d.paperH.setValue(120);
    d.kind.setCurrentIndex(1);d.importCsv("Product,SKU\nJasmine,TEA-01\nOolong,TEA-02");
    d.calculate();d.store("Stock");d.sheet.setCurrentIndex(0);d.title.setText("Changed");d.restore("Stock");d.calculate();
    if(d.paperW.value()!=200||d.paperH.value()!=120||d.title.text()!="{Product}"||d.batch.total!=2||!d.batch.error.isEmpty())return 429;
    QSettings saved(scratch.filePath("label-templates.ini"),QSettings::IniFormat);
    auto stock=saved.value("Stock").toMap();
    if(stock.value("value").toString()!="{SKU}"||stock.size()!=d.controls().size())return 430;
    for(const auto &field:stock)if(field.toString().contains("TEA-01"))return 430;
    auto index=window.activeTab;
    QTimer::singleShot(120,&window,[&]{
        auto *dialog=dynamic_cast<labelsheet::Dialog*>(app.activeModalWidget());
        if(!dialog)return;
        dialog->importCsv("Product,SKU\nJasmine Tea,TEA-01\nEarl Grey,TEA-02\nPeppermint,TEA-03\nDarjeeling,TEA-04\nOolong,TEA-05\nAssam Tea,TEA-06\nGreen Tea,TEA-07\nChamomile,TEA-08\nLemon Tea,TEA-09\nHibiscus,TEA-10\nCeylon Tea,TEA-11\nBlack Tea,TEA-12\nGinger Tea,TEA-13\nWhite Tea,TEA-14");
        dialog->value.setText("{SKU}-{number}");
        dialog->calculate();
        if(app.arguments().contains("--capture"))dialog->grab().save("labels.png");
        dialog->page.setValue(2);
        if(dialog->open.isEnabled())dialog->open.click();else dialog->reject();
    });
    window.labelDesigner();
    if(window.activeTab==index||window.items().size()!=2||window.widthMM.value()!=210||window.heightMM.value()!=297)return 431;
    auto plan=window.prepareArt(window.visibleArt(),"",297,true,210);
    if(plan.isError()||plan.property("open").toInt()!=0||plan.property("paths").toVariant().toList().size()!=2)return 432;
}
