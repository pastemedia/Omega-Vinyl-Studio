#pragma once
#include "desktop.h"
#include "usb_finder.h"
#include "plot_output.h"
#include "spool.h"
#include <QtNetwork/QNetworkInterface>

namespace arc {
inline QString networkReport(const QHostAddress &target,const QList<QNetworkAddressEntry> &entries){
    QStringList matches;
    for(const auto &entry:entries){
        if(entry.ip().protocol()!=QAbstractSocket::IPv4Protocol)continue;
        if(entry.ip()==target)return "This is the computer's own address. Check for an IP conflict.";
        if(entry.prefixLength()>0&&target.isInSubnet(entry.ip(),entry.prefixLength()))
            matches<<entry.ip().toString()+"/"+QString::number(entry.prefixLength());
    }
    if(matches.isEmpty())return "No matching local subnet. Check the cable, adapter, subnet mask or router.";
    return "Local subnet match    /    "+matches.join(", ")+"    /    Reachability untested.";
}

struct Station:QDialog {
    enum Action {Create=10,Connect,Review,Preview};
    QLineEdit address;
    QSpinBox port;
    QLabel status,subnet;
    QPushButton test{"Check TCP access"},save{"Save for this profile"};
    QString key;
    plotout::Destination target()const{return {plotout::Tcp,address.text().trimmed(),port.value()};}
    void refresh(){
        auto to=target();
        QHostAddress ip(to.name);
        QList<QNetworkAddressEntry> entries;
        for(const auto &net:QNetworkInterface::allInterfaces())
            if(net.flags().testFlag(QNetworkInterface::IsUp))entries.append(net.addressEntries());
        subnet.setText(plotout::Destination{plotout::Tcp,to.name,1}.valid()?networkReport(ip,entries):"Enter a valid plotter IPv4 address.");
        test.setEnabled(to.valid());save.setEnabled(false);
        status.setText("Use only a documented TCP port. The check opens one connection and sends no plot data.");
    }
    bool eventFilter(QObject *watched,QEvent *event)override{
        if(watched==&port&&event->type()==QEvent::FocusIn)
            QTimer::singleShot(0,&port,&QSpinBox::selectAll);
        return QDialog::eventFilter(watched,event);
    }
    Station(const cutter::Profile &profile,QWidget *owner):QDialog(owner){
        setWindowTitle("ARC Sign X1200TF   /   Standalone setup");desktop::fitScreen(this,760,670);
        const bool active=profile.isArc();
        auto *frame=new QVBoxLayout(this);
        auto *scroll=new QScrollArea;
        scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
        auto *content=new QWidget;
        auto *body=new QVBoxLayout(content);
        body->setContentsMargins(3,3,3,3);body->setSpacing(6);
        scroll->setWidget(content);frame->addWidget(scroll);
        auto section=[&](const QString &caption){
            auto *title=new QLabel(caption);
            title->setStyleSheet("color:#086358;font-weight:bold;padding-top:2px;");
            body->addWidget(title);
        };
        auto info=[&](QString text){
            auto *label=new QLabel(text);label->setWordWrap(true);label->setTextFormat(Qt::PlainText);
            body->addWidget(label);return label;
        };
        auto *header=info("ARC SIGN   /   X1200TF       •       4 ft       /       Ver5.044");
        header->setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:11px;");
        info("Panel reference    •    Scale X 10000    Y 10000    •    Keep these readings unchanged. Verify the plotter units separately.");
        info(active?profile.name+"    /    "+profile.language()+"    /    "+profile.driver.description():
             "No X1200TF profile active. Run diagnostics now or create a standalone profile.");
        auto action=[this](QHBoxLayout *row,QString title,int code,bool enabled,QString tip={}){
            auto *b=new QPushButton(title);b->setEnabled(enabled);
            if(!enabled&&!tip.isEmpty())b->setToolTip(tip);
            row->addWidget(b);
            connect(b,&QPushButton::clicked,this,[this,code]{done(code);});
            return b;
        };
        const QString needProfile="Create and activate an X1200TF profile first.";
        auto *top=new QHBoxLayout;body->addLayout(top);
        action(top,"New X1200TF profile...",Create,true);
        action(top,"Driver Manager...",Review,true);
        section("01    USB connection");
        info("Use the square USB-B port for the PC. Check for a new COM port in Device Manager.");
        auto *usb=new QHBoxLayout;body->addLayout(usb);
        auto *find=new QPushButton("Detect USB devices...");usb->addWidget(find);
        connect(find,&QPushButton::clicked,this,[this]{cutter::UsbFinder finder(this,false);finder.exec();});
        action(usb,"Check USB serial access...",Connect,active,needProfile);
        section("02    LAN diagnostics");
        info("Panel IP 192.168.1.20    •    Mask 255.255.255.0    •    Gateway 192.168.1.1");
        auto *row=new QHBoxLayout;body->addLayout(row);
        if(active)key=spool::destinationKey(profile);
        QSettings prefs("Omega Vinyl Studio","Plotter connections");
        address.setText(active?prefs.value(key+"/address","192.168.1.20").toString():"192.168.1.20");
        port.setRange(0,65535);port.setSpecialValueText("Enter TCP port");
        port.installEventFilter(this);
        if(active)port.setValue(prefs.value(key+"/port",0).toInt());
        row->addWidget(&address,1);row->addWidget(&port);
        auto *recheck=new QPushButton("Refresh adapters");row->addWidget(recheck);
        for(auto *label:{&subnet,&status}){
            label->setWordWrap(true);label->setTextFormat(Qt::PlainText);
            label->setMinimumHeight(2*fontMetrics().lineSpacing()+16);
            label->setStyleSheet("background:#e6f1f5;color:#183850;padding:7px;");body->addWidget(label);
        }
        auto *lan=new QHBoxLayout;body->addLayout(lan);
        lan->addWidget(&test);lan->addWidget(&save);
        save.setToolTip(active?"Run Check TCP access before saving this endpoint for the active X1200TF profile."
                              :"Create and activate an X1200TF profile first to save this endpoint.");
        connect(recheck,&QPushButton::clicked,this,&Station::refresh);
        connect(&address,&QLineEdit::textChanged,this,&Station::refresh);
        connect(&port,QOverload<int>::of(&QSpinBox::valueChanged),this,&Station::refresh);
        connect(&test,&QPushButton::clicked,this,[this]{
            refresh();const auto to=target();
            if(!to.valid())return;
            auto result=plotout::run(this,to,{},4);
            if(target().label()!=to.label())return;
            if(result.cancelled||!result.error.isEmpty()){status.setText(result.error.isEmpty()?QString("Cancelled."):result.error);return;}
            status.setText(to.label()+" opened. Confirm cutter identity and RAW command support separately. Job setup requires a fresh check."
                           +(key.isEmpty()?QString(" Create and activate an X1200TF profile to save this endpoint."):QString()));
            save.setEnabled(!key.isEmpty());
        });
        connect(&save,&QPushButton::clicked,this,[this]{
            if(!save.isEnabled()||key.isEmpty())return;
            QSettings prefs("Omega Vinyl Studio","Plotter connections");
            prefs.setValue(key+"/address",target().name);prefs.setValue(key+"/port",target().port);prefs.sync();
            status.setText(prefs.status()==QSettings::NoError?"Saved locally. Choose Output > Direct TCP / RAW in job setup.":"Could not save the endpoint.");
        });
        section("03    UDisk export");
        info("Choose UDisk in the cut preview. Confirm file support before using the USB-A socket.");
        auto *bottom=new QHBoxLayout;frame->addLayout(bottom);
        action(bottom,"Preview for UDisk...",Preview,active,needProfile);
        action(bottom,"Close",Rejected,true);
        for(auto *button:findChildren<QPushButton*>()){
            button->setAutoDefault(false);button->setMinimumHeight(30);
        }
        test.setStyleSheet("QPushButton:enabled{background:#087870;color:white;font-weight:bold;}");
        body->setSizeConstraint(QLayout::SetMinimumSize);
        address.setAccessibleName("Cutter IPv4 address");port.setAccessibleName("TCP port");
        refresh();
    }
};
}
