{
    QPainterPath chain;
    chain.moveTo(0,0);chain.cubicTo(2,0,6,0,10,0);chain.cubicTo(12,0,17,0,20,0);
    auto group=nodes::translate(chain,{0,3},{3,7});
    for(int k=0;k<7;++k)
        if(QPointF(group.elementAt(k))!=QPointF(chain.elementAt(k))+(k<5?QPointF(3,7):QPointF()))return 301;
    QPainterPath straight;straight.moveTo(1,2);straight.lineTo(21,2);
    auto bent=nodes::reshape(straight,nodes::nearest(straight,{11,2},1),{0,6});
    if(bent.elementCount()!=4||bent.pointAtPercent(.5)!=QPointF(11,8)||bent.currentPosition()!=QPointF(21,2))return 302;
    auto again=nodes::reshape(bent,nodes::nearest(bent,{11,8},1),{0,-3});
    if(QLineF(again.pointAtPercent(.5),{11,5}).length()>.001)return 303;
    auto smooth=chain;
    curves::move(smooth,4,{10,3},1);
    if(QPointF(smooth.elementAt(2))!=QPointF(10,-4))return 170;
    curves::move(smooth,4,{10,3},2);
    if(QPointF(smooth.elementAt(2))!=QPointF(10,-3))return 171;
    curves::move(smooth,3,{12,1},0);
    if(QPointF(smooth.elementAt(4))!=QPointF(12,4))return 172;
    auto pieces=curves::split(chain,3);
    if(pieces.size()!=2||curves::join(pieces[0],pieces[1].toReversed())!=chain)return 173;
    QPolygonF poly;poly<<QPointF(1,2)<<QPointF(3,2)<<QPointF(4,2)<<QPointF(6,2)<<QPointF(8,9);
    auto sketch=curves::sketch(poly,.1,0,false);
    if(sketch.elementCount()!=3||sketch.currentPosition()!=poly.last())return 174;
    if(!curves::closed(curves::sketch(poly,.1,2,true)))return 175;
    QPainterPath dense;dense.addPolygon(poly);
    if(curves::simplify(dense,.2)!=sketch)return 176;
    QPainterPath box;box.addRect(10,10,80,40);
    auto cut=curves::knife(box,{50,0},{50,60},2);
    if(cut.size()!=2||cut[0].boundingRect().width()!=39||cut[1].boundingRect().width()!=39)return 177;
    QPolygonF dab;dab<<QPointF(25,25);
    auto erased=curves::erase(box,dab,6);
    if(erased.contains({25,25})||!erased.contains({32,25}))return 178;
    auto inset=curves::offset(box,-2,Qt::RoundJoin,2);
    if(inset.boundingRect()!=QRectF(12,12,76,36))return 179;
    window.newDocument();
    window.add(box,"Rectangle");window.commit();
    auto before=window.state();
    QTimer::singleShot(70,&window,[&]{
        auto *dlg=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!dlg)return;
        auto *editor=dynamic_cast<Canvas*>(dlg->findChild<QGraphicsView*>());
        if(!editor){dlg->reject();return;}
        editor->click({40,5});editor->drag({60,55});editor->release({60,55});
        if(app.arguments().contains("--capture"))dlg->grab().save("knife.png");
        dlg->accept();
    });
    window.vectorTool(Studio::Tool::Knife);
    if(window.items().size()!=2)return 180;
    auto after=window.state();
    auto prepared=window.prepareArt(window.visibleArt(),"",420,false);
    if(prepared.isError()||prepared.property("open").toInt()!=0||
       prepared.property("paths").toVariant().toList().size()!=2)return 181;
    window.undo(-1);
    if(window.state()!=before)return 182;
    window.undo(1);
    if(window.state()!=after)return 183;
    auto file=scratch.filePath("knife.cutproj");
    if(!window.saveDocument(file))return 184;
    window.closeTab(window.activeTab);window.newDocument(file);
    if(window.state()!=after)return 185;
    window.newDocument();
    window.add(box,"Rectangle");window.commit();
    auto &canvas=window.view;
    canvas.original=box.boundingRect();canvas.startPoint=canvas.original.bottomRight();
    canvas.grip=2;canvas.dragGrip({170,90},true);canvas.grip=-1;
    canvas.applySelection(canvas.pendingTransform);
    if(window.bounds()!=QRectF(10,10,160,80))return 186;
    canvas.original=window.bounds();canvas.startPoint={90,0};
    canvas.grip=4;canvas.dragGrip({140,50},true);canvas.grip=-1;
    canvas.applySelection(canvas.pendingTransform);
    if(std::abs(window.bounds().width()-80)>.001||std::abs(window.bounds().height()-160)>.001)return 187;
    window.newDocument();
    QPainterPath ellipse;ellipse.addEllipse(20,30,110,75);
    auto shifted=nodes::translate(ellipse,{0,3},{10,2});
    if(!curves::closed(shifted)||nodes::incoming(shifted,0)!=12||
        QPointF(shifted.elementAt(11))!=QPointF(ellipse.elementAt(11))+QPointF(10,2))return 304;
    window.add(ellipse,"Ellipse");window.commit();
    bool nodeChecks=false;
    QTimer::singleShot(80,&window,[&]{
        auto *dlg=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!dlg)return;
        auto *editor=dynamic_cast<Canvas*>(dlg->findChild<QGraphicsView*>());
        if(!editor){dlg->reject();return;}
        auto pressButton=[&](QString name){
            for(auto *b:dlg->findChildren<QPushButton*>())if(b->text()==name&&b->isEnabled()){b->click();return true;}
            return false;
        };
        editor->click({10,15});editor->drag({140,110});editor->release({140,110});
        auto *nx=dlg->findChild<QDoubleSpinBox*>("nodeX");
        if(!nx){dlg->reject();return;}
        nx->setValue(135.125);
        nodeChecks=pressButton("Set position")&&pressButton("Undo")&&pressButton("Redo");
        editor->click({135.125,67.5});editor->release({135.125,67.5});
        nodeChecks=nodeChecks&&nx->value()==135.125&&pressButton("Undo");
        editor->click(ellipse.elementAt(1));editor->drag({145,107});editor->release({145,107});
        if(app.arguments().contains("--capture"))dlg->grab().save("nodes.png");
        dlg->accept();
    });
    window.editPath(false);
    if(!nodeChecks||QPointF(window.items().first()->path().elementAt(1))!=QPointF(145,107))return 188;
    auto nodeState=window.state();
    auto nodeFile=scratch.filePath("nodes.cutproj");
    if(!window.saveDocument(nodeFile))return 305;
    window.closeTab(window.activeTab);window.newDocument(nodeFile);
    auto nodePlan=window.prepareArt(window.visibleArt(),"",420,false);
    if(window.state()!=nodeState||nodePlan.isError()||nodePlan.property("open").toInt()!=0||
       nodePlan.property("paths").toVariant().toList().size()!=1)return 306;
}
