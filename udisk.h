#pragma once
#include "spool.h"
#include <QStorageInfo>

namespace udisk {
inline QByteArray payload(const spool::Job &job){
    job.inspect();
    const auto bytes=job.profile.wire(job.data);
    if(bytes.isEmpty())throw QString("The selected profile could not encode this job.");
    return bytes;
}
inline QString validateName(const QString &raw,const QString &folder={},bool dmpl=false){
    const QString base=raw.trimmed().toUpper();
    static const QRegularExpression safe("^[A-Z0-9_-]{1,8}$");
    static const QRegularExpression reserved("^(CON|AUX|PRN|NUL|COM[0-9]|LPT[0-9])$");
    if(!safe.match(base).hasMatch()||reserved.match(base).hasMatch())
        return "Use 1 to 8 letters, digits, underscores or hyphens. Avoid reserved device names.";
    if(!folder.trimmed().isEmpty()&&QFileInfo(folder).isDir()){
        const QString path=QDir(folder).absoluteFilePath(base+(dmpl?".DMPL":".PLT"));
        if(QFileInfo::exists(path))return "This name already exists in the chosen folder. Choose another name.";
    }
    return {};
}
inline QString nextFreeName(const QString &folder,bool dmpl){
    const QString ext=dmpl?".DMPL":".PLT";
    if(folder.trimmed().isEmpty()||!QFileInfo(folder).isDir())return "JOB001";
    QDir dir(folder);
    for(int n=1;n<=999;++n){
        const QString candidate=QString("JOB%1").arg(n,3,10,QChar('0'));
        if(!QFileInfo::exists(dir.absoluteFilePath(candidate+ext)))return candidate;
    }
    return "JOB001";
}
inline QString writeFile(const QString &folder,QString base,const spool::Job &job){
    base=base.trimmed().toUpper();
    const QString nameError=validateName(base);
    if(!nameError.isEmpty())throw nameError;
    if(folder.trimmed().isEmpty()||!QFileInfo(folder).isDir())throw QString("Select an existing destination folder.");
    const auto data=payload(job);
    QStorageInfo drive(folder);
    if(!drive.isValid()||!drive.isReady()||drive.isReadOnly()||
       (drive.bytesAvailable()>=0&&drive.bytesAvailable()<data.size()))throw QString("Check drive access and available space.");
    const QString path=QDir(folder).absoluteFilePath(base+(job.profile.dmpl?".DMPL":".PLT"));
    if(QFileInfo::exists(path))throw QString("This name already exists. Choose another name.");
    QTemporaryFile temp(QDir(folder).absoluteFilePath(".omega-XXXXXX"));
    if(!temp.open()||temp.write(data)!=data.size()||!temp.flush()||!temp.seek(0)||temp.readAll()!=data)
        throw QString("Write or read-back failed. Check the drive and free space.");
    temp.close();
    // QFile::rename refuses existing destinations, including a concurrent export.
    if(!temp.rename(path))throw QString("Cannot create the file. Check for an existing name or a disconnected drive.");
    temp.setAutoRemove(false);
    QFile saved(path);
    if(!saved.open(QIODevice::ReadOnly)||saved.size()!=data.size()||saved.readAll()!=data){
        saved.close();
        const bool removed=QFile::remove(path);
        throw removed?QString("Final verification failed. The unverified file was removed. Check the drive.")
                     :QString("Final verification failed and the file could not be deleted. Remove it manually and do not run it.");
    }
    return QDir::toNativeSeparators(path);
}
inline void exportJob(QWidget *owner,const spool::Job &job){
    QDialog dialog(owner);dialog.setWindowTitle("UDisk   /   Offline plot");dialog.resize(580,360);
    QFormLayout form(&dialog);
    QLabel summary,warning,validation;
    for(auto *label:{&summary,&warning,&validation}){label->setWordWrap(true);label->setTextFormat(Qt::PlainText);}
    summary.setText(QString("%1    /    %2\n%3 × %4 mm    /    %5 passes    /    %6 bytes")
        .arg(job.profile.name,job.profile.language()).arg(job.width).arg(job.height).arg(job.passes).arg(payload(job).size()));
    summary.setStyleSheet("background:#19334c;color:white;padding:12px;font-weight:bold;");form.addRow(&summary);
    warning.setText(job.profile.isArc()
        ?"Select a flash drive or staging folder. This writes standard plot commands only. The X1200TF UDisk format is unconfirmed. Check the manual before loading any file. Use a pen for the first test."
        :"Select a flash drive or staging folder. This writes standard plot commands only. Confirm your cutter's UDisk file format and filesystem requirements before loading. Use a pen for the first test.");
    form.addRow(&warning);
    QSettings prefs("Omega Vinyl Studio","UDisk");
    QString initialDir=prefs.value("lastFolder").toString();
    if(!initialDir.isEmpty()&&!QFileInfo(initialDir).isDir())initialDir.clear();
    QLineEdit folder(initialDir),base(nextFreeName(initialDir,job.profile.dmpl));
    folder.setReadOnly(true);folder.setPlaceholderText("Choose a flash drive or staging folder");
    base.setMaxLength(8);
    QPushButton browse("Choose folder...");
    auto *destination=new QHBoxLayout;destination->addWidget(&folder,1);destination->addWidget(&browse);
    form.addRow("Destination",destination);
    auto *file=new QHBoxLayout;file->addWidget(&base);file->addWidget(new QLabel(job.profile.dmpl?".DMPL":".PLT"));form.addRow("File name",file);
    validation.setStyleSheet("color:#a13c21;font-weight:bold;");
    form.addRow(&validation);
    QCheckBox confirm("I reviewed the preview, profile, format and destination");form.addRow(&confirm);
    QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel);form.addRow(&buttons);
    auto update=[&]{
        const QString issue=validateName(base.text(),folder.text(),job.profile.dmpl);
        validation.setText(issue);validation.setVisible(!issue.isEmpty());
        buttons.button(QDialogButtonBox::Save)->setEnabled(confirm.isChecked()&&!folder.text().isEmpty()&&issue.isEmpty());
    };
    QObject::connect(&browse,&QPushButton::clicked,&dialog,[&]{
        auto dir=QFileDialog::getExistingDirectory(&dialog,"Choose UDisk or staging folder",folder.text());
        if(!dir.isEmpty()){
            folder.setText(dir);
            if(!validateName(base.text(),dir,job.profile.dmpl).isEmpty())base.setText(nextFreeName(dir,job.profile.dmpl));
            confirm.setChecked(false);update();
        }
    });
    QObject::connect(&base,&QLineEdit::textChanged,&dialog,[&]{confirm.setChecked(false);update();});
    QObject::connect(&confirm,&QCheckBox::toggled,&dialog,update);
    QObject::connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(&buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        try{
            auto path=writeFile(folder.text(),base.text(),job);
            prefs.setValue("lastFolder",folder.text());prefs.sync();
            QMessageBox::information(&dialog,"UDisk verified",path+"\nFile contents verified. Safely eject the drive before disconnecting.");
            dialog.accept();
        }catch(const QString &error){QMessageBox::warning(&dialog,"UDisk export",error);update();}
    });
    update();dialog.exec();
}
}
