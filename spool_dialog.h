#pragma once
#include "spool.h"

namespace spool {
struct Manager:QDialog {
    Queue &db;
    cutter::Profiles profiles;
    QTableWidget table;
    QGraphicsScene scene;
    QGraphicsView preview{&scene};
    QLabel stats,details,note;
    QComboBox filter,route;
    QPushButton first{"Move to front"},send{"Send selected..."},cancel{"Cancel job"},copy{"Queue re-cut"},closeButton{"Close"};
    std::function<void(int,Job)> dispatch;
    int selected=0;
    Manager(Queue &store,cutter::Profiles cutters,QWidget *owner):QDialog(owner),db(store),profiles(cutters){
        setWindowTitle("Cutting Manager   /   Omega Vinyl Studio");resize(1090,580);
        auto *layout=new QGridLayout(this);
        layout->setColumnStretch(0,3);layout->setColumnStretch(1,2);layout->setRowStretch(2,1);
        stats.setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:14px;");
        layout->addWidget(&stats,0,0,1,2);
        filter.addItems({"Queue and history","Ready to send","Needs inspection","Transfer history"});
        layout->addWidget(&filter,1,0);
        layout->addWidget(&route,1,1);
        table.setColumnCount(5);table.setHorizontalHeaderLabels({"ID","Job","Status","Cutter","Updated"});
        table.setEditTriggers(QAbstractItemView::NoEditTriggers);table.setSelectionBehavior(QAbstractItemView::SelectRows);
        table.setSelectionMode(QAbstractItemView::SingleSelection);table.setAlternatingRowColors(true);
        table.verticalHeader()->hide();table.horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table.horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
        table.setStyleSheet("QTableWidget{selection-background-color:#087870;selection-color:white;alternate-background-color:#edf4f7;}");
        layout->addWidget(&table,2,0);
        preview.setBackgroundBrush(QColor("#dce5ed"));preview.setRenderHint(QPainter::Antialiasing);
        preview.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);preview.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        layout->addWidget(&preview,2,1);
        for(auto *label:{&details,&note}){
            label->setTextFormat(Qt::PlainText);label->setWordWrap(true);
            label->setStyleSheet("background:#e6eef6;color:#19334c;padding:9px;");
        }
        layout->addWidget(&details,3,0);layout->addWidget(&note,3,1);
        auto *bar=new QHBoxLayout;layout->addLayout(bar,4,0,1,2);
        bar->addWidget(&first);bar->addWidget(&cancel);bar->addWidget(&copy);bar->addStretch();bar->addWidget(&closeButton);bar->addWidget(&send);
        for(auto *b:{&first,&cancel,&copy,&closeButton,&send})b->setAutoDefault(false);
        send.setStyleSheet("background:#087870;color:white;padding:9px 20px;font-weight:bold;");
        connect(&closeButton,&QPushButton::clicked,this,&QDialog::reject);
        connect(&filter,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{safe([&]{refresh();});});
        connect(&table,&QTableWidget::itemSelectionChanged,this,[this]{safe([&]{showItem();});});
        connect(&first,&QPushButton::clicked,this,[this]{safe([&]{
            db.prioritize(selected);refresh(selected);
        });});
        connect(&cancel,&QPushButton::clicked,this,[this]{safe([&]{
            db.finish(selected,Cancelled,"Cancelled before sending.");refresh();
        });});
        connect(&copy,&QPushButton::clicked,this,[this]{safe([&]{
            auto job=db.read(selected);
            auto next=db.add(job,selected);
            QSignalBlocker guard(filter);filter.setCurrentIndex(0);refresh(next);
        });});
        connect(&send,&QPushButton::clicked,this,[this]{safe([&]{
            auto job=db.read(selected);
            int index=route.currentData().toInt();
            if(index>=0)job.profile=profiles.list.at(index);
            if(dispatch)dispatch(selected,job);
            refresh(selected);
        });});
        refresh();
    }
    template<typename F> void safe(F fn){
        try{fn();}catch(const QString &error){send.setEnabled(false);QMessageBox::warning(this,"Cutting Manager",error);}
    }
    void refresh(int focus=0){
        auto totals=db.one("SELECT count(*),sum(state=0),sum(state=2),sum(state IN (3,5)),sum(CASE WHEN state=2 THEN length(plot) ELSE 0 END) FROM transfers");
        stats.setText(QString("CUTTING MANAGER       /       %1 ready        %2 sent        %3 to inspect        %4 sent        %5 total jobs")
            .arg(totals.value(1).toInt()).arg(totals.value(2).toInt()).arg(totals.value(3).toInt())
            .arg(QLocale::c().formattedDataSize(totals.value(4).toLongLong())).arg(totals.value(0).toInt()));
        QString where=QStringList{"1","state=0","state IN (3,5)","state<>0"}.at(filter.currentIndex());
        auto rows=db.query("SELECT id,title,state,profile,stamp FROM transfers WHERE "+where+
                           " ORDER BY state<>0,CASE WHEN state=0 THEN priority ELSE 0 END DESC,CASE WHEN state=0 THEN id ELSE -id END");
        QSignalBlocker guard(table);table.setRowCount(0);
        int current=0;
        while(rows.next()){
            int row=table.rowCount();table.insertRow(row);
            int state=rows.value(2).toInt();
            if(rows.value(0).toInt()==focus)current=row;
            auto profile=QJsonDocument::fromJson(rows.value(3).toByteArray()).object();
            QStringList values{rows.value(0).toString(),rows.value(1).toString(),stateName(state),
                               profile["name"].toString(),rows.value(4).toString()};
            for(int col=0;col<values.size();++col){
                auto *cell=new QTableWidgetItem(values[col]);cell->setToolTip(values[col]);
                if(col==2)cell->setForeground(QColor(state==Sent?"#087870":state==Waiting?"#1759a0":"#994422"));
                table.setItem(row,col,cell);
            }
        }
        if(table.rowCount())table.selectRow(current);
        showItem();
    }
    void showItem(){
        scene.clear();route.clear();selected=0;
        first.setEnabled(false);send.setEnabled(false);cancel.setEnabled(false);copy.setEnabled(false);route.setEnabled(false);
        details.setText("Use Add to cutter queue from a cut preview to save prepared paths here.");
        note.setText("Sent means the serial transfer finished. Check the cutter before loading another job.");
        if(table.selectedItems().isEmpty())return;
        selected=table.item(table.currentRow(),0)->text().toInt();
        auto record=db.one("SELECT state,detail,source FROM transfers WHERE id=?",{selected});
        int state=record.value(0).toInt(),source=record.value(2).toInt();
        first.setEnabled(state==Waiting&&table.currentRow()>0);cancel.setEnabled(state==Waiting);
        auto job=db.read(selected);
        auto path=job.inspect();
        scene.setSceneRect(0,0,job.width,job.height);
        scene.addRect(scene.sceneRect(),QPen(Qt::gray,0),QBrush(Qt::white));
        scene.addPath(path,QPen(QColor("#007872"),0,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        fit();QTimer::singleShot(0,this,[this]{fit();});
        details.setText(QString("%1   /   %2 × %3 mm   /   Passes %4   /   %5 bytes\n%6")
            .arg(job.title).arg(job.width).arg(job.height).arg(job.passes).arg(job.profile.wire(job.data).size()).arg(job.profile.summary()));
        if(source&&state==Waiting)note.setText(QString("Full re-cut of #%1. Inspect any partial cut and reset the origin on fresh media before sending.").arg(source));
        else if(!record.value(1).toString().isEmpty())note.setText(record.value(1).toString());
        auto label=[](const cutter::Profile &p){return p.name+"   /   "+(p.port.isEmpty()?"Choose port":p.port)+"   /   "+QString::number(p.baud);};
        route.addItem("Saved   /   "+label(job.profile),-1);
        for(int i=0;i<profiles.list.size();++i){
            const auto &p=profiles.list[i];
            if(p.options()==job.profile.options()&&p.json()!=job.profile.json())route.addItem(label(p),i);
        }
        route.setEnabled(state==Waiting);send.setEnabled(state==Waiting);copy.setEnabled(state!=Waiting&&state!=Sending);
    }
    void fit(){
        if(scene.items().isEmpty())return;
        auto rect=scene.sceneRect();
        double pad=qMax(rect.width(),rect.height())*.04;
        preview.fitInView(rect.adjusted(-pad,-pad,pad,pad),Qt::KeepAspectRatio);
    }
    void resizeEvent(QResizeEvent *event) override{QDialog::resizeEvent(event);fit();}
};
}
