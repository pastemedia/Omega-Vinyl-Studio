#pragma once
#include "desktop.h"
#include "mark_review.h"
namespace sticker {
struct PaperView:QGraphicsView {
    Source *source=nullptr;
    Sheet *sheet=nullptr;
    QTransform alignment;
    QPointF cutShift;
    bool showCuts=true,compare=false;
    Marks handles;
    int dragging=-1;
    std::function<void(int,QPointF)> moved;
    void mousePressEvent(QMouseEvent *e) override{
        if(e->button()==Qt::LeftButton)for(int i=0;i<handles.size();++i)
            if(QLineF(mapFromScene(handles[i]),e->pos()).length()<=12){dragging=i;return;}
        QGraphicsView::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override{
        if(dragging>=0&&dragging<handles.size()&&moved){moved(dragging,mapToScene(e->pos()));return;}
        QGraphicsView::mouseMoveEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override{
        if(dragging>=0){dragging=-1;return;}
        QGraphicsView::mouseReleaseEvent(e);
    }
    QGraphicsScene paperScene;
    PaperView(){
        setScene(&paperScene);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setBackgroundBrush(QColor("#cbd4df"));
        setViewportUpdateMode(FullViewportUpdate);
    }
    void fit(){fitInView(sceneRect().adjusted(-4,-4,4,4),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *e) override{QGraphicsView::resizeEvent(e);fit();}
    void drawForeground(QPainter *p,const QRectF &) override{
        if(!sheet||!source)return;
        p->fillRect(sceneRect(),Qt::white);
        if(!sheet->error.isEmpty())return;
        p->save();
        p->setClipRect(sceneRect());
        p->setWorldTransform(alignment,true);
        if(alignment.isAffine())printLayer(*p,*source,*sheet);
        else{
            // Qt 5 can lose odd-even holes when painting fills under perspective.
            // Composite the print first, then warp only the on-screen proof.
            const auto rect=sceneRect();
            auto size=rect.size().scaled(viewport()->size()*2,Qt::KeepAspectRatio).toSize();
            if(!size.isEmpty()){
                QImage proof(size,QImage::Format_ARGB32_Premultiplied);
                proof.fill(Qt::white);
                QPainter flat(&proof);
                flat.scale(size.width()/rect.width(),size.height()/rect.height());
                printLayer(flat,*source,*sheet);flat.end();
                p->setRenderHint(QPainter::SmoothPixmapTransform);
                p->drawImage(rect,proof);
            }
        }
        if(showCuts){
            p->setRenderHint(QPainter::Antialiasing);
            p->restore();p->save();
            p->setClipRect(sceneRect());
            p->setPen(QPen(QColor("#db2671"),0));p->setBrush(Qt::NoBrush);
            p->drawPath(alignment.map(sheet->contour).translated(cutShift));
        }
        p->restore();
        if(showCuts&&compare){
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(QPen(QColor("#1565c0"),0,Qt::DashLine));p->setBrush(Qt::NoBrush);
            p->restore();p->save();
            p->setClipRect(sceneRect());
            p->setPen(QPen(QColor("#db2671"),0));p->setBrush(Qt::NoBrush);
            p->drawPath(alignment.map(sheet->contour).translated(cutShift));
            p->restore();
        }
        p->save();p->resetTransform();
        for(int i=0;i<handles.size();++i){
            auto at=mapFromScene(handles[i]);
            QColor ink(i>=4?"#ba5800":"#006b76");
            p->setPen(QPen(ink,2));p->setBrush(Qt::NoBrush);p->drawEllipse(at,9,9);
            p->drawText(at+QPoint(i==1||i==3||i==7?-25:14,5),QString("ABCDEFGH").mid(i,1));
        }
        p->restore();
    }
};
struct Dialog:QDialog {
    QJSEngine &js;
    Source original,source;
    QImage photo;
    Sheet sheet;
    Alignment correction;
    QComboBox page,shape;
    QCheckBox fill{"Fill sheet"},holes{"Cut holes"},white{"Ignore white"},overlay{"Show pink cut lines"},manual{"Use measured marks"};
    QMap<int,Marks> readings;
    QCheckBox verified{"I verified this loaded sheet"},compare{"Blue dashed nominal outline"};
    QDoubleSpinBox arm,stroke,driftX,driftY;
    QPushButton accuracy{"Review marks and optical offset..."};
    QPainterPath correctedPath()const{
        return correction.transform.map(sheet.contour).translated(view.cutShift);
    }
    QCheckBox four{"Four corners + check cross E"};
    QCheckBox perimeter{"Add bottom and side checks F, G, H"};
    QDoubleSpinBox width,gap,offset,inset,bleed,tolerance,coords[16];
    QWidget *extra[5];
    QLabel edge[4];
    const QStringList labels{"A  Top left","B  Top right","C  Bottom left","D  Bottom right","E  Top centre","F  Bottom centre","G  Left centre","H  Right centre"};
    QPushButton pen{"Preview pen proof"};
    QSpinBox copies,batchPage;
    QPushButton machine{"Machine registration..."},plotMarks{"Pen test marks..."};
    QPushButton save{"Export print PDF"},preview{"Preview contour cut"},reset{"Reset marks"};
    QLabel status,summary;
    PaperView view;
    QTimer timer;
    std::function<void(const QPainterPath&,QSizeF)> output,proofOutput;
    bool resetting=false;

    Dialog(QJSEngine &engine,const material::Art &art,QSizeF media,QWidget *parent,const Source *label=nullptr)
        :QDialog(parent),js(engine),original(label?*label:vectors(art)),source(original){
        setWindowTitle("Print & Cut Registration Studio   /   Omega Vinyl Studio");desktop::fitScreen(this,1100,740);
        auto *grid=new QGridLayout(this);
        grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        auto *top=new QHBoxLayout;
        auto *load=new QPushButton("Open image...");
        auto *canvas=new QPushButton("Visible artwork");
        top->addWidget(load);top->addWidget(canvas);top->addStretch();top->addWidget(&overlay);
        grid->addLayout(top,0,0);grid->addWidget(&view,1,0);
        view.source=&source;view.sheet=&sheet;
        summary.setWordWrap(true);grid->addWidget(&summary,2,0);
        auto *form=new QFormLayout;
        form->setVerticalSpacing(5);
        auto *container=new QWidget;
        container->setLayout(form);
        auto *scroll=new QScrollArea;
        scroll->setWidgetResizable(true);scroll->setWidget(container);scroll->setMinimumWidth(410);

        auto section=[form](QString text){
            auto *label=new QLabel(text);
            label->setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:7px;");form->addRow(label);
        };
        section("01    STICKER SHEET");
        page.addItem("A4   210 x 297 mm",QSizeF(210,297));
        page.addItem("A3   297 x 420 mm",QSizeF(297,420));
        page.addItem("US Letter   8.5 x 11 in",QSizeF(215.9,279.4));
        if(media.width()<=3000&&media.height()<=3000)
            page.addItem(QString("Material   %1 x %2 mm").arg(media.width()).arg(media.height()),media);
        form->addRow("Paper",&page);
        shape.addItems({"Automatic outline","Rectangle"});
        form->addRow("Cut shape",&shape);
        for(auto *box:{&width,&offset,&gap,&inset}){
            box->setSuffix(" mm");box->setRange(0,3000);box->setKeyboardTracking(false);
        }
        width.setMinimum(1);width.setValue(source.error.isEmpty()?source.bounds.width():50);
        offset.setMaximum(100);offset.setValue(2);offset.setSingleStep(.25);
        gap.setValue(4);inset.setRange(6,100);inset.setValue(10);
        form->addRow("Artwork width",&width);form->addRow("Outer offset",&offset);
        form->addRow("Cut spacing",&gap);form->addRow("Mark inset",&inset);
        copies.setRange(1,500);
        auto *row=new QHBoxLayout;row->addWidget(&copies);row->addWidget(&fill);
        form->addRow("Copies",row);
        if(!label){
            bleed.setRange(0,10);bleed.setSingleStep(.25);bleed.setSuffix(" mm");
            form->addRow("Vector edge bleed",&bleed);
        }
        batchPage.setMinimum(1);
        form->addRow("Cut sheet",&batchPage);
        connect(&batchPage,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{refresh(true);});
        if(!source.records.isEmpty()){
            copies.setEnabled(false);fill.setEnabled(false);
        }
        form->addRow(&holes,&white);
        section("02    REGISTRATION MARKS");
        arm.setRange(2,4);arm.setValue(3);arm.setSingleStep(.25);arm.setSuffix(" mm");
        stroke.setRange(.2,.8);stroke.setValue(.35);stroke.setSingleStep(.05);stroke.setSuffix(" mm");
        form->addRow("Cross arm",&arm);form->addRow("Line width",&stroke);
        auto *guide=new QPushButton("Optical sight and cutter setup...");
        form->addRow(guide);
        connect(guide,&QPushButton::clicked,this,[this]{
            QMessageBox::information(this,"Manual registration",
                "1. Print at actual size on high-contrast stock. Check the crosses are complete and free of glare.\n\n"
                "2. Set zero at the sheet’s bottom left. Use manual positioning with the tool up. "
                "If the sight or laser provides XY readings, follow the cutter manual to convert them to tool coordinates. Apply the sight offset once.\n\n"
                "3. Disable onboard registration correction when using Omega’s correction. Omega does not poll sensors or generate proprietary ARMS or OPOS patterns.\n\n"
                "4. Measure each centre independently, including all independent edge crosses. Check the result with a pen before cutting.");
        });
        section("03    MANUAL REGISTRATION");
        auto *help=new QLabel("Print at 100%. Zero at bottom left. A is beside the dot. Enter centres in mm, X right and Y up.");
        help->setWordWrap(true);form->addRow(help);
        form->addRow(&four);form->addRow(&perimeter);
        perimeter.setToolTip("Choose before exporting the PDF. Measure each edge independently after printing.");
        tolerance.setRange(.05,2);tolerance.setValue(.5);tolerance.setSingleStep(.05);tolerance.setSuffix(" mm");
        form->addRow("Check tolerance",&tolerance);
        form->addRow(&accuracy);
        accuracy.setToolTip("Four-corner layouts only. Review tool readings or convert uncompensated optical readings.");
        connect(&accuracy,&QPushButton::clicked,this,[this]{
            if(timer.isActive()||!sheet.error.isEmpty()||!sheet.settings.four)return;
            verified.setChecked(false);
            MarkReview review(sheet,readings.value(sheet.pageIndex),labels,this);
            if(review.exec()!=QDialog::Accepted||!review.apply.isEnabled())return;
            manual.setChecked(true);loadMarks(review.converted);
        });
        auto *actions=new QHBoxLayout;
        actions->addWidget(&manual);actions->addWidget(&reset);form->addRow(actions);
        auto *assist=new QHBoxLayout;
        assist->addWidget(&machine);assist->addWidget(&plotMarks);form->addRow(assist);
        plotMarks.setToolTip("Preview nominal registration crosses on blank test stock with a pen.");
        view.setToolTip("Drag rings for rough placement. Enter precise machine readings before verification.");
        view.moved=[this](int i,QPointF pt){
            resetting=true;
            coords[2*i].setValue(qBound(0.,pt.x(),sheet.settings.paper.width()));
            coords[2*i+1].setValue(qBound(0.,sheet.settings.paper.height()-pt.y(),sheet.settings.paper.height()));
            resetting=false;updateAlignment();
        };
        for(int i=0;i<labels.size();i++){
            auto *pair=new QHBoxLayout;
            for(int j=0;j<2;j++){
                auto *box=&coords[2*i+j];
                box->setDecimals(3);box->setPrefix(j?"Y  ":"X  ");box->setRange(0,3000);box->setSingleStep(.1);
                pair->addWidget(box);
                connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{if(!resetting)updateAlignment();});
            }
            auto *line=new QWidget;
            if(i>=3)extra[i-3]=line;
            auto *name=new QLabel(labels[i]);name->setMinimumWidth(126);
            pair->insertWidget(0,name);pair->setContentsMargins(0,0,0,0);
            line->setLayout(pair);form->addRow(line);
        }
        section("04    PEN PROOF    /    MEASURED DRIFT");
        auto *explain=new QLabel("For a uniform shift only, enter actual minus intended position. Positive is right or up. Omega subtracts this error from the contour. Verify again with a pen.");
        explain->setWordWrap(true);form->addRow(explain);
        auto *drift=new QHBoxLayout;
        for(auto *box:{&driftX,&driftY}){
            box->setDecimals(3);box->setRange(-5,5);box->setSingleStep(.025);box->setSuffix(" mm");
            box->setPrefix(box==&driftX?"X  ":"Y  ");drift->addWidget(box);
            connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{updateAlignment(true);});
        }
        form->addRow(drift);
        scroll->setMinimumWidth(qMax(410,container->minimumSizeHint().width()+30));
        status.setWordWrap(true);
        status.setStyleSheet("background:#19334c;color:white;padding:8px;");

        auto *review=new QVBoxLayout;
        auto *checks=new QHBoxLayout;review->addLayout(checks);
        for(auto &label:edge){label.setAlignment(Qt::AlignCenter);checks->addWidget(&label,1);}
        review->addWidget(&status);grid->addLayout(review,3,0);
        grid->addWidget(scroll,0,1,4,1);
        auto *bottom=new QHBoxLayout;
        auto *close=new QPushButton("Close");bottom->addWidget(close);bottom->addStretch();
        bottom->addWidget(&compare);bottom->addWidget(&verified);bottom->addStretch();
        preview.setAutoDefault(false);
        connect(&verified,&QCheckBox::toggled,this,[this]{updateGate();});
        connect(&compare,&QCheckBox::toggled,this,[this]{updateProof();});
        pen.setAutoDefault(false);
        pen.setToolTip("Remove the blade and fit a pen. Proof contours on a test print without blade compensation.");
        bottom->addWidget(&save);bottom->addWidget(&pen);bottom->addWidget(&preview);
        preview.setStyleSheet("QPushButton{background:#087870;color:white;font-weight:bold;padding:9px;} QPushButton:disabled{background:#657786;color:white;}");
        grid->addLayout(bottom,4,0,1,2);
        overlay.setChecked(true);
        timer.setSingleShot(true);
        connect(&timer,&QTimer::timeout,this,[this]{refresh();});
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&overlay,&QCheckBox::toggled,this,[this](bool on){view.showCuts=on;updateProof();});
        connect(load,&QPushButton::clicked,this,[this]{
            QString path=QFileDialog::getOpenFileName(this,"Original sticker image",{},"Images (*.png *.jpg *.jpeg *.bmp)");
            if(path.isEmpty())return;
            QImageReader reader(path);reader.setAutoTransform(true);
            QSize size=reader.size();
            if(size.isEmpty()||qint64(size.width())*size.height()>24000000){
                QMessageBox::warning(this,"Image","Use a readable image up to 24 megapixels.");return;
            }
            auto image=reader.read();
            if(image.isNull()){QMessageBox::warning(this,"Image",reader.errorString());return;}
            photo=image;source=bitmap(js,photo,white.isChecked());width.setValue(50);refresh();
        });
        connect(canvas,&QPushButton::clicked,this,[this]{
            photo=QImage();source=original;
            if(source.error.isEmpty())width.setValue(source.bounds.width());
            refresh();
        });
        connect(&white,&QCheckBox::toggled,this,[this]{
            if(!photo.isNull()){source=bitmap(js,photo,white.isChecked());refresh();}
        });
        connect(&fill,&QCheckBox::toggled,this,[this](bool on){copies.setEnabled(!on);schedule();});
        connect(&holes,&QCheckBox::toggled,this,[this]{schedule();});
        connect(&four,&QCheckBox::toggled,this,[this](bool on){
            if(!on){QSignalBlocker guard(perimeter);perimeter.setChecked(false);}
            refresh();
        });
        connect(&perimeter,&QCheckBox::toggled,this,[this]{refresh();});
        connect(&tolerance,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{
            sheet.settings.tolerance=tolerance.value();updateAlignment();
        });
        connect(&manual,&QCheckBox::toggled,this,[this]{updateAlignment();});
        connect(&reset,&QPushButton::clicked,this,[this]{resetMarks();});
        connect(&page,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{refresh();});
        connect(&shape,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        connect(&inset,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{refresh();});
        for(auto *box:{&width,&offset,&gap,&bleed,&arm,&stroke})
            connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        connect(&copies,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{schedule();});
        connect(&save,&QPushButton::clicked,this,[this]{
            auto name=QFileDialog::getSaveFileName(this,"Print at actual size","stickers.pdf","PDF (*.pdf)");
            if(name.isEmpty())return;
            if(!name.endsWith(".pdf",Qt::CaseInsensitive))name+=".pdf";
            if(!pdf(name,source,sheet))QMessageBox::warning(this,"Export","Could not save the print PDF.");
            else QMessageBox::information(this,"Print PDF saved","Print at actual size (100%). Keep this layout unchanged while measuring each sheet separately.");
        });
        connect(&pen,&QPushButton::clicked,this,[this]{
            if(!proofOutput||!pen.isEnabled())return;
            verified.setChecked(false);
            proofOutput(correctedPath(),sheet.settings.paper);
        });
        connect(&preview,&QPushButton::clicked,this,[this]{
            if(!output||!preview.isEnabled())return;
            verified.setChecked(false);
            output(correctedPath(),sheet.settings.paper);
        });
        if(label){
            load->hide();canvas->hide();holes.hide();white.hide();
            width.setEnabled(false);shape.setEnabled(false);offset.setValue(0);offset.setEnabled(false);
            shape.setItemText(0,"Studio trim");fill.setChecked(true);
            top->insertWidget(0,new QLabel("Print & Cut Studio   /   Repeat label"));
        }
        auto *wizard=new QPushButton("Calibration wizard...");
        top->insertWidget(top->count()-1,wizard);
        connect(wizard,&QPushButton::clicked,this,[this]{
            if(timer.isActive())refresh();
            if(!sheet.error.isEmpty()){QMessageBox::warning(this,"Calibration",sheet.error);return;}
            calibrate();
        });
        refresh();
    }
    void calibrate(){
        QWizard wizard(this);
        wizard.setWindowTitle("Print calibration");
        wizard.setWizardStyle(QWizard::ModernStyle);
        auto *first=new QWizardPage;
        first->setTitle("Print and load the sheet");
        auto *instructions=new QLabel("Export the PDF and print at 100% with scaling disabled. Load the sheet squarely. Set the cutter origin at the bottom left. Measure each cross centre in millimetres, with X increasing right and Y increasing up.");
        instructions->setWordWrap(true);
        (new QVBoxLayout(first))->addWidget(instructions);wizard.addPage(first);
        auto *second=new QWizardPage;
        second->setTitle("Enter measured positions in mm");
        auto *form=new QFormLayout(second);
        QDoubleSpinBox pos[16];
        for(int i=0;i<sheet.marks.size();i++){
            auto *row=new QHBoxLayout;
            for(int j=2*i;j<2*i+2;j++){
                pos[j].setDecimals(3);pos[j].setRange(coords[j].minimum(),3000);pos[j].setSpecialValueText(coords[j].specialValueText());pos[j].setValue(coords[j].value());
                pos[j].setPrefix(j%2?"Y  ":"X  ");row->addWidget(&pos[j]);
            }
            form->addRow(labels.at(i),row);
        }
        wizard.addPage(second);
        auto *review=new QWidget;
        auto *report=new QLabel;report->setWordWrap(true);
        auto *ok=new QCheckBox("I checked the measurements against the printed sheet");
        auto *column=new QVBoxLayout(review);column->addWidget(report);column->addWidget(ok);
        struct Confirmation:QWizardPage {
            void require(QCheckBox *box){registerField("verified*",box);}
        };
        auto *last=new Confirmation;
        auto *content=new QVBoxLayout(last);content->addWidget(review);
        last->setTitle("Review cutter correction");last->require(ok);
        int end=wizard.addPage(last);
        connect(&wizard,&QWizard::currentIdChanged,&wizard,[&](int id){
            if(id!=end)return;
            Marks m=nominal(sheet);
            for(int i=0;i<sheet.marks.size();i++)m[i]={pos[i*2].value(),pos[i*2+1].value()};
            auto a=align(sheet,m);
            ok->setChecked(false);ok->setEnabled(a.error.isEmpty());
            report->setText(a.error.isEmpty()?QString("X scale %1%    Y scale %2%    Rotation %3° clockwise. Only the cutting paths will change. Print a new sheet if you change the layout.")
                .arg(a.sx*100,0,'f',2).arg(a.sy*100,0,'f',2).arg(a.angle,0,'f',2)+verification(a):a.error);
        });
        if(wizard.exec()!=QDialog::Accepted)return;
        resetting=true;
        for(int i=0;i<2*sheet.marks.size();i++)coords[i].setValue(pos[i].value());
        resetting=false;manual.setChecked(true);updateAlignment();verified.setChecked(true);
    }
    void schedule(){timer.start(150);save.setEnabled(false);verified.setChecked(false);updateGate();}
    QString verification(const Alignment &a)const{
        return four.isChecked()?QString("  %1 error %2 mm / limit %3 mm.").arg(a.checkName()).arg(a.residual,0,'f',3).arg(tolerance.value()):QString();
    }
    void refresh(bool switching=false){
        if(!switching||timer.isActive())readings.clear();
        timer.stop();
        Options o;
        o.arm=arm.value();o.stroke=stroke.value();
        o.paper=page.currentData().toSizeF();o.width=width.value();o.gap=gap.value();
        o.offset=offset.value();o.inset=inset.value();o.copies=fill.isChecked()?0:copies.value();
        o.rectangle=shape.currentIndex()==1;o.holes=holes.isChecked();
        holes.setEnabled(!o.rectangle);white.setEnabled(!photo.isNull()&&!o.rectangle);
        o.four=four.isChecked();perimeter.setEnabled(o.four);o.perimeter=o.four&&perimeter.isChecked();o.tolerance=tolerance.value();
        bleed.setEnabled(photo.isNull());o.bleed=photo.isNull()?bleed.value():0;
        tolerance.setEnabled(o.four);
        for(int i=0;i<5;++i)extra[i]->setVisible(i<2?o.four:o.perimeter);
        sheet=recordPage(source,o,batchPage.value()-1);
        {
            QSignalBlocker lock(batchPage);
            batchPage.setRange(1,sheet.pages);batchPage.setSuffix(QString(" of %1").arg(sheet.pages));
            batchPage.setEnabled(sheet.pages>1);
            save.setText(sheet.pages>1?"Export all pages PDF":"Export print PDF");
            if(!source.records.isEmpty()){QSignalBlocker lockCopies(copies);copies.setValue(sheet.copies.size());}
        }
        view.setSceneRect(QRectF(QPointF(),o.paper));
        view.fit();
        save.setEnabled(sheet.error.isEmpty());
        summary.setText(sheet.error.isEmpty()?QString("%1 stickers   /   %2 fit   /   %3 x %4 mm sheet. Pink lines are cut only.")
            .arg(sheet.copies.size()).arg(sheet.capacity).arg(o.paper.width()).arg(o.paper.height()):sheet.error);
        loadMarks(readings.value(sheet.pageIndex));
    }
    void resetMarks(){
        readings.remove(sheet.pageIndex);
        loadMarks({});
    }
    void loadMarks(const Marks &saved){
        resetting=true;
        for(int i=0;i<2*sheet.marks.size();++i){
            coords[i].setMinimum(-1);
            coords[i].setSpecialValueText(i%2?"Y  ?":"X  ?");
            coords[i].setValue(i/2>=saved.size()?-1:(i%2?saved[i/2].y():saved[i/2].x()));
        }
        resetting=false;updateAlignment();
    }
    void updateProof(){
        compare.setEnabled(view.showCuts&&manual.isChecked()&&sheet.error.isEmpty()&&correction.error.isEmpty());
        view.compare=compare.isEnabled()&&compare.isChecked();
        view.viewport()->update();
    }
    void updateGate(){
        accuracy.setEnabled(!timer.isActive()&&sheet.error.isEmpty()&&sheet.settings.four);
        const bool valid=!timer.isActive()&&sheet.error.isEmpty()&&correction.error.isEmpty();
        verified.setVisible(manual.isChecked());
        verified.setEnabled(valid&&manual.isChecked());
        bool ready=valid&&(manual.isChecked()?verified.isChecked():!four.isChecked());
        preview.setEnabled(ready);pen.setEnabled(ready);
    }
    void updateAlignment(bool keepDrift=false){
        verified.setChecked(false);
        if(!keepDrift){
            QSignalBlocker xLock(driftX),yLock(driftY);
            driftX.setValue(0);driftY.setValue(0);
        }
        auto marks=nominal(sheet);
        for(auto &box:coords)box.setEnabled(manual.isChecked());
        if(manual.isChecked())for(int i=0;i<sheet.marks.size();i++)marks[i]={coords[2*i].value(),coords[2*i+1].value()};
        view.handles.clear();
        if(manual.isChecked()&&sheet.error.isEmpty()){
            readings.insert(sheet.pageIndex,marks);
            view.handles=sheet.marks;
            for(int i=0;i<marks.size();++i)if(marks[i].x()>=0&&marks[i].y()>=0)
                view.handles[i]={marks[i].x(),sheet.settings.paper.height()-marks[i].y()};
        }
        correction=sheet.error.isEmpty()?align(sheet,marks):Alignment{};
        for(int i=0;i<4;++i){
            auto &label=edge[i];
            label.setVisible(sheet.settings.perimeter&&manual.isChecked()&&sheet.error.isEmpty());
            bool known=i<correction.errors.size();
            double mm=correction.errors.value(i);
            bool failed=known&&mm>tolerance.value()+1e-8;
            auto colour=!known?"#415b73":failed?"#993717":"#07655e";
            label.setStyleSheet(QString("background:%1;color:white;font-weight:bold;padding:5px;").arg(colour));
            label.setText(QString("%1   %2\n%3%4").arg(QChar(69+i)).arg(QStringList{"Top","Bottom","Left","Right"}[i],
                known?QString::number(mm,'f',3)+" mm":QString("—"),failed?"  Recheck":""));
        }
        bool canTrim=manual.isChecked()&&sheet.settings.four&&sheet.error.isEmpty()&&correction.error.isEmpty();
        driftX.setEnabled(canTrim);driftY.setEnabled(canTrim);
        view.cutShift=canTrim?QPointF(-driftX.value(),driftY.value()):QPointF();
        if(!view.cutShift.isNull()&&!QRectF(QPointF(),sheet.settings.paper).contains(correctedPath().boundingRect())){
            correction.error="Proof correction moves the contour outside the sheet. Check the drift values.";
            view.cutShift={};
        }
        view.alignment=correction.error.isEmpty()?correction.transform:QTransform();
        updateProof();updateGate();
        status.setStyleSheet(QString("background:%1;color:white;padding:8px;").arg(
            !correction.error.isEmpty()?"#913813":manual.isChecked()?"#07655e":"#19334c"));
        if(!sheet.error.isEmpty()){status.clear();return;}
        if(four.isChecked()&&!manual.isChecked()){status.setText("Enable Use measured marks and measure this sheet to unlock contour preview.");return;}
        if(!correction.error.isEmpty()){status.setText(correction.error);return;}
        if(!manual.isChecked()){
            status.setText("Nominal positions. No measured correction. Verify sheet size and alignment before sending.");return;
        }
        const auto &a=correction;
        const QPointF centre=QRectF(QPointF(),sheet.settings.paper).center();
        const auto shift=a.transform.map(centre)-centre;
        QString result=QString("Sheet %1 / %2    •    X %3%    Y %4%    •    Rotation %5° CW    Skew %6°\nCentre shift    X %7    Y %8 mm")
            .arg(sheet.pageIndex+1).arg(sheet.pages).arg(100*a.sx,0,'f',2).arg(100*a.sy,0,'f',2)
            .arg(a.angle,0,'f',2).arg(a.skew,0,'f',2).arg(shift.x(),0,'f',2).arg(-shift.y(),0,'f',2);
        result+=four.isChecked()?QString("\n%1 %2    %3 mm / %4 mm limit    X %5    Y %6 mm")
            .arg(perimeter.isChecked()?"Largest error at":"Check",a.checkName())
            .arg(a.residual,0,'f',3).arg(tolerance.value(),0,'f',2)
            .arg(a.checkDelta.x(),0,'f',3).arg(a.checkDelta.y(),0,'f',3)
            :"\nThree marks fitted. No independent accuracy check.";
        if(!view.cutShift.isNull())result+=QString("\nContour adjustment    X %1    Y %2 mm").arg(-driftX.value(),0,'f',3).arg(-driftY.value(),0,'f',3);
        status.setText(result);
    }
};
} // namespace sticker
