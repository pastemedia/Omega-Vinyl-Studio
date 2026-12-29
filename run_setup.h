#pragma once
#include "console.h"
#include "plot_output.h"

namespace consoleui {
struct RunSetup:QDialog {
    spool::Job job;
    cutter::RunInfo info;
    cutter::RunMap map;
    QCheckBox feed{"Advance vinyl automatically after cut commands"};
    QCheckBox ready{"Origin set, cutter idle and full media travel clear"};
    QDoubleSpinBox extra;
    QSpinBox speed;
    QComboBox ports,preset;
    QSpinBox block,delay,reserve,replyMs;
    QCheckBox batch{"Batch up to 4 blocks per reply (250 ms maximum)"};
    cutter::BufferPolicy bufferPolicy()const{
        return buffered()?cutter::BufferPolicy{reserve.value(),replyMs.value(),batch.isChecked()}:cutter::BufferPolicy{};
    }
    QCheckBox verified{"My cutter manual confirms ESC . B during cutting"};
    plotout::Destination destination;
    QPushButton choose{"Output..."};
    QTimer scan;
    bool serial() const{return destination.kind==plotout::Serial;}
    bool buffered() const{return serial()&&preset.currentIndex()==3;}
    void rescan(){
        if(!serial()||ports.view()->isVisible()||QApplication::activeModalWidget()!=this)return;
        QString selected=ports.currentIndex()<0?job.profile.port:ports.currentText();
        auto oldId=ports.currentData().toString();
        QSignalBlocker guard(ports);
        ports.clear();
        for(auto port:QSerialPortInfo::availablePorts())
            if(job.profile.port.isEmpty()||job.profile.port==port.portName())
                ports.addItem(port.portName(),cutter::adapterId(port));
        ports.setCurrentIndex(selected.isEmpty()?-1:ports.findText(selected));
        if(ports.currentIndex()<0||oldId!=ports.currentData().toString())ready.setChecked(false);
        refresh();
    }
    void setOutput(plotout::Destination to){
        destination=to;ready.setChecked(false);preset.setCurrentIndex(0);applyPreset();
        ports.setVisible(serial());preset.setEnabled(serial());
        choose.setText(serial()?"Output...":"Change output...");
        refresh();
    }
    void applyPreset(){
        int index=preset.currentIndex();
        verified.setChecked(false);
        verified.setVisible(buffered());
        reserve.setVisible(buffered());replyMs.setVisible(buffered());batch.setVisible(buffered());
        reserve.setValue(8);replyMs.setValue(1800);batch.setChecked(false);
        block.setEnabled(index!=0);delay.setEnabled(index!=0);
        int cap=index==1?32:index==2?128:1024;
        block.setValue(qMin(cap,job.profile.driver.block));
        delay.setValue(qMax(index==1?20:index==2?3:0,job.profile.delayMs));
        ready.setChecked(false);refresh();
    }
    QLabel estimate,target,connection;
    QPushButton send{"Start cutting"},expand,close{"Cancel"};
    QByteArray tail;
    void refresh(){
        auto port=ports.currentText();
        bool listed=ports.currentIndex()>=0;
        bool match=listed&&cutter::matchesAdapter(job.profile,ports.currentData().toString());
        connection.setText(!listed?"Choose a connected port. Ports refresh automatically.":!match?"USB adapter mismatch. Check Connection wizard.":
            QString("%1    /    %2 baud    /    8N1    /    %3 flow").arg(port).arg(job.profile.baud).arg(cutter::flows().at(job.profile.flow)));
        if(!serial()){
            match=destination.valid();
            connection.setText(destination.label()+"\nRAW output   /   Serial settings inactive");
        }else if(listed&&!ports.currentData().toString().isEmpty())
            connection.setText(connection.text()+"\nUSB   "+ports.currentData().toString());
        tail.clear();info.rate=speed.value();info.feed=0;
        extra.setEnabled(feed.isChecked());
        target.setText("Automatic feed off. Wait for the machine to finish before unloading.");
        if(feed.isChecked()&&!job.profile.dmpl){
            Advance move(job,extra.value());tail=move.bytes;
            if(!tail.isEmpty())info.feed=move.targetY-move.endY;
            target.setText(tail.isEmpty()?"Feed outside loaded length. Reduce clearance or turn feed off.":
                QString("Tool up    /    X %1 mm    /    Y %2 → %3 mm\nVerify PU support and roller clearance. No return to zero.")
                .arg(move.x,0,'f',2).arg(move.endY,0,'f',2).arg(move.targetY,0,'f',2));
        }
        map.update();
        estimate.setText(QString("Estimated motion    %1\nCut %2 mm    /    Travel %3 mm    /    Lifts %4\nTravel at 300 mm/s, lift cycle 150 ms")
            .arg(cutter::durationText(info.seconds())).arg(info.cut,0,'f',1).arg(info.travel+info.feed,0,'f',1).arg(info.lifts));
        bool valid=match&&(!buffered()||verified.isChecked())&&(!feed.isChecked()||!tail.isEmpty());
        ready.setEnabled(valid);send.setEnabled(valid&&ready.isChecked());
    }
    RunSetup(spool::Job input,int id,QWidget *parent):QDialog(parent),job(input),
        info(job.inspect(),job.width,job.height),map(info){
        setWindowTitle("Cutting controller   /   Job setup");resize(1020,670);
        auto *grid=new QGridLayout(this);grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        auto heading=[](QString text){
            auto *label=new QLabel(text);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);
            label->setStyleSheet("background:#183850;color:white;font-weight:bold;padding:11px;");return label;
        };
        grid->addWidget(heading(QString("CUTTING CONTROLLER    /    #%1    /    ").arg(id)+job.title.left(100)),0,0);
        cutter::fullScreenButton(this,&expand);grid->addWidget(&expand,0,1);
        auto *left=new QVBoxLayout;grid->addLayout(left,1,0);
        left->addWidget(&map,1);
        left->addWidget(heading("TRANSMISSION    /    THIS RUN ONLY"));
        preset.addItems({"Saved profile","Slow serial","Long roll"});
        if(!job.profile.dmpl)preset.addItem("Adaptive buffer (HP-GL)");
        left->addWidget(&preset);
        auto *settings=new QHBoxLayout;left->addLayout(settings);
        block.setRange(16,1024);block.setSuffix(" B");
        delay.setRange(0,1000);delay.setSuffix(" ms");
        settings->addWidget(new QLabel("Block limit"));settings->addWidget(&block,1);
        settings->addWidget(new QLabel("Command delay"));settings->addWidget(&delay,1);
        auto *adaptive=new QHBoxLayout;
        reserve.setRange(8,256);reserve.setPrefix("Reserve  ");reserve.setSuffix(" B");
        reserve.setToolTip("Leave this much reported free space unused for controller overhead.");
        replyMs.setRange(500,qMin(10000,job.profile.timeout*1000));replyMs.setSingleStep(100);
        replyMs.setPrefix("Reply limit  ");replyMs.setSuffix(" ms");
        adaptive->addWidget(&reserve);adaptive->addWidget(&replyMs);
        left->addLayout(adaptive);
        batch.setToolTip("Requires zero command delay. Only use on a tested cutter with reliable byte counts.");
        left->addWidget(&batch);
        left->addWidget(&verified);
        verified.setToolTip("Requires bidirectional serial and free space replies in bytes. A missing or invalid reply stops transmission.");
        auto *side=new QVBoxLayout;grid->addLayout(side,1,1);
        side->addWidget(heading("01    "+job.profile.name+"    /    "+job.profile.language()));
        for(auto port:QSerialPortInfo::availablePorts())
            if(job.profile.port.isEmpty()||job.profile.port==port.portName())ports.addItem(port.portName(),cutter::adapterId(port));
        ports.setCurrentIndex(job.profile.port.isEmpty()?-1:ports.findText(job.profile.port));
        ports.setPlaceholderText(job.profile.port.isEmpty()?"Select a port":job.profile.port);
        auto *output=new QHBoxLayout;side->addLayout(output);
        output->addWidget(&ports,1);output->addWidget(&choose);choose.setAutoDefault(false);
        side->addWidget(&connection);
        connect(&choose,&QPushButton::clicked,this,[this]{
            ready.setChecked(false);
            auto identity=QJsonArray{spool::station(job.profile),job.profile.model,job.profile.language(),job.profile.adapter};
            auto key="plotOutput/"+QString::fromLatin1(QJsonDocument(identity).toJson(QJsonDocument::Compact).toBase64(QByteArray::Base64UrlEncoding));
            plotout::Selector selector(this,key,job.profile.language(),destination);
            if(selector.exec()==QDialog::Accepted)setOutput(selector.destination());
        });
        connect(&scan,&QTimer::timeout,this,&RunSetup::rescan);scan.start(2000);
        side->addWidget(heading("02    MOTION ESTIMATE"));
        auto *row=new QHBoxLayout;row->addWidget(new QLabel("Estimated cut speed"));
        speed.setRange(1,5000);speed.setValue(100);speed.setSuffix(" mm/s");row->addWidget(&speed);side->addLayout(row);
        speed.setToolTip("Estimate only. Does not change the cutter speed command.");
        side->addWidget(&estimate);
        side->addWidget(heading("03    FINISHING    /    THIS RUN ONLY"));
        feed.setEnabled(!job.profile.dmpl);side->addWidget(&feed);
        extra.setRange(.1,500);extra.setValue(10);extra.setSuffix(" mm");extra.setPrefix("Beyond furthest cut    ");
        side->addWidget(&extra);side->addWidget(&target);side->addStretch();
        auto *details=new QLabel(QString("%1 × %2 mm    /    Passes per path  %3\n").arg(job.width).arg(job.height).arg(job.passes)+job.profile.summary(false));
        for(auto *l:{details,&connection,&estimate,&target}){
            l->setWordWrap(true);l->setMinimumHeight(66);l->setTextFormat(Qt::PlainText);l->setStyleSheet("color:#183850;background:#e5eef5;padding:7px;font-size:14px;");
        }
        grid->addWidget(details,2,0);
        auto *notice=new QLabel("Motion may start immediately. Use the physical stop for buffered movement.");
        notice->setWordWrap(true);notice->setStyleSheet("background:#fff0dc;color:#834414;padding:9px;");grid->addWidget(notice,2,1);
        grid->addWidget(&ready,3,0);auto *actions=new QHBoxLayout;grid->addLayout(actions,3,1);
        close.setAutoDefault(false);send.setAutoDefault(false);
        send.setStyleSheet("QPushButton{background:#087870;color:white;font-weight:bold;padding:12px;}QPushButton:disabled{background:#738699;}");
        actions->addWidget(&close);actions->addWidget(&send,1);
        auto changed=[this]{ready.setChecked(false);refresh();};
        applyPreset();
        connect(&preset,QOverload<int>::of(&QComboBox::currentIndexChanged),this,&RunSetup::applyPreset);
        connect(&block,QOverload<int>::of(&QSpinBox::valueChanged),this,changed);
        connect(&delay,QOverload<int>::of(&QSpinBox::valueChanged),this,[this,changed](int ms){
            if(ms)batch.setChecked(false);
            batch.setEnabled(!ms);changed();
        });
        connect(&reserve,QOverload<int>::of(&QSpinBox::valueChanged),this,changed);
        connect(&replyMs,QOverload<int>::of(&QSpinBox::valueChanged),this,changed);
        connect(&batch,&QCheckBox::toggled,this,changed);
        connect(&verified,&QCheckBox::toggled,this,changed);
        connect(&ports,QOverload<int>::of(&QComboBox::currentIndexChanged),this,changed);
        connect(&feed,&QCheckBox::toggled,this,changed);
        connect(&extra,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,changed);
        connect(&speed,QOverload<int>::of(&QSpinBox::valueChanged),this,changed);
        connect(&ready,&QCheckBox::toggled,this,[this]{refresh();});
        connect(&send,&QPushButton::clicked,this,[this]{refresh();if(send.isEnabled())accept();});
        connect(&close,&QPushButton::clicked,this,&QDialog::reject);
        refresh();
    }
};
}
