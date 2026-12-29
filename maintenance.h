#pragma once
#include "spool.h"

namespace spool {
struct ServicePlan {
    QString blade;
    double bladeM=0,stripM=0;
    int days=0;
    QDate since;
    // -1 includes pre-upgrade transfers, which have sequence zero.
    qint64 bladeStart=-1,stripStart=-1;
    double bladeMm=0,stripMm=0;
    int missing=0;
    void count(QString id,double mm,qint64 seq){
        if(seq>stripStart){
            stripMm+=mm;
            if(id.isEmpty())++missing;
        }
        if(!blade.isEmpty()&&id==blade&&seq>bladeStart)bladeMm+=mm;
    }
    QStringList due(QDate today=QDate::currentDate())const{
        QStringList result;
        if(bladeM>0&&bladeMm>=bladeM*1000)result<<"Blade";
        if(stripM>0&&stripMm>=stripM*1000)result<<"Strip";
        if(days&&since.addDays(days)<=today)result<<"Service";
        return result;
    }
    static QMap<QString,ServicePlan> load(Queue &db){
        QMap<QString,ServicePlan> plans;
        auto q=db.query("SELECT machine,blade,bladeM,stripM,days,since FROM service_plan");
        while(q.next()){
            auto &p=plans[q.value(0).toString()];
            p.blade=q.value(1).toString();p.bladeM=q.value(2).toDouble();p.stripM=q.value(3).toDouble();
            p.days=q.value(4).toInt();p.since=QDate::fromString(q.value(5).toString(),Qt::ISODate);
        }
        auto events=db.query("SELECT machine,task,blade,boundary,stamp FROM service_log WHERE task IN ('Blade','Strip','Service') ORDER BY id");
        while(events.next()){
            auto &p=plans[events.value(0).toString()];
            auto task=events.value(1).toString();
            if(task=="Blade"&&events.value(2).toString()==p.blade)p.bladeStart=events.value(3).toLongLong();
            if(task=="Strip")p.stripStart=events.value(3).toLongLong();
            if(task=="Service")p.since=QDate::fromString(events.value(4).toString().left(10),Qt::ISODate);
        }
        auto jobs=db.query("SELECT profile,blade,mm,coalesce(seq,0) FROM transfers t JOIN work w ON w.job=t.id "
                           "LEFT JOIN blade_usage b ON b.job=t.id LEFT JOIN motion_order m ON m.job=t.id WHERE outcome IN (1,2)");
        while(jobs.next()){
            auto p=cutter::Profile::fromJson(QJsonDocument::fromJson(jobs.value(0).toByteArray()).object());
            plans[station(p)].count(jobs.value(1).toString(),jobs.value(2).toDouble(),jobs.value(3).toLongLong());
        }
        return plans;
    }
    void save(Queue &db,QString machine)const{
        if(machine.isEmpty()||(bladeM>0&&blade.trimmed().isEmpty())||blade.size()>48||
           !(bladeM>=0&&stripM>=0&&days>=0))throw QString("Choose a cutter and enter a blade ID for blade reminders.");
        db.query("INSERT OR REPLACE INTO service_plan VALUES(?,?,?,?,?,coalesce((SELECT since FROM service_plan WHERE machine=?),?))",
                 {machine,blade.trimmed(),bladeM,stripM,days,machine,QDate::currentDate().toString(Qt::ISODate)});
    }
    static void record(Queue &db,QString machine,QString task,QString note){
        QString blade;
        if(task=="Blade"){
            blade=db.one("SELECT blade FROM service_plan WHERE machine=?",{machine}).value(0).toString();
            if(blade.isEmpty())throw QString("Save the blade ID first.");
        }
        db.query("INSERT INTO service_log(machine,stamp,task,blade,boundary,note) "
                 "VALUES(?,?,?,?,(SELECT coalesce(max(seq),0) FROM motion_order),?)",
                 {machine,Queue::now(),task,blade,note.trimmed()});
    }
};

inline Job accuracyPattern(cutter::Profile p){
    p.speed=p.force=p.pivotStep=0;p.offset=p.overcut=0;p.scaleX=p.scaleY=1;
    if(!p.valid()||p.driver.usableWidth(95)<95)throw QString("The test needs 95 mm of usable width.");
    QByteArray data="IN;PA;";
    for(int x:{5,35,65}){
        auto point=[&](const char *op,int a,int b){
            auto v=p.driver.axes(QPoint(a,b)*p.driver.resolution);
            data+=op+QByteArray::number(v.x())+","+QByteArray::number(v.y())+";";
        };
        point("PU",x,5);point("PD",x+25,5);point("PD",x+25,30);point("PD",x,30);point("PD",x,5);
        data+="PU;";
    }
    return {"PEN ONLY • 3 × 25 mm accuracy check",data,p,95,35,1};
}
inline QVector<int> previousAccuracy(Queue &db,QString machine){
    auto row=db.query("SELECT x1,y1,x2,y2,x3,y3 FROM last_accuracy WHERE machine=?",{machine});
    QVector<int> values;
    if(row.next())for(int i=0;i<6;++i)values<<row.value(i).toInt();
    return values;
}
inline QString accuracyResult(const QVector<int> &values,int tolerance,const QVector<int> &previous={}){
    if(values.size()!=6||tolerance<=0)return {};
    int worst=0,spread=0,drift=0;
    QStringList pairs;
    for(int i=0;i<6;i+=2){
        for(int axis:{0,1}){
            int v=values[i+axis];
            if(v<=0||v>5000)return {};
            if(previous.size()==6)drift=qMax(drift,qAbs(previous[i+axis]-v));
            worst=qMax(worst,qAbs(v-2500));
            spread=qMax(spread,qAbs(v-values[(i+2)%6+axis]));
        }
        pairs<<QString("%1 × %2").arg(values[i]/100.,0,'f',2).arg(values[i+1]/100.,0,'f',2);
    }
    QString comparison=previous.size()==6?QString("   /   Shift %1 mm").arg(drift/100.,0,'f',2):QString();
    return QString("%1   /   Error %2 mm   /   Spread %3 mm   /   Limit %4 mm")
        .arg(qMax(qMax(worst,spread),drift)<=tolerance?"PASS":"CHECK").arg(worst/100.,0,'f',2)
        .arg(spread/100.,0,'f',2).arg(tolerance/100.,0,'f',2)+comparison+"\n"+pairs.join("    •    ")+" mm";
}
inline void saveAccuracy(Queue &db,QString machine,const QVector<int> &values,int tolerance){
    auto text=accuracyResult(values,tolerance,previousAccuracy(db,machine));
    if(text.isEmpty())throw QString("Enter all six measurements.");
    db.atomic([&]{
        ServicePlan::record(db,machine,"Accuracy",text);
        QVariantList fields{machine};
        for(int v:values)fields<<v;
        db.query("INSERT OR REPLACE INTO last_accuracy VALUES(?,?,?,?,?,?,?)",fields);
    });
}
}
