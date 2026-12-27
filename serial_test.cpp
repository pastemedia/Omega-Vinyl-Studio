// Linux-only integration test. All traffic is confined to a new pseudo-terminal.
#include "cutter.h"
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
int main(int argc,char **argv){
    QApplication app(argc,argv);
    int master=posix_openpt(O_RDWR|O_NOCTTY|O_NONBLOCK);
    if(master<0||grantpt(master)||unlockpt(master))return 1;
    QSerialPort port;
    port.setPortName(QString::fromLocal8Bit(ptsname(master)));
    if(!port.open(QIODevice::WriteOnly)){qWarning()<<port.errorString();return 2;}
    QByteArray job("IN;PA;PU200,200;PD600,600;PU;");
    job=job.repeated(150);
    auto error=cutter::transfer(port,job,2,nullptr);
    if(!error.isEmpty()){qWarning()<<error;return 3;}
    QByteArray echoed;char buf[1024];int n;
    while((n=read(master,buf,sizeof buf))>0)echoed.append(buf,n);
    if(echoed!=job)return 4;
    qInfo()<<"exact transfer"<<echoed.size();
    // Leave the peer unread until the output queue blocks.
    error=cutter::transfer(port,job.repeated(200),1,nullptr);
    if(!error.contains("stalled"))return 6;
    QTimer::singleShot(20,[]{
        for(auto *widget:QApplication::topLevelWidgets())
            if(auto *progress=qobject_cast<QProgressDialog*>(widget))progress->close();
    });
    error=cutter::transfer(port,job.repeated(200),2,nullptr);
    if(!error.contains("cancelled"))return 7;
    QTimer::singleShot(10,[master]{close(master);});
    error=cutter::transfer(port,job.repeated(200),2,nullptr);
    qInfo()<<"disconnect"<<error;
    if(error.isEmpty())return 5;
    return 0;
}
