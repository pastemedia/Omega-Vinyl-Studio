#pragma once
#include "precision_dialog.h"

// The workspace paints helpers outside the scene item list. Only artwork is exported.
struct Workspace : Canvas {
    symbols::Tiles *symbolList=nullptr;
    std::function<void(QPointF)> placeSymbol;
    bool acceptsSymbol(const QDropEvent *event) const{
        return symbolList&&symbolList->currentItem()&&event->mimeData()&&
            (event->source()==symbolList||event->mimeData()==symbolList->payload.data())&&
            event->mimeData()->data("application/x-omega-symbol")==symbolList->currentItem()->data(Qt::UserRole).toString().toUtf8();
    }
    void dragEnterEvent(QDragEnterEvent *event) override{
        if(acceptsSymbol(event))event->acceptProposedAction();else Canvas::dragEnterEvent(event);
    }
    void dragMoveEvent(QDragMoveEvent *event) override{
        if(!acceptsSymbol(event))return Canvas::dragMoveEvent(event);
        if(sceneRect().contains(mapToScene(event->pos())))event->acceptProposedAction();else event->ignore();
    }
    void dropEvent(QDropEvent *event) override{
        if(!acceptsSymbol(event))return Canvas::dropEvent(event);
        auto point=mapToScene(event->pos());
        if(placeSymbol&&sceneRect().contains(point)){placeSymbol(point);event->acceptProposedAction();}
        else event->ignore();
    }
    QVector<double> guides[2]; // index 0 = X coordinate, index 1 = Y coordinate
    precision::Notes notes;
    QLabel *corner=nullptr;
    bool aligned[2]={false,false};
    double alignment[2]={0,0};
    void setNotes(const precision::Notes &n){
        notes=n;corner->setText(precision::suffix(notes.unit));viewport()->update();
    }
    QWidget *ruler[2]{};
    bool dark=false;
    std::function<void()> onPaint;
    bool grid=true, snapping=true;
    double spacing=10;
    int pending=-1;
    double coordinate=0;
    std::function<void(QPointF)> pointer;
    std::function<void()> snapSelection;
    std::function<void()> editLettering;
    void mouseDoubleClickEvent(QMouseEvent *e) override{
        auto *item=dynamic_cast<::Shape*>(itemAt(e->pos()));
        if(e->button()==Qt::LeftButton&&item&&!item->locked&&item->layered()&&editLettering){
            scene()->clearSelection();
            item->setSelected(true);
            e->accept();
            QTimer::singleShot(0,this,editLettering);
            return;
        }
        Canvas::mouseDoubleClickEvent(e);
    }
    bool dragging=false;
    QPoint cursorPixel{-1,-1};
    QString snapSource[2];
    bool viewportEvent(QEvent *event) override{
        if(event->type()==QEvent::Leave){
            cursorPixel=QPoint(-1,-1);
            for(auto *r:ruler)if(r)r->update();
        }
        return Canvas::viewportEvent(event);
    }

