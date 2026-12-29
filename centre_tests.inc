{
    window.newDocument();
    window.profiles=cutter::Profiles{};
    window.profileFile=scratch.filePath("centre.json");
    window.materialName.clear();window.defaultPasses=1;
    if(!window.storeBladeOffset(.25)||window.storeBladeOffset(2.5))return 231;
    cutter::Profiles saved;
    if(!saved.load(window.profileFile)||saved.current().offset!=.25)return 232;
    window.materialName="Gloss vinyl";window.materialSettings=window.profiles.current();
    if(!window.storeBladeOffset(.3)||window.profiles.current().offset!=.25||window.jobProfile().offset!=.3)return 233;
    QSettings savedMaterials(scratch.filePath("materials.ini"),QSettings::IniFormat);
    if(savedMaterials.value("Gloss vinyl/offset").toDouble()!=.3)return 234;
    QTimer::singleShot(80,&window,[&]{
        if(auto *dialog=qobject_cast<QDialog*>(app.activeModalWidget())){
            auto *starter=dialog->findChild<QComboBox*>("materialStarter");
            starter->setCurrentIndex(4);
            starter->activated(4);
            dialog->findChild<QPushButton*>("applyMaterial")->click();
        }
    });
    window.materials();
    if(window.materialName!="Cardstock"||window.defaultPasses!=2||window.jobProfile().offset!=.25)return 242;
    QTimer::singleShot(80,&window,[&]{
        if(auto *d=qobject_cast<QDialog*>(app.activeModalWidget())){
            auto *starter=d->findChild<QComboBox*>("materialStarter");
            starter->setCurrentIndex(5);starter->activated(5);
            d->findChild<QPushButton*>("applyMaterial")->click();
        }
    });
    window.materials();
    if(!window.materialFine()||window.defaultPasses!=1||window.jobProfile().force||window.jobProfile().speed)return 724;
    window.materialName="Gloss vinyl";window.materialSettings.offset=.3;window.defaultPasses=1;
    cutter::ConnectionWizard setup(saved.current(),&window);
    setup.show();app.processEvents();
    setup.port.clear();setup.next();
    if(setup.currentPage()==setup.diagnostics)return 235;
    setup.port.addItem("Sample port");setup.baud.setCurrentText("19200");setup.next();app.processEvents();
    if(setup.currentPage()!=setup.diagnostics||setup.draft.baud!=19200||setup.validateCurrentPage())return 236;
    setup.reject();
    auto job=js.evaluate("prepare([[[1,1],[10,1]],[[10,1],[10,10]]],30,30,1,0,false,false,40)");
    cutting::Plan order(job,30);
    cutting::Preview sim(order,30,false);
    sim.passes.setValue(2);sim.slider.setValue(10000);
    if(!sim.position.text().contains("Pass 2 of 2")||!sim.position.text().contains("Complete"))return 237;
    sim.passes.setValue(1);
    if(!sim.position.text().contains("Pass 1 of 1")||sim.slider.value()!=0)return 238;
    window.widthMM.setValue(420);window.heightMM.setValue(230);
    QPainterPath badge;
    badge.addRoundedRect(28,32,364,166,18,18);badge.addRoundedRect(36,40,348,150,12,12);
    QFont face("Arial");face.setPixelSize(56);face.setBold(true);
    QPainterPath title;title.addText(0,0,face,"OMEGA");
    title.translate(QPointF(210,98)-title.boundingRect().center());
    badge.addPath(title);
    QPainterPath sub;face.setPixelSize(16);face.setLetterSpacing(QFont::AbsoluteSpacing,4);
    sub.addText(0,0,face,"VINYL STUDIO");
    sub.translate(QPointF(210,146)-sub.boundingRect().center());badge.addPath(sub);
    window.add(badge,"Badge");window.commit();
    #include "plotter_tests.inc"
    #include "jog_tests.inc"
    #include "calibration_tests.inc"
    #include "console_tests.inc"
    auto checkCentre=[&](QString text,bool enabled){
        bool match=false,button=false;
        QTimer::singleShot(120,&window,[&]{
            if(auto *dialog=qobject_cast<QDialog*>(app.activeModalWidget())){
                for(auto *label:dialog->findChildren<QLabel*>())if(label->text().contains(text))match=true;
                for(auto *b:dialog->findChildren<QPushButton*>())if(b->text()=="Simulate and review..."&&b->isEnabled()==enabled)button=true;
                if(app.arguments().contains("--capture")&&text=="Geometry checked")dialog->grab().save("cutting-centre.png");
                if(text=="Geometry checked"){
                    auto *view=static_cast<consoleui::RollView*>(dialog->findChild<QGraphicsView*>("rollMap"));
                    auto *place=dialog->findChild<QCheckBox*>("placeAtTarget");
                    auto *margin=dialog->findChild<QDoubleSpinBox*>("clearance");
                    if(!view||!place||!margin){button=false;dialog->reject();return;}
                    auto *reach=dialog->findChild<QLabel*>("dashReach");
                    auto *duration=dialog->findChild<QLabel*>("dashTime");
                    auto *rate=dialog->findChild<QSpinBox*>("estimateRate");
                    if(!reach||!duration||!rate||reach->text().contains("—")){dialog->reject();return;}
                    QString area=reach->text(),time=duration->text();
                    rate->setValue(25);
                    if(area!=reach->text()||time==duration->text())button=false;
                    rate->setValue(100);
                    auto press=[&](QString text){
                        for(auto *b:dialog->findChildren<QPushButton*>())if(b->text()==text){b->click();return true;}
                        return false;
                    };
                    auto *position=dialog->findChild<QPushButton*>("positionTool");
                    auto &driver=window.profiles.list[window.profiles.active].driver;
                    const double limit=driver.maxWidth;
                    driver.maxWidth=100;view->stage({101,10});
                    if(!position||position->isEnabled())button=false;
                    driver.maxWidth=limit;view->stage({});
                    if(!position||!position->isEnabled())button=false;
                    if(!press("+X")||!press("+Y")||view->target!=QPointF(10,10))button=false;
                    if(!press("Origin")||!press("−X")||!view->target.isNull())button=false;
                    QMouseEvent click(QEvent::MouseButtonPress,view->mapFromScene(QPointF(32,195)),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
                    QApplication::sendEvent(view->viewport(),&click);
                    if(QLineF(view->target,QPointF(32,35)).length()>1)button=false;
                    view->stage({32,35});place->setChecked(true);margin->setValue(10);
                    app.processEvents();
                    if(app.arguments().contains("--capture"))dialog->grab().save("console50.png");
                    if(app.arguments().contains("--capture"))dialog->grab().save("dashboard79.png");
                    auto *tabs=dialog->findChild<QTabWidget*>("controlTabs");
                    if(!tabs){dialog->reject();return;}
                    tabs->setCurrentIndex(1);app.processEvents();
                    if(!dialog->findChild<QLabel*>("controlCapabilities")->text().contains("OA / OS")||
                        dialog->findChild<QLabel*>("controlQueue")->text().isEmpty())button=false;
                    if(app.arguments().contains("--capture"))dialog->grab().save("centre90.png");
                    tabs->setCurrentIndex(0);
                    auto *fine=dialog->findChild<QCheckBox*>("fineDetail");
                    if(!fine){button=false;dialog->reject();return;}
                    fine->setChecked(true);
                    margin->setValue(45);
                    if(!reach->text().contains("—")||!duration->text().contains("—"))button=false;
                    for(auto *b:dialog->findChildren<QPushButton*>())
                        if(b->text()=="Simulate and review..."&&b->isEnabled())button=false;
                    margin->setValue(10);
                    auto *tool=dialog->findChild<QComboBox*>("outputTool");
                    if(tool)tool->setCurrentIndex(1);
                    if(fine->isEnabled())button=false;
                    bool penReady=false;
                    for(auto *b:dialog->findChildren<QPushButton*>())
                        if(b->text()=="Review pen plot..."&&b->isEnabled())penReady=true;
                    button=button&&penReady;
                }
                dialog->reject();
            }
        });
        window.cuttingCentre();return match&&button;
    };
    if(!checkCentre("Geometry checked",true))return 239;
    window.add(badge,"Duplicate");window.commit();
    if(!checkCentre("Source contours",true))return 240;
    window.copies.setValue(10);
    if(!checkCentre("Output blocked",false))return 241;
}
