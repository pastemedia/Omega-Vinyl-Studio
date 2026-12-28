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

#include "appearance.inc"
void setDark(bool dark){
    view.dark=dark;
    if(themeAction){QSignalBlocker block(themeAction);themeAction->setChecked(dark);}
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
    style+=R"(
        QToolBar#primary {background:#12283f;padding:5px;spacing:3px;border:0;}
        QToolBar#primary QToolButton#mode {padding:7px 12px;font-weight:bold;color:#dfebf7;}
        QToolBar#primary QToolButton#mode:checked {background:#087b78;color:white;}
        QToolBar#primary QToolButton#home {color:#72efdc;font-weight:bold;padding:5px 12px;}
        QToolBar#selectionBar {padding:2px;spacing:1px;}
        QToolBar#selectionBar QToolButton {padding:5px 7px;}
        QToolBar#selectionBar QLabel#selectionInfo {font-weight:bold;color:#0b7377;}
        QDockWidget QLineEdit {padding:4px;}
        QDockWidget QAbstractSpinBox QLineEdit {padding:0;border:none;}
        QDockWidget QListWidget::item:selected {background:#087976;color:white;}
        QDockWidget QPushButton {font-weight:normal;}
        QMainWindow::separator {width:4px;height:4px;background:#d6e0ea;}
        QDockWidget::title {padding:7px;font-weight:bold;}
    )";
    if(dark)style+=R"(
        QMainWindow::separator {background:#0d1825;}
        QToolBar#selectionBar QLabel#selectionInfo {color:#77e1ce;}
        QDockWidget QLineEdit {background:#293c53;color:#f1f6fa;border:1px solid #435974;}
        QDockWidget QAbstractSpinBox QLineEdit {padding:0;border:none;}
        QToolBar {border-color:#34495e;}
        QMenuBar::item {background:transparent;}
        QMenuBar::item:selected {background:#33536e;}
        QToolBar QComboBox QAbstractItemView {background:#293c53;color:white;}
        QStatusBar::item {border:none;}
    )";
    style+="QMenuBar::item{background:transparent;} QMenuBar::item:selected{background:#087976;color:white;}";
    view.corner->setStyleSheet(dark?"background:#223247;color:#dceaf7;":"background:#f5f7fa;color:#30475e;");
    setStyleSheet(style);
    artIcons(dark);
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
    menu->addAction("Welcome...",this,[this]{welcome();});
    auto *spaces=menu->addMenu("Workspace");
    for(int i=0;i<3;++i)spaces->addAction(modes[i]->text(),this,[this,i]{switchWorkspace(i);},QKeySequence(QString("Ctrl+Alt+%1").arg(i+1)));
    auto *dark=menu->addAction("Dark theme");dark->setCheckable(true);
    themeAction=dark;installAppearance(spaces,menu);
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
    if(!testingUI())for(int i=0;i<3;++i){
        auto key="workspaceLayout/"+QString::number(i);
        if(settings.contains(key))layouts[i]=settings.value(key).toByteArray();
    }
    switchWorkspace(testingUI()?0:qBound(0,settings.value("workspace",0).toInt(),2));
}
Qt::WindowStates normalState;
