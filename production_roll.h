#pragma once
#include "material.h"
#include "vinyl.h"

namespace rollstudio {
// All placement coordinates stay on the full panel. Only remove unused space
// at the top on output, preserving the lower-left origin across colour passes.
struct Layout {
    material::Settings settings;
    material::Plan plan;
    int marks=0;
    struct Move {int panel,piece;QPointF position;};
    QVector<Move> undo;
    void nest(const material::Art &art,material::Settings s,int registration){
        marks=registration;undo.clear();
        s.width=std::floor(s.width*40)/40;s.height=std::floor(s.height*40)/40;
        s.margin=material::roundUp(s.margin+(marks?9:0));s.gap=material::roundUp(s.gap);
        settings=s;plan=material::make(art,s);
        if(!plan.error.isEmpty()){plan.sheets.clear();return;}
        for(auto &sheet:plan.sheets){
            double shift=s.height-sheet.length;
            for(auto &part:sheet.art)part.path.translate(0,shift);
            for(auto &box:sheet.boxes)box.translate(0,shift);
        }
    }
    QRectF envelope(int panel)const{
        QRectF b;
        for(auto r:plan.sheets[panel].boxes)b|=r;
        return b;
    }
    QPainterPath registration(int panel)const{return vinyl::registration(envelope(panel),marks,6);}
    QRectF usable()const{
        double m=settings.margin;
        return QRectF(m,m,settings.width-2*m,settings.height-2*m);
    }
    bool allowed(int panel,int piece,QPointF position)const{
        if(settings.mode==material::Tiles||panel<0||panel>=plan.sheets.size())return false;
        const auto &boxes=plan.sheets[panel].boxes;
        if(piece<0||piece>=boxes.size()||!std::isfinite(position.x())||!std::isfinite(position.y()))return false;
        auto box=boxes[piece];box.moveTopLeft(position);
        if(!usable().adjusted(-1e-7,-1e-7,1e-7,1e-7).contains(box))return false;
        double gap=settings.gap;
        for(int i=0;i<boxes.size();++i)
            if(i!=piece&&boxes[i].intersects(box.adjusted(-gap+1e-7,-gap+1e-7,gap-1e-7,gap-1e-7)))return false;
        return true;
    }
    bool move(int panel,int piece,QPointF position,bool remember=true){
        if(!allowed(panel,piece,position))return false;
        auto &sheet=plan.sheets[panel];
        const int count=sheet.art.size()/sheet.boxes.size();
        auto &box=sheet.boxes[piece];
        auto delta=position-box.topLeft();
        if(delta.isNull())return true;
        if(remember)undo.append({panel,piece,box.topLeft()});
        for(int i=piece*count;i<(piece+1)*count;++i)sheet.art[i].path.translate(delta);
        box.moveTopLeft(position);
        sheet.length=material::roundUp(settings.height-envelope(panel).top()+settings.margin);
        return true;
    }
    QStringList colours(int panel)const{
        QStringList result;QSet<QString> seen;
        for(const auto &part:plan.sheets.at(panel).art){
            auto ink=part.colour.name();
            if(!seen.contains(ink)){seen.insert(ink);result<<ink;}
        }
        return result;
    }
    material::Art pass(int panel,QString colour)const{
        material::Art result;
        const auto &sheet=plan.sheets.at(panel);
        for(const auto &part:sheet.art)if(part.colour.name()==colour)result<<part;
        if(result.isEmpty())return {};
        if(marks)result.append({registration(panel),QColor(colour)});
        for(auto &part:result)part.path.translate(0,sheet.length-settings.height);
        return result;
    }
};

struct Map:QWidget {
    Layout &layout;
    int panel=0,piece=0;
    QString colour;
    bool dragging=false;
    QPointF grabOffset,proposed;
    std::function<void(QString)> changed;
    explicit Map(Layout &model):layout(model){
        setMinimumSize(390,270);setFocusPolicy(Qt::StrongFocus);
        setToolTip("Drag a copy to reposition it. Arrow keys move 1 mm. Shift moves 0.1 mm.");
    }
    QTransform mapping()const{
        auto &s=layout.settings;
        double scale=qMin((width()-86.)/s.width,(height()-88.)/s.height);
        QTransform t;t.translate((width()-scale*s.width)/2,(height()-scale*s.height)/2+6);
        t.scale(scale,scale);return t;
    }
    void paintEvent(QPaintEvent *) override{
        QPainter p(this);p.fillRect(rect(),QColor("#dce5ed"));p.setRenderHint(QPainter::Antialiasing);
        if(layout.plan.sheets.isEmpty()){
            p.setPen(QColor("#34516c"));p.drawText(rect().adjusted(25,25,-25,-25),Qt::AlignCenter|Qt::TextWordWrap,layout.plan.error);return;
        }
        const auto &s=layout.settings;
        const auto &sheet=layout.plan.sheets[panel];
        auto transform=mapping();auto paper=transform.mapRect(QRectF(0,0,s.width,s.height));
        auto a=paper.topLeft(),b=paper.bottomRight();
        p.fillRect(paper.translated(4,5),QColor(15,39,58,35));p.fillRect(paper,Qt::white);
        double start=a.y()-22;
        QLinearGradient tube(0,start,0,a.y()+1);
        tube.setColorAt(0,QColor("#8d9eac"));tube.setColorAt(.3,Qt::white);tube.setColorAt(.7,QColor("#e1e8ee"));tube.setColorAt(1,QColor("#8094a5"));
        p.setPen(Qt::NoPen);p.setBrush(QColor("#566c7f"));p.drawRoundedRect(QRectF(a.x()-12,start+4,paper.width()+24,14),6,6);
        p.setBrush(tube);p.drawRoundedRect(QRectF(a.x(),start,paper.width(),23),4,4);
        p.setPen(QColor("#486078"));
        double step=1;while(step*transform.m11()<54)step*=step*transform.m11()<12?5:2;
        for(double x=0;x<=s.width;x+=step){
            double at=a.x()+x*transform.m11();
            p.drawLine(QPointF(at,b.y()),QPointF(at,b.y()+5));
            p.drawText(QRectF(at-25,b.y()+5,50,22),Qt::AlignCenter,QString::number(x));
        }
        for(double y=0;y<=s.height;y+=step){
            double at=b.y()-y*transform.m11();
            p.drawLine(QPointF(a.x()-5,at),QPointF(a.x(),at));
            p.drawText(QRectF(a.x()-44,at-10,36,20),Qt::AlignRight|Qt::AlignVCenter,QString::number(y));
        }
        p.save();p.setTransform(transform);
        p.fillRect(QRectF(0,0,s.width,qMax(0.,s.height-sheet.length)),QColor("#eff3f6"));
        p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#98b0c4"),0,Qt::DashLine));p.drawRect(layout.usable());
        int per=sheet.art.size()/sheet.boxes.size();
        for(int i=0;i<sheet.art.size();++i){
            const auto &part=sheet.art[i];auto ink=part.colour;
            if(!colour.isEmpty()&&ink.name()!=colour)ink=QColor("#dce3e9");
            p.save();
            if(dragging&&i/per==piece)p.translate(proposed-sheet.boxes[piece].topLeft());
            p.setPen(QPen(ink.lightness()>235?QColor("#8694a2"):ink,0));
            p.setBrush(part.stroke||!curves::closed(part.path)?QBrush(Qt::NoBrush):QBrush(ink));p.drawPath(part.path);p.restore();
        }
        if(layout.marks)p.fillPath(layout.registration(panel),QColor("#142e47"));
        if(piece>=0&&piece<sheet.boxes.size()&&s.mode!=material::Tiles){
            auto box=sheet.boxes[piece];if(dragging)box.moveTopLeft(proposed);
            QColor accent(dragging&&!layout.allowed(panel,piece,proposed)?"#c13242":"#1974c2");
            QPen pen(accent,1.5,Qt::DashLine);pen.setCosmetic(true);p.setPen(pen);p.setBrush(Qt::NoBrush);
            p.drawRect(box);p.setPen(Qt::NoPen);p.setBrush(accent);
            double r=3.5/transform.m11();
            for(auto pt:{box.topLeft(),box.topRight(),box.bottomLeft(),box.bottomRight()})p.drawEllipse(pt,r,r);
        }
        p.restore();p.setPen(Qt::NoPen);p.setBrush(QColor("#d2691e"));p.drawEllipse(paper.bottomLeft(),4,4);
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton||layout.plan.sheets.isEmpty()||layout.settings.mode==material::Tiles)return;
        auto pt=mapping().inverted().map(e->localPos());
        const auto &boxes=layout.plan.sheets[panel].boxes;
        for(int i=0;i<boxes.size();++i)if(boxes[i].contains(pt)){
            piece=i;dragging=true;proposed=boxes[i].topLeft();grabOffset=pt-proposed;
            setCursor(Qt::ClosedHandCursor);update();changed({});return;
        }
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(!dragging)return;
        auto target=mapping().inverted().map(e->localPos())-grabOffset;
        proposed={qRound(target.x()*40)/40.,qRound(target.y()*40)/40.};update();
    }
    void mouseReleaseEvent(QMouseEvent *e)override{
        if(!dragging||e->button()!=Qt::LeftButton)return;
        dragging=false;unsetCursor();
        changed(layout.move(panel,piece,proposed)?QString():"Move rejected. Check panel margins and spacing.");update();
    }
    void keyPressEvent(QKeyEvent *e)override{
        if(dragging||layout.plan.sheets.isEmpty()||layout.settings.mode==material::Tiles)return;
        QPointF dir;
        switch(e->key()){
        case Qt::Key_Left:dir={-1,0};break;
        case Qt::Key_Right:dir={1,0};break;
        case Qt::Key_Down:dir={0,1};break;
        case Qt::Key_Up:dir={0,-1};break;
        default:QWidget::keyPressEvent(e);return;
        }
        auto target=layout.plan.sheets[panel].boxes[piece].topLeft()+dir*(e->modifiers()&Qt::ShiftModifier?.1:1.);
        changed(layout.move(panel,piece,target)?QString():"Move rejected. Check panel margins and spacing.");update();
    }
};
}
