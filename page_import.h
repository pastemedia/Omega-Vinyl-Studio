#pragma once
#include <QtWidgets>

namespace artwork {
inline QString renderer(){
#ifdef Q_OS_WIN
    for(auto env:{"ProgramW6432","ProgramFiles","ProgramFiles(x86)"}){
        QString base=qEnvironmentVariable(env);
        if(base.isEmpty())continue;
        QDir root(base+"/gs");
        for(auto folder:root.entryList({"gs10.*","gs11.*"},QDir::Dirs,QDir::Name|QDir::Reversed)){
            for(auto exe:{"gswin64c.exe","gswin32c.exe"}){
                auto path=root.filePath(folder+"/bin/"+exe);
                if(QFileInfo(path).isFile())return path;
            }
        }
    }
#else
    for(auto path:{"/usr/bin/gs","/usr/local/bin/gs"})if(QFileInfo(path).isExecutable())return path;
#endif
    return {};
}

struct Page {
    QImage image;
    double width=0;
    QString error;
    bool cancelled=false;
};
inline Page render(const QString &program,const QString &file,bool eps,int page,QWidget *parent){
    Page result;
    QTemporaryDir dir;
    const auto input=eps?"source.eps":"source.pdf";
    if(!dir.isValid()||!QFile::copy(file,dir.filePath(input))){
        result.error="Cannot copy the document into temporary storage.";return result;
    }
    QStringList args{"-q","-dSAFER","-dBATCH","-dNOPAUSE","-dPDFSTOPONERROR","-sDEVICE=png16m",
                     "-dTextAlphaBits=4","-dGraphicsAlphaBits=4","-r144","-sOutputFile=page.png"};
    if(eps)args<<"-dEPSCrop";
    else args<<"-dUseCropBox"<<QString("-dFirstPage=%1").arg(page)<<QString("-dLastPage=%1").arg(page);
    args<<"-f"<<input;
    QProcess process;
    auto env=QProcessEnvironment::systemEnvironment();
    env.remove("GS_OPTIONS");env.remove("GS_LIB");
    process.setProcessEnvironment(env);
    process.setWorkingDirectory(dir.path());
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    QProgressDialog progress("Rendering page for tracing...","Cancel",0,0,parent);
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setMinimumDuration(300);
    QElapsedTimer elapsed;elapsed.start();
    process.start(program,args,QIODevice::ReadOnly);
    if(!process.waitForStarted(5000)){result.error="Ghostscript could not start.";return result;}
    auto output=dir.filePath("page.png");
    while(!process.waitForFinished(50)&&process.state()!=QProcess::NotRunning){
        QCoreApplication::processEvents();
        if(progress.wasCanceled()||elapsed.elapsed()>30000||QFileInfo(output).size()>64000000){
            result.cancelled=progress.wasCanceled();
            process.kill();process.waitForFinished(2000);
            result.error="Page exceeded the import time or size limit.";return result;
        }
    }
    QImageReader reader(output,"png");
    QSize size=reader.size();
    if(process.exitStatus()!=QProcess::NormalExit||process.exitCode()!=0||size.isEmpty()){
        result.error="Cannot render this page. Check the page number, file format and password protection.";return result;
    }
    if(qint64(size.width())*size.height()>24000000||QFileInfo(output).size()>64000000){
        result.error="Page too large. Crop the source page and try again.";return result;
    }
    result.width=size.width()*25.4/144;
    if(qMax(size.width(),size.height())>1200)
        reader.setScaledSize(size.scaled(1200,1200,Qt::KeepAspectRatio).expandedTo(QSize(1,1)));
    result.image=reader.read();
    if(result.image.isNull())result.error=reader.errorString();
    return result;
}
} // namespace artwork
