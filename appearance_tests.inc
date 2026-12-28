{
    const QString name="Shop / Print & Cut";
    auto &v=window.view;
    auto *layersDock=window.findChild<QDockWidget*>("layers");
    auto *textTool=window.artCommands.at(4);
    auto *swatch=window.swatches.at(6);
    swatch->customContextMenuRequested(QPoint());
    if(!swatch->isChecked()||window.ink!=QColor("#e12f41")||window.state()!=original)return 601;
    window.compactTools->trigger();
    window.toolChecks.at(4)->trigger();
    window.setDark(true);
    if(window.drawingTools->actions().contains(textTool)||!window.actions().contains(textTool)||
       textTool->shortcut()!=QKeySequence("Ctrl+T")||textTool->icon().isNull())return 602;
    if(!window.writeWorkspaceProfile(name))return 603;
    window.applyTools({});window.setDark(false);layersDock->hide();window.switchWorkspace(1);
    if(!window.loadWorkspaceProfile(name)||window.workspaceIndex!=0||layersDock->isHidden()||
       !v.dark||!window.themeAction->isChecked()||window.toolChecks.at(4)->isChecked()||
       window.drawingTools->toolButtonStyle()!=Qt::ToolButtonIconOnly||window.state()!=original)return 604;
    v.guides[0]<<105;
    v.correction({104,75,40,40},0,{});
    v.correction({104,75,40,40},1,{{300,76,40,40}});
    if(v.snapSource[0]!="Guide"||v.snapSource[1]!="Object")return 605;
    v.guides[0].removeLast();
    v.aligned[0]=v.aligned[1]=false;
    window.applyTools({{"compact",true}});
    capture("workspace46");
    window.applyTools({});window.setDark(false);
    if(!window.writeWorkspaceProfile(name,true)||window.workspaceProfiles().contains(name)||window.state()!=original)return 606;
}
