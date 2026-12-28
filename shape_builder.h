#pragma once
#include "cleanup.h"

namespace builder {
using Path=QPainterPath;
struct Face {
    Path path;
    QColor colour;
    int depth=0,layer=-1;
};
using Faces=QVector<Face>;

// Simplified paths use odd-even filling. Keep each hole with its smallest
// enclosing ring and emit nested islands as independent selectable regions.
inline QVector<Path> components(const Path &path){
    auto rings=cleanup::split(path.simplified());
    auto size=[](const Path &p){auto b=p.boundingRect();return b.width()*b.height();};
    std::sort(rings.begin(),rings.end(),[&](const Path &a,const Path &b){return size(a)>size(b);});
    QVector<Path> parts;
    QVector<int> owner;
    for(int i=0;i<rings.size();++i){
        auto &ring=rings[i];
        int parent=-1;
        for(int j=i-1;j>=0;--j){
            if(!rings[j].boundingRect().contains(ring.boundingRect()))continue;
            if(rings[j].contains(ring)){parent=j;break;}
        }
        if(parent>=0&&owner[parent]>=0){
            parts[owner[parent]].addPath(ring);
            owner<<-1;
        }else{
            owner<<parts.size();
            ring.setFillRule(Qt::OddEvenFill);
            parts<<ring;
        }
    }
    return parts;
}

// Partition a padded sheet as well as the artwork. Only the exterior
// touches the frame, so enclosed negative space remains available to fill.
inline Faces divide(const Faces &input,QString &error){
    error.clear();
    if(input.isEmpty()||input.size()>24){error="Select 1 to 24 closed shapes.";return {};}
    QRectF bounds;
    int count=0;
    for(const auto &item:input){
        count+=item.path.elementCount();
        if(count>4000){error="Reduce the selection to 4,000 path elements.";return {};}
        for(const auto &ring:cleanup::split(item.path))
            if(!cleanup::loop(ring)){error="Close all open contours before building shapes.";return {};}
        bounds|=item.path.boundingRect();
    }
    Path frame;frame.addRect(bounds.adjusted(-10,-10,10,10));
    Faces cells{{frame,{},0}};
    int layer=-1;
    for(const auto &item:input){
        ++layer;
        Path shape;
        shape.setFillRule(item.path.fillRule());
        QTransform scale=QTransform::fromScale(32,32);
        for(auto polygon:item.path.toSubpathPolygons(scale))shape.addPolygon(scale.inverted().map(polygon));
        if(shape.elementCount()>30000){error="Reduce curve complexity before splitting.";return {};}
        shape=shape.simplified();
        if(shape.isEmpty()){error="A selected shape has no filled area.";return {};}
        Faces next;
        for(const auto &cell:cells){
            if(!cell.path.boundingRect().intersects(shape.boundingRect())){next<<cell;continue;}
            auto inside=cell.path.intersected(shape);
            if(inside.isEmpty()){next<<cell;continue;}
            next.append({inside,item.colour,cell.depth+1,layer});
            auto outside=cell.path.subtracted(shape);
            if(!outside.isEmpty())next.append({outside,cell.colour,cell.depth,cell.layer});
            if(next.size()>512){error="Too many intersections. Select fewer shapes.";return {};}
        }
        cells=next;
    }
    Faces result;
    for(const auto &cell:cells){
        for(const auto &part:components(cell.path)){
            if(!cell.depth&&part.boundingRect().left()<bounds.left()-5)continue;
            result.append({part,cell.colour,cell.depth,cell.layer});
            if(result.size()>512){error="Limit the selection to 512 regions.";return {};}
        }
    }
    if(result.isEmpty())error="No enclosed regions found.";
    return result;
}

enum Tool { Merge, Remove, Create, Extract };
inline Faces apply(const Faces &cells,const QVector<int> &ids,Tool tool,QColor ink){
    Faces out=cells;
    if(ids.isEmpty())return out;
    if(tool==Extract){
        for(int i=0;i<out.size();++i){
            if(!ids.contains(i))out[i].colour=QColor();
            else if(!out[i].colour.isValid())out[i].colour=ink;
        }
        return out;
    }
    if(tool!=Merge){
        for(int i:ids)out[i].colour=tool==Remove?QColor():ink;
        return out;
    }
    Face joined=cells[ids.first()];
    if(!joined.colour.isValid())joined.colour=ink;
    for(int i:ids)if(i!=ids.first()){
        joined.path=joined.path.united(cells[i].path);
        joined.depth=0;
        joined.layer=qMax(joined.layer,cells[i].layer);
    }
    joined.path=joined.path.simplified();
    if(joined.path.isEmpty())return cells;
    out.clear();
    for(int i=0;i<cells.size();++i)if(!ids.contains(i))out<<cells[i];
    out<<joined;
    return out;
}

struct View:QGraphicsView {
    Faces cells;
    QVector<int> picked;
    int hover=-1;
    bool drawing=false;
    Tool tool=Merge;
    QPointF previous;
    QPainterPath trace;
    std::function<void()> refresh,finish;
    explicit View(QGraphicsScene *scene):QGraphicsView(scene){
        setMouseTracking(true);setRenderHint(QPainter::Antialiasing);
        setCursor(Qt::CrossCursor);setTransformationAnchor(AnchorUnderMouse);
        setBackgroundBrush(QColor("#f2f6fa"));
    }
    int hit(QPointF pt)const{
        for(int i=0;i<cells.size();++i)if(cells[i].path.contains(pt))return i;
        return -1;
    }
    void pick(int i){
        if(i>=0&&!picked.contains(i)&&(tool!=Merge||cells[i].colour.isValid()))picked<<i;
    }
    // Test every interval crossed by the pointer, even on fast drags.
    void sweep(QPointF point){
        QLineF ray(previous,point);
        if(!ray.isNull()){
            QVector<double> cuts{0,1};
            for(const auto &cell:cells){
                const auto &path=cell.path;
                for(int i=1;i<path.elementCount();++i){
                    if(path.elementAt(i).isMoveTo())continue;
                    QPointF cross;
                    if(ray.intersects(QLineF(path.elementAt(i-1),path.elementAt(i)),&cross)==QLineF::BoundedIntersection)
                        cuts<<QLineF(previous,cross).length()/ray.length();
                }
            }
            std::sort(cuts.begin(),cuts.end());
            for(int i=1;i<cuts.size();++i)if(cuts[i]>cuts[i-1])pick(hit(ray.pointAt((cuts[i]+cuts[i-1])/2)));
        }
        previous=point;trace.lineTo(point);pick(hit(point));
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton)return;
        drawing=true;picked.clear();previous=mapToScene(e->pos());
        trace=Path();trace.moveTo(previous);hover=hit(previous);pick(hover);refresh();
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        auto pt=mapToScene(e->pos());hover=hit(pt);
        if(drawing)sweep(pt);
        refresh();
    }
    void mouseReleaseEvent(QMouseEvent *e)override{
        if(!drawing||e->button()!=Qt::LeftButton)return;
        sweep(mapToScene(e->pos()));drawing=false;finish();
    }
    void leaveEvent(QEvent *e)override{hover=-1;refresh();QGraphicsView::leaveEvent(e);}
    void wheelEvent(QWheelEvent *e)override{
        if(drawing)return;
        double k=e->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*k>.01&&transform().m11()*k<250)scale(k,k);
        hover=-1;refresh();
    }
    void drawForeground(QPainter *p,const QRectF &)override{
        p->save();
        auto map=p->worldTransform();p->resetTransform();
        for(int i=0;i<cells.size();++i){
            auto &cell=cells[i];

            auto path=map.map(cell.path);
            p->setPen(QPen(Qt::white,1.6));
            p->setBrush(cell.colour.isValid()?QBrush(cell.colour):QBrush(QColor("#b6c6d1"),Qt::BDiagPattern));
            p->drawPath(path);
        }
        for(int i=0;i<cells.size();++i){
            if(picked.contains(i)||i==hover){
                auto path=map.map(cells[i].path);
                QColor accent=tool==Remove?QColor("#e43750"):QColor("#05efd1");
                p->setPen(QPen(accent,3));accent.setAlpha(110);
                p->setBrush(QBrush(accent,Qt::DiagCrossPattern));p->drawPath(path);
            }
        }
        if(drawing){
            p->setBrush(Qt::NoBrush);p->setPen(QPen(Qt::black,3));p->drawPath(map.map(trace));
            p->setPen(QPen(Qt::white,1.5,Qt::DashLine));p->drawPath(map.map(trace));
        }
        p->restore();
    }
};

