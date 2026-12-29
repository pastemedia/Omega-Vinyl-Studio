#pragma once
#include "cutter.h"

namespace cutter {
struct Terminal:QDialog {
    Profile original;
    QSerialPort device;
    QTimer deadline,next;
    QElapsedTimer latency;
    QComboBox ports,baud,flow,mode;
    QSpinBox block,delay,interval;
    QCheckBox permit{"I verified this command in the cutter manual and removed the tool"};
    QPushButton scan{"Rescan"},link{"Open port"},once{"Query once"},watch{"Start monitor"},
        save{"Save connection"},inspect{"Inspect interrupted jobs..."},clear{"Clear"},copy{"Copy log"},closeButton{"Close"};
    QLabel state,adapter,identity,status,buffer,help,position;
    QPlainTextEdit log;
    bool opening=false,monitoring=false,pending=false,review=false,access=false;
    Reply reply;
    Inquiry kind()const{return Inquiry(mode.currentIndex());}
    Profile settings()const{
        auto p=original;
        p.port=ports.currentText();p.baud=baud.currentText().toInt();p.flow=flow.currentIndex();
        p.driver.block=block.value();p.delayMs=delay.value();
        if(p.delayMs)p.allowTap=false;
        return p;
    }
    void record(QString event){
        log.appendPlainText(QTime::currentTime().toString("HH:mm:ss.zzz")+"   "+event);
    }
    void message(QString text,bool fault=false){
        state.setText(text);state.setStyleSheet(QString("color:white;background:%1;padding:10px;font-weight:bold;").arg(fault?"#944426":"#146461"));
        record(text);
    }
    void resetReadings(){
        position.setStyleSheet("background:#e2eef6;color:#163952;padding:10px;font-weight:bold;");
        position.setText("REPORTED POSITION    /    No OA reading");
        identity.setText("IDENTITY\n—");status.setText("STATUS BYTE\n—");buffer.setText("FREE BUFFER\n—");
    }
    void updateControls(){
        bool connected=device.isOpen(),idle=!pending&&!monitoring;
        for(QWidget *w:QList<QWidget*>{&ports,&baud,&flow,&scan})w->setEnabled(!connected);
        bool selected=ports.currentIndex()>=0;
        bool matched=selected&&matchesAdapter(original,ports.currentData().toString());
        adapter.setText(!selected?"Select a listed COM port.":!matched?"USB binding mismatch. Reconnect the saved adapter.":
            original.adapter.isEmpty()?"No USB binding. Verify the cutter on this port.":"Saved USB adapter matched. Verify the attached cutter.");
        link.setEnabled(connected||matched);link.setText(connected?"Disconnect":"Open port");
        bool allowed=connected&&!original.dmpl&&matched;
        permit.setEnabled(allowed&&idle);mode.setEnabled(!original.dmpl&&idle);
        once.setEnabled(allowed&&idle&&permit.isChecked());
        interval.setEnabled(idle&&kind()!=Inquiry::Identity&&!original.dmpl);
        watch.setEnabled(monitoring||(once.isEnabled()&&kind()!=Inquiry::Identity));
        watch.setText(monitoring?"Stop monitor":"Start monitor");
        watch.setStyleSheet(monitoring?"background:#a3323d;color:white;font-weight:bold;padding:7px;":"");
        for(auto *card:{&identity,&status,&buffer}){
            bool live=monitoring&&((card==&status&&kind()==Inquiry::Status)||(card==&buffer&&kind()==Inquiry::Buffer));
            card->setStyleSheet(QString("background:%1;color:#163952;padding:9px;font-weight:bold;border-bottom:3px solid %2;")
                .arg(live?"#c5f1e7":"#e2eef6",live?"#087870":"#c7d8e4"));
        }
        position.setVisible(kind()==Inquiry::Position);
        save.setEnabled(access&&matched&&idle);
        inspect.setEnabled(!pending&&!monitoring);
        help.setText(original.dmpl?"DMPL 2   /   Port checks and transmission settings only. HP-GL queries disabled.":
            kind()==Inquiry::Identity?"OI;    /    Reports identification text. Verify it against the machine label.":
            kind()==Inquiry::Status?"OS;    /    Raw decimal status byte. Interpret flags using the cutter manual.":
            kind()==Inquiry::Position?"OA;    /    Actual position in plotter units, converted using the active profile. Verify origin and axes. Display only.":
            "ESC . B    /    Free input buffer in bytes on supporting serial interfaces. Zero means no space reported.");
    }
    void endSession(QString reason,bool fault){
        deadline.stop();next.stop();monitoring=pending=false;
        if(device.isOpen()){QSignalBlocker lock(device);device.close();}
        if(fault)access=false;
        permit.setChecked(false);resetReadings();message(reason,fault);updateControls();
    }
    void fault(QString reason){endSession(reason+"  Session closed. No retry sent.",true);}
    void rescan(){
        if(device.isOpen())return;
        auto previous=ports.currentText();if(previous.isEmpty())previous=original.port;
        QSignalBlocker guard(ports);ports.clear();access=false;
        int match=-1,count=0;
        for(const auto &info:QSerialPortInfo::availablePorts()){
            auto id=adapterId(info);
            ports.addItem(info.portName(),id);
            ports.setItemData(ports.count()-1,info.description()+" "+id,Qt::ToolTipRole);
            if(!original.adapter.isEmpty()&&id==original.adapter){match=ports.count()-1;++count;}
        }
        int selected=ports.findText(previous);
        if(count==1)selected=match;
        if(count>1)selected=-1;
        ports.setCurrentIndex(selected);
        message(count==1&&ports.currentText()!=original.port?"Bound adapter found on "+ports.currentText()+". Verify before opening.":
                count>1?"Multiple matches. Check USB serial numbers.":QString("Offline    /    %1 serial ports listed").arg(ports.count()));
        updateControls();
    }
    void toggle(){
        if(device.isOpen()){endSession("Disconnected. Monitoring stopped.",false);return;}
        auto p=settings();access=false;
        if(!p.valid()||p.port.isEmpty())return;
        opening=true;auto error=openPort(device,p.port,p,true);opening=false;
        if(!error.isEmpty())return fault(error);
        access=true;resetReadings();permit.setChecked(false);
        message(p.port+" open    /    No query sent");updateControls();
    }
    void ask(){
        auto p=settings();
        if(pending||!device.isOpen()||p.dmpl||!permit.isChecked())return;
        if(!p.adapter.isEmpty()&&!matchesAdapter(p,connectedAdapter(p.port)))return fault("USB adapter changed.");
        if(device.bytesAvailable()||device.bytesToWrite())return fault("Port busy before query.");
        auto bytes=queryBytes(kind());
        if(bytes.isEmpty())return fault("Unknown query.");
        pending=true;reply=Reply();latency.start();updateControls();
        if(device.write(bytes)!=bytes.size())return fault("Query write failed.");
        if(!device.isOpen()||!pending)return;
        record("TX    "+QString::fromLatin1(bytes.toHex(' '))+"    "+mode.currentText());
        deadline.start(1800);
    }
    void receive(){
        auto data=device.readAll();
        if(!device.isOpen()||data.isEmpty())return;
        if(!pending&&(data=="\n"||data=="\r"||data=="\r\n"))return;
        record("RX    "+QString::fromLatin1(data.left(64).toHex(' '))+(data.size()>64?" ...":""));
        if(!pending)return fault("Unsolicited input. Check automatic status output.");
        reply.append(data,kind());
        if(!reply.error.isEmpty())return fault(reply.error);
        if(!reply.complete)return;
        pending=false;deadline.stop();
        QString value=QString::fromLatin1(reply.text);
        QString stamp="\n"+QTime::currentTime().toString("HH:mm:ss");
        if(kind()==Inquiry::Identity)identity.setText("IDENTITY\n"+value.left(36)+stamp);
        else if(kind()==Inquiry::Status)status.setText(QString("STATUS BYTE\n%1    /    0x%2").arg(reply.number).arg(reply.number,2,16,QChar('0'))+stamp);
        else if(kind()==Inquiry::Position){
            const auto &d=original.driver;
            const auto pt=d.sheet(reply.position.x(),reply.position.y());
            const bool outside=pt.x()<0||pt.y()<0||(d.maxWidth>0&&pt.x()>d.maxWidth);
            position.setText(QString("LAST OA    /    X  %1 mm     Y  %2 mm     /     TOOL %3     /     %4\n%5")
                .arg(pt.x(),0,'f',3).arg(pt.y(),0,'f',3).arg(reply.toolDown?"DOWN":"UP",stamp.trimmed(),
                    outside?"Check origin, axis mapping and X travel limit":d.description()));
            position.setStyleSheet(QString("background:%1;color:white;padding:10px;font-weight:bold;")
                .arg(outside||reply.toolDown?"#933d19":"#07655e"));
            if(reply.toolDown||outside){
                monitoring=false;next.stop();permit.setChecked(false);
                message("Monitoring stopped. Check the tool and position at the cutter. OA response "+value,true);
                updateControls();return;
            }
        }
        else buffer.setText(QString("FREE BUFFER\n%1 bytes").arg(reply.number)+stamp);
        message(QString("%1    /    %2    /    %3 ms").arg(mode.currentText(),value.left(48)).arg(latency.elapsed()));
        if(monitoring)next.start(qMax(interval.value(),settings().delayMs));
        updateControls();
    }
    ~Terminal()override{device.disconnect(this);if(device.isOpen())device.close();}
    Terminal(Profile p,QWidget *owner):QDialog(owner),original(p){
        setWindowTitle("Communication terminal");resize(990,605);
        auto *grid=new QGridLayout(this);grid->setColumnStretch(1,1);grid->setRowStretch(1,1);
        auto heading=[](QString text){
            auto *label=new QLabel(text);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);
            label->setStyleSheet("background:#183850;color:white;padding:10px;font-weight:bold;");return label;
        };
        grid->addWidget(heading("SERIAL LINK    /    8N1"),0,0);
        grid->addWidget(heading("COMMUNICATION TERMINAL    /    "+p.name+"    /    "+p.language()),0,1);
        auto *form=new QFormLayout;grid->addLayout(form,1,0);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        ports.setMinimumWidth(130);form->addRow(&ports,&scan);
        adapter.setMaximumWidth(285);adapter.setWordWrap(true);form->addRow(&adapter);
        baud.addItems(rates());baud.setCurrentText(QString::number(p.baud));
        flow.addItems(flows());flow.setCurrentIndex(p.flow);
        form->addRow("Baud rate",&baud);form->addRow("Flow control",&flow);
        block.setRange(16,1024);block.setSuffix(" B");block.setValue(p.driver.block);
        delay.setRange(0,1000);delay.setSuffix(" ms");delay.setValue(p.delayMs);
        form->addRow("Write block",&block);form->addRow("Command delay",&delay);
        form->addRow(&link);form->addRow(&save);
        auto *warning=new QLabel("Open only on an idle cutter. Opening can toggle control lines. Saving applies to new jobs. A command delay disables tool tap.");
        warning->setMaximumWidth(285);warning->setWordWrap(true);warning->setStyleSheet("background:#fff0dc;color:#85451f;padding:9px;");form->addRow(warning);
        auto *body=new QVBoxLayout;grid->addLayout(body,1,1);
        auto *cards=new QHBoxLayout;body->addLayout(cards);
        for(auto *l:{&identity,&status,&buffer}){
            l->setTextFormat(Qt::PlainText);l->setWordWrap(true);l->setMinimumHeight(83);
            cards->addWidget(l,1);
        }
        position.setTextFormat(Qt::PlainText);position.setWordWrap(true);body->addWidget(&position);
        resetReadings();
        auto *commands=new QHBoxLayout;body->addLayout(commands);
        mode.addItems({"Identity","Status","Free buffer","Position (OA)"});interval.setRange(500,30000);interval.setSingleStep(500);
        interval.setValue(2000);interval.setSuffix(" ms");
        commands->addWidget(&mode,1);commands->addWidget(&interval);commands->addWidget(&once);commands->addWidget(&watch);
        help.setWordWrap(true);body->addWidget(&help);body->addWidget(&permit);
        state.setWordWrap(true);state.setTextFormat(Qt::PlainText);body->addWidget(&state);
        link.setStyleSheet("QPushButton:enabled{background:#185e81;color:white;padding:7px;font-weight:bold;}");
        log.setReadOnly(true);log.setMaximumBlockCount(300);log.setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        log.setStyleSheet("background:#142b40;color:#bcf3e8;padding:8px;");body->addWidget(&log,1);
        auto *actions=new QHBoxLayout;body->addLayout(actions);actions->addWidget(&copy);actions->addWidget(&clear);actions->addStretch();actions->addWidget(&closeButton);
        grid->addWidget(&inspect,2,0);
        for(auto *b:findChildren<QPushButton*>())b->setAutoDefault(false);
        next.setSingleShot(true);deadline.setSingleShot(true);device.setReadBufferSize(512);
        connect(&scan,&QPushButton::clicked,this,[this]{rescan();});
        connect(&link,&QPushButton::clicked,this,[this]{toggle();});
        for(auto *box:{&ports,&baud,&flow})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{access=false;updateControls();});
        connect(&mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{permit.setChecked(false);updateControls();});
        connect(&permit,&QCheckBox::toggled,this,[this]{updateControls();});
        connect(&once,&QPushButton::clicked,this,[this]{ask();});
        connect(&watch,&QPushButton::clicked,this,[this]{
            if(monitoring){monitoring=false;next.stop();updateControls();}
            else{monitoring=true;ask();}
        });
        connect(&next,&QTimer::timeout,this,[this]{ask();});
        connect(&deadline,&QTimer::timeout,this,[this]{fault("Reply timed out. Check online mode, protocol and flow.");});
        connect(&device,&QSerialPort::readyRead,this,[this]{receive();});
        connect(&device,&QSerialPort::errorOccurred,this,[this](QSerialPort::SerialPortError error){
            if(!opening&&device.isOpen()&&error!=QSerialPort::NoError)fault(device.errorString());
        });
        connect(&clear,&QPushButton::clicked,&log,&QPlainTextEdit::clear);
        connect(&copy,&QPushButton::clicked,this,[this]{QApplication::clipboard()->setText(log.toPlainText());});
        connect(&save,&QPushButton::clicked,this,[this]{if(access&&!pending&&!monitoring)accept();});
        connect(&inspect,&QPushButton::clicked,this,[this]{review=true;reject();});
        connect(&closeButton,&QPushButton::clicked,this,&QDialog::reject);
        rescan();
    }
};
}