    explicit Workspace(QGraphicsScene *s):Canvas(s){
        setFrameShape(QFrame::NoFrame);
        setViewportMargins(30,26,0,0);
        setMouseTracking(true);
        setViewportUpdateMode(FullViewportUpdate);
        for(int axis:{0,1}){
            auto *r=ruler[axis]=new QWidget(this);
            r->installEventFilter(this);
            r->setCursor(axis?Qt::SplitHCursor:Qt::SplitVCursor);
            r->setToolTip("Drag onto sheet to add a guide. Right-click a guide to delete.");
        }
        corner=new QLabel("mm",this);
        corner->setAlignment(Qt::AlignCenter);
        corner->setGeometry(0,0,30,26);
    }
    void resizeEvent(QResizeEvent *e) override{
        Canvas::resizeEvent(e);
        ruler[0]->setGeometry(30,0,viewport()->width(),26);
        ruler[1]->setGeometry(0,26,30,viewport()->height());
    }
    void paintEvent(QPaintEvent *e) override{
        Canvas::paintEvent(e);
        if(onPaint)onPaint();
        for(auto *r:ruler)r->update();
    }
    void ticks(int axis){
        QWidget *r=ruler[axis];
        QPainter p(r);
        p.fillRect(r->rect(),QColor(dark?"#223247":"#f5f7fa"));
        if(axis){p.translate(r->width(),0);p.rotate(90);}
        int length=axis?r->height():r->width(), depth=axis?r->width():r->height();
        double scale=transform().m11()*precision::factor(notes.unit),origin=axis?viewportTransform().dy():viewportTransform().dx();
        double power=std::pow(10.,std::floor(std::log10(65/scale)));
        double major=power;
        for(double factor:{1.,2.,5.,10.}){
            major=power*factor;
            if(major*scale>=65)break;
        }
        auto font=p.font();font.setPixelSize(11);p.setFont(font);
        double step=major/10;
        int start=int(std::floor(-origin/(step*scale)));
        for(int k=start;k*step*scale+origin<=length;++k){
            int pos=qRound(k*step*scale+origin);
            p.setPen(QColor("#8294a6"));
            p.drawLine(pos,depth-1,pos,depth-(k%10==0?11:k%5==0?7:4));
            if(k%10==0){
                p.setPen(QColor(dark?"#c3d9ed":"#30475e"));
                p.drawText(pos+3,12,QString::number(k*step,'g',7));
            }
        }
        int pos=axis?cursorPixel.y():cursorPixel.x();
        if(pos>=0){
            p.setPen(QPen(QColor(dark?"#56ead5":"#00837e"),2));
            p.drawLine(pos,0,pos,depth);
        }
        if(dragging&&aligned[axis]){
            int target=qRound(origin+alignment[axis]*transform().m11());
            p.fillRect(target-2,depth-12,5,12,QColor("#da3584"));
        }
    }
    bool eventFilter(QObject *obj,QEvent *event) override{
        if(obj!=ruler[0]&&obj!=ruler[1])return Canvas::eventFilter(obj,event);
        int axis=obj==ruler[0]?0:1;
        if(event->type()==QEvent::Paint){ticks(axis);return true;}
        if(event->type()==QEvent::MouseButtonPress||event->type()==QEvent::MouseMove||
           event->type()==QEvent::MouseButtonRelease){
            auto *e=static_cast<QMouseEvent*>(event);
            if(event->type()==QEvent::MouseButtonPress&&e->button()==Qt::LeftButton)pending=1-axis;
            if(pending<0)return false;
            QPoint pixel=viewport()->mapFromGlobal(e->globalPos());
            QPointF pt=mapToScene(pixel);
            coordinate=qRound64((pending?pt.y():pt.x())*100)/100.;
            if(pointer)pointer(pt);
            if(event->type()==QEvent::MouseButtonRelease){
                if(viewport()->rect().contains(pixel)&&sceneRect().contains(pt))addGuide(pending,coordinate);
                pending=-1;
            }
            viewport()->update();
            return true;
        }
        return false;
    }
    void addGuide(int axis,double value){
        if(guides[axis].size()>=10000||guides[axis].contains(value))return;
        guides[axis].append(value);
        changed();
    }
    std::function<QRectF()> selectionBox;
    std::function<void(QTransform)> applySelection;
    int grip=-1;
    QRectF original;
    QTransform pendingTransform;
    QPointF startPoint;
    QVector<QPointF> grips(QRectF box) const{
        auto c=box.center();
        return {box.topLeft(),box.topRight(),box.bottomRight(),box.bottomLeft(),
                QPointF(c.x(),box.top()-27/transform().m11())};
    }
    void dragGrip(QPointF pos,bool constrain){
        QTransform t;
        if(grip==4){
            auto c=original.center();
            double angle=QLineF(c,pos).angleTo(QLineF(c,startPoint));
            if(constrain)angle=std::round(angle/15)*15;
            t.translate(c.x(),c.y());t.rotate(angle);t.translate(-c.x(),-c.y());
        }else{
            auto fixed=grips(original)[(grip+2)%4];
            auto span=grips(original)[grip]-fixed;
            auto delta=pos-startPoint;
            double sx=span.x()?qBound(.001,1+delta.x()/span.x(),1000.):1;
            double sy=span.y()?qBound(.001,1+delta.y()/span.y(),1000.):1;
            if(constrain)sx=sy=std::abs(sx-1)>std::abs(sy-1)?sx:sy;
            t.translate(fixed.x(),fixed.y());t.scale(sx,sy);t.translate(-fixed.x(),-fixed.y());
        }
        pendingTransform=t;viewport()->update();
    }
    void keyPressEvent(QKeyEvent *e) override{
        if(grip>=0&&e->key()==Qt::Key_Escape){grip=-1;viewport()->update();return;}
        Canvas::keyPressEvent(e);
    }
    void mousePressEvent(QMouseEvent *e) override{
        if(e->button()==Qt::LeftButton&&selectionBox&&!(e->modifiers()&Qt::ControlModifier)){
            original=selectionBox();
            if(!original.isNull()){
                auto handles=grips(original);
                for(int k=0;k<handles.size();++k)if(QLineF(mapFromScene(handles[k]),e->pos()).length()<6){
                    grip=k;pendingTransform.reset();startPoint=mapToScene(e->pos());
                    e->accept();return;
                }
            }
        }
        if(e->button()==Qt::RightButton){
            QPointF pos=mapToScene(e->pos());
            double best=6/transform().m11();
            int found=-1,index=-1;
            for(int axis:{0,1})for(int k=0;k<guides[axis].size();k++){
                double dist=qAbs(guides[axis][k]-(axis?pos.y():pos.x()));
                if(dist<best){best=dist;found=axis;index=k;}
            }
            if(found>=0){guides[found].removeAt(index);changed();return;}
        }
        Canvas::mousePressEvent(e);
        dragging=e->button()==Qt::LeftButton&&scene()->mouseGrabberItem();
    }
    void mouseMoveEvent(QMouseEvent *e) override{
        cursorPixel=e->pos();
        for(auto *r:ruler)r->update();
        if(grip>=0){dragGrip(mapToScene(e->pos()),e->modifiers()&Qt::ShiftModifier);return;}
        aligned[0]=aligned[1]=false;
        Canvas::mouseMoveEvent(e);
        if(pointer)pointer(mapToScene(e->pos()));
        if(dragging&&scene()->mouseGrabberItem()&&(e->buttons()&Qt::LeftButton)&&snapping&&
           !(e->modifiers()&Qt::AltModifier)&&snapSelection)snapSelection();
    }
    void mouseReleaseEvent(QMouseEvent *e) override{
        if(grip>=0&&e->button()==Qt::LeftButton){
            dragGrip(mapToScene(e->pos()),e->modifiers()&Qt::ShiftModifier);
            grip=-1;
            if(!pendingTransform.isIdentity()&&applySelection)applySelection(pendingTransform);
            viewport()->update();return;
        }
        dragging=false;aligned[0]=aligned[1]=false;viewport()->update();
        Canvas::mouseReleaseEvent(e);
    }
    static QVector<double> anchors(QRectF b,int axis){
        if(axis)return {b.top(),b.center().y(),b.bottom()};
        return {b.left(),b.center().x(),b.right()};
    }
    double correction(QRectF moving,int axis,const QVector<QRectF> &others){
        aligned[axis]=false;
        auto points=anchors(moving,axis);
        double best=6/transform().m11(),delta=0;
        snapSource[axis].clear();
        auto consider=[&](double target,double point,const char *source){
            double d=target-point;
            if(qAbs(d)<best){best=qAbs(d);delta=d;alignment[axis]=target;snapSource[axis]=source;aligned[axis]=true;}
        };
        for(double t:guides[axis])for(double pt:points)consider(t,pt,"Guide");
        for(double t:anchors(sceneRect(),axis))for(double pt:points)consider(t,pt,"Sheet");
        for(auto b:others)for(double t:anchors(b,axis))for(double pt:points)consider(t,pt,"Object");
        // Prefer explicit guides and artwork when grid lines are dense.
        if(grid&&best>=6/transform().m11()){
            double edge=points.first();
            consider(std::round(edge/spacing)*spacing,edge,"Grid");
        }
        return delta;
    }
    void drawBackground(QPainter *p,const QRectF &area) override{
        p->fillRect(area,QColor(dark?"#101b2a":"#cbd4df"));
        p->fillRect(sceneRect(),Qt::white);
        QRectF box=area.intersected(sceneRect());
        if(grid&&!box.isEmpty()){
            p->save();p->setRenderHint(QPainter::Antialiasing,false);
            double step=spacing;
            while(step*transform().m11()<7)step*=5;
            for(int axis:{0,1}){
                int first=int(std::ceil((axis?box.top():box.left())/step));
                for(int i=first;i*step<=(axis?box.bottom():box.right());i++){
                    p->setPen(QPen(QColor(i%5?"#eef2f6":"#dbe4ec"),0));
                    if(axis)p->drawLine(QLineF(box.left(),i*step,box.right(),i*step));
                    else p->drawLine(QLineF(i*step,box.top(),i*step,box.bottom()));
                }
            }
            p->restore();
        }
        p->setPen(QPen(QColor("#94a4b5"),0));p->drawRect(sceneRect());
    }
    void drawForeground(QPainter *p,const QRectF &area) override{
        auto line=[&](int axis,double v){
            if(axis)p->drawLine(QLineF(area.left(),v,area.right(),v));
            else p->drawLine(QLineF(v,area.top(),v,area.bottom()));
        };
        p->setPen(QPen(QColor("#039ebc"),0,Qt::DashLine));
        for(int axis:{0,1})for(double v:guides[axis])line(axis,v);
        if(pending>=0){p->setPen(QPen(QColor("#ee7033"),0));line(pending,coordinate);}
        if(dragging){
            p->setPen(QPen(QColor("#cc368d"),0,Qt::DashLine));
            QStringList hints;
            for(int axis:{0,1})if(aligned[axis]){
                line(axis,alignment[axis]);
                hints<<(QString(axis?"Y  ":"X  ")+snapSource[axis]);
            }
            if(!hints.isEmpty()&&cursorPixel.x()>=0){
                p->save();p->resetTransform();
                QString label=hints.join("   /   ");
                QRect badge=p->fontMetrics().boundingRect(label).adjusted(-9,-5,9,5);
                badge.moveTopLeft(cursorPixel+QPoint(15,18));
                if(badge.right()>=viewport()->width())badge.moveRight(viewport()->width()-1);
                if(badge.bottom()>=viewport()->height())badge.moveBottom(cursorPixel.y()-14);
                p->setPen(Qt::NoPen);p->setBrush(QColor("#872455"));p->drawRoundedRect(badge,4,4);
                p->setPen(Qt::white);p->drawText(badge,Qt::AlignCenter,label);
                p->restore();
            }
        }
        for(auto &d:notes.list)d.draw(*p,notes.unit,14/transform().m11());
        if(!selectionBox)return;
        QRectF box=grip<0?selectionBox():original;
        if(box.isNull())return;
        p->save();
        if(grip>=0)p->setTransform(pendingTransform,true);
        auto handles=grips(box);
        p->setPen(QPen(QColor("#1273c5"),0,Qt::DashLine));p->setBrush(Qt::NoBrush);
        p->drawRect(box);p->drawLine(QPointF(box.center().x(),box.top()),handles[4]);
        p->setPen(QPen(QColor("#075b9a"),0));p->setBrush(Qt::white);
        double size=4.5/transform().m11();
        for(int i=0;i<4;++i)p->drawRect(QRectF(handles[i]-QPointF(size,size),QSizeF(2*size,2*size)));
        p->setBrush(QColor("#00bda2"));p->drawEllipse(handles[4],size,size);
        p->restore();
    }
};
