#pragma once
#include "shape_builder.h"

namespace stencil {
using Path=QPainterPath;
using Bridges=QVector<QLineF>;

inline Path artwork(const QVector<Path> &paths,QString &error){
    error.clear();
    Path result;
    int count=0;
    const auto scale=QTransform::fromScale(32,32);
    for(const auto &path:paths){
        for(const auto &ring:cleanup::split(path)){
            if(!cleanup::loop(ring)){error="Close open paths before creating a stencil.";return {};}
        }
        Path flat;
        flat.setFillRule(path.fillRule());
        for(const auto &poly:path.toSubpathPolygons(scale)){
            count+=poly.size();
            if(count>24000){error="Simplify the artwork or select fewer letters.";return {};}
            flat.addPolygon(scale.inverted().map(poly));
        }
        result=result.united(flat);
    }
    result=result.simplified();
    if(result.isEmpty())error="Select filled lettering or closed vector shapes.";
    return result;
}

// A stencil retains the material outside the artwork. Every component
// of that material disconnected from the padded frame is a loose island.
inline QVector<Path> islands(const Path &cut){
    QVector<Path> floating;
    if(cut.isEmpty())return floating;
    Path frame;frame.addRect(cut.boundingRect().adjusted(-5,-5,5,5));
    for(const auto &part:builder::components(frame.subtracted(cut)))
        if(part.boundingRect().left()>frame.boundingRect().left()+1)floating<<part;
    return floating;
}
inline Path mask(const Bridges &bridges,double width){
    Path strokes;
    for(auto line:bridges)if(!line.isNull()){
        strokes.moveTo(line.p1());strokes.lineTo(line.p2());
    }
    QPainterPathStroker pen;
    pen.setWidth(width);pen.setCapStyle(Qt::SquareCap);
    return pen.createStroke(strokes);
}
inline Path build(const Path &source,const Bridges &bridges,double width){
    if(bridges.isEmpty())return source;
    return source.subtracted(mask(bridges,width)).simplified();
}

// Work in a rotated coordinate system. Each pair of crossings is one
// filled span. Prefer short spans close to the middle of the island.
inline QLineF suggest(const Path &cut,const Path &island,double angle,double width){
    QTransform rotate;rotate.rotate(-angle);
    auto shape=rotate.map(cut),hole=rotate.map(island);
    auto box=hole.boundingRect();
    double best=std::numeric_limits<double>::infinity();
    QLineF line;
    for(int row=-5;row<=5;++row){
        double y=box.center().y()+row*box.height()/12.;
        QVector<double> xs;
        for(int i=1;i<shape.elementCount();++i){
            auto a=shape.elementAt(i-1),b=shape.elementAt(i);
            if(b.isMoveTo()||(a.y>y)==(b.y>y))continue;
            xs<<a.x+(y-a.y)*(b.x-a.x)/(b.y-a.y);
        }
        std::sort(xs.begin(),xs.end());
        for(int i=1;i<xs.size();i+=2){
            double x=xs[i-1],end=xs[i];
            if(end-x<.001)continue;
            double l=i>1?x-xs[i-2]:1e8,r=i+1<xs.size()?xs[i+1]-end:1e8;
            // Spans touching the same island on both sides only split a
            // cutout inside it. They cannot attach it to new material.
            bool before=hole.contains(QPointF(x-qMin(.01,l/2),y));
            bool after=hole.contains(QPointF(end+qMin(.01,r/2),y));
            if(before==after)continue;
            double score=end-x+std::abs(row)*qMax(.05,width*.15);
            if(score<best){
                best=score;
                line=QLineF(x,y,end,y);
            }
        }
    }
    return rotate.inverted().map(line);
}
inline Bridges automatic(const Path &source,Bridges bridges,double width,double angle){
    Path current=build(source,bridges,width);
    auto loose=islands(current);
    // Neighbouring islands can connect to one another before they reach
    // the sheet. Recheck connectivity after each batch of suggestions.
    for(int round=0;round<12&&!loose.isEmpty()&&bridges.size()<256;++round){
        auto next=bridges;
        for(auto &hole:loose){
            if(next.size()>=256)break;
            auto link=suggest(current,hole,angle,width);
            if(link.isNull())continue;
            bool duplicate=false;
            for(auto existing:next)if(QLineF(existing.center(),link.center()).length()<.001){duplicate=true;break;}
            if(!duplicate)next<<link;
        }
        if(next.size()==bridges.size())break;
        auto result=build(source,next,width);
        auto remaining=islands(result);
        if(result.isEmpty()||remaining.size()>=loose.size())break;
        bridges=next;loose=remaining;current=result;
    }
    return bridges;
}

// Check again on the same 40-unit/mm grid used by HP-GL preparation.
inline QString inspect(const QVector<Path> &parts,const Path &result){
    for(const auto &part:parts)if(part.intersected(result).isEmpty())
        return "A cutout was erased. Reduce width or move the bridge.";
    Path rounded;
    rounded.setFillRule(result.fillRule());
    for(auto poly:result.toSubpathPolygons()){
        for(auto &pt:poly)pt=QPointF(qRound64(pt.x()*40)/40.,qRound64(pt.y()*40)/40.);
        Path contour;contour.addPolygon(poly);
        if(contour.simplified().isEmpty())return "A detail collapses on the plotter grid.";
        rounded.addPolygon(poly);
    }
    if(!islands(rounded.simplified()).isEmpty())return "A bridge closes on the plotter grid. Increase width.";
    return {};
}

struct View:QGraphicsView {
    Path source,result;
    QVector<Path> loose;
    Bridges links,original;
    int active=-1,grip=-1;
    double widthMM=2,angle=0;
    bool guides=true;
    QPointF origin;
    bool moved=false;
    std::function<void()> refresh;
    std::function<void(Bridges)> remember;
    explicit View(QGraphicsScene *scene):QGraphicsView(scene){
        setCursor(Qt::CrossCursor);setRenderHint(QPainter::Antialiasing);
        setTransformationAnchor(AnchorUnderMouse);setBackgroundBrush(QColor("#eef3f8"));
    }
    void rebuild(){
        result=build(source,links,widthMM);loose=islands(result);
        viewport()->update();refresh();
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton||!guides)return;
        moved=false;origin=mapToScene(e->pos());original=links;active=-1;grip=-1;
        double range=9/transform().m11();
        for(int i=links.size()-1;i>=0;--i){
            auto l=links[i];
            for(int k=0;k<3;++k){
                auto p=k==0?l.p1():k==1?l.p2():l.center();
                double d=QLineF(origin,p).length();
                if(d<range){range=d;active=i;grip=k;}
            }
        }
        if(active<0&&links.size()<256){grip=3;active=links.size();links.append(QLineF(origin,origin));}
        viewport()->update();refresh();
    }
    void adjust(QPointF pt){
        if(grip<0)return;
        if(!moved&&QLineF(origin,pt).length()*transform().m11()<2)return;
        moved=true;
        if(grip==2)links[active]=original[active].translated(pt-origin);
        else if(grip==0)links[active].setP1(pt);
        else if(grip==1)links[active].setP2(pt);
        else{
            double rad=qDegreesToRadians(angle);
            QPointF axis(std::cos(rad),std::sin(rad));
            links[active].setP2(origin+axis*QPointF::dotProduct(pt-origin,axis));
        }
        rebuild();
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(grip>=0)adjust(mapToScene(e->pos()));
    }
    void mouseReleaseEvent(QMouseEvent *e)override{
        if(grip<0||e->button()!=Qt::LeftButton)return;
        adjust(mapToScene(e->pos()));
        if(links[active].length()<.025){links=original;active=-1;}
        else if(links!=original)remember(original);
        grip=-1;rebuild();
    }
    void wheelEvent(QWheelEvent *e)override{
        double factor=e->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*factor>.01&&transform().m11()*factor<300)scale(factor,factor);
    }
    void drawForeground(QPainter *p,const QRectF &)override{
        p->save();
        auto transform=p->worldTransform();p->resetTransform();
        p->fillPath(transform.map(result),QColor("#193b55"));
        if(guides){
            for(auto &hole:loose)p->fillPath(transform.map(hole),QColor("#f68c77"));
            p->fillPath(transform.map(source.subtracted(result)),QColor("#8ce5cd"));
            for(int i=0;i<links.size();++i){
                auto line=transform.map(links[i]);
                QColor tint(i==active?"#cc671b":"#007d73");
                p->setPen(QPen(tint,1.5,Qt::DashLine));p->drawLine(line);
                p->setPen(QPen(tint,1.5));p->setBrush(Qt::white);
                for(auto pt:{line.p1(),line.p2()})p->drawEllipse(pt,4,4);
                p->setBrush(tint);p->drawRect(QRectF(line.center()-QPointF(4,4),QSizeF(8,8)));
            }
        }
        p->restore();
    }
};

