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
    panel.reject();
}
