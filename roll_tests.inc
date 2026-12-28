{
    material::Settings spec;
    spec.width=310;spec.height=200;spec.copies=5;
    QPainterPath outer;outer.addRoundedRect(0,0,105,60,6,6);
    material::Art source{{outer,Qt::black}};
    auto mix=material::make(source,spec);
    if(mix.length()!=180||mix.baseline!=200||mix.rotations==0||mix.rotations==5)return 661;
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
        int key=db.addRun({a,b});
        if(db.read(key+1).title!="Panel 2")return 670;
    }catch(const QString &){return 671;}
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
        d->reject();
    });
    shop.rollProduction(shop.jobProfile(),{});
    if(!ok||shop.state()!=original)return 672;
}
