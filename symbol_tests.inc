{
    auto catalogue=symbols::catalogue();
    QSet<QString> ids;
    for(auto &entry:catalogue){
        if(ids.contains(entry.id))return 101;
        ids.insert(entry.id);
        auto art=symbols::prepare(entry,7,.4,80,23,Qt::blue);
        auto box=symbols::boundsOf(art);
        for(auto &part:art)part.path.translate(QPointF(20,20)-box.topLeft());
        auto cut=window.prepareArt(art,{},420,true);
        if(cut.isError()||cut.property("open").toInt()||cut.property("shared").toInt()){
            qWarning()<<"Invalid symbol"<<entry.name<<cut.toString();return 102;
        }
    }
    if(ids.size()!=46)return 103;
    auto file=scratch.filePath("symbols.ini");
    window.openSymbols(file);
    auto &panel=*window.symbolsPanel;
    panel.search.setText("arrow");
    if(panel.tiles.count()!=8)return 104;
    panel.search.clear();panel.tiles.setCurrentRow(0);panel.sides.setValue(9);panel.depth.setValue(62);
    if(panel.prepared().first().path.elementCount()!=19)return 105;
    panel.star.click();panel.category.setCurrentIndex(1);
    if(panel.tiles.count()!=1||panel.current()->id!="star")return 106;
    panel.category.setCurrentIndex(0);
    if(panel.sides.value()!=9||panel.depth.value()!=62)return 112;
    app.processEvents();
    if(app.arguments().contains("--capture"))panel.grab().save("symbols.png");
    QPainterPath box,line;box.addRect(20,10,30,20);line.moveTo(60,14);line.lineTo(90,14);
    if(!panel.saveArt("Sample",{{box,Qt::blue},{line,Qt::red,true}}))return 107;
    symbols::Library copy(file,nullptr);
    copy.category.setCurrentIndex(2);
    if(copy.tiles.count()!=1||copy.current()->name!="Sample"||copy.favourites.size()!=1)return 108;
    auto prior=window.state();
    auto &view=window.view;
    auto pos=view.mapFromScene(QPointF(100,90));
    auto centre=view.mapToScene(pos);
    QScopedPointer<QMimeData> mime(panel.tiles.makePayload());
    QDragEnterEvent enter(pos,Qt::CopyAction,mime.data(),Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(view.viewport(),&enter);
    if(!enter.isAccepted())return 113;
    QDragMoveEvent move(pos,Qt::CopyAction,mime.data(),Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(view.viewport(),&move);
    if(!move.isAccepted())return 114;
    QDropEvent drop(pos,Qt::CopyAction,mime.data(),Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(view.viewport(),&drop);
    if(!drop.isAccepted())return 115;
    auto art=window.visibleArt(true);
    if(art.size()!=2||art[0].colour!=Qt::blue||!art[1].stroke||window.units().size()!=1||
       QLineF(symbols::boundsOf(art).center(),centre).length()>.001||QLineF(art[1].path.currentPosition(),centre+QPointF(35,-6)).length()>.001)return 109;
    window.undo(-1);if(window.state()!=prior)return 110;
    panel.erase();if(panel.tiles.count())return 111;
    panel.close();
}
