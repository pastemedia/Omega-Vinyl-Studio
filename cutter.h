#pragma once
#include <QtWidgets>
#include <QtSerialPort/QSerialPort>
#include <QtSerialPort/QSerialPortInfo>

namespace cutter {
inline QStringList flows(){return {"None","RTS/CTS","XON/XOFF"};}
inline QStringList rates(){return {"1200","2400","4800","9600","19200","38400","57600","115200"};}

struct Profile {
    QString name="Generic HP-GL",port;
    int baud=9600,flow=0,timeout=10;
    double offset=0,overcut=0,scaleX=1,scaleY=1;
    int speed=0,force=0;
    bool valid() const{
        return !name.trimmed().isEmpty()&&name.size()<=60&&rates().contains(QString::number(baud))&&
            flow>=0&&flow<flows().size()&&timeout>=2&&timeout<=120&&
            offset>=0&&offset<=2&&overcut>=0&&overcut<=5&&
            scaleX>=.9&&scaleX<=1.1&&scaleY>=.9&&scaleY<=1.1&&
            speed>=0&&speed<=100&&force>=0&&force<=100;
    }
    QVariantMap options() const{
        return {{"offset",offset},{"overcut",overcut},{"speed",speed},{"force",force},{"scaleX",scaleX},{"scaleY",scaleY}};
    }
    QString summary() const{
        return QString("%1  |  Offset %2 mm  |  Overcut %3 mm  |  Speed %4  |  Force %5")
            .arg(name).arg(offset).arg(overcut)
            .arg(speed?"VS"+QString::number(speed):"device")
            .arg(force?"FS"+QString::number(force):"device")+QString("  |  Scale %1 × %2").arg(scaleX,0,'f',4).arg(scaleY,0,'f',4);
    }
    static Profile fromJson(QJsonObject o){
        Profile p;
        p.name=o["name"].toString();p.port=o["port"].toString();
        p.baud=o["baud"].toInt();p.flow=o["flow"].toInt(-1);p.timeout=o["timeout"].toInt();
        p.speed=o["speed"].toInt(-1);p.force=o["force"].toInt(-1);
        p.offset=o["offset"].toDouble(-1);p.overcut=o["overcut"].toDouble(-1);
        p.scaleX=o["scaleX"].toDouble(1);p.scaleY=o["scaleY"].toDouble(1);
        return p;
    }
    QJsonObject json() const{
        auto o=QJsonObject::fromVariantMap(options());
        o["name"]=name;o["port"]=port;o["baud"]=baud;o["flow"]=flow;o["timeout"]=timeout;
        return o;
    }
};

struct Profiles {
    QVector<Profile> list{Profile{}};
    int active=0;
    Profile current() const{return list.at(active);}
    bool save(QString file) const{
        QJsonArray rows;
        for(auto p:list){
            if(!p.valid())return false;
            rows.append(p.json());
        }
        QJsonObject root{{"profiles",rows},{"active",active}};
        auto data=QJsonDocument(root).toJson();
        QSaveFile f(file);
        return f.open(QIODevice::WriteOnly)&&f.write(data)==data.size()&&f.commit();
    }
    bool load(QString file){
        QFile f(file);
        if(!f.exists())return true;
        if(!f.open(QIODevice::ReadOnly)||f.size()>256000)return false;
        auto root=QJsonDocument::fromJson(f.readAll()).object();
        QVector<Profile> loaded;
        for(auto value:root.value("profiles").toArray()){
            auto o=value.toObject();
            auto p=Profile::fromJson(o);
            if(!p.valid())return false;
            loaded<<p;
        }
        int index=root["active"].toInt(-1);
        if(index<0||index>=loaded.size()||loaded.size()>100)return false;
        list=loaded;active=index;return true;
    }
};

struct Editor:QDialog {
    Profiles draft;
    QComboBox profiles,port,baud,flow;
    QLineEdit name;
    QSpinBox timeout,speed,force;
    QDoubleSpinBox offset,overcut;
    QCheckBox useSpeed{"Enable VS speed"},useForce{"Enable FS pressure"};
    QPushButton remove{"Delete"},copy{"Duplicate"};

