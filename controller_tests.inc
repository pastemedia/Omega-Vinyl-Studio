{
    {
        cutter::Profile p;
        for(int u:{10,40,100})for(int swapped:{0,1}){
          p.driver.resolution=u;p.driver.reverseY=true;p.driver.swapAxes=swapped;
          double seconds=0;
          for(int n=1;n<=8;n++){
            const auto data="IN;PA;"+QByteArray("PU400,400;PD2800,400;PD2800,1600;PD400,1600;PD400,400;PU;").repeated(n);
            spool::Job job{"Material check",p.driver.encode(data,100,60),p,100,60,n};
            auto path=job.inspect();auto bounds=path.boundingRect();cutter::RunInfo motion(path,100,60);
            if(60-bounds.top()!=40||motion.cut!=180*n||motion.lifts!=n||motion.seconds()<=seconds)return 958;
            seconds=motion.seconds();
          }
        }
    }
    cutter::Profile p;p.port="COM64";
    spool::Job sample64{"Shop lettering", "IN;PA;PU400,400;PD2800,400;PD2800,1600;PD400,1600;PD400,400;PU;",p,100,60,1};
    consoleui::RunSetup setup(sample64,1,nullptr);
    setup.ports.clear();setup.ports.addItem("COM64");setup.ports.setCurrentIndex(0);setup.refresh();
    if(setup.send.isEnabled()||!setup.tail.isEmpty()||setup.info.lifts!=1||setup.info.cut!=180)return 731;
    setup.ready.setChecked(true);
    if(!setup.send.isEnabled())return 732;
    setup.feed.setChecked(true);
    if(setup.ready.isChecked()||setup.tail!="PU;PA;PU400,2000;PU;"||setup.info.feed!=40)return 733;
    setup.extra.setValue(25);
    if(setup.ready.isEnabled()||!setup.tail.isEmpty())return 734;
    setup.extra.setValue(10);setup.show();app.processEvents();
    if(app.arguments().contains("--capture"))setup.grab().save("setup64.png");
    setup.ready.setChecked(true);
    setup.preset.setCurrentIndex(1);
    if(setup.ready.isChecked()||setup.block.value()!=32||setup.delay.value()!=20)return 761;
    setup.preset.setCurrentIndex(3);
    if(!setup.buffered()||setup.ready.isEnabled())return 762;
    app.processEvents();if(app.arguments().contains("--capture"))setup.grab().save("driver67.png");
    setup.verified.setChecked(true);setup.ready.setChecked(true);
    if(!setup.send.isEnabled())return 763;
    setup.block.setValue(64);
    if(setup.send.isEnabled())return 764;
    if(setup.bufferPolicy().batch||setup.reserve.value()!=8||setup.replyMs.value()!=1800)return 980;
    setup.delay.setValue(0);setup.ready.setChecked(true);setup.reserve.setValue(16);
    if(setup.send.isEnabled())return 981;
    setup.replyMs.setValue(2000);setup.ready.setChecked(true);setup.batch.click();
    if(setup.send.isEnabled()||!setup.bufferPolicy().batch||setup.bufferPolicy().reserve!=16)return 982;
    app.processEvents();if(app.arguments().contains("--capture"))setup.grab().save("settings92.png");
    setup.delay.setValue(2);
    if(setup.batch.isEnabled()||setup.bufferPolicy().batch)return 983;
    setup.preset.setCurrentIndex(0);
    if(setup.verified.isChecked()||setup.block.value()!=p.driver.block||setup.delay.value()!=p.delayMs)return 765;
    setup.ready.setChecked(true);
    setup.setOutput({plotout::Tcp,"127.0.0.1",9100});
    if(setup.ready.isChecked()||setup.send.isEnabled()||setup.preset.isEnabled()||!setup.ready.isEnabled())return 914;
    setup.ready.setChecked(true);
    if(!setup.send.isEnabled()||setup.buffered())return 915;
    setup.setOutput({});
    if(setup.ready.isChecked()||setup.send.isEnabled()||!setup.preset.isEnabled())return 916;
    setup.reject();
    sample64.profile.dmpl=true;
    consoleui::RunSetup dm(sample64,2,nullptr);
    if(dm.preset.count()!=3||dm.feed.isEnabled()||!dm.tail.isEmpty())return 735;
    QPainterPath design;
    QFont font("DejaVu Sans");font.setBold(true);font.setPixelSize(24);
    QPainterPath label;label.addText(QPointF(),font,"NORTH");
    label.translate(QPointF(61,32)-label.boundingRect().center());
    label.addRoundedRect(3,6,116,52,8,8);label.addRoundedRect(6,9,110,46,6,6);
    for(int row=0;row<3;++row)for(int col=0;col<3;++col){
        for(auto line:label.toSubpathPolygons())design.addPolygon(line.translated(12+col*126,24+row*62));
    }
    cutter::RunInfo info(design,400,230);
    info.feed=design.currentPosition().y()-12;
    cutter::TransferPanel panel(nullptr,"COM6","HP-GL",16000,"#24    /    Window graphics\nStudio cutter    /    9600 baud",&info);
    if(cutter::transferEta(100,0,300,false)!="Sampling"||cutter::transferEta(100,100,600,false)!="Complete"||
       cutter::transferEta(100,10,400,true)!="Paused"||!cutter::transferEta(100,50,10000,false).startsWith("00:00:10"))return 957;
    panel.report(9600,10000,false);
    if(!panel.remaining.text().contains("00:00:07")||panel.bar.value()!=9600)return 736;
    panel.report(9600,10000,true);
    if(!panel.remaining.text().contains("Paused"))return 737;
    panel.report(9600,10000,false);panel.show();app.processEvents();
    if(app.arguments().contains("--capture"))panel.grab().save("controller64.png");
    panel.report(10500,11000,false);
    panel.report(11200,12000,false);
    if(!panel.rate.text().contains("800 B/s"))return 969;
    panel.report(11700,13000,false);
    if(!panel.rate.text().contains("600 B/s"))return 970;
    if(app.arguments().contains("--capture"))panel.grab().save("transfer84.png");
    {
        cutter::BufferWindow window({8,800,true});
        QByteArray commands=QByteArray("PD800,800;").repeated(6);
        window.grant(28);
        if(window.take(commands,0,14)!=10||window.take(commands,10,14)!=10||!window.needsQuery())return 984;
        window.grant(120);
        for(int i=0;i<4;++i)if(window.take(commands,10*i,10)!=10)return 985;
        if(window.take(commands,40,10)||!window.needsQuery())return 986;
        window.grant(17);
        if(window.take(commands,0,10)||window.waitMs()!=80||window.waitMs()!=160)return 987;
        cutter::TransferReport stats;stats.policy={16,2000,true};stats.queries=43;stats.blocks=129;stats.waits=2;
        stats.sample(0,28);stats.sample(512,15);panel.showBuffer(stats,"Batch");app.processEvents();
        if(stats.freeMin||stats.peakMs!=28||!panel.buffer.text().contains("512 B"))return 988;
        if(app.arguments().contains("--capture"))panel.grab().save("transfer92.png");
    }
    panel.report(11700,13000,true);
    if(!panel.rate.text().contains("Paused"))return 971;
    panel.report(11700,13000,false);
    if(!panel.rate.text().contains("Sampling"))return 972;
    panel.report(11700,15000,false);
    if(!panel.rate.text().startsWith("RECENT   /   MEAN\n0 B/s"))return 973;
    panel.report(11900,19000,false);
    if(!panel.rate.text().contains("Sampling"))return 976;
    panel.reject();
    spool::Queue db(scratch.filePath("controller.sqlite"));
    int id=db.add(sample64);
    try{db.repeatCopies(id,3);return 738;}catch(const QString &){}
    db.start(id,sample64.profile);db.finish(id,spool::Sent);
    auto first=db.repeatLast(3);
    for(int i=0;i<3;++i){
        auto next=db.read(first+i);
        if(next.data!=sample64.data||!next.title.endsWith(QString("Copy %1 of 3").arg(i+1))||
           db.one("SELECT source FROM transfers WHERE id=?",{first+i}).value(0).toInt()!=id)return 739;
    }
}
