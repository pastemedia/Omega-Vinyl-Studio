{
    QPainterPath leaf;
    leaf.moveTo(0,14);leaf.cubicTo(0,3,7,0,18,0);leaf.cubicTo(18,11,10,14,0,14);leaf.closeSubpath();
    material::Art art{{leaf,QColor("#087870")}};
    printstudio::Dialog editor(window.js,art,&window);
    if(!editor.next.isEnabled()||editor.view.label.bounds.size()!=QSizeF(86,46))return 440;
    editor.view.moveLayer(1,{52,9});
    if(editor.next.isEnabled()||editor.x.value()!=52)return 441;
    editor.view.moveLayer(1,{6,26});
    editor.logo=sticker::vectors(art);
    editor.title.setText("GREEN TEA");editor.data.setText("TEA-0001");
    editor.render();
    if(!editor.next.isEnabled())return 442;
    editor.shape.setCurrentIndex(2);
    if(editor.view.label.silhouette.contains(QPointF(1,1))||!editor.view.label.silhouette.contains(QPointF(10,12)))return 443;
    editor.shape.setCurrentIndex(0);
    editor.show();app.processEvents();
    if(app.arguments().contains("--capture"))editor.grab().save("print-studio.png");
    editor.hide();
    sticker::Dialog setup(window.js,{},QSizeF(610,420),&window,&editor.view.label);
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
        for(int i=0;i<6;i+=2)boxes[i]->setValue(boxes[i]->value()+1);
        wizard->next();
        auto *confirm=wizard->currentPage()->findChild<QCheckBox*>();
        if(!confirm||!confirm->isEnabled()){wizard->reject();return;}
        confirm->setChecked(true);verified=wizard->currentPage()->isComplete();
        wizard->accept();
    });
    setup.calibrate();
    if(!verified||!setup.manual.isChecked()||qAbs(setup.correction.transform.dx()-1)>.001)return 447;
    auto plan=window.prepareArt({{setup.correction.transform.map(setup.sheet.contour),Qt::black}},"",297,true,210);
    if(plan.isError()||plan.property("open").toInt()||plan.property("paths").toVariant().toList().size()!=10)return 448;
}
