#pragma once
#include "desktop.h"
#include "trace_output.h"
#include <QtConcurrent/QtConcurrentRun>

namespace tracing {
struct Pane : QGraphicsView {
    using QGraphicsView::QGraphicsView;
    std::function<void(QPoint)> pick;
    std::function<void(int,QPointF)> zoom;
    QImage comparison;
    QPolygonF anchors;
    int split=50;
    bool showNodes=false,panning=false;
    QPoint last;
    std::function<void(QPointF)> centre;
    void drawForeground(QPainter *p,const QRectF &)override{
        p->save();
        if(showNodes&&!anchors.isEmpty()){
            QPen ring(Qt::white,5);ring.setCosmetic(true);ring.setCapStyle(Qt::RoundCap);
            p->setPen(ring);p->drawPoints(anchors);
            ring.setColor(QColor("#d21b6c"));ring.setWidth(3);p->setPen(ring);p->drawPoints(anchors);
        }
        if(!comparison.isNull()){
            auto visible=mapToScene(viewport()->rect()).boundingRect();
            double x=visible.left()+visible.width()*split/100.;
            p->save();
            p->setClipRect(QRectF(visible.left(),visible.top(),x-visible.left(),visible.height()),Qt::IntersectClip);
            p->fillRect(sceneRect(),backgroundBrush());p->drawImage(sceneRect(),comparison);
            p->restore();
            QPen line(QColor("#007973"),2);line.setCosmetic(true);p->setPen(line);
            p->drawLine(QPointF(x,visible.top()),QPointF(x,visible.bottom()));
        }
        p->restore();
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(!panning){QGraphicsView::mouseMoveEvent(e);return;}
        auto target=mapToScene(viewport()->rect().center())+mapToScene(last)-mapToScene(e->pos());
        last=e->pos();if(centre)centre(target);
    }
    void mouseReleaseEvent(QMouseEvent *e)override{
        if(panning){panning=false;viewport()->setCursor(pick?Qt::CrossCursor:Qt::OpenHandCursor);return;}
        QGraphicsView::mouseReleaseEvent(e);
    }
    void fit(){resetTransform();fitInView(sceneRect(),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *event) override{
        QGraphicsView::resizeEvent(event);fit();
    }
    void mousePressEvent(QMouseEvent *event) override{
        if(event->button()==Qt::MiddleButton||(!pick&&event->button()==Qt::LeftButton)){
            panning=true;last=event->pos();viewport()->setCursor(Qt::ClosedHandCursor);return;
        }
        if(pick&&event->button()==Qt::LeftButton){
            auto pos=mapToScene(event->pos());
            if(sceneRect().contains(pos))pick({int(std::floor(pos.x())),int(std::floor(pos.y()))});
            return;
        }
        QGraphicsView::mousePressEvent(event);
    }
    void wheelEvent(QWheelEvent *event) override{
        if(zoom)zoom(event->angleDelta().y(),mapToScene(event->position().toPoint()));
        event->accept();
    }
};

struct Dialog : QDialog {
    QImage source;
    QColor ink,sample=Qt::black;
    QGraphicsScene before,after;
    Pane original{&before},preview{&after};
    QComboBox mode,background,geometry,presets;
    QCheckBox invert{"Trace light pixels"},white{"Remove near-white"},outlines{"Cut lines"},overlay{"Overlay on source"};
    QSpinBox threshold,colours,areaLimit,smoothing,range,corner,noise;
    QDoubleSpinBox tolerance,widthMM;
    QLabel summary,minimum,help;
    QPushButton swatch;
    QDialogButtonBox actions{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    QTimer delay;
    QFutureWatcher<Result> worker;
    bool working=false,dirty=false;
    Result output;
    QString engine,settingsFile;
    #include "trace_palette.inc"
    #include "trace_controls.inc"
    Dialog(QImage image,QColor selected,QString code,QWidget *parent=nullptr,QString settings={})
      :QDialog(parent),source(image),ink(selected),engine(code),settingsFile(settings){
        if(settingsFile.isEmpty())settingsFile=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/tracing.ini";
        setWindowTitle("Image Tracing Studio   /   Omega Vinyl Studio");desktop::fitScreen(this,1200,735);
        setStyleSheet("QDialog {background:#eef3f8;} QLabel,QCheckBox {color:#224260;}"
            "QGraphicsView,QScrollArea {border:1px solid #c7d3e0;}"
            "QPushButton {border:1px solid #bbcbd7;background:white;color:#17324b;border-radius:3px;padding:5px 8px;}"
            "QPushButton:hover {background:#d8f3ef;} QPushButton:disabled {color:#8291a4;}");
        auto *layout=new QGridLayout(this);
        auto *panel=new QWidget;
        auto *form=new QFormLayout(panel);form->setVerticalSpacing(6);
        auto *scroll=new QScrollArea;scroll->setWidget(panel);scroll->setWidgetResizable(true);
        auto title=[](QString name){
            auto *label=new QLabel(name);
            label->setStyleSheet("color:white;background:#19334c;font-weight:bold;padding:7px;");return label;
        };
        sourceHeading=title("SOURCE   /   Click to sample");layout->addWidget(sourceHeading,0,0);
        vectorHeading=title("VECTOR PREVIEW");layout->addWidget(vectorHeading,0,1);
        layout->addWidget(title("TRACE SETTINGS"),0,2);
        layout->addWidget(&original,1,0);layout->addWidget(&preview,1,1);
        layout->setColumnStretch(0,1);layout->setColumnStretch(1,1);layout->setRowStretch(1,1);
        layout->addWidget(scroll,1,2,3,1);
        layout->addWidget(&separationBar,2,0,1,2);buildPalette();
        layout->addWidget(&actions,4,2);
        summary.setWordWrap(true);summary.setMinimumHeight(40);
        auto *controls=new QHBoxLayout;layout->addLayout(controls,3,0,1,2);
        auto *fit=new QPushButton("Fit both");
        controls->addWidget(fit);controlsForTrace(controls,layout,form);
        preview.viewport()->setCursor(Qt::OpenHandCursor);
        preview.setToolTip("Wheel to zoom. Drag the vector preview to pan both views.");
        connect(fit,&QPushButton::clicked,this,[this]{original.fit();preview.fit();});
        for(auto *view:{&original,&preview}){
            view->setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
            view->setBackgroundBrush(QColor("#dce4ed"));
            view->setSceneRect(0,0,source.width(),source.height());
            view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            view->setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
            view->centre=[this](QPointF point){original.centerOn(point);preview.centerOn(point);};
            view->zoom=[this](int delta,QPointF pos){
                double factor=delta>0?1.35:1/1.35;
                if(preview.transform().m11()*factor>200&&factor>1)return;
                for(auto *pane:{&original,&preview}){
                    pane->scale(factor,factor);pane->centerOn(pos);
                    auto pixels=pane->mapFromScene(pane->sceneRect()).boundingRect().size();
                    if(pixels.width()<=pane->viewport()->width()&&pixels.height()<=pane->viewport()->height())pane->fit();
                }
            };
        }
        before.addPixmap(QPixmap::fromImage(source));
        original.viewport()->setCursor(Qt::CrossCursor);
        original.pick=[this](QPoint pixel){
            if(!source.valid(pixel)||source.pixelColor(pixel).alpha()<128)return;
            sample=source.pixelColor(pixel).toRgb();sample.setAlpha(255);
            if(background.currentIndex()!=2)mode.setCurrentIndex(2);
            schedule();
        };
        automatic.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:7px;");

        auto *saved=new QHBoxLayout;
        presets.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);presets.setMinimumContentsLength(9);
        saved->addWidget(&presets,1);auto *save=new QPushButton("Save..."),*remove=new QPushButton("Delete");
        saved->addWidget(save);saved->addWidget(remove);form->addRow(saved);
        reload();
        connect(&presets,QOverload<int>::of(&QComboBox::activated),this,[this]{loadPreset();});
        connect(save,&QPushButton::clicked,this,[this]{savePreset();});
        connect(remove,&QPushButton::clicked,this,[this]{
            if(presets.currentIndex()<1)return;
            if(QMessageBox::question(this,"Delete preset","Delete "+presets.currentText()+"?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            QSettings prefs(settingsFile,QSettings::IniFormat);prefs.remove("styles/"+presets.currentText());prefs.sync();reload();
        });
        geometry.addItems({"Outline","Centreline"});
        mode.addItems({"Single colour","Separate colours","Sampled colour"});
        background.addItems({"Keep","Auto from edges","Remove sample","Auto whole image"});
        threshold.setRange(1,255);threshold.setValue(128);
        colours.setRange(2,8);colours.setValue(3);white.setChecked(true);
        range.setRange(0,442);range.setValue(35);
        areaLimit.setRange(1,10000);areaLimit.setValue(2);
        smoothing.setRange(0,4);
        corner.setRange(0,175);corner.setSuffix(" deg");corner.setSpecialValueText("Automatic");
        noise.setRange(1,10000);noise.setSuffix(" px");noise.setSpecialValueText("Off");
        tolerance.setRange(0,5);tolerance.setValue(0.6);tolerance.setSingleStep(0.1);tolerance.setSuffix(" px");
        widthMM.setRange(0.1,50000);widthMM.setValue(100);widthMM.setSuffix(" mm");
        form->addRow("Trace as",&geometry);form->addRow("Mode",&mode);
        form->addRow("Background",&background);form->addRow("Sample",&swatch);form->addRow("RGB distance",&range);
        form->addRow("Threshold",&threshold);form->addRow(&invert);
        form->addRow("Max colours",&colours);form->addRow(&white);
        form->addRow("Remove islands <",&noise);form->addRow(&minimum,&areaLimit);
        form->addRow("Protect turns ≥",&corner);form->addRow("Smoothing",&smoothing);
        form->addRow("Node tolerance",&tolerance);form->addRow("Image width",&widthMM);
        form->addRow(&curves);form->addRow(&accuracy);
        help.setWordWrap(true);help.setMaximumWidth(290);form->addRow(&help);
        scroll->setMinimumWidth(qMax(328,panel->minimumSizeHint().width()+26));
        auto *ok=actions.button(QDialogButtonBox::Ok);ok->setText("Insert vectors");
        ok->setStyleSheet("QPushButton:enabled {color:white;background:#087870;font-weight:bold;}");
        connect(&actions,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(&swatch,&QPushButton::clicked,this,[this]{
            QColor colour=QColorDialog::getColor(sample,this);
            if(colour.isValid()){sample=colour;if(background.currentIndex()!=2)mode.setCurrentIndex(2);schedule();}
        });
        delay.setSingleShot(true);
        connect(&delay,&QTimer::timeout,this,[this]{start();});
        connect(&worker,&QFutureWatcher<Result>::finished,this,[this]{
            working=false;
            if(dirty){if(!delay.isActive())start();return;}
            output=worker.result();refreshPalette();
            enableOutput(output.error.isEmpty()&&!output.layers.isEmpty());
            redraw();
        });
        for(auto *spin:{&threshold,&colours,&areaLimit,&smoothing,&range,&corner,&noise})
            connect(spin,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{schedule();});
        connect(&tolerance,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        for(auto *combo:{&mode,&geometry,&background})
            connect(combo,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this,combo]{
                if(mode.currentIndex()==2&&background.currentIndex()==2){
                    if(combo==&mode)background.setCurrentIndex(0);else mode.setCurrentIndex(1);
                }
                schedule();
            });
        for(auto *check:{&invert,&white,&curves})connect(check,&QCheckBox::toggled,this,[this]{schedule();});
        for(auto *check:{&outlines,&overlay})connect(check,&QCheckBox::toggled,this,[this]{if(!dirty&&!working)redraw();});
        schedule();
    }
    void schedule(){
        bool multi=mode.currentIndex()==1,mono=mode.currentIndex()==0,lines=geometry.currentIndex()==1;
        passView.setVisible(multi);passView.setEnabled(false);separationBar.setVisible(multi);separationBar.setEnabled(false);showAccuracy();
        threshold.setEnabled(mono);invert.setEnabled(mono);range.setEnabled(mode.currentIndex()==2||background.currentIndex()!=0);
        colours.setEnabled(multi);white.setEnabled(multi);
        swatch.setText(sample.name());swatch.setStyleSheet(QString("background:%1;color:%2;").arg(sample.name(),sample.lightness()>140?"black":"white"));
        minimum.setText(lines?"Min. stroke":"Min. area");areaLimit.setSuffix(lines?" px":" px²");
        help.setText(multi&&background.currentIndex()==1?"Choose a source and assign its vinyl. Matching assignments merge touching regions. Exclude unwanted inks.":
            background.currentIndex()==3?"Remove the dominant border colour even inside enclosed areas.":
            background.currentIndex()==2?"Click a background colour on the left to remove matching pixels everywhere.":
            lines?"For pen plots and line art. Junctions can produce several open strokes.":"Click the source to isolate a colour. Use zero smoothing and tolerance for exact pixel edges.");
        dirty=true;delay.start(160);
        enableOutput(false);
        summary.setText("Tracing...");
    }
    Settings options() const{
        Settings s;
        s.assignments=assignments;s.curves=curves.isChecked();
        s.colours=mode.currentIndex()==1?colours.value():1;
        s.isolate=mode.currentIndex()==2;s.centreline=geometry.currentIndex()==1;
        s.threshold=threshold.value();s.minimumArea=areaLimit.value();
        s.smoothing=smoothing.value();s.tolerance=tolerance.value();
        s.invert=invert.isChecked();s.ignoreWhite=white.isChecked();s.ink=ink;
        s.background=background.currentIndex();s.sample=sample;s.range=range.value();
        s.noise=noise.value();s.corner=corner.value();return s;
    }
    void start(){
        if(working)return;
        dirty=false;working=true;
        auto s=options();
        worker.setFuture(QtConcurrent::run([image=source,code=engine,s](){
            QJSEngine js;js.evaluate(code);
            return run(js,image,s);
        }));
    }
    void redraw(){
        after.clear();preview.anchors.clear();
        if(!output.error.isEmpty()){summary.setText(output.error);return;}
        if(overlay.isChecked())after.addPixmap(QPixmap::fromImage(source))->setOpacity(.48);
        for(const auto &layer:output.layers){
            if(passView.currentIndex()>0&&passView.currentData().value<QColor>()!=layer.colour)continue;
            for(int i=0;i<layer.path.elementCount();++i){
                auto e=layer.path.elementAt(i);
                if(e.isCurveTo())i+=2;
                preview.anchors<<QPointF(layer.path.elementAt(i));
            }
            if(outlines.isChecked()||overlay.isChecked())after.addPath(layer.path,QPen(QColor("#183153"),0));
            else if(output.centreline){
                QPen pen(layer.colour,1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);
                pen.setCosmetic(true);after.addPath(layer.path,pen);
            }
            else after.addPath(layer.path,QPen(Qt::NoPen),QBrush(layer.colour));
        }
        svg.setText(passView.currentIndex()>0?"Export pass...":"Export SVG...");
        QString info=QString("%1 colours    /    %2 paths (%3 open)    /    %4 to %5 nodes")
            .arg(output.layers.size()).arg(output.contours).arg(output.open).arg(output.inputNodes).arg(output.nodes);
        if(output.inputNodes>output.nodes)info+=QString(" (%1% fewer)").arg(qRound(100.*(output.inputNodes-output.nodes)/output.inputNodes));
        if(output.removed.isValid())info+=QString("    /    Removed %1 px near %2").arg(output.backgroundPixels).arg(output.removed.name());
        if((background.currentIndex()==1||background.currentIndex()==3)&&!output.removed.isValid())
            info+="    /    No opaque background detected";
        if(passView.currentIndex()>0)info+="    /    Previewing one pass. Insert keeps all assigned colours.";
        summary.setText(info);
    }
    #include "trace_presets.inc"
};
} // namespace tracing
