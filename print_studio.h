#pragma once
#include "desktop.h"
#include "label_type_dialog.h"

namespace printstudio {
struct Canvas:QGraphicsView {
    QGraphicsScene board;
    Proof proof;
    QSet<int> selected,locked;
    int current=0,drag=-1,mode=0;
    QPointF start;
    std::function<void(int,bool)> pick;
    std::function<void(int,int,QPointF,bool)> change;
    Canvas(){
        setScene(&board);setBackgroundBrush(QColor("#dae4ec"));
        setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        setViewportUpdateMode(FullViewportUpdate);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }
    void fit(){fitInView(sceneRect(),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *e)override{QGraphicsView::resizeEvent(e);fit();}
    double unit()const{return 1/qMax(.001,transform().m11());}
    QPointF knob(QRectF box)const{return {box.center().x(),box.top()-18*unit()};}
    void drawForeground(QPainter *p,const QRectF &)override{
        p->save();p->setPen(Qt::NoPen);
        sticker::paintSource(*p,proof.label);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(QColor("#d2206b"),0));p->drawPath(proof.label.silhouette);
        p->setPen(QPen(QColor("#007b76"),0,Qt::DashLine));p->drawPath(proof.safe);
        for(int i:selected){
            auto box=proof.boxes.value(i);if(box.isEmpty())continue;
            p->setBrush(Qt::NoBrush);p->setPen(QPen(QColor("#2864cd"),0));p->drawRect(box);
            if(i==current&&!locked.contains(i)){
                double r=4*unit();p->setBrush(Qt::white);
                p->drawLine(QPointF(box.center().x(),box.top()),knob(box));
                p->drawEllipse(knob(box),r,r);
                p->drawRect(QRectF(box.bottomRight()-QPointF(r,r),QSizeF(2*r,2*r)));
            }
        }
        p->restore();
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton)return;
        start=mapToScene(e->pos());mode=0;
        auto box=proof.boxes.value(current);
        if(!box.isEmpty()&&!locked.contains(current)){
            if(QLineF(start,knob(box)).length()<8*unit())mode=2;
            else if(QLineF(start,box.bottomRight()).length()<8*unit())mode=1;
        }
        int i=current;
        if(!mode){
            for(i=proof.boxes.size()-1;i>=0;--i)if(proof.boxes[i].contains(start))break;
            if(i<0)return;
            bool multi=e->modifiers()&Qt::ControlModifier;
            pick(i,multi);if(multi||locked.contains(i))return;
        }
        drag=i;change(i,mode,{},true);setCursor(Qt::ClosedHandCursor);
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(drag>=0)change(drag,mode,mapToScene(e->pos())-start,false);
    }
    void mouseReleaseEvent(QMouseEvent *)override{drag=-1;unsetCursor();}
};

