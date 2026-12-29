// Loopback only. Simulate a dropped connection, a full receive buffer and a user stop.
#include "plot_output.h"
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>
int main(int argc,char **argv){
 QApplication app(argc,argv);
 using namespace plotout;
 QByteArray job(16000000,'x');
 for(int scenario=0;scenario<3;scenario++){
    QTcpServer local;
    if(!local.listen(QHostAddress::LocalHost,0))return 1;
    Destination to{Tcp,"127.0.0.1",int(local.serverPort())};
    int count=0;
    QObject::connect(&local,&QTcpServer::newConnection,&local,[&]{
        ++count;
        auto *peer=local.nextPendingConnection();peer->setReadBufferSize(1);
        if(scenario==0)peer->abort();
        if(scenario==2)QTimer::singleShot(100,&local,[&]{
            if(auto *p=qobject_cast<QDialog*>(app.activeModalWidget()))p->reject();
        });
    });
    auto r=run(nullptr,to,job,1);
    qInfo()<<scenario<<r.error<<r.cancelled<<r.bytes<<count;
    if(r.error.isEmpty()||r.bytes>=job.size()||count!=1||r.cancelled!=(scenario==2))return 2;
 }
}
