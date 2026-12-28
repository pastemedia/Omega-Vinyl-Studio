#pragma once
#include "cutplan.h"
#include <cmath>

namespace cutting {
// Build a fresh command stream. Never forward a job header or blade commands.
struct TravelCheck {
    QByteArray frame,route;
    QPoint low,high;
    int count=0;
    static QByteArray move(QPoint p){
        return "PU"+QByteArray::number(p.x())+","+QByteArray::number(p.y())+";";
    }
    bool valid() const{return !frame.isEmpty()&&!route.isEmpty();}
    TravelCheck(const Plan &plan,double width,int passes){
        if(!(width>0&&width<=1000000&&plan.height>0&&plan.height<=1000000)||
           passes<1||passes>8||plan.order.isEmpty())return;
        const QByteArray start="IN;PA;PU;",finish="PU0,0;PU;";
        QByteArray path=start;
        for(int index:plan.order){
            if(index<0||index>=plan.paths.size())return;
            const auto &line=plan.paths[index].points;
            if(line.size()<2||line.size()>(500000-count)/passes)return;
            QByteArray block;
            for(auto pt:line){
                double x=pt.x(),y=plan.height-pt.y();
                if(!(x>=-1e-7&&x<=width+1e-7&&y>=-1e-7&&y<=plan.height+1e-7))return;
                QPoint p(qRound(x*40),qRound(y*40));
                if(p.x()>width*40+1e-7||p.y()>plan.height*40+1e-7)return;
                if(!count)low=high=p;
                low=QPoint(qMin(low.x(),p.x()),qMin(low.y(),p.y()));
                high=QPoint(qMax(high.x(),p.x()),qMax(high.y(),p.y()));
                block+=move(p);count+=passes;
            }
            path+=block.repeated(passes);
        }
        frame=start+move(low)+move({high.x(),low.y()})+move(high)+move({low.x(),high.y()})+move(low)+finish;
        route=path+finish;
    }
};
}
