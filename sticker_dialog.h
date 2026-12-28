#pragma once
#include "sticker.h"
namespace sticker {
struct PaperView:QGraphicsView {
    Source *source=nullptr;
    Sheet *sheet=nullptr;
    QTransform alignment;
    bool showCuts=true;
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
        printLayer(*p,*source,*sheet);
        if(showCuts){
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(QPen(QColor("#db2671"),0));p->setBrush(Qt::NoBrush);
            p->drawPath(sheet->contour);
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
    QCheckBox fill{"Fill sheet"},holes{"Cut holes"},white{"Ignore white for outline"},overlay{"Show pink cut lines"},manual{"Use measured marks"};
    QDoubleSpinBox width,gap,offset,inset,coords[6];
    QSpinBox copies,batchPage;
    QPushButton save{"Export print PDF"},preview{"Preview contour cut"},reset{"Reset marks"};
    QLabel status,summary;
    PaperView view;
    QTimer timer;
    std::function<void(const QPainterPath&,QSizeF)> output;
    bool resetting=false;

    Dialog(QJSEngine &engine,const material::Art &art,QSizeF media,QWidget *parent,const Source *label=nullptr)
        :QDialog(parent),js(engine),original(label?*label:vectors(art)),source(original){
        setWindowTitle("Print and contour cut   /   Omega Vinyl Studio");resize(1020,710);
        auto *grid=new QGridLayout(this);
        grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        auto *top=new QHBoxLayout;
        auto *load=new QPushButton("Open PNG / JPG...");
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
        scroll->setWidgetResizable(true);scroll->setWidget(container);scroll->setMinimumWidth(370);
        grid->addWidget(scroll,0,1,3,1);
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
        if(!source.records.isEmpty()){
            copies.setEnabled(false);fill.setEnabled(false);
            form->addRow("Cut sheet",&batchPage);
            save.setText("Export all pages PDF");
            connect(&batchPage,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{
                manual.setChecked(false);refresh(true);
            });
        }
        form->addRow(&holes,&white);
        section("02    MANUAL REGISTRATION");
        auto *help=new QLabel("Print at 100%. Set origin at the bottom left of the sheet. Enter cross centres in mm, X right and Y up. A is beside the dot.");
        help->setWordWrap(true);help->setMaximumWidth(310);form->addRow(help);
        form->addRow(&manual,&reset);
        QStringList labels{"A  Top left","B  Top right","C  Bottom left"};
        for(int i=0;i<3;i++){
            auto *pair=new QHBoxLayout;
            for(int j=0;j<2;j++){
                auto *box=&coords[2*i+j];
                box->setPrefix(j?"Y  ":"X  ");box->setRange(0,3000);box->setSingleStep(.1);
                pair->addWidget(box);
                connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{if(!resetting)updateAlignment();});
            }
            form->addRow(labels[i],pair);
        }
        status.setWordWrap(true);status.setMaximumWidth(310);form->addRow(&status);
        auto *bottom=new QHBoxLayout;
        auto *close=new QPushButton("Close");bottom->addWidget(close);bottom->addStretch();
        bottom->addWidget(&save);bottom->addWidget(&preview);
        preview.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:9px;");
        grid->addLayout(bottom,3,0,1,2);
        overlay.setChecked(true);
        timer.setSingleShot(true);
        connect(&timer,&QTimer::timeout,this,[this]{refresh();});
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&overlay,&QCheckBox::toggled,this,[this](bool on){view.showCuts=on;view.viewport()->update();});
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
        connect(&manual,&QCheckBox::toggled,this,[this]{updateAlignment();});
        connect(&reset,&QPushButton::clicked,this,[this]{resetMarks();});
        connect(&page,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{refresh(true);});
        connect(&shape,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        connect(&inset,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{refresh(true);});
        for(auto *box:{&width,&offset,&gap})
            connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        connect(&copies,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{schedule();});
        connect(&save,&QPushButton::clicked,this,[this]{
            auto name=QFileDialog::getSaveFileName(this,"Print at actual size","stickers.pdf","PDF (*.pdf)");
            if(name.isEmpty())return;
            if(!name.endsWith(".pdf",Qt::CaseInsensitive))name+=".pdf";
            if(!pdf(name,source,sheet))QMessageBox::warning(this,"Export","Could not save the print PDF.");
            else QMessageBox::information(this,"Print PDF saved","Print at actual size (100%). Keep this layout unchanged while measuring the three crosses.");
        });
        connect(&preview,&QPushButton::clicked,this,[this]{
            if(output&&correction.error.isEmpty()&&sheet.error.isEmpty())
                output(correction.transform.map(sheet.contour),sheet.settings.paper);
        });
        if(label){
            load->hide();canvas->hide();holes.hide();white.hide();
            width.setEnabled(false);shape.setEnabled(false);offset.setValue(0);offset.setEnabled(false);
            shape.setItemText(0,"Studio trim");fill.setChecked(true);
            top->insertWidget(0,new QLabel("Print & Cut Studio   /   Repeat label"));
        }
        auto *wizard=new QPushButton("Calibrate from printed marks...");
        top->insertWidget(top->count()-1,wizard);
        connect(wizard,&QPushButton::clicked,this,[this]{
            refresh();
            if(!sheet.error.isEmpty()){QMessageBox::warning(this,"Calibration",sheet.error);return;}
            calibrate();
        });
        refresh(true);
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
        second->setTitle("Enter the three measured positions");
        auto *form=new QFormLayout(second);
        QDoubleSpinBox pos[6];
        for(int i=0;i<3;i++){
            auto *row=new QHBoxLayout;
            for(int j=2*i;j<2*i+2;j++){
                pos[j].setRange(0,3000);pos[j].setValue(coords[j].value());
                pos[j].setPrefix(j%2?"Y  ":"X  ");row->addWidget(&pos[j]);
            }
            form->addRow(QStringList{"A   Top left (dot)","B   Top right","C   Bottom left"}.at(i),row);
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
            Marks m;
            for(int i=0;i<3;i++)m[i]={pos[i*2].value(),pos[i*2+1].value()};
            auto a=align(sheet,m);
            ok->setChecked(false);ok->setEnabled(a.error.isEmpty());
            report->setText(a.error.isEmpty()?QString("X scale %1%    Y scale %2%    Rotation %3° clockwise. Only the cutting paths will change. Print a new sheet if you change the layout.")
                .arg(a.sx*100,0,'f',2).arg(a.sy*100,0,'f',2).arg(a.angle,0,'f',2):a.error);
        });
        if(wizard.exec()!=QDialog::Accepted)return;
        resetting=true;
        for(int i=0;i<6;i++)coords[i].setValue(pos[i].value());
        resetting=false;manual.setChecked(true);updateAlignment();
    }
    void schedule(){timer.start(150);save.setEnabled(false);preview.setEnabled(false);}
    void refresh(bool resetPoints=false){
        timer.stop();
        Options o;
        o.paper=page.currentData().toSizeF();o.width=width.value();o.gap=gap.value();
        o.offset=offset.value();o.inset=inset.value();o.copies=fill.isChecked()?0:copies.value();
        o.rectangle=shape.currentIndex()==1;o.holes=holes.isChecked();
        holes.setEnabled(!o.rectangle);white.setEnabled(!photo.isNull()&&!o.rectangle);
        sheet=recordPage(source,o,batchPage.value()-1);
        if(!source.records.isEmpty()){
            QSignalBlocker lock(batchPage);
            batchPage.setRange(1,sheet.pages);batchPage.setSuffix(QString(" of %1").arg(sheet.pages));
            copies.setValue(sheet.copies.size());timer.stop();
        }
        view.setSceneRect(QRectF(QPointF(),o.paper));
        view.fit();
        save.setEnabled(sheet.error.isEmpty());
        summary.setText(sheet.error.isEmpty()?QString("%1 stickers   /   %2 fit   /   %3 x %4 mm sheet. Pink lines are cut only.")
            .arg(sheet.copies.size()).arg(sheet.capacity).arg(o.paper.width()).arg(o.paper.height()):sheet.error);
        if(resetPoints)resetMarks();else updateAlignment();
    }
    void resetMarks(){
        resetting=true;
        auto marks=nominal(sheet);
        for(int i=0;i<3;i++){coords[2*i].setValue(marks[i].x());coords[2*i+1].setValue(marks[i].y());}
        resetting=false;updateAlignment();
    }
    void updateAlignment(){
        auto marks=nominal(sheet);
        for(auto &box:coords)box.setEnabled(manual.isChecked());
        if(manual.isChecked())for(int i=0;i<3;i++)marks[i]={coords[2*i].value(),coords[2*i+1].value()};
        correction=sheet.error.isEmpty()?align(sheet,marks):Alignment{};
        view.alignment=correction.error.isEmpty()?correction.transform:QTransform();
        view.viewport()->update();
        preview.setEnabled(!timer.isActive()&&sheet.error.isEmpty()&&correction.error.isEmpty());
        if(!sheet.error.isEmpty()){status.clear();return;}
        if(!correction.error.isEmpty()){status.setText(correction.error);return;}
        status.setText(manual.isChecked()?QString("Scale X %1%   Y %2%   /   %3 degrees clockwise. Correction applies only to cutter output.")
            .arg(100*correction.sx,0,'f',2).arg(100*correction.sy,0,'f',2).arg(correction.angle,0,'f',2):
            "Nominal positions. No measured correction. Verify sheet size and alignment before sending.");
    }
};
} // namespace sticker
