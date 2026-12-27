#pragma once
#include "production_dialog.h"
inline int testProduction(QString folder,bool capture){
    using namespace production;
    try{
        if(estimate(60960,30480,0,0,0,0,5000).price!=10000)return 110;
        if(estimate(60960,30480,0,0,0,1,5000).price!=5000)return 111;
        auto pricing=estimate(60960,100000,20000,5000,5000,2,2500);
        if(pricing.material!=20000||pricing.price!=40000||pricing.profit()!=10000||pricing.margin()!=25)return 112;
        QString path=folder+"/shop.sqlite";
        {
            Store db;db.open(path);
            int buyer=db.customer("Sample Sign Co.","Contact on file","Imphal");
            int roll=db.roll("Matte teal",61000,240000,20000);
            Job job;
            job.seller="Sample Vinyl Workshop";job.contact="Imphal";job.customer=buyer;job.roll=roll;
            job.title="Window lettering";job.length=100000;job.width=60960;job.method=2;job.rate=2500;
            job.labour=5000;job.other=5000;job.plot="IN;PA;PU;";job.project="test project";
            int first=db.create(job);
            db.customer("Updated buyer","","",buyer);
            auto r=db.one("SELECT * FROM jobs WHERE id=?",{first});
            if(r.value("buyer").toString()!="Sample Sign Co."||r.value("price").toLongLong()!=40000||
               r.value("plot").toByteArray()!=job.plot||r.value("project").toByteArray()!=job.project)return 113;
            QString file=folder+"/quotation.pdf";
            if(!quotation(r,file)||QFileInfo(file).size()<1000)return 114;
            if(capture)QFile::copy(file,"quotation-example.pdf");
            db.transition(first,Quoted,Queued);db.transition(first,Queued,Running);
            auto left=[&]{return db.one("SELECT remaining FROM rolls WHERE id=?",{roll}).value(0).toLongLong();};
            if(left()!=240000)return 115;
            db.transition(first,Running,Completed);
            try{db.transition(first,Running,Completed);return 116;}catch(const QString &){}
            if(left()!=140000)return 117;
            job.title="Shop signage";int second=db.create(job);
            db.transition(second,Quoted,Queued);db.transition(second,Queued,Running);
            db.adjust(roll,-50000,"Damaged stock");
            try{db.transition(second,Running,Completed);return 118;}catch(const QString &){}
            if(left()!=90000||db.one("SELECT stage FROM jobs WHERE id=?",{second}).value(0).toInt()!=Running)return 119;
            db.transition(second,Running,Cancelled);
            try{db.adjust(roll,-100000,"Invalid adjustment");return 120;}catch(const QString &){}
            if(left()!=90000)return 121;
            db.adjust(roll,300000,"Restock");
            db.customer("Example Graphics","",QString(),buyer);
            job.title="Glass graphics";int third=db.create(job);
            db.transition(third,Quoted,Queued);db.transition(third,Queued,Running);
            job.title="Vehicle lettering";job.length=62500;job.method=1;job.rate=19500;
            db.transition(db.create(job),Quoted,Queued);
            job.title="Door numbers";job.method=0;job.length=21000;db.create(job);
            Manager manager(db,{610,1000,"",{},{}},nullptr);
            if(manager.jobs.rowCount()!=3||manager.report.rowCount()!=1||manager.stock.rowCount()!=1||
               manager.history.rowCount()!=17)return 122;
            if(capture){
                manager.show();QApplication::processEvents();manager.grab().save("production.png");
                Pricing dlg(db,{609.6,1000,"Window lettering",{},{}},&manager);
                dlg.labour.setValue(50);dlg.other.setValue(50);dlg.method.setCurrentIndex(2);dlg.rate.setValue(25);
                dlg.show();QApplication::processEvents();dlg.grab().save("costing.png");
            }
        }
        Store again;again.open(path);
        if(again.one("SELECT remaining FROM rolls").value(0).toLongLong()!=390000)return 123;
        return 0;
    }catch(const QString &e){qWarning()<<e;return 124;}
}
