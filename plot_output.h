#pragma once
#include <QtWidgets>
#include <QtNetwork/QHostAddress>
#include <atomic>

namespace plotout {
enum Kind { Serial, Tcp, Printer };
struct Destination {
    Kind kind=Serial;
    QString name;
    int port=9100;
    bool valid() const{
        if(kind==Printer)return !name.trimmed().isEmpty()&&!name.contains(QChar(0));
        QHostAddress ip(name);
        return kind==Tcp&&port>0&&port<=65535&&ip.protocol()==QAbstractSocket::IPv4Protocol&&
               ip.toString()==name&&ip.toIPv4Address()>=0x01000000u&&ip.toIPv4Address()<0xe0000000u;
    }
    QString label() const{
        if(kind==Tcp)return "TCP    "+name+":"+QString::number(port);
        if(kind==Printer)return "Windows RAW    "+name;
        return "Serial / USB";
    }
};
struct State {
    std::atomic<bool> stop{false};
    std::atomic<int> bytes{0};
};
struct Result {
    QString error;
    bool cancelled=false;
    int bytes=0;
};
QString transfer(Destination to,const QByteArray &data,int seconds,State &state);
Result run(QWidget *owner,Destination to,QByteArray data,int seconds,std::function<QWidget*(QWidget*)> monitor={});
struct Selector:QDialog {
    QComboBox mode,printers;
    QLineEdit address;
    QSpinBox port;
    QCheckBox verified;
    QLabel status,notice;
    QPushButton test{"Check connection"},use{"Use for this run"},save{"Save destination"};
    bool checked=false;
    Destination destination() const;
    void changed();
    bool eventFilter(QObject *watched,QEvent *event) override;
    Selector(QWidget *owner,QString key,QString language,Destination initial,bool arc=false);
};
}
