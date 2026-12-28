#pragma once
#include "trace_output.h"
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

namespace batchtrace {
enum Mode { Logo, Mono, Pen };
struct Profile {
    int mode=Logo,colours=5,background=1,noise=6,smoothing=1;
    double width=100,tolerance=.65;
    bool passes=true;
    tracing::Settings options(const QImage &image)const{
        tracing::Settings s;
        s.corner=65;s.tolerance=tolerance;s.noise=noise;s.smoothing=smoothing;
        if(mode==Logo){
            s.colours=colours;s.background=background;s.range=40;s.ignoreWhite=false;s.minimumArea=3;
        }else{
            auto contrast=tracing::estimateMono(image);
            s.threshold=contrast.threshold;s.invert=contrast.light;s.centreline=mode==Pen;
            s.minimumArea=s.centreline?3:2;
        }
        return s;
    }
};
struct Outcome {
    QString folder,error;
    int colours=0,paths=0,open=0,nodes=0;
    QImage thumbnail;
};
inline Outcome process(QString file,int number,QString destination,Profile profile,QString code){
    Outcome out;
    try{
        QImageReader reader(file);reader.setAutoTransform(true);
        if(!QFileInfo(file).isFile())throw QString("Source file is missing.");
        auto size=reader.size();
        if(size.isEmpty())throw QString("Unreadable or unsupported image.");
        if(qint64(size.width())*size.height()>24000000)throw QString("Image exceeds 24 megapixels.");
        if(qMax(size.width(),size.height())>1200)
            reader.setScaledSize(size.scaled(1200,1200,Qt::KeepAspectRatio).expandedTo({1,1}));
        auto image=reader.read();
        if(image.isNull())throw reader.errorString();
        out.thumbnail=image.scaled(64,48,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        QJSEngine engine;
        auto init=engine.evaluate(code);
        if(init.isError())throw init.toString();
        auto trace=tracing::run(engine,image,profile.options(image));
        auto page=tracing::svgPage(trace,image.size(),profile.width);
        QString stem=QFileInfo(file).completeBaseName().left(48);
        stem.replace(QRegularExpression("[^\\p{L}\\p{N}_-]"),"_");
        auto name=QString("%1-").arg(number,3,10,QChar('0'))+stem;
        QDir root(destination);
        QTemporaryDir staging(root.filePath(".working-XXXXXX"));
        if(!staging.isValid())throw QString("Cannot create the job folder.");
        if(profile.passes&&profile.mode==Logo)tracing::writePasses(page,staging);
        else exporting::writeFile(staging.filePath("artwork.svg"),page,exporting::Svg,300);
        if(!root.rename(staging.path(),root.absoluteFilePath(name)))throw QString("Cannot finish the job folder.");
        staging.setAutoRemove(false);
        out.folder=name;out.colours=trace.layers.size();out.paths=trace.contours;
        out.open=trace.open;out.nodes=trace.nodes;
    }catch(const QString &message){out.error=message;}
    catch(const std::exception &){out.error="Could not process this image. Try a smaller file.";}
    return out;
}
enum State { Waiting,Tracing,Done,Failed,Cancelled };
struct Job {
    QString file;
    State state=Waiting;
    Outcome output;
    QString status()const{return QStringList{"Queued","Tracing","Done","Failed","Cancelled"}.at(state);}
};
inline QByteArray csvCell(QString text){
    text.replace('"',"\"\"");
    if(!text.trimmed().isEmpty()&&QString("=+-@").contains(text.trimmed().at(0)))text.prepend(QChar(39));
    return "\""+text.toUtf8()+"\"";
}
inline bool report(const QVector<Job> &jobs,QString root){
    QSaveFile file(QDir(root).filePath("report.csv"));
    if(!file.open(QIODevice::WriteOnly))return false;
    QByteArray data="\xef\xbb\xbfSource,Status,Folder,Colours,Paths,Open paths,Nodes,Error\r\n";
    for(const auto &j:jobs){
        auto &o=j.output;
        data+=csvCell(QDir::toNativeSeparators(j.file))+","+j.status().toUtf8()+","+csvCell(o.folder)+","+
            QByteArray::number(o.colours)+","+QByteArray::number(o.paths)+","+QByteArray::number(o.open)+","+
            QByteArray::number(o.nodes)+","+csvCell(o.error)+"\r\n";
    }
    return file.write(data)==data.size()&&file.commit();
}

struct Dialog:QDialog {
    QString engine,root;
    QSettings presets;
    QVector<Job> jobs;
    QFutureWatcher<Outcome> worker;
    Profile current;
    int cursor=0;
    bool active=false,paused=false,cancelling=false,closing=false,reportOk=true;
    QTableWidget table;
    QComboBox mode,background,preset;
    QSpinBox colours,noise,smoothing;
    QDoubleSpinBox width,tolerance;
    QCheckBox passes{"Separate SVG per vinyl colour"};
    QProgressBar progress;
    QLabel summary,notice;
    QLineEdit folder;
    QPushButton start{"Start batch"},pause{"Pause"},stop{"Cancel batch"},open{"Open output"},retry{"Retry failed"};
    QWidget *panel=nullptr,*queueTools=nullptr;
    void setRow(int i){
        const auto &j=jobs.at(i);auto &o=j.output;
        QStringList cells{QFileInfo(j.file).fileName(),j.status(),"-","-","-",o.error};
        if(j.state==Done){
            cells[2]=QString::number(o.colours);cells[3]=QString::number(o.paths);cells[4]=QString::number(o.nodes);
            cells[5]=o.folder;
            if(o.open)cells[5]+=QString("   /   %1 open").arg(o.open);
        }
        for(int c=0;c<cells.size();c++){
            auto *item=table.item(i,c);
            if(!item){item=new QTableWidgetItem;table.setItem(i,c,item);}
            item->setText(cells[c]);item->setToolTip(c?cells[c]:QDir::toNativeSeparators(j.file));
            if(c==0)item->setIcon(o.thumbnail.isNull()?QIcon():QIcon(QPixmap::fromImage(o.thumbnail)));
            if(c==1)item->setForeground(j.state==Done?QColor("#00766b"):j.state==Failed?QColor("#bb3924"):QColor("#345774"));
            if(c>=2&&c<5)item->setTextAlignment(Qt::AlignCenter);
        }
    }
    void refresh(){
        int complete=0,errors=0,cancelled=0;
        for(auto &j:jobs){
            if(j.state==Done)++complete;
            if(j.state==Failed)++errors;
            if(j.state==Cancelled)++cancelled;
        }
        progress.setRange(0,qMax(1,jobs.size()));progress.setValue(complete+errors);
        summary.setText(QString("%1 images     /     %2 done     /     %3 failed     /     %4 cancelled")
            .arg(jobs.size()).arg(complete).arg(errors).arg(cancelled));
        queueTools->setEnabled(!active);panel->setEnabled(!active);
        start.setEnabled(!active&&!jobs.isEmpty());retry.setEnabled(!active&&errors>0);
        pause.setEnabled(active&&!cancelling);stop.setEnabled(active&&!cancelling);
        pause.setText(paused?"Resume":"Pause");open.setEnabled(!root.isEmpty());
        if(active){
            notice.setText(cancelling?"Cancelling after the current image...":paused?
                (cursor<jobs.size()&&jobs[cursor].state==Tracing?"Pausing after the current image...":"Paused. Resume to continue."):
                QString("Processing image %1 of %2").arg(cursor+1).arg(jobs.size()));
        }else if(!reportOk)notice.setText("Could not write report.csv. Check the output folder and available space.");
        else if(!root.isEmpty())notice.setText("Report and SVG files in "+QDir::toNativeSeparators(root));
        else notice.setText("Add PNG, JPEG or BMP files. Each run creates a new output folder.");
    }
    void addFiles(QStringList files){
        if(active)return;
        for(auto file:files){
            auto path=QFileInfo(file).absoluteFilePath();
            if(std::any_of(jobs.cbegin(),jobs.cend(),[&](const Job &j){return j.file==path;}))continue;
            int row=jobs.size();jobs.append(Job{path});table.insertRow(row);setRow(row);
        }
        refresh();
    }
    Profile profile()const{
        return {mode.currentIndex(),colours.value(),background.currentData().toInt(),noise.value(),
            smoothing.value(),width.value(),tolerance.value(),passes.isChecked()};
    }
    void savePreset(QString name){
        auto p=profile();
        QVariantMap values{{"mode",p.mode},{"colours",p.colours},{"background",p.background},{"noise",p.noise},
            {"smoothing",p.smoothing},{"width",p.width},{"tolerance",p.tolerance},{"passes",p.passes}};
        presets.setValue(name,values);presets.sync();
        if(presets.status()!=QSettings::NoError)throw QString("Could not save the batch preset.");
        if(preset.findText(name)<0)preset.addItem(name);
        preset.setCurrentText(name);
    }
    void restore(QString name){
        auto map=presets.value(name).toMap();if(map.size()!=8)return;
        mode.setCurrentIndex(qBound(0,map["mode"].toInt(),2));colours.setValue(map["colours"].toInt());
        background.setCurrentIndex(qMax(0,background.findData(map["background"])));
        noise.setValue(map["noise"].toInt());smoothing.setValue(map["smoothing"].toInt());
        width.setValue(map["width"].toDouble());tolerance.setValue(map["tolerance"].toDouble());
        passes.setChecked(map["passes"].toBool());
    }
    void begin(bool failedOnly=false){
        if(active||jobs.isEmpty())return;
        if(!QFileInfo(folder.text()).isDir())throw QString("Choose an existing output folder.");
        QTemporaryDir dir(QDir(folder.text()).absoluteFilePath("Omega-batch-XXXXXX"));
        if(!dir.isValid())throw QString("Cannot create a batch folder at this location.");
        if(failedOnly){
            QVector<Job> failed;
            for(auto &j:jobs)if(j.state==Failed)failed<<j;
            if(failed.isEmpty())return;
            jobs=failed;table.setRowCount(jobs.size());
        }
        root=dir.path();dir.setAutoRemove(false);
        for(int i=0;i<jobs.size();i++){jobs[i].state=Waiting;jobs[i].output={};setRow(i);}
        current=profile();cursor=0;active=true;paused=cancelling=closing=false;reportOk=true;advance();
    }
    void advance(){
        if(cancelling||cursor==jobs.size()){
            while(cursor<jobs.size()){jobs[cursor].state=Cancelled;setRow(cursor++);}
            active=paused=cancelling=false;reportOk=report(jobs,root);refresh();
            if(closing)QDialog::reject();
            return;
        }
        if(paused){reportOk=report(jobs,root);refresh();return;}
        auto &job=jobs[cursor];job.state=Tracing;setRow(cursor);
        table.scrollToItem(table.item(cursor,0));refresh();
        worker.setFuture(QtConcurrent::run([path=job.file,n=cursor+1,out=root,p=current,code=engine]{
            return process(path,n,out,p,code);
        }));
    }
    void togglePause(){
        if(!active||cancelling)return;
        paused=!paused;
        if(!paused&&jobs[cursor].state==Waiting)advance();else refresh();
    }
    void cancel(){
        if(!active)return;
        cancelling=true;
        if(jobs[cursor].state==Waiting)advance();else refresh();
    }
    void reject()override{
        if(active){closing=true;cancel();return;}
        QDialog::reject();
    }
    Dialog(QString code,QString file,QWidget *parent):QDialog(parent),engine(code),presets(file,QSettings::IniFormat){
        setWindowTitle("Batch Production Studio");resize(1090,610);
        setStyleSheet("QDialog{background:#eef3f7;} QLabel,QCheckBox{color:#193955;}"
            "QTableWidget{border:1px solid #c7d3df;background:white;alternate-background-color:#f6f9fb;selection-background-color:#c8e8f2;selection-color:#17354c;}"
            "QHeaderView::section{background:#193955;color:white;border:none;padding:8px;}"
            "QProgressBar{border:1px solid #c7d3df;text-align:center;background:white;}"
            "QProgressBar::chunk{background:#62cfbc;}");
        auto *grid=new QGridLayout(this);grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        queueTools=new QWidget;auto *bar=new QHBoxLayout(queueTools);bar->setContentsMargins(0,0,0,0);
        grid->addWidget(queueTools,0,0);
        auto *add=new QPushButton("Add images..."),*remove=new QPushButton("Remove selected"),*clear=new QPushButton("Clear queue");
        bar->addWidget(add);bar->addWidget(remove);bar->addWidget(clear);bar->addStretch();
        table.setColumnCount(6);table.setHorizontalHeaderLabels({"Source image","Status","Inks","Paths","Nodes","Output / issue"});
        table.setEditTriggers(QAbstractItemView::NoEditTriggers);table.setSelectionBehavior(QAbstractItemView::SelectRows);
        table.setAlternatingRowColors(true);table.setShowGrid(false);table.verticalHeader()->hide();
        table.verticalHeader()->setDefaultSectionSize(50);table.setIconSize({52,38});
        table.setColumnWidth(0,205);table.setColumnWidth(1,92);table.setColumnWidth(2,54);
        table.setColumnWidth(3,60);table.setColumnWidth(4,66);table.horizontalHeader()->setStretchLastSection(true);
        grid->addWidget(&table,1,0);
        panel=new QWidget;panel->setFixedWidth(305);grid->addWidget(panel,0,1,2,1);
        auto *form=new QFormLayout(panel);form->setContentsMargins(4,0,0,0);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto heading=[form](QString title){
            auto *label=new QLabel(title);label->setStyleSheet("background:#193955;color:white;font-weight:bold;padding:8px;");
            form->addRow(label);
        };
        heading("01    PRODUCTION PRESET");
        preset.addItem("Load preset...");preset.addItems(presets.childKeys());
        preset.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        auto *save=new QPushButton("Save...");auto *row=new QHBoxLayout;row->addWidget(&preset,1);row->addWidget(save);form->addRow(row);
        mode.addItems({"Colour logo","Auto black and white","Pen centrelines"});form->addRow("Trace mode",&mode);
        colours.setRange(2,8);colours.setValue(5);form->addRow("Max colours",&colours);
        background.addItem("Remove edges",1);background.addItem("Remove globally",3);background.addItem("Keep",0);
        form->addRow("Background",&background);
        smoothing.setRange(0,4);smoothing.setValue(1);form->addRow("Smoothing",&smoothing);
        noise.setRange(1,10000);noise.setSuffix(" px");noise.setValue(6);form->addRow("Min. island",&noise);
        tolerance.setRange(0,5);tolerance.setValue(.65);tolerance.setSingleStep(.05);tolerance.setSuffix(" px");
        form->addRow("Node tolerance",&tolerance);
        heading("02    SVG OUTPUT");
        width.setRange(.1,50000);width.setValue(100);width.setSuffix(" mm");form->addRow("Image width",&width);
        passes.setChecked(true);form->addRow(&passes);
        folder.setReadOnly(true);folder.setPlaceholderText("Output location");
        auto *browse=new QPushButton("Browse...");auto *dest=new QHBoxLayout;
        dest->addWidget(&folder,1);dest->addWidget(browse);form->addRow(dest);
        auto *note=new QLabel("Each image keeps its proportions. Pause and cancel finish the current image first. Completed files stay in the output folder.");
        note->setWordWrap(true);form->addRow(note);
        summary.setStyleSheet("color:#193955;font-weight:bold;");grid->addWidget(&summary,2,0);
        progress.setMinimumHeight(20);grid->addWidget(&progress,3,0,1,2);
        notice.setTextFormat(Qt::PlainText);notice.setWordWrap(true);notice.setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(&notice,4,0,1,2);
        auto *bottom=new QHBoxLayout;grid->addLayout(bottom,5,0,1,2);
        bottom->addWidget(&open);bottom->addWidget(&retry);bottom->addStretch();
        bottom->addWidget(&stop);bottom->addWidget(&pause);bottom->addWidget(&start);
        auto *close=new QPushButton("Close");bottom->addWidget(close);
        for(auto *b:findChildren<QPushButton*>())b->setAutoDefault(false);
        start.setMinimumSize(152,36);add->setMinimumSize(150,36);
        for(auto *b:{add,&start})b->setStyleSheet("QPushButton:enabled{background:#007973;color:white;font-weight:bold;padding:7px 13px;}");
        connect(add,&QPushButton::clicked,this,[this]{
            addFiles(QFileDialog::getOpenFileNames(this,"Add source images",{},"Images (*.png *.jpg *.jpeg *.bmp)"));
        });
        connect(remove,&QPushButton::clicked,this,[this]{
            for(int i=jobs.size()-1;i>=0;--i)if(table.item(i,0)->isSelected()){jobs.removeAt(i);table.removeRow(i);}
            refresh();
        });
        connect(clear,&QPushButton::clicked,this,[this]{jobs.clear();table.setRowCount(0);refresh();});
        connect(&mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int i){
            colours.setEnabled(i==Logo);background.setEnabled(i==Logo);passes.setEnabled(i==Logo);
        });
        connect(&preset,QOverload<int>::of(&QComboBox::activated),this,[this](int i){if(i)restore(preset.currentText());});
        connect(save,&QPushButton::clicked,this,[this]{
            auto name=QInputDialog::getText(this,"Save batch preset","Preset name").trimmed();
            if(name.isEmpty())return;
            if(name.contains('/')||name.contains('\\')||name==preset.itemText(0)||name.size()>60){
                QMessageBox::warning(this,"Preset","Use up to 60 characters without slashes.");return;
            }
            if(presets.contains(name)&&QMessageBox::question(this,"Preset","Replace this preset?")!=QMessageBox::Yes)return;
            try{savePreset(name);}catch(const QString &e){QMessageBox::warning(this,"Preset",e);}
        });
        auto choose=[this]{
            auto destination=QFileDialog::getExistingDirectory(this,"Choose parent folder",folder.text());
            if(!destination.isEmpty())folder.setText(QDir::toNativeSeparators(destination));
        };
        connect(browse,&QPushButton::clicked,this,choose);
        for(auto *button:{&start,&retry})connect(button,&QPushButton::clicked,this,[this,button,choose]{
            if(folder.text().isEmpty())choose();
            if(folder.text().isEmpty())return;
            try{begin(button==&retry);}catch(const QString &e){QMessageBox::warning(this,"Batch",e);}
        });
        connect(&pause,&QPushButton::clicked,this,[this]{togglePause();});
        connect(&stop,&QPushButton::clicked,this,[this]{cancel();});
        connect(close,&QPushButton::clicked,this,&Dialog::reject);
        connect(&open,&QPushButton::clicked,this,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(root));});
        connect(&worker,&QFutureWatcher<Outcome>::finished,this,[this]{
            auto &job=jobs[cursor];job.output=worker.result();
            job.state=job.output.error.isEmpty()?Done:Failed;
            setRow(cursor++);advance();
        });
        refresh();
    }
};
}
