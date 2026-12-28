void replacePieces(Shape *source,const QVector<QPainterPath> &pieces,QString name){
    scene.clearSelection();
    for(const auto &p:pieces){
        auto *part=add(p,name,source->brush().color());part->stackBefore(source);
    }
    delete source;commit();
}
void joinPaths(){
    if(!requirePaths())return;
    auto list=items(true);
    if(list.size()!=2)return warn("Select two open paths.");
    auto *a=list.first(),*b=list.last();
    if(a->brush()!=b->brush()||!a->batch.isNull()||!b->batch.isNull())
        return warn("Ungroup both paths and use the same vinyl colour.");
    auto result=curves::join(a->mapToScene(a->path()),b->mapToScene(b->path()));
    if(result.isEmpty())return warn("Each object must be a single open contour.");
    a->setPath(result);a->setPos(0,0);a->setData(0,"Joined path");delete b;commit();
}
enum class Tool { Freehand,Knife,Eraser,Reduce,Offset };
void vectorTool(Tool tool){
    bool drawing=tool==Tool::Freehand,knife=tool==Tool::Knife,erase=tool==Tool::Eraser;
    bool reduce=tool==Tool::Reduce,offset=tool==Tool::Offset;
    auto selected=items(true);
    if(!drawing&&(selected.isEmpty()||(!offset&&selected.size()!=1)))
        return warn(offset?"Select paths first.":"Select one path.");
    if(!drawing&&!requirePaths())return;
    QVector<QPainterPath> source,output;
    if(!drawing)for(auto *i:selected)source<<i->mapToScene(i->path());
    if((knife||erase)&&!curves::closed(source.first()))return warn("Choose a closed shape for this tool.");
    QDialog dlg(this);dlg.resize(835,595);
    QString name=QStringList{"Freehand","Knife","Eraser","Reduce nodes","Offset"}.at(int(tool));
    dlg.setWindowTitle(name);
    QVBoxLayout layout(&dlg);
    QLabel hint(drawing?"Drag to draw a stroke. Draw again to replace it.":
        knife?"Drag a straight cut. The line extends through the entire shape.":
        erase?"Drag across the areas to remove. Release to preview each stroke.":
        reduce?"Increase tolerance to remove more nodes. Check small details before applying.":
        "Positive values expand. Negative values inset closed shapes.");
    layout.addWidget(&hint);
    QHBoxLayout row;layout.addLayout(&row);
    QDoubleSpinBox amount,limit;
    amount.setDecimals(2);amount.setSuffix(" mm");amount.setSingleStep(.1);
    amount.setRange(offset?-100.:(knife?.05:.01),100);
    amount.setValue(knife?.2:erase?5:offset?2:.25);
    amount.setPrefix(knife?"Gap  ":erase?"Diameter  ":offset?"Distance  ":"Tolerance  ");
    row.addWidget(&amount);
    QSpinBox smoothing;smoothing.setPrefix("Smoothing  ");smoothing.setRange(0,3);smoothing.setValue(1);
    QCheckBox closed("Close contour"),copy("Keep original");
    QComboBox join;join.addItems({"Round corners","Bevel corners","Mitre corners"});
    limit.setPrefix("Mitre limit  ");limit.setRange(1,20);limit.setValue(2);limit.setEnabled(false);
    if(drawing){row.addWidget(&smoothing);row.addWidget(&closed);}
    if(offset){row.addWidget(&join);row.addWidget(&limit);row.addWidget(&copy);}
    row.addStretch();
    QPushButton reset("Clear strokes");
    if(erase||knife||drawing)row.addWidget(&reset);
    QGraphicsScene local;Canvas editor(&local);editor.changed=[]{};
    editor.setRenderHint(QPainter::Antialiasing);
    editor.setBackgroundBrush(QColor("#edf2f7"));layout.addWidget(&editor,1);
    QRectF area=drawing?scene.sceneRect():bounds();
    double pad=qMax(3.,qMax(area.width(),area.height())*.12);
    local.setSceneRect(area.adjusted(-pad,-pad,pad,pad));
    QLabel note;layout.addWidget(&note);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout.addWidget(&buttons);
    connect(&buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
    QPolygonF trail;
    QVector<QPolygonF> strokes;
    QGraphicsPathItem *ghost=nullptr;
    auto preview=[&]{
        local.clear();output.clear();ghost=nullptr;
        local.addRect(scene.sceneRect(),QPen(Qt::lightGray,0),Qt::white);
        for(auto p:source)local.addPath(p,QPen(QColor("#8d9eae"),0,Qt::DashLine));
        if(drawing)output<<curves::sketch(trail,amount.value(),smoothing.value(),closed.isChecked());
        if(knife&&trail.size()>1)output=curves::knife(source.first(),trail.first(),trail.last(),amount.value());
        if(erase){
            auto p=source.first();
            for(const auto &stroke:strokes)p=curves::erase(p,stroke,amount.value());
            if(!strokes.isEmpty()&&p!=source.first())output<<p;
        }
        if(reduce)output<<curves::simplify(source.first(),amount.value());
        if(offset){
            limit.setEnabled(join.currentIndex()==2);
            Qt::PenJoinStyle styles[]={Qt::RoundJoin,Qt::BevelJoin,Qt::MiterJoin};
            for(const auto &p:source)output<<curves::offset(p,amount.value(),styles[join.currentIndex()],limit.value());
        }
        bool valid=!output.isEmpty()&&(!offset||amount.value()!=0);
        int nodes=0;
        QRectF fit=area;
        for(const auto &p:output){
            if(p.isEmpty())valid=false;
            nodes+=p.elementCount();fit|=p.boundingRect();
            local.addPath(p,QPen(QColor("#00665f"),0),curves::closed(p)?QBrush(QColor(0,164,146,65)):QBrush(Qt::NoBrush));
        }
        if(offset){
            local.setSceneRect(fit.adjusted(-pad,-pad,pad,pad));
            editor.fitInView(local.sceneRect(),Qt::KeepAspectRatio);
        }
        if(reduce&&nodes>=source.first().elementCount())valid=false;
        buttons.button(QDialogButtonBox::Ok)->setEnabled(valid);
        note.setText(valid?(reduce?QString("%1 → %2 path elements").arg(source.first().elementCount()).arg(nodes):
            QString("%1 objects   /   %2 path elements").arg(output.size()).arg(nodes)):
            reduce?"No reduction at this tolerance.":"No usable result yet. Adjust the settings or stroke.");
    };
    for(auto *field:{&amount,&limit})connect(field,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dlg,preview);
    connect(&join,QOverload<int>::of(&QComboBox::currentIndexChanged),&dlg,preview);
    connect(&smoothing,QOverload<int>::of(&QSpinBox::valueChanged),&dlg,preview);
    connect(&closed,&QCheckBox::toggled,&dlg,preview);
    connect(&reset,&QPushButton::clicked,&dlg,[&]{strokes.clear();trail.clear();preview();});
    if(drawing||knife||erase){
        editor.setCursor(Qt::CrossCursor);
        editor.click=[&](QPointF p){
            trail.clear();trail<<p;
            ghost=local.addPath(QPainterPath(),QPen(QColor("#d75c3c"),erase?amount.value():0,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        };
        editor.drag=[&](QPointF p){
            if(!ghost||trail.isEmpty())return;
            if(knife&&trail.size()==2)trail.last()=p;
            else if(trail.size()<12000&&QLineF(trail.last(),p).length()>.001)trail<<p;
            QPainterPath track;track.addPolygon(trail);ghost->setPath(track);
        };
        editor.release=[&](QPointF p){
            editor.drag(p);
            if(erase)strokes<<trail;
            preview();
        };
    }
    preview();
    QTimer::singleShot(0,&dlg,[&]{editor.fitInView(local.sceneRect(),Qt::KeepAspectRatio);});
    if(dlg.exec()!=QDialog::Accepted||!buttons.button(QDialogButtonBox::Ok)->isEnabled())return;
    if(drawing){scene.clearSelection();add(output.first(),name);commit();return;}
    if(knife)return replacePieces(selected.first(),output,"Knife piece");
    if(copy.isChecked())scene.clearSelection();
    for(int i=0;i<selected.size();++i){
        auto *item=selected[i];
        if(copy.isChecked())add(output[i],name,item->brush().color())->stackBefore(item);
        else {item->setPos(0,0);item->setPath(output[i]);}
    }
    commit();
}
void shapeBuilder(){
    auto selected=items(true);
    if(!requirePaths())return;
    builder::Faces input;
    for(auto *item:selected){
        if(!item->isVisible()||item->locked||!item->batch.isNull()||item->centreline)
            return warn("Select visible, unlocked, ungrouped filled paths.");
        input.append({item->mapToScene(item->path()),item->brush().color()});
    }
    QString error;
    auto cells=builder::divide(input,error);
    if(!error.isEmpty())return warn(error);
    builder::Dialog dialog(this,cells,ink);
    if(dialog.exec()!=QDialog::Accepted)return;
    scene.clearSelection();
    for(const auto &face:dialog.view.cells)if(face.colour.isValid()){
        auto *part=add(face.path,"Built shape",face.colour);
        part->stackBefore(face.layer<0?selected.last():selected[face.layer]);
    }
    qDeleteAll(selected);
    commit();
}
void stencilMaker(){
    auto selected=items(true);
    if(selected.isEmpty())return warn("Select lettering or closed shapes first.");
    auto colour=selected.first()->brush().color();
    QVector<QPainterPath> paths;
    for(auto *item:selected){
        if(item->locked||!item->isVisible()||!item->batch.isNull()||item->centreline)
            return warn("Select visible, ungrouped filled shapes.");
        if(item->layered()&&item->layers().size()!=1)
            return warn("Use To paths and select one colour layer first.");
        if(item->brush().color()!=colour)return warn("Make a separate stencil for each vinyl colour.");
        auto path=item->layered()?item->layers().first().path:item->path();
        paths<<item->mapToScene(path);
    }
    QString error;
    auto source=stencil::artwork(paths,error);
    if(!error.isEmpty())return warn(error);
    stencil::Dialog dialog(this,source);
    if(dialog.exec()!=QDialog::Accepted)return;
    scene.clearSelection();
    auto *part=add(dialog.view.result,"Stencil",colour);
    part->stackBefore(selected.last());qDeleteAll(selected);commit();
}
void pathTools(){
    auto *menu=menuBar()->addMenu("&Path");
    menu->addAction("Stencil Maker...",this,[this]{stencilMaker();});
    menu->addAction("Shape Builder...",this,[this]{shapeBuilder();});
    menu->addAction("Vector cleanup...",this,[this]{cleanupVectors();},QKeySequence("Ctrl+Alt+V"));
    menu->addAction("Quick prepare for cutting",this,[this]{cleanupVectors(true);});
    menu->addAction("Three-click pen...",this,[this]{classicPen();});
    menu->addAction("Freehand...",this,[this]{vectorTool(Tool::Freehand);},QKeySequence("Ctrl+Shift+F"));
    menu->addAction("Nodes and break...",this,[this]{editPath(false);});
    menu->addAction("Join nearest endpoints",this,[this]{joinPaths();},QKeySequence("Ctrl+Shift+J"));
    menu->addAction("Reduce nodes...",this,[this]{vectorTool(Tool::Reduce);});
    menu->addSeparator();
    menu->addAction("Knife...",this,[this]{vectorTool(Tool::Knife);});
    menu->addAction("Eraser...",this,[this]{vectorTool(Tool::Eraser);});
    menu->addAction("Offset...",this,[this]{vectorTool(Tool::Offset);});
}
