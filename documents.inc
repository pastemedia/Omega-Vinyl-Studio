// One active scene. Inactive tabs retain the same serialized snapshots as Undo.
struct Document {
    QString file,title,snapshot;
    QByteArray saved;
    QVector<QByteArray> stack;
    int index=-1;
    QTransform zoom;
    QPointF centre;
    QVector<int> selection;
    bool autoLines=false;
};
QVector<Document> documents;
QTabBar tabs;
int activeTab=-1,untitled=0;
QMenu *recent=nullptr;
bool testingUI() const{return qApp->arguments().contains("--test");}
QString uiFile() const{return QFileInfo(recovery).absolutePath()+"/interface.ini";}
void updateTitle(){
    if(activeTab<0||cursor<0)return;
    auto &doc=documents[activeTab];
    QString title=doc.title+(doc.saved==history[cursor]?"":" *");
    tabs.setTabText(activeTab,title);
    tabs.setTabToolTip(activeTab,doc.file);
    setWindowTitle(title+"    /    Omega Vinyl Studio 10.4.0");
}
void stash(){
    if(activeTab<0)return;
    commit();
    auto &doc=documents[activeTab];
    doc.stack=history;doc.index=cursor;
    doc.zoom=view.transform();
    doc.centre=view.mapToScene(view.viewport()->rect().center());
    doc.autoLines=lines->isChecked();
    doc.selection.clear();
    int index=0;
    for(auto *item:items()){
        if(item->isSelected())doc.selection<<index;
        ++index;
    }
}
void activate(int index){
    if(index<0||index>=documents.size()||index==activeTab)return;
    stash();
    activeTab=index;
    auto &doc=documents[index];
    history=doc.stack;doc.stack.clear();cursor=doc.index;
    restore(history[cursor]);
    lines->setChecked(doc.autoLines);
    view.setTransform(doc.zoom);
    view.centerOn(doc.centre);
    auto ordered=items();
    {
        QSignalBlocker block(scene);
        for(int i:doc.selection)if(i<ordered.size())ordered[i]->setSelected(true);
    }
    angle.setValue(0);properties();
    QSignalBlocker block(tabs);
    tabs.setCurrentIndex(index);updateTitle();
}
QByteArray thumbnail(){
    QImage image(352,216,QImage::Format_RGB32);image.fill(Qt::white);
    QPainter painter(&image);painter.setRenderHint(QPainter::Antialiasing);
    auto source=scene.sceneRect();
    auto size=source.size().scaled(QSizeF(336,200),Qt::KeepAspectRatio);
    QRectF target(QPointF(),size);target.moveCenter(QPointF(176,108));
    auto selected=scene.selectedItems();
    {
        QSignalBlocker block(scene);
        scene.clearSelection();
        scene.render(&painter,target,source);
        for(auto *item:selected)item->setSelected(true);
    }
    painter.end();
    QByteArray png;QBuffer data(&png);data.open(QIODevice::WriteOnly);image.save(&data,"PNG");
    return png;
}
void remember(const QString &file){
    QSettings settings(uiFile(),QSettings::IniFormat);
    auto paths=settings.value("recent").toStringList();
    paths.removeAll(file);paths.prepend(file);
    auto key=[](const QString &f){return "icons/"+QString::fromLatin1(f.toUtf8().toBase64(QByteArray::Base64UrlEncoding));};
    while(paths.size()>8)settings.remove(key(paths.takeLast()));
    auto png=thumbnail();
    try{
        projects::Library library(libraryFile());
        library.version(file,png,history[cursor]);
    }catch(const QString &error){warn("Project library backup failed. "+error);}
    settings.setValue("recent",paths);settings.setValue(key(file),png);
}
void fillRecent(){
    recent->clear();
    QSettings settings(uiFile(),QSettings::IniFormat);
    for(auto file:settings.value("recent").toStringList()){
        QPixmap icon;
        icon.loadFromData(settings.value("icons/"+QString::fromLatin1(file.toUtf8().toBase64(QByteArray::Base64UrlEncoding))).toByteArray());
        auto *row=new QWidgetAction(recent);
        auto *button=new QToolButton;
        button->setIcon(QIcon(icon));button->setIconSize(QSize(94,58));
        button->setText(QFileInfo(file).fileName());button->setToolTip(file);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
        row->setDefaultWidget(button);recent->addAction(row);
        connect(button,&QToolButton::clicked,this,[this,file]{
            recent->close();QTimer::singleShot(0,this,[this,file]{newDocument(file);});
        });
    }
    if(recent->isEmpty())recent->addAction("No recent projects")->setEnabled(false);
    else recent->addAction("Clear recent list",this,[this]{
        QSettings settings(uiFile(),QSettings::IniFormat);settings.remove("recent");settings.remove("icons");
    });
}
int openIndex(const QString &file) const{
    for(int i=0;i<documents.size();++i)
        if(!documents[i].file.isEmpty()&&QFileInfo(documents[i].file)==QFileInfo(file))return i;
    return -1;
}
void newDocument(QString file={}){
    if(!file.isEmpty()){
        int found=openIndex(file);
        if(found>=0){activate(found);return;}
    }
    stash();
    if(file.isEmpty()){
        busy=true;scene.clear();view.guides[0].clear();view.guides[1].clear();view.setNotes({});resetMedia();busy=false;
    }else{
        QFile input(file);
        if(!input.open(QIODevice::ReadOnly)||input.size()>64000000)return warn("Cannot read project.");
        if(!restore(input.readAll()))return;
    }
    angle.setValue(0);lines->setChecked(false);
    Document doc;doc.file=file;
    doc.title=file.isEmpty()?QString("Untitled %1").arg(++untitled):QFileInfo(file).fileName();
    doc.saved=state();
    QSignalBlocker block(tabs);
    documents<<doc;activeTab=tabs.addTab(doc.title);tabs.setCurrentIndex(activeTab);
    history.clear();cursor=-1;commit();view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
    if(!file.isEmpty())remember(file);
}
bool saveDocument(QString file={}){
    commit();
    auto &doc=documents[activeTab];
    if(file.isEmpty())file=QFileDialog::getSaveFileName(this,"Save project",doc.file.isEmpty()?"design.cutproj":doc.file,"Project (*.cutproj)");
    if(file.isEmpty())return false;
    int other=openIndex(file);
    const auto target=QFileInfo(file).absoluteFilePath();
    const QStringList reserved{recovery,libraryFile(),database()};
    if((other>=0&&other!=activeTab)||reserved.contains(target,Qt::CaseInsensitive)||
        target.startsWith(QFileInfo(recovery).absolutePath()+"/session-",Qt::CaseInsensitive)){
        warn("Choose a different filename. This file is in use.");return false;
    }
    if(history[cursor].size()>64000000){warn("Project exceeds the 64 MB limit.");return false;}
    if(QFile::exists(file)){
        try{
            QFile previous(file);
            if(!previous.open(QIODevice::ReadOnly)||previous.size()>64000000)throw QString("Cannot back up the existing file.");
            auto bytes=previous.readAll();
            if(bytes.size()!=previous.size())throw QString("Incomplete backup.");
            if(!bytes.isEmpty()&&bytes!=history[cursor]){
                QDataStream header(bytes);quint32 magic=0;header>>magic;
                if(magic<0x43555401||magic>0x43555409)throw QString("The existing file is not a recognised project.");
                projects::Library library(libraryFile());
                library.version(file,{},bytes);
            }
        }catch(const QString &error){warn(error+" Choose a new filename to preserve the original.");return false;}
    }
    if(!save(file,history[cursor])){warn("Save failed");return false;}
    doc.file=file;doc.title=QFileInfo(file).fileName();doc.saved=history[cursor];
    dropSnapshot(doc);remember(file);updateTitle();return true;
}
bool saveCurrent(){
    if(activeTab<0||activeTab>=documents.size())return false;
    return saveDocument(documents[activeTab].file);
}
bool canClose(){
    commit();
    auto &doc=documents[activeTab];
    if(doc.saved==history[cursor])return true;
    auto answer=QMessageBox::question(this,"Unsaved changes","Save changes to "+doc.title+"?",
        QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save);
    return answer==QMessageBox::Discard||(answer==QMessageBox::Save&&saveCurrent());
}
void closeTab(int index){
    activate(index);
    if(!canClose())return;
    QSignalBlocker block(tabs);
    dropSnapshot(documents[index]);
    documents.removeAt(index);tabs.removeTab(index);activeTab=-1;
    if(documents.isEmpty())newDocument();
    else activate(qMin(index,documents.size()-1));
}
void installTabs(){
    auto *host=new QWidget;
    auto *layout=new QVBoxLayout(host);layout->setSpacing(0);layout->setContentsMargins(0,0,0,0);
    auto *strip=new QHBoxLayout;
    tabs.setExpanding(false);tabs.setTabsClosable(true);tabs.setElideMode(Qt::ElideMiddle);tabs.setUsesScrollButtons(true);
    tabs.setDocumentMode(true);
    strip->addWidget(&tabs,1);
    auto *plus=new QToolButton;plus->setText("+");plus->setToolTip("New project");
    strip->addWidget(plus);
    layout->addLayout(strip);layout->addWidget(&view,1);setCentralWidget(host);
    connect(plus,&QToolButton::clicked,this,[this]{newDocument();});
    connect(&tabs,&QTabBar::currentChanged,this,[this](int index){activate(index);});
    connect(&tabs,&QTabBar::tabCloseRequested,this,[this](int index){closeTab(index);});
}
