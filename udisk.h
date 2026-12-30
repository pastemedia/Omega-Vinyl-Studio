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
inline QString writeFile(const QString &folder,QString base,const spool::Job &job){
    base=base.trimmed().toUpper();
    static const QRegularExpression safe("^[A-Z0-9_-]{1,8}$");
    static const QRegularExpression reserved("^(CON|AUX|PRN|NUL|COM[0-9]|LPT[0-9])$");
    if(!safe.match(base).hasMatch()||reserved.match(base).hasMatch())
        throw QString("Use 1 to 8 letters, digits, underscores or hyphens. Avoid reserved device names.");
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
    if(!saved.open(QIODevice::ReadOnly)||saved.size()!=data.size()||saved.readAll()!=data)
        throw QString("Final verification failed. Do not run this file. Check the drive.");
    return QDir::toNativeSeparators(path);
}
inline void exportJob(QWidget *owner,const spool::Job &job){
    QDialog dialog(owner);dialog.setWindowTitle("UDisk   /   Offline plot");dialog.resize(560,320);
    QFormLayout form(&dialog);
    QLabel summary,warning;
    for(auto *label:{&summary,&warning}){label->setWordWrap(true);label->setTextFormat(Qt::PlainText);}
    summary.setText(QString("%1    /    %2\n%3 × %4 mm    /    %5 passes    /    %6 bytes")
        .arg(job.profile.name,job.profile.language()).arg(job.width).arg(job.height).arg(job.passes).arg(payload(job).size()));
    summary.setStyleSheet("background:#19334c;color:white;padding:12px;font-weight:bold;");form.addRow(&summary);
    warning.setText("Select a flash drive or staging folder. This writes standard plot commands only. The X1200TF UDisk format is unconfirmed. Check the manual before loading any file. Use a pen for the first test.");
    form.addRow(&warning);
    QLineEdit folder,base("JOB001");folder.setReadOnly(true);base.setMaxLength(8);
    QPushButton browse("Choose folder...");
    auto *destination=new QHBoxLayout;destination->addWidget(&folder,1);destination->addWidget(&browse);
    form.addRow("Destination",destination);
    auto *file=new QHBoxLayout;file->addWidget(&base);file->addWidget(new QLabel(job.profile.dmpl?".DMPL":".PLT"));form.addRow("File name",file);
    QCheckBox confirm("I reviewed the preview, profile, format and destination");form.addRow(&confirm);
    QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel);form.addRow(&buttons);
    auto update=[&]{buttons.button(QDialogButtonBox::Save)->setEnabled(confirm.isChecked()&&!folder.text().isEmpty()&&!base.text().trimmed().isEmpty());};
    QObject::connect(&browse,&QPushButton::clicked,&dialog,[&]{
        auto dir=QFileDialog::getExistingDirectory(&dialog,"Choose UDisk or staging folder",folder.text());
        if(!dir.isEmpty()){folder.setText(dir);confirm.setChecked(false);update();}
    });
    QObject::connect(&base,&QLineEdit::textChanged,&dialog,[&]{confirm.setChecked(false);update();});
    QObject::connect(&confirm,&QCheckBox::toggled,&dialog,update);
    QObject::connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(&buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        try{
            auto path=writeFile(folder.text(),base.text(),job);
            QMessageBox::information(&dialog,"UDisk verified",path+"\nFile contents verified. Safely eject the drive before disconnecting.");
            dialog.accept();
        }catch(const QString &error){QMessageBox::warning(&dialog,"UDisk export",error);}
    });
    update();dialog.exec();
}
}
