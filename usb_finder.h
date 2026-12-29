#pragma once
#include "serial_inventory.h"

namespace cutter {
#ifdef Q_OS_WIN
bool usbDeviceChange(void *message);
QMap<QString,QString> presentUsbDevices(QString &error);
#endif

struct UsbSnapshot {
    SerialInventory ports;
    QMap<QString,QString> devices;
    QString error;
    static UsbSnapshot read(){
        UsbSnapshot snapshot;
        snapshot.ports=serialInventory();
#ifdef Q_OS_WIN
        snapshot.devices=presentUsbDevices(snapshot.error);
#endif
        return snapshot;
    }
    QStringList changes(const UsbSnapshot &before)const{
        QStringList lines;
        for(auto it=ports.cbegin();it!=ports.cend();++it){
            if(!before.ports.contains(it.key()))lines<<"New serial port    "+it.key();
            else if(!(before.ports.value(it.key())==it.value()))lines<<"Changed serial port    "+it.key();
        }
        for(const auto &name:before.ports.keys())if(!ports.contains(name))lines<<"Removed serial port    "+name;
        if(error.isEmpty()&&before.error.isEmpty()){
            for(auto it=devices.cbegin();it!=devices.cend();++it)
                if(!before.devices.contains(it.key()))lines<<"New USB    "+it.value();
            for(auto it=before.devices.cbegin();it!=before.devices.cend();++it)
                if(!devices.contains(it.key()))lines<<"Removed USB    "+it.value();
        }
        return lines;
    }
};

// Show both inventories independently. A matching bridge chip is not proof of cutter identity.
struct UsbFinder:QDialog {
    UsbSnapshot baseline,current;
    QPlainTextEdit inventory;
    QComboBox ports;
    QPushButton choose{"Use selected port"};
    QTimer timer;
#ifdef Q_OS_WIN
    // Windows 7 broadcasts WM_DEVICECHANGE to top-level windows. Coalesce
    // bursts while the driver loads and retain a slow fallback for missed events.
    QTimer settle;
    bool nativeEvent(const QByteArray &type,void *message,long *result)override{
        if(isVisible()&&usbDeviceChange(message))settle.start(350);
        return QDialog::nativeEvent(type,message,result);
    }
#endif
    bool initialized=false;
    void refresh(const UsbSnapshot &next,bool reset=false){
        if(!reset&&initialized&&next.ports==current.ports&&next.devices==current.devices&&next.error==current.error)return;
        initialized=true;
        if(reset)baseline=next;
        const auto selected=ports.currentText();
        bool retain=!reset&&next.ports.contains(selected)&&current.ports.value(selected)==next.ports.value(selected);
        const bool rebuild=next.ports.keys()!=current.ports.keys();
        current=next;
        QStringList lines=next.changes(baseline);
        if(!next.error.isEmpty())lines<<next.error;
        else if(!baseline.error.isEmpty())lines<<"Initial USB scan failed. Set a new baseline.";
        if(lines.isEmpty())lines<<"No changes since the baseline.";
        lines<<"\nSERIAL PORTS";
        if(next.ports.isEmpty())lines<<"No serial ports. Check Device Manager and the USB driver.";
        for(auto it=next.ports.cbegin();it!=next.ports.cend();++it)lines<<it.key()+"    "+it->description;
#ifdef Q_OS_WIN
        lines<<"\nPRESENT USB DEVICES    /    Includes unrelated hardware";
        lines<<next.devices.values();
#endif
        inventory.setPlainText(lines.join("\n"));
        QSignalBlocker guard(ports);
        if(rebuild){
            ports.clear();ports.addItems(next.ports.keys());
        }
        ports.setCurrentIndex(retain?ports.findText(selected):-1);
        choose.setEnabled(retain);
    }
    UsbFinder(QWidget *owner,bool selecting):QDialog(owner){
        setWindowTitle("Detect USB cutter");resize(690,490);
        auto *layout=new QVBoxLayout(this);
        auto *note=new QLabel("With the cutter idle and ArtCut closed, start with the cable unplugged. Set baseline, then plug in one cutter. Confirm the new port in Device Manager. Detection sends no commands.");
        note->setWordWrap(true);layout->addWidget(note);
        auto *reset=new QPushButton("Set baseline now");layout->addWidget(reset);
        inventory.setReadOnly(true);layout->addWidget(&inventory,1);
        auto *help=new QLabel("USB without a COM port? Check the vendor driver and Devices and Printers. Use Windows printer / RAW only for a verified compatible queue. Never guess a COM port.");
        help->setWordWrap(true);layout->addWidget(help);
        auto *row=new QHBoxLayout;layout->addLayout(row);
        if(selecting){row->addWidget(&ports,1);row->addWidget(&choose);}
        else{ports.hide();choose.hide();}
        auto *close=new QPushButton("Close");row->addWidget(close);
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&ports,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int i){choose.setEnabled(i>=0);});
        connect(&choose,&QPushButton::clicked,this,[this]{
            refresh(UsbSnapshot::read());
            if(ports.currentIndex()>=0)accept();
        });
        auto resetScan=[this]{refresh(UsbSnapshot::read(),true);};
        connect(reset,&QPushButton::clicked,this,resetScan);
        auto scan=[this]{if(isVisible()&&!isMinimized())refresh(UsbSnapshot::read());};
        connect(&timer,&QTimer::timeout,this,scan);
        resetScan();
#ifdef Q_OS_WIN
        settle.setSingleShot(true);
        connect(&settle,&QTimer::timeout,this,scan);
        timer.start(10000);
#else
        timer.start(1800);
#endif
    }
};
}
