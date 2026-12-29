{
    Studio window;window.recovery=scratch.filePath("workspace-ui/session.cutproj");
    QDir().mkpath(QFileInfo(window.recovery).absolutePath());
    window.resize(1280,800);window.show();app.processEvents();
    window.switchWorkspace(0,true);
    auto *a=window.add(design::symbol(7),"Star",QColor("#087975"));a->setPos(90,120);
    auto *b=window.add(design::symbol(0),"Heart",QColor("#dd6041"));b->setPos(240,120);
    window.commit();
    auto original=window.state();
    if(!window.groupObjects->isVisible()||window.editObject->isVisible())return 201;
    window.layerSearch->setText("Heart");
    if(!window.layers.item(0)->isHidden()||window.layers.item(1)->isHidden())return 202;
    window.layerSearch->clear();window.scene.clearSelection();a->setSelected(true);
    if(!window.editObject->isVisible()||window.groupObjects->isVisible())return 203;
    window.reorder(a,true);
    if(window.items().last()!=a)return 204;
    window.undo(-1);if(window.state()!=original)return 205;
    window.items().first()->setSelected(true);
    if(window.layers.currentRow()!=0)return 211;
    window.layerLock->click();if(!window.items().first()->locked)return 212;
    window.layerLock->click();if(window.items().first()->locked)return 213;
    window.saveDocument(scratch.filePath("Vinyl samples.cutproj"));
    window.newDocument();window.statusBar()->clearMessage();
    QColor navy("#173851"),teal("#087d76");
    QPainterPath sun;sun.addEllipse(377,75,78,78);
    window.add(sun,"Sun",QColor("#ed8041"),false);
    auto peak=symbols::polygon({{104,214},{249,63},{305,124},{333,97},{450,214},{400,214},{333,145},{305,173},{249,111},{153,214}});
    window.add(peak,"Summit",navy,false);
    auto hill=symbols::polygon({{181,214},{249,142},{305,202},{333,174},{372,214}});
    window.add(hill,"Foothills",teal,false);
    QPainterPath label;QFont font(QApplication::font());font.setPixelSize(69);font.setBold(true);
    label.addText(0,0,font,"RIDGELINE");
    auto bounds=label.boundingRect();label.translate(-bounds.topLeft());
    window.add(QTransform::fromScale(400/bounds.width(),52/bounds.height()).map(label).translated(104,231),"Ridgeline",navy,false);
    QPainterPath base;base.addRoundedRect(104,305,400,8,4,4);
    window.add(base,"Underline",teal,false);
    window.commit();window.items()[1]->setSelected(true);
    window.saveDocument(scratch.filePath("Ridgeline.cutproj"));
    original=window.state();
    auto capture=[&](QString name){
        app.processEvents();window.view.fitInView(window.scene.sceneRect(),Qt::KeepAspectRatio);app.processEvents();
        if(app.arguments().contains("--capture"))window.grab().save(name+".png");
    };
    capture("design30");
    #include "appearance_tests.inc"
    window.switchWorkspace(1);
    if(window.traceDock->isHidden()||!window.cutDock->isHidden())return 206;
    window.traceDock->hide();window.switchWorkspace(2);
    if(window.cutDock->isHidden()||!window.drawingTools->isHidden())return 207;
    window.setDark(true);capture("cut30");
    {
        if(window.stationBar->isHidden()||window.stationDock->isHidden()||!window.gridBar->isHidden())return 801;
        window.profileFile=scratch.filePath("workspace-ui/cutters.json");
        auto second=window.profiles.current();second.name="Roll cutter";second.dmpl=true;
        window.profiles.list<<second;
        QSettings stock(QFileInfo(window.recovery).absolutePath()+"/materials.ini",QSettings::IniFormat);
        stock.setValue("Vinyl/passes",2);stock.setValue("Vinyl/speed",15);stock.setValue("Vinyl/force",20);
        stock.setValue("Vinyl/offset",.25);stock.setValue("Vinyl/overcut",.15);stock.sync();
        window.displayProfile();
        window.stationStock->activated(window.stationStock->findData("Vinyl"));
        if(window.defaultPasses!=2||window.jobProfile().speed!=15||window.jobProfile().offset!=.25)return 802;
        window.findChild<QPushButton*>("checkSheet")->click();
        if(!window.stationReport->text().contains("lifts")){qWarning()<<window.stationReport->text();return 803;}
        window.resize(1280,800);capture("studio80");
        window.resize(1024,700);capture("small80");
        if(window.height()>700||window.stationFeed->value()<=0||!window.stationJog->isVisible())return 807;
        window.copies.setValue(3);window.commit();
        if(window.stationFeed->value()!=0||window.stationCheck().contains("lifts"))return 808;
        window.undo(-1);window.resize(1280,800);
        stock.setValue("Vinyl/passes",9);stock.sync();
        if(window.selectStock("Vinyl")||window.defaultPasses!=2)return 804;
        window.stationCutter->activated(1);
        if(window.stationJog->isEnabled()||window.defaultPasses!=1||window.stationStock->currentIndex()!=0||window.stationReport->text().contains("lifts"))return 805;
        window.stationCutter->activated(0);
        if(!window.stationJog->isEnabled()||window.state()!=original)return 806;
    }
    window.saveWorkspaces();
    QSettings saved(window.uiFile(),QSettings::IniFormat);
    if(saved.value("workspace").toInt()!=2||saved.value("workspaceLayout/1").toByteArray().isEmpty())return 214;
    window.switchWorkspace(1);if(!window.traceDock->isHidden())return 208;
    window.switchWorkspace(1,true);capture("trace30");
    if(window.traceDock->isHidden()||window.state()!=original)return 209;
    window.setDark(false);window.switchWorkspace(0);
    QTimer::singleShot(100,&window,[&]{
        auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(d){if(app.arguments().contains("--capture"))d->grab().save("welcome30.png");d->reject();}
    });
    window.welcome();
    if(window.state()!=original)return 210;
    window.resize(1024,700);app.processEvents();
    auto *scroll=window.propertiesDock->findChild<QScrollArea*>();
    if(!scroll||scroll->horizontalScrollBar()->maximum()>0)return 215;
}
