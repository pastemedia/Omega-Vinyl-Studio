#pragma once
#include "vector_edit.h"

namespace bezier {
using Path=QPainterPath;
struct Anchor { QPointF point,tangent; };

inline QPointF constrain(QPointF delta){
    QLineF ray(QPointF(),delta);
    ray.setAngle(45*qRound(ray.angle()/45));
    return ray.p2();
}

struct Stroke {
    Path prefix;
    QVector<Anchor> added;
    bool closed=false;
    bool empty()const{return prefix.isEmpty()&&added.isEmpty();}
    QPointF first()const{return prefix.isEmpty()?added.first().point:QPointF(prefix.elementAt(0));}
    QPointF last()const{return added.isEmpty()?prefix.currentPosition():added.last().point;}
    bool canClose()const{return !closed&&!empty()&&first()!=last();}
    void back(){
        if(closed)closed=false;
        else if(!added.isEmpty())added.removeLast();
    }
    static void append(Path &p,QPointF out,Anchor next){
        if(out.isNull()&&next.tangent.isNull())p.lineTo(next.point);
        else p.cubicTo(p.currentPosition()+out,next.point-next.tangent,next.point);
    }
    QPointF initialTangent()const{
        int i=prefix.elementCount()-2;
        return curves::handle(prefix,i)?prefix.currentPosition()-QPointF(prefix.elementAt(i)):QPointF();
    }
    Anchor seam()const{
        if(prefix.isEmpty())return added.first();
        QPointF tangent;
        if(prefix.elementAt(1).isCurveTo())tangent=QPointF(prefix.elementAt(1))-first();
        return {first(),tangent};
    }
    Path guide(Anchor next)const{
        Path p;
        if(!empty()&&next.point!=last()){
            p.moveTo(last());
            append(p,added.isEmpty()?initialTangent():added.last().tangent,next);
        }
        return p;
    }
    Path path()const{
        Path p=prefix;
        QPointF out=initialTangent();
        for(const auto &a:added){
            if(!p.elementCount())p.moveTo(a.point);
            else append(p,out,a);
            out=a.tangent;
        }
        if(closed){
            append(p,out,seam());
            p.closeSubpath();
        }
        return p;
    }
};

struct Board:QGraphicsView {
    Stroke stroke;
    QVector<QPointF> targets;
    QPointF cursorPoint,down;
    Anchor pending;
    bool dragging=false,hovering=false,snapping=true,closing=false,snapped=false;
    std::function<void()> refresh;
    explicit Board(QGraphicsScene *scene):QGraphicsView(scene){
        setRenderHint(QPainter::Antialiasing);setMouseTracking(true);
        setCursor(Qt::CrossCursor);setTransformationAnchor(AnchorUnderMouse);
        setBackgroundBrush(QColor("#e8eef3"));
    }
    void updateView(){viewport()->update();refresh();}
    void clearPreview(){hovering=dragging=closing=snapped=false;updateView();}
    void locate(QPointF pt,Qt::KeyboardModifiers keys){
        hovering=true;snapped=closing=false;
        double radius=9/transform().m11();
        if((keys&Qt::ShiftModifier)&&!stroke.empty())pt=stroke.last()+constrain(pt-stroke.last());
        if(!(keys&Qt::AltModifier)){
            if(stroke.canClose()&&QLineF(pt,stroke.first()).length()<radius){
                pt=stroke.first();closing=true;
            }else if(snapping){
                for(auto target:targets){
                    double distance=QLineF(pt,target).length();
                    if(distance<radius){radius=distance;cursorPoint=target;snapped=true;}
                }
                if(snapped)pt=cursorPoint;
            }
        }
        if(stroke.canClose()&&pt==stroke.first())closing=true;
        cursorPoint=pt;pending={pt,{}};
    }
    Stroke preview()const{
        Stroke copy=stroke;
        if(hovering&&!copy.closed){
            if(closing)copy.closed=true;
            else if(copy.empty()||pending.point!=copy.last())copy.added.append(pending);
        }
        return copy;
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton||stroke.closed)return;
        down=mapToScene(e->pos());locate(down,e->modifiers());dragging=true;updateView();
    }
    void motion(QMouseEvent *e){
        auto pt=mapToScene(e->pos());
        if(!dragging)locate(pt,e->modifiers());
        else if(!closing){
            auto delta=pt-down;
            if(QLineF(down,pt).length()*transform().m11()<3)delta={};
            pending.tangent=(e->modifiers()&Qt::ShiftModifier)?constrain(delta):delta;
        }
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(!stroke.closed){motion(e);updateView();}
    }
    void mouseReleaseEvent(QMouseEvent *e)override{
        if(!dragging||e->button()!=Qt::LeftButton)return;
        motion(e);stroke=preview();clearPreview();
    }
    void leaveEvent(QEvent *e)override{
        if(!dragging)clearPreview();
        QGraphicsView::leaveEvent(e);
    }
    void wheelEvent(QWheelEvent *e)override{
        double k=e->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*k>.01&&transform().m11()*k<150)scale(k,k);
        if(!dragging)clearPreview();
    }
    void drawForeground(QPainter *p,const QRectF &)override{
        p->save();
        auto map=p->worldTransform();
        p->resetTransform();
        auto dot=[&](QPointF point,QColor colour,double r,bool square=false){
            p->setBrush(colour);p->setPen(QPen(Qt::white,1.4));
            auto center=map.map(point);
            if(square)p->drawRect(QRectF(center-QPointF(r,r),QSizeF(2*r,2*r)));
            else p->drawEllipse(center,r,r);
        };
        for(auto t:targets)if(snapping)dot(t,QColor("#8b9dac"),3);
        p->setBrush(Qt::NoBrush);
        if(hovering&&!stroke.closed){
            p->setPen(QPen(QColor("#008678"),2,Qt::DashLine));
            p->drawPath(map.map(stroke.guide(closing?stroke.seam():pending)));
        }
        p->setPen(QPen(QColor("#163d60"),2.2));
        p->drawPath(map.map(stroke.path()));
        auto drawAnchor=[&](Anchor a){
            if(!a.tangent.isNull()){
                auto l=a.point-a.tangent,r=a.point+a.tangent;
                p->setPen(QPen(QColor("#cc811d"),1,Qt::DashLine));
                p->drawLine(map.map(l),map.map(r));
                for(auto t:{l,r})dot(t,QColor("#e89121"),4);
            }
            dot(a.point,QColor("#0a7c78"),4.5,true);
        };
        for(auto a:stroke.added)drawAnchor(a);
        if(!stroke.empty()){
            dot(stroke.first(),QColor("#008678"),6);
            if(!stroke.closed)dot(stroke.last(),QColor("#204d86"),5,true);
        }
        if(hovering&&!stroke.closed){
            if(!closing)drawAnchor(pending);
            if(closing||snapped){
                p->setBrush(Qt::NoBrush);p->setPen(QPen(QColor("#008678"),2));
                p->drawEllipse(map.map(cursorPoint),10,10);
            }
        }
        p->restore();
    }
};

