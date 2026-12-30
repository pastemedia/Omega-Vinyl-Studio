#pragma once
#include "backup.h"
#include "desktop.h"
inline int testRelease(const QString &folder,bool capture){
    try{
        const auto live=folder+"/shop.sqlite",backup=folder+"/backup.sqlite";
        archive::transfer(live,backup,false);
        {
            production::Store db;db.open(live);
            db.customer("Post backup","","");
        }
        auto previous=archive::transfer(live,backup,true);
        auto count=[](QString path){
            production::Store db;db.open(path);
            return db.one("SELECT COUNT(*) FROM customers WHERE name='Post backup'").value(0).toInt();
        };
        if(count(live)!=0||count(previous)!=1)return 130;
        auto rejected=[&](QString path,bool restore){
            try{archive::transfer(live,path,restore);}catch(const QString &){return true;}
            return false;
        };
        QFile bad(folder+"/invalid.sqlite");
        if(!bad.open(QIODevice::WriteOnly)||bad.write("invalid")!=7)return 131;
        bad.close();
        if(!rejected(bad.fileName(),true)||!rejected(backup,false)||count(live)!=0)return 132;
        {
            archive::Lock lock(live);
            if(!rejected(previous,true))return 133;
        }
        auto path=folder+"/preferences.ini";
        desktop::Preferences prefs{550,300,4,20,false,false,false},loaded;
        if(!prefs.save(path))return 134;
        loaded.load(path);
        if(loaded.grid||loaded.snap||loaded.splash||loaded.width!=550||loaded.length!=300||
           loaded.gap!=4||loaded.pitch!=20)return 135;
        if(QPixmap(":/branding/omega.png").isNull()||desktop::read("MANUAL.md").isEmpty()||
           desktop::read("README.md").isEmpty()||desktop::read("SHORTCUTS.md").isEmpty())return 136;
        if(capture)desktop::splash().save("splash.png");
        return 0;
    }catch(const QString &e){qWarning()<<e;return 137;}
}
