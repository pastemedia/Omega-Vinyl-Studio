#pragma once
#include "sticker_dialog.h"
#include "page_import.h"

inline int checkStickers(QJSEngine &js,QString folder,bool capture){
    using namespace sticker;
    QPainterPath disc,band;
    disc.addEllipse(-15,20,50,50);
    disc.addEllipse(0,35,20,20);
    band.addRoundedRect(12,28,28,9,4,4);
    material::Art art{{disc,QColor("#087870")},{band,QColor("#f5aa42")}};
    auto src=vectors(art);
    Options o;o.width=55;
    auto sheet=arrange(src,o);
    if(!sheet.error.isEmpty()||sheet.copies.size()!=1||sheet.contour.toSubpathPolygons().size()!=1)return 61;
    if(qAbs(sheet.contour.boundingRect().width()-59)>.1)return 62;
    if(QLineF(sheet.copies[0].map(QPointF(10,45)),QPointF(102.5,148.5)).length()>.02)return 63;
    auto marks=nominal(sheet);
    auto identity=sticker::align(sheet,marks);
    if(!identity.error.isEmpty()||!identity.transform.isIdentity())return 64;
    auto shifted=marks;
    for(auto &p:shifted)p+=QPointF(1.75,-2.5);
    auto adjustment=sticker::align(sheet,shifted);
    if(!adjustment.error.isEmpty()||adjustment.transform.map(QPointF(0,0))!=QPointF(1.75,2.5))return 65;
    QTransform expected;
    expected.translate(105,148.5);expected.rotate(1.25);expected.scale(1.01,.99);expected.translate(-105,-148.5);
    for(int i=0;i<3;i++){
        auto pt=expected.map(sheet.marks[i]);shifted[i]=QPointF(pt.x(),297-pt.y());
    }
    adjustment=sticker::align(sheet,shifted);
    if(!adjustment.error.isEmpty()||QLineF(adjustment.transform.map(QPointF(50,93)),expected.map(QPointF(50,93))).length()>1e-6)return 66;
    std::swap(shifted[1],shifted[2]);
    if(sticker::align(sheet,shifted).error.isEmpty())return 67;
    o.holes=true;
    if(arrange(src,o).contour.toSubpathPolygons().size()!=2)return 68;
    o.copies=0;o.holes=false;
    auto full=arrange(src,o);
    if(full.capacity!=8||full.copies.size()!=8||full.contour.toSubpathPolygons().size()!=8)return 69;
    o.copies=9;
    if(arrange(src,o).error.isEmpty())return 70;
    o.rectangle=true;o.copies=1;
    if(arrange(src,o).contour.elementCount()!=5)return 71;
    QImage logo(100,50,QImage::Format_ARGB32);
    logo.fill(Qt::transparent);
    {QPainter p(&logo);p.fillRect(10,10,80,30,Qt::red);}
    auto raster=bitmap(js,logo,false);
    if(!raster.error.isEmpty()||raster.silhouette.boundingRect()!=QRectF(10,10,80,30))return 72;
    QString path=folder+"/sheet.pdf";
    if(!pdf(path,src,sheet))return 73;
    if(capture)QFile::copy(path,"sheet.pdf");
    if(!artwork::renderer().isEmpty()){
        auto print=artwork::render(artwork::renderer(),path,false,1,nullptr);
        if(!print.error.isEmpty()||qAbs(print.width-210)>.4)return 74;
        auto pixel=[&](double x,double y){
            return print.image.pixelColor(int(x*print.image.width()/210),int(y*print.image.height()/297));
        };
        if(pixel(86,148).green()<80||pixel(86,148).red()>60||pixel(102,148).red()<240)return 75;
        for(auto m:sheet.marks){
            int dark=0;
            for(int i=-4;i<=4;i++)for(int j=-4;j<=4;j++)
                if(pixel(m.x()+i*.25,m.y()+j*.25).red()<160)dark++;
            if(!dark)return 76;
        }
        for(int y=0;y<print.image.height();y++)for(int x=0;x<print.image.width();x++){
            auto c=print.image.pixelColor(x,y);
            if(c.red()>175&&c.blue()>80&&c.green()<90)return 77;
        }
    }
    Dialog dialog(js,art,QSizeF(610,420),nullptr);
    dialog.show();
    dialog.fill.setChecked(true);dialog.refresh();
    QApplication::processEvents();
    if(!dialog.preview.isEnabled()||dialog.sheet.copies.size()!=8)return 78;
    if(capture)dialog.grab().save("stickers.png");
    dialog.manual.setChecked(true);dialog.coords[0].setValue(200);
    if(dialog.preview.isEnabled()||!dialog.save.isEnabled())return 79;
    dialog.resetMarks();
    return dialog.preview.isEnabled()?0:80;
}
