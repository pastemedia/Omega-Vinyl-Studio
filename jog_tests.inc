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
{
    QTemporaryDir prefs;
    if(!prefs.isValid())return 1420;
    auto p=window.profiles.current();p.name="Studio 01";p.port="COM32";p.speed=15;p.force=32;
    p.driver.swapAxes=true;p.driver.reverseX=true;
    cutter::JogPanel panel(p,420,230,&window);
    panel.presetFile=prefs.filePath("motion.ini");
    panel.show();app.processEvents();
    panel.jog.confirmed={4000,3200};panel.zero={2000,1200};
    panel.propose({4800,3600});panel.basis.setCurrentIndex(1);
    if(panel.x.value()!=70||panel.y.value()!=60||panel.command()!="PU;PA;PU3600,-4800;PU;")return 1421;
    panel.x.setValue(-10);panel.y.setValue(-5);
    if(panel.jog.target!=QPoint(1600,1000))return 1422;
    panel.basis.setCurrentIndex(2);
    if(panel.x.value()!=-60||panel.y.value()!=-55||panel.x.minimum()!=-100)return 1423;
    panel.x.setValue(3);panel.y.setValue(-4);
    if(!panel.code.text().contains("+X 317.000   +Y 154.000")||!panel.code.text().contains("5.000 mm"))return 1433;
    if(panel.motionMm()!=5||panel.command()!="PU;PA;PU3040,-4120;PU;")return 1424;
    panel.jog.waiting=true;panel.refresh();panel.ack.click();
    if(panel.verified!=1||panel.verifiedMm!=5||panel.x.value()!=0||panel.y.value()!=0)return 1425;
    auto configure=[&](bool load){
        bool applied=false;
        QTimer::singleShot(75,&panel,[&]{
            auto *d=qobject_cast<QDialog*>(app.activeModalWidget());
            if(!d)return;
            auto *inc=d->findChild<QSpinBox*>("jogSteps");
            auto *roll=d->findChild<QDoubleSpinBox*>("rollDistance");
            auto *save=d->findChild<QCheckBox*>();
            if(!inc||!roll||!save){d->reject();return;}
            if(load){
                for(auto *b:d->findChildren<QPushButton*>())if(b->text()=="Load saved values")b->click();
            }else{
                inc->setValue(7);roll->setValue(50.01);save->setChecked(true);
                if(app.arguments().contains("--capture"))d->grab().save("preset100.png");
            }
            applied=inc->value()==7;d->accept();
        });
        panel.setup.click();
        return applied;
    };
    if(!configure(false)||panel.step.currentData().toInt()!=7||panel.feed.value()!=50||!panel.command().isEmpty())return 1426;
    panel.step.setCurrentIndex(2);panel.feed.setValue(10);
    if(!configure(true)||panel.feed.value()!=50||panel.step.currentData().toInt()!=7)return 1427;
    auto key=panel.presetKey();panel.profile.port="COM31";
    if(key==panel.presetKey())return 1428;
    panel.profile.port=p.port;
    panel.rewind.click();
    if(panel.jog.target!=QPoint(4120,1040)||panel.send.isEnabled())return 1429;
    panel.setBoundary(QRectF(25,35,320,145),230);
    panel.propose(panel.jog.limit);
    if(!panel.code.text().contains("+X 0.000   +Y 0.000"))return 1434;
    panel.propose({9600,4800});app.processEvents();
    if(app.arguments().contains("--capture"))panel.grab().save("motion100.png");
    panel.action.setCurrentIndex(cutter::JogPanel::Tracking);
    if(panel.motionMm()!=100)return 1430;
    panel.jog.waiting=true;panel.refresh();panel.lockPanel.click();
    if(!panel.recovery||panel.link.isEnabled()||panel.jog.waiting||panel.basis.currentIndex()||
       !panel.zero.isNull()||!panel.jog.confirmed.isNull()||panel.send.isEnabled())return 1431;
    panel.inspected.setChecked(true);
    if(!panel.link.isEnabled()||panel.device.isOpen()||panel.send.isEnabled())return 1432;
    panel.reject();
}
