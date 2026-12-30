{
    material::Settings spec;
    spec.width=310;spec.height=200;spec.copies=5;
    QPainterPath outer;outer.addRoundedRect(0,0,105,60,6,6);
    material::Art source{{outer,Qt::black}};
    auto mix=material::make(source,spec);
    if(mix.length()!=135||mix.rowLength!=180||mix.baseline!=200||mix.rotations!=1)return 661;
    for(int count=1;count<44;++count){
        spec.copies=count;
        auto plan=material::make(source,spec);
        if(!plan.error.isEmpty()||plan.length()>plan.baseline)return 662;
        int placed=0;
        for(const auto &sheet:plan.sheets){
            if(sheet.length>spec.height)return 663;
            for(int i=0;i<sheet.boxes.size();++i){
                auto box=sheet.boxes[i];
                if(!QRectF(5,5,300,sheet.length-10).contains(box))return 664;
                for(int j=0;j<i;++j)if(box.adjusted(-5,-5,5,5).intersects(sheet.boxes[j]))return 665;
                ++placed;
            }
        }
        if(placed!=count)return 666;
    }
    auto bordered=js.evaluate("prepare([[[10,10],[20,20]],[[30,10],[40,20]]],60,40,1,0,false,true,40,null,{weedMM:6,lines:true})");
    if(bordered.isError()||!bordered.property("hpgl").toString().contains("PU160,1440;")||cutting::Plan(bordered,40).paths.size()!=4)return 667;
    try{
        spool::Queue db(scratch.filePath("roll.sqlite"));
        spool::Job a{"Panel 1","IN;PA;PU40,40;PD200,200;PU;",{},310,180,1};
        auto b=a;b.title="Panel 2";b.data.clear();
        try{db.addRun({a,b});return 668;}catch(const QString &){}
        if(db.one("SELECT COUNT(*) FROM transfers").value(0).toInt()!=0)return 669;
        b.data=a.data;
        auto output=window.saveRollSet(scratch.path(),{a,b},{{0,180,15,"Copy 1"},{1,360,15,"Copy 2"}},100,"#112233");
        if(output.isEmpty())return 673;
        QFile csv(output+"/roll.csv"),plt(output+"/panel-002-112233.plt");
        if(!csv.open(QIODevice::ReadOnly)||!csv.readAll().contains("180.000,360.000,15.0,5.58,Copy 2")||
           !plt.open(QIODevice::ReadOnly)||plt.readAll()!=b.data)return 674;
        auto safeOut=window.saveRollSet(scratch.path(),{a,b},{{0,180,15,"=SUM(A1)"},{1,360,15,"Copy 2, \"VIP\""}},100,"#112233");
        QFile safeCsv(safeOut+"/roll.csv");
        const QByteArray safeText=safeCsv.open(QIODevice::ReadOnly)?safeCsv.readAll():QByteArray();
        if(safeOut.isEmpty()||!safeText.contains("\"'=SUM(A1)\"")||!safeText.contains("\"Copy 2, \"\"VIP\"\"\""))return 675;
        int key=db.addRun({a,b});
        if(db.read(key+1).title!="Panel 2")return 670;
        try{db.addRun({a,b},359);return 1041;}catch(const QString &){}
        if(db.one("SELECT count(*) FROM transfers").value(0).toInt()!=2)return 1042;
        a.profile.port="COM3";b.profile=a.profile;
        b.data="IN;PA;PU400,400;PD11600,400;PD11600,6600;PD400,6600;PD400,400;PU;"
               "PU1400,2000;PD2900,5000;PD4400,2000;PD1400,2000;PU;"
               "PU4500,2000;PD6000,5000;PD7500,2000;PD4500,2000;PU;"
               "PU7600,2000;PD9100,5000;PD10600,2000;PD7600,2000;PU;";
        int run=db.addRun({a,b},420);
        db.start(run,a.profile);db.finish(run,spool::Failed,"Inspect panel 1");
        if(!db.rollSummary(run).contains("Verify usage"))return 1043;
        db.recordUsage(run,2,"Teal",310,45);
        try{db.repeatCopies(run,1);return 1044;}catch(const QString &){}
        int replacement=db.repeatCopies(run,1,true);
        db.start(replacement,a.profile);db.finish(replacement,spool::Sent);
        db.recordUsage(replacement,1,"Teal",310,180);
        if(!db.rollSummary(run).contains("1 of 2 complete")||!db.rollSummary(run).contains("left 15.00"))return 1045;
    }catch(const QString &e){qWarning()<<e;return 671;}
    {
        spool::Queue db(scratch.filePath("roll.sqlite"));
        spool::Manager manager(db,{},nullptr);
        manager.roll.setCurrentIndex(manager.roll.findData(3));manager.show();app.processEvents();
        if(!manager.board.isHidden()||manager.table.rowCount()!=3||manager.repeat.isEnabled()||!manager.stats.text().contains("Scrap 45.00"))return 1046;
        if(app.arguments().contains("--capture"))manager.grab().save("run93.png");
        manager.roll.setCurrentIndex(0);
        if(manager.board.isHidden()||manager.table.rowCount()!=5||!manager.repeat.isEnabled())return 1047;
    }
    Studio shop;shop.widthMM.setValue(310);shop.heightMM.setValue(200);
    shop.gap.setValue(5);shop.weed.setChecked(false);
    QPainterPath design=outer;design.addRoundedRect(3,3,99,54,4,4);
    QFont font("DejaVu Sans");font.setPixelSize(18);font.setBold(true);
    QPainterPath mark;mark.addText(0,0,font,"VINYL");
    mark.translate(QPointF(52.5,31)-mark.boundingRect().center());design.addPath(mark);
    shop.add(design,"Labels",QColor("#0b7377"));shop.commit();
    auto original=shop.state();
    bool ok=false;
    QTimer::singleShot(120,&shop,[&]{
        auto *d=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!d)return;
        auto *qty=d->findChild<QSpinBox*>("rollQty");
        auto *table=d->findChild<QTableWidget*>("rollPanels");
        auto *queue=d->findChild<QPushButton*>("queueRoll");
        auto *build=d->findChild<QPushButton*>("planRoll");
        qty->setValue(15);d->findChild<QDoubleSpinBox*>("rollRate")->setValue(180);
        bool stale=!queue->isEnabled()&&table->rowCount()==0;
        build->click();app.processEvents();
        ok=stale&&queue->isEnabled()&&table->rowCount()==4&&table->item(3,2)->text()=="460.000"&&
           table->item(3,4)->text()=="Copies 13–15";
        if(app.arguments().contains("--capture"))d->grab().save("roll51.png");
        auto *stock=d->findChild<QDoubleSpinBox*>("rollStock");
        double pair=table->item(1,2)->text().toDouble();
        stock->setValue(pair);
        ok=ok&&!queue->isEnabled();
        d->findChild<QPushButton*>("fitRoll")->click();app.processEvents();
        ok=ok&&queue->isEnabled()&&table->item(1,0)->checkState()==Qt::Checked&&
           table->item(2,0)->checkState()==Qt::Unchecked;
        if(app.arguments().contains("--capture"))d->grab().save("roll93.png");
        table->selectRow(3);d->findChild<QPushButton*>("onlyPanel")->click();
        ok=ok&&queue->isEnabled()&&table->item(3,2)->text()==table->item(3,1)->text();
        table->item(3,0)->setCheckState(Qt::Unchecked);
        ok=ok&&!queue->isEnabled();
        d->reject();
    });
    shop.rollProduction(shop.jobProfile(),{});
    if(!ok||shop.state()!=original)return 672;
}
