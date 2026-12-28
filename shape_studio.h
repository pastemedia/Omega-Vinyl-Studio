#pragma once
#include "bezier_pen.h"
#include "symbol_library.h"

namespace shapestudio {
using Path=QPainterPath;
enum Tool { Select,Rectangle,Ellipse,Polygon,Star,Freehand };
struct Primitive {
    int kind=Select,sides=5;
    double radius=3,inner=.45;
    Path build(QRectF box)const{
        Path path;
        box=box.normalized();
        if(box.width()<.1||box.height()<.1)return {};
        if(kind==Rectangle){
            double r=qMin(radius,qMin(box.width(),box.height())/2);
            path.addRoundedRect(box,r,r);
        }else if(kind==Ellipse)path.addEllipse(box);
        else if(kind==Polygon||kind==Star){
            auto raw=symbols::radial(sides,kind==Polygon?1:inner);
            auto b=raw.boundingRect();
            QTransform t;t.translate(box.left(),box.top());
            t.scale(box.width()/b.width(),box.height()/b.height());
            t.translate(-b.left(),-b.top());path=t.map(raw);
        }
        return path;
    }
};
struct Object {
    material::Part part;
    Primitive spec;
};
struct Drawing {
    QVector<Object> objects;
    QSet<int> picked;
    material::Art art(bool selection=false)const{
        material::Art result;
        for(int i=0;i<objects.size();i++)if(!selection||picked.contains(i))result<<objects[i].part;
        return result;
    }
    void translate(QPointF delta){
        for(int i:picked)objects[i].part.path.translate(delta);
    }
    void replace(const material::Art &parts){
        for(int i=objects.size()-1;i>=0;--i)if(picked.contains(i))objects.removeAt(i);
        picked.clear();
        for(auto &p:parts){picked.insert(objects.size());objects.append({p,{}});}
    }
};
inline Path combine(const material::Art &parts,int operation){
    if(parts.size()<2)throw QString("Ctrl-select at least two closed shapes.");
    int count=0;
    for(auto &p:parts){
        if(p.stroke||!curves::closed(p.path))throw QString("Close paths before combining them.");
        if((count+=p.path.elementCount())>12000)throw QString("Simplify the selection before combining.");
    }
    auto high=QTransform::fromScale(16,16);
    auto result=high.map(parts.first().path);
    for(int i=1;i<parts.size();i++){
        auto next=high.map(parts[i].path);
        if(operation==0)result=result.united(next);
        else if(operation==1)result=result.intersected(next);
        else if(operation==2)result=result.subtracted(next);
        else result=result.subtracted(next).united(next.subtracted(result));
    }
    if(result.isEmpty()||result.boundingRect().isEmpty())throw QString("No filled area remains. The originals are unchanged.");
    return high.inverted().map(result);
}
struct Board:QGraphicsView {
    QGraphicsScene scene;
    QRectF page{0,0,160,110};
    Drawing model;
    QVector<Drawing> past,future;
    Primitive tool;
    QColor ink{"#087b79"};
    bool snapping=true,seal=true,dragging=false;
    QPointF start,delta;
    Path draft;
    QPolygonF samples;
    material::Art offset;
    std::function<void()> changed;
    Board(){
        setScene(&scene);setBackgroundBrush(QColor("#dce6ee"));
        setRenderHint(QPainter::Antialiasing);setViewportUpdateMode(FullViewportUpdate);
        setTransformationAnchor(AnchorUnderMouse);
    }
    void fit(){
        auto rect=page.united(symbols::boundsOf(model.art())).adjusted(-8,-8,8,8);
        setSceneRect(rect);fitInView(rect,Qt::KeepAspectRatio);
    }
    void resizeEvent(QResizeEvent *e)override{QGraphicsView::resizeEvent(e);fit();}
    void wheelEvent(QWheelEvent *e)override{
        double k=e->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*k>.005&&transform().m11()*k<200)scale(k,k);
    }
    void notify(){if(changed)changed();viewport()->update();}
    void commit(Drawing next){
        if(past.size()>=50)past.removeFirst();
        past<<model;future.clear();model=next;notify();
    }
    void history(bool redo){
        auto &from=redo?future:past;auto &to=redo?past:future;
        if(from.isEmpty())return;
        to<<model;model=from.takeLast();notify();
    }
    void insert(material::Art parts,Primitive spec={}){
        if(parts.isEmpty())return;
        Drawing next=model;next.picked.clear();
        for(auto &part:parts){
            next.picked.insert(next.objects.size());
            next.objects.append({part,spec});
        }
        commit(next);
    }
    void drawBackground(QPainter *p,const QRectF &r)override{
        QGraphicsView::drawBackground(p,r);
        p->fillRect(page,Qt::white);p->setPen(QPen(QColor("#e8eef2"),0));
        if(transform().m11()>1){
            for(int x=10;x<page.width();x+=10)p->drawLine(x,0,x,int(page.height()));
            for(int y=10;y<page.height();y+=10)p->drawLine(0,y,int(page.width()),y);
        }
    }
    void drawForeground(QPainter *p,const QRectF &)override{
        p->save();
        for(int i=0;i<model.objects.size();i++){
            auto &part=model.objects[i].part;
            bool selected=model.picked.contains(i);
            auto path=selected?part.path.translated(delta):part.path;
            p->setBrush(part.stroke?QBrush(Qt::NoBrush):QBrush(part.colour));
            p->setPen(QPen(part.stroke?part.colour:part.colour.darker(120),0));p->drawPath(path);
        }
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(QColor("#2376ca"),0,Qt::DashLine));
        for(int i:model.picked)p->drawRect(model.objects[i].part.path.boundingRect().translated(delta));
        QPen halo(Qt::white,3);halo.setCosmetic(true);
        p->setPen(halo);for(auto &part:offset)p->drawPath(part.path);
        QPen accent(QColor("#de2868"),1.6);accent.setCosmetic(true);p->setPen(accent);
        for(auto &part:offset)p->drawPath(part.path);
        if(!draft.isEmpty()){
            auto tint=ink;tint.setAlpha(100);if(tool.kind!=Freehand||seal)p->setBrush(tint);
            p->setPen(QPen(ink,0));p->drawPath(draft);
        }
        p->restore();
    }
    QPointF point(QMouseEvent *e)const{
        auto p=mapToScene(e->pos());
        if(snapping&&tool.kind!=Freehand&&!(e->modifiers()&Qt::AltModifier))p={std::round(p.x()),std::round(p.y())};
        return p;
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton)return;
        start=point(e);dragging=true;delta={};draft={};samples.clear();
        if(tool.kind==Freehand)samples<<start;
        if(tool.kind!=Select)return;
        auto at=mapToScene(e->pos());int hit=-1;
        for(int i=model.objects.size()-1;i>=0;--i){
            auto &part=model.objects[i].part;
            double r=4/transform().m11();
            if(!part.stroke&&part.path.contains(at)){hit=i;break;}
            QPainterPathStroker pen;pen.setWidth(2*r);
            if(pen.createStroke(part.path).contains(at)){hit=i;break;}
        }
        if(hit<0){model.picked.clear();dragging=false;}
        else if(e->modifiers()&Qt::ControlModifier){
            if(model.picked.contains(hit))model.picked.remove(hit);else model.picked.insert(hit);
            dragging=false;
        }else if(!model.picked.contains(hit))model.picked={hit};
        notify();
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(!dragging)return;
        auto at=point(e);
        if(tool.kind==Select)delta=at-start;
        else if(tool.kind==Freehand){
            if(samples.size()<6000&&QLineF(samples.last(),at).length()>.1)samples<<at;
            draft={};draft.addPolygon(samples);
        }else{
            auto diff=at-start;
            if(e->modifiers()&Qt::ShiftModifier){
                double side=qMax(qAbs(diff.x()),qAbs(diff.y()));
                diff={std::copysign(side,diff.x()),std::copysign(side,diff.y())};
            }
            draft=tool.build(QRectF(start,start+diff));
        }
        viewport()->update();
    }
    void mouseReleaseEvent(QMouseEvent *e)override{
        if(!dragging||e->button()!=Qt::LeftButton)return;
        mouseMoveEvent(e);dragging=false;
        if(tool.kind==Select){
            if(!delta.isNull()){Drawing next=model;next.translate(delta);delta={};commit(next);}
        }else{
            if(tool.kind==Freehand)draft=curves::sketch(samples,.18,1,seal);
            if(!draft.isEmpty()){
                auto spec=tool;
                if(spec.kind==Freehand)spec.kind=Select;
                insert({{draft,ink,!curves::closed(draft)}},spec);
            }
            draft={};viewport()->update();
        }
    }
};
struct Dialog:QDialog {
    Board board;
    symbols::Library &library;
    QDoubleSpinBox radius,distance;
    QSpinBox sides,inner;
    QCheckBox keep{"Keep original"},seal{"Close freehand"},snap{"Snap 1 mm"};
    QComboBox join,presets;
    QPushButton undo{"Undo"},redo{"Redo"},apply{"Apply offset"},finish{"Insert artwork"},swatch{"Fill colour..."};
    QButtonGroup group;
    QLabel status,hint;
    QListWidget layers;
    bool updating=false;
    std::function<bool(Path&,QVector<Path>&)> editNodes;
    std::function<void(const material::Art&)> validate;
    void message(QString text){
        status.setStyleSheet("background:#fff0db;color:#873d16;padding:7px;");status.setText(text);
    }
    void loadPresets(){
        presets.clear();
        for(auto &entry:library.entries)
            presets.addItem(QIcon(symbols::thumbnail(entry.art,{48,36})),entry.name);
    }
    void updateInk(){
        QPixmap chip(24,15);chip.fill(board.ink);swatch.setIcon(QIcon(chip));
    }
    void choose(int kind,bool rebuild=true){
        board.tool.kind=kind;
        group.button(kind)->setChecked(true);
        board.setCursor(kind==Select?Qt::ArrowCursor:Qt::CrossCursor);
        hint.setText(kind==Select?"Drag to move. Ctrl-click to select multiple paths. Subtract cuts from the lowest numbered selection.":
            kind==Freehand?"Drag to draw a smooth stroke. Turn off Close freehand for an open centreline.":
            "Drag to draw. Hold Shift for equal dimensions or Alt to bypass snapping.");
        refresh(rebuild);
    }
    void parameters(){
        if(updating)return;
        Primitive &tool=board.tool;
        tool.radius=radius.value();tool.sides=sides.value();tool.inner=inner.value()/100.;
        auto next=board.model;
        if(next.picked.size()!=1)return;
        auto &obj=next.objects[*next.picked.begin()];
        int kind=obj.spec.kind;
        if(kind==Select||(tool.kind!=Select&&tool.kind!=kind))return;
        obj.spec=tool;obj.spec.kind=kind;
        obj.part.path=obj.spec.build(obj.part.path.boundingRect());board.commit(next);
    }
    void preview(){
        board.offset.clear();apply.setEnabled(false);
        auto art=board.model.art(true);
        auto bounds=symbols::boundsOf(art);
        status.setStyleSheet("background:#dff4ee;color:#075b52;padding:7px;");
        status.setText(QString("%1 paths    /    %2 selected    /    %3 × %4 mm").arg(board.model.objects.size())
            .arg(art.size()).arg(bounds.width(),0,'f',2).arg(bounds.height(),0,'f',2));
        board.viewport()->update();
        if(art.isEmpty()||!distance.value())return;
        int total=0;
        for(auto &part:art){
            if((total+=part.path.elementCount())>12000){message("Simplify the selection before offsetting.");return;}
            if(part.stroke||!curves::closed(part.path)){message("Select closed shapes for a contour offset.");return;}
            auto style=join.currentIndex()==0?Qt::RoundJoin:join.currentIndex()==1?Qt::BevelJoin:Qt::MiterJoin;
            auto path=curves::offset(part.path,distance.value(),style,2);
            if(path.isEmpty()||!curves::closed(path)){message("Offset collapsed a contour. Reduce the distance.");return;}
            part.path=path;
        }
        board.offset=art;apply.setEnabled(true);
        status.setText("Pink preview only. Apply the offset or reset the distance to zero.");
    }
    void refresh(bool rebuild=true){
        updating=true;
        auto &model=board.model;
        if(rebuild)layers.clear();
        int kind=board.tool.kind;
        if(model.picked.size()==1){
            auto &obj=model.objects[*model.picked.begin()];
            if(kind==Select||kind==obj.spec.kind){
                kind=obj.spec.kind;
                if(kind!=Select){
                    board.tool.radius=obj.spec.radius;board.tool.sides=obj.spec.sides;board.tool.inner=obj.spec.inner;
                }
            }
        }
        if(rebuild)for(int i=0;i<model.objects.size();i++){
            auto &obj=model.objects[i];auto &p=obj.part;
            QString name=QStringList{"Path","Rectangle","Ellipse","Polygon","Star"}.at(obj.spec.kind);
            auto *item=new QListWidgetItem(QIcon(symbols::thumbnail({p},{34,23})),
                QString("%1    %2%3").arg(i+1).arg(name,p.stroke?"   (open)":""),&layers);
            item->setSelected(model.picked.contains(i));
        }
        radius.setValue(board.tool.radius);sides.setValue(board.tool.sides);inner.setValue(qRound(board.tool.inner*100));
        radius.setEnabled(kind==Rectangle);sides.setEnabled(kind==Polygon||kind==Star);inner.setEnabled(kind==Star);
        undo.setEnabled(!board.past.isEmpty());redo.setEnabled(!board.future.isEmpty());
        finish.setEnabled(!model.objects.isEmpty());
        updating=false;preview();
    }
    void operation(int op){
        auto next=board.model;
        auto parts=next.art(true);
        auto result=combine(parts,op);
        next.replace({{result,parts.first().colour,false}});board.commit(next);choose(Select);
    }
    void pen(){
        QVector<Path> refs;
        for(auto &obj:board.model.objects)refs<<obj.part.path;
        bezier::Dialog editor(this,board.page,{},refs);
        if(editor.exec()!=QDialog::Accepted)return;
        auto path=editor.board.stroke.path();
        if(!path.isEmpty())board.insert({{path,board.ink,!curves::closed(path)}});
        choose(Select);
    }
    void nodes(){
        auto next=board.model;
        if(next.picked.size()!=1)throw QString("Select one path for node editing.");
        auto part=next.art(true).first();
        if(part.path.elementCount()>3000)throw QString("Edit up to 3,000 nodes at a time.");
        QVector<Path> pieces;
        if(!editNodes||!editNodes(part.path,pieces))return;
        if(pieces.isEmpty())pieces<<part.path;
        material::Art art;
        for(auto &p:pieces)if(!p.isEmpty())art.append({p,part.colour,!curves::closed(p)});
        if(art.isEmpty())throw QString("No usable paths.");
        next.replace(art);board.commit(next);choose(Select);
    }
    Dialog(symbols::Library &collection,QWidget *parent):QDialog(parent),library(collection){
        setWindowTitle("Shape & Vector Studio");resize(1130,690);
        auto *layout=new QVBoxLayout(this);
        auto *top=new QHBoxLayout;layout->addLayout(top);
        auto wire=[this](QPushButton *button,std::function<void()> action){
            connect(button,&QPushButton::clicked,this,[this,action]{
                try{action();}catch(const QString &e){message(e);}
            });
        };
        auto button=[wire](QHBoxLayout *row,QString text,std::function<void()> action){
            auto *b=new QPushButton(text);row->addWidget(b);wire(b,action);return b;
        };
        QStringList names{"Select","Rectangle","Ellipse","Polygon","Star","Freehand"};
        for(int i=0;i<names.size();i++){
            auto *b=button(top,names[i],[this,i]{choose(i);});b->setCheckable(true);
            b->setStyleSheet("QPushButton:checked{background:#087870;color:white;border-color:#075b52;}");
            group.addButton(b,i);
        }
        button(top,"Bézier pen...",[this]{pen();});button(top,"Nodes...",[this]{nodes();});
        top->addStretch();top->addWidget(&undo);top->addWidget(&redo);
        undo.setShortcut(QKeySequence::Undo);redo.setShortcut(QKeySequence::Redo);
        wire(&undo,[this]{board.history(false);});wire(&redo,[this]{board.history(true);});
        auto *body=new QHBoxLayout;layout->addLayout(body,1);
        auto *panel=new QWidget;panel->setFixedWidth(293);
        auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setWidget(panel);scroll->setFixedWidth(317);
        auto *form=new QFormLayout(panel);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto section=[form](QString title){
            auto *label=new QLabel(title);label->setStyleSheet("background:#193955;color:white;font-weight:bold;padding:7px;");form->addRow(label);
        };
        section("01    SHAPE");
        radius.setRange(0,1000);radius.setSuffix(" mm");radius.setSingleStep(.5);radius.setKeyboardTracking(false);
        sides.setRange(3,64);inner.setRange(5,95);inner.setSuffix(" %");
        form->addRow("Corner radius",&radius);form->addRow("Sides / points",&sides);form->addRow("Star inner radius",&inner);
        form->addRow(&swatch);form->addRow(&seal,&snap);
        seal.setChecked(true);snap.setChecked(true);updateInk();
        connect(&seal,&QCheckBox::toggled,this,[this](bool on){board.seal=on;});
        connect(&snap,&QCheckBox::toggled,this,[this](bool on){board.snapping=on;});
        connect(&radius,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{parameters();});
        for(auto *box:{&sides,&inner})connect(box,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{parameters();});
        wire(&swatch,[this]{
            auto c=QColorDialog::getColor(board.ink,this);if(!c.isValid())return;
            board.ink=c;updateInk();
            auto next=board.model;
            if(board.tool.kind==Select&&!next.picked.isEmpty()){
                for(int i:next.picked)next.objects[i].part.colour=c;
                board.commit(next);
            }
        });
        section("02    CONTOUR OFFSET");
        distance.setRange(-100,100);distance.setSuffix(" mm");distance.setSingleStep(.25);distance.setKeyboardTracking(false);
        join.addItems({"Round","Bevel","Mitre"});
        form->addRow("Distance",&distance);form->addRow("Corners",&join);form->addRow(&keep,&apply);
        connect(&distance,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{preview();});
        connect(&join,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{preview();});
        wire(&apply,[this]{
            auto result=board.offset;if(result.isEmpty())return;
            auto next=board.model;distance.setValue(0);
            if(keep.isChecked())next.picked.clear();
            next.replace(result);board.commit(next);choose(Select);
        });
        section("03    SHAPE LIBRARY");
        presets.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);presets.setIconSize({38,28});
        loadPresets();form->addRow(&presets);
        auto *libraryRow=new QHBoxLayout;form->addRow(libraryRow);
        button(libraryRow,"Add preset",[this]{
            auto entry=library.entries.at(presets.currentIndex());
            auto art=entry.personal()?entry.art:symbols::prepare(entry,sides.value(),inner.value()/100.,50,0,board.ink);
            auto shift=board.page.center()-symbols::boundsOf(art).center();
            for(auto &part:art)part.path.translate(shift);
            board.insert(art);choose(Select);board.fit();
        });
        button(libraryRow,"Save selection...",[this]{
            auto art=board.model.art(true);
            if(art.isEmpty())throw QString("Select paths to save.");
            auto name=QInputDialog::getText(this,"Save preset","Name").trimmed();if(name.isEmpty())return;
            if(!library.saveArt(name,art))throw QString("Could not save this preset. Check name and path count.");
            loadPresets();presets.setCurrentIndex(presets.count()-1);
        });
        auto *right=new QVBoxLayout;body->addLayout(right,1);body->addWidget(scroll);
        auto *operations=new QHBoxLayout;right->addLayout(operations);
        QStringList ops{"Weld","Intersect","Subtract","Exclude"};
        for(int i=0;i<ops.size();i++)button(operations,ops[i],[this,i]{operation(i);});
        operations->addStretch();button(operations,"Fit",[this]{board.fit();});
        button(operations,"Delete",[this]{
            if(board.model.picked.isEmpty())return;
            auto next=board.model;next.replace({});board.commit(next);
        })->setShortcut(QKeySequence::Delete);
        right->addWidget(&board,1);hint.setWordWrap(true);right->addWidget(&hint);
        layers.setSelectionMode(QAbstractItemView::ExtendedSelection);layers.setMinimumHeight(104);
        form->addRow(&layers);
        connect(&layers,&QListWidget::itemSelectionChanged,this,[this]{
            if(updating)return;
            board.model.picked.clear();
            for(auto *item:layers.selectedItems())board.model.picked.insert(layers.row(item));
            choose(Select,false);
        });
        auto *bottom=new QHBoxLayout;layout->addLayout(bottom);
        status.setWordWrap(true);bottom->addWidget(&status,1);
        button(bottom,"Cancel",[this]{reject();});bottom->addWidget(&finish);
        finish.setMinimumWidth(164);finish.setMinimumHeight(36);
        finish.setStyleSheet("QPushButton:enabled{background:#007973;color:white;font-weight:bold;padding:9px;}");
        wire(&finish,[this]{
            if(distance.value()!=0)throw QString("Apply the offset or reset its distance to zero before inserting.");
            if(validate)validate(board.model.art());
            accept();
        });
        for(auto *b:findChildren<QPushButton*>())b->setAutoDefault(false);
        board.changed=[this]{refresh();};choose(Select);
    }
};
}
