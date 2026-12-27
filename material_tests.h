#pragma once
#include "material_dialog.h"

inline int testMaterial(bool capture){
    using namespace material;
    auto rect=[](double x,double y,double w,double h,QColor c){
        QPainterPath p;p.addRect(x,y,w,h);return Part{p,c};
    };
    Art art{rect(30,40,30,70,Qt::red),rect(35,45,10,10,Qt::blue)};
    Settings s;
    s.width=110;s.height=180;s.gap=5;s.copies=4;s.rotate=false;
    auto unturned=make(art,s);
    if(!unturned.error.isEmpty()||unturned.length()!=155||unturned.sheets.size()!=1||
       unturned.sheets[0].art.size()!=8||unturned.occupied()!=8400)return 40;
    if(unturned.sheets[0].art[1].path.boundingRect().topLeft()!=QPointF(10,10))return 41;
    s.rotate=true;s.copies=1;
    auto turned=make(art,s);
    if(turned.rotations!=1||turned.length()!=40||turned.sheets.first().boxes.first()!=QRectF(5,5,70,30))return 42;
    s.mirror=true;s.rotate=false;
    auto flipped=make(art,s);
    if(flipped.sheets.first().art[1].path.boundingRect().left()!=20)return 43;
    s.mode=Objects;s.copies=12;s.rotate=true;
    auto nested=make(art,s);
    if(nested.sheets.size()<2)return 44;
    int parts=0;
    for(const auto &sheet:nested.sheets){
        if(sheet.length>s.height)return 45;
        for(int i=0;i<sheet.boxes.size();i++){
            auto b=sheet.boxes[i];
            if(b.left()<5||b.top()<5||b.right()>105||b.bottom()>sheet.length-5)return 46;
            for(int j=0;j<i;++j)if(sheet.boxes[j].intersects(b.adjusted(-5,-5,5,5)))return 47;
            ++parts;
        }
    }
    if(parts!=24)return 48;
    s.mode=Tiles;s.height=110;s.overlap=10;s.copies=1;s.mirror=false;
    Art big{rect(20,40,210,140,Qt::red)};
    if(make(big,Settings{110,110}).error.isEmpty())return 49;
    auto panels=make(big,s);
    if(panels.sheets.size()!=6||panels.length()!=510)return 50;
    if(panels.sheets[2].art.first().path.boundingRect()!=QRectF(5,5,30,100))return 51;
    if(panels.sheets[5].art.first().path.boundingRect()!=QRectF(5,5,30,50))return 52;
    s.overlap=100;
    if(make(big,s).error.isEmpty())return 53;
    s.overlap=10;
    QPainterPath line;line.moveTo(0,0);line.lineTo(200,200);
    auto open=clip(line,QRectF(50,50,100,100));
    if(open.elementCount()!=2||open.currentPosition()!=QPointF(150,150))return 54;
    QPainterPath hole;hole.addRect(0,0,200,150);hole.addRect(30,30,10,10);
    auto cropped=clip(hole,QRectF(0,0,100,100));
    if(cropped.contains(QPointF(35,35))||!cropped.contains(QPointF(20,20)))return 55;
    auto example=rect(0,0,95,60,QColor("#12857b"));
    QPainterPath circle;circle.addEllipse(15,10,40,40);example.path.addPath(circle);
    Art exampleArt{example,rect(65,10,15,40,QColor("#12857b"))};
    s.mode=Copies;s.width=320;s.height=260;s.copies=10;s.rotate=true;
    Dialog dialog(exampleArt,s,0.05,nullptr);
    dialog.show();
    QApplication::processEvents();
    if(!dialog.preview.isEnabled()||!dialog.batch.isEnabled()||dialog.plan.sheets.isEmpty())return 56;
    if(capture)dialog.grab().save("layout.png");
    return 0;
}
