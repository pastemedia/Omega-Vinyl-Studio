#pragma once
#include "spool.h"
namespace spool {
struct Daily {
    QStringList columns{"ID","Transfer time","Cutter","Job","Status","Outcome","Material","Width mm","Feed mm","Vinyl m²","Source","Blade ID","Blade m","Basis"};
    QVector<QStringList> rows;
    double area=0,scrap=0,feed=0;
    QMap<QString,double> bladeMm;
    double totalMm=0;
    QString waste()const{return area?QString::number(100*scrap/area,'f',1)+"%":QString("—");}
    int completed=0,unrecorded=0;
    Daily(Queue &db,QDate date,QString machine){
        auto q=db.query("SELECT id,stamp,profile,title,state,coalesce(outcome,0),stock,usedWidth,usedLength,source,blade,mm,planned "
                        "FROM transfers LEFT JOIN work ON work.job=id LEFT JOIN blade_usage b ON b.job=id WHERE state>=2 AND stamp>=? AND stamp<? ORDER BY stamp,id",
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
            QString blade=q.value(10).toString();
            double mm=q.value(11).toDouble();
            if(!blade.isEmpty()){bladeMm[blade]+=mm;totalMm+=mm;}
            rows.append(QStringList{q.value(0).toString(),q.value(1).toString(),station(p),q.value(3).toString(),
                stateName(q.value(4).toInt()),outcomes().value(result),q.value(6).toString(),
                q.value(7).toString(),q.value(8).toString(),result?QString::number(used,'f',6):QString(),
                q.value(9).toInt()?q.value(9).toString():QString(),blade,
                blade.isEmpty()?QString():QString::number(mm/1000,'f',5),
                blade.isEmpty()?QString():q.value(12).toBool()?"Planned":"Entered"});
        }
    }
    QString summary()const{
        return QString("%1 transfers   /   %2 completed   /   %3 unrecorded   /   %4 m feed   /   %5 m² used   /   %6 m² scrap (%7)    /    Blade %8 m")
            .arg(rows.size()).arg(completed).arg(unrecorded).arg(feed/1000,0,'f',3).arg(area,0,'f',4).arg(scrap,0,'f',4).arg(waste()).arg(totalMm/1000,0,'f',3);
    }
    QByteArray csv()const{
        QByteArray bytes("\xEF\xBB\xBF");
        auto line=[&](QStringList fields){
            while(fields.size()<columns.size())fields.append(QString());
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
        line({"Scrap share","","","","","","","","",waste()});
        for(auto i=bladeMm.cbegin();i!=bladeMm.cend();++i)
            line({"Blade total","","","","","","","","","","",i.key(),QString::number(i.value()/1000,'f',5)});
        return bytes;
    }
};
}
