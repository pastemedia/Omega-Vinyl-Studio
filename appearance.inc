// Keep toolbar membership independent of the window's shortcut actions.
QList<QAction*> artCommands;
QList<QAction*> toolChecks;
QAction *compactTools=nullptr,*themeAction=nullptr;

QVariantMap appearance() const{
    QStringList hidden;
    for(auto *a:artCommands)if(!drawingTools->actions().contains(a))hidden<<a->text();
    return {{"hidden",hidden},{"compact",compactTools->isChecked()},{"dark",view.dark}};
}
void applyTools(const QVariantMap &options){
    auto hidden=options.value("hidden").toStringList();
    bool compact=options.value("compact").toBool();
    compactTools->setChecked(compact);
    drawingTools->setToolButtonStyle(compact?Qt::ToolButtonIconOnly:Qt::ToolButtonTextBesideIcon);
    for(int i=0;i<artCommands.size();++i){
        auto *a=artCommands[i];
        drawingTools->removeAction(a);
        bool shown=!hidden.contains(a->text());
        toolChecks[i]->setChecked(shown);
        if(shown)drawingTools->addAction(a);
    }
}
void storeAppearance(){
    QSettings prefs(uiFile(),QSettings::IniFormat);
    prefs.setValue("artworkTools",appearance());
    prefs.setValue("dark",view.dark);
}
QVariantMap workspaceProfiles() const{
    return QSettings(uiFile(),QSettings::IniFormat).value("workspaceProfiles").toMap();
}
bool writeWorkspaceProfile(QString name,bool remove=false){
    auto all=workspaceProfiles();
    if(remove)all.remove(name);
    else{
        auto options=appearance();
        options.insert("layout",saveState(30));
        options.insert("mode",workspaceIndex);
        all.insert(name,options);
    }
    QSettings prefs(uiFile(),QSettings::IniFormat);
    prefs.setValue("workspaceProfiles",all);
    prefs.sync();
    if(prefs.status()!=QSettings::NoError){warn("Could not save workspace settings.");return false;}
    return true;
}
bool loadWorkspaceProfile(QString name){
    auto options=workspaceProfiles().value(name).toMap();
    int mode=options.value("mode",-1).toInt();
    auto layout=options.value("layout").toByteArray();
    if(mode<0||mode>2||layout.isEmpty())return false;
    int old=workspaceIndex;
    auto before=saveState(30);
    switchWorkspace(mode);
    if(!restoreState(layout,30)){
        switchWorkspace(old);restoreState(before,30);return false;
    }
    applyTools(options);
    setDark(options.value("dark").toBool());
    storeAppearance();saveWorkspaces();
    return true;
}
void installAppearance(QMenu *spaces,QMenu *menu){
    auto *tools=menu->addMenu("Artwork toolbar");
    compactTools=tools->addAction("Icons only");compactTools->setCheckable(true);
    connect(compactTools,&QAction::triggered,this,[this]{applyTools(appearance());storeAppearance();});
    tools->addSeparator();
    artCommands=drawingTools->actions();
    for(auto *a:artCommands){
        auto *check=tools->addAction(a->text());
        check->setCheckable(true);toolChecks<<check;
        connect(check,&QAction::triggered,this,[this]{
            QStringList hidden;
            for(auto *item:toolChecks)if(!item->isChecked())hidden<<item->text();
            applyTools({{"hidden",hidden},{"compact",compactTools->isChecked()}});
            storeAppearance();
        });
    }
    tools->addSeparator();
    tools->addAction("Restore all tools",this,[this]{applyTools({});storeAppearance();});
    applyTools(testingUI()?QVariantMap():QSettings(uiFile(),QSettings::IniFormat).value("artworkTools").toMap());
    spaces->addSeparator();
    spaces->addAction("Save workspace as...",this,[this]{
        auto name=QInputDialog::getText(this,"Save workspace","Name").trimmed();
        if(name.isEmpty())return;
        if(workspaceProfiles().contains(name)&&QMessageBox::question(this,"Replace workspace",
            "Replace the existing workspace?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        if(writeWorkspaceProfile(name))statusBar()->showMessage("Saved workspace  /  "+name,3000);
    });
    auto *saved=spaces->addMenu("Saved workspaces");
    connect(saved,&QMenu::aboutToShow,this,[this,saved]{
        qDeleteAll(saved->findChildren<QMenu*>(QString(),Qt::FindDirectChildrenOnly));
        saved->clear();
        auto names=workspaceProfiles().keys();
        if(names.isEmpty())saved->addAction("No saved workspaces")->setEnabled(false);
        for(auto name:names){
            auto *entry=saved->addMenu(QString(name).replace("&","&&"));
            entry->addAction("Apply",this,[this,name]{
                if(!loadWorkspaceProfile(name))warn("Could not restore this workspace.");
            });
            entry->addAction("Delete...",this,[this,name]{
                if(QMessageBox::question(this,"Delete workspace","Delete this saved workspace?",
                    QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)writeWorkspaceProfile(name,true);
            });
        }
    });
}
