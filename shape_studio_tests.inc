{
    namespace ss=shapestudio;
    using ss::Primitive;
    auto rect=Primitive{ss::Rectangle,5,0}.build({10,10,40,30});
    auto second=rect.translated(20,0);
    material::Art parts{{rect,Qt::blue},{second,Qt::green}};
    for(int op=0;op<4;op++){
        auto path=ss::combine(parts,op);
        if(!curves::closed(path)||path.contains({20,20})!=(op!=1)||
           path.contains({40,20})!=(op==0||op==1)||path.contains({60,20})!=(op==0||op==3))return 490+op;
    }
    auto cutout=ss::combine({{rect,Qt::blue},{Primitive{ss::Ellipse}.build({20,15,20,20}),Qt::white}},2);
    if(cutout.contains({30,25})||!cutout.contains({12,12}))return 494;
    auto plot=window.prepareArt({{cutout,Qt::blue}},"",110,true,160);
    if(plot.isError()||plot.property("open").toInt()||plot.property("paths").toVariant().toList().size()!=2)return 495;
    QPainterPath openLine;openLine.moveTo(1,1);openLine.lineTo(12,20);
    try{ss::combine({{openLine,Qt::blue},{rect,Qt::red}},0);return 496;}catch(const QString &){}
    auto fileName=scratch.filePath("studio-presets.ini");
    symbols::Library library(fileName,nullptr);
    ss::Dialog studio(library,&window);
    auto &board=studio.board;
    studio.show();app.processEvents();board.fit();
    auto drag=[&](QPointF a,QPointF b){
        auto start=board.mapFromScene(a),end=board.mapFromScene(b);
        QMouseEvent press(QEvent::MouseButtonPress,start,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent move(QEvent::MouseMove,end,Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease,end,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        for(auto *e:{&press,&move,&release})app.sendEvent(board.viewport(),e);
    };
    studio.choose(ss::Rectangle);board.ink=QColor("#193955");drag({13,13},{147,97});
    studio.radius.setValue(9);
    if(board.model.objects.size()!=1||board.model.art().first().path.contains({14,14}))return 497;
    studio.choose(ss::Star);studio.sides.setValue(8);studio.inner.setValue(68);
    board.ink=QColor("#f4b545");drag({24,25},{84,85});
    studio.choose(ss::Ellipse);drag({41,42},{67,68});
    board.model.picked={1,2};studio.operation(2);
    if(board.model.objects.size()!=2||board.model.art()[1].path.contains({54,55}))return 498;
    studio.undo.click();if(board.model.objects.size()!=3)return 499;
    studio.redo.click();
    studio.choose(ss::Polygon);studio.sides.setValue(6);board.ink=QColor("#0da89e");studio.updateInk();
    drag({94,30},{133,80});studio.choose(ss::Select);
    studio.distance.setValue(3);
    if(!studio.apply.isEnabled()||board.offset.size()!=1)return 500;
    if(app.arguments().contains("--capture"))studio.grab().save("shape-studio.png");
    studio.apply.click();
    if(board.model.objects.size()!=3||board.model.art().last().path.boundingRect().width()<44)return 501;
    studio.layers.setCurrentRow(0,QItemSelectionModel::ClearAndSelect);
    if(!studio.radius.isEnabled()||studio.radius.value()!=9)return 502;
    studio.distance.setValue(-2);studio.keep.setChecked(true);studio.apply.click();
    if(board.model.objects.size()!=4||std::abs(board.model.art().last().path.boundingRect().width()-130)>.1)return 503;
    if(!library.saveArt("Badge",board.model.art()))return 504;
    symbols::Library copy(fileName,nullptr);
    if(copy.entries.last().name!="Badge"||copy.entries.last().art.size()!=4)return 505;
    studio.choose(ss::Freehand);studio.seal.setChecked(false);drag({10,5},{130,6});
    if(!board.model.art().last().stroke)return 506;
    studio.hide();
    printstudio::Dialog label(window.js,{},&window);
    label.drawShapes=[&](const material::Art &original){return material::Art{{original.first().path,Qt::green}};};
    printstudio::Layer icon{printstudio::Artwork,"",{5,5},10};icon.asset=sticker::vectors({{cutout,Qt::blue}});
    label.append(icon);label.typography.click();
    if(label.active().asset.art.first().colour!=Qt::green)return 507;
    label.history(false);
    if(label.active().asset.art.first().colour!=Qt::blue)return 508;
}
