#pragma once
#include <QtWidgets>

class Navigator : public QGraphicsView {
    QGraphicsView &editor;
    void pan(QPoint pos){editor.centerOn(mapToScene(pos));viewport()->update();}
    void mousePressEvent(QMouseEvent *event) override{
        if(event->button()==Qt::LeftButton)pan(event->pos());
    }
    void mouseMoveEvent(QMouseEvent *event) override{
        if(event->buttons()&Qt::LeftButton)pan(event->pos());
    }
    void drawForeground(QPainter *p,const QRectF &) override{
        QRectF visible=editor.mapToScene(editor.viewport()->rect()).boundingRect().intersected(sceneRect());
        p->setPen(QPen(QColor("#168b94"),0));p->setBrush(QColor(39,193,194,40));p->drawRect(visible);
    }
    void resizeEvent(QResizeEvent *e) override{QGraphicsView::resizeEvent(e);fit();}
public:
    explicit Navigator(QGraphicsView &source):QGraphicsView(source.scene()),editor(source){
        setMinimumHeight(85);setBackgroundBrush(Qt::white);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setInteractive(false);setRenderHint(QPainter::Antialiasing);setCursor(Qt::CrossCursor);
        connect(scene(),&QGraphicsScene::sceneRectChanged,this,[this]{fit();});
        for(auto *bar:{editor.horizontalScrollBar(),editor.verticalScrollBar()}){
            connect(bar,&QScrollBar::valueChanged,this,[this]{viewport()->update();});
            connect(bar,&QScrollBar::rangeChanged,this,[this]{viewport()->update();});
        }
    }
    void fit(){if(scene()&&!sceneRect().isEmpty())fitInView(sceneRect(),Qt::KeepAspectRatio);}
};

inline QIcon commandIcon(QString name){
    QPixmap image(48,48);image.fill(Qt::transparent);
    QPainter p(&image);p.setRenderHint(QPainter::Antialiasing);p.scale(2,2);
    p.setPen(QPen(QColor("#ecf5ff"),1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    auto line=[&](int x,int y,int u,int v){p.drawLine(x,y,u,v);};
    if(name=="Design"){
        p.drawPolygon(QPolygon()<<QPoint(3,21)<<QPoint(6,11)<<QPoint(16,3)<<QPoint(21,8)<<QPoint(13,18));
        line(4,20,10,14);line(13,6,18,11);p.drawEllipse(QPoint(11,13),2,2);
    }else if(name=="Trace"){
        QPainterPath curve;curve.moveTo(4,18);curve.cubicTo(6,3,18,21,20,6);p.drawPath(curve);
        p.drawRect(2,16,4,4);p.drawRect(18,4,4,4);p.drawRect(10,10,4,4);
    }else if(name=="Cut"){
        p.drawRoundedRect(2,6,20,10,2,2);p.drawRect(6,2,12,4);p.drawRect(6,13,12,9);
        line(9,17,15,17);line(17,9,19,9);
    }else if(name=="New"){
        p.drawRoundedRect(5,3,14,18,2,2);line(8,12,16,12);line(12,8,12,16);
    }else if(name=="Open"){
        line(3,18,3,5);line(3,5,9,5);line(9,5,12,8);line(12,8,20,8);
        p.drawPolyline(QPolygon()<<QPoint(3,19)<<QPoint(6,11)<<QPoint(22,11)<<QPoint(19,19)<<QPoint(3,19));
    }else if(name=="Save"||name=="Save as"){
        p.drawRoundedRect(4,3,16,18,2,2);p.drawRect(8,3,8,6);p.drawRect(8,14,8,7);
    }else if(name=="Undo"||name=="Redo"){
        if(name=="Redo"){p.translate(24,0);p.scale(-1,1);}
        line(4,9,9,4);line(4,9,9,14);
        QPainterPath path;path.moveTo(4,9);path.cubicTo(16,8,20,9,20,19);p.drawPath(path);
    }else if(name=="Duplicate"){
        p.drawRoundedRect(3,3,12,12,2,2);p.setBrush(QColor("#162b42"));p.drawRoundedRect(9,9,12,12,2,2);
    }else if(name=="Delete"){
        line(4,6,20,6);line(9,3,15,3);p.drawRoundedRect(6,6,12,15,2,2);line(10,10,10,17);line(14,10,14,17);
    }else if(name=="Fit"){
        for(int k=0;k<4;k++){line(4,4,10,4);line(4,4,4,10);p.translate(24,0);p.rotate(90);}
    }else if(name=="Production"){
        p.drawRoundedRect(4,4,16,16,2,2);for(int y:{8,12,16})line(8,y,16,y);
    }else{
        line(12,3,12,15);line(7,10,12,15);line(17,10,12,15);line(4,16,4,20);line(4,20,20,20);line(20,20,20,16);
    }
    p.end();image.setDevicePixelRatio(2);return QIcon(image);
}
