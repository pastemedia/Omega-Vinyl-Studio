// Layouts are UI preferences. They never change project state.
QByteArray factoryLayout;
QVector<QByteArray> layouts{3};
int workspaceIndex=-1;
QVector<QToolButton*> modes;
QDockWidget *propertiesDock=nullptr,*traceDock=nullptr,*cutDock=nullptr;
QToolBar *drawingTools=nullptr;
QToolBar *contextBar=nullptr;
QLabel *selectionInfo=nullptr;
QLineEdit *layerSearch=nullptr;
QPushButton *layerLock=nullptr;
QAction *editObject=nullptr,*convertObject=nullptr,*groupObjects=nullptr,*ungroupObjects=nullptr;
QVector<QAction*> taskActions[3];

void filterLayers(){
    if(!layerSearch)return;
    auto query=layerSearch->text().trimmed();
    for(int i=0;i<layers.count();++i){
        auto *row=layers.item(i);
        row->setHidden(!row->text().contains(query,Qt::CaseInsensitive)&&!row->toolTip().contains(query,Qt::CaseInsensitive));
    }
}
void context(){
    if(!selectionInfo)return;
    auto selected=items(true);
    auto *one=selected.size()==1?selected.first():nullptr;
    bool live=one&&one->layered();
    bool grouped=std::any_of(selected.begin(),selected.end(),[](Shape *i){return !i->batch.isNull();});
    QString kind=selected.isEmpty()?"Sheet":one?(one->type.active()?"Lettering":one->sign.active()?"Sign":one->centreline?"Centreline":"Path"):
                 QString("%1 objects").arg(selected.size());
    auto box=selected.isEmpty()?scene.sceneRect():bounds();
    selectionInfo->setText(QString("  %1   ·   %2 × %3 mm   ").arg(kind).arg(box.width(),0,'f',1).arg(box.height(),0,'f',1));
    editObject->setVisible(one);editObject->setText(live?"Edit design":"Edit nodes");
    convertObject->setVisible(std::any_of(selected.begin(),selected.end(),[](Shape *i){return i->layered();}));
    groupObjects->setVisible(selected.size()>1&&!grouped);ungroupObjects->setVisible(grouped);
    QSignalBlocker guard(layers);
    auto all=items();
    if(layers.count()==all.size()){
        int first=-1;
        for(int i=0;i<all.size();++i){
            layers.item(i)->setSelected(all[i]->isSelected());
            if(first<0&&all[i]->isSelected())first=i;
        }
        int current=layers.currentRow();
        if(first>=0&&(current<0||!all[current]->isSelected()))layers.setCurrentRow(first,QItemSelectionModel::NoUpdate);
        int row=layers.currentRow();
        layerLock->setText(row>=0&&all[row]->locked?"Unlock":"Lock");
    }
}
void layerPanel(QDockWidget *dock){
    auto *panel=new QWidget;auto *layout=new QVBoxLayout(panel);
    layout->setContentsMargins(6,4,6,5);layout->setSpacing(4);
    layerSearch=new QLineEdit;layerSearch->setPlaceholderText("Find by name or #colour");layerSearch->setClearButtonEnabled(true);
    layout->addWidget(layerSearch);layout->addWidget(&layers,1);
    layers.setSelectionMode(QAbstractItemView::MultiSelection);
    auto *row=new QHBoxLayout;layout->addLayout(row);
    auto button=[&](QString name,auto fn){
        auto *b=new QPushButton(name);row->addWidget(b);
        connect(b,&QPushButton::clicked,this,[this,fn]{
            auto list=items();int index=layers.currentRow();
            if(index<0||index>=list.size()||layers.item(index)->isHidden())return;
            auto *item=list[index];fn(item);
            auto updated=items().indexOf(item);
            if(updated>=0)layers.setCurrentRow(updated,QItemSelectionModel::NoUpdate);
        });return b;
    };
    button("Rename",[this](Shape *item){
        bool ok=false;auto name=QInputDialog::getText(this,"Rename object","Name",QLineEdit::Normal,item->data(0).toString(),&ok).trimmed();
        if(ok&&!name.isEmpty()){item->setData(0,name.left(120));commit();}
    });
    layerLock=button("Lock",[this](Shape *item){
        bool on=!item->locked;
        for(auto *part:items())if(part==item||(!item->batch.isNull()&&part->batch==item->batch))part->lock(on);
        commit();
    });
    button("Back",[this](Shape *i){reorder(i,false);});
    button("Front",[this](Shape *i){reorder(i,true);});
    connect(layerSearch,&QLineEdit::textChanged,this,[this]{filterLayers();});
    connect(&layers,&QListWidget::currentRowChanged,this,[this](int n){
        auto list=items();layerLock->setText(n>=0&&n<list.size()&&list[n]->locked?"Unlock":"Lock");
    });
    dock->setWidget(panel);
}
void reorder(Shape *target,bool front){
    auto list=items();QList<Shape*> moving;
    for(auto *i:list)if(i==target||(!target->batch.isNull()&&target->batch==i->batch))moving<<i;
    for(auto *i:moving)list.removeOne(i);
    auto order=front?list+moving:moving+list;
    // Restore the same sibling order used by project serialization.
    for(int i=order.size()-2;i>=0;--i)order[i]->stackBefore(order[i+1]);
    commit();
}
void pasteTrace(){
    auto image=QApplication::clipboard()->image();
    if(image.isNull())return warn("Copy a bitmap to the clipboard first.");
    if(qMax(image.width(),image.height())>1200)image=image.scaled(1200,1200,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    traceImage(image,100);
}
void installTraceDock(){
    traceDock=new QDockWidget("Trace artwork",this);traceDock->setObjectName("tracePanel");
    auto *panel=new QWidget;auto *layout=new QVBoxLayout(panel);
    auto heading=[&](QString text){
        auto *label=new QLabel(text);label->setObjectName("section");layout->addWidget(label);
    };
    auto button=[&](QString text,auto fn){
        auto *b=new QPushButton(text);layout->addWidget(b);connect(b,&QPushButton::clicked,this,fn);
    };
    heading("01    SOURCE");
    button("Image Tracing Studio...",[this]{importArt(true);});
    button("Batch Production Studio...",[this]{batchProduction();});
    button("Trace clipboard image",[this]{pasteTrace();});
    heading("02    REFINE");
    button("Vector cleanup...",[this]{cleanupVectors();});
    button("Edit nodes...",[this]{editPath(false);});
    heading("03    OUTPUT");
    button("Export artwork...",[this]{exportArtwork();});
    button("Prepare for cutting",[this]{switchWorkspace(2);});
    layout->addStretch();traceDock->setWidget(panel);
    addDockWidget(Qt::RightDockWidgetArea,traceDock);traceDock->hide();
}
void installContext(){
    contextBar=new QToolBar("Selection");contextBar->setObjectName("selectionBar");
    contextBar->setIconSize({18,18});contextBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto *stack=static_cast<QVBoxLayout*>(centralWidget()->layout());
    stack->insertWidget(1,contextBar);
    selectionInfo=new QLabel;selectionInfo->setObjectName("selectionInfo");
    contextBar->addWidget(selectionInfo);contextBar->addSeparator();
    editObject=contextBar->addAction("Edit nodes",[this]{
        auto list=items(true);if(list.size()!=1)return;
        if(list.first()->layered())view.editLettering();else editPath(false);
    });
    convertObject=contextBar->addAction("To paths",[this]{toPaths();});
    groupObjects=contextBar->addAction("Group",[this]{groupSelection(true);});
    ungroupObjects=contextBar->addAction("Ungroup",[this]{groupSelection(false);});
    auto task=[&](int n,QString name,auto fn){taskActions[n]<<contextBar->addAction(name,fn);};
    task(0,"Symbols",[this]{openSymbols();});
    task(0,"Text Studio",[this]{editText();});
    task(0,"Precision",[this]{precisionDrawing();});
    task(1,"Import",[this]{importArt();});
    task(1,"Paste image",[this]{pasteTrace();});
    task(1,"Halftone",[this]{photoHalftone();});
    task(1,"Clean up",[this]{cleanupVectors();});
    task(2,"Separate colours",[this]{multiColour();});
    task(2,"Optimize",[this]{optimize();});
    task(2,"Cut && Plot",[this]{cutPlot();});
    task(2,"Preview cut",[this]{preview();});
}
void switchWorkspace(int next,bool reset=false){
    if(next<0||next>2||(!reset&&next==workspaceIndex))return;
    if(workspaceIndex>=0&&!reset)layouts[workspaceIndex]=saveState(30);
    const auto previousSize=size();
    workspaceIndex=next;
    if(reset)layouts[next].clear();
    if(layouts[next].isEmpty()||!restoreState(layouts[next],30)){
        restoreState(factoryLayout,30);
        propertiesDock->setVisible(next==0);
        traceDock->setVisible(next==1);
        cutDock->setVisible(next==2);
        stationBar->setVisible(next==2);gridBar->setVisible(next!=2);

        drawingTools->setVisible(next!=2);
        auto *active=next==0?propertiesDock:next==1?traceDock:cutDock;
        auto *objects=findChild<QDockWidget*>("layers");
        auto *nav=findChild<QDockWidget*>("navigator");
        if(next){
            tabifyDockWidget(objects,nav);objects->raise();
            if(next==2){tabifyDockWidget(objects,stationDock);stationDock->show();stationDock->raise();}
            resizeDocks({objects,active},{260,325},Qt::Vertical);
        }else resizeDocks({active,objects,nav},{330,200,120},Qt::Vertical);
    }
    for(int i=0;i<3;++i){
        modes[i]->setChecked(i==next);
        for(auto *a:taskActions[i])a->setVisible(i==next);
    }
    if(!isMaximized()&&!isFullScreen()&&size()!=previousSize)resize(previousSize);
    context();
}
void saveWorkspaces(){
    if(workspaceIndex<0)return;
    layouts[workspaceIndex]=saveState(30);
    QSettings prefs(uiFile(),QSettings::IniFormat);
    prefs.setValue("workspace",workspaceIndex);
    for(int i=0;i<3;++i)prefs.setValue("workspaceLayout/"+QString::number(i),layouts[i]);
}
void installModes(QToolBar *bar){
    setDockOptions(AllowNestedDocks|AllowTabbedDocks|AnimatedDocks);
    auto *home=new QToolButton;home->setObjectName("home");home->setText("OMEGA   /   10.2.1");home->setToolTip("Welcome and recent projects");
    bar->addWidget(home);connect(home,&QToolButton::clicked,this,[this]{welcome();});
    for(auto title:{"Design","Trace","Cut"}){
        int index=modes.size();auto *b=new QToolButton;
        b->setObjectName("mode");b->setText(title);b->setCheckable(true);b->setAutoExclusive(true);
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);b->setIcon(commandIcon(title));
        bar->addWidget(b);modes<<b;
        connect(b,&QToolButton::clicked,this,[this,index]{switchWorkspace(index);});
    }
    bar->addSeparator();
}
