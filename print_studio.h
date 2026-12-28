#pragma once
#include "sticker_dialog.h"
#include "label_sheet.h"

namespace printstudio {
inline QPainterPath expanded(QPainterPath path,double distance){
    if(distance<=0)return path;
    QPainterPathStroker pen;
    pen.setJoinStyle(Qt::RoundJoin);pen.setWidth(distance*2);
    return path.united(pen.createStroke(path));
}
struct Canvas:QGraphicsView {
    QGraphicsScene board;
    sticker::Source label;
    QPainterPath safe;
    QRectF boxes[3];
    int current=1,drag=-1;
    QPointF delta;
    std::function<void(int,QPointF)> moveLayer;
    Canvas(){
        setScene(&board);setBackgroundBrush(QColor("#dae4ec"));
        setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        setViewportUpdateMode(FullViewportUpdate);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }
    void fit(){fitInView(sceneRect(),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *e)override{QGraphicsView::resizeEvent(e);fit();}
    void drawForeground(QPainter *p,const QRectF &)override{
        p->save();p->setPen(Qt::NoPen);
        sticker::paintSource(*p,label);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(QColor("#d2206b"),0));p->drawPath(label.silhouette);
        p->setPen(QPen(QColor("#007b76"),0,Qt::DashLine));p->drawPath(safe);
        p->setPen(QPen(QColor("#2864cd"),0,Qt::DotLine));
        if(!boxes[current].isEmpty())p->drawRect(boxes[current]);
        p->restore();
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton)return;
        auto at=mapToScene(e->pos());
        for(int i=2;i>=0;--i)if(boxes[i].contains(at)){
            drag=i;delta=at-boxes[i].topLeft();moveLayer(i,boxes[i].topLeft());
            setCursor(Qt::ClosedHandCursor);return;
        }
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(drag>=0)moveLayer(drag,mapToScene(e->pos())-delta);
    }
    void mouseReleaseEvent(QMouseEvent *)override{drag=-1;unsetCursor();}
};
struct Dialog:QDialog {
    Canvas view;
    sticker::Source logo;
    QComboBox layer,kind,shape;
    QDoubleSpinBox width,height,bleed,padding,x,y,size;
    QLineEdit title{"OMEGA"},data{"OVS-0001"};
    QPointF at[3]={{6,6},{6,18},{49,6}};
    double widths[3]={18,40,30};
    QColor colour{"#fff2cf"};
    QLabel status;
    QPushButton next{"Arrange sheet..."};
    std::function<void(const sticker::Source&)> arrange;
    bool updating=false;
    void select(int i){
        updating=true;view.current=i;
        x.setValue(at[i].x());y.setValue(at[i].y());size.setValue(widths[i]);
        updating=false;view.viewport()->update();
    }
    void render(){
        if(updating)return;
        auto &out=view.label;out=sticker::Source{};
        double b=bleed.value(),s=padding.value();
        QRectF trim(0,0,width.value(),height.value());
        auto inner=trim.adjusted(s,s,-s,-s);
        view.safe={};view.safe.addRect(inner);
        out.bounds=trim.adjusted(-b,-b,b,b);
        view.setSceneRect(out.bounds.adjusted(-6,-6,6,6));view.fit();
        for(auto &box:view.boxes)box={};
        QString error;
        QPainterPath envelope;
        if(!logo.bounds.isEmpty()){
            double k=widths[0]/logo.bounds.width();
            QTransform t;t.translate(at[0].x(),at[0].y());t.scale(k,k);
            t.translate(-logo.bounds.x(),-logo.bounds.y());
            out.image=logo.image;out.imageBox=view.boxes[0]=t.mapRect(logo.bounds);
            for(const auto &part:logo.art)out.art.append({t.map(part.path),part.colour});
            envelope=t.map(logo.silhouette);
        }
        if(!title.text().trimmed().isEmpty()){
            try{
                exporting::Page letters;
                labelsheet::lettering(letters,title.text(),QRectF(at[1],QSizeF(widths[1],12)),true,false);
                auto path=letters.layers.first().path;
                path.translate(at[1]-path.boundingRect().topLeft());
                out.art.append({path,QColor("#102c43")});
                view.boxes[1]=path.boundingRect();
            }catch(const QString &msg){error=msg;}
        }
        if(kind.currentIndex()){
            codes::Settings opts;
            opts.kind=kind.currentIndex()==1?codes::Text:kind.currentIndex()==2?codes::Code128:codes::Ean13;
            opts.width=widths[2];opts.height=16;opts.data=data.text();
            auto code=codes::generate(opts);
            if(!code.error.isEmpty())error=code.error;
            else{
                if(code.pitch<.2)error="Enlarge the code to at least 0.2 mm per module.";
                view.boxes[2]=QRectF(at[2],code.mm);
                QPainterPath white;white.addRect(view.boxes[2]);
                out.art.append({white,Qt::white});out.art.append({code.path.translated(at[2]),Qt::black});
            }
        }
        if(out.art.isEmpty()&&out.image.isNull()&&error.isEmpty())error="Add text, artwork or a code.";
        for(int i=0;i<3;i++){
            auto box=view.boxes[i];if(box.isEmpty())continue;
            if(i){QPainterPath frame;frame.addRect(box);envelope=envelope.united(frame);}
            if(!inner.contains(box))error="Move or resize the artwork inside the safe area.";
            for(int j=0;j<i;j++)if(view.boxes[j].intersects(box))error="Separate overlapping elements to protect the print.";
        }
        if(shape.currentIndex()==2&&!envelope.isEmpty()){
            out.silhouette=sticker::outlines(expanded(envelope,s),false);
            view.safe=envelope;
        }else if(shape.currentIndex()==1)out.silhouette.addRect(trim);
        else out.silhouette.addRoundedRect(trim,qMin(5.,s*2),qMin(5.,s*2));
        out.background.append({expanded(out.silhouette,b),colour});
        out.error=error;next.setEnabled(error.isEmpty());
        status.setStyleSheet(error.isEmpty()?"color:#00695f;background:#dcf5ef;padding:8px;":"color:#903812;background:#ffe9d7;padding:8px;");
        status.setText(error.isEmpty()?"Ready for sheet layout. Guides are hidden in the PDF.":error);
        view.viewport()->update();
    }
    Dialog(QJSEngine &js,const material::Art &art,QWidget *parent):QDialog(parent){
        setWindowTitle("Print & Cut Studio");resize(1040,660);
        auto *grid=new QGridLayout(this);grid->setColumnStretch(1,1);grid->setRowStretch(0,1);
        auto *panel=new QWidget;panel->setFixedWidth(306);
        auto *form=new QFormLayout(panel);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto *scroll=new QScrollArea;scroll->setWidget(panel);scroll->setWidgetResizable(true);
        scroll->setMinimumWidth(332);grid->addWidget(scroll,0,0,2,1);
        auto section=[form](QString name){
            auto *label=new QLabel(name);
            label->setStyleSheet("background:#193955;color:white;font-weight:bold;padding:7px;");
            form->addRow(label);
        };
        auto mm=[form](QString name,QDoubleSpinBox &box,double lo,double hi,double initial){
            box.setRange(lo,hi);box.setValue(initial);box.setSuffix(" mm");box.setKeyboardTracking(false);
            form->addRow(name,&box);
        };
        section("01    LABEL");
        shape.addItems({"Rounded rectangle","Rectangle","Artwork contours"});form->addRow("Trim",&shape);
        mm("Width",width,20,1000,82);mm("Height",height,20,1000,42);
        mm("Bleed",bleed,0,10,2);mm("Safe inset",padding,.5,9,3);
        auto *swatch=new QPushButton("Background colour...");
        form->addRow(swatch);
        connect(swatch,&QPushButton::clicked,this,[this]{
            auto chosen=QColorDialog::getColor(colour,this);
            if(chosen.isValid()){colour=chosen;render();}
        });
        section("02    CONTENT");
        auto *image=new QPushButton("Image...");
        auto *canvas=new QPushButton("Use canvas");
        auto *remove=new QPushButton("Clear");
        auto *buttons=new QHBoxLayout;buttons->addWidget(image);buttons->addWidget(canvas);buttons->addWidget(remove);
        form->addRow(buttons);
        form->addRow("Heading",&title);title.setMaxLength(200);
        kind.addItems({"No code","QR code","Code 128 B","EAN-13"});kind.setCurrentIndex(1);
        form->addRow("Symbol",&kind);form->addRow("Value",&data);data.setMaxLength(512);
        section("03    POSITION");
        layer.addItems({"Logo / image","Heading","Symbol"});layer.setCurrentIndex(1);
        form->addRow("Element",&layer);
        mm("X",x,0,1000,0);mm("Y",y,0,1000,0);mm("Max width",size,1,1000,40);
        auto *area=new QVBoxLayout;
        auto *help=new QLabel("Drag an element to position it or enter its coordinates in millimetres.");
        help->setStyleSheet("padding:8px;font-weight:bold;color:#193955;");
        area->addWidget(help);area->addWidget(&view,1);
        auto *legend=new QLabel("<b style='color:#c61e63'>Trim line</b> &nbsp; / &nbsp; <b style='color:#007b76'>Safe area</b> &nbsp; / &nbsp; <b style='color:#2864cd'>Selected element</b>");
        legend->setAlignment(Qt::AlignCenter);area->addWidget(legend);
        grid->addLayout(area,0,1);
        auto *footer=new QHBoxLayout;grid->addLayout(footer,1,1);
        auto *close=new QPushButton("Close");
        status.setWordWrap(true);status.setTextFormat(Qt::PlainText);footer->addWidget(&status,1);
        footer->addWidget(close);footer->addWidget(&next);
        next.setStyleSheet("QPushButton:enabled{background:#007973;color:white;font-weight:bold;padding:9px;}");
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&next,&QPushButton::clicked,this,[this]{if(arrange&&view.label.error.isEmpty())arrange(view.label);});
        connect(&layer,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int i){select(i);});
        view.moveLayer=[this](int i,QPointF p){
            layer.setCurrentIndex(i);
            at[i]={qBound(0.,qRound(p.x()*100)/100.,width.value()),qBound(0.,qRound(p.y()*100)/100.,height.value())};
            select(i);render();
        };
        for(auto *spin:{&width,&height,&bleed,&padding,&x,&y,&size})
            connect(spin,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{
                if(updating)return;
                int i=layer.currentIndex();at[i]={x.value(),y.value()};widths[i]=size.value();render();
            });
        for(auto *line:{&data,&title})connect(line,&QLineEdit::textChanged,this,[this]{render();});
        for(auto *combo:{&kind,&shape})connect(combo,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{render();});
        auto install=[this](const sticker::Source &asset){
            if(!asset.error.isEmpty()){QMessageBox::warning(this,"Artwork",asset.error);return;}
            if(logo.bounds.isEmpty()&&at[1]==QPointF(6,18))at[1]={6,26};
            logo=asset;layer.setCurrentIndex(0);select(0);render();
        };
        connect(canvas,&QPushButton::clicked,this,[install,art]{install(sticker::vectors(art));});
        connect(remove,&QPushButton::clicked,this,[this]{logo={};render();});
        connect(image,&QPushButton::clicked,this,[this,install,&js]{
            auto file=QFileDialog::getOpenFileName(this,"Logo or image",{},"Images (*.png *.jpg *.jpeg *.bmp)");
            if(file.isEmpty())return;
            QImageReader reader(file);reader.setAutoTransform(true);
            auto dims=reader.size();
            if(dims.isEmpty()||qint64(dims.width())*dims.height()>24000000){
                QMessageBox::warning(this,"Image","Choose a readable image up to 24 megapixels.");return;
            }
            auto photo=reader.read();
            if(photo.isNull()){QMessageBox::warning(this,"Image",reader.errorString());return;}
            install(sticker::bitmap(js,photo,false));
        });
        select(1);render();
    }
};
}
