#pragma once
#include "usb_finder.h"

namespace cutter {
// Only operator-requested HP-GL identity and status checks. No retry.
inline QString identify(QSerialPort &device,const Profile &profile,Inquiry kind=Inquiry::Identity){
    if(kind!=Inquiry::Identity&&kind!=Inquiry::Status)return "Query unavailable.";
    auto port=profile.port;
    if(port.startsWith("/dev/"))port.remove(0,5);
    if(profile.dmpl||!profile.valid()||!device.isOpen()||device.portName()!=port||
       (!profile.adapter.isEmpty()&&!matchesAdapter(profile,connectedAdapter(profile.port))))
        return "Serial check unavailable. Check HP-GL mode and the selected port.";
    // Refuse an already active line instead of attributing buffered data to OI.
    if(device.bytesAvailable()||device.waitForReadyRead(100))
        return "Incoming data before query. Check for automatic status output. No query sent.";
    if(device.error()!=QSerialPort::TimeoutError&&device.error()!=QSerialPort::NoError)
        return "Port error before query. Recheck the connection.";
    device.clearError();
    const auto bytes=queryBytes(kind);
    if(device.write(bytes)!=bytes.size()||!device.waitForBytesWritten(600))return "Query write failed. Check flow control.";
    Reply reply;
    QElapsedTimer timer;timer.start();
    while(timer.elapsed()<1500){
        if(!device.bytesAvailable()&&!device.waitForReadyRead(qMax(1,1500-int(timer.elapsed()))))break;
        reply.append(device.readAll(),kind);
        if(!reply.error.isEmpty())return reply.error;
        if(!reply.complete)continue;
        if(kind==Inquiry::Status)
            return QString("Status byte %1   /   0x%2   /   %3 ms\nCheck the bits in the cutter manual before moving.")
                .arg(reply.number).arg(reply.number,2,16,QChar('0')).arg(timer.elapsed());
        return "Reported text    /    "+QString::fromLatin1(reply.text)+"\nVerify the model on the cutter. Motion remains untested.";
    }
    return "No complete reply. Check query support, online state, TX/RX wiring, baud and flow control.";
}
struct ConnectionWizard:QWizard {
    Profile draft;
    QComboBox port,baud,flow,templates;
    SerialPortEntry selectedPort;
    QLabel guidance,identityResult,statusResult;
    QPushButton statusButton{"Query status (OS)..."};
    bool stillPresent(const SerialInventory &found)const{
        auto current=found.constFind(draft.port);
        if(current==found.cend()||!(current.value()==selectedPort))return false;
        return draft.adapter.isEmpty()||matchPort(draft,found).port==draft.port;
    }
    void invalidate(QString text){
        passed=false;identifyButton.setEnabled(false);statusButton.setEnabled(false);
        button(FinishButton)->setEnabled(false);
        identityResult.clear();statusResult.clear();report.setText(text);
    }
    bool verifyPort(){
        if(stillPresent(serialInventory()))return true;
        invalidate("Port or USB identity changed. Go back, refresh and repeat the access test.");
        return false;
    }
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
    ConnectionWizard(Profile p,QWidget *owner,const QVector<Profile> &library={},bool trial=false):QWizard(owner),draft(p){
        setWindowTitle("Cutting Console   /   Connection wizard");resize(745,590);
        setWizardStyle(QWizard::ModernStyle);
        auto *setup=new QWizardPage;
        setup->setTitle("Connect    /    "+p.name.toHtmlEscaped());
        setup->setSubTitle("Match the settings on the cutter panel. 8N1. "+p.language()+"   /   "+p.driver.description());
        auto *form=new QFormLayout(setup);
        auto *rescan=new QPushButton("Refresh");
        auto *row=new QHBoxLayout;row->addWidget(&port,1);row->addWidget(rescan);
        auto *detect=new QPushButton("Detect USB...");
        row->addWidget(detect);
        connect(detect,&QPushButton::clicked,this,[this]{
            UsbFinder finder(this,true);
            if(finder.exec()!=QDialog::Accepted)return;
            const auto selected=finder.ports.currentText();
            scan();
            const int index=port.findText(selected);
            const auto entry=finder.current.ports.value(selected);
            if(index<0||port.itemData(index).toString()!=entry.description||
               port.itemData(index,Qt::UserRole+1).toString()!=entry.identity||
               (!draft.adapter.isEmpty()&&matchPort(draft,finder.current.ports).port!=selected)){
                port.setCurrentIndex(-1);
                details.setText("Port changed or conflicts with the saved binding. Check the adapter and refresh.");
                return;
            }
            port.setCurrentIndex(index);updateAdapter();
        });
        form->addRow("Port",row);
        details.setWordWrap(true);details.setTextFormat(Qt::PlainText);form->addRow(&details);
        form->addRow(&bindAdapter);
        baud.addItems(rates());baud.setCurrentText(QString::number(p.baud));
        flow.addItems(flows());flow.setCurrentIndex(p.flow);
        if(p.serialPending&&!trial){baud.setCurrentIndex(-1);flow.setCurrentIndex(-1);}
        timeout.setRange(2,120);timeout.setSuffix(" s");timeout.setValue(p.timeout);
        form->addRow("Baud rate",&baud);form->addRow("Flow control",&flow);form->addRow("Stall timeout",&timeout);
        templates.addItem("Use manual settings");
        if(!p.maker.trimmed().isEmpty()&&!p.model.trimmed().isEmpty())for(const auto &other:library){
            if(other.name==p.name||other.maker!=p.maker||other.model!=p.model||other.dmpl!=p.dmpl||!other.valid())continue;
            templates.addItem(QString("%1   /   %2 baud   /   %3").arg(other.name).arg(other.baud).arg(flows()[other.flow]),
                QVariantList{other.baud,other.flow,other.timeout});
        }
        if(templates.count()>1){
            form->addRow("Same model",&templates);
            connect(&templates,QOverload<int>::of(&QComboBox::activated),this,[this](int index){
                if(!index)return;
                auto settings=templates.itemData(index).toList();
                baud.setCurrentText(settings[0].toString());flow.setCurrentIndex(settings[1].toInt());
                timeout.setValue(settings[2].toInt());
            });
            auto manual=[this]{templates.setCurrentIndex(0);};
            for(auto *box:{&baud,&flow})connect(box,QOverload<int>::of(&QComboBox::activated),this,manual);
            connect(&timeout,&QSpinBox::editingFinished,this,manual);
        }
        guidance.setWordWrap(true);guidance.setStyleSheet("background:#e4f1f5;color:#173850;padding:9px;");
        form->addRow(&guidance);
        auto guide=[this]{
            const QStringList tips={"None requires the cutter to accept unpaced serial input. Check buffer and pacing settings.",
                "RTS/CTS needs hardware handshake support on both ends and a cable carrying the control lines.",
                "XON/XOFF needs software flow control enabled on both ends. Check the cutter panel."};
            guidance.setText(QString("%1 baud   /   8N1    Match the speed on the cutter. ").arg(baud.currentText())+tips.value(flow.currentIndex()));
        };
        connect(&baud,&QComboBox::currentTextChanged,this,guide);
        connect(&flow,&QComboBox::currentTextChanged,this,guide);guide();
        addPage(setup);
        diagnostics->setTitle("Communication checks    /    "+p.name.toHtmlEscaped());
        diagnostics->setSubTitle("Opening a port can toggle hardware control lines. Put the cutter in a safe state before testing.");
        auto *layout=new QVBoxLayout(diagnostics);
        report.setWordWrap(true);report.setTextFormat(Qt::PlainText);
        layout->addWidget(&report);layout->addWidget(&probe);
        layout->addWidget(&identifyButton);identifyButton.setVisible(!p.dmpl);
        identifyButton.setEnabled(false);
        layout->addWidget(&identityResult);layout->addWidget(&statusButton);layout->addWidget(&statusResult);
        statusButton.setEnabled(false);statusButton.setVisible(!p.dmpl);
        for(auto *label:{&identityResult,&statusResult}){label->setWordWrap(true);label->setTextFormat(Qt::PlainText);}
        auto *note=new QLabel("Check port access opens and closes the port without sending data. It cannot verify the plotter language, baud agreement or motion. Finish saves the connection to the selected profile. Check any failed queries before using the cutter.");
        if(trial){
            baud.setEnabled(false);flow.setEnabled(false);timeout.setEnabled(false);bindAdapter.hide();
            setWindowTitle("Test draft connection");setButtonText(FinishButton,"Return to draft");
            note->setText("Access checks send no commands. Only request OI or OS if documented. Returning to the draft leaves COM ports and USB bindings unchanged.");
        }
        note->setWordWrap(true);layout->addWidget(note);layout->addStretch();
        addPage(diagnostics);
        connect(rescan,&QPushButton::clicked,this,[this]{scan();});
        connect(&port,&QComboBox::currentTextChanged,this,[this]{updateAdapter();});
        connect(this,&QWizard::currentIdChanged,this,[this](int){
            if(currentPage()!=diagnostics)return;
            invalidate({});
            report.setText(QString("%1   /   %2   /   %3 baud   /   %4").arg(draft.name,draft.port).arg(draft.baud).arg(flows()[draft.flow]));
        });
        connect(&probe,&QPushButton::clicked,this,[this]{
            invalidate({});if(!verifyPort())return;
            QSerialPort device;
            auto error=openPort(device,draft.port,draft);
            passed=error.isEmpty();
            if(passed)device.close();
            report.setText(passed?draft.port+" opened and closed successfully. No commands sent.":
                error);
            identifyButton.setEnabled(passed&&!draft.dmpl);statusButton.setEnabled(passed&&!draft.dmpl);
            button(FinishButton)->setEnabled(passed);
        });
        auto query=[this](Inquiry kind){
            if(!passed||draft.dmpl)return;
            auto label=kind==Inquiry::Identity?"OI; (Output Identification)":"OS; (Output Status)";
            if(QMessageBox::question(this,"Confirm HP-GL support",
                QString("Send %1 to %2? Confirm the manual supports this command, HP-GL is active, the cutter is idle and the tool is removed.").arg(label,draft.port),
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes||!verifyPort())return;
            QSerialPort device;
            auto error=openPort(device,draft.port,draft,true);
            if(!error.isEmpty()){invalidate(error);return;}
            auto result=identify(device,draft,kind);
            (kind==Inquiry::Identity?identityResult:statusResult).setText(result);
        };
        connect(&identifyButton,&QPushButton::clicked,this,[query]{query(Inquiry::Identity);});
        connect(&statusButton,&QPushButton::clicked,this,[query]{query(Inquiry::Status);});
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
    void scan(){refreshPorts(serialInventory());}
    void refreshPorts(const SerialInventory &found){
        QSet<QString> before;
        for(int i=0;i<port.count();++i)before.insert(port.itemText(i));
        QStringList added;
        const QString previous=scanned?port.currentText():draft.port;
        const SerialPortEntry prior{port.currentData(Qt::UserRole+1).toString(),port.currentData().toString()};
        const bool changed=scanned&&!previous.isEmpty()&&draft.adapter.isEmpty()&&
            (!found.contains(previous)||!(found.value(previous)==prior));
        const bool requested=scanned&&draft.adapter.isEmpty()&&bindAdapter.isChecked();
        QSignalBlocker guard(port);
        port.clear();
        for(auto it=found.cbegin();it!=found.cend();++it){
            if(!before.contains(it.key()))added<<it.key();
            port.addItem(it.key(),it->description);port.setItemData(port.count()-1,it->identity,Qt::UserRole+1);
        }
        selectPort(changed?QString():previous);
        if(changed){
            details.setText("The selected port disappeared or changed. Verify the cutter and select a port again.");
        }else if(requested){
            if(bindAdapter.isEnabled())bindAdapter.setChecked(true);
            else{
                port.setCurrentIndex(-1);updateAdapter();
                details.setText("USB identity no longer unique. Check the adapters and select again.");
            }
        }
        if(scanned&&!added.isEmpty())details.setText(details.text()+"\nNew since refresh    /    "+added.join(", ")+"    Verify before selecting.");
        scanned=true;
    }
    bool validateCurrentPage() override{
        if(currentPage()==diagnostics)return passed&&verifyPort();
        if(port.currentIndex()<0){details.setText("Choose a connected serial port and try again.");return false;}
        auto id=port.currentData(Qt::UserRole+1).toString();
        if(bindAdapter.isChecked())for(int i=0;i<port.count();++i)
            if(i!=port.currentIndex()&&!id.isEmpty()&&port.itemData(i,Qt::UserRole+1).toString()==id){
                details.setText("Duplicate USB identity. Connect just the required adapter and refresh.");return false;
            }
        if(bindAdapter.isChecked()&&(id.isEmpty()||!matchesAdapter(draft,id))){
            details.setText("Adapter missing or different. Reconnect the saved adapter. To remove the binding, clear the checkbox and repeat the access test.");return false;
        }
        selectedPort={id,port.currentData().toString()};
        if(baud.currentIndex()<0||flow.currentIndex()<0||(draft.serialPending&&!baud.isEnabled())){
            details.setText("Confirm the 8N1 baud rate and flow control for this controller first.");return false;
        }
        draft.serialPending=false;
        draft.adapter=bindAdapter.isChecked()?id:QString();
        draft.port=port.currentText();draft.baud=baud.currentText().toInt();draft.flow=flow.currentIndex();draft.timeout=timeout.value();
        return true;
    }
};
}
