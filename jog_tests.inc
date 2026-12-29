{
    cutter::Jog move(420,230);
    if(!move.command().isEmpty()||move.stage({-1,0})||move.stage({0,9201}))return 620;
    if(!move.stage({16800,9200})||move.command()!="PU;PA;PU16800,9200;PU;")return 621;
    move.waiting=true;
    if(!move.command().isEmpty()||move.stage({}))return 622;
    move.acknowledge();
    if(!move.command().isEmpty()||!move.stage({})||move.command()!="PU;PA;PU0,0;PU;")return 623;
    auto p=window.profiles.current();p.speed=12;p.force=32;p.port.clear();
    auto cut=window.prepareArt(window.visibleArt(),{},230,false,0,false,0,false,&p);
    if(!cut.property("hpgl").toString().startsWith("IN;PA;VS12;FS32;PU"))return 624;
    auto penJob=window.prepareArt(window.visibleArt(),{},230,false,0,false,0,true,&p);
    if(!penJob.property("hpgl").toString().startsWith("IN;PA;PU"))return 625;
    cutter::JogPanel panel(p,420,230,&window);
    panel.show();app.processEvents();
    panel.step.setCurrentIndex(4);
    for(auto *b:panel.findChildren<QPushButton*>())
        if(b->text()=="Feed  +Y"||b->text()=="Right  +X")b->click();
    if(panel.send.isEnabled()||panel.link.isEnabled()||panel.jog.command()!="PU;PA;PU400,400;PU;")return 626;
    if(app.arguments().contains("--capture"))panel.grab().save("jog48.png");
    QMouseEvent click(QEvent::MouseButtonPress,panel.map.bed().center(),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(&panel.map,&click);
    if(panel.jog.target!=QPoint(8400,4600))return 829;
    panel.map.stage({9600,4800});
    if(panel.command()!="PU;PA;PU9600,4800;PU;")return 820;
    if(app.arguments().contains("--capture"))panel.grab().save("control54.png");
    panel.setBoundary(QRectF(25,35,320,145),230);
    app.processEvents();
    if(app.arguments().contains("--capture"))panel.grab().save("panel69.png");
    auto invoke=[&](int key){
        for(auto *binding:panel.findChildren<QShortcut*>()){
            if(binding->key()!=QKeySequence(Qt::ALT|key))continue;
            if(binding->autoRepeat())return false;
            binding->activated();return true;
        }
        return false;
    };
    if(!invoke(Qt::Key_0)||panel.step.currentData().toInt()!=1||!invoke(Qt::Key_Left)||
       panel.jog.target!=QPoint(9599,4800)||!invoke(Qt::Key_Right))return 1050;
    panel.feed.setValue(.025);panel.advance.click();
    if(panel.jog.target!=QPoint(0,1)||panel.rewind.isEnabled())return 1051;
    panel.map.stage({9600,4800});
    if(!invoke(Qt::Key_1)||!invoke(Qt::Key_Right)||panel.jog.target!=QPoint(9604,4800))return 861;
    if(!invoke(Qt::Key_4)||!invoke(Qt::Key_Up)||panel.jog.target!=QPoint(9604,8800))return 862;
    if(!invoke(Qt::Key_Up)||!panel.jog.target.isNull()||!panel.command().isEmpty())return 863;
    if(!invoke(Qt::Key_L)||panel.command()!="PU;"||panel.send.isEnabled()||panel.advance.isEnabled())return 864;
    panel.action.setCurrentIndex(cutter::JogPanel::Travel);
    panel.expand.click();app.processEvents();
    if(!panel.isFullScreen())return 865;
    panel.expand.click();app.processEvents();
    panel.action.setCurrentIndex(cutter::JogPanel::Tap);
    if(!panel.command().isEmpty()||panel.pad.isEnabled()||panel.map.isEnabled())return 821;
    panel.action.setCurrentIndex(cutter::JogPanel::Lift);
    if(panel.command()!="PU;"||!panel.jog.target.isNull())return 822;
    panel.action.setCurrentIndex(cutter::JogPanel::Settings);
    panel.speed.setValue(15);
    if(panel.command()!="VS15;FS32;"||panel.send.isEnabled())return 823;
    panel.profile.allowTap=true;
    panel.action.setCurrentIndex(cutter::JogPanel::Tap);
    if(panel.command()!="PD;PU;")return 824;
    panel.profile.delayMs=10;
    if(!panel.command().isEmpty())return 825;
    panel.profile.delayMs=0;
    panel.setBoundary(QRectF(25,35,320,145),230);
    panel.action.setCurrentIndex(cutter::JogPanel::Trace);
    if(panel.command()!="PU;PA;PU1000,2000;PU13800,2000;PU13800,7800;PU1000,7800;PU1000,2000;PU0,0;PU;"||
       panel.send.isEnabled()||panel.pad.isEnabled())return 712;
    app.processEvents();
    if(panel.pad.isVisible()||!panel.routeInfo.isVisible()||!panel.routeInfo.text().contains("Right 75.00"))return 715;
    if(app.arguments().contains("--capture"))panel.grab().save("dashboard61.png");
    panel.action.setCurrentIndex(cutter::JogPanel::Checkpoints);
    if(panel.stops.size()!=6||panel.stops.last()!=QPoint()||panel.command()!="PU;PA;PU1000,2000;PU;"||
       panel.pad.isVisible()||panel.send.isEnabled()||panel.feed.isEnabled())return 1052;
    panel.map.stage({1100,2100});
    if(panel.jog.target!=QPoint(1000,2000))return 1053;
    panel.setBoundary({},230);
    if(!panel.command().isEmpty()||!panel.stops.isEmpty())return 1054;
    panel.setBoundary(QRectF(25,35,320,145),230);
    panel.jog.confirmed=panel.jog.target={4800,800};
    panel.action.setCurrentIndex(cutter::JogPanel::Tracking);
    panel.feed.setValue(175);app.processEvents();
    if(panel.command()!="PU;PA;PU4800,7800;PU4800,800;PU;"||!panel.map.tracking||panel.pad.isVisible()||
       panel.advance.isEnabled()||panel.send.isEnabled()||panel.jog.target!=panel.jog.confirmed)return 903;
    if(app.arguments().contains("--capture"))panel.grab().save("tracking75.png");
    panel.feed.setValue(210);
    if(panel.command().isEmpty())return 904;
    panel.feed.setValue(210.1);
    if(!panel.command().isEmpty()||panel.map.tracking)return 905;
    panel.action.setCurrentIndex(cutter::JogPanel::Trace);
    for(auto box:{QRectF(),QRectF(-1,0,20,20),QRectF(0,0,421,1),QRectF(0,0,1,231)}){
        panel.setBoundary(box,230);
        if(!panel.command().isEmpty())return 713;
    }
    panel.profile.dmpl=true;panel.action.setCurrentIndex(cutter::JogPanel::Lift);
    if(!panel.command().isEmpty())return 826;
    panel.reject();
}
