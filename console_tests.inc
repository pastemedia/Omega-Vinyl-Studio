{
    auto art=window.visibleArt();
    QPainterPath dot;dot.addRect(100,100,4,4);art.append({dot,Qt::red});
    auto moved=consoleui::placed(art,230,{30,40});
    if(moved.first().path.boundingRect()!=QRectF(30,24,364,166)||
       moved.last().path.boundingRect().topLeft()!=QPointF(102,92)||
       art.first().path.boundingRect().left()!=28)return 651;
    for(int i=0;i<3;++i){
        auto pattern=js.globalObject().property("testPattern").call({100,100,js.toScriptValue(window.jobProfile().options()),i});
        if(pattern.isError()||cutting::Plan(pattern,100).paths.size()!=(i==2?1:2))return 652;
    }
    try{
        cutter::Profile p;p.port="COM6";p.driver={100,64,true,true,false};
        auto bytes=p.driver.encode("IN;PA;PU400,200;PD800,1000;PD600,600;PU;",100,50);
        spool::Job plot{"Advance test",bytes,p,100,50,1};
        if(!consoleui::fits(plot,5)||consoleui::fits(plot,5.1))return 653;
        consoleui::Advance feed(plot,10);
        if(feed.bytes!="PU;PA;PU3500,-1500;PU;"||feed.endY!=15||feed.targetY!=35||
           !consoleui::Advance(plot,26).bytes.isEmpty())return 654;
        spool::Queue db(scratch.filePath("console.sqlite"));
        auto id=db.add(plot);
        try{db.repeatLast();return 655;}catch(const QString &){}
        db.start(id,p);db.finish(id,spool::Sent);
        auto again=db.repeatLast();
        if(db.read(again).data!=bytes||db.one("SELECT state FROM transfers WHERE id=?",{again}).value(0).toInt()!=spool::Waiting)return 656;
    }catch(const QString &){return 657;}
}
