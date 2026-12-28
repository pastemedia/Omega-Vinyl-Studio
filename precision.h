#pragma once
#include "material.h"
#include <QPdfWriter>

namespace precision {
using Path=QPainterPath;
enum Tool { Distance, Horizontal, Vertical, Angle, Line, Arc, Round, Chamfer };
inline double factor(int unit){return unit==2?25.4:unit==1?10.:1.;}
inline QString suffix(int unit){return unit==2?"in":unit==1?"cm":"mm";}
inline QString length(double mm,int unit){
    return QString::number(mm/factor(unit),'f',unit?3:2)+" "+suffix(unit);
}
inline QPointF polar(double radius,double degrees){
    return QLineF::fromPolar(radius,degrees).p2();
}
struct Dimension {
    int kind=Distance;
    QPointF a,b,c;
    double offset=10;
    double sweep() const{
        double angle=QLineF(a,b).angleTo(QLineF(a,c));
        return angle>180?angle-360:angle;
    }
    double value() const{
        if(kind==Angle)return std::abs(sweep());
        if(kind==Horizontal)return std::abs(b.x()-a.x());
        if(kind==Vertical)return std::abs(b.y()-a.y());
        return QLineF(a,b).length();
    }
    bool valid() const{
        for(auto q:{a,b,c})if(!(std::abs(q.x())<=100000&&std::abs(q.y())<=100000))return false;
        return kind>=Distance&&kind<=Angle&&std::abs(offset)<=50000&&
            QLineF(a,b).length()>.0001&&(kind!=Angle||QLineF(a,c).length()>.0001)&&value()>.0001;
    }
    QString label(int unit) const{
        return kind==Angle?QString::number(value(),'f',2)+QChar(0xb0):length(value(),unit);
    }
    QLineF span() const{
        if(kind==Horizontal)return {{a.x(),a.y()+offset},{b.x(),a.y()+offset}};
        if(kind==Vertical)return {{a.x()+offset,a.y()},{a.x()+offset,b.y()}};
        auto v=QLineF(a,b).normalVector().unitVector();
        auto d=(v.p2()-v.p1())*offset;
        return {a+d,b+d};
    }
    double radius() const{
        return qMin(QLineF(a,b).length(),QLineF(a,c).length())*.45;
    }
    QPointF centre() const{
        if(kind!=Angle)return span().center();
        return a+polar(radius(),QLineF(a,b).angle()+sweep()/2);
    }
    QRectF bounds() const{
        QRectF box=QRectF(a,b).normalized();
        auto include=[&](QPointF p){box|=QRectF(p,QSizeF(.001,.001));};
        include(a);include(b);
        if(kind==Angle){
            include(c);double r=radius();box|=QRectF(a-QPointF(r,r),QSizeF(2*r,2*r));
        }else {include(span().p1());include(span().p2());}
        return box;
    }
    void draw(QPainter &p,int unit,double height,QColor ink=QColor("#125ead")) const{
        if(!valid())return;
        p.save();p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(Qt::NoBrush);p.setPen(QPen(ink,height*.085));
        if(kind==Angle){
            p.drawLine(a,b);p.drawLine(a,c);
            double r=radius();
            p.drawArc(QRectF(a-QPointF(r,r),QSizeF(2*r,2*r)),qRound(QLineF(a,b).angle()*16),qRound(sweep()*16));
        }else{
            auto line=span();p.drawLine(a,line.p1());p.drawLine(b,line.p2());p.drawLine(line);
            auto u=line.unitVector(),n=line.normalVector().unitVector();
            QPointF tick=((u.p2()-u.p1())+(n.p2()-n.p1()))*height*.28;
            for(auto pt:{line.p1(),line.p2()})p.drawLine(pt-tick,pt+tick);
        }
        QFont f("Arial");f.setPixelSize(100);f.setBold(true);
        Path text;text.addText(0,0,f,label(unit));
        auto rect=text.boundingRect();
        p.translate(centre());p.scale(height/100,height/100);p.translate(-rect.center());
        p.fillRect(rect.adjusted(-18,-12,18,12),Qt::white);p.fillPath(text,ink);
        p.restore();
    }
};
struct Notes {
    int unit=0;
    QVector<Dimension> list;
    bool active() const{return unit||!list.isEmpty();}
    void write(QDataStream &s) const{
        s<<unit<<int(list.size());
        for(auto &d:list)s<<d.kind<<d.a<<d.b<<d.c<<d.offset;
    }
    bool read(QDataStream &s){
        int count=0;s>>unit>>count;
        if(unit<0||unit>2||count<0||count>1000)return false;
        list.clear();
        for(int i=0;i<count;++i){
            Dimension d;s>>d.kind>>d.a>>d.b>>d.c>>d.offset;
            if(!d.valid())return false;
            list<<d;
        }
        return s.status()==QDataStream::Ok;
    }
};
inline Path construct(bool arc,QPointF start,double size,double degrees,double sweep){
    Path p;
    if(!(size>0&&size<=50000))return p;
    if(arc){
        if(!sweep||std::abs(sweep)>360)return {};
        QRectF r(start-QPointF(size,size),QSizeF(2*size,2*size));
        p.arcMoveTo(r,degrees);p.arcTo(r,degrees,sweep);
        if(std::abs(sweep)==360)p.closeSubpath();
    }else {p.moveTo(start);p.lineTo(start+polar(size,degrees));}
    return p;
}
// All vertices share one physical fillet radius or chamfer setback.
// The tangent points must fit together on every edge.
inline Path corners(const Path &source,double amount,bool round,QString &error){
    error.clear();
    auto fail=[&](QString message){error=message;return Path();};
    QVector<QPointF> pts;
    for(int i=0;i<source.elementCount();++i){
        auto e=source.elementAt(i);
        if(i&&!e.isLineTo())return fail("Use one closed polygon with straight edges.");
        if(pts.isEmpty()||pts.last()!=QPointF(e))pts<<QPointF(e);
    }
    if(pts.size()<4||pts.first()!=pts.last()||amount<=0)return fail("Select a closed polygon and enter a positive size.");
    pts.removeLast();
    int n=pts.size();
    QVector<QPointF> in(n),out(n),c1(n),c2(n);
    QVector<double> trims(n);
    for(int i=0;i<n;++i){
        auto v=pts[i],left=pts[(i+n-1)%n]-v,right=pts[(i+1)%n]-v;
        left/=std::hypot(left.x(),left.y());right/=std::hypot(right.x(),right.y());
        double half=std::acos(qBound(-1.,QPointF::dotProduct(left,right),1.))/2;
        if(half<1e-6)return fail("Remove doubling-back vertices first.");
        if(half>1.570796-1e-6){in[i]=out[i]=c1[i]=c2[i]=v;continue;}
        trims[i]=round?amount/std::tan(half):amount;
        in[i]=v+left*trims[i];out[i]=v+right*trims[i];
        double handle=amount*4/3*std::tan((1.5707963267948966-half)/2);
        c1[i]=in[i]-left*handle;c2[i]=out[i]-right*handle;
    }
    Path p;p.setFillRule(source.fillRule());p.moveTo(in[0]);
    for(int i=0;i<n;++i){
        int next=(i+1)%n;
        if(trims[i]+trims[next]>QLineF(pts[i],pts[next]).length()+1e-8)
            return fail("Corners overlap. Reduce the size.");
        if(round)p.cubicTo(c1[i],c2[i],out[i]);else p.lineTo(out[i]);
        p.lineTo(in[next]);
    }
    p.closeSubpath();return p;
}
inline bool pdf(QString file,const material::Art &art,const Notes &notes,QRectF sheet){
    QSaveFile out(file);
    if(!out.open(QIODevice::WriteOnly))return false;
    {
        QPdfWriter writer(&out);writer.setResolution(300);writer.setTitle("Omega Vinyl Studio - Dimensioned drawing");
        if(!writer.setPageSize(QPageSize(QPageSize::A4))||!writer.setPageOrientation(QPageLayout::Landscape)||
           !writer.setPageMargins(QMarginsF(),QPageLayout::Millimeter))return false;
        QPainter p(&writer);if(!p.isActive())return false;
        p.scale(300/25.4,300/25.4);
        QFont font("Arial");font.setPixelSize(5);font.setBold(true);p.setFont(font);
        p.setPen(QColor("#19334c"));p.drawText(QPointF(12,14),"OMEGA    /    DIMENSIONED DRAWING");
        font.setBold(false);font.setPixelSize(4);p.setFont(font);
        p.drawText(QPointF(12,200),QString("Sheet   %1 × %2      /      Fitted to A4. Use labelled dimensions.").arg(length(sheet.width(),notes.unit),length(sheet.height(),notes.unit)));
        QRectF extent=sheet;
        for(auto &part:art)extent|=part.path.boundingRect();
        for(auto &d:notes.list)extent|=d.bounds();
        double scale=qMin(236/extent.width(),156/extent.height());
        p.translate(148.5,104);p.scale(scale,scale);p.translate(-extent.center());
        p.setPen(QPen(QColor("#a1b2c1"),.2/scale));p.drawRect(sheet);
        for(auto &part:art){
            p.setPen(QPen(part.stroke?part.colour:QColor("#293f50"),.18/scale));
            p.setBrush(part.stroke?QBrush(Qt::NoBrush):QBrush(part.colour));p.drawPath(part.path);
        }
        for(auto &d:notes.list)d.draw(p,notes.unit,3.6/scale);
        if(!p.end())return false;
    }
    return out.commit();
}
}
