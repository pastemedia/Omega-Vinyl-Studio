#pragma once
#include "lettering.h"

namespace printstudio {
struct LabelType {
    bool enabled=false,bold=true,italic=false,underline=false;
    QString family="Arial";
    int mode=0,alignment=1;
    double height=12,tracking=0,leading=120,radius=400,outline=0,dx=0,dy=0;
    QColor ink{"#102c43"},border{"#ffffff"},shadow{"#94adba"};

    QJsonObject json()const{
        return {{"family",family},{"bold",bold},{"italic",italic},{"underline",underline},
            {"mode",mode},{"alignment",alignment},{"height",height},{"tracking",tracking},
            {"leading",leading},{"radius",radius},{"outline",outline},{"dx",dx},{"dy",dy},
            {"ink",ink.name()},{"border",border.name()},{"shadow",shadow.name()}};
    }
    static LabelType read(QJsonObject o){
        LabelType f;f.enabled=true;
        QString bad="Invalid label typography settings.";
        auto number=[&](QString key,double lo,double hi){
            double n=o.value(key).toDouble(lo-1);
            if(!(n>=lo&&n<=hi))throw bad;
            return n;
        };
        auto flag=[&](QString key){
            if(!o.value(key).isBool())throw bad;
            return o.value(key).toBool();
        };
        f.family=o.value("family").toString();
        f.bold=flag("bold");f.italic=flag("italic");f.underline=flag("underline");
        f.mode=o.value("mode").toInt(-1);f.alignment=o.value("alignment").toInt(-1);
        f.height=number("height",1,1000);f.tracking=number("tracking",-15,100);
        f.leading=number("leading",70,300);f.radius=number("radius",100,2000);
        f.outline=number("outline",0,25);f.dx=number("dx",-100,100);f.dy=number("dy",-100,100);
        f.ink=QColor(o.value("ink").toString());f.border=QColor(o.value("border").toString());
        f.shadow=QColor(o.value("shadow").toString());
        if(f.family.trimmed().isEmpty()||f.family.size()>256||f.mode<0||f.mode>3||
           f.alignment<0||f.alignment>2||!f.ink.isValid()||!f.border.isValid()||!f.shadow.isValid())throw bad;
        return f;
    }
    material::Art draw(QString text,double width)const{
        if(text.size()>512||text.count('\n')>=16)throw QString("Use up to 512 characters and 16 lines.");
        lettering::Style s;
        s.text=text;s.family=family;s.bold=bold;s.italic=italic;
        s.alignment=alignment;s.mode=mode;s.size=10;
        // Dimensions are percentages of the em before the finished block is fitted.
        s.tracking=tracking/10;s.leading=leading/100;s.radius=radius/10;

        auto result=lettering::render(s,underline);
        if(!result.error.isEmpty())throw result.error;
        // The print layer can paint overlapping fills. Avoid a costly path union
        // for every keystroke and for every variable-data record.
        const auto &face=result.object.face;
        QPainterPath edge;
        if(outline>0){
            QPainterPathStroker pen;
            pen.setWidth(2*outline/10);pen.setJoinStyle(Qt::RoundJoin);
            edge=pen.createStroke(face);
        }
        material::Art art;
        if(dx||dy){
            art.append({face.translated(dx/10,dy/10),shadow});
            if(!edge.isEmpty())art.append({edge.translated(dx/10,dy/10),shadow});
        }
        if(!edge.isEmpty())art.append({edge,border});
        art.append({face,ink});
        auto box=material::bounds(art);
        if(box.isEmpty())throw QString("No printable text.");
        double factor=qMin(width/box.width(),height/box.height());
        if(s.size*factor<1.2)throw QString("Text too small. Increase the layer width or maximum height.");
        auto t=QTransform::fromScale(factor,factor);
        for(auto &part:art)part.path=t.map(part.path);
        return art;
    }
};
}
