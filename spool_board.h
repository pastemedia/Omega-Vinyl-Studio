#pragma once
#include "spool.h"

namespace spool {
// The queue lock admits one manager. Reload on local writes or a due-time
// transition. Poll serial inventory without opening ports or sending queries.
struct Board:QTableWidget {
    Queue &db;
    cutter::Profiles profiles;
    QTimer timer;
    qint64 due=0;
    struct Row {
        cutter::Profile profile;
        bool paused=false;
        int ready=0,scheduled=0,inspect=0;
        QString sending,next;
        QVector<int> waiting;
        double seconds=0;
        bool incomplete=false;
    };
    QMap<QString,Row> rows;
    // Saved plot geometry is immutable. Keep only the duration between refreshes.
    QHash<int,double> durations;
    Board(Queue &store,const cutter::Profiles &fleet,QWidget *owner=nullptr):QTableWidget(owner),db(store),profiles(fleet){
        setColumnCount(8);
        setHorizontalHeaderLabels({"Cutter queue","Serial link","Host status","Waiting","Scheduled","Inspect","Next job","Est. motion"});
        verticalHeader()->hide();verticalHeader()->setDefaultSectionSize(29);
        horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);
        horizontalHeader()->setSectionResizeMode(6,QHeaderView::Stretch);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setSelectionBehavior(QAbstractItemView::SelectRows);setSelectionMode(QAbstractItemView::SingleSelection);
        setAlternatingRowColors(true);
        setStyleSheet("QTableWidget{color:#17364b;gridline-color:#d4e0e7;alternate-background-color:#eff5f8;}"
                      "QHeaderView::section{background:#254965;color:white;border:0;padding:6px;font-weight:bold;}"
                      "QTableWidget::item:selected{background:#087870;color:white;}");
        setMinimumWidth(730);
        connect(&timer,&QTimer::timeout,this,[this]{
            if(!isVisible())return;
            try{
                if(due&&Queue::clockNow()>=due)reload();
                else links();
            }catch(const QString &e){timer.stop();setToolTip(e);setEnabled(false);}
        });
        timer.start(2000);
    }
    void links(){
        QMap<QString,QString> adapters;
        for(auto port:QSerialPortInfo::availablePorts())adapters.insert(port.portName(),cutter::adapterId(port));
        for(int i=0;i<rowCount();++i){
            const auto &p=rows.constFind(item(i,0)->text()).value().profile;
            QString link=p.port.isEmpty()?"Unassigned":!adapters.contains(p.port)?p.port+" offline":
                !cutter::matchesAdapter(p,adapters.value(p.port))?p.port+" mismatch":p.port+" listed";
            item(i,1)->setText(link);
            item(i,1)->setToolTip("Saved serial connection only. Port presence cannot confirm cutter readiness or RAW queue state.");
        }
    }
    // Read-only snapshots must not acquire the manager lock or recover in-flight jobs.
    static void readRows(localdb::Connection &db,const cutter::Profiles &profiles,QMap<QString,Row> &rows,qint64 &due){
        rows.clear();due=0;
        for(const auto &p:profiles.list)rows[station(p)].profile=p;
        auto held=db.query("SELECT station FROM paused_queues");
        while(held.next())rows[held.value(0).toString()].paused=true;
        auto now=Queue::clockNow();
        auto jobs=db.query("SELECT id,title,profile,state,coalesce(due,0) FROM transfers LEFT JOIN work ON job=id "
            "WHERE state IN (?,?) OR (coalesce(outcome,0)=0 AND (state IN (?,?) OR (state=? AND started=1))) "
            "ORDER BY priority DESC,id",{Waiting,Sending,Failed,Interrupted,Cancelled});
        while(jobs.next()){
            auto p=cutter::Profile::fromJson(QJsonDocument::fromJson(jobs.value(2).toByteArray()).object());
            auto name=station(p);
            if(!rows.contains(name))rows[name].profile=p;
            auto &r=rows[name];
            int state=jobs.value(3).toInt();
            auto when=jobs.value(4).toLongLong();
            if(state==Sending)r.sending="Sending #"+jobs.value(0).toString();
            else if(state!=Waiting)++r.inspect;
            else if(when>now){
                ++r.scheduled;
                if(!due||when<due)due=when;
            }else{
                ++r.ready;r.waiting.append(jobs.value(0).toInt());
                if(r.next.isEmpty())r.next="#"+jobs.value(0).toString()+"   "+jobs.value(1).toString();
            }
        }
    }
    static Row snapshot(QString file,const cutter::Profiles &profiles){
        if(!QFileInfo::exists(file))return {};
        localdb::Connection reader;reader.connectFile(file,true);
        QMap<QString,Row> summary;
        qint64 due=0;
        readRows(reader,profiles,summary,due);
        return summary.value(station(profiles.current()));
    }
    void reload(QString focus={}){
        QSignalBlocker guard(this);
        if(focus.isEmpty()&&currentRow()>=0)focus=item(currentRow(),0)->text();
        readRows(db,profiles,rows,due);
        for(auto &row:rows)for(int id:row.waiting){
            if(!durations.contains(id)){
                auto job=db.read(id);
                try{durations.insert(id,cutter::RunInfo(job.inspect(),job.width,job.height).seconds());}
                catch(const QString &){row.incomplete=true;continue;}
            }
            row.seconds+=durations.value(id);
        }
        setRowCount(0);setRowCount(rows.size());
        int i=0;
        for(auto it=rows.cbegin();it!=rows.cend();++it,++i){
            const auto &r=it.value();
            QString status=!r.sending.isEmpty()?r.sending:r.paused?"Paused":r.ready?"Waiting":r.scheduled?"Scheduled":r.inspect?"Inspect":"Idle";
            QStringList values{it.key(),{},status,QString::number(r.ready),QString::number(r.scheduled),QString::number(r.inspect),
                               r.next.isEmpty()?QString("—"):r.next,
                               r.incomplete?"Check jobs":r.ready?cutter::durationText(r.seconds):QString("—")};
            for(int c=0;c<values.size();++c){
                auto *cell=new QTableWidgetItem(values[c]);cell->setToolTip(values[c]);
                if(c==7)cell->setToolTip("Waiting jobs including paused queues. Excludes scheduled jobs, setup and sending. Estimated at 100 mm/s.");
                if((c>=3&&c<=5)||c==7)cell->setTextAlignment(Qt::AlignCenter);
                if(c==2||c==5){
                    cell->setForeground(QColor((c==2?(r.paused||status=="Inspect"):r.inspect>0)?"#a44319":"#08695e"));
                    auto f=cell->font();f.setBold(true);cell->setFont(f);
                }
                setItem(i,c,cell);
            }
            if(it.key()==focus)selectRow(i);
        }
        setFixedHeight(horizontalHeader()->height()+qBound(1,rowCount(),4)*29+5);
        links();
    }
};

inline QWidget *monitor(Queue &db,const cutter::Profiles &profiles,QWidget *parent){
    auto *board=new Board(db,profiles,parent);
    board->setSelectionMode(QAbstractItemView::NoSelection);
    try{board->reload();}catch(const QString &error){
        delete board;
        auto *label=new QLabel(parent);label->setTextFormat(Qt::PlainText);label->setText(error);return label;
    }
    return board;
}
}
