#pragma once
#include "serial_inventory.h"

namespace cutter {
#ifdef Q_OS_WIN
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
    void refresh(const UsbSnapshot &next){
        const auto selected=ports.currentText();
        bool retain=next.ports.contains(selected)&&current.ports.value(selected)==next.ports.value(selected);
        current=next;
        QStringList lines=next.changes(baseline);
        if(lines.isEmpty())lines<<"No changes since the baseline.";
        if(!next.error.isEmpty())lines<<next.error;
        lines<<"\nSERIAL PORTS";
        if(next.ports.isEmpty())lines<<"No serial ports. Check Device Manager and the USB driver.";
        for(auto it=next.ports.cbegin();it!=next.ports.cend();++it)lines<<it.key()+"    "+it->description;
#ifdef Q_OS_WIN
        lines<<"\nPRESENT USB DEVICES    /    Includes unrelated hardware";
        lines<<next.devices.values();
#endif
        auto text=lines.join("\n");
        if(inventory.toPlainText()!=text)inventory.setPlainText(text);
        if(ports.count()!=next.ports.size()||portsList()!=next.ports.keys()){
            ports.clear();ports.addItems(next.ports.keys());
        }
        ports.setCurrentIndex(retain?ports.findText(selected):-1);
        choose.setEnabled(retain);
    }
    QStringList portsList()const{
        QStringList names;
        for(int i=0;i<ports.count();++i)names<<ports.itemText(i);
        return names;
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
        auto resetScan=[this]{baseline=UsbSnapshot::read();refresh(baseline);};
        connect(reset,&QPushButton::clicked,this,resetScan);
        connect(&timer,&QTimer::timeout,this,[this]{refresh(UsbSnapshot::read());});
        resetScan();timer.start(1800);
    }
};
}
