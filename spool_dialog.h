#pragma once
#include "desktop.h"
#include "spool_report.h"
#include "spool_board.h"
#include "maintenance.h"

namespace spool {
struct Manager:QDialog {
    Queue &db;
    cutter::Profiles profiles;
    QTableWidget table;
    QGraphicsScene scene;
    QGraphicsView preview{&scene};
    QLabel stats,details,note;
    QPushButton expand;
    QVector<QPushButton*> counters;
    QDate dashboardDay;
    enum View { All, Ready, Check, History, Scheduled, Paused, Unverified, ViewCount };
    QComboBox filter,route,machine,roll;
    Board board;
    QPushButton hold{"Pause queue"};
    void gate(){
        send.setEnabled(false);
        if(!selected||!route.isEnabled()||route.currentIndex()<0)return;
        auto job=db.read(selected);
        int i=route.currentData().toInt();
        bool paused=db.paused(station(job.profile))||(i>=0&&db.paused(station(profiles.list.at(i))));
        auto due=db.one("SELECT coalesce(due,0) FROM transfers LEFT JOIN work ON job=id WHERE id=?",{selected}).value(0).toLongLong();
        bool scheduled=due>Queue::clockNow();
        send.setText(paused?"Queue paused":scheduled?"On hold":"Cutting controller...");
        send.setEnabled(!paused&&!scheduled);
    }
    bool reviewRecovery(){
        if(!db.needsRecovery(selected))return true;
        QDialog dialog(this);dialog.setObjectName("recoveryCheck");dialog.setWindowTitle("Verify interrupted job");
        QVBoxLayout body(&dialog);
        auto job=db.read(selected);
        QLabel heading(QString("FULL RE-CUT    /    #%1    /    ").arg(selected)+job.title);
        heading.setTextFormat(Qt::PlainText);heading.setWordWrap(true);
        heading.setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:12px;");
        body.addWidget(&heading);
        auto *notice=new QLabel("A partial transfer may have moved the blade. Recovery creates a new job from the beginning. No commands are sent now.");
        notice->setWordWrap(true);notice->setMinimumWidth(415);body.addWidget(notice);
        QPlainTextEdit report;
        report.setObjectName("recoveryReport");report.setReadOnly(true);report.setMaximumHeight(125);
        report.setPlainText(db.one("SELECT detail FROM transfers WHERE id=?",{selected}).value(0).toString());
        body.addWidget(&report);
        QCheckBox idle("Cutter stopped and tool lifted"),clear("Machine buffer and any Windows print queue checked and cleared"),
                  stock("Partial cut inspected and fresh material and origin planned");
        QDialogButtonBox buttons(QDialogButtonBox::Cancel);
        auto *accept=buttons.addButton("Queue full re-cut",QDialogButtonBox::AcceptRole);
        accept->setEnabled(false);accept->setAutoDefault(false);
        for(auto *box:{&idle,&clear,&stock}){
            body.addWidget(box);
            connect(box,&QCheckBox::toggled,&dialog,[&]{accept->setEnabled(idle.isChecked()&&clear.isChecked()&&stock.isChecked());});
        }
        body.addWidget(&buttons);
        connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        return dialog.exec()==QDialog::Accepted&&accept->isEnabled();
    }
    QTimer releaseTimer;
    qint64 nextDue=0;
    QPushButton schedule{"Assign / schedule..."},measure{"Record usage..."},report{"Daily report..."};
    #include "spool_tools.inc"
    #include "maintenance.inc"
    void showAll(int id){
        QSignalBlocker a(filter),b(machine);filter.setCurrentIndex(0);machine.setCurrentIndex(0);refresh(id);
    }
    QPushButton first{"Move to front"},send{"Send selected..."},cancel{"Cancel job"},copy{"Queue re-cut"},closeButton{"Close"};
    std::function<void(int,Job)> dispatch;
    QSpinBox copies;
    QPushButton repeat{"Repeat last sent"};
    int selected=0;
    Manager(Queue &store,cutter::Profiles cutters,QWidget *owner):QDialog(owner),db(store),profiles(cutters),board(store,cutters){
        setWindowTitle("Cutting Manager   /   Professional Cutter Dashboard");desktop::fitScreen(this,1180,750);
        auto *layout=new QGridLayout(this);
        layout->setColumnStretch(0,3);layout->setColumnStretch(1,2);layout->setRowStretch(2,1);
        stats.setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:14px;");
        auto *overview=new QVBoxLayout;layout->addLayout(overview,0,0,1,2);
        auto *header=new QHBoxLayout;overview->addLayout(header);header->addWidget(&stats,1);header->addWidget(&hold);
        stats.setTextFormat(Qt::PlainText);stats.setWordWrap(true);
        stats.setToolTip("Usage is based on today’s transfer date and recorded measurements. Scrap includes partial cuts.");
        header->addWidget(&maintenance);maintenance.setAutoDefault(false);
        connect(&maintenance,&QPushButton::clicked,this,[this]{safe([&]{serviceCentre();});});
        header->addWidget(&expand);cutter::fullScreenButton(this,&expand);
        auto *cards=new QHBoxLayout;overview->addLayout(cards);
        for(int mode:{All,Ready,Paused,Scheduled,Check,Unverified}){
            auto *card=new QPushButton;card->setAutoDefault(false);card->setCheckable(true);
            card->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
            card->setStyleSheet("QPushButton{background:#e2ebf3;color:#19334c;border:0;border-bottom:3px solid #b8cedd;padding:8px;font-weight:bold;}"
                                "QPushButton:hover{background:#cdece8;}QPushButton:checked{background:#087870;color:white;border-color:#055c59;}");
            card->setProperty("mode",mode);
            counters<<card;cards->addWidget(card,1);
            connect(card,&QPushButton::clicked,this,[this,mode,card]{
                card->setChecked(true);
                if(filter.currentIndex()==mode)safe([&]{refresh();});
                else filter.setCurrentIndex(mode);
            });
        }
        overview->addWidget(&board);
        hold.setAutoDefault(false);hold.setToolTip("Select a cutter row. Pausing prevents new jobs on that queue until resumed.");
        connect(&board,&QTableWidget::cellClicked,this,[this](int row,int){
            auto name=board.item(row,0)->text();int index=machine.findData(name);
            if(index>=0)machine.setCurrentIndex(index);
        });
        connect(&hold,&QPushButton::clicked,this,[this]{safe([&]{
            auto name=machine.currentData().toString();db.setPaused(name,!db.paused(name));refresh(selected);
        });});
        connect(&route,QOverload<int>::of(&QComboBox::activated),this,[this]{safe([&]{gate();});});
        filter.addItems({"Queue and history","Ready to send","Needs inspection","Transfer history","Scheduled","Paused jobs","Sent • verify usage"});
        auto *selectors=new QHBoxLayout;
        machine.addItem("All cutters",QString());
        for(const auto &p:profiles.list)if(machine.findData(p.name)<0)machine.addItem(p.name,p.name);
        roll.addItem("All runs",0);
        auto batches=db.query("SELECT run, count(DISTINCT panel) FROM roll_panels GROUP BY run ORDER BY run DESC");
        while(batches.next())roll.addItem(QString("Roll #%1 • %2 panels").arg(batches.value(0).toInt()).arg(batches.value(1).toInt()),batches.value(0));
        roll.setVisible(roll.count()>1);
        roll.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        roll.setMinimumContentsLength(10);
        selectors->addWidget(&roll,1);
        connect(&roll,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{safe([&]{showAll(0);});});
        selectors->addWidget(&machine,1);selectors->addWidget(&filter,1);selectors->addWidget(&report);
        layout->addLayout(selectors,1,0);
        connect(&machine,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{safe([&]{refresh();});});
        connect(&schedule,&QPushButton::clicked,this,[this]{safe([&]{scheduleJob();});});
        connect(&measure,&QPushButton::clicked,this,[this]{safe([&]{usage();});});
        connect(&report,&QPushButton::clicked,this,[this]{safe([&]{daily();});});
        connect(&releaseTimer,&QTimer::timeout,this,[this]{
            if(((nextDue&&Queue::clockNow()>=nextDue)||dashboardDay!=QDate::currentDate())&&
               QApplication::activeModalWidget()==this&&!route.view()->isVisible()&&!filter.view()->isVisible()&&!machine.view()->isVisible()&&!roll.view()->isVisible())
                safe([&]{
                    auto savedRoute=route.currentData();
                    int focus=selected;refresh(focus);
                    if(selected==focus&&route.findData(savedRoute)>=0){route.setCurrentIndex(route.findData(savedRoute));gate();}
                });
        });
        releaseTimer.start(1000);
        layout->addWidget(&route,1,1);
        table.setColumnCount(5);table.setHorizontalHeaderLabels({"ID","Job","Status","Cutter","Updated / due"});
        table.setEditTriggers(QAbstractItemView::NoEditTriggers);table.setSelectionBehavior(QAbstractItemView::SelectRows);
        table.setSelectionMode(QAbstractItemView::SingleSelection);table.setAlternatingRowColors(true);
        table.verticalHeader()->hide();table.verticalHeader()->setDefaultSectionSize(25);table.horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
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
        copies.setRange(1,50);copies.setPrefix("Copies   ");copies.setToolTip("Copies keep any release hold and start at normal priority. Confirm each load and origin.");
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
            if(!reviewRecovery())return;
            int state=db.one("SELECT state FROM transfers WHERE id=?",{selected}).value(0).toInt();
            auto next=state==Waiting?db.duplicateWaiting(selected,copies.value()):db.repeatCopies(selected,copies.value(),true);
            copies.setValue(1);showAll(next);
        });});
        connect(&repeat,&QPushButton::clicked,this,[this]{safe([&]{
            auto next=db.repeatLast(copies.value(),machine.currentData().toString());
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
        auto chosen=machine.currentData().toString();
        board.reload(chosen);
        auto plans=ServicePlan::load(db);
        QStringList alerts;
        for(const auto &p:profiles.list){
            auto key=station(p);
            auto due=plans.value(key).due();
            if(!due.isEmpty())alerts<<key+" • "+due.join(", ");
        }
        maintenance.setText(alerts.isEmpty()?"Maintenance...":QString("Maintenance due (%1)").arg(alerts.size()));
        maintenance.setToolTip(alerts.join("\n"));
        maintenance.setStyleSheet(alerts.isEmpty()?QString():QString("background:#98431d;color:white;padding:8px;font-weight:bold;"));
        if(chosen.isEmpty()){QSignalBlocker lock(board);board.setCurrentCell(-1,-1);}
        for(const auto &key:board.rows.keys())if(machine.findData(key)<0)machine.addItem(key,key);
        hold.setEnabled(!chosen.isEmpty());hold.setText(chosen.isEmpty()?"Select a cutter":db.paused(chosen)?"Resume queue":"Pause queue");
        repeat.setToolTip(chosen.isEmpty()?"Last sent job across all cutters":"Last sent job on "+chosen);
        dashboardDay=QDate::currentDate();
        const auto today=dashboardDay.toString(Qt::ISODate);
        int run=roll.currentData().toInt();
        // The station board and hold action apply to every job on a cutter.
        board.setVisible(!run);hold.setVisible(!run);repeat.setEnabled(!run);
        auto rows=db.query("SELECT id,title,state,profile,stamp,coalesce(due,0),coalesce(outcome,0),coalesce(started,0),priority,usedWidth,usedLength "
                           "FROM transfers LEFT JOIN work ON job=id WHERE (?=0 OR id IN (SELECT job FROM roll_panels WHERE run=?)) "
                           "ORDER BY state<>0,CASE WHEN state=0 AND due>? THEN due ELSE 0 END,"
                           "CASE WHEN state=0 THEN priority ELSE 0 END DESC,CASE WHEN state=0 THEN id ELSE -id END",{run,run,now});
        QSignalBlocker guard(table),machines(machine);table.setRowCount(0);
        int current=0,completed=0;
        double area=0,scrap=0;
        int totals[ViewCount]={};
        const int view=filter.currentIndex();
        nextDue=0;
        while(rows.next()){
            auto profile=cutter::Profile::fromJson(QJsonDocument::fromJson(rows.value(3).toByteArray()).object());
            auto name=station(profile);
            if(!name.isEmpty()&&machine.findData(name)<0)machine.addItem(name,name);
            if(machine.currentIndex()>0&&machine.currentData().toString()!=name)continue;
            int state=rows.value(2).toInt(),outcome=rows.value(6).toInt();
            qint64 due=rows.value(5).toLongLong();
            bool scheduled=state==Waiting&&due>now;
            bool paused=state==Waiting&&board.rows.value(name).paused;
            bool examine=!outcome&&(state==Failed||state==Interrupted||(state==Cancelled&&rows.value(7).toInt()));
            if(scheduled&&(!nextDue||due<nextDue))nextDue=due;
            if(rows.value(4).toString().startsWith(today)&&(outcome==1||outcome==2)){
                double used=rows.value(9).toDouble()*rows.value(10).toDouble()/1e6;
                area+=used;
                if(outcome==2)scrap+=used;else ++completed;
            }
            // Counts and filters share the same predicates. Scheduled work
            // moves to Paused or Ready only when its release time arrives.
            bool matches[ViewCount]={};
            matches[All]=true;
            matches[Ready]=state==Waiting&&!scheduled&&!paused;
            matches[Check]=examine;
            matches[History]=state!=Waiting;
            matches[Scheduled]=scheduled;
            matches[Paused]=paused&&!scheduled;
            matches[Unverified]=state==Sent&&!outcome;
            for(int i=0;i<ViewCount;++i)if(matches[i])++totals[i];
            if(view<0||view>=ViewCount||!matches[view])continue;
            int row=table.rowCount();table.insertRow(row);
            if(rows.value(0).toInt()==focus)current=row;
            QString status=scheduled?"Scheduled":stateName(state);
            if(paused&&!scheduled)status="Paused";
            if(state==Waiting&&rows.value(8).toInt()>0)status+=" ↑";
            if(outcome)status=outcomes().value(outcome);
            QStringList values{rows.value(0).toString(),rows.value(1).toString(),status,name,
                scheduled?QDateTime::fromSecsSinceEpoch(due).toString("yyyy-MM-dd HH:mm"):rows.value(4).toString()};
            for(int col=0;col<values.size();++col){
                auto *cell=new QTableWidgetItem(values[col]);cell->setToolTip(values[col]);
                if(col==2)cell->setForeground(QColor(state==Sent?"#087870":paused?"#994422":state==Waiting?"#1759a0":"#994422"));
                table.setItem(row,col,cell);
            }
        }
        stats.setText(QString("CUTTER DASHBOARD     /     TODAY     •     %1 completed     •     %2 m² used     •     %3 m² scrap")
                      .arg(completed).arg(area,0,'f',4).arg(scrap,0,'f',4));
        stats.setToolTip(run?"All cutters and dates in this run. Projected balance assumes one roll and includes queued jobs. Record every attempt.":
            "Usage is based on today’s transfer date and recorded measurements. Scrap includes partial cuts.");
        if(run)stats.setText(db.rollSummary(run));
        const QStringList titles{"All jobs","Ready","Inspect","History","Scheduled","Paused","Verify usage"};
        for(auto *card:counters){
            int mode=card->property("mode").toInt();
            card->setChecked(filter.currentIndex()==mode);
            card->setText(titles[mode]+"   "+QString::number(totals[mode]));
            card->setToolTip(filter.itemText(mode)+" • All dates for "+machine.currentText());
        }
        if(table.rowCount())table.selectRow(current);
        showItem();
    }
    void showItem(){
        scene.clear();route.clear();selected=0;
        send.setText("Cutting controller...");schedule.setEnabled(false);measure.setEnabled(false);first.setEnabled(false);send.setEnabled(false);cancel.setEnabled(false);copy.setEnabled(false);route.setEnabled(false);
        details.setText(filter.currentIndex()==All?"Use Add to cutter queue from a cut preview to save prepared paths here.":"No jobs match this filter. Choose All jobs to see the full queue.");
        note.setText("Sent means the host accepted the output. Check the cutter before loading another job.");
        if(table.selectedItems().isEmpty())return;
        selected=table.item(table.currentRow(),0)->text().toInt();
        auto record=db.one("SELECT state,detail,source,coalesce(due,0),outcome,stock,usedLength FROM transfers LEFT JOIN work ON job=id WHERE id=?",{selected});
        int state=record.value(0).toInt(),source=record.value(2).toInt();
        bool held=state==Waiting&&record.value(3).toLongLong()>Queue::clockNow();
        schedule.setEnabled(state==Waiting);measure.setEnabled(state!=Waiting&&state!=Sending);
        first.setEnabled(state==Waiting&&!held&&table.currentRow()>0);cancel.setEnabled(state==Waiting);
        auto job=db.read(selected);
        QPainterPath path;
        try{path=job.inspect();}
        catch(const QString &error){
            // A damaged or legacy job must not lock operators out of the rest of the queue.
            schedule.setEnabled(false);first.setEnabled(false);
            send.setText("Output blocked");
            details.setText(QString("Job #%1   /   %2").arg(selected).arg(job.title));
            note.setText(error+(state==Waiting?" Cancel this job and prepare it again.":""));
            return;
        }
        scene.setSceneRect(0,0,job.width,job.height);
        scene.addRect(scene.sceneRect(),QPen(Qt::gray,0),QBrush(Qt::white));
        scene.addPath(path,QPen(QColor("#007872"),0,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        fit();QTimer::singleShot(0,this,[this]{fit();});
        details.setText(QString("%1   /   %2 × %3 mm   /   Passes %4   /   %5 bytes\n%6")
            .arg(job.title).arg(job.width).arg(job.height).arg(job.passes).arg(job.profile.wire(job.data).size()).arg(job.profile.summary()));
        if(state==Waiting)note.setText("Check the loaded width, feed clearance and origin before opening the controller.");
        if(state==Sent&&!record.value(4).toInt())
            note.setText("Sent to the host. Verify the cut at the machine, then choose Record usage.");
        if(source&&state==Waiting)note.setText(QString("Copy of #%1. Inspect any partial cut and reset the origin on fresh media before sending.").arg(source));
        else if(!record.value(1).toString().isEmpty())note.setText((state==Sent&&!record.value(4).toInt()?note.text()+"\n":QString())+record.value(1).toString());
        if(state==Waiting&&db.paused(station(job.profile)))
            note.setText("Queue paused. Select this cutter above and choose Resume queue to allow new sends.");
        if(held)send.setText("On hold");
        if(held)note.setText("Scheduled for "+QDateTime::fromSecsSinceEpoch(record.value(3).toLongLong()).toString("yyyy-MM-dd HH:mm")+
            ". Confirm sending manually when ready.");
        if(record.value(4).toInt())note.setText(stateName(state)+"   /   "+outcomes().value(record.value(4).toInt())+
            (record.value(4).toInt()==3?QString():"   /   "+record.value(5).toString()+"   "+record.value(6).toString()+" mm")+
            (record.value(1).toString().isEmpty()?QString():"\n"+record.value(1).toString()));
        bool recovery=db.needsRecovery(selected);
        if(recovery)
            note.setText("Stop the cutter and inspect the stock before a full re-cut.\n"+note.text());
        auto label=[](const cutter::Profile &p){
            if(p.serialPending)return p.name+"   /   USB serial inactive (LAN / UDisk)";
            return p.name+"   /   "+(p.port.isEmpty()?"Choose port":p.port)+"   /   "+QString::number(p.baud);
        };
        route.addItem("Saved   /   "+label(job.profile),-1);
        for(int i=0;i<profiles.list.size();++i){
            const auto &p=profiles.list[i];
            if(p.options()==job.profile.options()&&p.json()!=job.profile.json())route.addItem(label(p),i);
        }
        if(state==Waiting){
            double reach=job.height-path.boundingRect().top();
            cutter::RunInfo motion(path,job.width,job.height);
            note.setText(QString("Planned reach %1 mm   /   %2 m²\nTool down %3 m   /   %4 at 100 mm/s\n").arg(reach,0,'f',2)
                         .arg(reach*job.width/1e6,0,'f',4).arg(motion.cut/1000,0,'f',3).arg(cutter::durationText(motion.seconds()))+note.text());
        }
        route.setEnabled(state==Waiting);gate();copy.setEnabled(state!=Sending&&(state!=Waiting||!db.isRollPanel(selected)));
        copy.setText(state==Waiting?"Duplicate":recovery?"Review re-cut...":"Queue re-cut");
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
