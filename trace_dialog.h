#pragma once
#include "tracing.h"
#include <QtConcurrent/QtConcurrentRun>

namespace tracing {
struct Pane : QGraphicsView {
    using QGraphicsView::QGraphicsView;
    void resizeEvent(QResizeEvent *event) override{
        QGraphicsView::resizeEvent(event);
        fitInView(sceneRect(),Qt::KeepAspectRatio);
    }
};
struct Dialog : QDialog {
    QImage source;
    QColor ink;
    QGraphicsScene before,after;
    Pane original{&before},preview{&after};
    QComboBox mode;
    QCheckBox invert{"Trace light pixels"},white{"Remove near-white"},outlines{"Show cut lines"};
    QSpinBox threshold,colours,areaLimit,smoothing;
    QDoubleSpinBox tolerance,widthMM;
    QLabel summary;
    QDialogButtonBox actions{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    QTimer delay;
    QFutureWatcher<Result> worker;
    bool working=false,dirty=false;
    Result output;
    QString engine;

    Dialog(QImage image,QColor selected,QString code,QWidget *parent=nullptr)
      :QDialog(parent),source(image),ink(selected),engine(code){
        setWindowTitle("Trace artwork   /   Omega Vinyl Studio");
        resize(1050,570);
        auto *layout=new QGridLayout(this);
        auto *form=new QFormLayout;
        auto title=[](QString name){
            auto *label=new QLabel(name);
            label->setStyleSheet("color:#147674;font-weight:bold;padding:6px;");
            return label;
        };
        layout->addWidget(title("SOURCE"),0,0);
        layout->addWidget(title("VECTOR PREVIEW"),0,1);
        layout->addWidget(title("TRACE SETTINGS"),0,2);
        layout->addWidget(&original,1,0);layout->addWidget(&preview,1,1);
        layout->setColumnStretch(0,1);layout->setColumnStretch(1,1);
        layout->addLayout(form,1,2);
        layout->addWidget(&summary,2,0,1,2);layout->addWidget(&actions,2,2);
        for(auto *view:{&original,&preview}){
            view->setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
            view->setBackgroundBrush(QColor("#dce4ed"));
            view->setSceneRect(0,0,source.width(),source.height());
            view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        }
        before.addPixmap(QPixmap::fromImage(source));
        mode.addItems({"Single colour","Separate colours"});
        threshold.setRange(1,255);threshold.setValue(128);
        colours.setRange(2,8);colours.setValue(3);white.setChecked(true);
        areaLimit.setRange(1,10000);areaLimit.setValue(2);areaLimit.setSuffix(" px^2");
        smoothing.setRange(0,4);
        tolerance.setRange(0,5);tolerance.setValue(0.6);tolerance.setSingleStep(0.1);tolerance.setSuffix(" px");
        widthMM.setRange(0.1,50000);widthMM.setValue(100);widthMM.setSuffix(" mm");
        form->addRow("Mode",&mode);form->addRow("Threshold",&threshold);form->addRow(&invert);
        form->addRow("Max colours",&colours);form->addRow(&white);
        form->addRow("Min. area",&areaLimit);form->addRow("Smoothing",&smoothing);
        form->addRow("Node tolerance",&tolerance);form->addRow("Image width",&widthMM);
        form->addRow(&outlines);
        auto *help=new QLabel("Increase tolerance for fewer nodes. Set smoothing and tolerance to zero for exact pixel edges.");
        help->setWordWrap(true);help->setMaximumWidth(240);form->addRow(help);
        actions.button(QDialogButtonBox::Ok)->setText("Insert vectors");
        connect(&actions,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
        delay.setSingleShot(true);
        connect(&delay,&QTimer::timeout,this,[this]{start();});
        connect(&worker,&QFutureWatcher<Result>::finished,this,[this]{
            working=false;
            if(dirty){if(!delay.isActive())start();return;}
            output=worker.result();
            actions.button(QDialogButtonBox::Ok)->setEnabled(output.error.isEmpty()&&!output.layers.isEmpty());
            redraw();
        });
        for(auto *spin:{&threshold,&colours,&areaLimit,&smoothing})
            connect(spin,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{schedule();});
        connect(&tolerance,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        connect(&mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        for(auto *check:{&invert,&white})connect(check,&QCheckBox::toggled,this,[this]{schedule();});
        connect(&outlines,&QCheckBox::toggled,this,[this]{if(!dirty&&!working)redraw();});
        schedule();
    }
    void schedule(){
        bool multi=mode.currentIndex()==1;
        threshold.setEnabled(!multi);invert.setEnabled(!multi);
        colours.setEnabled(multi);white.setEnabled(multi);
        dirty=true;delay.start(160);
        actions.button(QDialogButtonBox::Ok)->setEnabled(false);
        summary.setText("Tracing...");
    }
    void start(){
        if(working)return;
        dirty=false;working=true;
        Settings s;
        s.colours=mode.currentIndex()?colours.value():1;
        s.threshold=threshold.value();s.minimumArea=areaLimit.value();
        s.smoothing=smoothing.value();s.tolerance=tolerance.value();
        s.invert=invert.isChecked();s.ignoreWhite=white.isChecked();s.ink=ink;
        // Capture values only, so closing the dialog never leaves a dangling UI reference.
        worker.setFuture(QtConcurrent::run([image=source,code=engine,s](){
            QJSEngine js;
            js.evaluate(code);
            return run(js,image,s);
        }));
    }
    void redraw(){
        after.clear();
        if(!output.error.isEmpty()){summary.setText(output.error);return;}
        for(const auto &layer:output.layers){
            if(outlines.isChecked())after.addPath(layer.path,QPen(QColor("#1c374d"),0));
            else after.addPath(layer.path,QPen(Qt::NoPen),QBrush(layer.colour));
        }
        summary.setText(QString("%1 colours    /    %2 contours    /    %3 to %4 nodes")
            .arg(output.layers.size()).arg(output.contours).arg(output.inputNodes).arg(output.nodes));
    }
};
} // namespace tracing
