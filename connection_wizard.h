#pragma once
#include "cutter.h"

namespace cutter {
// Optional HP-GL Output Identification. No automatic query or retry.
inline QString identify(QSerialPort &device,const Profile &profile){
    auto port=profile.port;
    if(port.startsWith("/dev/"))port.remove(0,5);
    if(profile.dmpl||!profile.valid()||!device.isOpen()||device.portName()!=port)
        return "Identification unavailable. Check HP-GL mode and the selected port.";
    // Refuse an already active line instead of attributing buffered data to OI.
    if(device.bytesAvailable()||device.waitForReadyRead(100))
        return "Incoming data before query. Check for automatic status output. No query sent.";
    if(device.error()!=QSerialPort::TimeoutError&&device.error()!=QSerialPort::NoError)
        return "Port error before query. Recheck the connection.";
    device.clearError();
    if(device.write("OI;",3)!=3||!device.waitForBytesWritten(600))return "Query write failed. Check flow control.";
    QByteArray answer;
    QElapsedTimer timer;timer.start();
    while(timer.elapsed()<1500){
        if(!device.bytesAvailable()&&!device.waitForReadyRead(qMax(1,1500-int(timer.elapsed()))))break;
        auto data=device.read(129-answer.size());
        if(data.isEmpty())break;
        for(char c:data){
            if(c=='\r'||c=='\n'){
                answer=answer.trimmed();
                if(answer.isEmpty())continue;
                if(answer=="OI;"||answer=="OI")return "Query echoed. Check the cable and emulation.";
                return "Reported text    /    "+QString::fromLatin1(answer)+"\nVerify the model on the cutter. Motion remains untested.";
            }
            if(c<32||c>126||answer.size()>=128)return "Unexpected response. Verify baud, flow control and language.";
            answer+=c;
        }
    }
    return "No complete reply. OI may be unsupported. Check online state, TX/RX wiring and baud.";
}
struct ConnectionWizard:QWizard {
    Profile draft;
    QComboBox port,baud,flow;
    QSpinBox timeout;
    QLabel details,report;
    QCheckBox bindAdapter{"Require this USB adapter for serial output"};
    void updateAdapter(){
        auto id=port.currentData(Qt::UserRole+1).toString();
        int matches=0;
        if(!id.isEmpty())for(int i=0;i<port.count();++i)if(port.itemData(i,Qt::UserRole+1).toString()==id)++matches;
        bindAdapter.setEnabled(matches==1||!draft.adapter.isEmpty());
        bindAdapter.setChecked(!draft.adapter.isEmpty());
        details.setText(port.currentIndex()<0?"Choose a listed port.":port.currentData().toString());
        if(matches>1)details.setText(details.text()+"\nDuplicate USB identity. Disconnect the other idle adapter before binding.");
        if(!draft.adapter.isEmpty())details.setText(details.text()+"\nRequired adapter   "+draft.adapter);
        else if(id.isEmpty())details.setText(details.text()+"\nBinding needs USB VID, PID and serial number.");
    }
    QPushButton identifyButton{"Query identification (OI)..."};
    QPushButton probe{"Check port access"};
    QWizardPage *diagnostics=new QWizardPage;
    bool passed=false;
    ConnectionWizard(Profile p,QWidget *owner):QWizard(owner),draft(p){
        setWindowTitle("Cutting Console   /   Connection wizard");resize(660,495);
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
        layout->addWidget(&identifyButton);identifyButton.setVisible(!p.dmpl);
        identifyButton.setEnabled(false);
        auto *note=new QLabel("Check port access opens and closes the port without sending data. It cannot verify the plotter language, baud agreement or motion. Finish saves the connection to the active cutter profile.");
        note->setWordWrap(true);layout->addWidget(note);layout->addStretch();
        addPage(diagnostics);
        connect(rescan,&QPushButton::clicked,this,[this]{scan();});
        connect(&port,&QComboBox::currentTextChanged,this,[this]{updateAdapter();});
        connect(this,&QWizard::currentIdChanged,this,[this](int){
            if(currentPage()!=diagnostics)return;
            passed=false;identifyButton.setEnabled(false);button(FinishButton)->setEnabled(false);
            report.setText(QString("%1   /   %2   /   %3 baud   /   %4").arg(draft.name,draft.port).arg(draft.baud).arg(flows()[draft.flow]));
        });
        connect(&probe,&QPushButton::clicked,this,[this]{
            QSerialPort device;
            auto error=openPort(device,draft.port,draft);
            passed=error.isEmpty();
            if(passed)device.close();
            report.setText(passed?draft.port+" opened and closed successfully. No commands sent.":
                error);
            identifyButton.setEnabled(passed&&!draft.dmpl);
            button(FinishButton)->setEnabled(passed);
        });
        connect(&identifyButton,&QPushButton::clicked,this,[this]{
            if(!passed||draft.dmpl)return;
            if(QMessageBox::question(this,"Confirm HP-GL support",
                "Send OI; to "+draft.port+"? Continue only if the manual supports Output Identification, HP-GL is active and the tool is removed. Opening the port may toggle control lines.",
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            QSerialPort device;
            auto error=openPort(device,draft.port,draft,true);
            if(!error.isEmpty()){
                passed=false;identifyButton.setEnabled(false);button(FinishButton)->setEnabled(false);
                report.setText(error);return;
            }
            report.setText(identify(device,draft));
        });
        scan();
    }
    // Follow a saved bridge only when its full identity is unique.
    void selectPort(QString previous){
        int index=port.findText(previous);
        if(!draft.adapter.isEmpty()){
            index=-1;
            for(int i=0;i<port.count();++i){
                if(port.itemData(i,Qt::UserRole+1).toString()!=draft.adapter)continue;
                if(index>=0){
                    port.setCurrentIndex(-1);updateAdapter();
                    details.setText("Duplicate USB identity. Disconnect the extra adapter and refresh.");return;
                }
                index=i;
            }
        }
        port.setCurrentIndex(index);updateAdapter();
        if(index<0)details.setText(!draft.adapter.isEmpty()?"Required adapter missing. Check the cable and refresh.":
            port.count()?"Select the cutter port.":"No ports found. Check the cable and USB serial driver.");
        else if(!draft.adapter.isEmpty()&&port.currentText()!=draft.port)
            details.setText(details.text()+"\nSaved adapter moved from "+draft.port+" to "+port.currentText()+". Verify the cutter before testing.");
    }
    bool scanned=false;
    void scan(){
        QSet<QString> before;
        for(int i=0;i<port.count();++i)before.insert(port.itemText(i));
        QStringList added;
        QString previous=port.currentText().isEmpty()?draft.port:port.currentText();
        port.clear();
        for(auto info:QSerialPortInfo::availablePorts()){
            if(!before.contains(info.portName()))added<<info.portName();
            auto desc=info.systemLocation()+"   "+info.description()+"   "+info.manufacturer();
            if(info.hasVendorIdentifier()&&info.hasProductIdentifier())
                desc+=QString("\nUSB VID %1   PID %2").arg(info.vendorIdentifier(),4,16,QChar('0')).arg(info.productIdentifier(),4,16,QChar('0')).toUpper();
            const auto family=bridgeHint(info.vendorIdentifier(),info.productIdentifier());
            if(!family.isEmpty())desc+="\nLikely bridge    /    "+family+"    Verify in Device Manager.";
            if(!info.serialNumber().isEmpty())desc+="   S/N "+info.serialNumber();
            port.addItem(info.portName(),desc);port.setItemData(port.count()-1,adapterId(info),Qt::UserRole+1);
        }
        selectPort(previous);
        if(scanned&&!added.isEmpty())details.setText(details.text()+"\nNew since refresh    /    "+added.join(", ")+"    Verify before selecting.");
        scanned=true;
    }
    bool validateCurrentPage() override{
        if(currentPage()==diagnostics){
            if(passed&&!draft.adapter.isEmpty()&&!matchesAdapter(draft,connectedAdapter(draft.port))){
                passed=false;identifyButton.setEnabled(false);button(FinishButton)->setEnabled(false);
                report.setText("USB identity changed after the access test. Go back and refresh ports.");
            }
            return passed;
        }
        if(port.currentIndex()<0){details.setText("Choose a connected serial port and try again.");return false;}
        auto id=port.currentData(Qt::UserRole+1).toString();
        if(bindAdapter.isChecked())for(int i=0;i<port.count();++i)
            if(i!=port.currentIndex()&&!id.isEmpty()&&port.itemData(i,Qt::UserRole+1).toString()==id){
                details.setText("Duplicate USB identity. Connect just the required adapter and refresh.");return false;
            }
        if(bindAdapter.isChecked()&&(id.isEmpty()||!matchesAdapter(draft,id))){
            details.setText("Adapter missing or different. Reconnect the saved adapter. To remove the binding, clear the checkbox and repeat the access test.");return false;
        }
        draft.adapter=bindAdapter.isChecked()?id:QString();
        draft.port=port.currentText();draft.baud=baud.currentText().toInt();draft.flow=flow.currentIndex();draft.timeout=timeout.value();
        return true;
    }
};
}
