#pragma once
#include "precision.h"

namespace precision {
struct Drawing:QGraphicsView {
    QGraphicsScene paper;
    Notes notes;
    QVector<QPointF> anchors,picked;
    QVector<double> axes[2];
    QPointF hover;
    bool tracking=false,aligned[2]={false,false},snap=true;
    int tool=Distance,selected=-1;
    double offset=10;
    std::function<void(QPointF)> click;
    std::function<void(QString)> message;
    Drawing(QRectF sheet,Notes n):notes(n){
        setScene(&paper);paper.setSceneRect(sheet);
        setMouseTracking(true);setRenderHint(QPainter::Antialiasing);
        setBackgroundBrush(QColor("#d8e3ed"));setMinimumSize(440,330);
        setTransformationAnchor(AnchorUnderMouse);setDragMode(ScrollHandDrag);
    }
    void fit(){
        QRectF box=sceneRect();
        for(auto &d:notes.list)box|=d.bounds();
        for(auto *item:paper.items())box|=item->sceneBoundingRect();
        double margin=qMax(box.width(),box.height())*.08;
        fitInView(box.adjusted(-margin,-margin,margin,margin),Qt::KeepAspectRatio);
    }
    void resizeEvent(QResizeEvent *event) override{QGraphicsView::resizeEvent(event);fit();}
    void wheelEvent(QWheelEvent *event) override{
        double k=event->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*k>.002&&transform().m11()*k<500)scale(k,k);
    }
    void targets(QRectF box){
        for(double x:{box.left(),box.center().x(),box.right()})axes[0]<<x;
        for(double y:{box.top(),box.center().y(),box.bottom()})axes[1]<<y;
        anchors<<box.center();
    }
    void artwork(const material::Art &art,const QVector<double> guides[2]){
        paper.clear();anchors.clear();
        for(int j:{0,1})axes[j]=guides[j];
        targets(sceneRect());paper.addRect(sceneRect(),QPen(QColor("#8595a4"),0),QBrush(Qt::white));
        for(auto &part:art){
            auto &path=part.path;
            paper.addPath(path,QPen(part.stroke?part.colour:QColor("#293f50"),0),part.stroke?QBrush(Qt::NoBrush):QBrush(part.colour));
            targets(path.boundingRect());
            for(int i=0;i<path.elementCount()&&anchors.size()<100000;++i){
                auto e=path.elementAt(i);
                if(e.isLineTo())anchors<<(QPointF(e)+QPointF(path.elementAt(i-1)))/2;
                if(e.isLineTo()||e.isMoveTo())anchors<<QPointF(e);
                else if(e.isCurveTo()&&i+2<path.elementCount()){i+=2;anchors<<QPointF(path.elementAt(i));}
            }
        }
        viewport()->update();
    }
    QPointF locate(QPointF pos,bool bypass=false){
        aligned[0]=aligned[1]=false;
        if(!snap||bypass)return pos;
        double tolerance=7/transform().m11(),best=tolerance;
        QPointF result=pos;
        auto consider=[&](QPointF q){
            double distance=QLineF(pos,q).length();
            if(distance<best){best=distance;result=q;}
        };
        for(auto pt:anchors)consider(pt);
        for(auto pt:picked)consider(pt);
        if(best<tolerance){aligned[0]=aligned[1]=true;return result;}
        for(int axis:{0,1}){
            double &v=axis?result.ry():result.rx();
            double start=v;best=tolerance;
            auto test=[&](double t){
                if(std::abs(t-start)<best){best=std::abs(t-start);v=t;aligned[axis]=true;}
            };
            for(double t:axes[axis])test(t);
            for(auto pt:picked)test(axis?pt.y():pt.x());
        }
        return result;
    }
    Dimension pending() const{
        if(picked.isEmpty())return {};
        return {tool,picked.first(),picked.size()>1?picked[1]:hover,hover,offset};
    }
    void mouseMoveEvent(QMouseEvent *e) override{
        QGraphicsView::mouseMoveEvent(e);
        hover=locate(mapToScene(e->pos()),e->modifiers()&Qt::AltModifier);tracking=tool<=Arc;
        auto d=pending();
        if(message)message(QString("X  %1     Y  %2    %3").arg(length(hover.x(),notes.unit),length(hover.y(),notes.unit),
            d.valid()&&(tool!=Angle||picked.size()==2)?d.label(notes.unit):QString()));
        viewport()->update();
    }
    void mousePressEvent(QMouseEvent *e) override{
        if(e->button()==Qt::RightButton){picked.clear();viewport()->update();return;}
        if(e->button()==Qt::LeftButton&&tool<=Arc&&!(e->modifiers()&Qt::ControlModifier)){
            hover=locate(mapToScene(e->pos()),e->modifiers()&Qt::AltModifier);
            if(click)click(hover);
            viewport()->update();return;
        }
        QGraphicsView::mousePressEvent(e);
    }
    void leaveEvent(QEvent *e) override{tracking=false;viewport()->update();QGraphicsView::leaveEvent(e);}
    void drawForeground(QPainter *p,const QRectF &area) override{
        double px=1/transform().m11();
        for(int i=0;i<notes.list.size();++i)notes.list[i].draw(*p,notes.unit,14*px,QColor(i==selected?"#b44611":"#125ead"));
        if(!tracking)return;
        p->setPen(QPen(QColor("#bc4e9c"),0,Qt::DashLine));
        if(aligned[0])p->drawLine(QPointF(hover.x(),area.top()),QPointF(hover.x(),area.bottom()));
        if(aligned[1])p->drawLine(QPointF(area.left(),hover.y()),QPointF(area.right(),hover.y()));
        p->setBrush(Qt::white);p->drawEllipse(hover,4*px,4*px);
        if(!picked.isEmpty()){
            if(tool==Angle&&picked.size()==1)p->drawLine(picked.first(),hover);
            else pending().draw(*p,notes.unit,14*px,QColor("#b44611"));
        }
    }
};
struct Dialog:QDialog {
    material::Art original,art,added;
    Drawing drawing;
    QVector<double> guides[2];
    QColor ink;
    int polygon=-1;
    Path replacement;
    QComboBox mode,unit;
    QDoubleSpinBox x,y,size,start,sweep,offset;
    // Changing the displayed unit must not feed rounded text back into the drawing.
    QMap<QDoubleSpinBox*,double> millimetres;
    QCheckBox snap{"Smart snap"};
    QListWidget list;
    QPushButton insert{"Add path"},remove{"Remove dimension"},save{"Dimensioned PDF..."};
    QLabel hint,status;
    QFormLayout *form;
    Dialog(material::Art source,QRectF sheet,Notes notes,const QVector<double> grid[2],int target,QColor colour,QWidget *owner)
        :QDialog(owner),original(source),drawing(sheet,notes),ink(colour),polygon(target){
        setWindowTitle("Precision drawing   /   Omega Vinyl Studio");resize(1060,665);
        for(int i:{0,1})guides[i]=grid[i];
        auto *layout=new QGridLayout(this);layout->setColumnStretch(0,1);layout->setRowStretch(1,1);
        auto *bar=new QHBoxLayout;layout->addLayout(bar,0,0);
        unit.addItems({"mm","cm","in"});unit.setCurrentIndex(notes.unit);
        bar->addWidget(new QLabel("UNITS"));bar->addWidget(&unit);bar->addStretch();
        snap.setChecked(true);bar->addWidget(&snap);
        auto *fit=new QPushButton("Fit drawing");bar->addWidget(fit);
        layout->addWidget(&drawing,1,0);
        status.setStyleSheet("background:#19334c;color:white;padding:9px;font-weight:bold;");
        status.setText("Wheel to zoom    /    Ctrl + drag to pan    /    Alt bypasses snapping");
        layout->addWidget(&status,2,0);
        auto *side=new QVBoxLayout;layout->addLayout(side,0,1,3,1);
        auto heading=[&](QString text){
            auto *label=new QLabel(text);label->setStyleSheet("background:#19334c;color:white;padding:9px;font-weight:bold;");side->addWidget(label);
        };
        heading("PRECISION TOOLS");
        mode.addItems({"Aligned distance","Horizontal distance","Vertical distance","Angle","Exact line","Exact arc","Round corners","Chamfer corners"});
        side->addWidget(&mode);hint.setWordWrap(true);hint.setFixedWidth(290);side->addWidget(&hint);
        form=new QFormLayout;side->addLayout(form);
        for(auto *field:{&x,&y,&size,&offset}){
            field->setDecimals(5);field->setRange(-50000,50000);field->setKeyboardTracking(false);
        }
        size.setMinimum(.0001);x.setValue(50);y.setValue(50);size.setValue(25);offset.setValue(10);
        for(auto *field:{&x,&y,&size,&offset}){
            millimetres[field]=field->value();
            connect(field,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this,field](double v){
                millimetres[field]=qBound(-50000.,v*factor(drawing.notes.unit),50000.);
            });
        }
        for(auto *angle:{&start,&sweep}){angle->setRange(-360,360);angle->setSuffix(QChar(0xb0));}
        sweep.setValue(90);
        form->addRow("X",&x);form->addRow("Y",&y);form->addRow("Length",&size);
        form->addRow("Start angle",&start);form->addRow("Sweep",&sweep);form->addRow("Offset",&offset);
        side->addWidget(&insert);heading("DIMENSIONS    /    Reference only");
        list.setMinimumHeight(85);side->addWidget(&list,1);side->addWidget(&remove);
        auto *actions=new QDialogButtonBox(QDialogButtonBox::Cancel|QDialogButtonBox::Apply);
        auto *apply=actions->button(QDialogButtonBox::Apply);
        apply->setStyleSheet("background:#087870;color:white;padding:8px 18px;font-weight:bold;");
        layout->addWidget(&save,3,0,Qt::AlignLeft);layout->addWidget(actions,3,1);
        for(auto *button:{fit,&save,&insert,&remove})button->setAutoDefault(false);
        connect(apply,&QPushButton::clicked,this,&QDialog::accept);
        connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(fit,&QPushButton::clicked,this,[this]{drawing.fit();});
        connect(&snap,&QCheckBox::toggled,this,[this](bool on){drawing.snap=on;});
        connect(&mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{changeMode();});
        connect(&unit,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int next){changeUnits(next);});
        connect(&offset,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{
            drawing.offset=millimetres[&offset];drawing.viewport()->update();
        });
        connect(&list,&QListWidget::currentRowChanged,this,[this](int row){
            drawing.selected=row;remove.setEnabled(row>=0);drawing.viewport()->update();
        });
        connect(&remove,&QPushButton::clicked,this,[this]{
            if(list.currentRow()>=0)drawing.notes.list.removeAt(list.currentRow());
            rows();status.setText("Dimension removed.");
        });
        connect(&insert,&QPushButton::clicked,this,[this]{addPath();});
        connect(&save,&QPushButton::clicked,this,[this]{
            auto file=QFileDialog::getSaveFileName(this,"Save dimensioned drawing","dimensions.pdf","PDF (*.pdf)");
            if(!file.isEmpty()&&!pdf(file,art,drawing.notes,drawing.sceneRect()))QMessageBox::warning(this,"PDF","Cannot save drawing.");
        });
        drawing.message=[this](QString s){status.setText(s);};
        drawing.click=[this](QPointF q){pick(q);};
        drawing.notes.unit=0;changeUnits(notes.unit);changeMode();refresh();
    }
    void refresh(){
        art=original;
        if(!replacement.isEmpty())art[polygon].path=replacement;
        art+=added;drawing.artwork(art,guides);
    }
    void rows(){
        list.clear();remove.setEnabled(false);
        for(auto &d:drawing.notes.list)list.addItem(mode.itemText(d.kind)+"    "+d.label(drawing.notes.unit));
        drawing.viewport()->update();
    }
    void changeUnits(int next){
        auto &notes=drawing.notes;
        for(auto *field:{&x,&y,&size,&offset}){
            QSignalBlocker block(field);
            double mm=millimetres[field];
            field->setDecimals(next==2?5:next==1?4:3);
            field->setRange(field==&size?.001/factor(next):-50000/factor(next),50000/factor(next));
            field->setSuffix(" "+suffix(next));field->setValue(mm/factor(next));
        }
        notes.unit=next;drawing.offset=millimetres[&offset];rows();
    }
    void changeMode(){
        int tool=drawing.tool=mode.currentIndex();drawing.picked.clear();drawing.tracking=false;
        auto show=[&](QWidget *box,bool on){box->setVisible(on);form->labelForField(box)->setVisible(on);};
        show(&x,tool==Line||tool==Arc);show(&y,tool==Line||tool==Arc);show(&size,tool>=Line);
        show(&start,tool==Line||tool==Arc);show(&sweep,tool==Arc);show(&offset,tool<Angle);
        static_cast<QLabel*>(form->labelForField(&size))->setText(tool==Line?"Length":tool==Chamfer?"Setback":"Radius");
        insert.setVisible(tool>=Line);insert.setEnabled(tool<Round||polygon>=0);
        insert.setText(tool>=Round?"Update corners":"Add path");
        hint.setText(tool<Angle?"Click two points. Offset sets the label side and distance. Right-click cancels a pick.":
            tool==Angle?"Click the vertex, then a point on each ray. Right-click cancels a pick.":
            tool<Round?"Click for start or arc centre, or enter X and Y. Positive angles turn anticlockwise from the right. Add path creates a cut line.":
            polygon<0?"Select one closed straight-sided path before opening this tool.":"Changes every corner of the original polygon. Check the result before applying.");
        status.setText("Wheel to zoom    /    Ctrl + drag to pan    /    Alt bypasses snapping");
        drawing.viewport()->update();
    }
    void pick(QPointF point){
        if(drawing.tool>=Line){
            if(drawing.tool<=Arc){
                if(std::abs(point.x())>50000||std::abs(point.y())>50000)return;
                x.setValue(point.x()/factor(drawing.notes.unit));y.setValue(point.y()/factor(drawing.notes.unit));
                millimetres[&x]=point.x();millimetres[&y]=point.y();
            }
            return;
        }
        if(drawing.picked.size()<(drawing.tool==Angle?2:1)){drawing.picked<<point;return;}
        drawing.hover=point;auto d=drawing.pending();drawing.picked.clear();
        if(!d.valid()||drawing.notes.list.size()>=1000){status.setText("Use distinct points and up to 1,000 dimensions.");return;}
        drawing.notes.list<<d;rows();list.setCurrentRow(list.count()-1);status.setText(d.label(drawing.notes.unit));
    }
    void addPath(){
        int tool=drawing.tool;
        if(tool>=Round){
            if(polygon<0)return;
            QString error;
            auto path=corners(original[polygon].path,millimetres[&size],tool==Round,error);
            if(!error.isEmpty()){status.setText(error);return;}
            replacement=path;
        }else{
            auto path=construct(tool==Arc,{millimetres[&x],millimetres[&y]},millimetres[&size],start.value(),sweep.value());
            if(path.isEmpty()){status.setText("Enter a positive size and nonzero arc sweep.");return;}
            added.append(material::Part{path,ink,true});
        }
        refresh();drawing.fit();status.setText("Preview updated. Apply to keep your changes.");
    }
};
}
