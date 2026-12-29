{
    Studio station;station.recovery=scratch.filePath("compat/document");QDir().mkpath(QFileInfo(station.recovery).absolutePath());
    station.profileFile=scratch.filePath("compat/drivers.json");station.profiles=cutter::Profiles{};
    station.calibrationLog("Measured 100 mm");
    if(station.calibrationLog({},true).size()!=1)return 727;
    if(!cutter::dmpl2("IN;PA;PU1,2;PD2,3;PU;PD4,5;PU;").isEmpty()||
       !cutter::dmpl2("IN;PA;PU1,2;PD2,3;PU3,4;PU;").isEmpty())return 728;
    bool checked=false;
    QTimer::singleShot(100,&station,[&]{
        auto *d=qobject_cast<QDialog*>(app.activeModalWidget());if(!d)return;
        auto combo=[&](QString id){return d->findChild<QComboBox*>("compat"+id);};
        auto *create=d->findChild<QPushButton*>("compatCreate");
        auto *confirm=d->findChild<QCheckBox*>("compatConfirm");
        auto *sample=d->findChild<QLabel*>("compatSample");
        combo("Maker")->setCurrentText("Graphtec");
        combo("Language")->setCurrentIndex(3);combo("Units")->setCurrentIndex(4);
        combo("Baud")->setCurrentText("9600");combo("Flow")->setCurrentIndex(0);
        checked=!create->isEnabled()&&!confirm->isEnabled()&&sample->text().contains("Unsupported");
        combo("Language")->setCurrentIndex(2);
        checked=checked&&sample->text().contains("U400,200");
        confirm->setChecked(true);combo("Language")->setCurrentIndex(1);
        checked=checked&&!create->isEnabled()&&sample->text().contains("PU400,200;");
        app.processEvents();
        if(app.arguments().contains("--capture"))d->grab().save("compat63.png");
        confirm->setChecked(true);create->click();
        checked=checked&&!create->isEnabled()&&sample->text().contains("saved and active");d->reject();
    });
    station.compatibilityCentre();
    cutter::Profiles saved;
    if(!checked||!saved.load(station.profileFile)||saved.list.size()!=2||saved.active!=1)return 729;
    auto p=saved.current();
    if(p.maker!="Graphtec"||p.dmpl||p.speed||p.force||p.allowTap||!p.port.isEmpty()||
       !station.calibrationLog({},true).isEmpty()||station.calibrationLog().isEmpty())return 730;
}
