#pragma once
#include <QtWidgets>
#include <cmath>

namespace halftone {
enum Shape { Circle,Square,Diamond };
struct Options {
    double width=240,pitch=3.5,minimum=.8,maximum=3,gap=.4;
    int brightness=0,contrast=0;
    bool invert=false;
    Shape shape=Circle;
};
struct Result {
    QPainterPath dots;
    QSizeF size;
    int columns=0,rows=0,count=0,skipped=0;
    double cap=0;
    QString error;
};

inline Result render(const QImage &image,const Options &s){
    Result r;
    auto fail=[&](QString message){r.dots={};r.count=0;r.error=message;return r;};
    if(image.isNull())return fail("Open a photo or paste an image to start.");
    if(!(s.width>0&&s.width<=50000&&s.pitch>=.1&&s.minimum>=.1&&s.gap>=0&&s.maximum>=s.minimum))
        return fail("Check the width, pitch and dot size range.");
    r.size=QSizeF(s.width,s.width*image.height()/image.width());
    if(r.size.height()>50000)return fail("Reduce image width to keep the height within 50,000 mm.");
    r.columns=int(std::floor(r.size.width()/s.pitch+1e-9));
    r.rows=int(std::floor(r.size.height()/s.pitch+1e-9));
    if(!r.columns||!r.rows)return fail("Decrease pitch to fit at least one row and column.");
    if(qint64(r.columns)*r.rows>50000)return fail("Over 50,000 cells. Increase pitch or reduce width.");
    // Allow for rounding both edges on the 40-unit/mm plotter grid.
    r.cap=qMin(s.maximum,s.pitch-s.gap-.025);
    if(r.cap+1e-9<s.minimum)return fail("Increase pitch or reduce the minimum dot size or gap.");
    auto samples=image.convertToFormat(QImage::Format_ARGB32_Premultiplied)
        .scaled(r.columns,r.rows,Qt::IgnoreAspectRatio,Qt::SmoothTransformation)
        .convertToFormat(QImage::Format_ARGB32);
    double gain=std::pow(2.,s.contrast/50.);
    for(int y=0;y<r.rows;++y){
        auto row=reinterpret_cast<const QRgb*>(samples.constScanLine(y));
        for(int x=0;x<r.columns;++x){
            QRgb pixel=row[x];
            double luma=(.2126*qRed(pixel)+.7152*qGreen(pixel)+.0722*qBlue(pixel))/255.;
            double light=qBound(0.,(luma-.5)*gain+.5+s.brightness/100.,1.);
            // Map density to area. Transparent pixels remain clear even when inverted.
            double density=(s.invert?light:1.-light)*qAlpha(pixel)/255.;
            double diameter=r.cap*std::sqrt(density);
            if(diameter+1e-9<s.minimum){if(density>1e-9)++r.skipped;continue;}
            if(++r.count>10000)return fail("Over 10,000 dots. Increase pitch or reduce width.");
            QPointF c(r.size.width()/2+(x-(r.columns-1)*.5)*s.pitch,
                      r.size.height()/2+(y-(r.rows-1)*.5)*s.pitch);
            double radius=diameter/2;
            if(s.shape==Circle)r.dots.addEllipse(c,radius,radius);
            else if(s.shape==Square)r.dots.addRect(c.x()-radius,c.y()-radius,diameter,diameter);
            else{
                r.dots.moveTo(c+QPointF(0,-radius));r.dots.lineTo(c+QPointF(radius,0));
                r.dots.lineTo(c+QPointF(0,radius));r.dots.lineTo(c+QPointF(-radius,0));r.dots.closeSubpath();
            }
        }
    }
    if(!r.count)return fail("No dots fit. Check image tones and minimum dot size.");
    // Bound the cost of preparing large circular layouts at the same
    // flattening resolution used by Studio::prepareArt.
    if(s.shape==Circle){
        int points=0;
        for(const auto &poly:r.dots.toSubpathPolygons(QTransform::fromScale(20,20))){
            points+=poly.size();
            if(points>500000)return fail("Over 500,000 cut points. Increase pitch or reduce width.");
        }
    }
    return r;
}

struct Preview:QGraphicsView {
    using QGraphicsView::QGraphicsView;
    void fit(){fitInView(sceneRect(),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *e)override{QGraphicsView::resizeEvent(e);fit();}
    void wheelEvent(QWheelEvent *e)override{
        auto k=e->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*k>.005&&transform().m11()*k<400)scale(k,k);
    }
};
struct Dialog:QDialog {
    QImage image;
    QColor ink;
    Result result;
    QGraphicsScene scene;
    Preview preview{&scene};
    QComboBox shape;
    QDoubleSpinBox widthMM,pitch,minimum,maximum,gap;
    QSpinBox brightness,contrast;
    QCheckBox invert{"Invert tones"},compare{"Show original"};
    QLabel original,summary,notice;
    QPushButton colour{"Vinyl colour"};
    QDialogButtonBox buttons{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    QTimer debounce;
    void setImage(QImage source){
        if(source.isNull())return;
        if(qMax(source.width(),source.height())>1800){
            auto size=source.size().scaled(1800,1800,Qt::KeepAspectRatio).expandedTo(QSize(1,1));
            source=source.scaled(size,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        }
        image=source;
        image.setDevicePixelRatio(1);
        original.setPixmap(QPixmap::fromImage(image.scaled(220,112,Qt::KeepAspectRatio,Qt::SmoothTransformation)));
        updatePreview();
    }
    void openPhoto(){
        QString file=QFileDialog::getOpenFileName(this,"Open photo",{},"Images (*.jpg *.jpeg *.png *.bmp *.tif *.tiff *.webp);;All files (*)");
        if(file.isEmpty())return;
        QImageReader reader(file);reader.setAutoTransform(true);
        auto size=reader.size();
        if(size.isValid()&&qMax(size.width(),size.height())>1800)
            reader.setScaledSize(size.scaled(1800,1800,Qt::KeepAspectRatio).expandedTo(QSize(1,1)));
        auto photo=reader.read();
        if(photo.isNull()){QMessageBox::warning(this,"Open photo",reader.errorString());return;}
        setImage(photo);
    }
    void updatePreview(){
        debounce.stop();
        Options settings{widthMM.value(),pitch.value(),minimum.value(),maximum.value(),gap.value(),
                         brightness.value(),contrast.value(),invert.isChecked(),Shape(shape.currentIndex())};
        result=halftone::render(image,settings);
        auto bounds=QRectF(QPointF(),result.size);
        bool resized=scene.items().isEmpty()||scene.sceneRect()!=bounds;
        scene.clear();
        scene.setSceneRect(bounds);
        auto *ok=buttons.button(QDialogButtonBox::Ok);
        ok->setEnabled(result.error.isEmpty());
        if(!result.error.isEmpty()){
            summary.setText("No cut paths");notice.setText(result.error);
            notice.setStyleSheet("background:#fff0dc;color:#894522;padding:7px;");
            return;
        }
        scene.addRect(bounds,QPen(Qt::NoPen),ink.lightness()>200?QColor("#243951"):Qt::white);
        if(compare.isChecked()){
            auto *photo=scene.addPixmap(QPixmap::fromImage(image));
            photo->setTransformationMode(Qt::SmoothTransformation);
            photo->setScale(result.size.width()/image.width());
        }else scene.addPath(result.dots,QPen(Qt::NoPen),ink);
        if(resized)preview.fit();
        summary.setText(QString("<b>%1 dots</b> &nbsp; / &nbsp; %2 × %3 cells<br>%4 × %5 mm")
            .arg(result.count).arg(result.columns).arg(result.rows).arg(result.size.width(),0,'f',1).arg(result.size.height(),0,'f',1));
        notice.setStyleSheet("background:#ddf4ee;color:#095f54;padding:7px;");
        notice.setText(QString("%1 mm dot limit    /    %2 undersized dots omitted    /    Wheel to zoom, drag to pan")
            .arg(result.cap,0,'f',3).arg(result.skipped));
    }
    Dialog(QWidget *parent,QColor selected):QDialog(parent),ink(selected){
        setWindowTitle("Photo Halftone Designer");resize(990,690);
        setStyleSheet("QPushButton#insert:enabled{background:#007971;color:white;border-color:#00635a;}"
                      "QPushButton:disabled{color:#8799a9;background:#e9eff3;}");
        auto *layout=new QVBoxLayout(this);
        auto *row=new QHBoxLayout;layout->addLayout(row);
        auto button=[row](QString name){
            auto *b=new QPushButton(name);b->setAutoDefault(false);row->addWidget(b);return b;
        };
        auto *open=button("Open photo...");
        auto *paste=button("Paste image");paste->setShortcut(QKeySequence::Paste);
        row->addSpacing(12);row->addWidget(new QLabel("Dot shape"));
        shape.addItems({"Circle","Square","Diamond"});row->addWidget(&shape);
        row->addStretch();row->addWidget(&compare);row->addWidget(&colour);colour.setAutoDefault(false);
        auto *fit=button("Fit");
        auto *body=new QHBoxLayout;layout->addLayout(body,1);
        preview.setBackgroundBrush(QColor("#e4ebf2"));preview.setRenderHint(QPainter::Antialiasing);
        preview.setDragMode(QGraphicsView::ScrollHandDrag);
        preview.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        body->addWidget(&preview,1);
        auto *side=new QVBoxLayout;body->addLayout(side);
        original.setFixedSize(236,118);original.setText("Source image");
        original.setAlignment(Qt::AlignCenter);original.setStyleSheet("background:#233c54;color:white;");
        side->addWidget(&original);
        summary.setMinimumHeight(2*fontMetrics().height()+24);
        summary.setStyleSheet("background:#d8f1eb;color:#075d53;padding:8px;");
        side->addWidget(&summary);
        auto section=[side](QString title){
            auto *label=new QLabel(title);label->setStyleSheet("font-weight:bold;color:#395b74;padding-top:5px;");side->addWidget(label);
        };
        section("CUT GEOMETRY");
        auto *form=new QFormLayout;side->addLayout(form);
        auto field=[form](QDoubleSpinBox &box,QString label,double low,double high,double value,double step){
            box.setRange(low,high);box.setValue(value);box.setSuffix(" mm");box.setSingleStep(step);
            box.setKeyboardTracking(false);form->addRow(label,&box);
        };
        field(widthMM,"Image width",1,50000,240,5);
        field(pitch,"Dot pitch",.1,500,3.5,.1);
        field(minimum,"Smallest dot",.1,500,.8,.1);
        field(maximum,"Largest dot",.1,500,3,.1);
        field(gap,"Minimum gap",.05,500,.4,.05);
        section("IMAGE TONES");
        auto *tones=new QFormLayout;side->addLayout(tones);
        for(auto *box:{&brightness,&contrast}){box->setRange(-100,100);box->setSuffix(" %");box->setSingleStep(5);}
        tones->addRow("Brightness",&brightness);tones->addRow("Contrast",&contrast);
        side->addWidget(&invert);side->addStretch();
        auto *footer=new QHBoxLayout;layout->addLayout(footer);
        footer->addWidget(&notice,1);footer->addWidget(&buttons);
        auto *ok=buttons.button(QDialogButtonBox::Ok);
        ok->setText("Insert dots");ok->setObjectName("insert");
        connect(&buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(open,&QPushButton::clicked,this,[this]{openPhoto();});
        connect(paste,&QPushButton::clicked,this,[this]{
            auto photo=QApplication::clipboard()->image();
            if(photo.isNull()){QMessageBox::information(this,"Paste image","Copy a bitmap image first.");return;}
            setImage(photo);
        });
        connect(fit,&QPushButton::clicked,this,[this]{preview.fit();});
        connect(&compare,&QCheckBox::toggled,this,[this]{updatePreview();});
        auto swatch=[this]{QPixmap icon(18,18);icon.fill(ink);colour.setIcon(QIcon(icon));};
        swatch();
        connect(&colour,&QPushButton::clicked,this,[this,swatch]{
            auto c=QColorDialog::getColor(ink,this);
            if(c.isValid()){ink=c;swatch();updatePreview();}
        });
        debounce.setSingleShot(true);
        connect(&debounce,&QTimer::timeout,this,[this]{updatePreview();});
        auto schedule=[this,ok]{ok->setEnabled(false);debounce.start(70);};
        for(auto *box:{&widthMM,&pitch,&minimum,&maximum,&gap})
            connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,schedule);
        for(auto *box:{&brightness,&contrast})connect(box,QOverload<int>::of(&QSpinBox::valueChanged),this,schedule);
        connect(&shape,QOverload<int>::of(&QComboBox::currentIndexChanged),this,schedule);
        connect(&invert,&QCheckBox::toggled,this,schedule);
        updatePreview();
    }
};
}
