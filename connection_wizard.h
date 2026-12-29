#pragma once
#include "cutter.h"

namespace cutter {
struct ConnectionWizard:QWizard {
    Profile draft;
    QComboBox port,baud,flow;
    QSpinBox timeout;
    QLabel details,report;
    QCheckBox bindAdapter{"Require this USB adapter for serial output"};
    void updateAdapter(){
        auto id=port.currentData(Qt::UserRole+1).toString();
        bindAdapter.setEnabled(!id.isEmpty()||!draft.adapter.isEmpty());
        bindAdapter.setChecked(!draft.adapter.isEmpty());
        details.setText(port.currentIndex()<0?"Choose a listed port.":port.currentData().toString());
        if(!draft.adapter.isEmpty())details.setText(details.text()+"\nRequired adapter   "+draft.adapter);
        else if(id.isEmpty())details.setText(details.text()+"\nBinding needs USB VID, PID and serial number.");
    }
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
        form->addRow(&bindAdapter);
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
        connect(&port,&QComboBox::currentTextChanged,this,[this]{updateAdapter();});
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
                error);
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
            port.addItem(info.portName(),desc);port.setItemData(port.count()-1,adapterId(info),Qt::UserRole+1);
        }
        port.setCurrentIndex(port.findText(previous));updateAdapter();
        if(port.currentIndex()<0)details.setText(port.count()?"Select the cutter port.":"No ports found. Check the cable and USB serial driver.");
    }
    bool validateCurrentPage() override{
        if(currentPage()==diagnostics)return passed;
        if(port.currentIndex()<0){details.setText("Choose a connected serial port and try again.");return false;}
        auto id=port.currentData(Qt::UserRole+1).toString();
        if(bindAdapter.isChecked()&&(id.isEmpty()||!matchesAdapter(draft,id))){
            details.setText("Adapter missing or different. Reconnect the saved adapter. To remove the binding, clear the checkbox and repeat the access test.");return false;
        }
        draft.adapter=bindAdapter.isChecked()?id:QString();
        draft.port=port.currentText();draft.baud=baud.currentText().toInt();draft.flow=flow.currentIndex();draft.timeout=timeout.value();
        return true;
    }
};
}