struct Dialog:QDialog {
    QJSEngine &js;
    Canvas view;
    Design d,initial;
    QVector<Design> past,future;
    layoutjob::Table csv;
    QListWidget layers;
    QComboBox type,shape;
    QDoubleSpinBox width,height,bleed,padding,x,y,size,angle;
    QCheckBox visible{"Visible"},locked{"Locked"};
    QLineEdit value;
    QPushButton typography{"Typography..."};
    QSpinBox record;
    QPushButton undo{"Undo"},redo{"Redo"},next{"Arrange sheet..."},fields{"Field"},detach{"Clear CSV"};
    QLabel status;
    bool updating=false,pending=false,dirty=false;
    void reject()override{
        if(dirty&&QMessageBox::question(this,"Close composition","Discard unsaved label edits?",QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Discard)return;
        QDialog::reject();
    }
    QRectF originalBox;
    std::function<void(const sticker::Source&)> arrange;
    std::function<material::Art(const material::Art&)> drawShapes;
    std::function<material::Art(QImage)> traceRaster;
    int index()const{return qMax(0,layers.currentRow());}
    Layer &active(){return d.layers[index()];}
    void remember(){
        if(past.size()>=60)past.removeFirst();
        past.append(d);future.clear();dirty=true;
    }
    void history(bool forward){
        auto &from=forward?future:past;auto &to=forward?past:future;
        if(from.isEmpty())return;
        dirty=true;to.append(d);d=from.takeLast();sync(qMin(index(),d.layers.size()-1));
    }
    void render(){
        view.proof=compose(d,csv,record.value()-1);
        auto &out=view.proof.label;
        QString substitution;
        view.current=index();view.selected.clear();view.locked.clear();
        for(int i=0;i<d.layers.size();i++){
            auto &l=d.layers[i];
            if(l.locked)view.locked.insert(i);
            if(l.visible&&l.type==Text&&l.font.enabled&&substitution.isEmpty()){
                auto actual=QFontInfo(QFont(l.font.family)).family();
                if(actual.compare(l.font.family,Qt::CaseInsensitive))
                    substitution=QString("Layer %1 uses %2 in place of %3. Check fit.").arg(i+1).arg(actual,l.font.family);
            }
            auto *item=layers.item(i);
            if(item->isSelected())view.selected.insert(i);
            QString name=l.type==Artwork?"Artwork":l.value;
            name.replace('\n'," / ");
            item->setText(QString("%1    %2%3%4").arg(i+1).arg(name.left(24)).arg(l.locked?"   [locked]":"").arg(l.visible?"":"   [hidden]"));
        }
        auto rect=out.bounds.adjusted(-7,-7,7,7);
        if(view.sceneRect()!=rect){view.setSceneRect(rect);view.fit();}
        bool bitmap=!active().asset.image.isNull();
        typography.setText(active().type==Artwork?(bitmap?"Trace image...":"Edit shapes..."):"Typography...");
        typography.setEnabled(!active().locked&&(active().type==Text||
            (active().type==Artwork&&(bitmap?bool(traceRaster):(!active().asset.art.isEmpty()&&bool(drawShapes))))));
        undo.setEnabled(!past.isEmpty());redo.setEnabled(!future.isEmpty());
        next.setEnabled(out.error.isEmpty());
        status.setStyleSheet(out.error.isEmpty()&&substitution.isEmpty()?"color:#00695f;background:#dcf5ef;padding:7px;":"color:#903812;background:#ffe9d7;padding:7px;");
        if(!out.error.isEmpty())status.setText(out.error);
        else if(!substitution.isEmpty())status.setText(substitution);
        else status.setText("Ready   /   Pink trim     •     Teal safe area");
        view.viewport()->update();
    }
    void sync(int i=-1){
        updating=true;
        if(i>=0){
            layers.clear();
            for(int j=0;j<d.layers.size();j++)layers.addItem(" ");
            layers.setCurrentRow(i);
        }
        auto &l=active();
        width.setValue(d.w);height.setValue(d.h);padding.setValue(d.inset);bleed.setValue(d.bleed);shape.setCurrentIndex(d.shape);
        x.setValue(l.at.x());y.setValue(l.at.y());size.setValue(l.width);angle.setValue(l.angle);
        visible.setChecked(l.visible);locked.setChecked(l.locked);value.setText(l.value);
        type.setCurrentIndex(l.type==Artwork?-1:l.type);
        for(auto *spin:{&x,&y,&angle,&size})spin->setEnabled(!l.locked);
        for(QWidget *widget:QList<QWidget*>{&type,&value,&fields})widget->setEnabled(!l.locked&&l.type!=Artwork);
        record.setRange(1,qMax(1,csv.rows.size()));record.setSuffix(QString(" of %1").arg(qMax(1,csv.rows.size())));
        detach.setEnabled(!csv.rows.isEmpty());record.setEnabled(!csv.rows.isEmpty());
        updating=false;render();
    }
    void edit(){
        if(updating)return;
        remember();
        d.w=width.value();d.h=height.value();d.bleed=bleed.value();d.inset=padding.value();d.shape=shape.currentIndex();
        auto &l=active();
        if(!l.locked&&!locked.isChecked()){
            l.at={x.value(),y.value()};l.width=size.value();l.angle=angle.value();
            if(l.type!=Artwork){l.value=value.text();l.type=type.currentIndex();}
        }
        bool toggle=l.locked!=locked.isChecked();
        l.locked=locked.isChecked();l.visible=visible.isChecked();
        if(toggle)sync();else render();
    }
    void append(Layer l){
        if(d.layers.size()>=32)throw QString("Use up to 32 layers.");
        if(l.type==Artwork){
            if(!l.asset.error.isEmpty())throw l.asset.error;
            qint64 pixels=0;int nodes=0;
            auto count=[&](const Layer &a){
                pixels+=qint64(a.asset.image.width())*a.asset.image.height();
                for(auto &p:a.asset.art)nodes+=p.path.elementCount();
            };
            count(l);for(auto &a:d.layers)count(a);
            if(pixels>24000000||nodes>40000)throw QString("Use up to 24 megapixels and 40,000 vector points in total.");
        }
        remember();d.layers.append(l);sync(d.layers.size()-1);
    }
    void drag(int i,int mode,QPointF delta,bool begin){
        if(d.layers[i].locked)return;
        if(begin){initial=d;originalBox=view.proof.boxes[i];pending=true;return;}
        if(pending){remember();pending=false;}
        auto &l=d.layers[i];auto &base=initial.layers[i];
        if(mode==1){
            double diagonal=QLineF(originalBox.topLeft(),originalBox.bottomRight()).length();
            l.width=qBound(1.,base.width*QLineF(originalBox.topLeft(),originalBox.bottomRight()+delta).length()/diagonal,1000.);
        }else if(mode==2){
            auto centre=originalBox.center();
            auto end=view.knob(originalBox)+delta;
            l.angle=std::remainder(base.angle+std::atan2(end.x()-centre.x(),centre.y()-end.y())*180/std::acos(-1.),360.);
            auto box=compose(d,csv,record.value()-1).boxes[i];
            l.at+=centre-box.center();
        }else l.at=base.at+delta;
        l.at={qBound(-1000.,l.at.x(),1000.),qBound(-1000.,l.at.y(),1000.)};
        sync();
    }
    void alignLayers(int command){
        auto ids=view.selected.values();auto boxes=view.proof.boxes;
        for(int i:view.selected)if(d.layers[i].locked||boxes[i].isEmpty())ids.removeAll(i);
        bool spread=command>=6,horizontal=spread?command==6:command<3;
        if(ids.size()<(spread?3:2))throw QString("Ctrl-select more visible, unlocked layers.");
        auto start=[&](int i){return horizontal?boxes[i].left():boxes[i].top();};
        auto length=[&](int i){return horizontal?boxes[i].width():boxes[i].height();};
        std::sort(ids.begin(),ids.end(),[&](int a,int b){return start(a)<start(b);});
        double lo=start(ids.first()),hi=lo,total=0;
        for(int i:ids){hi=qMax(hi,start(i)+length(i));total+=length(i);}
        if(spread&&hi-lo<total-.001)throw QString("Move the outer layers apart to make room.");
        remember();
        double cursor=lo;
        for(int i:ids){
            double target=spread?cursor:lo+(hi-lo-length(i))*(command%3)/2.;
            d.layers[i].at+=horizontal?QPointF(target-start(i),0):QPointF(0,target-start(i));
            cursor+=length(i)+(hi-lo-total)/(ids.size()-1);
        }
        sync();
    }
    void editType(){
        if(active().locked||active().type!=Text)return;
        TypeEditor editor(active(),csv,record.value()-1,d.colour,this);
        if(editor.exec()!=QDialog::Accepted)return;
        remember();active()=editor.draft;sync();
    }
    void saveProject(QString path){
        auto bytes=encode(d);
        QSaveFile file(path);
        if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())throw file.errorString();
        dirty=false;
    }
    void loadProject(QString path){
        QFile file(path);if(!file.open(QIODevice::ReadOnly))throw file.errorString();
        auto incoming=decode(js,file.read(32000001));
        remember();d=incoming;csv={};sync(0);dirty=false;
    }
    void setCsv(QByteArray bytes){
        if(bytes.size()>2097152)throw QString("Choose a CSV up to 2 MB.");
        auto table=layoutjob::parseCsv(bytes);if(!table.error.isEmpty())throw table.error;
        csv=table;record.setValue(1);sync();
    }
    void run(std::function<void()> action){
        try{action();}catch(const QString &message){QMessageBox::warning(this,"Print & Cut Studio",message);}
    }
    Dialog(QJSEngine &engine,const material::Art &art,QWidget *parent):QDialog(parent),js(engine){
        setWindowTitle("Print & Cut Studio   /   Advanced Design");desktop::fitScreen(this,1160,710);
        auto *layout=new QVBoxLayout(this);auto *top=new QHBoxLayout;layout->addLayout(top);
        auto button=[this](QHBoxLayout *row,QString name,std::function<void()> action){
            auto *b=new QPushButton(name);row->addWidget(b);
            connect(b,&QPushButton::clicked,this,[this,action]{run(action);});return b;
        };
        button(top,"Open...",[this]{
            auto file=QFileDialog::getOpenFileName(this,"Open composition",{},"Omega labels (*.ovlabel)");
            if(file.isEmpty())return;
            if(dirty&&QMessageBox::question(this,"Open composition","Replace unsaved label edits?",QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
            loadProject(file);
        })->setShortcut(QKeySequence::Open);
        button(top,"Save as...",[this]{
            auto file=QFileDialog::getSaveFileName(this,"Save composition","Label.ovlabel","Omega labels (*.ovlabel)");
            if(file.isEmpty())return;
            if(!file.endsWith(".ovlabel",Qt::CaseInsensitive))file+=".ovlabel";
            saveProject(file);
        })->setShortcut(QKeySequence::Save);
        top->addWidget(&undo);top->addWidget(&redo);
        undo.setShortcut(QKeySequence::Undo);redo.setShortcut(QKeySequence::Redo);
        connect(&undo,&QPushButton::clicked,this,[this]{history(false);});
        connect(&redo,&QPushButton::clicked,this,[this]{history(true);});
        button(top,"+ Shapes...",[this]{
            if(!drawShapes)return;
            auto art=drawShapes({});if(art.isEmpty())return;
            Layer l{Artwork,"",{6,6},18};l.asset=sticker::vectors(art);append(l);
        });
        top->addStretch();
        button(top,"Import CSV...",[this]{
            QFile file(QFileDialog::getOpenFileName(this,"UTF-8 records",{},"CSV (*.csv)"));
            if(file.fileName().isEmpty())return;
            if(!file.open(QIODevice::ReadOnly))throw file.errorString();
            setCsv(file.read(2097153));
        });
        top->addWidget(&detach);top->addWidget(new QLabel("Record"));top->addWidget(&record);
        connect(&detach,&QPushButton::clicked,this,[this]{csv={};sync();});
        connect(&record,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{if(!updating)render();});
        auto *body=new QHBoxLayout;layout->addLayout(body,1);
        auto *panel=new QWidget;panel->setFixedWidth(324);
        auto *form=new QFormLayout(panel);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto *scroll=new QScrollArea;scroll->setWidget(panel);scroll->setWidgetResizable(true);
        scroll->setFixedWidth(350);body->addWidget(scroll);
        auto section=[form](QString name){
            auto *label=new QLabel(name);label->setStyleSheet("background:#193955;color:white;font-weight:bold;padding:7px;");
            form->addRow(label);
        };
        auto pair=[this,form](QString name,QDoubleSpinBox &a,QDoubleSpinBox &b,double lo,double hi,double low,double high){
            auto *row=new QHBoxLayout;
            a.setRange(lo,hi);b.setRange(low,high);
            for(auto *spin:{&a,&b}){
                spin->setSuffix(spin==&angle?"°":" mm");spin->setKeyboardTracking(false);row->addWidget(spin);
                connect(spin,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{edit();});
            }
            form->addRow(name,row);
        };
        section("01    LABEL");
        shape.addItems({"Rounded rectangle","Rectangle","Artwork contours"});form->addRow("Trim",&shape);
        pair("W / H",width,height,20,1000,20,1000);pair("Bleed / safe",bleed,padding,0,10,.5,9);
        auto *bg=new QHBoxLayout;form->addRow(bg);
        button(bg,"Background colour...",[this]{
            auto c=QColorDialog::getColor(d.colour,this);
            if(c.isValid()){remember();d.colour=c;render();}
        });
        section("02    LAYERS");
        auto *add=new QHBoxLayout;form->addRow(add);
        button(add,"+ Text",[this]{append({Text,"Text",{6,6},20});});
        button(add,"+ Code",[this]{append({QR,"Code",{6,6},20});});
        button(add,"+ Image",[this]{
            auto path=QFileDialog::getOpenFileName(this,"Image",{},"Images (*.png *.jpg *.jpeg *.bmp)");
            if(path.isEmpty())return;
            QImageReader reader(path);reader.setAutoTransform(true);auto dims=reader.size();
            if(dims.isEmpty()||qint64(dims.width())*dims.height()>24000000)throw QString("Choose a readable image up to 24 megapixels.");
            Layer l{Artwork,"",{6,6},18};l.asset=sticker::bitmap(js,reader.read(),false);append(l);
        });
        auto *tools=new QHBoxLayout;form->addRow(tools);
        button(tools,"+ Canvas",[this,art]{Layer l{Artwork,"",{6,6},18};l.asset=sticker::vectors(art);append(l);});
        button(tools,"Duplicate",[this]{auto l=active();l.at+=QPointF(3,3);l.locked=false;append(l);});
        button(tools,"Delete",[this]{
            if(active().locked||d.layers.size()==1)throw QString("Keep one layer and unlock before deleting.");
            remember();int i=index();d.layers.removeAt(i);sync(qMin(i,d.layers.size()-1));
        });
        layers.setSelectionMode(QAbstractItemView::ExtendedSelection);layers.setMinimumHeight(96);layers.setMaximumHeight(132);
        form->addRow(&layers);form->addRow(&visible,&locked);
        section("03    SELECTED LAYER");
        type.addItems({"Text","QR code","Code 128 B","EAN-13"});auto *typeRow=new QHBoxLayout;
        typeRow->addWidget(&type,1);typeRow->addWidget(&typography);form->addRow(typeRow);
        connect(&typography,&QPushButton::clicked,this,[this]{
            if(active().type!=Artwork){editType();return;}
            if(active().locked)return;
            bool bitmap=!active().asset.image.isNull();
            if((bitmap&&!traceRaster)||(!bitmap&&!drawShapes))return;
            auto art=bitmap?traceRaster(active().asset.image):drawShapes(active().asset.art);
            if(art.isEmpty())return;
            auto asset=sticker::vectors(art);
            if(!asset.error.isEmpty()){QMessageBox::warning(this,"Artwork",asset.error);return;}
            int nodes=0;
            for(int i=0;i<d.layers.size();++i){
                const auto &parts=i==index()?asset.art:d.layers[i].asset.art;
                for(auto &part:parts)nodes+=part.path.elementCount();
            }
            if(nodes>40000){QMessageBox::warning(this,"Artwork","Use up to 40,000 vector points in total.");return;}
            auto replacement=active();
            if(bitmap){
                // Preserve the source-to-label transform when the trace drops margins.
                double scale=replacement.width/replacement.asset.bounds.width();
                QTransform t;t.rotate(replacement.angle);t.scale(scale,scale);
                replacement.at+=t.mapRect(asset.bounds).topLeft()-t.mapRect(replacement.asset.bounds).topLeft();
                replacement.width=asset.bounds.width()*scale;
                if(replacement.width<1){
                    QMessageBox::warning(this,"Artwork","Enlarge the image so the traced artwork is at least 1 mm wide.");return;
                }
            }
            replacement.asset=asset;remember();active()=replacement;sync();
        });
        auto *line=new QHBoxLayout;line->addWidget(&value,1);line->addWidget(&fields);value.setMaxLength(512);form->addRow(line);
        auto *menu=new QMenu(this);fields.setMenu(menu);
        connect(menu,&QMenu::aboutToShow,this,[this,menu]{
            menu->clear();QStringList keys{"number"};keys+=csv.fields;
            for(auto key:keys)menu->addAction(QString(key).replace("&","&&"),this,[this,key]{value.insert("{"+key+"}");value.setFocus();});
        });
        pair("X / Y",x,y,-1000,1000,-1000,1000);pair("Width / °",size,angle,1,1000,-180,180);
        auto *right=new QVBoxLayout;body->addLayout(right,1);
        auto *align=new QHBoxLayout;right->addLayout(align);
        QStringList names{"Left","Centre X","Right","Top","Centre Y","Bottom","Space X","Space Y"};
        for(int i=0;i<names.size();i++)button(align,names[i],[this,i]{alignLayers(i);});
        right->addWidget(&view,1);
        auto *hint=new QLabel("Ctrl-click to select layers    /    Drag the square to resize or the circle to rotate");
        hint->setAlignment(Qt::AlignCenter);right->addWidget(hint);
        auto *bottom=new QHBoxLayout;right->addLayout(bottom);bottom->addWidget(&status,1);
        status.setWordWrap(true);status.setTextFormat(Qt::PlainText);
        button(bottom,"Close",[this]{reject();});bottom->addWidget(&next);
        next.setStyleSheet("QPushButton:enabled{background:#007973;color:white;font-weight:bold;padding:9px;}");
        connect(&next,&QPushButton::clicked,this,[this]{run([this]{if(arrange)arrange(batch(d,csv));});});
        connect(&layers,&QListWidget::itemSelectionChanged,this,[this]{if(!updating)sync();});
        connect(&layers,&QListWidget::currentRowChanged,this,[this](int i){if(!updating&&i>=0)sync();});
        for(auto *combo:{&shape,&type})connect(combo,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{edit();});
        for(auto *box:{&visible,&locked})connect(box,&QCheckBox::toggled,this,[this]{edit();});
        connect(&value,&QLineEdit::textChanged,this,[this]{edit();});
        view.pick=[this](int i,bool multi){
            layers.setCurrentRow(i,multi?QItemSelectionModel::Toggle:QItemSelectionModel::ClearAndSelect);
        };
        view.change=[this](int i,int mode,QPointF delta,bool begin){drag(i,mode,delta,begin);};
        for(auto *b:findChildren<QPushButton*>())b->setAutoDefault(false);
        sync(0);
    }
};
}
