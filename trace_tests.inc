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
