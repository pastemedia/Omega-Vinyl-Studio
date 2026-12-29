#pragma once
#include "spool.h"
namespace spool {
struct Daily {
    QStringList columns{"ID","Transfer time","Cutter","Job","Status","Outcome","Material","Width mm","Feed mm","Vinyl m²","Source"};
    QVector<QStringList> rows;
    double area=0,scrap=0,feed=0;
    int completed=0,unrecorded=0;
    Daily(Queue &db,QDate date,QString machine){
        auto q=db.query("SELECT id,stamp,profile,title,state,coalesce(outcome,0),stock,usedWidth,usedLength,source "
                        "FROM transfers LEFT JOIN work ON job=id WHERE state>=2 AND stamp>=? AND stamp<? ORDER BY stamp,id",
                        {date.toString(Qt::ISODate),date.addDays(1).toString(Qt::ISODate)});
        while(q.next()){
            auto p=cutter::Profile::fromJson(QJsonDocument::fromJson(q.value(2).toByteArray()).object());
            if(!machine.isEmpty()&&station(p)!=machine)continue;
            int result=q.value(5).toInt();
            double width=q.value(7).toDouble(),length=q.value(8).toDouble(),used=width*length/1e6;
            area+=used;feed+=length;
            if(result==2)scrap+=used;
            if(result==1)++completed;
            if(!result)++unrecorded;
            rows.append(QStringList{q.value(0).toString(),q.value(1).toString(),station(p),q.value(3).toString(),
                stateName(q.value(4).toInt()),outcomes().value(result),q.value(6).toString(),
                q.value(7).toString(),q.value(8).toString(),result?QString::number(used,'f',6):QString(),
                q.value(9).toInt()?q.value(9).toString():QString()});
        }
    }
    QString summary()const{
        return QString("%1 transfers    /    %2 completed    /    %3 unrecorded    /    %4 m feed    /    %5 m² used    /    %6 m² scrap")
            .arg(rows.size()).arg(completed).arg(unrecorded).arg(feed/1000,0,'f',3).arg(area,0,'f',4).arg(scrap,0,'f',4);
    }
    QByteArray csv()const{
        QByteArray bytes("\xEF\xBB\xBF");
        auto line=[&](QStringList fields){
            for(auto &v:fields){
                auto clean=v.trimmed();
                if(!clean.isEmpty()&&QString("=+-@").contains(clean.at(0)))v.prepend("'");
                v.replace("\"","\"\"");v="\""+v+"\"";
            }
            bytes+=fields.join(",").toUtf8()+"\r\n";
        };
        line(columns);for(const auto &row:rows)line(row);
        line({"Total","","","","","","","",QString::number(feed,'f',2),QString::number(area,'f',6),""});
        line({"Scrap / partial","","","","","","","","",QString::number(scrap,'f',6),""});
        return bytes;
    }
};
}
