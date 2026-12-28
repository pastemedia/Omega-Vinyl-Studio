#pragma once
#include "symbols.h"
namespace symbols {
inline QPixmap thumbnail(const Art &art,QSize size){
    QPixmap pix(size);pix.fill(Qt::transparent);
    QPainter p(&pix);p.setRenderHint(QPainter::Antialiasing);
    auto box=boundsOf(art);
    double scale=qMin((size.width()-10)/qMax(.001,box.width()),(size.height()-10)/qMax(.001,box.height()));
    p.translate(size.width()/2.,size.height()/2.);p.scale(scale,scale);p.translate(-box.center());
    for(const auto &part:art){
        p.setPen(part.stroke||part.colour.lightness()>220?QPen(part.stroke?part.colour:QColor("#617890"),0):QPen(Qt::NoPen));
        p.setBrush(part.stroke?QBrush(Qt::NoBrush):QBrush(part.colour));p.drawPath(part.path);
    }
    return pix;
}
struct Tiles:QListWidget {
    std::function<QPixmap()> picture;
    QPointer<QMimeData> payload;
    QMimeData *makePayload(){
        auto *mime=new QMimeData;
        mime->setData("application/x-omega-symbol",currentItem()->data(Qt::UserRole).toString().toUtf8());
        payload=mime;
        return mime;
    }
    void startDrag(Qt::DropActions) override{
        if(!currentItem())return;
        QDrag drag(this);drag.setMimeData(makePayload());auto pix=picture();drag.setPixmap(pix);drag.setHotSpot(pix.rect().center());
        drag.exec(Qt::CopyAction);
    }
};
struct Library:QDialog {
    QSettings store;
    QVector<Entry> entries=catalogue();
    QStringList favourites;
    QString lastId;
    int starPoints=5,polygonSides=6;
    double builtInSpan=60;
    QLineEdit search;
    QComboBox category;
    Tiles tiles;
    QLabel count,preview,title,detail;
    QSpinBox sides,depth;
    QDoubleSpinBox span,angle;
    QPushButton star{"Favourite"},save{"Save selection..."},remove{"Delete"},insert{"Insert"};
    std::function<Art()> selection;
    std::function<QColor()> ink;
    std::function<void(Art,QString)> place;
    explicit Library(QString file,QWidget *parent):QDialog(parent,Qt::Tool),store(file,QSettings::IniFormat){
        setWindowTitle("Shape and symbol library");resize(720,668);
        setStyleSheet("QDialog{background:#eef3f7;} QLabel{color:#173854;} QPushButton{background:white;border:1px solid #bdcdd9;border-radius:3px;padding:6px;} QPushButton:hover{background:#d6f3ef;} QPushButton:disabled{color:#879dad;} QListWidget{border:1px solid #cedbe4;background:white;} QListWidget::item:selected{background:#d3efed;color:#104d55;border:1px solid #118680;}");
        auto *layout=new QGridLayout(this);layout->setRowStretch(2,1);layout->setColumnStretch(0,1);
        auto *heading=new QLabel("  OMEGA     /     SHAPES AND SYMBOLS");
        heading->setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:10px;");
        layout->addWidget(heading,0,0,1,2);
        category.addItems({"All categories","Favourites","My artwork"});
        for(auto &e:entries)if(category.findText(e.category)<0)category.addItem(e.category);
        search.setPlaceholderText("Search shapes or categories");search.setClearButtonEnabled(true);
        layout->addWidget(&search,1,0);layout->addWidget(&category,1,1);
        tiles.setViewMode(QListView::IconMode);tiles.setMovement(QListView::Static);
        tiles.setResizeMode(QListView::Adjust);tiles.setGridSize({108,97});tiles.setIconSize({80,62});
        tiles.setDragEnabled(true);tiles.setDragDropMode(QAbstractItemView::DragOnly);
        tiles.setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        tiles.setMinimumSize(245,270);layout->addWidget(&tiles,2,0);
        auto *form=new QFormLayout;layout->addLayout(form,2,1);
        preview.setFixedSize(202,148);preview.setStyleSheet("background:white;border:1px solid #c5d4dc;");
        preview.setAlignment(Qt::AlignCenter);form->addRow(&preview);
        title.setTextFormat(Qt::PlainText);title.setStyleSheet("font-weight:bold;color:#076d70;");title.setFixedWidth(202);
        form->addRow(&title);
        span.setRange(.1,50000);span.setValue(60);span.setSuffix(" mm");
        angle.setRange(-360,360);angle.setSuffix(" deg");angle.setSingleStep(15);
        sides.setRange(3,64);depth.setRange(5,95);depth.setSuffix(" %");depth.setValue(45);
        form->addRow("Long side",&span);form->addRow("Rotate",&angle);
        form->addRow("Points / sides",&sides);form->addRow("Inner radius",&depth);
        detail.setFixedWidth(202);detail.setWordWrap(true);form->addRow(&detail);
        form->addRow(&star,&remove);
        auto *bottom=new QHBoxLayout;layout->addLayout(bottom,3,0,1,2);
        bottom->addWidget(&count);bottom->addStretch();bottom->addWidget(&save);bottom->addWidget(&insert);
        insert.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:7px 18px;");
        for(auto *b:{&save,&remove,&insert,&star})b->setAutoDefault(false);
        favourites=store.value("favourites").toStringList();
        load();
        connect(&search,&QLineEdit::textChanged,this,[this]{filter();});
        connect(&category,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{filter();});
        connect(&tiles,&QListWidget::currentItemChanged,this,[this]{choose();});
        for(auto *s:{&span,&angle})connect(s,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{draw();});
        for(auto *s:{&sides,&depth})connect(s,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{draw();});
        connect(&star,&QPushButton::clicked,this,[this]{
            auto id=current()->id;
            if(!favourites.removeAll(id))favourites<<id;
            store.setValue("favourites",favourites);sync();filter(id);
        });
        connect(&save,&QPushButton::clicked,this,[this]{
            auto art=selection();
            if(art.isEmpty()){QMessageBox::information(this,"My artwork","Select visible artwork on the canvas first.");return;}
            bool ok=false;
            auto name=QInputDialog::getText(this,"Save selection","Name",QLineEdit::Normal,{},&ok).trimmed();
            if(ok&&!saveArt(name,art))QMessageBox::warning(this,"My artwork","Use 1–60 characters and up to 500 paths or 100,000 nodes.");
        });
        connect(&remove,&QPushButton::clicked,this,[this]{
            if(QMessageBox::question(this,"My artwork","Delete this saved copy from the library?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)erase();
        });
        connect(&insert,&QPushButton::clicked,this,[this]{if(current())place(prepared(),current()->name);});
        connect(&tiles,&QListWidget::itemDoubleClicked,this,[this]{insert.click();});
        tiles.picture=[this]{return thumbnail(prepared(),{100,90});};
        filter();
    }
    const Entry *current() const{
        auto *row=tiles.currentItem();if(!row)return nullptr;
        return &entries.at(row->data(Qt::UserRole+1).toInt());
    }
    Art prepared() const{
        if(!current())return {};
        return prepare(*current(),sides.value(),depth.value()/100.,span.value(),angle.value(),ink?ink():QColor("#106f73"));
    }
    void filter(QString focus={}){
        if(focus.isEmpty()&&current())focus=current()->id;
        QSignalBlocker guard(tiles);tiles.clear();int active=0;
        for(int i=0;i<entries.size();++i){
            auto &e=entries[i];bool marked=favourites.contains(e.id);
            int cat=category.currentIndex();
            if((cat==1&&!marked)||(cat>=2&&category.currentText()!=e.category))continue;
            if(!(e.name+" "+e.category).contains(search.text().trimmed(),Qt::CaseInsensitive))continue;
            if(e.id==focus)active=tiles.count();
            auto *row=new QListWidgetItem(QIcon(thumbnail(e.art,{80,62})),(marked?QString(QChar(0x2605))+" ":"")+e.name,&tiles);
            row->setData(Qt::UserRole,e.id);row->setData(Qt::UserRole+1,i);row->setToolTip(e.name+" / "+e.category);
        }
        if(tiles.count())tiles.setCurrentRow(active);
        count.setText(tiles.count()?QString("%1 items   /   Drag onto the canvas").arg(tiles.count()):"No matches");
        choose();
    }
    void choose(){
        auto e=current();bool saved=e&&e->personal();
        remove.setEnabled(saved);insert.setEnabled(e);star.setEnabled(e);
        star.setText(e&&favourites.contains(e->id)?"Unfavourite":"Favourite");
        sides.setEnabled(e&&(e->id=="star"||e->id=="polygon"));depth.setEnabled(e&&e->id=="star");
        if(e&&e->id!=lastId){
            if(lastId=="star")starPoints=sides.value();
            if(lastId=="polygon")polygonSides=sides.value();
            if(!lastId.startsWith("user-"))builtInSpan=span.value();
            QSignalBlocker pauseSides(sides),pauseSpan(span);
            sides.setValue(e->id=="polygon"?polygonSides:starPoints);
            if(saved){auto r=boundsOf(e->art);span.setValue(qMax(r.width(),r.height()));}
            else span.setValue(builtInSpan);
            lastId=e->id;
        }
        draw();
    }
    void draw(){
        auto e=current();
        if(!e){preview.clear();title.clear();detail.clear();return;}
        auto art=prepared();preview.setPixmap(thumbnail(art,{190,138}));
        title.setText(title.fontMetrics().elidedText(e->name,Qt::ElideRight,198));
        auto box=boundsOf(art);
        detail.setText(QString("%1 × %2 mm").arg(box.width(),0,'f',2).arg(box.height(),0,'f',2)+
            (e->category=="Signs and safety"?"\nGeneral artwork only. No safety certification.":""));
    }
    bool sync(){
        store.sync();if(store.status()==QSettings::NoError)return true;
        QMessageBox::warning(this,"Symbol library","Could not write the library file.");return false;
    }
    static bool valid(const Art &art){
        if(art.isEmpty()||art.size()>500)return false;
        int nodes=0;
        for(auto &part:art){
            if(part.path.isEmpty()||!part.colour.isValid()||(nodes+=part.path.elementCount())>100000)return false;
            for(int i=0;i<part.path.elementCount();++i){
                auto p=part.path.elementAt(i);
                if(!(qAbs(p.x)<=1e7&&qAbs(p.y)<=1e7))return false;
            }
        }
        auto r=boundsOf(art);return qMax(r.width(),r.height())>0&&qMax(r.width(),r.height())<=50000;
    }
    void load(){
        for(auto id:store.childGroups())if(id.startsWith("user-")){
            auto data=store.value(id+"/vector").toByteArray();
            if(data.isEmpty()||data.size()>4000000)continue;
            QDataStream stream(data);stream.setVersion(QDataStream::Qt_5_13);
            Entry e{id,{},"My artwork",{}};int n=0;stream>>e.name>>n;
            if(n<1||n>500||e.name.isEmpty()||e.name.size()>60)continue;
            e.art.resize(n);for(auto &part:e.art)stream>>part.path>>part.colour>>part.stroke;
            if(stream.status()==QDataStream::Ok&&valid(e.art))entries<<e;
        }
    }
    bool saveArt(QString name,Art art){
        name=name.trimmed();
        if(name.isEmpty()||name.size()>60||!valid(art))return false;
        auto id="user-"+QUuid::createUuid().toString(QUuid::WithoutBraces);
        QByteArray data;QDataStream stream(&data,QIODevice::WriteOnly);stream.setVersion(QDataStream::Qt_5_13);
        stream<<name<<int(art.size());for(auto &p:art)stream<<p.path<<p.colour<<p.stroke;
        store.setValue(id+"/vector",data);if(!sync())return false;
        entries.append(Entry{id,name,"My artwork",art});
        search.clear();category.setCurrentIndex(2);filter(id);return true;
    }
    void erase(){
        if(!current()||!current()->personal())return;
        QString id=current()->id;store.remove(id);favourites.removeAll(id);store.setValue("favourites",favourites);
        if(sync()){
            int index=tiles.currentItem()->data(Qt::UserRole+1).toInt();
            {QSignalBlocker guard(tiles);tiles.clear();}
            entries.removeAt(index);filter();
        }
    }
};
}
