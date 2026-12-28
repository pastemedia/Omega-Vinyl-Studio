{
    auto old=window.profiles.current();
    window.profiles.list[0].speed=18;window.profiles.list[0].force=45;
    bool weedBefore=window.weed.isChecked();
    window.weed.setChecked(true);
    auto pen=window.prepareArt(window.visibleArt(),{},230,false,0,false,0,true);
    window.weed.setChecked(weedBefore);window.profiles.list[0]=old;
    cutting::Plan plot(pen,230);
    if(plot.header!="IN;PA;"||plot.paths.isEmpty()||!plot.paths.first().nominal.isEmpty())return 610;
    for(auto &part:plot.paths)if(part.kind!="Art")return 611;
    auto result=window.js.evaluate("prepare([[[10,20],[30,40]]],100,100,1,0,false,false,40,null,{speed:8,force:15,scaleX:1.05})");
    cutting::Plan line(result,100);
    cutting::TravelCheck check(line,100,2);
    if(!check.valid()||check.route!="IN;PA;PU;PU420,3200;PU1260,2400;PU420,3200;PU1260,2400;PU0,0;PU;"||
       check.frame!="IN;PA;PU;PU420,2400;PU1260,2400;PU1260,3200;PU420,3200;PU420,2400;PU0,0;PU;")return 612;
    if(cutting::TravelCheck(line,30,1).valid()||cutting::TravelCheck(line,100,9).valid())return 613;
    line.paths[0].points[0].setX(-1);
    if(cutting::TravelCheck(line,100,1).valid())return 614;
    bool reviewed=false;
    QTimer::singleShot(100,&window,[&]{
        if(auto *d=qobject_cast<QDialog*>(app.activeModalWidget())){
            if(auto *mode=d->findChild<QComboBox*>()){
                mode->setCurrentIndex(1);
                reviewed=mode->currentText()=="Dry run full route";
                if(app.arguments().contains("--capture"))d->grab().save("plotter47.png");
            }
            d->reject();
        }
    });
    window.checkTravel(&window,plot,420,1,window.penProfile());
    if(!reviewed)return 615;
}
