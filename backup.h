#pragma once
#include "production.h"

namespace archive {
struct Lock {
    QLockFile file;
    explicit Lock(const QString &path):file(path+".lock"){
        file.setStaleLockTime(0);
        if(!file.tryLock(0))throw QString("Production records are busy or the data folder is not writable. Close other Production windows and retry.");
    }
};

inline void verify(const QString &path){
    const QFileInfo info(path);
    if(!info.isFile()||info.isSymLink())throw QString("Select a local production database.");
    if(info.size()>256LL*1024*1024)throw QString("Production database exceeds the 256 MB backup limit.");
    for(auto suffix:{"-journal","-wal","-shm"})
        if(QFile::exists(path+suffix))throw QString("Database has pending SQLite files. Close other copies and reopen Production before trying again.");
    production::Store reference;
    reference.open(":memory:");
    QString connection=QUuid::createUuid().toString();
    struct Remove {
        QString name;
        ~Remove(){QSqlDatabase::removeDatabase(name);}
    } remove{connection};
    auto db=QSqlDatabase::addDatabase("QSQLITE",connection);
    db.setDatabaseName(path);db.setConnectOptions("QSQLITE_OPEN_READONLY");
    if(!db.open())throw QString("Cannot read the selected database.");
    QSqlQuery q(db);
    auto check=[&](QString sql,QString expected){
        if(!q.exec(sql)||!q.next()||q.value(0).toString()!=expected||q.next())
            throw QString("Production database check failed. Choose an intact Omega Vinyl Studio backup.");
    };
    if(!q.exec("PRAGMA trusted_schema=OFF"))throw q.lastError().text();
    check("PRAGMA user_version","1");
    check("PRAGMA integrity_check","ok");
    QString schema="SELECT type,name,sql FROM sqlite_master WHERE name NOT LIKE 'sqlite_%' ORDER BY name";
    auto expected=reference.query(schema);
    if(!q.exec(schema))throw q.lastError().text();
    while(expected.next()){
        if(!q.next())throw QString("Missing production tables.");
        for(int i=0;i<3;++i)if(q.value(i)!=expected.value(i))throw QString("This file has a different production schema.");
    }
    if(q.next()||!q.exec("PRAGMA foreign_key_check")||q.next())throw QString("Invalid production tables or references.");
    check("SELECT COUNT(*) FROM jobs WHERE stage IS NULL OR stage NOT IN (0,1,2,3,4) OR method NOT IN (0,1,2)","0");
}
inline void copyAtomic(const QString &from,const QString &to){
    QFile src(from);QSaveFile dst(to);
    if(!src.open(QIODevice::ReadOnly)||!dst.open(QIODevice::WriteOnly))throw QString("Cannot open backup source or destination.");
    QByteArray buffer(1024*1024,0);
    for(;;){
        auto n=src.read(buffer.data(),buffer.size());
        if(n<0||dst.write(buffer.constData(),n)!=n)throw QString("Backup copy failed. Check disk space.");
        if(!n)break;
    }
    if(!dst.commit())throw QString("Could not commit the database copy.");
}
inline QString transfer(QString live,QString external,bool restore){
    Lock lock(live);
    if(QFileInfo(live)==QFileInfo(external)||QFileInfo(external).isSymLink())throw QString("Choose a separate backup file.");
    if(!restore&&QFile::exists(external))throw QString("Choose a new backup filename. Existing backups are retained.");
    auto src=restore?external:live;
    auto dest=restore?live:external;
    for(auto suffix:{"-journal","-wal","-shm"})
        if(QFile::exists(dest+suffix))throw QString("Destination has pending SQLite files. Reopen Production or choose a different backup name.");
    verify(src);
    QTemporaryDir stage(QFileInfo(live).absolutePath()+"/check-XXXXXX");
    if(!stage.isValid())throw QString("Cannot create staging folder.");
    auto candidate=stage.filePath("candidate.sqlite");
    copyAtomic(src,candidate);
    verify(candidate);
    QString previous;
    if(restore&&QFile::exists(live)){
        verify(live);
        previous=QFileInfo(live).absolutePath()+"/before-restore-"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".sqlite";
        copyAtomic(live,previous);verify(previous);
    }
    copyAtomic(candidate,dest);
    return previous;
}
} // namespace archive
