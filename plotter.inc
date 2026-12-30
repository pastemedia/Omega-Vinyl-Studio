void checkTravel(QWidget *owner,const cutting::Plan &plan,double width,int passes,cutter::Profile profile){
    cutting::TravelCheck check(plan,width,passes);
    check.route=profile.driver.encode(check.route,width,plan.height);
    check.frame=profile.driver.encode(check.frame,width,plan.height);
    if(!check.valid())return warn("Travel check blocked. Check the route, media size and pass count.");
    QDialog dialog(owner);
    dialog.setWindowTitle("Plotter control   /   Tool-up motion");
    QVBoxLayout layout(&dialog);
    auto note=[&](QString text){
        auto *label=new QLabel(text);
        label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setFixedWidth(470);
        layout.addWidget(label);return label;
    };
    note("MACHINE CHECK     /     "+profile.language()+"     /     "+profile.driver.description())->setStyleSheet("background:#18364d;color:white;padding:12px;font-weight:bold");
    auto *endpoint=note({});
    plotout::Destination destination;
    auto showEndpoint=[&]{
        if(destination.kind!=plotout::Serial)
            endpoint->setText(profile.name+"   /   "+destination.label()+"   /   RAW output");
        else if(profile.serialPending)
            endpoint->setText(profile.name+"   /   USB serial inactive — choose Output for LAN / RAW or export file");
        else
            endpoint->setText(QString("%1   /   %2   /   %3 baud   /   Flow %4").arg(profile.name,profile.port.isEmpty()?"Choose port at send":profile.port)
                .arg(profile.baud).arg(cutter::flows().at(profile.flow)));
    };
    showEndpoint();
    auto mm=[](int v){return QString::number(v/40.,'f',3);};
    note(QString("Sheet limits of the route before device rounding\nX     %1 to %2 mm\nY     %3 to %4 mm")
         .arg(mm(check.low.x()),mm(check.high.x()),mm(check.low.y()),mm(check.high.y())))
         ->setStyleSheet("background:#e3f3f1;color:#085c58;padding:10px;font-weight:bold");
    QComboBox mode;
    mode.addItems({"Frame job boundary","Dry run full route"});
    layout.addWidget(&mode);
    auto *detail=note({});
    auto bytes=[&]()->const QByteArray &{return mode.currentIndex()?check.route:check.frame;};
    auto payload=[&]{return profile.wire(bytes());};
    auto refresh=[&]{
        QString action=mode.currentIndex()?QString("Follow %1 points in the current sequence. Each path runs %2.").arg(check.count).arg(passes==1?QString("once"):QString("%1 times").arg(passes)):
            QString("Trace the outer rectangle of the tool path once.");
        detail->setText(action+" Return to X0 Y0. Device travel speed. "+QString::number(payload().size())+" bytes.");
    };
    connect(&mode,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,refresh);refresh();
    note("Remove the blade or pen first. Verify the machine is idle, the origin is set and the rollers and media have clearance. Initialisation can reset device settings. Wait for motion to finish before sending another job.")
        ->setStyleSheet("background:#fff0da;color:#783b12;padding:10px;");
    QDialogButtonBox bar(QDialogButtonBox::Close);
    auto *outputButton=bar.addButton("Output...",QDialogButtonBox::ActionRole);
    auto *saveFile=bar.addButton(profile.dmpl?"Export check DMPL...":"Export check PLT...",QDialogButtonBox::ActionRole);
    auto *send=bar.addButton("Send motion...",QDialogButtonBox::ActionRole);
    layout.addWidget(&bar);
    connect(&bar,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(outputButton,&QPushButton::clicked,&dialog,[&]{
        auto initial=destination.kind==plotout::Serial&&profile.serialPending?plotout::Destination{plotout::Tcp,{},0}:destination;
        plotout::Selector selector(&dialog,spool::destinationKey(profile),profile.language(),initial,profile.isArc());
        if(selector.exec()==QDialog::Accepted){destination=selector.destination();showEndpoint();}
    });
    connect(saveFile,&QPushButton::clicked,&dialog,[&]{
        auto file=QFileDialog::getSaveFileName(&dialog,"Save tool-up check",profile.outputName(mode.currentIndex()?"dry-run.plt":"frame.plt"),profile.filter());
        if(!file.isEmpty()&&(payload().isEmpty()||!save(file,payload())))warn("Could not save travel check.");
    });
    connect(send,&QPushButton::clicked,&dialog,&QDialog::accept);
    if(dialog.exec()==QDialog::Accepted)
        transmit(bytes(),profile,false,passes,nullptr,0,false,mode.currentText(),false,false,destination);
}