struct Dialog:QDialog {
    QGraphicsScene paper;
    View view{&paper};
    QDoubleSpinBox widthBox,angleBox;
    QComboBox direction;
    QPushButton generate{"Auto bridge"},remove{"Remove"},clear{"Clear"},undo{"Undo"},redo{"Redo"},fit{"Fit"};
    QCheckBox preview{"Clean preview"};
    QLabel summary;
    QDialogButtonBox buttons{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    QVector<Bridges> past,future;
    QVector<Path> parts;
    Dialog(QWidget *parent,const Path &path):QDialog(parent){
        setWindowTitle("Stencil Maker");resize(940,600);
        setStyleSheet("QPushButton:disabled{color:#8799aa;background:#edf1f4;border-color:#d9e2ec;}"
                      "QPushButton#primary:enabled{background:#007970;color:white;border-color:#007269;}");
        auto *layout=new QVBoxLayout(this);
        auto *row=new QHBoxLayout;layout->addLayout(row);
        widthBox.setRange(.1,100);widthBox.setSingleStep(.25);widthBox.setValue(2);widthBox.setSuffix(" mm");
        angleBox.setRange(-180,180);angleBox.setValue(45);angleBox.setSuffix("°");angleBox.setEnabled(false);
        direction.addItems({"Horizontal","Vertical","Angled"});
        row->addWidget(new QLabel("Width"));row->addWidget(&widthBox);
        row->addWidget(&direction);row->addWidget(&angleBox);
        row->addWidget(&generate);row->addStretch();
        for(auto *b:{&remove,&clear,&undo,&redo,&fit})row->addWidget(b);
        for(auto *b:{&generate,&remove,&clear,&undo,&redo,&fit})b->setAutoDefault(false);
        generate.setObjectName("primary");
        remove.setShortcut(Qt::Key_Delete);undo.setShortcut(QKeySequence::Undo);redo.setShortcut(QKeySequence("Ctrl+Shift+Z"));
        auto *key=new QHBoxLayout;layout->addLayout(key);
        key->addWidget(new QLabel("<b style='color:#193b55'>■</b> Cut out &nbsp;&nbsp; <b style='color:#e86952'>■</b> Floating island &nbsp;&nbsp; <b style='color:#009c80'>■</b> Retained bridge"));
        key->addStretch();key->addWidget(&preview);
        layout->addWidget(&view,1);
        layout->addWidget(new QLabel("Drag across a stroke to add a bridge. Move its square centre or drag either round endpoint. Wheel to zoom."));
        auto *bottom=new QHBoxLayout;layout->addLayout(bottom);
        bottom->addWidget(&summary,1);bottom->addWidget(&buttons);
        auto *ok=buttons.button(QDialogButtonBox::Ok);
        ok->setText("Apply stencil");ok->setObjectName("primary");
        view.source=path;parts=builder::components(path);
        auto box=path.boundingRect();
        double pad=qMax(2.,qMax(box.width(),box.height())*.08);
        paper.setSceneRect(box.adjusted(-pad,-pad,pad,pad));
        auto zoom=[this]{view.fitInView(paper.sceneRect(),Qt::KeepAspectRatio);};
        connect(&fit,&QPushButton::clicked,this,zoom);QTimer::singleShot(0,this,zoom);
        view.refresh=[this,ok]{
            bool busy=view.grip>=0;
            bool edit=!busy&&view.guides;
            generate.setEnabled(edit&&!view.loose.isEmpty()&&view.links.size()<256);
            clear.setEnabled(edit&&!view.links.isEmpty());remove.setEnabled(edit&&view.active>=0);
            undo.setEnabled(edit&&!past.isEmpty());redo.setEnabled(edit&&!future.isEmpty());
            bool valid=!view.result.isEmpty()&&view.loose.isEmpty()&&view.result!=view.source;
            QString problem;
            if(valid&&!busy)problem=inspect(parts,view.result);
            valid=valid&&problem.isEmpty();
            ok->setEnabled(valid&&!busy);
            QString state=view.result.isEmpty()?"Reduce bridge width":!view.loose.isEmpty()?
                QString("%1 floating islands").arg(view.loose.size()):valid?"All islands connected":"No bridges applied";
            if(!problem.isEmpty())state=problem;
            if(view.loose.size()==1)state="1 floating island";
            summary.setStyleSheet(valid?"background:#ddf5eb;color:#006657;padding:7px;":"background:#fff0dd;color:#8a4626;padding:7px;");
            summary.setText(state+"    /    "+(view.links.size()==1?"1 bridge":QString("%1 bridges").arg(view.links.size())));
        };
        view.remember=[this](Bridges old){
            if(past.size()==50)past.removeFirst();
            past.append(old);future.clear();
        };
        auto replace=[this](Bridges next){
            if(next==view.links)return;
            view.remember(view.links);view.links=next;view.active=-1;view.rebuild();
        };
        connect(&generate,&QPushButton::clicked,this,[this,replace]{
            auto next=automatic(view.source,view.links,view.widthMM,view.angle);
            if(next==view.links)summary.setText("No connection found. Try another direction, reduce width or drag a bridge.");
            else replace(next);
        });
        connect(&remove,&QPushButton::clicked,this,[this,replace]{auto next=view.links;next.removeAt(view.active);replace(next);});
        connect(&clear,&QPushButton::clicked,this,[replace]{replace({});});
        connect(&undo,&QPushButton::clicked,this,[this]{
            future.append(view.links);view.links=past.takeLast();view.active=-1;view.rebuild();
        });
        connect(&redo,&QPushButton::clicked,this,[this]{
            past.append(view.links);view.links=future.takeLast();view.active=-1;view.rebuild();
        });
        connect(&widthBox,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this](double v){view.widthMM=v;view.rebuild();});
        auto orient=[this]{
            int i=direction.currentIndex();angleBox.setEnabled(i==2);
            view.angle=i==2?angleBox.value():90.*i;
        };
        connect(&direction,QOverload<int>::of(&QComboBox::currentIndexChanged),this,orient);
        connect(&angleBox,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,orient);
        connect(&preview,&QCheckBox::toggled,this,[this](bool clean){view.guides=!clean;view.viewport()->update();view.refresh();});
        connect(&buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        view.rebuild();
    }
};
}
