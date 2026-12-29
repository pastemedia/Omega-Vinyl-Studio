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
    {
        Settings stock=s;stock.copies=1;stock.mode=Objects;
        Art parts{rect(0,0,60,80,Qt::red),rect(0,0,35,38,Qt::green),rect(0,0,35,37,Qt::blue)};
        auto packed=make(parts,stock);
        if(packed.length()!=90||packed.rowLength!=132||packed.sheets.size()!=1||packed.rotations)return 1441;
        auto boxes=packed.sheets.first().boxes;
        if(boxes.size()!=3||boxes[2]!=QRectF(70,48,35,37))return 1442;
        // Three tags share a roll. Each tag and its cutouts must move as one.
        Art tags;
        for(auto size:{QSizeF(60,80),QSizeF(35,38),QSizeF(35,37)}){
            QPainterPath path;
            path.addRoundedRect(QRectF(QPointF(),size),4,4);
            double x=size.width()/2,y=size.height()*.57;
            path.addEllipse(QPointF(x,5),2,2);
            double r=size.width()*.34;
            path.addEllipse(QPointF(x,y),r,r);
            path.addEllipse(QPointF(x,y),r*.86,r*.86);
            for(int i=-1;i<=1;++i){
                double h=i==0?r*.98:r*.54;
                path.addRoundedRect(x+r*.34*i-r*.1,y-h/2,r*.2,h,1,1);
            }
            tags<<Part{path,QColor("#087870")};
        }
        Dialog sample(tags,stock,.05,nullptr);
        sample.mode.setCurrentIndex(Objects);sample.calculate();
        if(!sample.detail.text().contains("31.8%")||sample.plan.length()!=90)return 1445;
        if(capture){
            sample.show();QApplication::processEvents();sample.fit();sample.grab().save("layout101.png");
        }
        stock.gap=6;
        if(make(parts,stock).length()<=90)return 1443;
    }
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
    QPainterPath angle;
    angle.moveTo(0,0);angle.lineTo(80,0);angle.lineTo(80,18);
    angle.lineTo(18,18);angle.lineTo(18,65);angle.lineTo(0,65);angle.closeSubpath();
    Art pieces{{angle,QColor("#087b78")}};
    s.mode=Contours;s.copies=2;s.width=120;s.height=220;s.gap=3;
    auto fit=make(pieces,s);
    if(fit.sheets.size()!=1||fit.length()>=fit.baseline||!fit.rotations)return 215;
    auto &pair=fit.sheets.first();
    QPainterPathStroker checkGap;checkGap.setWidth(2*s.gap-.001);
    if(!pair.boxes[0].intersects(pair.boxes[1])||pair.art[0].path.intersects(pair.art[1].path)||
       checkGap.createStroke(pair.art[0].path).intersects(pair.art[1].path))return 216;
    s.rotate=false;
    if(make(pieces,s).rotations)return 217;
    s.rotate=true;s.copies=201;
    if(make(pieces,s).error.isEmpty())return 218;
    s.copies=8;s.width=220;s.height=420;
    QTemporaryDir temp;
    QString library=temp.filePath("stock.ini");
    Dialog contour(pieces,s,.05,nullptr,library);
    if(!contour.recordStock("Teal gloss",{210,400})||!contour.preview.isEnabled()||
        contour.plan.stockWidth!=210||contour.mode.currentIndex()!=Contours)return 219;
    contour.show();QApplication::processEvents();
    if(capture)contour.grab().save("nesting.png");
    Dialog restored(pieces,s,.05,nullptr,library);
    if(restored.stock.count()!=2)return 220;
    restored.stock.setCurrentIndex(1);
    if(restored.plan.length()!=contour.plan.length()||restored.settings.width!=210)return 221;
    restored.recordStock("Too short",{120,80});
    if(restored.preview.isEnabled()||restored.batch.isEnabled()||restored.plan.error.isEmpty())return 222;
    restored.recordStock("Too wide",{230,400});
    if(restored.preview.isEnabled()||restored.costing.isEnabled())return 223;
    return 0;
}
