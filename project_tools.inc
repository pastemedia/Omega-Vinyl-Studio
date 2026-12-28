QString libraryFile() const{return QFileInfo(recovery).absolutePath()+"/projects.sqlite";}
std::unique_ptr<QLockFile> sessionLock;
QString sessionDir;
int nextSnapshot=0;
bool startSession(){
    if(sessionLock)return true;
    sessionDir=QFileInfo(recovery).absolutePath()+"/session-"+QUuid::createUuid().toString(QUuid::Id128);
    if(!QDir().mkpath(sessionDir))return false;
    auto lock=std::make_unique<QLockFile>(sessionDir+"/active.lock");
    lock->setStaleLockTime(0);
    if(!lock->tryLock())return false;
    sessionLock=std::move(lock);return true;
}
bool dropSnapshot(Document &doc){
    if(doc.snapshot.isEmpty())return true;
    if(QFile::exists(doc.snapshot)&&!QFile::remove(doc.snapshot)){
        statusBar()->showMessage("Could not remove recovery copy.");return false;
    }
    doc.snapshot.clear();return true;
}
bool checkpoint(){
    if(activeTab<0||cursor<0)return false;
    auto &doc=documents[activeTab];
    if(doc.saved==history[cursor])return dropSnapshot(doc);
    if(startSession()&&history[cursor].size()<=64000000){
        if(doc.snapshot.isEmpty()){
            QString name=doc.title.left(48).replace(QRegularExpression("[^\\p{L}\\p{N} ._-]"),"_");
            doc.snapshot=sessionDir+"/"+QString("%1-").arg(++nextSnapshot,6,10,QChar('0'))+name+".cutproj";
        }
        if(save(doc.snapshot,history[cursor]))return true;
    }
    statusBar()->showMessage("Recovery write failed. Save your work separately.");return false;
}
void finishSession(){
    for(auto &doc:documents)dropSnapshot(doc);
    if(sessionLock){
        sessionLock.reset();
        QDir().rmdir(sessionDir);
    }
}
bool openCopy(QByteArray bytes,QString title){
    stash();
    if(!restore(bytes))return false;
    angle.setValue(0);lines->setChecked(false);
    Document doc;doc.title=title;
    QSignalBlocker block(tabs);
    documents<<doc;activeTab=tabs.addTab(title);tabs.setCurrentIndex(activeTab);
    history.clear();cursor=-1;commit();
    return QFile::exists(documents[activeTab].snapshot);
}
void recoverFiles(const QStringList &files,bool prompt){
    if(files.isEmpty())return;
    if(prompt){
        auto answer=QMessageBox::question(this,"Workspace recovery",
            QString("Open %1 recovery copies in new tabs? Choose Cancel to decide next time. Discard deletes these recovery copies.").arg(files.size()),
            QMessageBox::Open|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Open);
        if(answer==QMessageBox::Cancel)return;
        if(answer==QMessageBox::Discard){
            for(auto &path:files)if(!QFile::remove(path))warn("Cannot remove "+path);
            return;
        }
        if(answer!=QMessageBox::Open)return;
    }
    for(auto &path:files){
        QFile f(path);
        if(!f.open(QIODevice::ReadOnly)||f.size()>64000000){warn("Cannot recover "+path);continue;}
        auto bytes=f.readAll();f.close();
        QString title=QFileInfo(path).completeBaseName();
        title.remove(QRegularExpression("^[0-9]{6}-"));
        if(!title.startsWith("Recovered - "))title.prepend("Recovered - ");
        if(openCopy(bytes,title)&&!QFile::remove(path))warn("Old recovery copy retained at "+path);
    }
}
void recoverSessions(bool prompt=true){
    QDir root(QFileInfo(recovery).absolutePath());
    for(auto name:root.entryList({"session-*"},QDir::Dirs|QDir::NoSymLinks|QDir::NoDotAndDotDot)){
        if(!QRegularExpression("^session-[0-9a-f]{32}$").match(name).hasMatch())continue;
        QDir dir(root.filePath(name));
        if(dir.path()==sessionDir)continue;
        QLockFile guard(dir.filePath("active.lock"));guard.setStaleLockTime(0);
        if(!guard.tryLock())continue;
        QStringList paths;
        for(auto file:dir.entryList({"*.cutproj"},QDir::Files|QDir::NoSymLinks,QDir::Name))paths<<dir.filePath(file);
        recoverFiles(paths,prompt);
        guard.unlock();root.rmdir(name);
    }
    if(QFile::exists(recovery))recoverFiles({recovery},prompt);
}
void projectLibrary(){
    commit();
    try{
        projects::Library library(libraryFile());
        projects::Browser browser(library,this);
        browser.capture=[&](projects::Kind kind){
            try{
                QString customer;
                if(kind==projects::Artwork){
                    QStringList names;
                    auto list=library.query("SELECT DISTINCT customer FROM designs WHERE kind=2 ORDER BY customer");
                    while(list.next())names<<list.value(0).toString();
                    if(QFile::exists(database())){
                        production::Store store;store.open(database());
                        auto customers=store.query("SELECT name FROM customers ORDER BY name");
                        while(customers.next())names<<customers.value(0).toString();
                    }
                    names.removeDuplicates();names.prepend("");
                    customer=QInputDialog::getItem(&browser,"Customer artwork","Choose or type customer",names,0,true).trimmed();
                    if(customer.isEmpty())return;
                }
                auto name=QInputDialog::getText(&browser,"Save library copy","Design name",QLineEdit::Normal,
                                               documents[activeTab].title).trimmed();
                if(name.isEmpty())return;
                library.put(kind,name,customer,{},thumbnail(),history[cursor]);
                browser.search.clear();browser.categories.setCurrentIndex(kind);browser.refresh();
            }catch(const QString &error){QMessageBox::warning(&browser,"Library",error);}
        };
        if(browser.exec()==QDialog::Accepted&&browser.selected)
            openCopy(library.get(browser.selected),"Copy - "+browser.chosenTitle);
    }catch(const QString &error){warn(error);}
}
