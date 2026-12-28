{
    using namespace tracing;
    QImage badge(64,48,QImage::Format_ARGB32);
    QColor paper("#d2c69e"),teal("#16706a");
    badge.fill(paper);
    {
        QPainter p(&badge);p.fillRect(10,8,40,30,teal);
        p.fillRect(18,16,10,10,paper);p.fillRect(56,20,2,2,teal);
    }
    Settings options;options.colours=3;options.ignoreWhite=false;
    options.background=1;options.noise=5;options.range=0;
    auto masked=run(js,badge,options);
    if(masked.removed!=paper||masked.backgroundPixels!=64*48-40*30-4||masked.layers.size()!=2)return 210;
    options.background=3;
    auto global=run(js,badge,options);
    if(global.layers.size()!=1||global.backgroundPixels!=masked.backgroundPixels+100)return 224;
    options.background=2;options.sample=paper;
    auto keyed=run(js,badge,options);
    if(keyed.layers.size()!=1||keyed.contours!=2||keyed.layers.first().path.contains(QPointF(20,19)))return 211;
    options.isolate=true;options.background=0;options.sample=teal;
    if(run(js,badge,options).layers.size()!=1)return 212;
    options=Settings();options.centreline=true;
    QImage stroke(80,48,QImage::Format_ARGB32);stroke.fill(Qt::white);
    {QPainter p(&stroke);p.fillRect(6,21,65,7,Qt::black);}
    auto single=run(js,stroke,options);
    if(single.open!=1||single.contours!=1||single.nodes!=2||
       single.layers.first().path.boundingRect().width()<55)return 213;
    stroke.fill(Qt::white);
    {QPainter p(&stroke);p.fillRect(0,20,72,1,Qt::black);p.fillRect(24,0,1,40,Qt::black);}
    auto cross=run(js,stroke,options);
    if(cross.contours!=4||cross.open!=4||cross.nodes!=8)return 214;
    stroke.fill(Qt::white);
    {QPainter p(&stroke);p.setPen(QPen(Qt::black,5));p.drawRect(12,8,46,28);}
    auto ring=run(js,stroke,options);
    if(ring.open||ring.contours!=1||!ring.layers.first().path.contains(QPointF(30,20)))return 215;
    QPolygonF corner;
    corner<<QPointF(1,1)<<QPointF(2,1)<<QPointF(2,2);
    options.smoothing=3;options.corner=70;options.tolerance=3;
    if(finish(corner,options)!=corner)return 216;
    options.corner=120;
    if(finish(corner,options)==corner)return 217;

    window.newDocument();window.insertTrace(cross,.5);
    auto traceFile=scratch.filePath("pen.cutproj");
    if(!window.saveDocument(traceFile))return 218;
    window.closeTab(window.activeTab);window.newDocument(traceFile);
    if(window.items().size()!=1||!window.items().first()->centreline)return 219;
    auto job=window.prepareArt(window.visibleArt(),"",420,false);
    if(job.isError()||job.property("open").toInt()!=4||job.property("hpgl").toString().count("PD")!=4)return 220;
    QImage stripes(320,230,QImage::Format_ARGB32);stripes.fill(QColor("#f9edcf"));
    {
        QPainter p(&stripes);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(teal,12,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        QPainterPath path;path.moveTo(30,153);path.cubicTo(72,126,110,30,82,53);
        path.cubicTo(50,79,51,202,125,151);
        path.cubicTo(165,122,188,61,150,85);
        path.cubicTo(105,114,140,186,190,149);
        path.cubicTo(214,132,286,21,250,42);
        path.cubicTo(210,65,203,208,290,140);p.drawPath(path);
        p.setPen(QPen(QColor("#c25631"),7,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(56,195,270,179);
    }
    auto path=scratch.filePath("tracing.ini");
    tracing::Dialog dialog(stripes,Qt::black,script(":/engine.js"),&window,path);
    dialog.show();app.processEvents();
    dialog.original.pick({56,195});
    if(dialog.mode.currentIndex()!=2||dialog.sample.name()!="#c25631")return 221;
    dialog.mode.setCurrentIndex(1);dialog.background.setCurrentIndex(3);
    dialog.geometry.setCurrentIndex(1);dialog.colours.setValue(2);dialog.noise.setValue(12);
    dialog.range.setValue(65);dialog.corner.setValue(75);dialog.smoothing.setValue(2);
    auto saved=dialog.preset();
    {QSettings settings(path,QSettings::IniFormat);settings.setValue("styles/Two inks",saved);}
    dialog.mode.setCurrentIndex(0);dialog.widthMM.setValue(135);
    dialog.reload("Two inks");dialog.loadPreset();
    if(dialog.preset()!=saved||dialog.widthMM.value()!=135)return 222;
    QElapsedTimer timer;timer.start();
    while((dialog.working||dialog.dirty)&&timer.elapsed()<12000){
        app.processEvents();QThread::msleep(5);
    }
    if(dialog.output.layers.size()!=2||!dialog.output.centreline||!dialog.output.open||
        !dialog.actions.button(QDialogButtonBox::Ok)->isEnabled())return 223;
    for(const auto &layer:dialog.output.layers)if(layer.colour.red()>layer.colour.green()&&layer.colour.blue()>120)return 225;
    if(app.arguments().contains("--capture"))dialog.grab().save("centreline.png");
    dialog.overlay.setChecked(true);
    if(dialog.after.items().size()!=3)return 226;
    dialog.close();
}
{
    using namespace tracing;
    QImage tile(100,60,QImage::Format_ARGB32);tile.fill(Qt::white);
    QColor red("#d94839"),blue("#204360"),orange("#f59630");
    {
        QPainter p(&tile);
        p.fillRect(10,10,40,40,red);p.fillRect(50,10,40,40,blue);
        p.fillRect(20,20,10,10,Qt::white);p.fillRect(5,5,1,1,blue);
    }
    Settings s;s.colours=4;s.background=3;s.noise=3;s.tolerance=0;
    s.assignments.insert(red.rgb(),orange);s.assignments.insert(blue.rgb(),orange);
    auto joined=run(js,tile,s);
    if(joined.layers.size()!=1||joined.contours!=2||joined.layers[0].colour!=orange||
       joined.layers[0].path.contains({25,25})||!joined.layers[0].path.contains({50,30}))return 239;
    auto plot=window.prepareArt({{joined.layers[0].path,orange}},orange.name(),100,true,100);
    if(plot.isError()||plot.property("open").toInt()||plot.property("paths").toVariant().toList().size()!=2)return 240;
    s.assignments.insert(blue.rgb(),QColor());
    auto partial=run(js,tile,s);
    if(partial.layers.size()!=1||partial.layers.first().path.boundingRect().right()!=50)return 241;
    s.assignments.insert(red.rgb(),QColor());
    auto empty=run(js,tile,s);
    if(empty.error.isEmpty()||empty.detected.size()!=2||!empty.layers.isEmpty())return 242;
    QPolygonF line;line<<QPointF(0,0)<<QPointF(10,0)<<QPointF(20,5)<<QPointF(20,20);
    s.curves=true;s.tolerance=.6;
    QPainterPath curve;appendContour(curve,line,s);
    if(curve.currentPosition()!=line.last()||curve.elementCount()<=line.size()||!curve.elementAt(2).isCurveTo())return 243;
    QImage logo(400,370,QImage::Format_ARGB32);logo.fill(QColor("#faf5e9"));
    {
        QPainter p(&logo);p.setPen(Qt::NoPen);
        p.setBrush(orange);p.drawEllipse(231,50,100,100);
        auto fill=[&](QColor colour,std::initializer_list<QPointF> points){
            QPolygonF poly;for(auto point:points)poly<<point;
            p.setBrush(colour);p.drawPolygon(poly);
        };
        fill(blue,{{197,31},{197,230},{59,230}});
        fill(red,{{209,110},{308,230},{209,230}});
        fill(blue,{{43,242},{358,242},{311,288},{88,288}});
        for(int x:{133,200,267}){p.setBrush(Qt::white);p.drawEllipse(x-10,255,20,20);}
        p.setPen(QPen(QColor("#07817c"),13,Qt::SolidLine,Qt::RoundCap));
        QPainterPath wave;wave.moveTo(52,316);
        for(int i=0;i<4;++i)wave.cubicTo(74+i*74,287,104+i*74,345,126+i*74,316);
        p.drawPath(wave);p.fillRect(20,55,2,2,red);
    }
    tracing::Dialog editor(logo,Qt::black,script(":/engine.js"),&window,scratch.filePath("logo.ini"));
    editor.show();editor.automatic.click();
    auto settle=[&]{
        QElapsedTimer timer;timer.start();
        while((editor.working||editor.dirty)&&timer.elapsed()<12000){app.processEvents();QThread::msleep(5);}
        app.processEvents();return !editor.working&&!editor.dirty;
    };
    if(!settle()||editor.output.layers.size()!=5||editor.output.open||editor.detected.count()!=5)return 244;
    for(auto &layer:editor.output.layers){
        if(layer.colour==blue&&!layer.path.contains(QPointF(194,227)))return 249;
        if(layer.colour==red&&!layer.path.contains(QPointF(212,227)))return 250;
    }
    if(app.arguments().contains("--capture"))editor.grab().save("separations.png");
    editor.compare.setChecked(true);editor.nodes.setChecked(true);editor.split.setValue(38);
    app.processEvents();
    if(!editor.original.isHidden()||editor.preview.anchors.isEmpty()||editor.preview.split!=38)return 516;
    if(app.arguments().contains("--capture"))editor.grab().save("trace-studio.png");
    editor.compare.setChecked(false);editor.nodes.setChecked(false);
    editor.widthMM.setValue(160);
    if(!editor.passes.isEnabled()||!editor.svg.isEnabled())return 517;
    auto page=editor.page(false);
    if(page.mm!=QSizeF(160,148)||page.layers.size()!=5)return 518;
    auto directory=exportPasses(page,scratch.path());
    auto files=QDir(directory).entryList({"*.svg"},QDir::Files);
    if(files.size()!=6)return 519;
    for(auto name:files){
        QFile file(directory+"/"+name);if(!file.open(QIODevice::ReadOnly))return 520;
        auto data=file.readAll();
        if(!data.contains("viewBox=\"0 0 160 148\"")||data.contains("<image")||
           data.count("<path ")!=(name=="all-colours.svg"?5:1))return 521;
    }
    editor.passView.setCurrentIndex(1);
    auto selectedPage=editor.page(true);
    if(selectedPage.layers.size()!=1||selectedPage.mm!=page.mm||
       selectedPage.layers.first().path!=page.layers.first().path)return 522;
    if(editor.after.items().size()!=1||editor.output.layers.size()!=5)return 247;
    editor.passView.setCurrentIndex(0);
    editor.assign(QColor());
    if(editor.actions.button(QDialogButtonBox::Ok)->isEnabled()||!settle()||editor.output.layers.size()!=4)return 245;
    editor.resetInks.click();
    if(editor.svg.isEnabled()||editor.passes.isEnabled())return 523;
    if(!settle()||editor.output.layers.size()!=5)return 246;
    editor.mono.click();
    if(!settle()||editor.output.layers.size()!=1||editor.output.centreline||editor.passes.isEnabled())return 524;
    editor.close();
    QFuture<tracing::Result> pending;
    {
        tracing::Dialog closing(logo,Qt::black,script(":/engine.js"),&window,scratch.filePath("close.ini"));
        closing.automatic.click();closing.start();pending=closing.worker.future();
        closing.close();
    }
    pending.waitForFinished();
    if(pending.result().layers.size()!=5)return 248;
}
