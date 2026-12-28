{
    using namespace batchtrace;
    auto base=scratch.filePath("batch");
    QDir().mkpath(base+"/repeat");
    QStringList files;
    QStringList names{"Mountain.png","Coral badge.png","Damaged, source.png","repeat/Mountain.png","Meridian.png","Garden.png"};
    for(int i=0;i<names.size();i++){
        auto path=base+"/"+names[i];files<<path;
        if(i==2){
            QFile invalid(path);
            if(!invalid.open(QIODevice::WriteOnly)||invalid.write("invalid")<0)return 530;
            continue;
        }
        QImage image(120,80,QImage::Format_ARGB32);image.fill(Qt::white);
        QPainter p(&image);p.setPen(Qt::NoPen);
        p.setBrush(QColor("#ebb646"));p.drawEllipse(76,9,26,26);
        p.setBrush(QColor(i%2?"#d45135":"#143b5b"));
        if(i%2)p.drawEllipse(23,12,53,54);
        else p.drawPolygon(QPolygonF({{8,61},{51,9},{91,61}}));
        p.setBrush(QColor("#07827a"));p.drawRoundedRect(8,65,104,8,3,3);
        p.end();
        if(!image.save(path))return 531;
    }
    auto config=base+"/queue.ini";
    Dialog queue(script(":/engine.js"),config,&window);
    queue.folder.setText(base);queue.addFiles(files);queue.addFiles(files);
    if(queue.jobs.size()!=files.size())return 532;
    queue.width.setValue(150);queue.colours.setValue(4);queue.savePreset("Layered logos");
    queue.mode.setCurrentIndex(Pen);queue.width.setValue(10);
    queue.restore("Layered logos");
    if(queue.profile().width!=150||queue.mode.currentIndex()!=Logo||!queue.passes.isEnabled())return 533;
    queue.show();app.processEvents();
    auto waitFor=[&](bool pause){
        QElapsedTimer clock;clock.start();
        while(queue.active&&!(pause&&queue.paused&&queue.jobs[queue.cursor].state==Waiting)&&clock.elapsed()<10000){
            app.processEvents();QThread::msleep(3);
        }
        return pause?queue.active&&queue.paused&&queue.jobs[queue.cursor].state==Waiting:!queue.active;
    };
    queue.begin();queue.pause.click();
    if(!waitFor(true)||queue.cursor!=1||queue.jobs[0].state!=Done||queue.start.isEnabled())return 534;
    queue.pause.click();
    if(!waitFor(false)||queue.progress.value()!=6||!queue.reportOk||!queue.retry.isEnabled())return 535;
    if(queue.jobs[2].state!=Failed||queue.jobs[3].state!=Done||queue.jobs[0].output.folder==queue.jobs[3].output.folder)return 536;
    auto first=queue.root;
    for(auto &j:queue.jobs){
        if(j.state==Failed)continue;
        QDir dir(first+"/"+j.output.folder);
        if(j.output.colours!=3||dir.entryList({"*.svg"},QDir::Files).size()!=4)return 537;
        QFile svg(dir.filePath("all-colours.svg"));
        if(!svg.open(QIODevice::ReadOnly)||!svg.readAll().contains("viewBox=\"0 0 150 100\""))return 538;
    }
    QFile reportFile(first+"/report.csv");
    if(!reportFile.open(QIODevice::ReadOnly)||!reportFile.readAll().contains("Damaged, source.png\",Failed"))return 539;
    app.processEvents();
    if(app.arguments().contains("--capture"))queue.grab().save("batch-studio.png");
    if(!QImage(files.first()).save(files[2]))return 540;
    queue.mode.setCurrentIndex(Mono);queue.begin(true);
    if(!waitFor(false)||queue.jobs.size()!=1||queue.jobs.first().state!=Done||first==queue.root||
       !QFileInfo::exists(queue.root+"/"+queue.jobs.first().output.folder+"/artwork.svg"))return 541;
    queue.addFiles(files);queue.begin();queue.stop.click();
    if(!waitFor(false)||queue.jobs[0].state!=Done||queue.jobs[1].state!=Cancelled||
       !QFileInfo::exists(first+"/report.csv")||!queue.reportOk)return 542;
    queue.hide();
}