struct Dialog:QDialog {
    QGraphicsScene paper;
    Board board{&paper};
    QComboBox mode;
    QCheckBox snap{"Snap endpoints"};
    QPushButton back{"Backspace"},closePath{"Close path"},fit{"Fit"};
    QLabel status;
    QDialogButtonBox buttons{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    Path original;
    QVector<QPointF> otherEnds;
    QRectF page;
    Dialog(QWidget *parent,QRectF sheet,Path source,const QVector<Path> &others)
        :QDialog(parent),original(source),page(sheet){
        setWindowTitle("Bézier pen");resize(920,650);
        setStyleSheet("QComboBox:disabled{color:#274d66;background:#e6eef4;}"
                      "QPushButton:disabled{color:#8494a2;background:#edf1f4;border-color:#dbe2e8;}"
                      "QPushButton#finish:enabled{background:#007774;color:white;border-color:#006865;}");
        auto *layout=new QVBoxLayout(this);
        auto *row=new QHBoxLayout;layout->addLayout(row);
        mode.addItem("New path");
        if(!original.isEmpty())mode.addItems({"Continue from end","Continue from start"});
        row->addWidget(&mode);row->addWidget(&snap);snap.setChecked(true);row->addStretch();
        for(auto *b:{&back,&closePath,&fit}){row->addWidget(b);b->setAutoDefault(false);}
        layout->addWidget(&board,1);
        layout->addWidget(new QLabel("Click for a corner or drag for a smooth node.   Shift  45°   ·   Alt  Ignore snaps   ·   C  Close   ·   Enter  Finish"));
        auto *footer=new QHBoxLayout;layout->addLayout(footer);
        footer->addWidget(&status);footer->addStretch();footer->addWidget(&buttons);
        auto *finish=buttons.button(QDialogButtonBox::Ok);
        finish->setText("Finish path");finish->setObjectName("finish");finish->setDefault(true);
        paper.addRect(page,QPen(QColor("#b8c7d1"),0),Qt::white);
        QPen ghost(QColor("#9aafbe"),0);
        for(const auto &path:others){
            paper.addPath(path,ghost);
            int start=0;
            for(int i=1;i<=path.elementCount();++i){
                if(i<path.elementCount()&&!path.elementAt(i).isMoveTo())continue;
                QPointF a=path.elementAt(start),b=path.elementAt(i-1);
                if(a!=b)otherEnds<<a<<b;
                start=i;
            }
        }
        auto *reference=paper.addPath(original,ghost);
        board.refresh=[this,finish]{
            auto &s=board.stroke;
            bool changed=s.closed||!s.added.isEmpty();
            mode.setEnabled(!changed&&!board.dragging);
            back.setEnabled(changed||board.dragging);
            closePath.setEnabled(s.canClose()&&!board.dragging);
            finish->setEnabled(changed&&!board.dragging&&(s.closed||!s.prefix.isEmpty()||s.added.size()>1));
            QString label=s.closed?"Closed contour":board.closing?"Click to close":board.snapped?"Endpoint snap":
                          s.empty()?"Place first anchor":"Open path";
            QString count=s.added.size()==1?"1 new node":QString("%1 new nodes").arg(s.added.size());
            status.setText(label+"    /    "+count);
        };
        auto selectMode=[this,reference](int index){
            board.stroke.prefix=index==2?original.toReversed():index==1?original:Path();
            reference->setVisible(index==0);
            board.targets=otherEnds;
            if(index==0&&!original.isEmpty())board.targets<<QPointF(original.elementAt(0))<<original.currentPosition();
            board.clearPreview();
        };
        connect(&mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,selectMode);
        connect(&snap,&QCheckBox::toggled,this,[this](bool enabled){board.snapping=enabled;board.clearPreview();});
        connect(&back,&QPushButton::clicked,this,[this]{
            if(!board.dragging)board.stroke.back();
            board.clearPreview();
        });
        back.setShortcut(Qt::Key_Backspace);
        connect(&closePath,&QPushButton::clicked,this,[this]{board.stroke.closed=true;board.clearPreview();});
        closePath.setShortcut(Qt::Key_C);
        connect(&buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        auto zoom=[this]{
            QRectF bounds=page.united(original.controlPointRect()).united(board.stroke.path().controlPointRect());
            double pad=qMax(bounds.width(),bounds.height())*.04;
            paper.setSceneRect(bounds.adjusted(-pad,-pad,pad,pad));
            board.fitInView(paper.sceneRect(),Qt::KeepAspectRatio);
        };
        connect(&fit,&QPushButton::clicked,this,zoom);
        selectMode(0);QTimer::singleShot(0,this,zoom);
    }
};
}
