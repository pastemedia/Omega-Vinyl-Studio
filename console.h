#pragma once
#include "spool.h"
#include "material.h"

namespace consoleui {
// Use the entire design as the reference so separated colours retain registration.
inline material::Art placed(material::Art art,double height,QPointF origin){
    QRectF box;
    bool first=true;
    for(const auto &part:art){
        if(part.path.isEmpty())continue;
        auto r=part.path.boundingRect();
        if(first){box=r;first=false;}
        else box=QRectF(QPointF(qMin(box.left(),r.left()),qMin(box.top(),r.top())),
                        QPointF(qMax(box.right(),r.right()),qMax(box.bottom(),r.bottom())));
    }
    QPointF delta=QPointF(origin.x(),height-origin.y())-box.bottomLeft();
    for(auto &part:art)part.path.translate(delta);
    return art;
}

// Inspect the actual transmitted device grid, including weed paths and compensation.
inline bool fits(const spool::Job &job,double margin){
    if(margin<=0)return true;
    try{
        auto b=job.inspect().boundingRect();
        return b.left()+1e-7>=margin&&b.top()+1e-7>=margin&&
               b.right()<=job.width-margin+1e-7&&b.bottom()<=job.height-margin+1e-7;
    }catch(const QString &){return false;}
}

struct Advance {
    double endY=0,targetY=0,x=0;
    QByteArray bytes;
    Advance(const spool::Job &job,double clearance){
        if(!(clearance>0&&clearance<=500))return;
        const auto path=job.inspect();
        const auto &d=job.profile.driver;
        int res=d.resolution;
        auto last=path.currentPosition();
        x=last.x();endY=job.height-last.y();
        int y=qRound((job.height-path.boundingRect().top())*res)+qCeil(clearance*res-1e-7);
        targetY=double(y)/res;
        if(targetY>job.height+1e-7||targetY<=endY)return;
        auto point=d.axes({qRound(x*res),y});
        bytes="PU;PA;PU"+QByteArray::number(point.x())+","+QByteArray::number(point.y())+";PU;";
    }
};

struct RollView:QGraphicsView {
    using QGraphicsView::QGraphicsView;
    std::function<void(QPointF)> stage;
    QPointF target;
    double margin=0;
    void resizeEvent(QResizeEvent *event) override{
        QGraphicsView::resizeEvent(event);fitInView(sceneRect(),Qt::KeepAspectRatio);
    }
    void mousePressEvent(QMouseEvent *event) override{
        auto point=mapToScene(event->pos());
        if(event->button()==Qt::LeftButton&&stage&&sceneRect().contains(point)){
            stage({point.x(),sceneRect().height()-point.y()});return;
        }
        QGraphicsView::mousePressEvent(event);
    }
    void drawForeground(QPainter *p,const QRectF &) override{
        p->save();
        auto sheet=sceneRect();
        if(margin>0){
            auto inner=sheet.adjusted(margin,margin,-margin,-margin);
            QPainterPath band;band.addRect(sheet);band.addRect(inner);
            p->fillPath(band,QColor(58,115,174,40));
            p->setPen(QPen(QColor("#356ba2"),0,Qt::DashLine));
            p->setBrush(Qt::NoBrush);p->drawRect(inner);
        }
        auto pt=QPointF(target.x(),sheet.height()-target.y());
        p->setPen(QPen(QColor("#e67a32"),0,Qt::DashLine));
        p->drawLine(QLineF(pt.x(),0,pt.x(),sheet.height()));
        p->drawLine(QLineF(0,pt.y(),sheet.width(),pt.y()));
        p->translate(pt);double scale=transform().m11();p->scale(1/scale,1/scale);
        p->setPen(QPen(Qt::white,2));p->setBrush(QColor("#c14c0c"));
        p->drawEllipse(QPointF(),7,7);p->setBrush(Qt::white);p->drawEllipse(QPointF(),2,2);
        p->restore();
    }
};
}
