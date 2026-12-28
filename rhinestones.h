#pragma once
#include "design.h"
#include "cleanup.h"

namespace stones {
enum Pattern { Contour, Grid, Honeycomb };
using Centres=QVector<QPointF>;
constexpr int limit=5000;

struct Layout {
    QPainterPath source;
    QVector<QLineF> edges;
    Centres points;
    double diameter=3.2,gap=.8;
    Pattern pattern=Contour;
    QString error;
    bool closed=true;
    explicit Layout(const QPainterPath &path):source(path){
        // Keep the fill rule of compound artwork and test every boundary,
        // including holes smaller than a stone.
        for(const auto &ring:cleanup::split(path))if(!cleanup::loop(ring))closed=false;
        for(auto poly:path.toSubpathPolygons(QTransform::fromScale(32,32))){
            for(int i=1;i<poly.size();++i){
                QLineF edge(poly[i-1]/32,poly[i]/32);
                if(!edge.isNull())edges<<edge;
            }
        }
    }
    bool fits(QPointF p)const{
        if(pattern==Contour)return true;
        if(!source.contains(p))return false;
        double r=diameter/2;
        for(const auto &line:edges){
            auto a=line.p1(),b=line.p2();
            if(qMin(a.y(),b.y())>p.y()+r||qMax(a.y(),b.y())<p.y()-r||
               qMin(a.x(),b.x())>p.x()+r||qMax(a.x(),b.x())<p.x()-r)continue;
            auto v=b-a;
            double t=qBound(0.,QPointF::dotProduct(p-a,v)/QPointF::dotProduct(v,v),1.);
            if(QLineF(p,a+v*t).length()<r-1e-7)return false;
        }
        return true;
    }
    int nearest(QPointF p,double range)const{
        int index=-1;
        for(int i=0;i<points.size();++i){
            double d=QLineF(p,points[i]).length();
            if(d<range){index=i;range=d;}
        }
        return index;
    }
    QString check(QPointF p)const{
        if(points.size()>=limit)return "5,000-hole limit reached.";
        if(nearest(p,diameter+gap-1e-7)>=0)return "Too close to another hole.";
        if(!fits(p))return "Keep the full hole inside the fill and clear of cutouts.";
        return {};
    }
    void generate(){
        points.clear();error.clear();
        if(pattern==Contour){
            points=design::stoneCentres(source,diameter,gap);
            if(points.isEmpty())error="No contour layout. Adjust size, spacing or path length.";
            return;
        }
        if(!closed){error="Fill needs closed contours. Close the path or choose Contour.";return;}
        auto box=source.boundingRect();
        double dx=diameter+gap,dy=pattern==Honeycomb?dx*std::sqrt(.75):dx;
        double w=box.width()-diameter,h=box.height()-diameter;
        if(w<0||h<0){error="The hole is larger than the artwork.";return;}
        int rows=1+int(std::floor(h/dy+1e-8));
        int columns=1+int(std::floor(w/dx+1e-8));
        double candidates=double(rows)*columns;
        if(candidates>150000||candidates*edges.size()>60000000){
            error="Fill is too complex. Increase spacing or simplify the path.";return;
        }
        // A one-column strip cannot support an offset row. Use a single
        // centred column with the normal pitch instead of skipping rows.
        if(pattern==Honeycomb&&w<dx*.5){
            dy=dx;rows=1+int(std::floor(h/dy+1e-8));
        }
        for(int i=0;i<rows;++i){
            double y=box.center().y()+(i-(rows-1)*.5)*dy;
            int n=columns;
            if(pattern==Honeycomb&&w>=dx*.5&&i%2)n+=w>=(columns-.5)*dx?1:-1;
            for(int j=0;j<n;++j){
                QPointF p(box.center().x()+(j-(n-1)*.5)*dx,y);
                if(!fits(p))continue;
                if(points.size()==limit){
                    points.clear();error="Over 5,000 holes. Increase spacing or reduce the artwork.";return;
                }
                points<<p;
            }
        }
    }
    QPainterPath output()const{
        QPainterPath path;
        for(auto p:points)path.addEllipse(p,diameter/2,diameter/2);
        return path;
    }
    QSizeF sheet(double margin)const{
        if(points.isEmpty())return {};
        QRectF bounds(points.first(),QSizeF(0,0));
        for(auto p:points){
            bounds.setLeft(qMin(p.x(),bounds.left()));bounds.setRight(qMax(p.x(),bounds.right()));
            bounds.setTop(qMin(p.y(),bounds.top()));bounds.setBottom(qMax(p.y(),bounds.bottom()));
        }
        return bounds.size()+QSizeF(diameter+2*margin,diameter+2*margin);
    }
};

struct Board:QGraphicsView {
    Layout &model;
    QColor colour;
    bool remove=false,hover=false;
    QPointF pointer;
    std::function<void(QPointF,bool)> edit;
    Board(QGraphicsScene *scene,Layout &layout,QColor ink):QGraphicsView(scene),model(layout),colour(ink){
        setMouseTracking(true);setCursor(Qt::CrossCursor);
        setTransformationAnchor(AnchorUnderMouse);setRenderHint(QPainter::Antialiasing);
        setBackgroundBrush(QColor("#edf3f8"));
    }
    void wheelEvent(QWheelEvent *e)override{
        double k=e->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*k>.01&&transform().m11()*k<300)scale(k,k);
        hover=false;viewport()->update();
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()==Qt::LeftButton||e->button()==Qt::RightButton)
            edit(mapToScene(e->pos()),remove||e->button()==Qt::RightButton);
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        pointer=mapToScene(e->pos());hover=true;viewport()->update();
    }
    void leaveEvent(QEvent *e)override{hover=false;viewport()->update();QGraphicsView::leaveEvent(e);}
    void drawForeground(QPainter *p,const QRectF &)override{
        p->save();
        auto map=p->worldTransform();p->resetTransform();
        p->setPen(QPen(QColor("#839bae"),1,Qt::DashLine));
        p->setBrush(model.closed?QBrush(Qt::white):QBrush(Qt::NoBrush));
        p->drawPath(map.map(model.source));
        double r=model.diameter*map.m11()/2;
        p->setBrush(colour);p->setPen(QPen(colour.darker(135),.8));
        if(colour.lightness()>220)p->setPen(QPen(QColor("#718698"),1));
        for(auto pt:model.points)p->drawEllipse(map.map(pt),r,r);
        if(hover&&model.error.isEmpty()){
            auto pt=pointer;
            int hit=model.nearest(pt,model.diameter/2);
            if(remove&&hit>=0)pt=model.points[hit];
            p->setPen(QPen(remove||!model.check(pt).isEmpty()?QColor("#de3454"):QColor("#009567"),2));
            p->setBrush(Qt::NoBrush);p->drawEllipse(map.map(pt),r,r);
        }
        p->restore();
    }
};