    void ports(QString selected){
        port.clear();port.addItem("Choose when sending",QString());
        for(auto info:QSerialPortInfo::availablePorts())
            port.addItem(info.portName()+"  "+info.description(),info.portName());
        if(!selected.isEmpty()&&port.findData(selected)<0)port.addItem(selected+" (offline)",selected);
        port.setCurrentIndex(qMax(0,port.findData(selected)));
    }
    void capture(){
        auto &p=draft.list[draft.active];
        p.name=name.text().trimmed();p.port=port.currentData().toString();
        p.baud=baud.currentText().toInt();p.flow=flow.currentIndex();p.timeout=timeout.value();
        p.offset=offset.value();p.overcut=overcut.value();
        p.speed=useSpeed.isChecked()?speed.value():0;p.force=useForce.isChecked()?force.value():0;
    }
    void refresh(){
        QSignalBlocker block(profiles);
        profiles.clear();
        for(auto p:draft.list)profiles.addItem(p.name);
        profiles.setCurrentIndex(draft.active);
        auto p=draft.current();
        name.setText(p.name);ports(p.port);
        baud.setCurrentText(QString::number(p.baud));flow.setCurrentIndex(p.flow);timeout.setValue(p.timeout);
        offset.setValue(p.offset);overcut.setValue(p.overcut);
        useSpeed.setChecked(p.speed>0);speed.setEnabled(p.speed>0);speed.setValue(qMax(1,p.speed));
        useForce.setChecked(p.force>0);force.setEnabled(p.force>0);force.setValue(qMax(1,p.force));
        remove.setEnabled(draft.list.size()>1);copy.setEnabled(draft.list.size()<100);
    }
    explicit Editor(const Profiles &profilesIn,QWidget *owner):QDialog(owner),draft(profilesIn){
        setWindowTitle("Cutter profiles   /   HP-GL");resize(540,520);
        auto *layout=new QVBoxLayout(this);
        auto *top=new QHBoxLayout;
        top->addWidget(&profiles,1);top->addWidget(&copy);top->addWidget(&remove);layout->addLayout(top);
        auto *form=new QFormLayout;layout->addLayout(form);
        name.setMaxLength(60);
        form->addRow("Profile name",&name);
        auto *portsRow=new QHBoxLayout;
        auto *scan=new QPushButton("Refresh");
        port.setMinimumContentsLength(14);port.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        portsRow->addWidget(&port,1);portsRow->addWidget(scan);
        form->addRow("Serial port",portsRow);
        baud.addItems(rates());flow.addItems(flows());
        form->addRow("Baud rate   /   8N1",&baud);form->addRow("Flow control",&flow);
        timeout.setRange(2,120);timeout.setSuffix(" s");form->addRow("Stall timeout",&timeout);
        for(auto *box:{&offset,&overcut}){box->setSingleStep(.05);box->setSuffix(" mm");}
        offset.setRange(0,2);overcut.setRange(0,5);
        form->addRow("Software blade offset",&offset);form->addRow("Closed-path overcut",&overcut);
        speed.setRange(1,100);force.setRange(1,100);
        form->addRow(&useSpeed,&speed);form->addRow(&useForce,&force);
        auto *note=new QLabel("40 units/mm, lower-left origin. Leave software offset and overcut at zero if handled by the cutter. VS and FS are raw command values, not mm/s or grams. Enable each only if the device manual confirms the command and range.");
        note->setWordWrap(true);note->setStyleSheet("background:#fff2dc;color:#754010;padding:10px;");
        layout->addWidget(note);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(&useSpeed,&QCheckBox::toggled,&speed,&QSpinBox::setEnabled);
        connect(&useForce,&QCheckBox::toggled,&force,&QSpinBox::setEnabled);
        connect(&name,&QLineEdit::textChanged,[this](const QString &text){
            profiles.setItemText(draft.active,text);
        });
        connect(scan,&QPushButton::clicked,[this]{ports(port.currentData().toString());});
        connect(&profiles,QOverload<int>::of(&QComboBox::currentIndexChanged),[this](int index){
            if(index<0)return;
            capture();draft.active=index;refresh();
        });
        connect(&copy,&QPushButton::clicked,[this]{
            capture();auto p=draft.current();p.name=p.name.left(52)+" copy";p.port.clear();
            draft.list<<p;draft.active=draft.list.size()-1;refresh();name.setFocus();name.selectAll();
        });
        connect(&remove,&QPushButton::clicked,[this]{
            if(draft.list.size()<=1)return;
            draft.list.removeAt(draft.active);draft.active=0;refresh();
        });
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,[this]{
            capture();QSet<QString> names;
            for(auto p:draft.list){
                if(!p.valid()||names.contains(p.name.toCaseFolded())){
                    QMessageBox::warning(this,"Profiles","Each profile needs a unique, nonempty name.");return;
                }
                names.insert(p.name.toCaseFolded());
            }
            accept();
        });
        refresh();
    }
};
inline QString openPort(QSerialPort &device,QString port,const Profile &p){
    if(port.isEmpty()||p.flow<0||p.flow>=flows().size()||!rates().contains(QString::number(p.baud)))
        return "Choose a port, supported baud rate and flow control.";
    device.setPortName(port);
    const QSerialPort::FlowControl flow[]={QSerialPort::NoFlowControl,QSerialPort::HardwareControl,QSerialPort::SoftwareControl};
    if(!device.setBaudRate(p.baud)||!device.setDataBits(QSerialPort::Data8)||
       !device.setStopBits(QSerialPort::OneStop)||!device.setParity(QSerialPort::NoParity)||
       !device.setFlowControl(flow[p.flow])||!device.open(QIODevice::WriteOnly))
        return "Cannot open "+port+": "+device.errorString();
    return {};
}
// Queue at most one block at a time. Never resend a partially written block
// after cancellation, an I/O error, or a stall.
inline QString transfer(QSerialPort &device,const QByteArray &bytes,int seconds,QWidget *parent){
    QDialog progress(parent);
    progress.setObjectName("serialTransfer");
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setWindowTitle("Cutting Manager   /   "+device.portName());
    progress.setMinimumWidth(480);
    QVBoxLayout layout(&progress);
    QLabel status("Sending HP-GL"),note("Pause and stop affect new data only. Use the cutter stop for buffered motion.");
    note.setWordWrap(true);
    QProgressBar bar;bar.setRange(0,bytes.size());bar.setValue(0);
    QPushButton pause("Pause sending"),stop("Stop sending");
    pause.setObjectName("pauseTransfer");pause.setAutoDefault(false);stop.setAutoDefault(false);
    QHBoxLayout controls;controls.addStretch();controls.addWidget(&pause);controls.addWidget(&stop);
    layout.addWidget(&status);layout.addWidget(&bar);layout.addWidget(&note);layout.addLayout(&controls);
    bool paused=false;
    QElapsedTimer elapsed;elapsed.start();
    qint64 lastUpdate=-250;
    QEventLoop loop;
    QTimer stall;
    stall.setSingleShot(true);stall.setInterval(seconds*1000);
    QString failure;
    qint64 queued=0,written=0;
    bool done=false;
    auto finish=[&](QString message){
        if(done)return;
        done=true;failure=message;loop.quit();
    };
    auto pump=[&]{
        if(done||queued!=written)return;
        if(written==bytes.size()){finish({});return;}
        if(paused)return;
        auto n=device.write(bytes.constData()+queued,qMin<qint64>(256,bytes.size()-queued));
        if(n<=0)finish("Serial write failed: "+device.errorString());
        else queued+=n;
    };
    QObject::connect(&pause,&QPushButton::clicked,&loop,[&]{
        paused=!paused;
        pause.setText(paused?"Resume sending":"Pause sending");
        if(paused)stall.stop();
        else{stall.start();QTimer::singleShot(0,&loop,pump);}
    });
    QObject::connect(&stop,&QPushButton::clicked,&progress,&QDialog::reject);
    QObject::connect(&progress,&QDialog::rejected,&loop,[&]{finish("Transfer cancelled.");});
    QObject::connect(&stall,&QTimer::timeout,&loop,[&]{finish("Transfer stalled.");});
    QObject::connect(&device,&QSerialPort::errorOccurred,&loop,[&](QSerialPort::SerialPortError e){
        if(e!=QSerialPort::NoError)finish("Serial error: "+device.errorString());
    });
    QObject::connect(&device,&QSerialPort::bytesWritten,&loop,[&](qint64 n){
        if(done||n<=0)return;
        written+=n;if(!paused)stall.start();
        auto ms=elapsed.elapsed();
        if(ms-lastUpdate>=250||written==bytes.size()){
            lastUpdate=ms;
            status.setText(QString("Sending HP-GL   /   %1 of %2 bytes   /   %3 s elapsed\n%4 bytes/s average.")
                .arg(written).arg(bytes.size()).arg(ms/1000.,0,'f',1).arg(written*1000/qMax<qint64>(1,ms)));
        }
        bar.setValue(int(written));
        QTimer::singleShot(0,&loop,pump);
    });
    progress.show();stall.start();
    QTimer::singleShot(0,&loop,pump);
    loop.exec();
    if(!failure.isEmpty())device.clear(QSerialPort::Output);
    return failure;
}
} // namespace cutter
