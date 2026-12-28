symbols::Library *symbolsPanel=nullptr;
void placeSymbol(material::Art art,QString name,QPointF centre){
    if(art.isEmpty())return;
    auto box=symbols::boundsOf(art);
    auto sheet=scene.sceneRect();
    if(box.width()>sheet.width()+1e-6||box.height()>sheet.height()+1e-6)
        return warn("Reduce the symbol size or increase the sheet dimensions.");
    double left=qBound(sheet.left(),centre.x()-box.width()/2,qMax(sheet.left(),sheet.right()-box.width()));
    double top=qBound(sheet.top(),centre.y()-box.height()/2,qMax(sheet.top(),sheet.bottom()-box.height()));
    auto delta=QPointF(left,top)-box.topLeft();
    auto group=art.size()>1?QUuid::createUuid():QUuid();
    busy=true;scene.clearSelection();
    for(auto &part:art){
        auto *piece=add(part.path.translated(delta),name,part.colour);
        piece->centreline=part.stroke;piece->batch=group;
    }
    busy=false;commit();
}
void ensureSymbols(QString file={}){
    if(!symbolsPanel){
        symbolsPanel=new symbols::Library(file.isEmpty()?desktop::folder()+"/symbols.ini":file,this);
        symbolsPanel->selection=[this]{return visibleArt(true);};
        symbolsPanel->ink=[this]{return ink;};
        symbolsPanel->place=[this](material::Art art,QString name){
            placeSymbol(art,name,view.mapToScene(view.viewport()->rect().center()));
        };
        view.setAcceptDrops(true);view.viewport()->setAcceptDrops(true);
        view.symbolList=&symbolsPanel->tiles;
        view.placeSymbol=[this](QPointF centre){
            if(auto *e=symbolsPanel->current())placeSymbol(symbolsPanel->prepared(),e->name,centre);
        };
    }
}
void openSymbols(QString file={}){
    ensureSymbols(file);
    symbolsPanel->draw();symbolsPanel->show();symbolsPanel->raise();symbolsPanel->activateWindow();
}
