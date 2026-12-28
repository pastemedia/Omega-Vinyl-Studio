#pragma once
#include "vector_edit.h"
#include "design.h"

namespace nodes {
using Path=QPainterPath;

// A closing endpoint and its MoveTo are one selectable anchor.
inline int canonical(const Path &p,int i){
    if(i<0||curves::handle(p,i)||p.elementAt(i).isMoveTo()||
       (i+1<p.elementCount()&&!p.elementAt(i+1).isMoveTo()))return i;
    int start=i;
    while(start&&!p.elementAt(start).isMoveTo())--start;
    return QPointF(p.elementAt(start))==QPointF(p.elementAt(i))?start:i;
}
inline int incoming(const Path &p,int i){
    if(i<0||!p.elementAt(i).isMoveTo())return i;
    int end=i;
    while(end+1<p.elementCount()&&!p.elementAt(end+1).isMoveTo())++end;
    return end!=i&&canonical(p,end)==i?end:-1;
}
inline Path translate(const Path &base,const QSet<int> &anchors,QPointF delta){
    Path result=base;
    // Read adjacency from the original so crossing an open endpoint cannot
    // accidentally weld a seam midway through a group translation.
    int owner=-1;
    for(int i=0;i<base.elementCount();++i){
        if(!curves::handle(base,i))owner=canonical(base,i);
        else if(!base.elementAt(i).isCurveTo())owner=canonical(base,i+1);
        if(anchors.contains(owner))curves::set(result,i,QPointF(base.elementAt(i))+delta);
    }
    return result;
}
struct Hit {
    int segment=-1;
    double t=0;
};
inline Hit nearest(const Path &p,QPointF point,double radius){
    Hit hit;
    for(int i=1;i<p.elementCount();++i){
        if(p.elementAt(i).isMoveTo())continue;
        bool cubic=p.elementAt(i).isCurveTo();
        QPointF a=p.elementAt(i-1),b=p.elementAt(i);
        QPointF c=cubic?QPointF(p.elementAt(i+1)):b,d=cubic?QPointF(p.elementAt(i+2)):b;
        auto at=[&](double t){
            double u=1-t;
            return cubic?a*(u*u*u)+b*(3*u*u*t)+c*(3*u*t*t)+d*(t*t*t):a+(d-a)*t;
        };
        // Project onto short chords, then refine the closest parameter.
        int steps=cubic?48:1;
        // Chord interpolation error is bounded by max |B second derivative| / (8 * steps²).
        double error=cubic?.75*qMax(QLineF(a+c,2*b).length(),QLineF(b+d,2*c).length())/(steps*steps):0;
        QPointF prev=a;
        for(int j=1;j<=steps;++j){
            QPointF next=at(double(j)/steps),v=next-prev;
            double length2=QPointF::dotProduct(v,v);
            if(length2>0){
                double f=qBound(0.,QPointF::dotProduct(point-prev,v)/length2,1.);
                if(QLineF(point,prev+v*f).length()<radius+error){
                    double t=(j-1+f)/steps;
                    if(cubic){
                        double lo=double(j-1)/steps,hi=double(j)/steps;
                        for(int k=0;k<18;++k){
                            double l=(2*lo+hi)/3,r=(lo+2*hi)/3;
                            if(QLineF(point,at(l)).length()<QLineF(point,at(r)).length())hi=r;
                            else lo=l;
                        }
                        t=(lo+hi)/2;
                    }
                    double dist=QLineF(point,at(t)).length();
                    if(dist<radius){radius=dist;hit={i,t};}
                }
            }
            prev=next;
        }
        if(cubic)i+=2;
    }
    return hit;
}
inline Path reshape(const Path &base,Hit hit,QPointF delta){
    int i=hit.segment;
    if(i<1||delta.isNull())return base;
    bool line=base.elementAt(i).isLineTo();
    if(line&&base.elementCount()>2998)return base;
    Path result=line?design::subdivide(base,i,true):base;
    if(result.elementCount()!=base.elementCount()+(line?2:0))return base;
    // Equal handle displacement moves B(t) by 3t(1-t) times that amount.
    // Limit leverage close to endpoints to avoid extreme control points.
    QPointF offset=delta/qMax(.12,3*hit.t*(1-hit.t));
    for(int k:{i,i+1})curves::set(result,k,QPointF(result.elementAt(k))+offset);
    return result;
}

inline bool edit(QWidget *parent,Path &path,QVector<Path> &pieces){
    QDialog dlg(parent);
    dlg.setWindowTitle("Edit nodes and curves");
    dlg.resize(900,630);
    dlg.setStyleSheet("QPushButton:disabled { color:#8594a1; background:#edf1f4; border-color:#dbe2e8; }"
                      "QPushButton#position:enabled { color:white; background:#007774; border-color:#006865; }");
    QVBoxLayout layout(&dlg);
    QHBoxLayout tools,coords;
    layout.addLayout(&tools);layout.addLayout(&coords);
    QGraphicsScene scene;
    Canvas view(&scene);view.changed=[]{};
    view.setRenderHint(QPainter::Antialiasing);
    view.setBackgroundBrush(QColor("#f5f8fa"));
    view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    layout.addWidget(&view,1);
    QLabel hint("Shift-click or drag a box to select anchors. Drag a segment to bend it. Wheel to zoom.");
    layout.addWidget(&hint);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    layout.addWidget(&buttons);
    QObject::connect(&buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
    QObject::connect(&buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
    auto button=[](QHBoxLayout &row,QString label){
        auto *b=new QPushButton(label);b->setAutoDefault(false);row.addWidget(b);return b;
    };
    QComboBox mode;mode.addItems({"Corner","Smooth","Symmetrical"});
    tools.addWidget(new QLabel("Handles"));tools.addWidget(&mode);
    auto *bend=button(tools,"Line to cubic"),*split=button(tools,"Split segment");
    auto *close=button(tools,"Close path"),*cut=button(tools,"Break path");
    tools.addStretch();
    auto *undo=button(tools,"Undo"),*redo=button(tools,"Redo"),*fit=button(tools,"Fit");
    undo->setShortcut(QKeySequence::Undo);redo->setShortcut(QKeySequence("Ctrl+Shift+Z"));
    QLabel status;coords.addWidget(&status);coords.addStretch();
    QDoubleSpinBox x,y;
    for(auto *field:{&x,&y}){
        field->setDecimals(3);field->setRange(-1000000,1000000);field->setSuffix(" mm");
        field->setSingleStep(.1);
        field->setObjectName(field==&x?"nodeX":"nodeY");
        coords.addWidget(new QLabel(field==&x?"X":"Y"));coords.addWidget(field);
    }
    auto *apply=button(coords,"Set position");
    apply->setObjectName("position");
    apply->setDefault(true);
    cut->setToolTip("Finish editing and create two objects at the active internal anchor");
    mode.setToolTip("Applies when moving a control handle between two cubic segments");
    auto zoom=[&]{
        auto box=path.controlPointRect();double pad=qMax(1.,qMax(box.width(),box.height())*.14);
        scene.setSceneRect(box.adjusted(-pad,-pad,pad,pad));
        view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
    };
    int picked=-1;
    QSet<int> selected,initial;
    Path base;
    QVector<Path> past,future;
    Hit hit;
    QPointF press;
    bool marquee=false;
    QRectF box;
    auto record=[&](const Path &before){
        if(before==path)return;
        if(past.size()==80)past.removeFirst();
        past.append(before);future.clear();
    };
    auto redraw=[&]{
        scene.clear();
        QPen outline(QColor("#124c69"),1.8);outline.setCosmetic(true);scene.addPath(path,outline);
        for(int i=0;i<path.elementCount();++i)if(curves::handle(path,i)){
            auto e=path.elementAt(i);
            scene.addLine(QLineF(e,path.elementAt(e.isCurveTo()?i-1:i+1)),QPen(QColor("#c48638"),0,Qt::DashLine));
        }
        for(int i=0;i<path.elementCount();++i){
            if(canonical(path,i)!=i)continue;
            bool handle=curves::handle(path,i);
            QColor colour(i==picked?"#db3858":selected.contains(i)?"#3966da":handle?"#ef9926":"#007f80");
            QGraphicsItem *mark;
            if(handle)mark=scene.addEllipse(-4,-4,8,8,QPen(Qt::white),colour);
            else mark=scene.addRect(-5,-5,10,10,QPen(Qt::white),colour);
            mark->setFlag(QGraphicsItem::ItemIgnoresTransformations);mark->setPos(path.elementAt(i));
            mark->setZValue(i==picked?3:handle?1:2);
        }
        if(marquee)scene.addRect(box,QPen(QColor("#3966da"),0,Qt::DashLine),QColor(57,102,218,30));
        bool control=curves::handle(path,picked);
        status.setText(control?"Control handle":selected.size()==1?"1 anchor selected":
                       QString("%1 anchors selected").arg(selected.size()));
        for(auto *field:{&x,&y}){
            field->setSpecialValueText(picked<0?"--":"");
            if(picked<0)field->setValue(field->minimum());
        }
        if(picked>=0){auto e=path.elementAt(picked);x.setValue(e.x);y.setValue(e.y);}
        x.setEnabled(picked>=0);y.setEnabled(picked>=0);apply->setEnabled(picked>=0);
        int end=incoming(path,picked);
        split->setEnabled(end>0&&path.elementCount()<=2997);
        bend->setEnabled(end>0&&path.elementAt(end).isLineTo()&&path.elementCount()<=2998);
        cut->setEnabled(curves::single(path)&&picked>0&&!control&&picked<path.elementCount()-1);
        close->setEnabled(curves::single(path)&&canonical(path,path.elementCount()-1)!=0&&path.elementCount()<3000);
        undo->setEnabled(!past.isEmpty());redo->setEnabled(!future.isEmpty());
    };
    auto reset=[&]{selected.clear();picked=-1;hit={};marquee=false;redraw();};
    auto moveSelection=[&](const Path &original,QPointF delta){
        if(curves::handle(original,picked)){
            path=original;
            curves::move(path,picked,QPointF(original.elementAt(picked))+delta,mode.currentIndex());
        }else path=translate(original,selected,delta);
    };
    view.click=[&](QPointF point){
        base=path;press=point;hit={};picked=-1;marquee=false;
        bool extend=QApplication::keyboardModifiers()&Qt::ShiftModifier;
        double radius=9/view.transform().m11();
        for(int i=0;i<path.elementCount();++i){
            double distance=QLineF(point,path.elementAt(i)).length();
            if(distance<radius){radius=distance;picked=canonical(path,i);}
        }
        if(picked<0){
            if(!extend)selected.clear();
            initial=selected;
            if(!extend)hit=nearest(path,point,radius);
            marquee=hit.segment<0;box=QRectF(point,point);
        }else if(curves::handle(path,picked))selected.clear();
        else if(extend&&selected.contains(picked)){
            selected.remove(picked);picked=-1;
        }else{
            if(!extend&&!selected.contains(picked))selected.clear();
            selected.insert(picked);
        }
        redraw();
    };
    view.drag=[&](QPointF point){
        if(marquee){
            box=QRectF(press,point).normalized();selected=initial;
            for(int i=0;i<path.elementCount();++i)
                if(!curves::handle(path,i)&&box.contains(QPointF(path.elementAt(i))))selected.insert(canonical(path,i));
        }else if(hit.segment>0)path=reshape(base,hit,point-press);
        else if(picked>=0)moveSelection(base,point-press);
        redraw();
    };
    view.release=[&](QPointF){
        record(base);marquee=false;hit={};
        if(picked<0&&!selected.isEmpty())picked=*std::min_element(selected.begin(),selected.end());
        redraw();
    };
    auto on=[&](QPushButton *b,auto fn){QObject::connect(b,&QPushButton::clicked,&dlg,fn);};
    on(apply,[&]{
        if(picked<0)return;
        Path before=path;
        QPointF origin=path.elementAt(picked);
        auto difference=[](double value,double old){return std::abs(value-old)<.0005?0.:value-old;};
        moveSelection(before,{difference(x.value(),origin.x()),difference(y.value(),origin.y())});
        record(before);redraw();
    });
    on(fit,zoom);
    on(undo,[&]{future.append(path);path=past.takeLast();reset();});
    on(redo,[&]{past.append(path);path=future.takeLast();reset();});
    on(close,[&]{Path before=path;path.closeSubpath();record(before);reset();});
    on(cut,[&]{
        pieces=curves::split(path,picked);
        if(!pieces.isEmpty())dlg.accept();
    });
    for(auto *b:{bend,split})on(b,[&,b]{
        Path before=path;
        path=design::subdivide(path,incoming(path,picked),b==bend);
        record(before);reset();
    });
    redraw();QTimer::singleShot(0,&dlg,zoom);
    return dlg.exec()==QDialog::Accepted;
}
}
