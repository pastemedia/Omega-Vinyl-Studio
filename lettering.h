#pragma once
#include <QtWidgets>
#include <cmath>
#include "material.h"

namespace lettering {
enum Mode { Straight, Arch, ReverseArch, Circle, Follow, Wave, Envelope };
struct Style {
    QString text,family;
    bool bold=false,italic=false;
    int mode=Straight,alignment=1;
    double size=25,tracking=0,leading=1.2,radius=80,angle=0,amount=25;
    double outline=0,dx=0,dy=0;
    QColor border{"#ebae35"},shadow{"#233651"};
    QPainterPath guide;
};
struct Object {
    Style style;
    QPainterPath face,back,shade;
    QTransform placement;
    bool active() const{return !style.text.isEmpty();}
    void transform(const QTransform &t){
        face=t.map(face);back=t.map(back);shade=t.map(shade);
        placement*=t;
    }
    void draw(QPainter *p,QColor ink) const{
        if(!shade.isEmpty())p->fillPath(shade,style.shadow);
        if(!back.isEmpty())p->fillPath(back,style.border);
        p->fillPath(face,ink);
    }
    material::Art layers(QColor ink) const{
        material::Art result;
        if(!shade.isEmpty())result.append({shade,style.shadow});
        if(!back.isEmpty())result.append({back,style.border});
        result.append({face,ink});
        return result;
    }
    QPainterPath footprint() const{
        QPainterPath p=back.isEmpty()?face:back;
        if(!shade.isEmpty())p=p.united(shade);
        return p;
    }
};
inline QDataStream &operator<<(QDataStream &out,const Object &obj){
    const Style &v=obj.style;
    out<<obj.active();
    if(!obj.active())return out;
    return out<<v.text<<v.family<<v.bold<<v.italic<<v.mode<<v.alignment
        <<v.size<<v.tracking<<v.leading<<v.radius<<v.angle<<v.amount
        <<v.outline<<v.dx<<v.dy<<v.border<<v.shadow<<v.guide
        <<obj.face<<obj.back<<obj.shade<<obj.placement;
}
inline QDataStream &operator>>(QDataStream &in,Object &obj){
    bool active=false;in>>active;
    if(!active)return in;
    Style &v=obj.style;
    in>>v.text>>v.family>>v.bold>>v.italic>>v.mode>>v.alignment
      >>v.size>>v.tracking>>v.leading>>v.radius>>v.angle>>v.amount
      >>v.outline>>v.dx>>v.dy>>v.border>>v.shadow>>v.guide
      >>obj.face>>obj.back>>obj.shade>>obj.placement;
    if(v.text.trimmed().isEmpty()||v.text.size()>1024||v.mode<0||v.mode>Envelope||
       v.alignment<0||v.alignment>2||obj.face.isEmpty()||!obj.placement.isInvertible())
        in.setStatus(QDataStream::ReadCorruptData);
    return in;
}

struct Result {Object object;QString error;};
// Shape entire lines first so contextual forms, bidi text and combining marks
// retain the positions chosen by Qt's font engine.
inline Result render(const Style &s){
    Result result;
    result.object.style=s;
    auto fail=[&](QString message){result.error=message;return result;};
    if(s.text.trimmed().isEmpty())return fail("Enter lettering.");
    if(s.text.size()>1024)return fail("Use up to 1024 characters.");
    bool curved=s.mode>=Arch&&s.mode<=Follow;
    if(curved&&s.text.contains('\n'))return fail("Curved lettering needs one line.");
    if(s.size<=0||s.radius<=0)return fail("Check the type size and radius.");
    QFont font(s.family);
    font.setBold(s.bold);font.setItalic(s.italic);
    font.setPixelSize(256);font.setHintingPreference(QFont::PreferNoHinting);
    double unit=s.size/256;
    if(s.tracking!=0)font.setLetterSpacing(QFont::AbsoluteSpacing,s.tracking/unit);
    QVector<QPainterPath> rows;
    QVector<double> advances;
    double span=0;
    for(const auto &text:s.text.split('\n')){
        QTextLayout layout(text,font);
        layout.beginLayout();
        auto line=layout.createLine();
        if(!line.isValid()){layout.endLayout();rows<<QPainterPath();advances<<0.;continue;}
        line.setLineWidth(1000000);
        layout.endLayout();
        QPainterPath row;row.setFillRule(Qt::WindingFill);
        for(const auto &run:line.glyphRuns()){
            auto raw=run.rawFont();
            auto indices=run.glyphIndexes();auto positions=run.positions();
            for(int i=0;i<indices.size();++i){
                if(!indices[i])return fail("Missing glyph. Choose a font that supports this script.");
                auto glyph=raw.pathForGlyph(indices[i]);
                row.addPath(glyph.translated(positions[i]-QPointF(0,line.ascent())));
            }
        }
        double advance=line.naturalTextWidth()*unit;
        advances<<advance;span=qMax(span,advance);
        rows<<QTransform::fromScale(unit,unit).map(row);
    }
    QPainterPath base;base.setFillRule(Qt::WindingFill);
    for(int i=0;i<rows.size();i++)
        base.addPath(rows[i].translated((span-advances[i])*s.alignment*.5,i*s.leading*s.size));
    if(base.isEmpty()||span<=0)return fail("No printable glyph outlines.");
    if(base.elementCount()>100000)return fail("Too many nodes. Split the lettering.");
    const auto b=base.boundingRect();
    double pi=std::acos(-1.),angle=s.angle*pi/180;
    double radius=s.mode==Circle?span/(2*pi):s.radius;
    if((s.mode==Arch||s.mode==ReverseArch)&&span>radius*2*pi)
        return fail("Increase the radius or reduce the type size.");
    if(s.mode==ReverseArch&&radius<=-b.top())return fail("Increase the inner radius.");
    double length=s.guide.length();
    double start=(length-span)*s.alignment*.5;
    if(s.mode==Follow){
        int moves=0;
        for(int i=0;i<s.guide.elementCount();i++)if(s.guide.elementAt(i).isMoveTo())moves++;
        if(moves!=1||length<=0)return fail("Select a single continuous guide path.");
        if(start+b.left()<-.001||start+b.right()>length+.001||span>length)
            return fail("Lettering exceeds the guide. Reduce size or spacing, or centre it.");
    }
    auto warp=[&](QPointF p)->QPointF{
        double x=p.x(),y=p.y(),u=(x-b.left())/b.width();
        if(s.mode==Wave)return {x,y-s.size*s.amount/100*std::sin(2*pi*u)};
        if(s.mode==Envelope){
            double k=1+s.amount/100*std::sin(pi*u);
            return {x,b.center().y()+(y-b.center().y())*k};
        }
        if(s.mode==Follow){
            double t=s.guide.percentAtLength(qBound(0.,start+x,length));
            double a=-s.guide.angleAtPercent(t)*pi/180;
            return s.guide.pointAtPercent(t)+QPointF(-std::sin(a),std::cos(a))*y;
        }
        double sign=s.mode==ReverseArch?-1.:1.;
        double a=(x-(s.mode==Circle?0.:span/2))/radius+angle;
        double r=radius-sign*y;
        return {r*std::sin(a),-sign*r*std::cos(a)};
    };
    auto &obj=result.object;
    if(s.mode==Straight)obj.face=base;
    else{
        obj.face.setFillRule(Qt::WindingFill);
        // Subdivide straight glyph edges as well as curves before bending.
        const double resolution=qBound(.05,s.size/35,1.);
        for(auto poly:base.toSubpathPolygons(QTransform::fromScale(20,20))){
            if(poly.size()<3)continue;
            if(!poly.isClosed())poly.append(QPointF(poly.first()));
            obj.face.moveTo(warp(poly.first()/20));
            for(int i=1;i<poly.size();i++){
                QLineF edge(poly[i-1]/20,poly[i]/20);
                int steps=qMax(1,int(std::ceil(edge.length()/resolution)));
                if(obj.face.elementCount()+steps>150000)return fail("Too many nodes. Split the lettering.");
                for(int j=1;j<=steps;j++)obj.face.lineTo(warp(edge.pointAt(double(j)/steps)));
            }
            obj.face.closeSubpath();
        }
    }
    if(obj.face.isEmpty())return fail("Lettering has no geometry.");
    if(s.outline>0){
        if(obj.face.elementCount()>25000)return fail("Split long lettering before outlining.");
        QPainterPathStroker stroke;
        stroke.setWidth(2*s.outline);stroke.setJoinStyle(Qt::RoundJoin);
        obj.back=obj.face.united(stroke.createStroke(obj.face));
    }
    if(s.dx!=0||s.dy!=0)obj.shade=(obj.back.isEmpty()?obj.face:obj.back).translated(s.dx,s.dy);
    return result;
}
} // namespace lettering
