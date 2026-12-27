#pragma once
#include <QtWidgets>
#include <QtSql/QtSql>
#include <cmath>

namespace production {
using Money=qint64; // paise
inline QString amount(Money value){return QString::number(value/100.,'f',2);}
inline QString inr(Money value){return QString(QChar(0x20b9))+" "+amount(value);}
inline QString mm(qint64 value){return QString::number(value/100.,'f',2);}
inline QStringList methods(){return {"Square foot","Running foot","Target margin"};}
inline QStringList stages(){return {"Quoted","Queued","In progress","Completed","Cancelled"};}
enum Stage { Quoted,Queued,Running,Completed,Cancelled };
struct Source {
    double width=0,length=0;
    QString title;
    QByteArray plot,project;
};
struct Estimate {
    Money material=0,cost=0,price=0;
    double quantity=0;
    Money profit() const{return price-cost;}
    double margin() const{return price?100.*profit()/price:0;}
};
// Dimensions are hundredths of a millimetre. Rates and final amounts use paise.
// A whole job consumes one roll length, including all copies.
inline Estimate estimate(qint64 width,qint64 length,Money perMetre,Money labour,Money other,
                         int method,Money rate){
    if(width<=0||width>5000000||length<=0||length>100000000||perMetre<0||labour<0||other<0||
       method<0||method>2||rate<0||(method==2&&rate>=10000))throw QString("Invalid dimensions or pricing.");
    Estimate e;
    e.material=qRound64(perMetre*(length/100000.));
    e.cost=e.material+labour+other;
    e.quantity=length/30480.;
    if(method==0)e.quantity*=width/30480.;
    if(method==2){
        e.quantity=1;
        e.price=qRound64(e.cost*10000./(10000-rate));
    }else e.price=qRound64(e.quantity*rate);
    return e;
}
struct Job {
    QString title,seller,contact;
    int customer=0,roll=0,method=0;
    qint64 width=0,length=0;
    Money labour=0,other=0,rate=0;
    QByteArray plot,project;
};
class Store {
    QString connection=QUuid::createUuid().toString();
    QSqlDatabase db;
    Q_DISABLE_COPY(Store)
public:
    Store()=default;
    ~Store(){
        if(db.isValid()){db.close();db=QSqlDatabase();}
        QSqlDatabase::removeDatabase(connection);
    }
    QSqlQuery query(QString sql,QVariantList values={}){
        QSqlQuery q(db);
        if(!q.prepare(sql))throw q.lastError().text();
        for(auto v:values)q.addBindValue(v);
        if(!q.exec())throw q.lastError().text();
        return q;
    }
    QSqlRecord one(QString sql,QVariantList args={}){
        auto q=query(sql,args);
        if(!q.next())throw QString("Record unavailable. Refresh and try again.");
        return q.record();
    }
    template<class F> void atomic(F f){
        if(!db.transaction())throw db.lastError().text();
        try{f();if(!db.commit())throw db.lastError().text();}
        catch(...){db.rollback();throw;}
    }
    void open(QString file){
        db=QSqlDatabase::addDatabase("QSQLITE",connection);
        db.setDatabaseName(file);db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=3000");
        if(!db.open())throw db.lastError().text();
        query("PRAGMA foreign_keys=ON");
        if(one("PRAGMA user_version").value(0).toInt()>1)throw QString("Newer production database. Update the app.");
        atomic([&]{
            query("CREATE TABLE IF NOT EXISTS customers(id INTEGER PRIMARY KEY,name TEXT NOT NULL,phone TEXT,address TEXT)");
            query("CREATE TABLE IF NOT EXISTS rolls(id INTEGER PRIMARY KEY,name TEXT UNIQUE NOT NULL,width INTEGER NOT NULL,"
                  "remaining INTEGER NOT NULL CHECK(remaining>=0),purchase INTEGER NOT NULL)");
            query("CREATE TABLE IF NOT EXISTS jobs(id INTEGER PRIMARY KEY,created TEXT NOT NULL,stage INTEGER DEFAULT 0,"
                  "customer INTEGER REFERENCES customers(id),roll INTEGER REFERENCES rolls(id),title TEXT,buyer TEXT,phone TEXT,address TEXT,"
                  "seller TEXT,contact TEXT,stock TEXT,width INTEGER,length INTEGER,purchase INTEGER,material INTEGER,labour INTEGER,"
                  "other INTEGER,cost INTEGER,method INTEGER,rate INTEGER,price INTEGER,plot BLOB,project BLOB,finished TEXT)");
            query("CREATE TABLE IF NOT EXISTS events(id INTEGER PRIMARY KEY,stamp TEXT,job INTEGER REFERENCES jobs(id),"
                  "roll INTEGER REFERENCES rolls(id),change INTEGER,detail TEXT)");
            query("PRAGMA user_version=1");
        });
    }
    static QString now(){return QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");}
    int customer(QString name,QString phone,QString address,int id=0){
        if(name.trimmed().isEmpty())throw QString("Enter a customer name.");
        if(id){query("UPDATE customers SET name=?,phone=?,address=? WHERE id=?",{name.trimmed(),phone,address,id});return id;}
        return query("INSERT INTO customers(name,phone,address) VALUES(?,?,?)",{name.trimmed(),phone,address}).lastInsertId().toInt();
    }
    int roll(QString name,qint64 width,qint64 length,Money cost){
        if(name.trimmed().isEmpty()||width<=0||length<=0||cost<0)throw QString("Check roll dimensions and purchase rate.");
        int id=0;
        atomic([&]{
            id=query("INSERT INTO rolls(name,width,remaining,purchase) VALUES(?,?,?,?)",
                     {name.trimmed(),width,length,cost}).lastInsertId().toInt();
            query("INSERT INTO events(stamp,roll,change,detail) VALUES(?,?,?,'Opening balance')",{now(),id,length});
        });
        return id;
    }
    void adjust(int id,qint64 delta,QString note){
        if(!delta||note.trimmed().isEmpty())throw QString("Enter an adjustment and reason.");
        atomic([&]{
            if(query("UPDATE rolls SET remaining=remaining+? WHERE id=? AND remaining+?>=0",{delta,id,delta}).numRowsAffected()!=1)
                throw QString("Insufficient remaining vinyl.");
            query("INSERT INTO events(stamp,roll,change,detail) VALUES(?,?,?,?)",{now(),id,delta,note.trimmed()});
        });
    }
    int create(const Job &j){
        if(j.title.trimmed().isEmpty()||j.seller.trimmed().isEmpty())throw QString("Enter a business and job name.");
        int id=0;
        atomic([&]{
            auto c=one("SELECT * FROM customers WHERE id=?",{j.customer});
            auto r=one("SELECT * FROM rolls WHERE id=?",{j.roll});
            if(j.width>r.value("width").toLongLong())throw QString("The job is wider than this roll.");
            Money purchase=r.value("purchase").toLongLong();
            auto e=estimate(j.width,j.length,purchase,j.labour,j.other,j.method,j.rate);
            if(e.price<=0)throw QString("Enter a nonzero selling price.");
            QString stamp=now();
            id=query("INSERT INTO jobs(created,customer,roll,title,buyer,phone,address,seller,contact,stock,width,length,"
                     "purchase,material,labour,other,cost,method,rate,price,plot,project) "
                     "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                     {stamp,j.customer,j.roll,j.title.trimmed(),c.value("name"),c.value("phone"),c.value("address"),
                      j.seller.trimmed(),j.contact,r.value("name"),j.width,j.length,purchase,e.material,j.labour,j.other,
                      e.cost,j.method,j.rate,e.price,j.plot,j.project}).lastInsertId().toInt();
            query("INSERT INTO events(stamp,job,roll,change,detail) VALUES(?,?,?,0,'Quoted')",{stamp,id,j.roll});
        });
        return id;
    }
    void transition(int id,int from,int to){
        if(from<Quoted||from>=Completed||(to!=from+1&&to!=Cancelled))throw QString("Invalid job transition.");
        atomic([&]{
            QString stamp=now();
            auto updated=query("UPDATE jobs SET stage=?,finished=? WHERE id=? AND stage=?",
                               {to,to==Completed?stamp:QString(),id,from});
            if(updated.numRowsAffected()!=1)throw QString("Job changed. Refresh before continuing.");
            auto row=one("SELECT roll,length FROM jobs WHERE id=?",{id});
            int rollId=row.value(0).toInt();
            qint64 used=row.value(1).toLongLong();
            if(to==Completed||to==Running){
                if(one("SELECT remaining FROM rolls WHERE id=?",{rollId}).value(0).toLongLong()<used)
                    throw QString("Insufficient remaining vinyl. Check stock before continuing.");
                if(to==Completed)query("UPDATE rolls SET remaining=remaining-? WHERE id=?",{used,rollId});
            }
            query("INSERT INTO events(stamp,job,roll,change,detail) VALUES(?,?,?,?,?)",
                  {stamp,id,rollId,to==Completed?-used:qint64(0),stages().at(to)});
        });
    }
    QSqlQuery completed(QString start,QString end){
        return query("SELECT id,finished,buyer,title,stock,length,cost,price,price-cost FROM jobs "
                     "WHERE stage=3 AND finished>=? AND finished<? ORDER BY finished DESC,id DESC",{start,end});
    }
};

inline bool quotation(const QSqlRecord &r,const QString &file){
    QSaveFile out(file);
    if(!out.open(QIODevice::WriteOnly))return false;
    {
        QPdfWriter pdf(&out);pdf.setResolution(300);
        pdf.setPageSize(QPageSize(QPageSize::A4));pdf.setPageMargins(QMarginsF(),QPageLayout::Millimeter);
        pdf.setTitle("Quotation "+r.value("id").toString());
        QPainter p(&pdf);
        if(!p.isActive())return false;
        p.scale(300/25.4,300/25.4);
        auto value=[&](QString key){return r.value(key).toString();};
        QColor dark("#182f49"),teal("#066b6d");
        auto text=[&](double x,double y,double w,double h,QString str,int size,QColor colour,bool bold=false,bool right=false){
            p.save();p.translate(x,y);p.scale(.1,.1);
            QFont font=QApplication::font();font.setPixelSize(size);font.setBold(bold);p.setFont(font);p.setPen(colour);
            int flags=Qt::AlignVCenter|Qt::TextWrapAnywhere|Qt::TextWordWrap|(right?Qt::AlignRight:Qt::AlignLeft);
            QRectF box(0,0,w*10,h*10);
            while(p.boundingRect(box,flags,str).height()>box.height()&&size>20){font.setPixelSize(--size);p.setFont(font);}
            p.drawText(box,flags,str);p.restore();
        };
        p.fillRect(QRectF(0,0,210,5),teal);
        text(16,14,112,17,value("seller"),54,dark,true);
        text(16,31,112,15,value("contact"),32,dark);
        text(132,14,62,10,"QUOTATION",55,teal,true,true);
        text(132,25,62,10,"Q-"+value("id"),37,dark,true,true);
        text(132,35,62,10,value("created").left(10),34,dark,false,true);
        text(16,54,100,8,"PREPARED FOR",30,teal,true);
        text(16,63,178,12,value("buyer"),44,dark,true);
        text(16,76,178,16,value("phone")+"   "+value("address"),33,dark);
        p.fillRect(QRectF(16,103,178,12),dark);
        text(20,103,104,12,"Description",34,Qt::white,true);
        text(138,103,52,12,"Amount (INR)",34,Qt::white,true,true);
        text(20,119,108,20,value("title"),39,dark,true);
        auto price=amount(r.value("price").toLongLong());
        text(130,119,60,20,price,39,dark,true,true);
        text(20,140,166,12,value("stock"),32,dark);
        auto w=r.value("width").toLongLong(),l=r.value("length").toLongLong();
        text(20,152,166,10,mm(w)+" mm wide x "+mm(l)+" mm total feed",32,dark);
        int mode=r.value("method").toInt();
        double qty=l/30480.*(mode==0?w/30480.:1);
        text(20,162,166,10,mode==2?"Fixed job price":QString("%1 %2 at INR %3 per %2")
            .arg(qty,0,'f',4).arg(mode==0?"sq ft":"running ft").arg(amount(r.value("rate").toLongLong())),32,dark);
        p.fillRect(QRectF(16,189,178,21),QColor("#e3f3ef"));
        text(20,189,80,21,"Quoted total",42,teal,true);
        text(100,189,90,21,"INR "+price,48,teal,true,true);
        text(16,223,178,18,"Taxes, if applicable, are additional. This quotation is not a tax invoice.",32,dark);
        if(!p.end())return false;
    }
    return out.commit();
}
} // namespace production