struct Dialog:QDialog {
    QGraphicsScene paper;
    View view{&paper};
    QComboBox mode;
    QPushButton undo{"Undo"},redo{"Redo"},fit{"Fit"};
    QLabel status,hint;
    QDialogButtonBox buttons{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    QVector<Faces> past,future;
    QColor ink;
    Dialog(QWidget *parent,Faces cells,QColor colour):QDialog(parent),ink(colour){
        setWindowTitle("Shape Builder");resize(890,620);
        setStyleSheet("QPushButton:disabled{color:#8696a5;background:#edf1f4;border-color:#dbe2e8;}"
                      "QPushButton#apply:enabled{background:#007774;color:white;border-color:#006865;}");
        auto *layout=new QVBoxLayout(this);
        auto *tools=new QHBoxLayout;layout->addLayout(tools);
        mode.addItems({"Merge regions","Delete regions","Create / recolour","Keep only"});
        tools->addWidget(&mode);
        auto *swatch=new QLabel;swatch->setFixedSize(18,18);
        swatch->setStyleSheet("border:1px solid #9daebf;background:"+ink.name());
        tools->addWidget(swatch);tools->addWidget(new QLabel("Current vinyl  "+ink.name().toUpper()));
        tools->addStretch();
        for(auto b:{&undo,&redo,&fit}){b->setAutoDefault(false);tools->addWidget(b);}
        undo.setShortcut(QKeySequence::Undo);redo.setShortcut(QKeySequence("Ctrl+Shift+Z"));
        layout->addWidget(&hint);layout->addWidget(&view,1);
        auto *bottom=new QHBoxLayout;layout->addLayout(bottom);bottom->addWidget(&status);
        bottom->addStretch();bottom->addWidget(&buttons);
        auto *ok=buttons.button(QDialogButtonBox::Ok);
        ok->setObjectName("apply");ok->setText("Apply regions");
        view.cells=cells;
        QRectF bounds;
        for(const auto &cell:cells)bounds|=cell.path.boundingRect();
        auto pad=qMax(bounds.width(),bounds.height())*.1;
        paper.setSceneRect(bounds.adjusted(-pad,-pad,pad,pad));
        auto zoom=[this]{view.fitInView(paper.sceneRect(),Qt::KeepAspectRatio);};
        connect(&fit,&QPushButton::clicked,this,zoom);
        QTimer::singleShot(0,this,zoom);
        view.refresh=[this,ok]{
            int count=0;
            for(const auto &f:view.cells)if(f.colour.isValid())++count;
            QString text=count==1?"1 output shape":QString("%1 output shapes").arg(count);
            if(view.drawing)text+=QString("    /    %1 selected").arg(view.picked.size());
            else if(view.hover>=0){
                auto &f=view.cells[view.hover];
                if(!f.colour.isValid())text+="    /    Empty region";
                else text+="    /    "+f.colour.name().toUpper()+(f.depth>1?"    /    Overlap":"");
            }
            status.setText(text);
            undo.setEnabled(!view.drawing&&!past.isEmpty());redo.setEnabled(!view.drawing&&!future.isEmpty());
            ok->setEnabled(!view.drawing&&count>0);
            view.viewport()->update();
        };
        auto clear=[this]{view.picked.clear();view.hover=-1;view.refresh();};
        view.finish=[this,clear]{
            if(view.picked.size()>(view.tool==Merge?1:0)){
                if(past.size()==40)past.removeFirst();
                past<<view.cells;future.clear();
                view.cells=apply(view.cells,view.picked,view.tool,ink);
            }
            clear();
        };
        connect(&undo,&QPushButton::clicked,this,[this,clear]{future<<view.cells;view.cells=past.takeLast();clear();});
        connect(&redo,&QPushButton::clicked,this,[this,clear]{past<<view.cells;view.cells=future.takeLast();clear();});
        auto choose=[this](int i){
            view.tool=Tool(i);
            hint.setText(i==Merge?"Drag across filled regions to merge in the first colour. Apply alone splits the selection into visible regions.":
                         i==Remove?"Click or drag to remove regions. Hatched areas are empty and will not cut.":
                         i==Create?"Click or drag to fill enclosed gaps or recolour regions with the current vinyl.":
                                   "Keep only the regions you click or drag across. Other selected regions will be removed.");
            view.viewport()->update();
        };
        connect(&mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,choose);
        connect(&buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        choose(0);view.refresh();
    }
};
}
