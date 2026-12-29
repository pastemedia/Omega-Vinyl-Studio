void welcome(bool startup=false){
    QSettings settings(uiFile(),QSettings::IniFormat);
    QDialog dialog(this);dialog.setWindowTitle("Welcome to Omega Vinyl Studio");dialog.resize(790,470);
    QGridLayout layout(&dialog);layout.setContentsMargins(0,0,0,0);layout.setSpacing(0);
    auto *intro=new QWidget;intro->setObjectName("intro");
    auto *actions=new QVBoxLayout(intro);actions->setContentsMargins(25,26,25,26);actions->setSpacing(9);
    auto *logo=new QLabel;logo->setPixmap(QPixmap(":/branding/omega.png").scaled(58,58,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    actions->addWidget(logo);
    auto *heading=new QLabel("Omega Vinyl Studio");heading->setStyleSheet("font-size:23px;font-weight:bold;color:white;");
    actions->addWidget(heading);actions->addWidget(new QLabel("DESKTOP    /    VERSION 10.2.1"));actions->addSpacing(16);
    int choice=0;
    auto button=[&](QString name,QString icon,int action){
        auto *b=new QPushButton(commandIcon(icon),name);b->setAutoDefault(false);
        if(action==1)b->setObjectName("start");
        actions->addWidget(b);connect(b,&QPushButton::clicked,&dialog,[&,action]{choice=action;dialog.accept();});
    };
    button("New design","New",1);button("Open project...","Open",2);button("Import and trace...","Trace",3);
    button("Project library...","Production",4);button("Cutting Manager...","Cut",5);
    actions->addStretch();layout.addWidget(intro,0,0);
    auto *panel=new QWidget;panel->setObjectName("recentPanel");
    auto *list=new QVBoxLayout(panel);list->setContentsMargins(22,22,22,20);
    auto *label=new QLabel("Recent projects");label->setStyleSheet("font-size:18px;font-weight:bold;");list->addWidget(label);
    auto *files=new QListWidget;files->setIconSize({95,59});files->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    for(auto file:settings.value("recent").toStringList()){
        QPixmap icon;
        icon.loadFromData(settings.value("icons/"+QString::fromLatin1(file.toUtf8().toBase64(QByteArray::Base64UrlEncoding))).toByteArray());
        auto *item=new QListWidgetItem(QIcon(icon),QFileInfo(file).fileName(),files);
        item->setData(Qt::UserRole,file);item->setToolTip(file);
    }
    QString file;
    auto open=[&](QListWidgetItem *row){file=row->data(Qt::UserRole).toString();choice=2;dialog.accept();};
    connect(files,&QListWidget::itemActivated,&dialog,open);
    connect(files,&QListWidget::itemClicked,&dialog,open);
    if(!files->count()){
        auto *tips=new QLabel("Start with a blank sheet, open a project or trace a logo.\n\nSaved projects will appear here.");
        tips->setWordWrap(true);list->addWidget(tips,1);files->hide();files->setParent(panel);
    }else list->addWidget(files,1);
    auto *footer=new QHBoxLayout;auto *show=new QCheckBox("Show at startup");
    show->setChecked(settings.value("welcome",true).toBool());footer->addWidget(show);footer->addStretch();
    auto *close=new QPushButton("Continue");connect(close,&QPushButton::clicked,&dialog,&QDialog::reject);
    footer->addWidget(close);list->addLayout(footer);layout.addWidget(panel,0,1);layout.setColumnStretch(1,1);
    dialog.setStyleSheet(QString(R"(
        QWidget#intro {background:#132b44;}
        QWidget#intro QLabel {color:#78e2cc;font-weight:bold;}
        QWidget#intro QPushButton {color:white;text-align:left;background:#21415e;border:0;padding:10px 15px;}
        QWidget#intro QPushButton#start {background:#087d77;}
        QWidget#intro QPushButton:hover {background:#076766;}
        QWidget#recentPanel, QWidget#recentPanel QLabel, QWidget#recentPanel QCheckBox, QListWidget {
            background:%1;color:%2;border:0;
        }
        QListWidget::item {padding:7px;border-bottom:1px solid #829aad;}
        QListWidget::item:hover,QListWidget::item:selected {background:#087d77;color:white;}
    )").arg(view.dark?"#20364c":"#f4f8fb",view.dark?"#eff7ff":"#1c3851"));
    dialog.exec();
    if(!testingUI())settings.setValue("welcome",show->isChecked());
    if(choice==1){switchWorkspace(0);if(!startup)newDocument();}
    if(choice==2){
        if(file.isEmpty())file=QFileDialog::getOpenFileName(this,"Open project",{},"Project (*.cutproj)");
        if(!file.isEmpty())newDocument(file);
    }
    if(choice==3){switchWorkspace(1);importArt();}
    if(choice==4)projectLibrary();
    if(choice==5){switchWorkspace(2);cuttingManager(this);}
}
