{
    using namespace exporting;
    try{
        window.newDocument();
        const QColor teal("#087870"),orange("#ef672f");
        QPainterPath ring;ring.addEllipse(10,10,40,40);ring.addEllipse(20,20,20,20);
        auto *first=window.add(ring,"Ring",teal);
        QPainterPath mark;mark.moveTo(60,45);mark.lineTo(75,15);mark.lineTo(90,45);mark.closeSubpath();
        window.add(mark,"Mark",orange,false);
        QPainterPath line;line.moveTo(60,52);line.cubicTo(70,44,80,59,90,52);
        window.add(line,"Open",teal,false);
        auto *hidden=window.add(ring,"Hidden",Qt::black,false);hidden->hide();
        window.commit();
        auto initial=window.state();
        auto art=window.artworkForExport(false);
        if(!first->isSelected()||window.artworkForExport(true).size()!=1||art.size()!=3||
            !art.last().stroke||art.first().stroke)return 230;
        Layers strokes;append(strokes,ring,teal,true);
        if(strokes.size()!=1||!strokes.first().stroke)return 245;
        auto page=compose(art,QRectF(0,0,100,60),QSizeF(100,60));
        if(page.colours().size()!=2||page.separate(orange.name()).layers[0].path.boundingRect()!=mark.boundingRect())return 231;
        auto twice=compose(art,QRectF(0,0,100,60),QSizeF(200,120));
        if(twice.layers.first().path.boundingRect()!=QRectF(20,20,80,80))return 232;
        auto list=fileList(page,{Svg,Dxf,Pdf,Eps,Png},2,"Vinyl","{project}-{index}-{colour}",254);
        if(list.size()!=15||list.first().name!="Vinyl-01-all.svg"||list.last().name!="Vinyl-03-ef672f.png")return 233;
        auto folder=batch(scratch.path(),page,list,254);
        if(QDir(folder).entryList(QDir::Files).size()!=15)return 234;
        auto read=[&](QString name){
            QFile f(folder+"/"+name);if(!f.open(QIODevice::ReadOnly))return QByteArray();
            return f.readAll();
        };
        auto bytes=read("Vinyl-01-all.svg");
        if(!bytes.contains("width=\"100mm\"")||!bytes.contains("fill-rule=\"evenodd\"")||
           !bytes.contains("fill=\"none\"")||!bytes.contains("C"))return 235;
        std::unique_ptr<NSVGimage,decltype(&nsvgDelete)> loaded(nsvgParse(bytes.data(),"mm",96),nsvgDelete);
        if(!loaded||!loaded->shapes||std::abs(loaded->width*25.4/96.-100.)>.01)return 236;
        auto drawing=read("Vinyl-01-all.dxf");
        if(!drawing.contains("TABLE\r\n2\r\nLAYER\r\n5\r\n2\r\n"))return 244;
        auto cad=artwork::dxf(drawing);
        if(!cad.error.isEmpty()||cad.unitless||cad.mm!=1||cad.paths.size()!=4||
           cad.paths.last().currentPosition()!=QPointF(90,8)||cad.paths.first().boundingRect()!=QRectF(10,10,40,40))return 237;
        QImage png(folder+"/Vinyl-01-all.png"),one(folder+"/Vinyl-03-ef672f.png");
        if(png.size()!=QSize(1000,600)||png.pixelColor(300,300).alpha()!=0||
           png.pixelColor(150,300)!=teal||png.pixelColor(750,300)!=orange||
           one.pixelColor(150,300).alpha()!=0||one.pixelColor(750,300)!=orange)return 238;
        if(!read("Vinyl-01-all.pdf").contains("f*\n")||!read("Vinyl-01-all.eps").contains("eofill"))return 239;
        int rejected=0;
        for(auto name:{"duplicate","../bad","CON","abc:{index}","{missing}"})
            try{fileList(page,{Svg},1,"Job",name,300);}catch(const QString &){++rejected;}
        try{validate(twice,Png,1200);}catch(const QString &){++rejected;}
        try{compose(art,QRectF(0,0,30,30),QSizeF(30,30));}catch(const QString &){++rejected;}
        if(rejected!=7)return 240;
        auto cancelled=batch(folder,page,list,254,[](int i){return i==1;});
        if(!cancelled.isEmpty()||!QDir(folder).entryList(QDir::Dirs|QDir::NoDotAndDotDot).isEmpty())return 241;
        exporting::Dialog dlg(art,window.artworkForExport(true),QRectF(0,0,100,60),"Vinyl",&window);
        dlg.bounds.setCurrentIndex(1);dlg.width.setValue(200);
        dlg.formats[Pdf]->setChecked(true);dlg.formats[Png]->setChecked(true);
        dlg.split.setCurrentIndex(2);dlg.show();app.processEvents();
        if(dlg.files.size()!=9||dlg.height.value()!=120||window.state()!=initial)return 242;
        if(app.arguments().contains("--capture")){
            dlg.grab().save("export.png");
            for(auto format:{Svg,Dxf,Pdf,Eps,Png})writeFile("sample."+extensions()[format],page,format,254);
        }
        dlg.close();
    }catch(const QString &message){qWarning()<<message;return 243;}
}
