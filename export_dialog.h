#pragma once
#include "art_export.h"

namespace exporting {
struct File {Format format;QString colour,name;};
inline QVector<File> fileList(const Page &page,const QList<Format> &formats,int split,
                              QString project,QString pattern,int dpi){
    if(formats.isEmpty())throw QString("Choose at least one file format.");
    if(pattern.trimmed().isEmpty())throw QString("Enter a filename template.");
    project.replace(QRegularExpression(R"([<>:"/\\|?*{}\x00-\x1f])"),"_");
    if(project.isEmpty())project="Design";
    QStringList channels;
    if(split!=1)channels<<QString();
    if(split!=0)channels+=page.colours();
    if(channels.size()*formats.size()>500)throw QString("More than 500 files. Choose fewer colours or formats.");
    QVector<File> files;
    QSet<QString> unique;
    const QRegularExpression forbidden(R"([<>:"/\\|?*{}\x00-\x1f]|^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|$))",
                                       QRegularExpression::CaseInsensitiveOption);
    for(auto format:formats){
        validate(page,format,dpi);
        QString suffix=extensions()[format];
        for(int i=0;i<channels.size();++i){
            const auto colour=channels[i];
            QString name=pattern.trimmed();
            name.replace("{project}",project).replace("{colour}",colour.isEmpty()?"all":colour.mid(1))
                .replace("{index}",QString::number(i+1).rightJustified(2,'0')).replace("{format}",suffix);
            if(name.isEmpty()||name.size()>120||name.endsWith('.')||name.endsWith(' ')||name.contains(forbidden))
                throw QString("Invalid filename or unknown placeholder. Use a simple name up to 120 characters.");
            name+="."+suffix;
            if(unique.contains(name.toCaseFolded()))throw QString("Duplicate names. Include {colour} or {index}.");
            unique.insert(name.toCaseFolded());files.append({format,colour,name});
        }
    }
    return files;
}
inline QString batch(QString parent,const Page &page,const QVector<File> &files,int dpi,
                     std::function<bool(int)> cancelled={}){
    QTemporaryDir folder(QDir(parent).filePath("Omega-export-XXXXXX"));
    if(!folder.isValid())throw QString("Cannot create an export folder.");
    for(int i=0;i<files.size();++i){
        if(cancelled&&cancelled(i))return {};
        auto &f=files[i];
        writeFile(folder.filePath(f.name),page.separate(f.colour),f.format,dpi);
    }
    folder.setAutoRemove(false);return folder.path();
}
struct Dialog:QDialog {
    Layers all,selection;
    QRectF media;
    QString project;
    QGraphicsScene scene;
    QGraphicsView view{&scene};
    QComboBox scope,bounds,split;
    QDoubleSpinBox width,height;
    QCheckBox lock{"Lock proportions"};
    QSpinBox dpi;
    QLineEdit pattern;
    QListWidget outputs;
    QLabel status,details;
    QDialogButtonBox buttons{QDialogButtonBox::Save|QDialogButtonBox::Cancel};
    QVector<QCheckBox*> formats;
    Page page;
    QVector<File> files;
    Dialog(Layers art,Layers selected,QRectF sheet,QString title,QWidget *owner):
        QDialog(owner),all(art),selection(selected),media(sheet),project(title){
        setWindowTitle("Export artwork   /   Omega Vinyl Studio");resize(995,655);
        setStyleSheet("QDialog {background:#edf3f7;} QLabel,QCheckBox {color:#19374d;}"
            "QListWidget,QGraphicsView {background:white;border:1px solid #c7d5df;}"
            "QListWidget::item {padding:4px;} QListWidget::item:selected {background:#17697a;color:white;}"
            "QPushButton {padding:5px 12px;} QDoubleSpinBox,QSpinBox,QLineEdit,QComboBox {padding:3px;}");
        auto *grid=new QGridLayout(this);grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        auto heading=[](QString title){
            auto *label=new QLabel(title);label->setStyleSheet("background:#18334e;color:white;font-weight:bold;padding:7px;");
            return label;
        };
        grid->addWidget(heading("OUTPUT PREVIEW"),0,0);
        grid->addWidget(heading("EXPORT SETTINGS"),0,1);
        grid->addWidget(&view,1,0);view.setRenderHint(QPainter::Antialiasing);
        view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);view.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view.setBackgroundBrush(QColor("#d3dfe7"));
        auto *form=new QFormLayout;grid->addLayout(form,1,1);form->setVerticalSpacing(7);
        scope.addItem("All visible artwork");if(!selection.isEmpty())scope.addItem("Selected artwork");
        bounds.addItems({"Artwork bounds","Whole sheet"});
        form->addRow("Include",&scope);form->addRow("Page",&bounds);
        for(auto *box:{&width,&height}){
            box->setDecimals(3);box->setRange(.001,50000);box->setSuffix(" mm");box->setKeyboardTracking(false);
        }
        form->addRow("Width",&width);form->addRow("Height",&height);
        lock.setChecked(true);
        auto *sizeRow=new QHBoxLayout;sizeRow->addWidget(&lock);
        auto *reset=new QPushButton("Actual size");sizeRow->addWidget(reset);form->addRow(sizeRow);
        auto *choices=new QHBoxLayout;
        for(auto ext:extensions()){
            auto *check=new QCheckBox(ext.toUpper());choices->addWidget(check);formats<<check;
            connect(check,&QCheckBox::toggled,this,[this]{refresh();});
        }
        form->addRow(choices);
        dpi.setRange(36,1200);dpi.setValue(300);dpi.setSuffix(" dpi");dpi.setKeyboardTracking(false);
        form->addRow("PNG resolution",&dpi);
        split.addItems({"Composite","One per colour","Composite + colours"});
        form->addRow("Files",&split);
        pattern.setText("{project}-{colour}");
        form->addRow("Filename",&pattern);
        form->addRow(new QLabel("Use {project}, {colour}, {format} or {index}."));
        outputs.setMinimumSize(345,110);form->addRow(&outputs);
        auto *note=new QLabel("Select a file to preview. Exports omit guides, cutter settings, copies and weed borders.");
        note->setWordWrap(true);note->setMaximumWidth(350);form->addRow(note);
        details.setTextFormat(Qt::PlainText);details.setWordWrap(true);status.setWordWrap(true);
        grid->addWidget(&details,2,0);grid->addWidget(&status,3,0);grid->addWidget(&buttons,3,1);
        buttons.button(QDialogButtonBox::Save)->setStyleSheet("QPushButton:enabled {background:#087870;color:white;font-weight:bold;}");
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(&buttons,&QDialogButtonBox::accepted,this,[this]{publish();});
        connect(&outputs,&QListWidget::currentRowChanged,this,[this]{draw();});
        for(auto *combo:{&scope,&bounds})connect(combo,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{actual();});
        connect(reset,&QPushButton::clicked,this,[this]{actual();});
        connect(&width,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{resizePage(true);});
        connect(&height,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{resizePage(false);});
        connect(&lock,&QCheckBox::toggled,this,[this]{resizePage(true);});
        connect(&split,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{refresh();});
        connect(&pattern,&QLineEdit::textChanged,this,[this]{refresh();});
        connect(&dpi,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{refresh();});
        formats[Svg]->setChecked(true);actual();
    }
    const Layers &art() const{return scope.currentIndex()?selection:all;}
    QRectF frame() const{return bounds.currentIndex()?media:extent(art());}
    void actual(){
        auto box=frame();
        QSignalBlocker w(width),h(height);
        width.setValue(box.width());height.setValue(box.height());refresh();
    }
    void resizePage(bool horizontal){
        auto box=frame();
        if(lock.isChecked()&&!box.isEmpty()){
            QSignalBlocker w(width),h(height);
            if(horizontal)height.setValue(width.value()*box.height()/box.width());
            else width.setValue(height.value()*box.width()/box.height());
        }
        refresh();
    }
    void refresh(){
        auto *save=buttons.button(QDialogButtonBox::Save);
        int row=outputs.currentRow();
        QSignalBlocker block(outputs);outputs.clear();files.clear();scene.clear();details.clear();
        save->setEnabled(false);
        dpi.setEnabled(formats[Png]->isChecked());
        try{
            QList<Format> chosen;
            for(int i=0;i<formats.size();++i)if(formats[i]->isChecked())chosen<<Format(i);
            auto box=frame();
            QSizeF size(width.value(),height.value());
            if(lock.isChecked()&&!box.isEmpty()){
                double expected=width.value()*box.height()/box.width();
                if(expected>50000.001||expected<.0005||std::abs(expected-height.value())>.00051)
                    throw QString("Dimensions exceed limits. Reduce size or unlock proportions.");
            }
            page=compose(art(),box,size);
            files=fileList(page,chosen,split.currentIndex(),project,pattern.text(),dpi.value());
            for(auto &file:files)outputs.addItem(file.name);
            outputs.setCurrentRow(qBound(0,row,files.size()-1));
            save->setText(files.size()==1?"Export...":QString("Export %1 files...").arg(files.size()));
            save->setEnabled(true);
            status.setText(QString("%1 colours    /    %2 files    /    %3 × %4 mm")
                .arg(page.colours().size()).arg(files.size()).arg(size.width()).arg(size.height()));
            draw();
        }catch(const QString &message){status.setText(message);}
    }
    void draw(){
        int row=outputs.currentRow();if(row<0||row>=files.size())return;
        auto &file=files[row];auto chosen=page.separate(file.colour);
        scene.clear();scene.setSceneRect(QRectF(QPointF(),page.mm));
        QBrush paper(Qt::white);
        if(file.format==Png){
            QPixmap check(20,20);check.fill(Qt::white);
            QPainter p(&check);p.fillRect(0,0,10,10,QColor("#e0e6ec"));p.fillRect(10,10,10,10,QColor("#e0e6ec"));p.end();
            paper=QBrush(check);
            double ratio=qMin(view.viewport()->width()/page.mm.width(),view.viewport()->height()/page.mm.height());
            paper.setTransform(QTransform::fromScale(1/ratio,1/ratio));
        }
        scene.addRect(scene.sceneRect(),QPen(Qt::NoPen),paper);
        for(auto &part:chosen.layers){
            if(file.format==Dxf)scene.addPath(part.path,QPen(part.colour,0));
            else scene.addPath(part.path,linePen(part,page.pen),fill(part));
        }
        QString info=file.name;
        if(file.format==Dxf)info+="   /   Millimetre polylines";
        if(file.format==Png){
            auto pixels=page.pixels(dpi.value());
            info+=QString("   /   %1 × %2 px   /   Transparent").arg(pixels.width()).arg(pixels.height());
        }
        details.setText(info);view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
    }
    void resizeEvent(QResizeEvent *event) override{
        QDialog::resizeEvent(event);QTimer::singleShot(0,this,[this]{draw();});
    }
    void publish(){
        if(files.isEmpty())return;
        try{
            if(files.size()==1){
                auto file=files.first();auto ext=extensions()[file.format];
                auto dest=QFileDialog::getSaveFileName(this,"Export artwork",file.name,ext.toUpper()+" (*."+ext+")");
                if(dest.isEmpty())return;
                if(!dest.endsWith("."+ext,Qt::CaseInsensitive)){
                    QMessageBox::warning(this,"Filename","Use the ."+ext+" extension.");return;
                }
                writeFile(dest,page.separate(file.colour),file.format,dpi.value());
            }else{
                auto parent=QFileDialog::getExistingDirectory(this,"Choose parent for a new export folder");
                if(parent.isEmpty())return;
                QProgressDialog progress("Exporting artwork...","Cancel",0,files.size(),this);
                progress.setWindowModality(Qt::WindowModal);progress.setMinimumDuration(0);
                auto path=batch(parent,page,files,dpi.value(),[&](int i){
                    progress.setValue(i);QCoreApplication::processEvents();return progress.wasCanceled();
                });
                progress.close();if(path.isEmpty())return;
                QMessageBox::information(this,"Export complete",QDir::toNativeSeparators(path));
            }
            accept();
        }catch(const QString &error){QMessageBox::warning(this,"Export failed",error);}
    }
};
} // namespace exporting
