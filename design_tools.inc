// Studio commands for vector design.
void labelDesigner(){
    labelsheet::Dialog dialog(this,desktop::folder()+"/label-sheets.ini");
    if(dialog.exec()!=QDialog::Accepted||dialog.batch.sheets.isEmpty())return;
    const auto &cut=dialog.batch.sheets[dialog.page.value()-1].cut;
    material::Sheet sheet;
    sheet.label=QString("Label outlines %1").arg(dialog.page.value());
    sheet.length=cut.mm.height();
    for(const auto &outline:cut.layers)sheet.art.append({outline.path,Qt::black,true});
    openLayoutPage(sheet,cut.mm.width());
}
void codeStudio(){
    codes::Dialog dialog(this);
    if(dialog.exec()!=QDialog::Accepted||dialog.canvas.art.path.isEmpty())return;
    scene.clearSelection();
    auto *item=add(dialog.canvas.art.path,dialog.kind.currentText(),Qt::black);
    item->setPos(10,10);commit();
}
void photoHalftone(){
    halftone::Dialog dialog(this,ink);
    if(dialog.exec()!=QDialog::Accepted||dialog.result.dots.isEmpty())return;
    scene.clearSelection();
    auto *art=add(dialog.result.dots,"Photo halftone",dialog.ink);
    art->setPos(10,10);commit();
}
void effects(int mode){
    auto selected=items(true);
    if(selected.size()!=1)return warn("Select one ungrouped path.");
    auto *source=selected.first();
    if(mode==2){
        if(source->locked||!source->isVisible()||!source->batch.isNull())return warn("Select one visible, unlocked, ungrouped shape.");
        if(source->layered()&&source->layers().size()!=1)return warn("Use To paths and select one layer first.");
        auto geometry=source->layered()?source->layers().first().path:source->path();
        stones::Dialog designer(this,source->mapToScene(geometry),ink);
        if(designer.exec()!=QDialog::Accepted||designer.model.points.isEmpty())return;
        scene.clearSelection();
        auto *layer=add(designer.model.output(),"Rhinestones",designer.board.colour);
        layer->stackBefore(source);source->hide();commit();return;
    }
    if(!requirePaths())return;
    const auto path=source->mapToScene(source->path());
    const QString name=QStringList{"Outline","Shadow"}.at(mode);
    QDialog dlg(this);dlg.resize(610,480);dlg.setWindowTitle(name);
    QVBoxLayout layout(&dlg);
    QGraphicsScene preview;
    QGraphicsView canvas(&preview);canvas.setRenderHint(QPainter::Antialiasing);
    layout.addWidget(&canvas);
    QFormLayout form;layout.addLayout(&form);
    QDoubleSpinBox a,b;
    for(auto *field:{&a,&b}){
        field->setRange(mode==1?-500:0,500);field->setSuffix(" mm");field->setValue(3);
    }
    if(mode!=1)a.setMinimum(.1);
    form.addRow(mode==0?"Outer width":"Horizontal offset",&a);
    if(mode)form.addRow("Vertical offset",&b);
    QColor colour("#213756");
    QPushButton swatch("Change colour");
    form.addRow("Vinyl",&swatch);
    QLabel note;layout.addWidget(&note);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    layout.addWidget(&buttons);
    connect(&buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
    QPainterPath result;
    auto updatePreview=[&]{
        if(mode==1)result=path.translated(a.value(),b.value());
        else{
            QPainterPathStroker pen;pen.setWidth(a.value()*2);pen.setJoinStyle(Qt::RoundJoin);
            result=path.united(pen.createStroke(path));
        }
        preview.clear();
        preview.addPath(result,QPen(QColor("#31475c"),0),colour);
        preview.addPath(path,QPen(Qt::gray,0,Qt::DashLine),source->brush());
        preview.setSceneRect(preview.itemsBoundingRect().adjusted(-3,-3,3,3));
        canvas.fitInView(preview.sceneRect(),Qt::KeepAspectRatio);
        bool valid=!result.isEmpty()&&(mode!=1||a.value()!=0||b.value()!=0);
        buttons.button(QDialogButtonBox::Ok)->setEnabled(valid);
        note.setText(!valid?"No usable result. Adjust settings or simplify the path.":
            QString("Separate backing layer   /   %1").arg(colour.name()));
    };
    for(auto *field:{&a,&b})connect(field,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dlg,updatePreview);
    connect(&swatch,&QPushButton::clicked,&dlg,[&]{
        auto value=QColorDialog::getColor(colour,&dlg);
        if(value.isValid()){colour=value;updatePreview();}
    });
    QTimer::singleShot(0,&dlg,updatePreview);
    if(dlg.exec()!=QDialog::Accepted||result.isEmpty())return;
    scene.clearSelection();
    auto *layer=add(result,name,colour);layer->stackBefore(source);
    commit();
}

void groupSelection(bool group){
    auto selected=items(true);
    if(group&&selected.size()<2)return warn("Select two or more objects.");
    auto id=group?QUuid::createUuid():QUuid();
    for(auto *i:selected)i->batch=id;
    commit();
}
void lockSelection(bool on){
    auto selected=on?items(true):items();
    scene.clearSelection();
    for(auto *i:selected)i->lock(on);
    commit();
}
#include "symbol_tools.inc"
material::Art shapeStudio(QWidget *owner,bool forLabel=false,material::Art source={}){
    ensureSymbols();
    shapestudio::Dialog editor(*symbolsPanel,owner);
    if(!source.isEmpty()){
        auto shift=editor.board.page.center()-symbols::boundsOf(source).center();
        for(auto &part:source)part.path.translate(shift);
        editor.board.insert(source);editor.board.past.clear();editor.refresh();
        editor.finish.setText("Update artwork");
    }
    editor.editNodes=[&editor](QPainterPath &p,QVector<QPainterPath> &pieces){
        return nodes::edit(&editor,p,pieces);
    };
    editor.validate=[this,forLabel](const material::Art &art){
        if(forLabel){
            auto source=sticker::vectors(art);
            if(!source.error.isEmpty())throw source.error;
        }else{
            auto b=symbols::boundsOf(art);
            if(b.width()>scene.sceneRect().width()||b.height()>scene.sceneRect().height())
                throw QString("Artwork exceeds the current sheet dimensions.");
        }
    };
    if(editor.exec()!=QDialog::Accepted)return {};
    return editor.board.model.art();
}
void designTools(){
    auto *menu=menuBar()->addMenu("&Design");
    menu->addAction("Shape && Vector Studio...",this,[this]{
        auto art=shapeStudio(this);
        if(!art.isEmpty())placeSymbol(art,"Vector artwork",view.mapToScene(view.viewport()->rect().center()));
    });
    menu->addAction("Precision drawing...",this,[this]{precisionDrawing();},QKeySequence("Ctrl+Alt+D"));
    menu->addAction("Sign designer...",this,[this]{signDesigner();},QKeySequence("Ctrl+Alt+S"));
    menu->addAction("New sign...",this,[this]{signDesigner(true);});
    menu->addAction("Shape and symbol library...",this,[this]{openSymbols();},QKeySequence("Ctrl+Alt+B"));
    auto *library=menu->addMenu("Shapes and symbols");
    QStringList names={"Heart","Arrow","Rounded rectangle","Triangle","Pentagon","Hexagon","Octagon","Star","Spark","Seal"};
    for(int k=0;k<names.size();k++){
        auto p=design::symbol(k);
        QPixmap icon(48,48);icon.fill(Qt::transparent);
        QPainter painter(&icon);painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(4,4);painter.scale(.4,.4);
        painter.fillPath(p,QColor("#137b80"));painter.end();
        QString name=names[k];
        library->addAction(QIcon(icon),name,this,[this,p,name]{place(p,name);});
    }
    menu->addAction("Text along path...",this,[this]{editText(true);});
    menu->addAction("Outline...",this,[this]{effects(0);});
    menu->addAction("Shadow...",this,[this]{effects(1);});
    menu->addAction("Print && Cut Studio...",this,[this]{
        printstudio::Dialog designer(js,visibleArt(),this);
        designer.traceRaster=[this,&designer](QImage image){
            const QSizeF pixels=image.size();
            if(qMax(image.width(),image.height())>1200)
                image=image.scaled(image.size().scaled(1200,1200,Qt::KeepAspectRatio).expandedTo({1,1}),
                                   Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
            tracing::Dialog dialog(image,ink,script(":/engine.js"),&designer);
            dialog.geometry.setEnabled(false);dialog.lineArt.hide();dialog.automatic.click();
            dialog.actions.button(QDialogButtonBox::Ok)->setText("Use vector artwork");
            dialog.actions.button(QDialogButtonBox::Ok)->setMinimumWidth(150);
            if(dialog.exec()!=QDialog::Accepted)return material::Art{};
            material::Art art;
            auto restore=QTransform::fromScale(pixels.width()/image.width(),pixels.height()/image.height());
            for(auto &layer:dialog.output.layers)art.append({restore.map(layer.path),layer.colour});
            return art;
        };
        designer.drawShapes=[this,&designer](const material::Art &source){return shapeStudio(&designer,true,source);};
        designer.arrange=[this](const sticker::Source &label){printCut(&label);};
        designer.exec();
    });
    menu->addAction("Label Designer...",this,[this]{labelDesigner();});
    menu->addAction("QR Code and Barcode Studio...",this,[this]{codeStudio();});
    menu->addAction("Image Tracing Studio...",this,[this]{importArt(true);});
    menu->addAction("Photo Halftone...",this,[this]{photoHalftone();});
    menu->addAction("Rhinestones...",this,[this]{effects(2);});
    menu->addSeparator();
    menu->addAction("Copy",this,[this]{copySelection();},QKeySequence("Ctrl+C"));
    menu->addAction("Cut",this,[this]{cutSelection();},QKeySequence("Ctrl+X"));
    menu->addAction("Paste",this,[this]{pasteSelection();},QKeySequence("Ctrl+V"));
    menu->addSeparator();
    menu->addAction("Group",this,[this]{groupSelection(true);},QKeySequence("Ctrl+G"));
    menu->addAction("Ungroup",this,[this]{groupSelection(false);},QKeySequence("Ctrl+Shift+G"));
    menu->addAction("Lock selection",this,[this]{lockSelection(true);},QKeySequence("Ctrl+L"));
    menu->addAction("Unlock all",this,[this]{lockSelection(false);},QKeySequence("Ctrl+Shift+L"));
    auto *spacing=menu->addMenu("Distribute");
    for(int axis:{0,1})for(bool gaps:{true,false}){
        QString title=axis?"Vertical":"Horizontal";
        spacing->addAction(title+(gaps?" gaps":" centres"),this,[this,axis,gaps]{distribute(axis,gaps);});
    }

    auto *bars=menuBar()->addMenu("&Toolbars");
    const bool testing=qApp->arguments().contains("--test");
    for(auto *bar:findChildren<QToolBar*>(QString(),Qt::FindDirectChildrenOnly)){
        if(bar->objectName().isEmpty())bar->setObjectName(bar->windowTitle());
        bar->setMovable(true);bar->setFloatable(false);
        bars->addAction(bar->toggleViewAction());
    }
    bars->addSeparator();
    for(auto *dock:findChildren<QDockWidget*>())bars->addAction(dock->toggleViewAction());
    factoryLayout=saveState(30);
    bars->addSeparator();
    bars->addAction("Reset layout",this,[this]{switchWorkspace(workspaceIndex,true);});
    if(!testing){
        QSettings settings(desktop::folder()+"/preferences.ini",QSettings::IniFormat);
        if(restoreState(settings.value("layout").toByteArray(),11))layouts[0]=saveState(30);
    }
}
void closeEvent(QCloseEvent *event) override{
    if(!testingUI()&&activeTab>=0){
        int original=activeTab;
        for(int i=0;i<documents.size();++i){
            if(i!=activeTab&&documents[i].index>=0&&documents[i].stack[documents[i].index]==documents[i].saved)continue;
            activate(i);
            if(!canClose()){event->ignore();return;}
        }
        activate(original);
        finishSession();
    }
    if(!qApp->arguments().contains("--test")){
        saveWorkspaces();
    }
    QMainWindow::closeEvent(event);
}
