#pragma once
#include "material.h"

namespace cutplot {
// Work in sheet millimetres. Keep the entire artwork as the common reference
// for all colour passes, even when the selected layer occupies only one corner.
struct Grid {
    QSizeF sheet;
    QPointF origin;
    int columns=1,rows=1,turns=0;
    bool mirror=false,reverse=false;
    double dx=5,dy=5,border=0,clearance=0;

    QSizeF piece(const material::Art &art)const{
        auto size=material::bounds(art).size();
        if(turns%2)size.transpose();
        return size;
    }
    QSizeF footprint(QSizeF piece)const{
        return {piece.width()+(columns-1)*(material::roundUp(piece.width())+material::roundUp(dx)),
                piece.height()+(rows-1)*(material::roundUp(piece.height())+material::roundUp(dy))};
    }
    material::Art place(const material::Art &source)const{
        if(source.isEmpty())throw QString("Choose visible artwork.");
        if(columns<1||rows<1||columns>500||rows>500||columns*rows>500)
            throw QString("Use at most 500 copies per sheet.");
        qint64 nodes=0;
        for(const auto &part:source)nodes+=part.path.elementCount();
        if(nodes*columns*rows>500000||qint64(source.size())*columns*rows>20000)
            throw QString("Reduce copies or simplify the artwork.");
        auto box=material::bounds(source);
        auto size=piece(source),span=footprint(size);
        if(border>0&&border<2*clearance)
            throw QString("Use a weed border of at least %1 mm for blade clearance.").arg(2*clearance);
        double pad=clearance+border;
        if((columns>1&&dx<2*clearance)||(rows>1&&dy<2*clearance))
            throw QString("Increase copy gaps to at least %1 mm.").arg(2*clearance);
        if(origin.x()<pad-1e-7||origin.y()<pad-1e-7||
           origin.x()+span.width()+pad>sheet.width()+1e-7||origin.y()+span.height()+pad>sheet.height()+1e-7)
            throw QString("Grid needs %1 × %2 mm including clearance. Check X and Y, or use Fit at origin.")
                .arg(span.width()+2*pad,0,'f',2).arg(span.height()+2*pad,0,'f',2);
        material::Art result;
        for(int row=0;row<rows;++row)for(int col=0;col<columns;++col){
            QTransform transform;
            transform.translate(origin.x()+col*(material::roundUp(size.width())+material::roundUp(dx))+size.width()/2,
                sheet.height()-origin.y()-row*(material::roundUp(size.height())+material::roundUp(dy))-size.height()/2);
            if(mirror)transform.scale(-1,1);
            transform.rotate(90*turns);
            transform.translate(-box.center().x(),-box.center().y());
            for(const auto &part:source){
                auto path=transform.map(part.path);
                result.append(material::Part{reverse?path.toReversed():path,part.colour,part.stroke});
            }
        }
        return result;
    }
};

struct Sheet:QWidget {
    Grid grid;
    QRectF footprint;
    QPainterPath tool,weed;
    QString error;
    bool dragging=false;
    QPointF start,delta;
    std::function<void(QPointF)> moveTo;
    Sheet(){setMinimumSize(405,275);setFocusPolicy(Qt::StrongFocus);setCursor(Qt::OpenHandCursor);}
    QTransform mapping()const{
        double scale=qMin((width()-96.)/grid.sheet.width(),(height()-74.)/grid.sheet.height());
        QTransform t;t.translate((width()-scale*grid.sheet.width())/2+10,(height()-scale*grid.sheet.height())/2-4);
        t.scale(scale,scale);return t;
    }
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.fillRect(rect(),QColor("#dae5ee"));
        p.setRenderHint(QPainter::Antialiasing);
        if(!error.isEmpty()||grid.sheet.isEmpty()){
            p.setPen(QColor("#86421e"));p.drawText(rect().adjusted(35,35,-35,-35),Qt::AlignCenter|Qt::TextWordWrap,error);return;
        }
        auto t=mapping();auto paper=t.mapRect(QRectF(QPointF(),grid.sheet));
        p.fillRect(paper.translated(5,5),QColor("#b1c5d5"));p.fillRect(paper,Qt::white);
        double step=1;
        while(step*t.m11()<60)step*=step*t.m11()<12?5:2;
        for(int axis=0;axis<2;++axis){
            for(double n=0;n<=(axis?grid.sheet.height():grid.sheet.width());n+=step){
                double x=paper.left()+n*t.m11(),y=paper.bottom()-n*t.m11();
                p.setPen(QColor("#e4ecf2"));
                if(axis)p.drawLine(QPointF(paper.left(),y),QPointF(paper.right(),y));
                else p.drawLine(QPointF(x,paper.top()),QPointF(x,paper.bottom()));
                p.setPen(QColor("#35516d"));
                auto label=axis?QRectF(paper.left()-55,y-11,51,22):QRectF(x-29,paper.bottom()+4,58,22);
                p.drawText(label,axis?Qt::AlignRight|Qt::AlignVCenter:Qt::AlignCenter,QString::number(n));
            }
        }
        p.save();p.setTransform(t);
        if(dragging)p.translate(delta);
        QPen pen(QColor("#087870"),1.4);pen.setCosmetic(true);p.setPen(pen);p.drawPath(tool);
        pen.setColor(QColor("#8045ac"));p.setPen(pen);p.drawPath(weed);
        pen.setColor(QColor("#2279bc"));pen.setStyle(Qt::DashLine);p.setPen(pen);p.drawRect(footprint);
        p.restore();p.setPen(Qt::NoPen);p.setBrush(QColor("#df782d"));p.drawEllipse(paper.bottomLeft(),4,4);
    }
    void cancelDrag(){dragging=false;delta={};setCursor(Qt::OpenHandCursor);update();}
    void mousePressEvent(QMouseEvent *e)override{
        if(!error.isEmpty()||grid.sheet.isEmpty()||e->button()!=Qt::LeftButton)return;
        start=mapping().inverted().map(e->localPos());
        if(footprint.adjusted(-2,-2,2,2).contains(start)){dragging=true;setCursor(Qt::ClosedHandCursor);}
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(!dragging)return;
        delta=mapping().inverted().map(e->localPos())-start;
        update();
    }
    void mouseReleaseEvent(QMouseEvent *e)override{
        if(!dragging||e->button()!=Qt::LeftButton)return;
        auto target=grid.origin+QPointF(delta.x(),-delta.y());
        cancelDrag();moveTo(target);
    }
    void keyPressEvent(QKeyEvent *e)override{
        if(dragging||!error.isEmpty())return;
        QPointF d;
        switch(e->key()){
        case Qt::Key_Left:d={-1,0};break;
        case Qt::Key_Right:d={1,0};break;
        case Qt::Key_Up:d={0,1};break;
        case Qt::Key_Down:d={0,-1};break;
        default:QWidget::keyPressEvent(e);return;
        }
        moveTo(grid.origin+d*(e->modifiers()&Qt::ShiftModifier?.1:1.));
    }
};
}
