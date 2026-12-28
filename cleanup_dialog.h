#pragma once
#include "cleanup.h"

namespace cleanup {
struct Preview:QWidget {
    const Items *items=nullptr;
    const Report *report=nullptr;
    const QVector<QPointF> *repairs=nullptr;
    Preview *peer=nullptr;
    QRectF box;
    double zoom=1;
    QPointF pan,last;
    bool nodes=false;
    Preview(){setMinimumSize(265,260);setCursor(Qt::OpenHandCursor);}
    QTransform mapping() const{
        QTransform t;t.translate(width()/2.+pan.x(),height()/2.+pan.y());
        double k=zoom*qMin((width()-48)/qMax(.001,box.width()),(height()-48)/qMax(.001,box.height()));
        t.scale(k,k);t.translate(-box.center().x(),-box.center().y());return t;
    }
    void sync(){
        update();
        if(peer){peer->zoom=zoom;peer->pan=pan;peer->update();}
    }
    void mousePressEvent(QMouseEvent *e) override{last=e->pos();setCursor(Qt::ClosedHandCursor);}
    void mouseMoveEvent(QMouseEvent *e) override{pan+=QPointF(e->pos())-last;last=e->pos();sync();}
    void mouseReleaseEvent(QMouseEvent *) override{setCursor(Qt::OpenHandCursor);}
    void wheelEvent(QWheelEvent *e) override{
        auto point=mapping().inverted().map(e->position());
        zoom=qBound(1.,zoom*(e->angleDelta().y()>0?1.3:1/1.3),500.);
        pan+=e->position()-mapping().map(point);
        if(zoom==1)pan={};
        sync();
    }
    void paintEvent(QPaintEvent *) override{
        QPainter p(this);p.fillRect(rect(),Qt::white);
        if(!items||!report)return;
        auto t=mapping();p.setRenderHint(QPainter::Antialiasing);
        p.setTransform(t);
        for(auto &item:*items){
            QColor c=item.colour;
            if(c.lightness()>220)c=QColor("#708399");
            auto shade=c;shade.setAlpha(35);
            QPen pen(c,1.6);pen.setCosmetic(true);p.setPen(pen);
            p.setBrush(item.stroke||!curves::closed(item.path)?QBrush(Qt::NoBrush):QBrush(shade));p.drawPath(item.path);
        }
        p.resetTransform();
        if(nodes){
            p.setPen(QColor("#164078"));p.setBrush(Qt::white);
            for(auto &item:*items)for(int i=0;i<item.path.elementCount();++i){
                if(curves::handle(item.path,i))continue;
                auto q=t.map(QPointF(item.path.elementAt(i)));
                p.drawRect(QRectF(q-QPointF(2,2),QSizeF(4,4)));
            }
        }
        p.setBrush(Qt::white);p.setPen(QPen(QColor("#d06515"),2));
        for(auto q:report->ends)p.drawEllipse(t.map(q),4,4);
        p.setPen(QPen(QColor("#c02950"),2.5));
        for(auto q:report->hits){
            auto v=t.map(q);p.drawLine(v-QPointF(5,5),v+QPointF(5,5));p.drawLine(v-QPointF(5,-5),v+QPointF(5,-5));
        }
        if(repairs){
            p.setPen(QPen(QColor("#12836d"),2,Qt::DashLine));p.setBrush(Qt::NoBrush);
            for(auto q:*repairs)p.drawEllipse(t.map(q),8,8);
        }
    }
};
inline QString stats(const Report &r){
    return QString("Objects %1    /    Nodes %2\nOpen %3    /    Crossings %4%5")
        .arg(r.objects).arg(r.nodes).arg(r.open).arg(r.crossings).arg(r.limited?"+":"");
}
struct Dialog:QDialog {
    Items source;
    Report before;
    Result result;
    Preview left,right;
    QCheckBox duplicates{"Remove duplicate objects"},seal{"Close small gaps"},join{"Join nearby endpoints"},
        dust{"Remove small objects"},reduce{"Reduce nodes"},smooth{"Smooth gentle bends"},protect{"Protect centrelines"},nodes{"Show nodes"};
    QDoubleSpinBox gap,minimum,tolerance;
    QLabel summary,after;
    QPushButton apply{"Apply cleanup"};
    QTimer delay;
    Dialog(Items input,QWidget *owner):QDialog(owner),source(input),before(analyse(input)){
        setWindowTitle("Vector cleanup   /   Omega Vinyl Studio");resize(1110,620);
        auto *grid=new QGridLayout(this);
        grid->setColumnStretch(0,1);grid->setColumnStretch(1,1);grid->setRowStretch(1,1);
        left.peer=&right;right.peer=&left;left.items=&source;left.report=&before;
        right.items=&result.items;right.report=&result.after;left.repairs=&result.repairs;
        double x=1e100,y=x,r=-x,b=-x;
        for(auto &item:source){
            auto rect=item.path.boundingRect();x=qMin(x,rect.left());y=qMin(y,rect.top());r=qMax(r,rect.right());b=qMax(b,rect.bottom());
        }
        left.box=right.box=QRectF(x,y,r-x,b-y);
        auto title=[](QString text){
            auto *label=new QLabel(text);
            label->setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:9px;");return label;
        };
        grid->addWidget(title("BEFORE"),0,0);grid->addWidget(title("AFTER"),0,1);
        grid->addWidget(&left,1,0);grid->addWidget(&right,1,1);
        auto *prior=new QLabel(stats(before));grid->addWidget(prior,2,0);grid->addWidget(&after,2,1);
        for(auto *label:{prior,&after})label->setStyleSheet("background:#e2edf3;color:#183c57;font-weight:bold;padding:8px;");
        auto *key=new QHBoxLayout;grid->addLayout(key,3,0,1,2);
        key->addWidget(new QLabel("<b style='color:#bd5811'>Orange</b> endpoints     <b style='color:#bb254e'>Red</b> crossings     <b style='color:#12836d'>Green</b> repairs"));
        key->addStretch();key->addWidget(&nodes);
        auto *fit=new QPushButton("Fit both");key->addWidget(fit);
        connect(fit,&QPushButton::clicked,this,[this]{left.zoom=1;left.pan={};left.sync();});
        connect(&nodes,&QCheckBox::toggled,this,[this](bool on){left.nodes=right.nodes=on;left.sync();});
        auto *side=new QVBoxLayout;grid->addLayout(side,0,2,4,1);
        side->addWidget(title("PREPARE FOR CUTTING"));
        auto field=[&](QString name,QDoubleSpinBox &box,double lo,double value){
            auto *row=new QHBoxLayout;row->addWidget(new QLabel(name));row->addStretch();
            box.setDecimals(3);box.setRange(lo,10);box.setSingleStep(.025);box.setSuffix(" mm");box.setValue(value);
            box.setKeyboardTracking(false);row->addWidget(&box);side->addLayout(row);
            connect(&box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        };
        Options o;
        for(auto *box:{&duplicates,&seal,&join,&reduce,&protect})box->setChecked(true);
        for(auto *box:{&duplicates,&seal,&join})side->addWidget(box);
        field("Max gap",gap,0,o.gap);
        side->addWidget(&dust);field("Below",minimum,.001,o.minimum);
        side->addWidget(&reduce);field("Tolerance",tolerance,.001,o.tolerance);
        for(auto *box:{&smooth,&protect})side->addWidget(box);
        for(auto *box:{&duplicates,&seal,&join,&dust,&reduce,&smooth,&protect})
            connect(box,&QCheckBox::toggled,this,[this]{schedule();});
        side->addStretch();
        auto *note=new QLabel("Scroll to zoom. Drag either preview to pan both. Crossings are flagged for manual repair.");
        note->setWordWrap(true);note->setFixedWidth(246);side->addWidget(note);
        summary.setWordWrap(true);summary.setMinimumHeight(54);grid->addWidget(&summary,4,0,1,2);
        auto *buttons=new QHBoxLayout;grid->addLayout(buttons,4,2);
        auto *cancel=new QPushButton("Cancel");buttons->addWidget(cancel);buttons->addWidget(&apply);
        apply.setStyleSheet("background:#087870;color:white;padding:9px;font-weight:bold;");
        for(auto *button:{cancel,fit,&apply})button->setAutoDefault(false);
        connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
        connect(&apply,&QPushButton::clicked,this,[this]{if(!delay.isActive()&&result.error.isEmpty())accept();});
        delay.setSingleShot(true);connect(&delay,&QTimer::timeout,this,[this]{calculate();});
        calculate();
    }
    void schedule(){apply.setEnabled(false);delay.start(150);}
    void calculate(){
        delay.stop();gap.setEnabled(seal.isChecked()||join.isChecked());minimum.setEnabled(dust.isChecked());tolerance.setEnabled(reduce.isChecked());
        result=clean(source,{duplicates.isChecked(),seal.isChecked(),join.isChecked(),dust.isChecked(),reduce.isChecked(),
                             smooth.isChecked(),protect.isChecked(),gap.value(),minimum.value(),tolerance.value()});
        auto &r=result;after.setText(stats(r.after));
        QString text=QString("Duplicates removed %1    Small objects removed %2    Stray points removed %3    Gaps closed %4    Joins %5")
            .arg(r.duplicates).arg(r.smallRemoved).arg(r.stray).arg(r.closed).arg(r.joined);
        if(r.ambiguous)text+=QString("\nAmbiguous endpoints skipped %1").arg(r.ambiguous);
        if(r.after.limited||before.limited)text+="\nCrossing scan incomplete. Inspect a smaller selection.";
        if(r.after.crossings)text+="\nReview red markers before cutting.";
        bool warning=!r.error.isEmpty()||r.after.limited||before.limited||r.ambiguous||r.after.crossings;
        summary.setStyleSheet(QString("background:%1;color:white;padding:9px;").arg(warning?"#854b1d":"#12645d"));
        summary.setText(r.error.isEmpty()?text:r.error);
        apply.setEnabled(r.error.isEmpty());left.update();right.update();
    }
};
}
