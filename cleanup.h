#pragma once
#include "vector_edit.h"

namespace cleanup {
using Path=QPainterPath;
struct Item {
    Path path;
    QColor colour;
    QUuid group;
    bool stroke=false;
};
using Items=QVector<Item>;
struct Options {
    bool duplicates=true,seal=true,join=true,dust=false,reduce=true,smooth=false,protect=true;
    double gap=.2,minimum=.3,tolerance=.025;
};
struct Report {
    int objects=0,nodes=0,open=0,crossings=0,stray=0;
    QVector<QPointF> ends,hits;
    bool limited=false;
};
struct Result {
    Items items;
    Report after;
    int duplicates=0,closed=0,joined=0,smallRemoved=0,stray=0,ambiguous=0;
    QVector<QPointF> repairs;
    QString error;
};
inline QVector<Path> split(const Path &path){
    QVector<Path> parts;
    for(int i=0;i<path.elementCount();++i){
        auto e=path.elementAt(i);
        if(e.isMoveTo()){
            Path p;p.setFillRule(path.fillRule());p.moveTo(e);parts<<p;
        }else if(e.isLineTo())parts.last().lineTo(e);
        else{
            parts.last().cubicTo(e,path.elementAt(i+1),path.elementAt(i+2));i+=2;
        }
    }
    return parts;
}
inline bool loop(const Path &p){return !p.isEmpty()&&p.currentPosition()==QPointF(p.elementAt(0));}
inline bool linear(const Path &p){
    for(int i=0;i<p.elementCount();++i)if(p.elementAt(i).isCurveTo())return false;
    return true;
}
inline QPolygonF flatten(const Path &p){
    auto polys=p.toSubpathPolygons(QTransform::fromScale(20,20));
    if(polys.isEmpty())return {};
    auto poly=polys.first();for(auto &q:poly)q/=20;return poly;
}
// Compare non-neighbouring edges of each contour. Bound the scan for dense
// artwork and make an incomplete inspection visible in the report.
inline void inspect(const QPolygonF &poly,Report &r,int &budget){
    struct Edge {int id;QLineF line;QRectF box;};
    QVector<Edge> edges;
    for(int i=1;i<poly.size();++i)if(poly[i]!=poly[i-1])
        edges.append(Edge{i,{poly[i-1],poly[i]},QRectF(poly[i-1],poly[i]).normalized()});
    std::sort(edges.begin(),edges.end(),[](const Edge &a,const Edge &b){return a.box.left()<b.box.left();});
    for(int i=0;i<edges.size();++i){
        auto &a=edges[i];
        for(int j=i+1;j<edges.size()&&edges[j].box.left()<=a.box.right();++j){
            if(--budget<0){r.limited=true;return;}
            auto &b=edges[j];
            int diff=std::abs(a.id-b.id);
            if(diff<=1||(poly.isClosed()&&diff==poly.size()-2)||b.box.bottom()<a.box.top()||a.box.bottom()<b.box.top())continue;
            QPointF hit;
            if(a.line.intersects(b.line,&hit)==QLineF::BoundedIntersection){
                ++r.crossings;if(r.hits.size()<500)r.hits<<hit;
            }
        }
    }
}
inline Report analyse(const Items &items){
    Report r;int budget=2000000;
    for(auto &item:items){
        if(item.path.isEmpty())continue;
        ++r.objects;
        for(auto &p:split(item.path)){
            if(p.isEmpty()){++r.stray;continue;}
            for(int i=0;i<p.elementCount();++i)if(!curves::handle(p,i))++r.nodes;
            if(loop(p))--r.nodes;
            else{
                ++r.open;
                if(r.ends.size()<1000)r.ends<<QPointF(p.elementAt(0))<<p.currentPosition();
            }
            if(!r.limited)inspect(flatten(p),r,budget);
        }
    }
    return r;
}
// Encode exact native segments, including Bezier controls. For closed
// paths find the least cyclic rotation so the starting vertex is irrelevant.
inline QByteArray directionKey(const Path &p){
    QVector<QByteArray> edges;
    for(int i=1;i<p.elementCount();++i){
        QByteArray edge;QDataStream stream(&edge,QIODevice::WriteOnly);
        stream<<QPointF(p.elementAt(i-1))<<QPointF(p.elementAt(i));
        if(p.elementAt(i).isCurveTo()){
            stream<<QPointF(p.elementAt(i+1))<<QPointF(p.elementAt(i+2));i+=2;
        }
        edges<<edge;
    }
    int n=edges.size(),start=0;
    if(loop(p)){
        int a=0,b=1,k=0;
        while(a<n&&b<n&&k<n){
            int cmp=edges[(a+k)%n].compare(edges[(b+k)%n]);
            if(!cmp){++k;continue;}
            if(cmp>0){a+=k+1;if(a==b)++a;}
            else {b+=k+1;if(a==b)++b;}
            k=0;
        }
        start=qMin(a,b);
    }
    QByteArray key;QDataStream stream(&key,QIODevice::WriteOnly);
    for(int i=0;i<n;++i)stream<<edges[(start+i)%n];
    return key;
}
inline QByteArray signature(const Item &item){
    QVector<QByteArray> forward,reverse;
    for(auto &p:split(item.path))if(!p.isEmpty()){
        forward<<directionKey(p);reverse<<directionKey(p.toReversed());
    }
    // Reverse all rings together, preserving the relative winding of holes.
    std::sort(forward.begin(),forward.end());std::sort(reverse.begin(),reverse.end());
    QByteArray key;QDataStream stream(&key,QIODevice::WriteOnly);
    stream<<item.colour<<item.group<<item.stroke<<int(item.path.fillRule())<<(forward<reverse?forward:reverse);
    return key;
}
inline void deduplicate(Result &result,bool protect){
    QSet<QByteArray> seen;
    for(int i=result.items.size()-1;i>=0;--i){
        auto &item=result.items[i];if(item.path.isEmpty()||(protect&&item.stroke))continue;
        auto id=signature(item);
        if(seen.contains(id)){
            ++result.duplicates;result.repairs<<item.path.boundingRect().center();item.path=Path();
        }else seen.insert(id);
    }
}
inline Path smoothLine(QPolygonF p){
    bool closed=p.isClosed();
    int n=p.size()-int(closed);
    if(n<3){Path line;line.addPolygon(p);return line;}
    QVector<QPointF> tangent(n);
    for(int i=closed?0:1;i<(closed?n:n-1);++i){
        auto a=p[i]-p[(i+n-1)%n],b=p[(i+1)%n]-p[i];
        double u=std::hypot(a.x(),a.y()),v=std::hypot(b.x(),b.y());
        if(u&&v&&QPointF::dotProduct(a,b)>.70710678*u*v)tangent[i]=(a/u+b/v)*(qMin(u,v)/6);
    }
    Path out;out.moveTo(p[0]);
    for(int j=1;j<p.size();++j){
        auto a=tangent[j-1],b=tangent[j%n];
        if(a.isNull()&&b.isNull())out.lineTo(p[j]);
        else out.cubicTo(p[j-1]+a,p[j]-b,p[j]);
    }
    if(closed)out.closeSubpath();
    return out;
}
inline bool maySeal(const Path &p,double gap){
    if(loop(p)||p.elementCount()<3||QLineF(p.elementAt(0),p.currentPosition()).length()>gap)return false;
    auto poly=flatten(p);if(poly.size()<3)return false;poly<<poly.first();
    return std::abs(tracing::area(poly))>1e-8;
}
inline void connectEnds(Result &r,const Options &o){
    struct End {int index;bool first;QPointF point;int mate=-1;};
    QVector<End> ends;
    for(int i=0;i<r.items.size();++i){
        const auto &item=r.items[i];auto &p=item.path;
        if((item.stroke&&o.protect)||!curves::single(p)||loop(p))continue;
        ends.append(End{i,true,p.elementAt(0)});ends.append(End{i,false,p.currentPosition()});
    }
    std::sort(ends.begin(),ends.end(),[](const End &a,const End &b){return a.point.x()<b.point.x();});
    int budget=2000000;
    for(int i=0;i<ends.size();++i){
        auto &a=ends[i];auto &first=r.items[a.index];
        for(int j=i+1;j<ends.size()&&ends[j].point.x()-a.point.x()<=o.gap;++j){
            if(--budget<0){r.error="Too many nearby endpoints. Reduce the gap or select fewer paths.";return;}
            auto &b=ends[j];auto &other=r.items[b.index];
            if(a.index==b.index||first.colour!=other.colour||first.stroke!=other.stroke||first.group!=other.group||
                first.path.fillRule()!=other.path.fillRule()||QLineF(a.point,b.point).length()>o.gap)continue;
            a.mate=a.mate==-1?j:-2;b.mate=b.mate==-1?i:-2;
        }
    }
    // Follow unambiguous chains from their free ends, then handle cycles.
    QVector<int> opposite(r.items.size(),-1),partner(ends.size(),-1);
    for(int i=0;i<ends.size();++i){
        auto &e=ends[i];int &prev=opposite[e.index];
        if(prev>=0){partner[prev]=i;partner[i]=prev;}prev=i;
        if(e.mate==-2)++r.ambiguous;
    }
    auto link=[&](int i){int j=ends[i].mate;return j>=0&&ends[j].mate==i?j:-1;};
    for(int phase=0;phase<2;++phase)for(int i=0;i<ends.size();++i){
        if(!phase&&link(i)>=0)continue;
        int owner=ends[i].index;
        auto &original=r.items[owner].path;
        if(original.isEmpty())continue;
        int next=link(partner[i]);
        if(next<0||r.items[ends[next].index].path.isEmpty())continue;
        auto rule=original.fillRule();
        Path combined=ends[i].first?original:original.toReversed();
        original=Path();
        while(next>=0){
            auto &piece=r.items[ends[next].index].path;
            if(piece.isEmpty())break;
            r.repairs<<ends[next].point;
            combined.connectPath(ends[next].first?piece:piece.toReversed());
            ++r.joined;piece=Path();next=link(partner[next]);
        }
        if(o.seal&&maySeal(combined,o.gap)){combined.closeSubpath();++r.closed;}
        combined.setFillRule(rule);original=combined;
    }
}
inline Result clean(Items items,Options o){
    Result r;r.items=items;
    if(o.duplicates)deduplicate(r,o.protect);
    for(auto &item:r.items){
        if(item.path.isEmpty()||(item.stroke&&o.protect))continue;
        auto box=item.path.boundingRect();
        if(o.dust&&qMax(box.width(),box.height())<o.minimum){
            r.repairs<<box.center();++r.smallRemoved;item.path=Path();continue;
        }
        Path output;output.setFillRule(item.path.fillRule());
        for(auto path:split(item.path)){
            if(path.isEmpty()){++r.stray;continue;}
            if(o.seal&&maySeal(path,o.gap)){
                r.repairs<<path.currentPosition();path.closeSubpath();++r.closed;
            }
            if((o.reduce||o.smooth)&&linear(path)){
                auto poly=path.toSubpathPolygons().first();
                auto simple=o.reduce?tracing::reduce(poly,o.tolerance,loop(path)):poly;
                if(o.smooth&&simple.size()>2)path=smoothLine(simple);
                else if(simple.size()<poly.size()){
                    path=Path();path.addPolygon(simple);if(simple.isClosed())path.closeSubpath();
                }
            }
            output.addPath(path);
        }
        item.path=output;
    }
    if(o.join)connectEnds(r,o);
    if(o.duplicates)deduplicate(r,o.protect);
    if(r.error.isEmpty())r.after=analyse(r.items);
    if(!r.after.objects&&r.error.isEmpty())r.error="No paths would remain. Reduce the minimum size.";
    return r;
}
}