struct Dialog:QDialog {
    Layout model;
    QGraphicsScene scene;
    Board board;
    QComboBox pattern,sizePreset,tool;
    QDoubleSpinBox diameter,gap,margin;
    QSpinBox reserve;
    QLabel count,material,notice;
    QPushButton undo{"Undo"},redo{"Redo"},fit{"Fit"},swatch{"Colour"};
    QDialogButtonBox buttons{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    QVector<Centres> past,future;
    void refresh(QString message={}){
        int n=model.points.size();
        int buy=n+(n*reserve.value()+99)/100;
        auto sheet=model.sheet(margin.value());
        auto roundUp=[](double v){return std::ceil(v*10-1e-8)/10;};
        sheet=QSizeF(roundUp(sheet.width()),roundUp(sheet.height()));
        count.setText(QString("<span style='font-size:21px'>%1</span> stones<br>Order %2 incl. spares<br>144-stone packs needed  %3")
            .arg(n).arg(buy).arg((buy+143)/144));
        material.setText(QString("Template blank<br><b>%1 × %2 mm</b><br>%3 cm² including margins")
            .arg(sheet.width(),0,'f',1).arg(sheet.height(),0,'f',1)
            .arg(sheet.width()*sheet.height()/100,0,'f',1));
        undo.setEnabled(!past.isEmpty());redo.setEnabled(!future.isEmpty());
        buttons.button(QDialogButtonBox::Ok)->setEnabled(model.error.isEmpty()&&n);
        if(!model.error.isEmpty())message=model.error;
        bool warning=!message.isEmpty();
        if(!warning)message=n?"Click to edit. Right-click removes a stone. Wheel to zoom.":"No holes fit. Adjust sizing or place a stone manually.";
        notice.setText(message);
        notice.setStyleSheet(warning?"color:#9b3c28;background:#ffebdf;padding:6px;":"color:#24526c;background:#edf4f9;padding:6px;");
        board.viewport()->update();
    }
    void edit(QPointF p,bool remove){
        if(!model.error.isEmpty())return;
        int index=model.nearest(p,model.diameter/2+1e-7);
        if(remove&&index<0)return refresh("Click inside a stone to remove it.");
        if(!remove){
            auto reason=model.check(p);
            if(!reason.isEmpty())return refresh(reason);
        }
        if(past.size()==50)past.removeFirst();
        past.append(model.points);future.clear();
        if(remove)model.points.removeAt(index);else model.points<<p;
        refresh();
    }
    void zoom(){
        auto bounds=model.source.boundingRect();
        if(!model.points.isEmpty())bounds|=model.output().boundingRect();
        double pad=qMax(model.diameter,qMax(bounds.width(),bounds.height())*.07);
        scene.setSceneRect(bounds.adjusted(-pad,-pad,pad,pad));
        board.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
    }
    void regenerate(){
        model.diameter=diameter.value();model.gap=gap.value();model.pattern=Pattern(pattern.currentIndex());
        model.generate();past.clear();future.clear();refresh();zoom();
    }
    Dialog(QWidget *parent,QPainterPath path,QColor ink):QDialog(parent),model(path),board(&scene,model,ink){
        setWindowTitle("Rhinestone Designer");resize(950,640);
        setStyleSheet("QPushButton:disabled{color:#8494a5;background:#eef2f6;border-color:#d7e0e7;}"
                      "QPushButton#make:enabled{background:#007770;color:white;border-color:#00645d;}");
        auto *layout=new QVBoxLayout(this);
        auto *tools=new QHBoxLayout;layout->addLayout(tools);
        pattern.addItems({"Contour","Rectangular fill","Honeycomb fill"});
        tool.addItems({"Add stone","Remove stone"});
        tools->addWidget(new QLabel("Pattern"));tools->addWidget(&pattern);
        tools->addSpacing(14);tools->addWidget(&tool);
        tools->addStretch();
        for(auto *button:{&undo,&redo,&fit,&swatch}){button->setAutoDefault(false);tools->addWidget(button);}
        undo.setShortcut(QKeySequence::Undo);redo.setShortcut(QKeySequence("Ctrl+Shift+Z"));
        auto *body=new QHBoxLayout;layout->addLayout(body,1);
        body->addWidget(&board,1);
        auto *panel=new QWidget;panel->setMinimumWidth(226);
        auto *side=new QVBoxLayout(panel);side->setContentsMargins(6,0,0,0);body->addWidget(panel);
        auto section=[side](QString title){
            auto *label=new QLabel(title);label->setStyleSheet("font-weight:bold;color:#335570;padding:5px 0;");
            side->addWidget(label);
        };
        section("TEMPLATE");
        sizePreset.addItem("Custom");
        for(auto preset:QVector<QPair<int,double>>{{6,2.2},{8,2.6},{10,3.2},{12,3.5},{16,4.1},{20,5.0},{30,6.6},{34,7.3},{40,8.7}})
            sizePreset.addItem(QString("SS%1   /   %2 mm hole").arg(preset.first).arg(preset.second,0,'f',1),preset.second);
        sizePreset.setCurrentIndex(3);
        side->addWidget(&sizePreset);
        auto *form=new QFormLayout;side->addLayout(form);
        for(auto *field:{&diameter,&gap,&margin}){
            field->setRange(0,500);field->setSuffix(" mm");field->setKeyboardTracking(false);field->setSingleStep(.1);
        }
        diameter.setMinimum(.1);diameter.setValue(3.2);gap.setValue(.8);margin.setValue(5);
        form->addRow("Hole", &diameter);form->addRow("Edge gap",&gap);
        auto note=new QLabel("Changing pattern, hole size or gap resets manual edits. Test fit on scrap.");
        note->setWordWrap(true);note->setMaximumWidth(226);side->addWidget(note);
        section("MATERIAL ESTIMATE");
        auto *stock=new QFormLayout;side->addLayout(stock);
        reserve.setRange(0,100);reserve.setValue(5);reserve.setSuffix(" %");
        stock->addRow("Spare",&reserve);stock->addRow("Margin",&margin);
        count.setStyleSheet("background:#d9f2ed;color:#085950;padding:10px;");
        material.setStyleSheet("background:#e9eff6;color:#183f62;padding:10px;");
        side->addWidget(&count);side->addWidget(&material);side->addStretch();
        auto *bottom=new QHBoxLayout;layout->addLayout(bottom);
        bottom->addWidget(&notice,1);bottom->addWidget(&buttons);
        auto *ok=buttons.button(QDialogButtonBox::Ok);ok->setText("Create template");ok->setObjectName("make");
        connect(&buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        auto colour=[this]{
            QPixmap chip(18,18);chip.fill(board.colour);swatch.setIcon(QIcon(chip));board.viewport()->update();
        };
        colour();
        connect(&swatch,&QPushButton::clicked,this,[this,colour]{
            auto c=QColorDialog::getColor(board.colour,this);
            if(c.isValid()){board.colour=c;colour();}
        });
        connect(&pattern,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{regenerate();});
        connect(&sizePreset,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int i){
            if(i)diameter.setValue(sizePreset.currentData().toDouble());
        });
        connect(&diameter,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this](double d){
            if(std::abs(sizePreset.currentData().toDouble()-d)>.001)sizePreset.setCurrentIndex(0);
            regenerate();
        });
        connect(&gap,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{regenerate();});
        connect(&reserve,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{refresh();});
        connect(&margin,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{refresh();});
        connect(&tool,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int i){board.remove=i==1;refresh();});
        connect(&fit,&QPushButton::clicked,this,[this]{zoom();});
        connect(&undo,&QPushButton::clicked,this,[this]{future.append(model.points);model.points=past.takeLast();refresh();});
        connect(&redo,&QPushButton::clicked,this,[this]{past.append(model.points);model.points=future.takeLast();refresh();});
        board.edit=[this](QPointF p,bool remove){edit(p,remove);};
        regenerate();QTimer::singleShot(0,this,[this]{zoom();});
    }
};
}
