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
    auto custom=o;custom.arm=4;custom.stroke=.8;
    auto enlarged=arrange(src,custom);
    if(!enlarged.error.isEmpty()||crosses(enlarged).boundingRect().width()!=198||enlarged.contour!=sheet.contour)return 812;
    custom.stroke=1;
    if(arrange(src,custom).error.isEmpty())return 813;
    auto skewed=marks;skewed[2]+=QPointF(2,0);
    if(qAbs(sticker::align(sheet,skewed).skew-.414)>.001)return 814;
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
    if(dialog.preview.isEnabled()||dialog.verified.isEnabled())return 815;
    for(int i=0;i<3;i++)dialog.view.moved(i,dialog.sheet.marks[i]);
    if(dialog.preview.isEnabled()||!dialog.verified.isEnabled())return 816;
    dialog.verified.click();
    if(!dialog.preview.isEnabled())return 80;
    int outputs=0;
    dialog.output=[&](const QPainterPath &path,QSizeF){if(path==dialog.sheet.contour)++outputs;};
    dialog.preview.click();dialog.preview.click();
    if(outputs!=1||dialog.verified.isChecked())return 817;
    dialog.fill.setChecked(false);dialog.copies.setValue(11);dialog.bleed.setValue(1);
    dialog.four.setChecked(true);
    if(dialog.preview.isEnabled()||dialog.sheet.pages!=2||dialog.sheet.marks.size()!=5)return 801;
    auto points=nominal(dialog.sheet);
    for(auto &pt:points)pt+=QPointF(2,-1.5);
    points[3]+=QPointF(.8,.3);
    auto fit=sticker::align(dialog.sheet,points);
    if(!fit.error.isEmpty()||fit.transform.isAffine())return 802;
    for(int i=0;i<4;++i){
        auto p=fit.transform.map(dialog.sheet.marks[i]);
        if(QLineF(p,QPointF(points[i].x(),297-points[i].y())).length()>1e-5)return 803;
    }
    for(int i=0;i<4;i++)dialog.view.moved(i,{points[i].x(),297-points[i].y()});
    dialog.view.moved(4,fit.transform.map(dialog.sheet.marks[4]));
    dialog.compare.setChecked(true);
    dialog.verified.click();
    if(!dialog.view.compare||!dialog.preview.isEnabled()||dialog.correction.residual>.01)return 804;
    QApplication::processEvents();
    auto centre=dialog.correction.transform.map(dialog.sheet.copies.first().map(QPointF(10,45)));
    auto proof=dialog.view.viewport()->grab().toImage();
    auto sample=dialog.view.mapFromScene(centre)*proof.devicePixelRatio();
    if(!proof.valid(sample)||proof.pixelColor(sample).red()<240)return 811;
    if(capture){
        QApplication::processEvents();
        auto *scroll=dialog.findChild<QScrollArea*>();
        scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
        QApplication::processEvents();dialog.grab().save("printcut53.png");dialog.grab().save("registration74.png");
    }
    dialog.coords[8].setValue(dialog.coords[8].value()+.7);
    if(dialog.preview.isEnabled())return 805;
    dialog.tolerance.setValue(.8);
    if(dialog.verified.isChecked()||dialog.preview.isEnabled()||qAbs(dialog.correction.checkDelta.x()-.7)>.01)return 818;
    dialog.verified.click();
    if(!dialog.preview.isEnabled())return 806;
    dialog.batchPage.setValue(2);
    if(dialog.coords[0].value()>=0||dialog.preview.isEnabled()||dialog.sheet.copies.size()!=3||dialog.sheet.pageIndex!=1)return 807;
    if(!pdf(folder+"/multi.pdf",src,dialog.sheet))return 808;
    if(!artwork::renderer().isEmpty()){
        auto printed=artwork::render(artwork::renderer(),folder+"/multi.pdf",false,2,nullptr);
        if(!printed.error.isEmpty()||printed.image.isNull())return 810;
    }
    dialog.coords[0].setValue(12);
    dialog.batchPage.setValue(1);
    if(dialog.preview.isEnabled()||!dialog.verified.isEnabled()||qAbs(dialog.correction.residual-.7)>.01)return 819;
    dialog.batchPage.setValue(2);
    if(dialog.coords[0].value()!=12||dialog.verified.isEnabled())return 820;
    dialog.arm.setValue(4);
    dialog.batchPage.setValue(1);
    if(dialog.coords[0].value()>=0||dialog.verified.isEnabled())return 821;
    points[3]=points[0];
    if(sticker::align(dialog.sheet,points).error.isEmpty())return 809;
    return 0;
}
