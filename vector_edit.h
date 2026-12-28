#pragma once
#include "tracing.h"
namespace curves {
using Path=QPainterPath;
inline bool handle(const Path &p,int i){
    if(i<0||i>=p.elementCount())return false;
    return p.elementAt(i).isCurveTo()||(i>0&&p.elementAt(i-1).isCurveTo());
}
inline bool single(const Path &p){
    for(int i=1;i<p.elementCount();++i)if(p.elementAt(i).isMoveTo())return false;
    return !p.isEmpty();
}
inline bool closed(const Path &p){
    auto contours=p.toSubpathPolygons();
    return !contours.isEmpty()&&std::all_of(contours.begin(),contours.end(),[](const QPolygonF &a){return a.isClosed();});
}
inline void set(Path &p,int index,QPointF q){p.setElementPositionAt(index,q.x(),q.y());}

// Move the handles with their anchor, including both halves of a closed seam.
inline void move(Path &p,int i,QPointF point,int mode){
    if(i<0||i>=p.elementCount())return;
    bool control=handle(p,i);
    int anchor=control?(p.elementAt(i).isCurveTo()?i-1:i+1):i;
    int start=anchor,end=anchor;
    while(start&&!p.elementAt(start).isMoveTo())--start;
    while(end+1<p.elementCount()&&!p.elementAt(end+1).isMoveTo())++end;
    const bool seam=(anchor==start||anchor==end)&&QPointF(p.elementAt(start))==QPointF(p.elementAt(end));
    int left=(seam?end:anchor)-1,right=(seam?start:anchor)+1;
    QPointF origin=p.elementAt(anchor);
    if(!control){
        for(int k:{left,right})if(k>=start&&k<=end&&handle(p,k))set(p,k,QPointF(p.elementAt(k))+point-origin);
        set(p,anchor,point);
        if(seam){set(p,start,point);set(p,end,point);}
        return;
    }
    set(p,i,point);
    int other=i==left?right:left;
    if(mode&&other>=start&&other<=end&&handle(p,other)){
        double length=QLineF(origin,point).length();
        if(length>1e-8){
            double ratio=mode==2?1:QLineF(origin,p.elementAt(other)).length()/length;
            set(p,other,origin+(origin-point)*ratio);
        }
    }
}
inline QVector<Path> split(const Path &p,int node){
    if(!single(p)||node<=0||node>=p.elementCount()-1||handle(p,node))return {};
    Path a,b;a.moveTo(p.elementAt(0));b.moveTo(p.elementAt(node));
    for(int i=1;i<p.elementCount();++i){
        Path &out=i<=node?a:b;
        if(p.elementAt(i).isLineTo())out.lineTo(p.elementAt(i));
        else{out.cubicTo(p.elementAt(i),p.elementAt(i+1),p.elementAt(i+2));i+=2;}
    }
    return {a,b};
}
inline Path join(Path a,Path b){
    if(!single(a)||!single(b)||closed(a)||closed(b))return {};
    double best=std::numeric_limits<double>::infinity();
    bool flipA=false,flipB=false;
    for(bool x:{false,true})for(bool y:{false,true}){
        QPointF u=x?QPointF(a.elementAt(0)):a.currentPosition();
        QPointF v=y?b.currentPosition():QPointF(b.elementAt(0));
        auto distance=QLineF(u,v).length();
        if(distance<best){best=distance;flipA=x;flipB=y;}
    }
    if(flipA)a=a.toReversed();
    a.connectPath(flipB?b.toReversed():b);return a;
}
inline Path simplify(const Path &p,double tolerance){
    Path result;result.setFillRule(p.fillRule());
    double scale=1/tolerance;
    for(auto poly:p.toSubpathPolygons(QTransform::fromScale(scale,scale))){
        poly=QTransform::fromScale(tolerance,tolerance).map(poly);
        result.addPolygon(tracing::reduce(poly,tolerance,poly.isClosed()));
    }
    return result.elementCount()<p.elementCount()?result:p;
}
inline Path sketch(QPolygonF points,double tolerance,int smoothing,bool seal){
    Path result;
    if(points.size()<2)return {};
    points=tracing::reduce(points,tolerance,false);
    if(seal&&points.size()<3)return {};
    for(int pass=0;pass<smoothing&&points.size()<12000;++pass){
        QPolygonF next;
        if(!seal)next<<points.first();
        for(int i=0;i<points.size()-(seal?0:1);++i){
            auto a=points[i],b=points[(i+1)%points.size()];
            next<<(.75*a+.25*b)<<(.25*a+.75*b);
        }
        if(!seal)next<<points.last();
        points=next;
    }
    result.addPolygon(points);
    if(seal)result.closeSubpath();
    return result;
}
inline QVector<Path> knife(const Path &p,QPointF start,QPointF end,double gap){
    auto delta=end-start;double len=QLineF(start,end).length();
    if(len<.01||!closed(p))return {};
    auto u=delta/len;
    auto r=p.boundingRect();
    double reach=QLineF(r.center(),start).length()+r.width()+r.height()+gap+1;
    QVector<Path> parts;
    for(double sign:{-1.,1.}){
        QPointF n=QPointF(-u.y(),u.x())*sign;
        auto c=start+n*(gap/2);
        Path mask;mask.moveTo(c-u*reach);mask.lineTo(c+u*reach);
        mask.lineTo(c+u*reach+n*reach);mask.lineTo(c-u*reach+n*reach);mask.closeSubpath();
        auto piece=p.intersected(mask);
        if(piece.isEmpty())return {};
        parts<<piece;
    }
    return parts;
}
inline Path erase(const Path &p,const QPolygonF &points,double width){
    if(points.isEmpty())return p;
    Path centre;centre.addPolygon(points);
    QPainterPathStroker stroke;stroke.setWidth(width);stroke.setJoinStyle(Qt::RoundJoin);stroke.setCapStyle(Qt::RoundCap);
    Path mark;
    if(centre.isEmpty())mark.addEllipse(points.first(),width/2,width/2);
    else mark=stroke.createStroke(centre);
    return p.subtracted(mark);
}
inline Path offset(const Path &p,double distance,Qt::PenJoinStyle join,double limit){
    if(!distance)return p;
    QPainterPathStroker stroke;
    stroke.setWidth(2*std::abs(distance));stroke.setJoinStyle(join);stroke.setMiterLimit(limit);
    auto edge=stroke.createStroke(p);
    if(!closed(p))return distance>0?edge:Path();
    return distance>0?p.united(edge):p.subtracted(edge);
}
}
