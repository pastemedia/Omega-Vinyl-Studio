{
    QImage dark(80,40,QImage::Format_ARGB32);dark.fill(QColor("#222222"));
    {QPainter paint(&dark);paint.fillRect(10,7,25,12,QColor("#f6f6f6"));}
    auto automatic=tracing::estimateMono(dark);
    if(!automatic.light||automatic.threshold<=34||automatic.threshold>246)return 510;
    dark.invertPixels();
    if(tracing::estimateMono(dark).light)return 511;
    QImage white(30,30,QImage::Format_ARGB32);white.fill(Qt::transparent);
    {QPainter paint(&white);paint.fillRect(3,4,12,14,Qt::white);}
    if(!tracing::estimateMono(white).light)return 512;
    tracing::Result strokes;strokes.centreline=true;
    QPainterPath line;line.moveTo(2,3);line.lineTo(17,12);
    strokes.layers.append({Qt::black,line});
    auto svg=exporting::svg(tracing::svgPage(strokes,{20,20},40));
    if(!svg.contains("fill=\"none\"")||!svg.contains("M4 6 L34 24")||svg.contains("Z "))return 513;
    printstudio::Dialog designer(window.js,{},&window);
    designer.traceRaster=[](QImage){
        QPainterPath p;p.addRect(10,7,25,12);return material::Art{{p,Qt::red}};
    };
    printstudio::Layer raster{printstudio::Artwork,"",{6,5},20,23};
    raster.asset=sticker::bitmap(window.js,dark,false);designer.append(raster);
    auto matrix=designer.view.proof.label.pictures.first().transform;
    designer.typography.click();
    if(!designer.active().asset.image.isNull()||designer.active().width!=6.25||
       QLineF(designer.active().at,matrix.mapRect(QRectF(10,7,25,12)).topLeft()).length()>.0001)return 514;
    designer.history(false);
    if(designer.active().asset.image.isNull()||designer.active().width!=20)return 515;
}
