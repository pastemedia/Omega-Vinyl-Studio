{
    QPainterPath leaf;
    leaf.moveTo(0,14);leaf.cubicTo(0,3,7,0,18,0);leaf.cubicTo(18,11,10,14,0,14);leaf.closeSubpath();
    material::Art art{{leaf,QColor("#087870")}};
    printstudio::Dialog editor(window.js,art,&window);
    using namespace printstudio;
    if(!editor.next.isEnabled()||editor.view.proof.label.bounds.size()!=QSizeF(86,46))return 440;
    editor.drag(0,0,{},true);editor.drag(0,0,{46,-9},false);
    if(editor.next.isEnabled()||editor.x.value()!=52)return 441;
    editor.history(false);if(editor.x.value()!=6)return 449;
    editor.history(true);if(editor.x.value()!=52)return 450;
    editor.history(false);editor.y.setValue(26);editor.value.setText("{Tea}");
    editor.layers.setCurrentRow(1);editor.value.setText("{SKU}");
    Layer logo{Artwork,"",{6,6},18};logo.asset=sticker::vectors(art);editor.append(logo);
    QByteArray rows="Tea,SKU\n";
    for(int i=1;i<=13;i++)rows+="GREEN TEA,TEA-"+QByteArray::number(i)+"\n";
    editor.setCsv(rows);
    if(!editor.next.isEnabled())return 442;
    editor.shape.setCurrentIndex(2);
    if(editor.view.proof.label.silhouette.contains(QPointF(1,1))||!editor.view.proof.label.silhouette.contains(QPointF(10,12)))return 443;
    editor.shape.setCurrentIndex(0);
    editor.locked.setChecked(true);editor.drag(2,0,{5,5},false);
    if(editor.active().at!=QPointF(6,6))return 451;
    editor.append({Text,"ORGANIC",{27,10},17,5});
    auto path=scratch.filePath("tea.ovlabel");
    editor.saveProject(path);editor.visible.setChecked(false);
    if(!editor.view.proof.boxes.last().isEmpty())return 452;
    editor.loadProject(path);
    if(!editor.csv.rows.isEmpty()||editor.d.layers.size()!=4||editor.d.layers.last().angle!=5||
       !editor.d.layers[2].locked||editor.d.layers[2].asset.art.isEmpty())return 453;
    editor.setCsv(rows);editor.layers.setCurrentRow(3);
    editor.show();app.processEvents();
    if(app.arguments().contains("--capture"))editor.grab().save("print-studio.png");
    editor.hide();
    auto before=editor.active().width;
    editor.drag(3,1,{},true);editor.drag(3,1,{3,3},false);
    if(editor.active().width<=before)return 460;
    editor.history(false);editor.layers.setCurrentRow(3);
    editor.drag(3,2,{},true);editor.drag(3,2,{4,0},false);
    if(editor.active().angle<=5)return 461;
    editor.history(false);
    Design images;
    QImage tile(32,32,QImage::Format_ARGB32);tile.fill(QColor("#338866"));
    Layer icon{Artwork,"",{5,5},8};icon.asset=sticker::bitmap(window.js,tile,false);
    images.layers={icon,icon,icon};images.layers[1].at.setX(17);images.layers[2].at.setX(45);
    auto restored=decode(window.js,encode(images));
    if(compose(restored).label.pictures.size()!=3||restored.layers[0].asset.image.pixelColor(8,8)!=QColor("#338866"))return 462;
    Dialog spacing(window.js,{},&window);
    spacing.d=restored;spacing.sync(0);spacing.layers.selectAll();spacing.alignLayers(6);
    if(spacing.d.layers[1].at.x()!=25)return 463;
    spacing.x.setValue(-2);
    if(spacing.next.isEnabled()||spacing.view.proof.label.pictures.size()!=3)return 464;
    auto source=batch(editor.d,editor.csv);
    sticker::Dialog variable(window.js,{},QSizeF(610,420),&window,&source);
    if(variable.sheet.pages!=2||variable.sheet.copies.size()!=10)return 454;
    variable.batchPage.setValue(2);
    if(variable.sheet.first!=10||variable.sheet.copies.size()!=3||variable.sheet.contour.toSubpathPolygons().size()!=3)return 455;
    if(!sticker::pdf(scratch.filePath("records.pdf"),source,variable.sheet))return 456;
    auto invalid=editor.csv;invalid.rows.last()[1]="";
    try{batch(editor.d,invalid);return 457;}catch(const QString &e){if(!e.contains("Record 13"))return 458;}
    editor.layers.setCurrentRow(2);editor.locked.setChecked(false);
    editor.layers.selectAll();editor.alignLayers(0);
    for(auto &l:editor.d.layers)if(l.at.x()!=6)return 459;
    editor.history(false);
    sticker::Dialog setup(window.js,{},QSizeF(610,420),&window,&editor.view.proof.label);
    if(!setup.sheet.error.isEmpty()||setup.sheet.copies.size()!=10||setup.sheet.contour.toSubpathPolygons().size()!=10||
       qAbs(setup.sheet.contour.toSubpathPolygons().first().boundingRect().width()-82)>.01)return 444;
    if(!sticker::pdf(scratch.filePath("studio.pdf"),setup.source,setup.sheet))return 445;
    setup.inset.setValue(12);
    if(setup.sheet.marks[0]!=QPointF(12,12))return 446;
    setup.inset.setValue(10);
    bool verified=false;
    QTimer::singleShot(100,&setup,[&]{
        auto *wizard=qobject_cast<QWizard*>(app.activeModalWidget());
        if(!wizard)return;
        wizard->next();
        auto boxes=wizard->currentPage()->findChildren<QDoubleSpinBox*>();
        if(boxes.size()!=6){wizard->reject();return;}
        const auto marks=sticker::nominal(setup.sheet);
        for(int i=0;i<3;++i){
            if(boxes[2*i]->value()>=0||boxes[2*i+1]->value()>=0){wizard->reject();return;}
            boxes[2*i]->setValue(marks[i].x()+1);
            boxes[2*i+1]->setValue(marks[i].y());
        }
        wizard->next();
        auto *confirm=wizard->currentPage()->findChild<QCheckBox*>();
        if(!confirm||!confirm->isEnabled()){wizard->reject();return;}
        confirm->setChecked(true);verified=wizard->currentPage()->isComplete();
        wizard->accept();
    });
    setup.calibrate();
    if(!verified||!setup.preview.isEnabled()||!setup.manual.isChecked()||qAbs(setup.correction.transform.dx()-1)>.001)return 447;
    auto plan=window.prepareArt({{setup.correction.transform.map(setup.sheet.contour),Qt::black}},"",297,true,210);
    if(plan.isError()||plan.property("open").toInt()||plan.property("paths").toVariant().toList().size()!=10)return 448;
}
