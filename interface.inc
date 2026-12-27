QMap<QString,QAction*> commands;
QMap<QString,QKeySequence> originalKeys;
QString lightStyle;
Navigator *navigator=nullptr;
QLabel *zoomReadout=nullptr;

void installNavigator(){
    auto *dock=new QDockWidget("Navigator",this);dock->setObjectName("navigator");
    auto *panel=new QWidget;auto *layout=new QVBoxLayout(panel);layout->setContentsMargins(6,4,6,4);
    navigator=new Navigator(view);layout->addWidget(navigator,1);
    auto *row=new QHBoxLayout;
    auto button=[&](QString title,auto fn){
        auto *tool=new QToolButton;tool->setText(title);row->addWidget(tool);
        connect(tool,&QToolButton::clicked,this,fn);
    };
    auto zoom=[this](double factor){
        double scale=view.transform().m11()*factor;
        if(scale>.001&&scale<150)view.scale(factor,factor);
    };
    button("-",[zoom]{zoom(.8);});
    zoomReadout=new QLabel;zoomReadout->setAlignment(Qt::AlignCenter);row->addWidget(zoomReadout,1);
    button("+",[zoom]{zoom(1.25);});
    button("Fit",[this]{view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);});
    layout->addLayout(row);dock->setWidget(panel);
    addDockWidget(Qt::RightDockWidgetArea,dock);
    view.onPaint=[this]{
        navigator->viewport()->update();
        auto text=QString::number(view.transform().m11()*100,'f',1)+"%";
        if(zoomReadout->text()!=text)zoomReadout->setText(text);
    };
}

void setDark(bool dark){
    view.dark=dark;
    QString style=lightStyle;
    if(dark)style+=R"(
        QMainWindow, QDockWidget, QToolBar, QStatusBar, QMenuBar, QMenu,
        QDockWidget QWidget#inspector, QDockWidget QScrollArea, QDockWidget QScrollArea > QWidget > QWidget {
            background:#19283a;color:#e4eff8;
        }
        QDockWidget::title {background:#101d2d;color:#7ae8d2;}
        QDockWidget QLabel, QDockWidget QCheckBox, QToolBar QLabel, QToolBar QToolButton,
        QStatusBar QLabel, QTabBar, QMainWindow > QWidget > QToolButton {color:#dbe9fa;}
        QDockWidget QLabel#section {color:#68e1cc;}
        QDockWidget QDoubleSpinBox, QDockWidget QSpinBox, QDockWidget QListWidget,
        QDockWidget QPushButton, QDockWidget QToolButton, QToolBar QComboBox {
            background:#293c53;border:1px solid #435974;color:#f0f6fc;
        }
        QDockWidget QLineEdit {color:#f0f6fc;}
        QTabBar::tab {background:#23384e;color:#b9cada;}
        QTabBar::tab:selected {background:#304c67;color:white;border-bottom:3px solid #47d8bf;}
        QToolBar QToolButton:hover,QDockWidget QPushButton:hover,QMenu::item:selected,QMenuBar::item:selected {
            background:#33536e;color:white;
        }
        QMenu QToolButton {color:#edf4ff;}
    )";
    setStyleSheet(style);
    for(auto *bar:findChildren<QToolBar*>())if(bar->windowTitle()=="Artwork")artIcons(bar,dark);
    view.viewport()->update();
}
void keyEditor(){
    QDialog dialog(this);dialog.setWindowTitle("Keyboard shortcuts");dialog.resize(510,530);
    QVBoxLayout layout(&dialog);
    layout.addWidget(new QLabel("Choose a command and press its new shortcut. Empty keys disable it."));
    QTableWidget table(commands.size(),2);layout.addWidget(&table);
    table.setHorizontalHeaderLabels({"Command","Shortcut"});table.verticalHeader()->hide();
    table.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table.setEditTriggers(QAbstractItemView::NoEditTriggers);
    QMap<QString,QKeySequenceEdit*> edits;
    int row=0;
    for(auto i=commands.cbegin();i!=commands.cend();++i){
        table.setItem(row,0,new QTableWidgetItem(i.key()));
        auto *edit=new QKeySequenceEdit(i.value()->shortcut());
        edits.insert(i.key(),edit);table.setCellWidget(row++,1,edit);
    }
    QLabel error;error.setWordWrap(true);layout.addWidget(&error);
    QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel|QDialogButtonBox::RestoreDefaults);
    layout.addWidget(&buttons);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons.button(QDialogButtonBox::RestoreDefaults),&QPushButton::clicked,&dialog,[&]{
        for(auto name:edits.keys())edits[name]->setKeySequence(originalKeys[name]);
    });
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        QMap<QString,QKeySequence> draft;
        for(auto name:edits.keys()){
            auto key=edits[name]->keySequence();
            if(!key.isEmpty())for(auto other:draft.keys()){
                if(draft[other].isEmpty())continue;
                if(key.matches(draft[other])!=QKeySequence::NoMatch||draft[other].matches(key)!=QKeySequence::NoMatch){
                    error.setText("Shortcut conflict between "+name+" and "+other);return;
                }
            }
            draft[name]=key;
        }
        QSettings settings(uiFile(),QSettings::IniFormat);
        for(auto name:draft.keys())settings.setValue("keys/"+name,draft[name].toString(QKeySequence::PortableText));
        settings.sync();
        if(settings.status()!=QSettings::NoError){error.setText("Cannot save shortcuts.");return;}
        for(auto name:draft.keys())commands[name]->setShortcut(draft[name]);
        dialog.accept();
    });
    dialog.exec();
}
void installInterface(){
    auto *menu=menuBar()->addMenu("&View");
    auto *dark=menu->addAction("Dark theme");dark->setCheckable(true);
    QSettings settings(uiFile(),QSettings::IniFormat);
    dark->setChecked(!testingUI()&&settings.value("dark",false).toBool());
    connect(dark,&QAction::toggled,this,[this](bool on){
        setDark(on);QSettings prefs(uiFile(),QSettings::IniFormat);prefs.setValue("dark",on);
    });
    auto *full=menu->addAction("Full screen");full->setShortcut(QKeySequence("F11"));full->setCheckable(true);
    connect(full,&QAction::toggled,this,[this](bool enabled){
        if(enabled){normalState=windowState();showFullScreen();}
        else setWindowState(normalState);
    });
    menu->addAction("Customise shortcuts...",this,[this]{keyEditor();});
    for(auto *action:findChildren<QAction*>()){
        if(action->shortcut().isEmpty()||action->text().isEmpty())continue;
        QString name=action->text();
        commands[name]=action;originalKeys[name]=action->shortcut();
        if(!testingUI()&&settings.contains("keys/"+name))
            action->setShortcut(QKeySequence::fromString(settings.value("keys/"+name).toString(),QKeySequence::PortableText));
    }
    setDark(dark->isChecked());
}
Qt::WindowStates normalState;
