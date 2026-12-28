#pragma once
#include "cutter.h"

namespace cutter {
struct ConnectionWizard:QWizard {
    Profile draft;
    QComboBox port,baud,flow;
    QSpinBox timeout;
    QLabel details,report;
    QPushButton probe{"Check port access"};
    QWizardPage *diagnostics=new QWizardPage;
    bool passed=false;
    ConnectionWizard(Profile p,QWidget *owner):QWizard(owner),draft(p){
        setWindowTitle("Cutting Console   /   Connection wizard");resize(610,435);
        setWizardStyle(QWizard::ModernStyle);
        auto *setup=new QWizardPage;
        setup->setTitle("Connect a serial or USB serial cutter");
        setup->setSubTitle("Match the settings on the cutter panel. 8N1. "+p.language()+"   /   "+p.driver.description());
        auto *form=new QFormLayout(setup);
        auto *rescan=new QPushButton("Refresh");
        auto *row=new QHBoxLayout;row->addWidget(&port,1);row->addWidget(rescan);
        form->addRow("Port",row);
        details.setWordWrap(true);details.setTextFormat(Qt::PlainText);form->addRow(&details);
        baud.addItems(rates());baud.setCurrentText(QString::number(p.baud));
        flow.addItems(flows());flow.setCurrentIndex(p.flow);
        timeout.setRange(2,120);timeout.setSuffix(" s");timeout.setValue(p.timeout);
        form->addRow("Baud rate",&baud);form->addRow("Flow control",&flow);form->addRow("Stall timeout",&timeout);
        addPage(setup);
        diagnostics->setTitle("Check communication settings");
        diagnostics->setSubTitle("Opening a port can toggle hardware control lines. Put the cutter in a safe state before testing.");
        auto *layout=new QVBoxLayout(diagnostics);
        report.setWordWrap(true);report.setTextFormat(Qt::PlainText);
        layout->addWidget(&report);layout->addWidget(&probe);
        auto *note=new QLabel("This check opens and closes the port without sending data. It cannot verify the plotter language, baud agreement or motion. Finish saves the connection to the active cutter profile.");
        note->setWordWrap(true);layout->addWidget(note);layout->addStretch();
        addPage(diagnostics);
        connect(rescan,&QPushButton::clicked,this,[this]{scan();});
        connect(&port,&QComboBox::currentTextChanged,this,[this]{
            details.setText(port.currentIndex()<0?"No ports found. Check the cable and USB serial driver.":port.currentData().toString());
        });
        connect(this,&QWizard::currentIdChanged,this,[this](int){
            if(currentPage()!=diagnostics)return;
            passed=false;button(FinishButton)->setEnabled(false);
            report.setText(QString("%1   /   %2   /   %3 baud   /   %4").arg(draft.name,draft.port).arg(draft.baud).arg(flows()[draft.flow]));
        });
        connect(&probe,&QPushButton::clicked,this,[this]{
            QSerialPort device;
            auto error=openPort(device,draft.port,draft);
            passed=error.isEmpty();
            if(passed)device.close();
            report.setText(passed?draft.port+" opened and closed successfully. No commands sent.":
                error+"\nCheck Device Manager and close other applications using this port.");
            button(FinishButton)->setEnabled(passed);
        });
        scan();
    }
    void scan(){
        QString previous=port.currentText().isEmpty()?draft.port:port.currentText();
        port.clear();
        for(auto info:QSerialPortInfo::availablePorts()){
            auto desc=info.systemLocation()+"   "+info.description()+"   "+info.manufacturer();
            if(info.hasVendorIdentifier()&&info.hasProductIdentifier())
                desc+=QString("\nUSB VID %1   PID %2").arg(info.vendorIdentifier(),4,16,QChar('0')).arg(info.productIdentifier(),4,16,QChar('0')).toUpper();
            if(!info.serialNumber().isEmpty())desc+="   S/N "+info.serialNumber();
            port.addItem(info.portName(),desc);
        }
        port.setCurrentIndex(port.findText(previous));
        if(port.currentIndex()<0)details.setText(port.count()?"Select the cutter port.":"No ports found. Check the cable and USB serial driver.");
    }
    bool validateCurrentPage() override{
        if(currentPage()==diagnostics)return passed;
        if(port.currentIndex()<0){details.setText("Choose a connected serial port and try again.");return false;}
        draft.port=port.currentText();draft.baud=baud.currentText().toInt();draft.flow=flow.currentIndex();draft.timeout=timeout.value();
        return true;
    }
};
}
