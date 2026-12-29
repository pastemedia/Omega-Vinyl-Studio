#pragma once
#include <QtWidgets>

namespace cutter {
// Display only operator-confirmed positions. Clicking proposes an absolute move.
struct TravelMap:QWidget {
    QPoint limit,current,target,zero;
    QVector<QPoint> boundary;
    bool tracing=false,tracking=false,checking=false;
    QPoint turn;
    std::function<void(QPoint)> stage;
    QRectF bed() const{
        QRectF area=rect().adjusted(22,20,-22,-20);
        if(limit.x()<=0||limit.y()<=0||area.isEmpty())return {};
        auto size=QSizeF(limit.x(),limit.y()).scaled(area.size(),Qt::KeepAspectRatio);
        QRectF box({},size);box.moveCenter(area.center());return box;
    }
    QPointF screen(QPoint pt) const{
        auto b=bed();
        return b.bottomLeft()+QPointF(b.width()*pt.x()/limit.x(),-b.height()*pt.y()/limit.y());
    }
    void mousePressEvent(QMouseEvent *e) override{
        auto b=bed();
        if(e->button()!=Qt::LeftButton||b.width()<1||b.height()<1||!b.contains(e->pos())||!stage)return;
        auto delta=e->localPos()-b.bottomLeft();
        stage({qRound(delta.x()/b.width()*limit.x()),qRound(-delta.y()/b.height()*limit.y())});
    }
    void paintEvent(QPaintEvent *) override{
        QPainter p(this);
        p.fillRect(rect(),QColor("#e4ebf1"));
        auto b=bed();if(b.isEmpty())return;
        p.fillRect(b,Qt::white);p.setPen(QColor("#d7e1eb"));
        for(int i=1;i<10;++i){
            auto d=b.width()*i/10,h=b.height()*i/10;
            p.drawLine(b.topLeft()+QPointF(d,0),b.bottomLeft()+QPointF(d,0));
            p.drawLine(b.topLeft()+QPointF(0,h),b.topRight()+QPointF(0,h));
        }
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QColor("#627b91"));p.drawRect(b);
        if(!boundary.isEmpty()){
            QPolygonF route;
            for(auto pt:boundary)route<<screen(pt);
            p.setBrush(QColor(8,120,112,22));
            p.setPen(QPen(QColor("#087870"),tracing?2.5:1.2,tracing?Qt::SolidLine:Qt::DashLine));
            p.drawPolygon(route);
            if(tracing){
                p.setPen(QPen(QColor("#c45a0c"),1.5,Qt::DashLine));
                if(!checking)p.drawLine(screen(current),route.first());
                p.setBrush(QColor("#087870"));p.setPen(Qt::NoPen);
                for(auto pt:route)p.drawEllipse(pt,4,4);
                for(int i=1;i<route.size();++i){
                    QLineF edge(route[i-1],route[i]);
                    if(edge.length()<30)continue;
                    p.save();p.translate(edge.center());p.rotate(-edge.angle());
                    p.drawPolygon(QPolygonF({QPointF(-5,-5),QPointF(6,0),QPointF(-5,5)}));p.restore();
                }
            }
        }
        auto a=screen(current),t=screen(target);
        if(tracking){
            auto end=screen(turn);
            p.setPen(QPen(QColor("#17506b"),3));p.drawLine(a,end);
            p.setBrush(QColor("#17506b"));p.drawEllipse(end,5,5);
            if(a.y()-end.y()>42){
                p.setPen(Qt::NoPen);
                for(int side:{-1,1}){
                    p.save();p.translate(a.x()+side*9,(a.y()+end.y())/2);p.scale(1,side);
                    p.drawPolygon(QPolygonF({QPointF(-5,-5),QPointF(0,6),QPointF(5,-5)}));p.restore();
                }
            }
        }
        p.setPen(checking?QPen(QColor("#c45a0c"),3,Qt::DashLine):QPen(QColor("#546e86"),2,Qt::DashLine));p.drawLine(a,t);
        p.setPen(Qt::NoPen);p.setBrush(QColor("#087870"));p.drawEllipse(a,6,6);
        p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#18364d"),2));
        p.drawRect(QRectF(screen(zero)-QPointF(9,9),QSizeF(18,18)));
        p.setPen(QPen(QColor("#c45a0c"),2));p.drawEllipse(t,8,8);
        p.drawLine(t-QPointF(12,0),t+QPointF(12,0));p.drawLine(t-QPointF(0,12),t+QPointF(0,12));
    }
};
}
