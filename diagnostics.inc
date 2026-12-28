void diagnostics(){
    const auto p=profiles.current();
    QDialog dialog(this);dialog.setWindowTitle("Plotter diagnostics   /   Omega Vinyl Studio");
    dialog.resize(835,585);
    QVBoxLayout layout(&dialog);
    QLabel title;title.setTextFormat(Qt::PlainText);title.setWordWrap(true);
    title.setText("PLOTTER DIAGNOSTICS     /     "+p.language()+"     /     "+p.name+
                  "\n"+(p.model.isEmpty()?QString("Model unspecified"):p.model)+"     /     "+p.driver.description());
    title.setStyleSheet("background:#19334c;color:white;padding:14px;font-weight:bold;");layout.addWidget(&title);
    QComboBox ports;QPushButton refresh("Refresh ports"),probe("Check access...");
    ports.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);ports.setMinimumContentsLength(20);
    QHBoxLayout row;row.addWidget(&ports,1);row.addWidget(&refresh);row.addWidget(&probe);layout.addLayout(&row);
    QLabel status;status.setWordWrap(true);status.setTextFormat(Qt::PlainText);
    status.setStyleSheet("background:#fff0da;color:#783b12;padding:10px;");layout.addWidget(&status);
    QTabWidget tabs;layout.addWidget(&tabs,1);
    QPlainTextEdit report,history,commands;
    for(auto *box:{&report,&history,&commands}){
        box->setReadOnly(true);box->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        box->setStyleSheet("background:#f5f8fb;color:#16344b;padding:8px;");
    }
    tabs.addTab(&report,"Compatibility report");tabs.addTab(&commands,"Test commands");tabs.addTab(&history,"Session log");
    history.setPlainText(cutter::commandLog().isEmpty()?"No serial transfers in this session.":cutter::commandLog().join("\n\n"));
    report.setStyleSheet("background:#f5f8fb;color:#16344b;padding:10px;font-family:Consolas,monospace;");
    QComboBox pattern;pattern.addItems({"Square and triangle","Circle and diamond","Corner ladder","Axis steps","Diagonal cross"});
    QPushButton review("Preview test..."),calibration("Calibrate travel..."),clear("Clear log"),saveReport("Save report..."),close("Close");
    QHBoxLayout footer;footer.addWidget(&pattern);footer.addWidget(&review);footer.addWidget(&calibration);
    footer.addStretch();footer.addWidget(&clear);footer.addWidget(&saveReport);footer.addWidget(&close);layout.addLayout(&footer);
    for(auto *b:{&review,&calibration,&clear,&saveReport,&close,&probe,&refresh})b->setAutoDefault(false);
    QJSValue test;
    QString access;
    auto update=[&]{
        const QString port=ports.currentData().toString();
        const bool available=!port.isEmpty();
        probe.setEnabled(available);
        QString text=QString("Profile   %1\nModel     %2\nOutput    %3\nMapping   %4\n")
            .arg(p.name,p.model.isEmpty()?"Unspecified":p.model,p.language(),p.driver.description());
        text+=QString("Serial    %1 baud, 8N1, %2 flow control\nTiming    %3 byte blocks, %4 ms command delay, %5 s stall timeout\n")
            .arg(p.baud).arg(cutter::flows().at(p.flow)).arg(p.driver.block).arg(p.delayMs).arg(p.timeout);
        text+="Saved     "+(p.port.isEmpty()?QString("Choose at send"):p.port)+"\n";
        text+="Inspect   "+(available?ports.currentText():QString("No port selected"))+"\n";
        if(available)text+=ports.currentData(Qt::UserRole+1).toString()+"\n";
        auto result=!access.isEmpty()?access:available?QString("Access untested. Check with the machine idle."):
            ports.count()>1?QString("Select a listed port to inspect. Save permanent changes in Connection wizard."):
            QString("No serial ports detected. Check the cable, USB serial driver and Device Manager, then refresh.");
        status.setStyleSheet(available&&access.startsWith("Port opened")?
            "background:#e3f3f1;color:#085c58;padding:10px;":"background:#fff0da;color:#783b12;padding:10px;");
        status.setText(result);
        text+="Access    "+result+"\n\n";
        test=js.globalObject().property("testPattern").call({widthMM.value(),heightMM.value(),js.toScriptValue(p.options()),pattern.currentIndex()});
        auto bytes=test.isError()?QByteArray():p.wire(p.driver.encode(cutting::Plan(test,heightMM.value()).output(1),widthMM.value(),heightMM.value()));
        review.setEnabled(!bytes.isEmpty());
        auto label=pattern.currentText()+"   /   "+QString::number(bytes.size())+" bytes";
        commands.setPlainText(bytes.isEmpty()?"Pattern exceeds the sheet or profile limits.":label+"\n\n"+QString::fromLatin1(bytes));
        text+="Pattern   "+label+"\n";
        text+=bytes.isEmpty()?"Encoding blocked. Check sheet size and settings.\n":"Encoding passed locally. No physical test results recorded.\n";
        text+="\nPort access cannot verify protocol, scaling, axis direction or mechanical readiness.\n"
              "Use Connection wizard to save a port. Remove the tool before a travel check.";
        if(p.dmpl)text+="\nDMPL mode 2 uses device speed and force. Manual jog and advance require HP-GL.";
        report.setPlainText(text);
    };
    auto scan=[&]{
        QSignalBlocker guard(ports);
        auto selected=ports.currentData().toString();if(selected.isEmpty())selected=p.port;
        access.clear();ports.clear();
        ports.addItem("Select a port to inspect",QString());
        for(const auto &info:QSerialPortInfo::availablePorts()){
            ports.addItem(info.portName()+"   "+info.description(),info.portName());
            auto usb=[](quint16 n){return QString::number(n,16).rightJustified(4,'0').toUpper();};
            QString detail="Device    "+info.systemLocation()+"   "+info.manufacturer();
            if(info.hasVendorIdentifier())detail+="   VID "+usb(info.vendorIdentifier());
            if(info.hasProductIdentifier())detail+="   PID "+usb(info.productIdentifier());
            if(!info.serialNumber().isEmpty())detail+="   S/N "+info.serialNumber();
            ports.setItemData(ports.count()-1,detail,Qt::UserRole+1);
        }
        ports.setCurrentIndex(qMax(0,ports.findData(selected)));update();
    };
    connect(&ports,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[&]{access.clear();update();});
    connect(&pattern,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[&]{update();tabs.setCurrentIndex(1);});
    connect(&refresh,&QPushButton::clicked,&dialog,scan);
    connect(&probe,&QPushButton::clicked,&dialog,[&]{
        if(QMessageBox::question(&dialog,"Check port access","Opening the port can toggle control lines. Confirm the machine is idle and safe. Open and close without sending any commands?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        QSerialPort device;auto error=cutter::openPort(device,ports.currentData().toString(),p);
        if(device.isOpen())device.close();
        access=error.isEmpty()?"Port opened and closed. No commands sent.":error+" Close other applications using the port.";
        update();
    });
    connect(&review,&QPushButton::clicked,&dialog,[&]{
        auto output=p;
        if(!ports.currentData().toString().isEmpty())output.port=ports.currentData().toString();
        showJob(test,true,{},heightMM.value(),"diagnostic.plt",0,false,&output,false,pattern.currentText());
        history.setPlainText(cutter::commandLog().join("\n\n"));
    });
    connect(&calibration,&QPushButton::clicked,&dialog,[&]{dialog.accept();});
    connect(&clear,&QPushButton::clicked,&dialog,[&]{cutter::commandLog().clear();history.clear();});
    connect(&saveReport,&QPushButton::clicked,&dialog,[&]{
        auto file=QFileDialog::getSaveFileName(&dialog,"Save compatibility report","cutter-report.txt","Text (*.txt)");
        if(!file.isEmpty()&&!save(file,("Omega Vinyl Studio   /   "+QDateTime::currentDateTime().toString(Qt::ISODate)+"\n"+report.toPlainText()).toUtf8()))warn("Cannot save the report.");
    });
    connect(&close,&QPushButton::clicked,&dialog,&QDialog::reject);
    scan();
    if(dialog.exec()==QDialog::Accepted)calibrate();
}
