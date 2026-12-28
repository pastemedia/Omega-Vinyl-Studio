#pragma once
#include "cutter.h"
#include <cmath>

namespace cutter {
// Coordinates are absolute device units. Never infer motion from serial progress.
struct Jog {
    QPoint limit,confirmed,target;
    bool waiting=false;
    Driver driver;
    Jog(double width,double length,Driver d={}):driver(d){
        auto units=[this](double mm){return mm>0&&mm<=1000000?int(std::floor(mm*driver.resolution+1e-7)):0;};
        limit={units(width),units(length)};
    }
    bool contains(QPoint p) const{
        return limit.x()>0&&limit.y()>0&&p.x()>=0&&p.y()>=0&&p.x()<=limit.x()&&p.y()<=limit.y();
    }
    bool stage(QPoint next){
        if(waiting||!contains(next))return false;
        target=next;return true;
    }
    QByteArray command() const{
        if(waiting||target==confirmed||!contains(target))return {};
        auto mapped=driver.axes(target);
        return "PU;PA;PU"+QByteArray::number(mapped.x())+","+QByteArray::number(mapped.y())+";PU;";
    }
    void acknowledge(){
        if(waiting){confirmed=target;waiting=false;}
    }
};

struct JogPanel:QDialog {
    Profile profile;
    Jog jog;
    QSerialPort device;
    QWidget pad; // Parent must outlive the value-member controls it contains.
    QComboBox step;
    QDoubleSpinBox x,y;
    QLabel status,position,code;
    QCheckBox ready{"Tool removed, machine idle, origin and travel clear"};
    QPushButton link{"Open port"},send{"Send one move..."},ack{"I verified the target and machine is idle"};
    bool busy=false;
    QString xy(QPoint p) const{
        return QString("X  %1     Y  %2 mm").arg(p.x()/double(profile.driver.resolution),0,'f',3).arg(p.y()/double(profile.driver.resolution),0,'f',3);
    }
    void refresh(){
        QSignalBlocker bx(x),by(y);
        x.setValue(jog.target.x()/double(profile.driver.resolution));y.setValue(jog.target.y()/double(profile.driver.resolution));
        position.setText("Operator reference     "+xy(jog.confirmed));
        auto bytes=jog.command();
        code.setText(jog.waiting?"Check the physical position before continuing":bytes.isEmpty()?"Select a target within the sheet":QString::fromLatin1(bytes));
        pad.setEnabled(!jog.waiting&&!busy);
        ack.setVisible(jog.waiting&&!busy);
        link.setText(device.isOpen()?"Disconnect":"Open port");
        link.setEnabled(!profile.dmpl&&!busy&&!profile.port.isEmpty());
        ready.setEnabled(!busy&&!jog.waiting&&device.isOpen());
        send.setEnabled(!busy&&device.isOpen()&&ready.isChecked()&&!bytes.isEmpty());
    }
    void resetLink(QString reason){
        if(device.isOpen()){QSignalBlocker block(device);device.close();}
        jog.confirmed=jog.target={};jog.waiting=false;
        ready.setChecked(false);
        status.setText(reason+" Verify X0 Y0 on the machine before reconnecting.");
        refresh();
    }
    void toggle(){
        if(device.isOpen()){resetLink("Disconnected.");return;}
        bool listed=false;
        for(auto p:QSerialPortInfo::availablePorts())if(p.portName()==profile.port)listed=true;
        if(!listed){status.setText("Port offline. Check the cable and profile.");return;}
        busy=true;auto error=openPort(device,profile.port,profile);busy=false;
        if(!error.isEmpty()){resetLink(error);return;}
        jog.target={};
        status.setText("Port open. Verify the holder is at X0 Y0. No position feedback.");
        refresh();
    }
    void moveOnce(){
        auto bytes=jog.command();
        if(!send.isEnabled()||bytes.isEmpty())return;
        auto message=QString("Move on %1 to %2?\nFrom %3. Tool up, absolute HP-GL. %4 Verify the tool is removed and the path is clear. Use the machine stop to halt motion.")
            .arg(profile.port,xy(jog.target),xy(jog.confirmed),profile.driver.description());
        if(QMessageBox::warning(this,"Confirm movement",message,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        if(!device.isOpen()||!ready.isChecked()||jog.command()!=bytes)return;
        busy=true;refresh();
        auto failure=transfer(device,bytes,profile.timeout,this,profile.driver.block,profile.delayMs);
        busy=false;
        if(!failure.isEmpty()){resetLink(failure+" Position unknown. No retry.");return;}
        jog.waiting=true;
        status.setText("Bytes sent. Wait for motion to stop. Disconnect if the position differs.");
        refresh();
    }
    ~JogPanel() override{device.disconnect(this);if(device.isOpen())device.close();}
    JogPanel(Profile p,double width,double length,QWidget *parent,QPointF suggested={}):QDialog(parent),profile(p),jog(width,length,p.driver){
        setWindowTitle("Plotter control   /   Manual positioning");
        QVBoxLayout *body=new QVBoxLayout(this);
        auto note=[&](QString text,QString style){
            auto *label=new QLabel(text);label->setTextFormat(Qt::PlainText);
            label->setWordWrap(true);label->setFixedWidth(485);label->setStyleSheet(style);
            body->addWidget(label);
        };
        note("MANUAL POSITIONING     /     HP-GL    "+p.driver.description()+"\n"+p.name+
             QString("     %1     %2 baud    8N1    Flow %3").arg(p.port).arg(p.baud).arg(flows().at(p.flow)),
             "background:#18364d;color:white;font-weight:bold;padding:10px");
        auto *row=new QHBoxLayout;body->addLayout(row);
        status.setWordWrap(true);status.setTextFormat(Qt::PlainText);
        status.setText(p.port.isEmpty()?"Offline preview. Save a port in Connection wizard first.":"Offline preview. Opening the port may toggle control lines.");
        row->addWidget(&status,1);row->addWidget(&link);
        body->addWidget(&position);
        if(!suggested.isNull()){
            auto *use=new QPushButton("Stage console target   /   "+xy({qRound(suggested.x()*p.driver.resolution),qRound(suggested.y()*p.driver.resolution)}));
            use->setAutoDefault(false);body->addWidget(use);
            connect(use,&QPushButton::clicked,this,[this,suggested]{
                if(jog.waiting||busy)return;
                jog.stage({qRound(suggested.x()*profile.driver.resolution),qRound(suggested.y()*profile.driver.resolution)});refresh();
            });
        }
        body->addWidget(&pad);
        auto *grid=new QGridLayout(&pad);grid->setContentsMargins(0,0,0,0);
        for(int n:{1,5,10,50,100,250,500})step.addItem(QString::number(n/10.)+" mm",n*p.driver.resolution/10);
        step.setCurrentIndex(2);
        grid->addWidget(new QLabel("Step"),0,0);grid->addWidget(&step,0,1);
        auto button=[&](QString name,int r,int c,auto fn){
            auto *b=new QPushButton(name);b->setAutoDefault(false);grid->addWidget(b,r,c);
            connect(b,&QPushButton::clicked,this,fn);
        };
        auto shift=[&](QString name,int r,int c,QPoint axis){
            button(name,r,c,[this,axis]{
                if(!jog.stage(jog.target+axis*step.currentData().toInt())){
                    jog.stage(jog.confirmed);refresh();code.setText("Outside sheet limits. Target cleared.");return;
                }
                refresh();
            });
        };
        shift("Feed  +Y",1,1,{0,1});shift("Rewind  −Y",3,1,{0,-1});
        shift("Left  −X",2,0,{-1,0});shift("Right  +X",2,2,{1,0});
        button("Origin  0, 0",2,1,[this]{jog.stage({});refresh();});
        button("Clear target",0,2,[this]{jog.stage(jog.confirmed);refresh();});
        x.setDecimals(3);y.setDecimals(3);
        x.setKeyboardTracking(false);y.setKeyboardTracking(false);
        x.setMaximum(jog.limit.x()/double(profile.driver.resolution));y.setMaximum(jog.limit.y()/double(profile.driver.resolution));
        x.setPrefix("X   ");y.setPrefix("Y   ");
        for(auto *box:{&x,&y}){
            box->setSuffix(" mm");
            connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{
                jog.stage({qRound(x.value()*profile.driver.resolution),qRound(y.value()*profile.driver.resolution)});refresh();
            });
        }
        grid->addWidget(new QLabel("Target"),4,0);grid->addWidget(&x,4,1);grid->addWidget(&y,4,2);
        code.setStyleSheet("background:#e3f3f1;color:#085c58;padding:9px;font-weight:bold");body->addWidget(&code);
        note("Sheet limits   "+xy(jog.limit)+"\nVerify feed direction and physical limits. Start at the lower-left origin. Disconnecting cannot stop buffered motion.",
             "background:#fff0da;color:#783b12;padding:9px");
        body->addWidget(&ready);body->addWidget(&ack);
        auto *bar=new QHBoxLayout;body->addLayout(bar);
        auto *close=new QPushButton("Close");
        for(auto *b:{&link,&send,&ack,close})b->setAutoDefault(false);
        bar->addWidget(&send,1);bar->addWidget(close);
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&link,&QPushButton::clicked,this,[this]{toggle();});
        connect(&ready,&QCheckBox::toggled,this,[this]{refresh();});
        connect(&send,&QPushButton::clicked,this,[this]{moveOnce();});
        connect(&ack,&QPushButton::clicked,this,[this]{
            jog.acknowledge();status.setText("Operator verified. Stage the next target.");refresh();
        });
        connect(&device,&QSerialPort::errorOccurred,this,[this](QSerialPort::SerialPortError error){
            if(error!=QSerialPort::NoError&&!busy&&device.isOpen())resetLink(device.errorString());
        });
        refresh();
    }
};
}
