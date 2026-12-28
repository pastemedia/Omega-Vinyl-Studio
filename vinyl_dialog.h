#pragma once
#include "vinyl.h"
#include <functional>

namespace vinyl {
struct Canvas:QGraphicsView {
    using QGraphicsView::QGraphicsView;
    void fit(){if(!sceneRect().isEmpty())fitInView(sceneRect(),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *e) override{QGraphicsView::resizeEvent(e);fit();}
};
struct Dialog:QDialog {
    Layers layers;
    Settings settings;
    Plan plan;
    QGraphicsScene scene;
    Canvas canvas{&scene};
    QListWidget order;
    QComboBox mode,marks,view;
    QDoubleSpinBox overlap,markSize,pad,margin;
    QCheckBox weed{"Weed box for this pass"};
    QPushButton earlier{"Earlier"},later{"Later"},reset{"Reset order"},simulate{"Preview pass..."},batch{"Export PLT set..."};
    QLabel status,estimate;
    std::function<void(const Plan&,const Settings&,int)> output;
    Dialog(Layers source,Settings options,QWidget *parent):QDialog(parent),layers(source),settings(options){
        setWindowTitle("Multi-colour production   /   Omega Vinyl Studio");
        resize(1050,685);
        auto *grid=new QGridLayout(this);
        grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        auto *top=new QHBoxLayout;
        top->addWidget(new QLabel("ALIGNMENT"));
        view.addItems({"All layers","Through selected step","Selected vinyl","Selected over ghost layers"});
        top->addWidget(&view);top->addStretch();
        top->addWidget(new QLabel(QString("%1 × %2 mm    /    Copies %3%4").arg(settings.width).arg(settings.height)
            .arg(settings.copies).arg(settings.mirror?"    /    Mirrored":"")));
        grid->addLayout(top,0,0);
        canvas.setRenderHint(QPainter::Antialiasing);
        canvas.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        canvas.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        canvas.setBackgroundBrush(QColor("#d9e3ec"));
        grid->addWidget(&canvas,1,0);
        auto *side=new QVBoxLayout;grid->addLayout(side,0,1,3,1);
        auto heading=[&](QString text){
            auto *label=new QLabel(text);label->setStyleSheet("background:#19334c;color:white;padding:8px;font-weight:bold;");
            side->addWidget(label);
        };
        heading("APPLICATION ORDER    /    First to last");
        order.setMinimumWidth(316);order.setMinimumHeight(120);
        order.setStyleSheet("QListWidget::item{padding:6px;} QListWidget::item:selected{background:#206b83;color:white;}");
        order.setIconSize({22,22});side->addWidget(&order,1);
        auto *steps=new QHBoxLayout;
        for(auto *b:{&earlier,&later,&reset})steps->addWidget(b);
        side->addLayout(steps);
        auto mm=[&](QDoubleSpinBox &box,double lo,double hi,double value){
            box.setRange(lo,hi);box.setValue(value);box.setSuffix(" mm");box.setSingleStep(.25);box.setKeyboardTracking(false);
        };
        mm(overlap,0,10,settings.overlap);mm(markSize,2,30,settings.markSize);
        mm(pad,.5,100,3);mm(margin,1,100,settings.margin);
        auto *perPass=new QHBoxLayout;perPass->addWidget(&weed);perPass->addWidget(&pad);side->addLayout(perPass);
        estimate.setStyleSheet("background:#e3f3f1;color:#11534d;padding:8px;font-weight:bold;");side->addWidget(&estimate);
        heading("ALL PASSES");
        auto *form=new QFormLayout;side->addLayout(form);
        mode.addItems({"Full backing","Knockout"});mode.setCurrentIndex(settings.knockout?1:0);
        marks.addItems({"None","Three squares","Three diamonds"});marks.setCurrentIndex(settings.marks);
        form->addRow("Layering",&mode);form->addRow("Overlap",&overlap);
        form->addRow("Registration",&marks);form->addRow("Mark size",&markSize);form->addRow("Edge margin",&margin);
        auto *hint=new QLabel("Knockout removes covered areas. Overlap leaves a lip under the upper vinyl.");
        hint->setWordWrap(true);hint->setMaximumWidth(315);side->addWidget(hint);
        status.setWordWrap(true);status.setMinimumHeight(60);grid->addWidget(&status,2,0);
        auto *bar=new QHBoxLayout;grid->addLayout(bar,3,0,1,2);
        auto *close=new QPushButton("Close");bar->addWidget(close);bar->addStretch();bar->addWidget(&simulate);bar->addWidget(&batch);
        batch.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:9px;");
        for(auto *b:{close,&earlier,&later,&reset,&simulate,&batch})b->setAutoDefault(false);
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&earlier,&QPushButton::clicked,this,[this]{movePass(-1);});
        connect(&later,&QPushButton::clicked,this,[this]{movePass(1);});
        connect(&reset,&QPushButton::clicked,this,[this]{
            std::sort(layers.begin(),layers.end(),[](const Layer &a,const Layer &b){return a.original<b.original;});
            rebuild(0);
        });
        connect(&order,&QListWidget::currentRowChanged,this,[this]{draw();});
        connect(&view,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{draw();});
        for(auto *box:{&mode,&marks})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{updatePlan();});
        for(auto *box:{&markSize,&overlap,&margin})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{updatePlan();});
        connect(&weed,&QCheckBox::toggled,this,[this](bool on){layers[order.currentRow()].weed=on;updatePlan();});
        connect(&pad,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this](double value){layers[order.currentRow()].pad=value;updatePlan();});
        connect(&simulate,&QPushButton::clicked,this,[this]{if(output)output(plan,settings,order.currentRow());});
        connect(&batch,&QPushButton::clicked,this,[this]{if(output)output(plan,settings,-1);});
        rebuild(0);
    }
    void movePass(int by){
        int row=order.currentRow(),to=row+by;
        if(row<0||to<0||to>=layers.size())return;
        layers.swapItemsAt(row,to);rebuild(to);
    }
    void updatePlan(){rebuild(order.currentRow());}
    void rebuild(int selected){
        settings.knockout=mode.currentIndex()==1;settings.marks=marks.currentIndex();
        settings.margin=margin.value();settings.overlap=overlap.value();settings.markSize=markSize.value();
        overlap.setEnabled(settings.knockout);markSize.setEnabled(settings.marks!=0);
        plan=make(layers,settings);
        QSignalBlocker block(order);order.clear();
        for(int i=0;i<layers.size();++i){
            auto &layer=layers[i];
            QPixmap chip(22,22);chip.fill(layer.colour);QPainter painter(&chip);
            painter.setPen(QColor("#8497a5"));painter.drawRect(0,0,21,21);painter.end();
            QString metric;
            if(plan.error.isEmpty()){
                auto &pass=plan.passes[i];
                metric=pass.shape.isEmpty()?"Covered":QString("%1 m²").arg(pass.feed*plan.width/1e6,0,'f',4);
            }
            auto *item=new QListWidgetItem(QIcon(chip),QString("%1    %2     %3").arg(i+1,2,10,QChar('0')).arg(layer.colour.name().toUpper(),metric),&order);
            item->setToolTip(layer.weed?QString("Weed margin %1 mm").arg(layer.pad):"No weed box");
        }
        order.setCurrentRow(selected);
        draw();
    }
    void draw(){
        int row=order.currentRow();
        if(row<0)return;
        earlier.setEnabled(row>0);later.setEnabled(row+1<layers.size());
        QSignalBlocker w(weed),p(pad);
        weed.setChecked(layers[row].weed);pad.setValue(layers[row].pad);pad.setEnabled(weed.isChecked());
        scene.clear();
        bool valid=plan.error.isEmpty();
        batch.setEnabled(valid);simulate.setEnabled(valid&&!plan.passes[row].shape.isEmpty());
        status.setStyleSheet(QString("background:%1;color:white;padding:10px;").arg(valid?"#19334c":"#903d33"));
        if(!valid){status.setText(plan.error);estimate.setText("Adjust layout to continue.");return;}
        auto &pass=plan.passes[row];
        estimate.setText(pass.shape.isEmpty()?"Covered completely. Pass skipped.":QString("Feed %1 mm     /     %2 m²")
            .arg(pass.feed).arg(pass.feed*plan.width/1e6,0,'f',4));
        int steps=0;
        scene.setSceneRect(0,0,plan.width,plan.feed);
        scene.addRect(scene.sceneRect(),QPen(QColor("#8ba3b6"),0),QBrush(Qt::white));
        int mode=view.currentIndex();
        auto paint=[&](int i,bool ghost){
            auto &layer=plan.passes[i];
            auto *item=scene.addPath(layer.shape,QPen(layer.colour.lightness()>230?QColor("#a2afbd"):layer.colour,0),QBrush(layer.colour));
            if(ghost)item->setOpacity(.16);
        };
        for(int i=0;i<plan.passes.size();++i){
            if(plan.passes[i].shape.isEmpty())continue;
            ++steps;
            if(!mode||(mode==1&&i<=row))paint(i,false);
            if(mode==3&&i!=row)paint(i,true);
        }
        if(mode>=2)paint(row,false);
        if(!pass.shape.isEmpty()||mode<2)scene.addPath(plan.marks,QPen(QColor("#172b42"),0),QBrush(QColor("#172b42")));
        if(!pass.box.isEmpty())scene.addPath(pass.box,QPen(QColor("#9653bf"),0,Qt::DashLine));
        status.setText(QString("Passes %1    /    Total feed %2 mm    /    Full roll width %3 m²\n%4")
            .arg(steps).arg(plan.total).arg(plan.total*plan.width/1e6,0,'f',4)
            .arg(pass.box.isEmpty()?"Shared lower-left origin. Empty passes are skipped.":"Purple dashes show the selected weed box. All passes use a common origin."));
        if(plan.collapsed)status.setText(status.text()+QString("\nSkipped %1 contours that collapse at 0.025 mm resolution.").arg(plan.collapsed));
        canvas.fit();
    }
};
}
