#pragma once
#include "jog.h"
#include "transmission.h"

namespace cutter {
// The sheet coordinates used for alignment precede travel calibration.
// OA reports device steps, so undo both axis mapping and travel calibration.
struct RegistrationHead:QDialog {
    Profile profile;
    QSizeF paper;
    Jog travel;
    QVector<QPointF> targets,samples;
    QSerialPort device;
    QTimer deadline;
    Reply reply;
    enum Request {Idle,Locate,Move,Capture} pending=Idle;
    bool located=false;
    QTableWidget table;
    QLabel live,status,progress;
    QComboBox step;
    QCheckBox permit{"Blade removed, cutter idle, bottom-left zero and HP-GL OA support verified"};
    QPushButton link{"Connect"},read{"Read position"},go{"Move to mark"},save{"Capture centre"},apply{"Use readings"};
    QPushButton left{"− X"},right{"+ X"},up{"+ Y"},down{"− Y"};
    QString point(QPointF p)const{
        return QString("X %1    Y %2 mm").arg(p.x(),0,'f',3).arg(p.y(),0,'f',3);
    }
    QString coordinates(QPointF p)const{
        return QString("%1   /   %2").arg(p.x(),0,'f',3).arg(p.y(),0,'f',3);
    }
    QPointF physical(QPoint p)const{
        return {p.x()/(profile.driver.resolution*profile.scaleX),p.y()/(profile.driver.resolution*profile.scaleY)};
    }
    QPoint units(QPointF mm)const{
        return {qRound(mm.x()*profile.scaleX*profile.driver.resolution),qRound(mm.y()*profile.scaleY*profile.driver.resolution)};
    }
    int row()const{return table.currentRow();}
    void message(QString text,bool error=false){
        status.setText(text);
        status.setStyleSheet(QString("padding:10px;color:white;background:%1").arg(error?"#903b21":"#146561"));
    }
    void refresh(){
        bool connected=device.isOpen(),idle=pending==Idle;
        permit.setEnabled(!connected);
        link.setText(connected?"Disconnect":"Connect");
        link.setEnabled(connected||(permit.isChecked()&&profile.valid()&&!profile.dmpl&&!profile.port.isEmpty()));
        table.setEnabled(idle);
        read.setEnabled(connected&&idle);
        bool ready=connected&&idle&&located&&row()>=0;
        save.setEnabled(ready);
        for(auto button:{&left,&right,&up,&down})button->setEnabled(ready);
        go.setEnabled(ready&&travel.contains(units(targets[row()]))&&units(targets[row()])!=travel.confirmed);
        int remaining=samples.count(QPointF(-1,-1));
        apply.setEnabled(ready&&remaining==0);
        progress.setText(QString("%1 / %2 captured").arg(samples.size()-remaining).arg(samples.size()));
        live.setText(located?"TOOL UP     /     "+point(physical(travel.confirmed)):"POSITION    /    Awaiting tool-up reading");
    }
    void resetLink(QString reason,bool fault=true){
        deadline.stop();pending=Idle;located=false;
        {QSignalBlocker block(device);if(device.isOpen())device.close();}
        permit.setChecked(false);
        samples.fill({-1,-1});
        for(int i=0;i<samples.size();++i){table.item(i,2)->setText("—");table.item(i,2)->setBackground(QBrush());}
        message(reason,fault);refresh();
    }
    void request(Request kind){
        if(pending!=Idle||!device.isOpen()||!permit.isChecked()||profile.dmpl||
           (kind!=Locate&&!located)||row()<0)return;
        if(!matchesAdapter(profile,connectedAdapter(profile.port))||device.bytesAvailable()||device.bytesToWrite()){
            resetLink("Unexpected serial traffic or adapter mismatch. Inspect the cutter.");return;
        }
        QByteArray bytes;
        if(kind==Move){
            bytes=travel.command();
            if(bytes.isEmpty())return;
        }
        bytes+=queryBytes(Inquiry::Position);
        pending=kind;reply=Reply{};located=false;
        message(kind==Move?"Movement requested. Wait for the head to stop.":"Waiting for a fresh OA reading.");
        refresh();deadline.start(profile.timeout*1000);
        if(device.write(bytes)!=bytes.size())resetLink("Write failed. Inspect the cutter before reconnecting.");
    }
    void receive(){
        auto bytes=device.readAll();
        if(pending==Idle&&(bytes=="\n"||bytes=="\r\n"))return;
        if(pending==Idle){resetLink("Unsolicited reply. Check the serial connection.");return;}
        reply.append(bytes,Inquiry::Position);
        if(!reply.error.isEmpty()){resetLink(reply.error);return;}
        if(!reply.complete)return;
        deadline.stop();
        const auto mm=profile.driver.sheet(reply.position.x(),reply.position.y());
        if(reply.toolDown||!QRectF(QPointF(),paper).contains(mm)){
            resetLink("Tool down or position outside sheet. Check the origin and axes.");return;
        }
        QPoint pos(qRound(mm.x()*profile.driver.resolution),qRound(mm.y()*profile.driver.resolution));
        if(!travel.contains(pos)||!QRectF(QPointF(),paper).contains(physical(pos))||
            (pending==Move&&pos!=travel.target)||(pending==Capture&&pos!=travel.confirmed)){
            resetLink("Unexpected position. Inspect the machine and check travel calibration.");return;
        }
        travel.confirmed=pos;located=true;
        if(pending==Capture){
            int index=row();
            samples[index]=physical(pos);
            table.item(index,2)->setText(coordinates(samples[index]));
            table.item(index,2)->setBackground(QColor("#d5f3e9"));
            int next=samples.indexOf({-1,-1});
            if(next>=0)table.setCurrentCell(next,0);
            message(next<0?"All marks recorded. Apply and review registration errors.":"Centre recorded. Next mark selected. Movement requires confirmation.");
        }else message("Position reported. Check that the head has stopped before continuing.");
        pending=Idle;refresh();
    }
    void propose(QPoint target){
        if(!located||pending!=Idle||!travel.stage(target)||travel.command().isEmpty()||
           !QRectF(QPointF(),paper).contains(physical(target))){
            message("Choose a different position inside the sheet and cutter limits.",true);return;
        }
        if(QMessageBox::question(this,"Confirm tool-up travel",
            QString("Move on %1 to %2?\nCheck that the tool is removed and the path is clear.").arg(profile.port,point(physical(target))),
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)request(Move);
    }
    void nudge(int x,int y){
        auto here=physical(travel.confirmed);
        propose(units(here+QPointF(x,y)*step.currentData().toDouble()));
    }
    ~RegistrationHead() override{device.disconnect(this);if(device.isOpen())device.close();}
    RegistrationHead(Profile p,QSizeF size,QVector<QPointF> marks,int page,QWidget *parent):
        QDialog(parent),profile(p),paper(size),travel(size.width(),size.height(),p.driver),
        targets(marks),samples(marks.size(),QPointF(-1,-1)){
        setWindowTitle("Machine registration   /   Sheet "+QString::number(page));
        auto *body=new QVBoxLayout(this);
        auto *heading=new QLabel(QString("SHEET %1    /    %2    /    %3\n%4").arg(page).arg(p.name,p.port,p.driver.description()));
        heading->setTextFormat(Qt::PlainText);
        heading->setStyleSheet("background:#17344f;color:white;padding:12px;font-weight:bold");
        body->addWidget(heading);
        auto *note=new QLabel("Use a centred pointer with zero sight offset. Align each printed cross, then capture its centre. Disconnecting clears this session. Closing cannot stop buffered motion.");
        note->setWordWrap(true);body->addWidget(note);
        auto *connections=new QHBoxLayout;connections->addWidget(&permit,1);connections->addWidget(&link);body->addLayout(connections);
        auto *middle=new QHBoxLayout;body->addLayout(middle,1);
        table.setColumnCount(3);table.setRowCount(marks.size());
        table.setHorizontalHeaderLabels({"Mark","Target X / Y (mm)","Measured X / Y (mm)"});
        table.setSelectionBehavior(QAbstractItemView::SelectRows);
        table.setSelectionMode(QAbstractItemView::SingleSelection);
        table.setEditTriggers(QAbstractItemView::NoEditTriggers);
        table.verticalHeader()->hide();table.horizontalHeader()->setStretchLastSection(true);
        table.setColumnWidth(0,62);table.setMinimumWidth(500);
        table.horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
        table.horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch);
        table.setAlternatingRowColors(true);
        table.verticalHeader()->setDefaultSectionSize(31);
        for(int i=0;i<marks.size();++i){
            table.setItem(i,0,new QTableWidgetItem(QString(QChar(65+i))));
            table.setItem(i,1,new QTableWidgetItem(coordinates(marks[i])));
            table.setItem(i,2,new QTableWidgetItem("—"));
        }
        table.setCurrentCell(0,0);middle->addWidget(&table,1);
        auto *controls=new QGridLayout;middle->addLayout(controls);
        for(double mm:{.1,1.,10.})step.addItem(QString::number(mm)+" mm",mm);
        step.setCurrentIndex(1);
        controls->addWidget(&read,0,0,1,3);controls->addWidget(&go,1,0,1,3);
        controls->addWidget(&up,2,1);controls->addWidget(&left,3,0);
        controls->addWidget(&step,3,1);controls->addWidget(&right,3,2);
        controls->addWidget(&down,4,1);controls->addWidget(&save,5,0,1,3);
        live.setStyleSheet("background:#e2eef6;color:#153955;padding:10px;font-weight:bold");
        progress.setStyleSheet("background:#17344f;color:white;padding:10px;font-weight:bold");
        auto *strip=new QHBoxLayout;strip->addWidget(&live,1);strip->addWidget(&progress);body->addLayout(strip);
        status.setWordWrap(true);body->addWidget(&status);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
        buttons->addButton(&apply,QDialogButtonBox::AcceptRole);body->addWidget(buttons);
        for(auto *button:findChildren<QPushButton*>())button->setAutoDefault(false);
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(&apply,&QPushButton::clicked,this,&QDialog::accept);
        connect(&permit,&QCheckBox::toggled,this,[this]{refresh();});
        connect(&table,&QTableWidget::currentCellChanged,this,[this]{refresh();});
        connect(&link,&QPushButton::clicked,this,[this]{
            if(device.isOpen()){resetLink("Disconnected. Inspect the machine before reconnecting.",false);return;}
            auto error=openPort(device,profile.port,profile,true);
            if(!error.isEmpty()){resetLink(error);return;}
            message("Connected. Read position to enable movement.");refresh();
        });
        connect(&read,&QPushButton::clicked,this,[this]{request(Locate);});
        connect(&save,&QPushButton::clicked,this,[this]{request(Capture);});
        connect(&go,&QPushButton::clicked,this,[this]{propose(units(targets[row()]));});
        connect(&up,&QPushButton::clicked,this,[this]{nudge(0,1);});
        connect(&down,&QPushButton::clicked,this,[this]{nudge(0,-1);});
        connect(&left,&QPushButton::clicked,this,[this]{nudge(-1,0);});
        connect(&right,&QPushButton::clicked,this,[this]{nudge(1,0);});
        deadline.setSingleShot(true);
        connect(&deadline,&QTimer::timeout,this,[this]{resetLink("OA timed out. Motion may continue. Inspect the cutter.");});
        connect(&device,&QSerialPort::readyRead,this,[this]{receive();});
        connect(&device,&QSerialPort::errorOccurred,this,[this](QSerialPort::SerialPortError e){
            if(e!=QSerialPort::NoError&&device.isOpen())resetLink("Serial error. Inspect the cutter before reconnecting.");
        });
        message(p.dmpl||!p.valid()||p.port.isEmpty()?"Select a valid HP-GL serial profile first.":"Check the loaded sheet, travel limits and cutter manual before connecting.");
        refresh();resize(900,620);
    }
};
}
