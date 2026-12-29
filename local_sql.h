#pragma once
#include <QtSql/QtSql>
namespace localdb {
class Connection {
    QString connection=QUuid::createUuid().toString();
    QSqlDatabase db;
    Q_DISABLE_COPY(Connection)
public:
    Connection()=default;
    ~Connection(){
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
    void connectFile(QString file,bool readOnly=false){
        db=QSqlDatabase::addDatabase("QSQLITE",connection);
        db.setDatabaseName(file);db.setConnectOptions(readOnly?"QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=100":"QSQLITE_BUSY_TIMEOUT=3000");
        if(!db.open())throw db.lastError().text();
    }
};
}
