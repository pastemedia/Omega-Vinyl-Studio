#pragma once
#include <QtWidgets>
#include "local_sql.h"

namespace projects {
enum Kind { Project, Template, Artwork };
struct Library:localdb::Connection {
    explicit Library(QString file){
        connectFile(file);
        query("CREATE TABLE IF NOT EXISTS designs(id INTEGER PRIMARY KEY AUTOINCREMENT,kind INTEGER,"
              "title TEXT,customer TEXT,path TEXT,stamp TEXT,png BLOB,content BLOB NOT NULL)");
        query("CREATE INDEX IF NOT EXISTS byFile ON designs(kind,path,id)");
    }
    void put(Kind kind,QString title,QString customer,QString path,QByteArray png,const QByteArray &content){
        if(content.isEmpty()||content.size()>64000000)throw QString("Use a project up to 64 MB.");
        atomic([&]{
            if(kind==Project){
                auto last=query("SELECT id,content FROM designs WHERE kind=0 AND path=? ORDER BY id DESC LIMIT 1",{path});
                if(last.next()&&last.value(1).toByteArray()==content){
                    if(!png.isEmpty())query("UPDATE designs SET png=? WHERE id=? AND png IS NULL",{png,last.value(0)});
                    return;
                }
            }
            query("INSERT INTO designs(kind,title,customer,path,stamp,png,content) VALUES(?,?,?,?,?,?,?)",
                  {int(kind),title,customer,path,QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs),png,content});
            if(kind==Project)query("DELETE FROM designs WHERE kind=0 AND path=? AND id NOT IN "
                "(SELECT id FROM designs WHERE kind=0 AND path=? ORDER BY id DESC LIMIT 10)",{path,path});
        });
    }
    void version(QString file,QByteArray png,const QByteArray &content){
        QFileInfo info(file);
        QString path=info.absoluteFilePath();
#ifdef Q_OS_WIN
        path=path.toCaseFolded();
#endif
        put(Project,info.fileName(),{},path,png,content);
    }
    QByteArray get(qint64 id){
        return one("SELECT content FROM designs WHERE id=?",{id}).value(0).toByteArray();
    }
};
struct Browser:QDialog {
    Library &db;
    QTabBar categories;
    QLineEdit search;
    QListWidget gallery,versions;
    QLabel title,detail;
    QPushButton open{"Open copy"},remove{"Remove"},addTemplate{"Save template…"},addArt{"Add customer artwork…"};
    std::function<void(Kind)> capture;
    qint64 selected=0;
    QString chosenTitle;
    Browser(Library &library,QWidget *parent):QDialog(parent),db(library){
        setWindowTitle("Project library   /   Omega Vinyl Studio");
        resize(960,565);
        auto *grid=new QGridLayout(this);
        grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        categories.addTab("Projects");categories.addTab("Templates");categories.addTab("Customer artwork");
        grid->addWidget(&categories,0,0);
        search.setPlaceholderText("Search title, customer or path");search.setClearButtonEnabled(true);
        grid->addWidget(&search,0,1);
        gallery.setViewMode(QListView::IconMode);gallery.setMovement(QListView::Static);
        gallery.setResizeMode(QListView::Adjust);gallery.setIconSize({176,108});
        gallery.setGridSize({202,166});gallery.setWordWrap(true);gallery.setUniformItemSizes(true);
        gallery.setStyleSheet("QListWidget{background:#dce5ed;border:0;padding:6px;}"
            "QListWidget::item{background:white;color:#19334c;border:1px solid #c3d2df;margin:5px;padding:5px;}"
            "QListWidget::item:selected{background:#d6f6f2;border:2px solid #087870;}");
        grid->addWidget(&gallery,1,0);
        auto *side=new QVBoxLayout;
        grid->addLayout(side,1,1);search.setFixedWidth(275);
        title.setStyleSheet("background:#19334c;color:white;padding:10px;font-weight:bold;");
        for(auto *label:{&title,&detail}){
            label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setFixedWidth(275);side->addWidget(label);
        }
        side->addWidget(&versions,1);
        auto *hint=new QLabel("Open a copy in a new tab. The original stays unchanged.");
        hint->setWordWrap(true);hint->setFixedWidth(275);side->addWidget(hint);
        auto *bar=new QHBoxLayout;
        grid->addLayout(bar,2,0,1,2);
        bar->addWidget(&addTemplate);bar->addWidget(&addArt);bar->addStretch();
        auto *close=new QPushButton("Close");
        bar->addWidget(&remove);bar->addWidget(close);bar->addWidget(&open);
        open.setStyleSheet("background:#087870;color:white;padding:9px;");
        for(auto *b:{close,&remove,&addArt,&addTemplate})b->setAutoDefault(false);
        open.setDefault(true);
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&categories,&QTabBar::currentChanged,this,[this]{search.clear();refresh();});
        connect(&search,&QLineEdit::textChanged,this,[this]{refresh();});
        connect(&gallery,&QListWidget::currentRowChanged,this,[this]{details();});
        connect(&versions,&QListWidget::currentRowChanged,this,[this]{choose();});
        connect(&open,&QPushButton::clicked,this,[this]{if(selected)accept();});
        for(auto *list:{&gallery,&versions})connect(list,&QListWidget::itemDoubleClicked,this,[this]{if(selected)accept();});
        for(auto *button:{&addArt,&addTemplate})connect(button,&QPushButton::clicked,this,[this,button]{
            if(capture)capture(button==&addArt?Artwork:Template);
        });
        connect(&remove,&QPushButton::clicked,this,[this]{
            if(!selected||QMessageBox::question(this,"Remove library copy","Permanently remove the selected library copy?",
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            try{db.query("DELETE FROM designs WHERE id=?",{selected});refresh();}
            catch(const QString &error){QMessageBox::warning(this,"Library",error);}
        });
        refresh();
    }
    QIcon icon(QByteArray png){
        QPixmap p;
        if(!p.loadFromData(png))return style()->standardIcon(QStyle::SP_FileIcon);
        return QIcon(p);
    }
    void refresh(){
        QSignalBlocker block(gallery);gallery.clear();
        int kind=categories.currentIndex();
        try{
            auto q=db.query("SELECT id,title,customer,path,png FROM designs WHERE kind=? AND "
                "(kind<>0 OR id IN (SELECT MAX(id) FROM designs WHERE kind=0 GROUP BY path)) ORDER BY id DESC",{kind});
            while(q.next()){
                QString name=q.value(1).toString(),customer=q.value(2).toString(),path=q.value(3).toString();
                QString label=customer.isEmpty()?name:customer+" · "+name;
                if(!(label+" "+path).contains(search.text().trimmed(),Qt::CaseInsensitive))continue;
                auto *row=new QListWidgetItem(icon(q.value(4).toByteArray()),label,&gallery);
                row->setData(Qt::UserRole,q.value(0));row->setData(Qt::UserRole+1,path);
                row->setToolTip(path.isEmpty()?label:path);
            }
        }catch(const QString &error){QMessageBox::warning(this,"Library",error);}
        gallery.setCurrentRow(0);details();
    }
    void details(){
        QSignalBlocker block(versions);versions.clear();
        auto *row=gallery.currentItem();
        title.setText(row?row->text():"No matching designs");
        detail.setText(row?row->toolTip():"Try another search or save a design.");
        if(row&&categories.currentIndex()!=Project)detail.setText("Saved copy");
        bool project=categories.currentIndex()==Project;
        remove.setText(project?"Remove version":"Remove copy");
        open.setText(project?"Restore copy":"Open copy");
        if(project&&row)detail.setText(row->toolTip()+"\n\nVersion history");
        if(row)try{
            auto q=project?db.query("SELECT id,stamp,png FROM designs WHERE kind=0 AND path=? ORDER BY id DESC",{row->data(Qt::UserRole+1)}):
                db.query("SELECT id,stamp,png FROM designs WHERE id=?",{row->data(Qt::UserRole)});
            versions.setIconSize({65,40});
            while(q.next()){
                auto date=QDateTime::fromString(q.value(1).toString(),Qt::ISODateWithMs).toLocalTime();
                auto *item=new QListWidgetItem(icon(q.value(2).toByteArray()),date.toString("dd MMM yyyy   HH:mm:ss"),&versions);
                item->setData(Qt::UserRole,q.value(0));
            }
        }catch(const QString &error){QMessageBox::warning(this,"Library",error);}
        versions.setCurrentRow(0);choose();
    }
    void choose(){
        auto *v=versions.currentItem();
        selected=v?v->data(Qt::UserRole).toLongLong():0;
        chosenTitle=gallery.currentItem()?gallery.currentItem()->text():QString();
        open.setEnabled(selected);remove.setEnabled(selected);
    }
};
}
