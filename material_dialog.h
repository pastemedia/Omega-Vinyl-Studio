#pragma once
#include "material.h"

namespace material {
struct Dialog : QDialog {
    Art source;
    Settings settings;
    Plan plan;
    QComboBox mode,panel,colour;
    QDoubleSpinBox margin,gap,overlap;
    QSpinBox copies;
    QCheckBox rotate{"Allow 90 degree rotation"};
    QLabel totals,detail,hint;
    QGraphicsScene scene;
    QGraphicsView view{&scene};
    QPushButton preview{"Preview selected panel"},batch{"Export PLT set"};
    QTimer delay;
    std::function<void(const Plan&,int,QString,bool)> output;
    std::function<void(double,QString)> quote;
    double feed=0;
    QPushButton costing{"Cost selected pass"};

    Dialog(Art artwork,Settings initial,double minimumMargin,QWidget *parent)
        :QDialog(parent),source(artwork),settings(initial){
        setWindowTitle("Material optimization   /   Omega Vinyl Studio");
        resize(990,640);
        auto *grid=new QGridLayout(this);
        grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        grid->addWidget(&panel,0,0);grid->addWidget(&colour,0,1);
        view.setRenderHint(QPainter::Antialiasing);view.setBackgroundBrush(QColor("#d6dfe7"));
        view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        grid->addWidget(&view,1,0);grid->addWidget(&detail,2,0);
        auto *form=new QFormLayout;
        grid->addLayout(form,1,1,2,1);
        auto *info=new QLabel(QString("Material   %1 x %2 mm%3").arg(initial.width).arg(initial.height)
            .arg(initial.mirror?"   /   mirrored":""));
        info->setStyleSheet("color:#096e70;font-weight:bold;padding:6px;");
        form->addRow(info);
        mode.addItems({"Grouped copies","Nest separate objects","Tile large design"});
        form->addRow("Layout",&mode);
        copies.setRange(1,500);copies.setValue(initial.copies);form->addRow("Copies",&copies);
        for(auto *box:{&margin,&overlap,&gap}){
            box->setRange(0,50000);box->setSuffix(" mm");box->setKeyboardTracking(false);
            connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        }
        margin.setMinimum(minimumMargin);margin.setValue(qMax(initial.margin,minimumMargin));
        margin.setToolTip("Minimum includes any active weed border and software blade offset.");
        overlap.setValue(initial.overlap);gap.setValue(initial.gap);
        form->addRow("Edge margin",&margin);form->addRow("Spacing",&gap);
        form->addRow("Panel overlap",&overlap);form->addRow(&rotate);rotate.setChecked(initial.rotate);
        hint.setWordWrap(true);hint.setMaximumWidth(305);
        hint.setStyleSheet("background:#e6eef6;padding:8px;");form->addRow(&hint);
        totals.setStyleSheet("background:#19334c;color:white;padding:12px;font-weight:bold;");
        form->addRow(&totals);
        form->addRow(new QLabel("Estimates use rectangular footprints.\nActual weeding scrap will vary."));
        auto *bar=new QHBoxLayout;
        auto *close=new QPushButton("Close");
        bar->addStretch();bar->addWidget(close);bar->addWidget(&costing);bar->addWidget(&batch);bar->addWidget(&preview);
        connect(&costing,&QPushButton::clicked,this,[this]{if(quote)quote(feed,colour.currentData().toString());});
        preview.setStyleSheet("background:#087870;color:white;padding:8px;");
        grid->addLayout(bar,3,0,1,2);
        QStringList names;
        for(auto &part:source){
            auto name=part.colour.name();
            if(!names.contains(name)){
                QPixmap chip(16,16);chip.fill(part.colour);names<<name;
                colour.addItem(QIcon(chip),"Vinyl "+name,name);
            }
        }
        if(names.size()>1)colour.addItem("All visible colours",QString());
        delay.setSingleShot(true);
        connect(&delay,&QTimer::timeout,this,[this]{calculate();});
        connect(&mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        connect(&copies,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{schedule();});
        connect(&rotate,&QCheckBox::toggled,this,[this]{schedule();});
        for(auto *combo:{&panel,&colour})connect(combo,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{draw();});
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&preview,&QPushButton::clicked,this,[this]{output(plan,panel.currentIndex(),colour.currentData().toString(),false);});
        connect(&batch,&QPushButton::clicked,this,[this]{output(plan,panel.currentIndex(),colour.currentData().toString(),true);});
        calculate();
    }
    void schedule(){
        preview.setEnabled(false);batch.setEnabled(false);costing.setEnabled(false);delay.start(150);
    }
    void calculate(){
        delay.stop();
        settings.mode=static_cast<Mode>(mode.currentIndex());
        settings.margin=margin.value();settings.copies=copies.value();
        settings.gap=gap.value();settings.overlap=overlap.value();settings.rotate=rotate.isChecked();
        bool tile=settings.mode==Tiles;
        overlap.setEnabled(tile);gap.setEnabled(!tile);rotate.setEnabled(!tile);
        hint.setText(tile?"Rows start at the top left. X and Y give the panel origin on the full design. Empty panels are skipped. Overlap repeats artwork.":
            settings.mode==Objects?"Each object moves independently. Use grouped copies for logos, layered colours, text or cutouts that must stay together.":
            "Keeps all visible objects together. Copies wrap across rows and additional sheets as needed.");
        plan=make(source,settings);
        QSignalBlocker guard(panel);panel.clear();
        int id=0;
        for(const auto &s:plan.sheets)panel.addItem(QString("%1 / %2    %3").arg(++id).arg(plan.sheets.size()).arg(s.label));
        draw();
    }
    void draw(){
        scene.clear();preview.setEnabled(false);batch.setEnabled(false);costing.setEnabled(false);
        if(delay.isActive())return;
        if(!plan.error.isEmpty()||panel.currentIndex()<0){totals.setText("No layout");detail.setText(plan.error);return;}
        const auto &s=plan.sheets[panel.currentIndex()];
        auto selected=colour.currentData().toString();
        auto included=[&](const Part &part){return selected.isEmpty()||part.colour.name()==selected;};
        double length=0,footprint=0;
        int count=0;
        for(const auto &sheet:plan.sheets){
            if(!std::any_of(sheet.art.begin(),sheet.art.end(),included))continue;
            length+=sheet.length;count++;
            if(settings.mode==Objects){
                for(int i=0;i<sheet.art.size();++i)if(included(sheet.art[i]))
                    footprint+=sheet.boxes[i].width()*sheet.boxes[i].height();
            }else{
                for(auto box:sheet.boxes)footprint+=box.width()*box.height();
            }
        }
        double area=length*settings.width;
        feed=length;costing.setEnabled(count>0);
        totals.setText(QString("Selected pass  /  %1 panels\n%2 mm roll length\n%3 sq m vinyl\n%4% outside footprints\n%5 rotations in full layout")
            .arg(count).arg(length,0,'f',2).arg(area/1e6,0,'f',4)
            .arg(area?qMax(0.,100*(1-footprint/area)):0,0,'f',1).arg(plan.rotations));
        scene.setSceneRect(0,0,settings.width,s.length);
        scene.addRect(scene.sceneRect(),QPen(Qt::gray,0),QBrush(Qt::white));
        for(auto box:s.boxes)scene.addRect(box,QPen(QColor("#7291ae"),0,Qt::DashLine));
        bool visible=false;
        for(const auto &part:s.art){
            bool enabled=included(part);
            visible|=enabled;
            auto *item=scene.addPath(part.path,QPen(QColor("#21364c"),0),QBrush(part.colour));
            if(!enabled)item->setOpacity(.12);
        }
        detail.setText(QString("%1 x %2 mm   |   %3").arg(settings.width).arg(s.length,0,'f',2)
            .arg(visible?"Dashed boxes show spacing only":"No paths in this colour on this panel"));
        preview.setEnabled(visible);batch.setEnabled(count>0);
        QTimer::singleShot(0,this,[this]{fit();});
    }
    void fit(){view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *event) override{QDialog::resizeEvent(event);fit();}
};
} // namespace material
