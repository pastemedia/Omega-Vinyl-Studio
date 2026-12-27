#pragma once
#include <QtWidgets>
#include <cmath>

namespace design {
inline QPainterPath symbol(int index){
    QPainterPath p;
    if(index==0){
        p.moveTo(50,93);p.cubicTo(-63,12,32,-23,50,24);
        p.cubicTo(68,-23,163,12,50,93);
    }else if(index==1){
        p.addPolygon(QPolygonF({{0,31},{56,31},{56,6},{100,50},{56,94},{56,69},{0,69}}));
    }else if(index==2){
        p.addRoundedRect(0,0,100,60,10,10);
    }else{
        int n=QList<int>{3,5,6,8,10,16,32}.at(index-3);
        for(int i=0;i<n;i++){
            double a=6.283185307179586*i/n;
            double r=n>=10&&i%2?(n==32?39:22):50;
            QPointF point(50+r*std::sin(a),50-r*std::cos(a));
            if(i)p.lineTo(point);else p.moveTo(point);
        }
    }
    p.closeSubpath();return p;
}

// Split a cubic at t = 1/2 using de Casteljau subdivision.
inline QPainterPath subdivide(const QPainterPath &path,int picked,bool bend){
    QPainterPath out;
    out.setFillRule(path.fillRule());
    for(int k=0;k<path.elementCount();++k){
        auto e=path.elementAt(k);
        QPointF a=out.currentPosition(),b=e;
        if(e.isMoveTo())out.moveTo(b);
        else if(e.isLineTo()){
            if(k!=picked)out.lineTo(b);
            else if(bend)out.cubicTo(a+(b-a)/3,b-(b-a)/3,b);
            else {out.lineTo((a+b)/2);out.lineTo(b);}
        }else{
            QPointF c=path.elementAt(k+1),d=path.elementAt(k+2);
            if(!bend&&picked>=k&&picked<=k+2){
                auto ab=(a+b)/2,bc=(b+c)/2,cd=(c+d)/2;
                auto left=(ab+bc)/2,right=(bc+cd)/2;
                out.cubicTo(ab,left,(left+right)/2);
                out.cubicTo(right,cd,d);
            }else out.cubicTo(b,c,d);
            k+=2;
        }
    }
    return out;
}

inline QPainterPath stones(const QPainterPath &source,double diameter,double gap,int &count){
    count=0;
    const double step=diameter+gap;
    QMultiMap<QPair<int,int>,QPointF> occupied;
    QPainterPath result;
    int budget=30000;
    for(const auto &poly:source.toSubpathPolygons(QTransform::fromScale(10,10))){
        auto points=QTransform::fromScale(.1,.1).map(poly);
        double length=0;
        for(int k=1;k<points.size();++k)length+=QLineF(points[k-1],points[k]).length();
        if(length<=0)continue;
        if(length/step>budget)return {};
        bool closed=poly.isClosed();
        int intervals=int(length/step);
        int samples=intervals+int(!closed);
        budget-=samples;
        if(budget<0)return {};
        int segment=1;
        double travelled=0;
        for(int j=0;j<samples;++j){
            double distance=length*j/qMax(1,intervals);
            QLineF edge(points[segment-1],points[segment]);
            while(segment+1<points.size()&&travelled+edge.length()<distance){
                travelled+=edge.length();++segment;
                edge=QLineF(points[segment-1],points[segment]);
            }
            auto pt=edge.pointAt(edge.length()?(distance-travelled)/edge.length():0);
            int x=int(std::floor(pt.x()/step)),y=int(std::floor(pt.y()/step));
            bool free=true;
            for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
                auto key=qMakePair(x+dx,y+dy);
                for(auto it=occupied.constFind(key);it!=occupied.cend()&&it.key()==key;++it)
                    if(QLineF(pt,it.value()).length()<step-1e-7)free=false;
            }
            if(!free)continue;
            occupied.insert({x,y},pt);
            result.addEllipse(pt,diameter/2,diameter/2);
            if(++count>5000)return {};
        }
    }
    return result;
}
}
