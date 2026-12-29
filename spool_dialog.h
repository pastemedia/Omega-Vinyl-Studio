#pragma once
#include "spool_report.h"

namespace spool {
struct Manager:QDialog {
    Queue &db;
    cutter::Profiles profiles;
    QTableWidget table;
    QGraphicsScene scene;
    QGraphicsView preview{&scene};
    QLabel stats,details,note;
    QComboBox filter,route,machine;
    QTimer releaseTimer;
    qint64 nextDue=0;
    QPushButton schedule{"Assign / schedule..."},measure{"Record usage..."},report{"Daily report..."};
    #include "spool_tools.inc"
    void showAll(int id){
        QSignalBlocker a(filter),b(machine);filter.setCurrentIndex(0);machine.setCurrentIndex(0);refresh(id);
    }
    QPushButton first{"Move to front"},send{"Send selected..."},cancel{"Cancel job"},copy{"Queue re-cut"},closeButton{"Close"};
    std::function<void(int,Job)> dispatch;
    QSpinBox copies;
    QPushButton repeat{"Repeat last sent"};
    int selected=0;
    Manager(Queue &store,cutter::Profiles cutters,QWidget *owner):QDialog(owner),db(store),profiles(cutters){
        setWindowTitle("Cutting Manager   /   Omega Vinyl Studio");resize(1160,620);
        auto *layout=new QGridLayout(this);
        layout->setColumnStretch(0,3);layout->setColumnStretch(1,2);layout->setRowStretch(2,1);
        stats.setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:14px;");
        layout->addWidget(&stats,0,0,1,2);
        filter.addItems({"Queue and history","Ready to send","Needs inspection","Transfer history","Scheduled"});
        auto *selectors=new QHBoxLayout;
        machine.addItem("All cutters",QString());
        for(const auto &p:profiles.list)if(machine.findData(p.name)<0)machine.addItem(p.name,p.name);
        selectors->addWidget(&machine,1);selectors->addWidget(&filter,1);selectors->addWidget(&report);
        layout->addLayout(selectors,1,0);
        connect(&machine,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{safe([&]{refresh();});});
        connect(&schedule,&QPushButton::clicked,this,[this]{safe([&]{scheduleJob();});});
        connect(&measure,&QPushButton::clicked,this,[this]{safe([&]{usage();});});
        connect(&report,&QPushButton::clicked,this,[this]{safe([&]{daily();});});
        connect(&releaseTimer,&QTimer::timeout,this,[this]{
            if(nextDue&&Queue::clockNow()>=nextDue&&QApplication::activeModalWidget()==this&&!route.view()->isVisible())
                safe([&]{
                    auto savedRoute=route.currentData();
                    int focus=selected;refresh(focus);
                    if(selected==focus&&route.findData(savedRoute)>=0)route.setCurrentIndex(route.findData(savedRoute));
                });
        });
        releaseTimer.start(1000);
        layout->addWidget(&route,1,1);
        table.setColumnCount(5);table.setHorizontalHeaderLabels({"ID","Job","Status","Cutter","Updated / due"});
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
        auto *runs=new QHBoxLayout;layout->addLayout(runs,4,0,1,2);
        copies.setRange(1,50);copies.setPrefix("Copies   ");copies.setToolTip("Each copy becomes a separate ready job. Confirm each load and origin.");
        repeat.setAutoDefault(false);
        runs->addWidget(&copies);runs->addWidget(&copy);runs->addWidget(&repeat);
        runs->addWidget(new QLabel("Full cuts only. Reset the origin on fresh material for each job."));runs->addStretch();
        auto *bar=new QHBoxLayout;layout->addLayout(bar,5,0,1,2);
        bar->addWidget(&schedule);bar->addWidget(&measure);bar->addWidget(&first);bar->addWidget(&cancel);bar->addStretch();bar->addWidget(&closeButton);bar->addWidget(&send);
        for(auto *b:{&first,&cancel,&copy,&closeButton,&send,&schedule,&measure,&report})b->setAutoDefault(false);
        send.setStyleSheet("QPushButton{background:#087870;color:white;padding:9px 20px;font-weight:bold;}"
                           "QPushButton:disabled{background:#d5dfe7;color:#54677a;}");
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
            auto next=db.repeatCopies(selected,copies.value());
            copies.setValue(1);showAll(next);
        });});
        connect(&repeat,&QPushButton::clicked,this,[this]{safe([&]{
            auto next=db.repeatLast(copies.value());
            copies.setValue(1);showAll(next);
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
        auto now=Queue::clockNow();
        auto rows=db.query("SELECT id,title,state,profile,stamp,coalesce(due,0),coalesce(outcome,0),coalesce(started,0),priority "
                           "FROM transfers LEFT JOIN work ON job=id ORDER BY state<>0,CASE WHEN state=0 AND due>? THEN due ELSE 0 END,"
                           "CASE WHEN state=0 THEN priority ELSE 0 END DESC,CASE WHEN state=0 THEN id ELSE -id END",{now});
        QSignalBlocker guard(table),machines(machine);table.setRowCount(0);
        int current=0,ready=0,held=0,sent=0,inspect=0;
        nextDue=0;
        while(rows.next()){
            auto profile=cutter::Profile::fromJson(QJsonDocument::fromJson(rows.value(3).toByteArray()).object());
            auto name=station(profile);
            if(!name.isEmpty()&&machine.findData(name)<0)machine.addItem(name,name);
            if(machine.currentIndex()>0&&machine.currentData().toString()!=name)continue;
            int state=rows.value(2).toInt(),outcome=rows.value(6).toInt();
            qint64 due=rows.value(5).toLongLong();
            bool scheduled=state==Waiting&&due>now;
            bool examine=!outcome&&(state==Failed||state==Interrupted||(state==Cancelled&&rows.value(7).toInt()));
            if(scheduled){++held;if(!nextDue||due<nextDue)nextDue=due;}
            else if(state==Waiting)++ready;
            if(state==Sent)++sent;
            if(examine)++inspect;
            int mode=filter.currentIndex();
            if((mode==1&&(state!=Waiting||scheduled))||(mode==2&&!examine)||(mode==3&&state==Waiting)||(mode==4&&!scheduled))continue;
            int row=table.rowCount();table.insertRow(row);
            if(rows.value(0).toInt()==focus)current=row;
            QString status=scheduled?"Scheduled":stateName(state);
            if(state==Waiting&&rows.value(8).toInt()>0)status+=" ↑";
            if(outcome)status=outcomes().value(outcome);
            QStringList values{rows.value(0).toString(),rows.value(1).toString(),status,name,
                scheduled?QDateTime::fromSecsSinceEpoch(due).toString("yyyy-MM-dd HH:mm"):rows.value(4).toString()};
            for(int col=0;col<values.size();++col){
                auto *cell=new QTableWidgetItem(values[col]);cell->setToolTip(values[col]);
                if(col==2)cell->setForeground(QColor(state==Sent?"#087870":state==Waiting?"#1759a0":"#994422"));
                table.setItem(row,col,cell);
            }
        }
        stats.setText(QString("CUTTING MANAGER     /     %1 ready       %2 scheduled       %3 sent       %4 to inspect")
            .arg(ready).arg(held).arg(sent).arg(inspect));
        if(table.rowCount())table.selectRow(current);
        showItem();
    }
    void showItem(){
        scene.clear();route.clear();selected=0;
        send.setText("Cutting controller...");schedule.setEnabled(false);measure.setEnabled(false);first.setEnabled(false);send.setEnabled(false);cancel.setEnabled(false);copy.setEnabled(false);route.setEnabled(false);
        details.setText("Use Add to cutter queue from a cut preview to save prepared paths here.");
        note.setText("Sent means the serial transfer finished. Check the cutter before loading another job.");
        if(table.selectedItems().isEmpty())return;
        selected=table.item(table.currentRow(),0)->text().toInt();
        auto record=db.one("SELECT state,detail,source,coalesce(due,0),outcome,stock,usedLength FROM transfers LEFT JOIN work ON job=id WHERE id=?",{selected});
        int state=record.value(0).toInt(),source=record.value(2).toInt();
        bool held=state==Waiting&&record.value(3).toLongLong()>Queue::clockNow();
        schedule.setEnabled(state==Waiting);measure.setEnabled(state!=Waiting&&state!=Sending);
        first.setEnabled(state==Waiting&&!held&&table.currentRow()>0);cancel.setEnabled(state==Waiting);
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
        if(held)send.setText("On hold");
        if(held)note.setText("Scheduled for "+QDateTime::fromSecsSinceEpoch(record.value(3).toLongLong()).toString("yyyy-MM-dd HH:mm")+
            ". Confirm sending manually when ready.");
        if(record.value(4).toInt())note.setText(stateName(state)+"   /   "+outcomes().value(record.value(4).toInt())+
            (record.value(4).toInt()==3?QString():"   /   "+record.value(5).toString()+"   "+record.value(6).toString()+" mm")+
            (record.value(1).toString().isEmpty()?QString():"\n"+record.value(1).toString()));
        auto label=[](const cutter::Profile &p){return p.name+"   /   "+(p.port.isEmpty()?"Choose port":p.port)+"   /   "+QString::number(p.baud);};
        route.addItem("Saved   /   "+label(job.profile),-1);
        for(int i=0;i<profiles.list.size();++i){
            const auto &p=profiles.list[i];
            if(p.options()==job.profile.options()&&p.json()!=job.profile.json())route.addItem(label(p),i);
        }
        route.setEnabled(state==Waiting);send.setEnabled(state==Waiting&&!held);copy.setEnabled(state!=Waiting&&state!=Sending);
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
