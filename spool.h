#pragma once
#include "cutter.h"
#include "local_sql.h"

namespace spool {
enum State { Waiting, Sending, Sent, Failed, Cancelled, Interrupted };
inline QString stateName(int state){
    return QStringList{"Ready","Sending","Sent","Failed","Cancelled","Interrupted"}.value(state,"Unknown");
}
inline QString station(const cutter::Profile &p){return p.station.isEmpty()?p.name:p.station;}
inline QString destinationKey(const cutter::Profile &p){
    const auto identity=QJsonArray{station(p),p.model,p.language(),p.adapter};
    return "plotOutput/"+QString::fromLatin1(QJsonDocument(identity).toJson(QJsonDocument::Compact).toBase64(QByteArray::Base64UrlEncoding));
}
inline QStringList outcomes(){return {"Unrecorded","Completed","Scrap / partial","No vinyl used"};}
struct Job {
    QString title;
    QByteArray data;
    cutter::Profile profile;
    double width=0,height=0;
    int passes=1;
    // Accept the absolute HP-GL subset emitted by the preview. Validate coordinates
    // and render the stored commands, never a newly generated copy of the design.
    QPainterPath inspect() const{
        QString invalid="Invalid queued plot. Prepare it again from the artwork.";
        if(!profile.valid()||!(width>0&&height>0&&width<=50000&&height<=50000)||
           passes<1||passes>8||data.size()>16000000||!data.endsWith("PU;"))throw invalid;
        QByteArray header="IN;PA;";
        if(profile.speed)header+="VS"+QByteArray::number(profile.speed)+";";
        if(profile.force)header+="FS"+QByteArray::number(profile.force)+";";
        if(!data.startsWith(header))throw invalid;
        QPainterPath path;
        bool down=false,started=false,moved=false;
        QPoint start;
        int count=0;
        for(int i=header.size();i<data.size();){
            int end=data.indexOf(';',i);
            if(end<0||end-i>24)throw invalid;
            auto op=data.mid(i,end-i);i=end+1;
            if(op=="PU"){
                if(!down)throw invalid;
                if(!moved)throw QString("Stationary cut at command %1. Check the artwork and cutter resolution.").arg(count);
                started=down=moved=false;continue;
            }
            int comma=op.indexOf(',');
            if(comma<3||++count>500000)throw invalid;
            bool okX=false,okY=false;
            int x=op.mid(2,comma-2).toInt(&okX),y=op.mid(comma+1).toInt(&okY);
            auto mm=profile.driver.sheet(x,y);
            if(!okX||!okY||mm.x()<0||mm.y()<0||mm.x()>profile.driver.usableWidth(width)+1e-7||mm.y()>height+1e-7||
               op.mid(2)!=QByteArray::number(x)+","+QByteArray::number(y))throw invalid;
            QPointF pt(mm.x(),height-mm.y());
            if(!started&&op.startsWith("PU")){start=QPoint(x,y);path.moveTo(pt);started=true;}
            else if(started&&op.startsWith("PD")){moved|=QPoint(x,y)!=start;path.lineTo(pt);down=true;}
            else throw invalid;
        }
        if(started||path.isEmpty()||(profile.dmpl&&profile.wire(data).isEmpty()))throw invalid;
        return path;
    }
};
class Queue:public localdb::Connection {
    QLockFile lock;
public:
    explicit Queue(QString file):lock(file+".lock"){
        lock.setStaleLockTime(0);
        if(!lock.tryLock())throw QString("Cutting Manager is already open or the data folder is unavailable.");
        connectFile(file);
        query("CREATE TABLE IF NOT EXISTS transfers(id INTEGER PRIMARY KEY,title TEXT,plot BLOB,profile BLOB,"
              "width REAL,height REAL,passes INTEGER,state INTEGER,stamp TEXT,detail TEXT,source INTEGER,priority INTEGER DEFAULT 0)");
        query("CREATE TABLE IF NOT EXISTS paused_queues(station TEXT PRIMARY KEY)");
        query("CREATE TABLE IF NOT EXISTS roll_panels(job INTEGER PRIMARY KEY,run INTEGER,panel INTEGER,stockMm REAL)");
        // Keep existing transfer snapshots untouched when upgrading older databases.
        query("CREATE TABLE IF NOT EXISTS work(job INTEGER PRIMARY KEY,due INTEGER DEFAULT 0,"
              "outcome INTEGER DEFAULT 0,stock TEXT,usedWidth REAL,usedLength REAL,started INTEGER DEFAULT 0)");
        // Transfer order is independent of queue priority, timestamp ties and later usage edits.
        query("CREATE TABLE IF NOT EXISTS motion_order(seq INTEGER PRIMARY KEY,job INTEGER UNIQUE)");
        query("CREATE TABLE IF NOT EXISTS last_accuracy(machine TEXT PRIMARY KEY,x1 INTEGER,y1 INTEGER,x2 INTEGER,y2 INTEGER,x3 INTEGER,y3 INTEGER)");
        query("CREATE TABLE IF NOT EXISTS service_plan(machine TEXT PRIMARY KEY,blade TEXT,bladeM REAL,stripM REAL,days INTEGER,since TEXT)");
        query("CREATE TABLE IF NOT EXISTS service_log(id INTEGER PRIMARY KEY,machine TEXT,stamp TEXT,task TEXT,blade TEXT,boundary INTEGER,note TEXT)");
        query("CREATE TABLE IF NOT EXISTS blade_usage(job INTEGER PRIMARY KEY,blade TEXT,mm REAL,planned INTEGER)");
        query("UPDATE transfers SET state=?,detail='App closed during transfer. Inspect the cutter before re-cutting. ' || coalesce(detail,'') WHERE state=?",
              {Interrupted,Sending});
    }
    static QString now(){return QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");}
    static QByteArray encode(const cutter::Profile &p){return QJsonDocument(p.json()).toJson(QJsonDocument::Compact);}
    int add(const Job &job,int source=0){
        job.inspect();
        return query("INSERT INTO transfers(title,plot,profile,width,height,passes,state,stamp,source) VALUES(?,?,?,?,?,?,?,?,?)",
            {job.title,job.data,encode(job.profile),job.width,job.height,job.passes,Waiting,now(),source}).lastInsertId().toInt();
    }
    Job read(int id){
        auto row=one("SELECT title,plot,profile,width,height,passes FROM transfers WHERE id=?",{id});
        auto p=cutter::Profile::fromJson(QJsonDocument::fromJson(row.value(2).toByteArray()).object());
        return {row.value(0).toString(),row.value(1).toByteArray(),p,row.value(3).toDouble(),row.value(4).toDouble(),row.value(5).toInt()};
    }
    int addRun(const QVector<Job> &panels,double rollStock=-1){
        // Negative means an unrelated batch. Zero records a roll without a measured limit.
        if(rollStock>0){
            double feed=0;
            for(const auto &job:panels)feed+=job.height;
            if(feed>rollStock+1e-7)throw QString("Selected panels exceed the available roll.");
        }
        if(panels.isEmpty())throw QString("No panels to queue.");
        int first=0;
        atomic([&]{
            for(const auto &job:panels){
                int id=add(job);
                if(!first)first=id;
                if(rollStock>=0)query("INSERT INTO roll_panels VALUES(?,?,?,?)",{id,first,id,rollStock});
            }
        });
        return first;
    }
    QString rollSummary(int run){
        // Re-cuts consume stock independently but satisfy the same original panel.
        auto row=one("SELECT count(DISTINCT panel),count(DISTINCT CASE WHEN outcome=1 THEN panel END),"
                     "sum(CASE WHEN outcome IN (1,2) THEN usedLength ELSE 0 END),"
                     "sum(CASE WHEN outcome=2 THEN usedLength ELSE 0 END),max(stockMm),"
                     "sum(CASE WHEN state=? THEN height ELSE 0 END),"
                     "sum(CASE WHEN coalesce(started,0)>0 AND coalesce(outcome,0)=0 THEN 1 ELSE 0 END) "
                     "FROM roll_panels r JOIN transfers t ON t.id=r.job LEFT JOIN work w ON w.job=t.id WHERE r.run=?",
                     {Waiting,run});
        double used=row.value(2).toDouble(),stock=row.value(4).toDouble(),pending=row.value(5).toDouble();
        QString summary=QString("ROLL #%1    /    %2 of %3 complete\nUsed %4 mm    /    Scrap %5 mm    /    Queued %6 mm")
            .arg(run).arg(row.value(1).toInt()).arg(row.value(0).toInt()).arg(used,0,'f',2)
            .arg(row.value(3).toDouble(),0,'f',2).arg(pending,0,'f',2);
        if(int missing=row.value(6).toInt())return summary+QString("    /    Verify usage for %1").arg(missing);
        if(stock>0){
            double left=stock-used-pending;
            summary+=(left<-1e-7?QString("    /    Short %1 mm"):QString("    /    Projected left %1 mm")).arg(qAbs(left),0,'f',2);
        }
        return summary;
    }
    bool paused(const QString &name){
        return one("SELECT count(*) FROM paused_queues WHERE station=?",{name}).value(0).toInt()!=0;
    }
    void setPaused(const QString &name,bool pause){
        if(name.isEmpty())throw QString("Choose one cutter queue.");
        query(pause?"INSERT OR IGNORE INTO paused_queues(station) VALUES(?)":
                    "DELETE FROM paused_queues WHERE station=?",{name});
    }
    bool needsRecovery(int source){
        auto row=one("SELECT state,coalesce(started,0) FROM transfers LEFT JOIN work ON job=id WHERE id=?",{source});
        int state=row.value(0).toInt();
        return state==Interrupted||((state==Cancelled||state==Failed)&&row.value(1).toInt());
    }
    bool isRollPanel(int id){
        return one("SELECT EXISTS(SELECT 1 FROM roll_panels WHERE job=?)",{id}).value(0).toBool();
    }
    int repeatCopies(int source,int count,bool verified=false){
        return queueCopies(source,count,false,verified);
    }
    int duplicateWaiting(int source,int count){
        return queueCopies(source,count,true,false);
    }
private:
    int queueCopies(int source,int count,bool duplicate,bool verified){
        if(!verified&&needsRecovery(source))throw QString("Inspect the previous transfer before queuing a full re-cut.");
        auto original=one("SELECT state,coalesce(due,0) FROM transfers LEFT JOIN work ON job=id WHERE id=?",{source});
        int state=original.value(0).toInt();
        if(state==Waiting&&isRollPanel(source))throw QString("Plan additional panels from the roll layout.");
        if(state==Sending||(state==Waiting)!=duplicate||count<1||count>50)
            throw QString("Select a waiting or finished transfer and choose 1–50 copies.");
        auto job=read(source);
        if(qint64(job.data.size())*count>64000000)throw QString("Reduce copies to keep the run below 64 MB.");
        int first=0;
        atomic([&]{
            auto name=job.title;
            for(int i=1;i<=count;++i){
                if(count>1)job.title=QString("%1    /    Copy %2 of %3").arg(name).arg(i).arg(count);
                int id=add(job,source);
                if(state==Waiting)query("INSERT INTO work(job,due) VALUES(?,?)",{id,original.value(1)});
                else query("INSERT INTO roll_panels SELECT ?,run,panel,stockMm FROM roll_panels WHERE job=?",{id,source});
                if(!first)first=id;
            }
        });
        return first;
    }
public:
    int repeatLast(int count=1,QString machine={}){
        int source=0;
        {
            auto record=query("SELECT id,profile FROM transfers WHERE state=? ORDER BY stamp DESC,id DESC",{Sent});
            while(record.next()){
                if(!machine.isEmpty()&&station(cutter::Profile::fromJson(QJsonDocument::fromJson(record.value(1).toByteArray()).object()))!=machine)continue;
                source=record.value(0).toInt();break;
            }
        }
        if(!source)throw QString("No sent cut is available for this selection.");
        return repeatCopies(source,count);
    }
    static qint64 clockNow(){return QDateTime::currentSecsSinceEpoch();}
    void plan(int id,const cutter::Profile &route,qint64 due){
        auto job=read(id);job.inspect();
        if(!route.valid()||route.options()!=job.profile.options()||due<0)
            throw QString("Choose a compatible cutter and a valid release time.");
        atomic([&]{
            if(query("UPDATE transfers SET profile=? WHERE id=? AND state=?",{encode(route),id,Waiting}).numRowsAffected()!=1)
                throw QString("Only waiting jobs can be assigned.");
            query("INSERT OR IGNORE INTO work(job) VALUES(?)",{id});
            query("UPDATE work SET due=? WHERE job=?",{due,id});
        });
    }
    void recordUsage(int id,int outcome,QString stock,double width,double length,QString blade={},double enteredMm=0){
        int state=one("SELECT state FROM transfers WHERE id=?",{id}).value(0).toInt();
        if(state==Waiting||state==Sending||outcome<1||outcome>3||(outcome==1&&state!=Sent))
            throw QString("Check the transfer status before recording an outcome.");
        stock=stock.trimmed();
        if(outcome==3){width=length=0;stock.clear();}
        else if(stock.isEmpty()||stock.size()>80||!(width>0&&width<=50000&&length>0&&length<=1000000))
            throw QString("Enter the material and actual width and feed in millimetres.");
        blade=blade.trimmed();
        if(outcome==3)blade.clear();
        double mm=enteredMm;
        if(!blade.isEmpty()){
            if(blade.size()>48||!(mm>=0&&mm<=1e9)||(!mm&&outcome!=1))
                throw QString("Enter the blade ID and the distance cut for partial work.");
            if(!mm){
                auto job=read(id);
                mm=cutter::RunInfo(job.inspect(),job.width,job.height).cut;
            }
        }else if(outcome!=3&&enteredMm!=0)throw QString("Enter a blade ID.");
        atomic([&]{
            query("DELETE FROM blade_usage WHERE job=?",{id});
            if(!blade.isEmpty())query("INSERT INTO blade_usage(job,blade,mm,planned) VALUES(?,?,?,?)",
                                      {id,blade,mm,int(enteredMm==0)});
            query("INSERT OR IGNORE INTO work(job) VALUES(?)",{id});
            query("UPDATE work SET outcome=?,stock=?,usedWidth=?,usedLength=? WHERE job=?",
                  {outcome,stock,width,length,id});
        });
    }
    void prioritize(int id){
        if(query("UPDATE transfers SET priority=(SELECT max(priority)+1 FROM transfers) WHERE id=? AND state=?",
                 {id,Waiting}).numRowsAffected()!=1)throw QString("Select a ready job.");
    }
    void start(int id,const cutter::Profile &p,QString destination={}){
        auto job=read(id);
        job.inspect();
        if(paused(station(job.profile))||paused(station(p)))
            throw QString("Cutter queue paused. Resume it in Cutting Manager before sending.");
        if(!p.valid()||(p.port.isEmpty()&&destination.isEmpty())||p.options()!=job.profile.options()||
            station(p).isEmpty())throw QString("Check the job state and cutter settings.");
        atomic([&]{
            query("INSERT OR IGNORE INTO work(job) VALUES(?)",{id});
            if(query("UPDATE transfers SET state=?,profile=?,stamp=?,detail=? WHERE id=? AND state=? "
                     "AND (SELECT due FROM work WHERE job=?)<=?",
                     {Sending,encode(p),now(),destination,id,Waiting,id,clockNow()}).numRowsAffected()!=1)
                throw QString("Job is scheduled or no longer ready.");
            query("INSERT INTO motion_order(job) VALUES(?)",{id});
            query("UPDATE work SET started=1 WHERE job=?",{id});
        });
    }
    void finish(int id,State state,QString detail={}){
        if((state!=Sent&&state!=Failed&&state!=Cancelled)||
        query("UPDATE transfers SET state=?,detail=?,stamp=? WHERE id=? AND (state=? OR (state=? AND ?<>?))",
            {int(state),detail,now(),id,Sending,Waiting,int(state),Sent}).numRowsAffected()!=1)
            throw QString("Cannot change this transfer. Refresh the queue.");
    }
};
}
