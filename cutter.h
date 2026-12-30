#pragma once
#include <QtWidgets>
#include "driver.h"
#include "transmission.h"
#include "transfer_panel.h"
#include "protocol.h"
#include <QtSerialPort/QSerialPort>
#include <QtSerialPort/QSerialPortInfo>

namespace cutter {
inline QStringList flows(){return {"None","RTS/CTS","XON/XOFF"};}
inline QStringList rates(){return {"1200","2400","4800","9600","19200","38400","57600","115200"};}

inline const QMap<QString,QString> &artCutModels(){
    static const QMap<QString,QString> models{{"Bravo","BX Series (4 ft)"},{"MyCut","MC Series (4 ft)"}};
    return models;
}
inline bool artCutTemplate(const QString &maker,const QString &model){
    if(maker.isEmpty()||model.isEmpty())return false;
    const auto &models=artCutModels();
    for(auto it=models.cbegin();it!=models.cend();++it)
        if(maker.trimmed().compare(it.key(),Qt::CaseInsensitive)==0)
            return model.trimmed().compare(it.value(),Qt::CaseInsensitive)==0;
    return false;
}
inline bool artCutWidth(double width){return width>0&&width<=1219.2;}

// Labels and setup guidance only. A model name cannot establish the active dialect.
inline QMap<QString,QStringList> machineCatalog(){
    return {
        {"ARC Sign",{"X1200TF"}},
        {"Bravo",{artCutModels().value("Bravo")}},
        {"MyCut",{artCutModels().value("MyCut")}},
        {"Creation PCUT",{"CT630","CT1200","CS630","CT900","CT1500","CS1200"}},
        {"Refine",{"MH721","MH1351","MH365","MH871"}},
        {"Redsail",{"RS720C","RS1360C","RS360C","RS800C","RS1120C"}},
        {"Jinka",{"JK-721","JK-1351"}},
        {"Liyu",{"SC631","SC801","SC1261","TC631","TC1261","SC631-A","SC801-A","SC1261-A","TC801"}},
        {"Skycut",{"D24","D48","V24","V48"}},
        {"Vevor",{"KH-375","KH-720","KH-870","KH-1350"}},
        {"GCC",{"Expert II 24","Expert II 52","Jaguar V"}},
        {"Mimaki",{"CG-60SRIII","CG-100SRIII","CG-130SRIII","CG-60AR","CG-100AR","CG-130AR","CG-60SL","CG-75FXII","CG-130FXII","CG-160FXII"}},
        {"Graphtec",{"CE6000-60","CE7000-60","CE7000-130","CE8000-60","FC9000-75","FC9000-140","CE6000-40","CE6000-120","CE7000-40","CE7000-160","CE8000-40","CE8000-130","FC9000-100","FC9000-160","CE5000-40","CE5000-60","CE5000-120","FC8600-60","FC8600-75","FC8600-100","FC8600-130","FC8600-160"}},
        {"Roland",{"CAMM-1 GS-24","CAMM-1 GX-24","CAMM-1 GS2-24","CAMM-1 GR2-540","CAMM-1 GR2-640","CAMM-1 GR-420","CAMM-1 GR-540","CAMM-1 GR-640","CAMM-1 GX-300","CAMM-1 GX-500","CAMM-1 GX-400","CAMM-1 GX-640","CAMM-1 CX-24","CAMM-1 CX-12","CAMM-1 CM-24"}},
        {"Summa",{"S One D60","S One D120","S One D140","S One D160","SummaCut D60","SummaCut D120","SummaCut D140","SummaCut D160","S2 T75","S2 T120","S2 T140","S2 T160"}},
        {"USCutter",{"MH 721","SC2 28","MH 871","MH 1351","SC2 53","SC2 34"}},
        {"Generic",{"Chinese cutter (serial)","USB serial cutter","Other serial plotter"}}};
}
inline QString machineGuide(QString maker){
    if(maker=="ARC Sign")return "X1200TF  /  Ver5.044    •    Panel X and Y scale 10000 are reference readings. Verify units/mm and usable width separately. Leave the panel unchanged.";
    if(artCutModels().contains(maker))return "Copy verified ArtCut settings for this cutter. Four feet is 1219.2 mm nominal. Enter usable X after margins. USB does not establish protocol or port.";
    if(maker=="Skycut")return "Check the exact interface and command set on your board. A USB socket alone does not provide a serial port. Confirm HP-GL support before testing.";
    if(maker=="Mimaki")return "Check the command mode and step size. MGL-IIc and MGL-Ic are not native Omega protocols. Confirm the exact HP-GL subset before testing.";
    if(maker=="Creation PCUT"||maker=="Refine"||maker=="Redsail"||maker=="USCutter"||maker=="Liyu"||maker=="Jinka"||maker=="Vevor")
        return "Controller boards vary. Check the emulation, step size and handshake. For a small serial buffer try the slow preset on scrap after matching the panel.";
    if(maker=="Graphtec")return "Check COMMAND on the panel. Choose HP-GL only if available and selected. GP-GL is unsupported. Verify the step size for that mode.";
    if(maker=="Roland")return "Check the manual for HP-GL compatibility and a serial interface. CAMM-GL or a USB printer driver alone cannot establish compatibility.";
    if(maker=="GCC")return "Confirm the active emulation and serial handshake in the cutter menu. Match the resolution before checking pen travel.";
    if(maker=="Summa")return "Confirm the exact emulation on the panel. DMPL variants differ. Only mode 2 is available experimentally.";
    return "Check the controller manual for serial settings and command language. USB bridge names identify adapters only. Install the correct Windows serial driver.";
}

inline void widthField(QDoubleSpinBox &box){
    box.setDecimals(2);box.setRange(0,50000);box.setSuffix(" mm");box.setSpecialValueText("Not set");
    box.setToolTip("Usable sheet X from the origin to the travel limit. Exclude clamps and roller margins. Zero disables this additional limit.");
}

inline void pivotChoices(QComboBox &box){
    box.addItem("Automatic",0);
    for(int angle:{10,5,3})box.addItem(QString("Up to %1°").arg(angle),angle);
    box.setToolTip("Maximum angular step around a blade pivot. Smaller steps can add commands. Requires a nonzero software offset.");
}

struct Profile {
    QString name="Generic HP-GL",port;
    int baud=9600,flow=0,timeout=10;
    double offset=0,overcut=0,scaleX=1,scaleY=1;
    int speed=0,force=0;
    Driver driver;
    QString model,maker,adapter,station;
    QString machine() const{return (maker+" "+model).trimmed();}
    bool dmpl=false,allowTap=false;
    int delayMs=0;
    int pivotStep=0;
    bool serialPending=false;
    bool isArc()const{
        return maker.trimmed().compare("ARC Sign",Qt::CaseInsensitive)==0&&model.trimmed().compare("X1200TF",Qt::CaseInsensitive)==0;
    }
    QString language() const{return dmpl?"DMPL mode 2 (experimental)":"HP-GL";}
    QByteArray wire(const QByteArray &data) const{return dmpl?dmpl2(data):data;}
    QString outputName(QString file) const{
        if(dmpl&&file.endsWith(".plt",Qt::CaseInsensitive)){file.chop(4);file+=".dmpl";}
        return file;
    }
    QString filter() const{return dmpl?"DMPL (*.dmpl)":"Plotter (*.plt)";}
    bool valid() const{
        if(!artCutWidth(driver.maxWidth)&&(artCutTemplate(maker,model)||isArc()))return false;
        return (pivotStep==0||pivotStep==10||pivotStep==5||pivotStep==3)&&delayMs>=0&&delayMs<=1000&&model.size()<=60&&maker.size()<=60&&adapter.size()<=256&&(!dmpl||(!speed&&!force))&&driver.valid()&&!name.trimmed().isEmpty()&&name.size()<=60&&rates().contains(QString::number(baud))&&
            flow>=0&&flow<flows().size()&&timeout>=2&&timeout<=120&&
            offset>=0&&offset<=2&&overcut>=0&&overcut<=5&&
            scaleX>=.9&&scaleX<=1.1&&scaleY>=.9&&scaleY<=1.1&&
            speed>=0&&speed<=100&&force>=0&&force<=100;
    }
    QVariantMap options() const{
        QVariantMap result{{"protocol",dmpl?"dmpl2":"hpgl"},{"offset",offset},{"overcut",overcut},{"speed",speed},{"force",force},{"scaleX",scaleX},{"scaleY",scaleY},{"maxWidth",driver.maxWidth},{"resolution",driver.resolution},{"swapAxes",driver.swapAxes},{"reverseX",driver.reverseX},{"reverseY",driver.reverseY}};
        if(pivotStep)result["pivotStep"]=pivotStep;
        return result;
    }
    QString summary(bool includeBlock=true) const{
        return language()+"   /   "+QString("%1  |  Offset %2 mm  |  Overcut %3 mm  |  Speed %4  |  Force %5")
            .arg(name).arg(offset).arg(overcut)
            .arg(speed?"VS"+QString::number(speed):"device")
            .arg(force?"FS"+QString::number(force):"device")+(pivotStep?QString("  |  Pivot ≤ %1°").arg(pivotStep):QString())+QString("  |  Scale %1 × %2").arg(scaleX,0,'f',4).arg(scaleY,0,'f',4)+"\n"+driver.description()+(includeBlock?QString("   /   %1 B blocks").arg(driver.block):QString());
    }
    static Profile fromJson(QJsonObject o){
        Profile p;
        QString protocol=o.value("protocol").toString();
        if(o.contains("protocol")&&protocol!="hpgl"&&protocol!="dmpl2"){p.driver.resolution=0;return p;}
        p.dmpl=protocol=="dmpl2";
        for(auto field:{"model","maker","adapter","port"})
            if(o.contains(field)&&!o[field].isString()){p.driver.resolution=0;return p;}
        if(o.contains("serialPending")&&!o["serialPending"].isBool()){p.driver.resolution=0;return p;}
        p.serialPending=o["serialPending"].toBool();
        p.station=o["station"].toString();
        p.model=o["model"].toString();
        p.maker=o["maker"].toString();p.adapter=o["adapter"].toString();
        p.allowTap=o["allowTap"].toBool(false);
        if(o.contains("delayMs"))p.delayMs=o["delayMs"].toInt(-1);
        p.name=o["name"].toString();p.port=o["port"].toString();
        p.baud=o["baud"].toInt();p.flow=o["flow"].toInt(-1);p.timeout=o["timeout"].toInt();
        p.speed=o["speed"].toInt(-1);p.force=o["force"].toInt(-1);
        if(o.contains("pivotStep"))p.pivotStep=o["pivotStep"].toInt(-1);
        p.offset=o["offset"].toDouble(-1);p.overcut=o["overcut"].toDouble(-1);
        p.scaleX=o["scaleX"].toDouble(1);p.scaleY=o["scaleY"].toDouble(1);
        int fields=0;
        for(auto key:{"resolution","block","swapAxes","reverseX","reverseY"})if(o.contains(key))++fields;
        if(fields!=0&&fields!=5){p.driver.resolution=0;return p;}
        if(o.contains("maxWidth"))p.driver.maxWidth=o["maxWidth"].toDouble(-1);
        if(o.contains("resolution"))p.driver.resolution=o["resolution"].toInt(-1);
        if(o.contains("block"))p.driver.block=o["block"].toInt(-1);
        for(auto key:{"swapAxes","reverseX","reverseY"})
            if(o.contains(key)&&!o[key].isBool())p.driver.resolution=0;
        p.driver.swapAxes=o["swapAxes"].toBool();p.driver.reverseX=o["reverseX"].toBool();p.driver.reverseY=o["reverseY"].toBool();
        return p;
    }
    QJsonObject json() const{
        auto o=QJsonObject::fromVariantMap(options());
        if(!driver.maxWidth)o.remove("maxWidth"); // Keep existing inspection keys stable.
        if(serialPending)o["serialPending"]=true;
        if(!station.isEmpty())o["station"]=station;
        o["maker"]=maker;o["adapter"]=adapter;
        o["allowTap"]=allowTap;o["block"]=driver.block;o["model"]=model;o["delayMs"]=delayMs;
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
        QSet<QString> seen;
        for(auto p:list){
            auto key=p.name.trimmed().toCaseFolded();
            if(!p.valid()||seen.contains(key))return false;
            seen.insert(key);
            rows.append(p.json());
        }
        QJsonObject root{{"profiles",rows},{"active",active}};
        auto data=QJsonDocument(root).toJson();
        if(data.size()>256000||list.size()>100||active<0||active>=list.size())return false;
        QSaveFile f(file);
        return f.open(QIODevice::WriteOnly)&&f.write(data)==data.size()&&f.commit();
    }
    bool load(QString file){
        QFile f(file);
        if(!f.exists())return true;
        if(!f.open(QIODevice::ReadOnly)||f.size()>256000)return false;
        auto root=QJsonDocument::fromJson(f.readAll()).object();
        QVector<Profile> loaded;QSet<QString> seen;
        for(auto value:root.value("profiles").toArray()){
            auto o=value.toObject();
            auto p=Profile::fromJson(o);
            if(!p.valid())return false;
            if(seen.contains(p.name.trimmed().toCaseFolded()))return false;
            seen.insert(p.name.trimmed().toCaseFolded());loaded<<p;
        }
        int index=root["active"].toInt(-1);
        if(index<0||index>=loaded.size()||loaded.size()>100)return false;
        list=loaded;active=index;return true;
    }
};

// A USB-serial bridge identifies the adapter, never the attached plotter.
inline QString adapterId(const QSerialPortInfo &info){
    if(!info.hasVendorIdentifier()||!info.hasProductIdentifier()||info.serialNumber().trimmed().isEmpty())return {};
    return QString("%1:%2:").arg(info.vendorIdentifier(),4,16,QChar('0'))
        .arg(info.productIdentifier(),4,16,QChar('0')).toUpper()+info.serialNumber().trimmed();
}
inline QString bridgeHint(int vendor,int product){
    if(vendor==0x1a86&&(product==0x7523||product==0x5523))return "WCH CH340/CH341 family";
    if(vendor==0x1a86&&(product==0x55d3||product==0x55d4))return "WCH CH343 family";
    if(vendor==0x0403&&(product==0x6010||product==0x6011))return "FTDI multi-interface family";
    if(vendor==0x10c4&&(product==0xea70||product==0xea71))return "Silicon Labs CP210x multi-interface family";
    if(vendor==0x0403&&(product==0x6001||product==0x6015))return "FTDI USB serial family";
    if(vendor==0x10c4&&product==0xea60)return "Silicon Labs CP210x family";
    if(vendor==0x067b&&product==0x2303)return "Prolific PL2303 family";
    return {};
}
inline QString connectedAdapter(const QString &port){
    const auto ports=QSerialPortInfo::availablePorts();
    QString identity;
    for(const auto &info:ports)if(info.portName()==port)identity=adapterId(info);
    if(identity.isEmpty())return {};
    for(const auto &info:ports)if(info.portName()!=port&&adapterId(info)==identity)return {};
    return identity;
}
inline bool matchesAdapter(const Profile &p,const QString &id){
    return p.adapter.isEmpty()||p.adapter==id;
}

// The portable format never carries a local port, USB serial or tool-test permission.
inline Profile portableProfile(Profile p){
    p.port.clear();p.adapter.clear();p.station.clear();p.allowTap=false;
    return p;
}
inline bool exportLibrary(Profiles fleet,const QString &file){
    for(auto &p:fleet.list)p=portableProfile(p);
    return fleet.save(file);
}
inline bool exportDriver(Profile p,const QString &file){
    p=portableProfile(p);
    Profiles one;one.list[0]=p;
    return one.save(file);
}
inline bool appendPortable(Profiles &dest,Profile p){
    if(dest.list.size()>=100||!p.valid())return false;
    p=portableProfile(p);
    auto original=p.name;
    for(int i=1;;i++){
        bool unique=true;
        for(const auto &existing:dest.list)if(existing.name.trimmed().compare(p.name.trimmed(),Qt::CaseInsensitive)==0)unique=false;
        if(unique)break;
        p.name=original.left(50)+" ("+QString::number(i+1)+")";
    }
    dest.list<<p;dest.active=dest.list.size()-1;
    return true;
}

inline bool importDriver(Profiles &dest,const QString &file){
    Profiles one;
    return QFileInfo(file).isFile()&&one.load(file)&&one.list.size()==1&&appendPortable(dest,one.current());
}

struct RestoreProfiles:QDialog {
    QTableWidget table;
    QCheckBox replace{"Replace all profiles and restore local ports, USB bindings and tap permissions"};
    QLabel summary;
    QPushButton apply{"Add selected copies"};
    Profiles result;
    RestoreProfiles(const Profiles &existing,const Profiles &backup,QWidget *owner):QDialog(owner){
        setWindowTitle("Review cutter backup");resize(860,465);
        auto *body=new QVBoxLayout(this);
        auto *help=new QLabel("Select profiles to add as copies. Copies keep motion and calibration settings, clear local connections and tool tap, and receive unique names. The current profile stays active.");
        help->setWordWrap(true);body->addWidget(help);
        table.setColumnCount(5);table.setRowCount(backup.list.size());
        table.setHorizontalHeaderLabels({"Profile","Protocol","Port","USB binding","Tool tap"});
        table.horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table.horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);
        table.setEditTriggers(QAbstractItemView::NoEditTriggers);
        table.setSelectionMode(QAbstractItemView::NoSelection);table.setAlternatingRowColors(true);
        for(int row=0;row<backup.list.size();++row){
            const auto &p=backup.list[row];
            QStringList text{p.name,p.dmpl?"DMPL 2":"HP-GL",p.port.left(30),p.adapter.isEmpty()?"None":"Bound",p.allowTap?"Enabled":"Off"};
            for(int col=0;col<text.size();++col){
                auto *item=new QTableWidgetItem(text[col]);table.setItem(row,col,item);
                item->setToolTip(p.summary()+"\n"+p.driver.description()+"\n"+p.adapter);
                if(!col)item->setCheckState(Qt::Unchecked);
            }
        }
        body->addWidget(&table);body->addWidget(&replace);
        summary.setTextFormat(Qt::PlainText);summary.setWordWrap(true);body->addWidget(&summary);
        auto *bar=new QDialogButtonBox(QDialogButtonBox::Cancel);bar->addButton(&apply,QDialogButtonBox::ActionRole);body->addWidget(bar);
        auto update=[this,existing,backup]{
            table.setEnabled(!replace.isChecked());
            result=replace.isChecked()?backup:existing;
            bool valid=true;int count=0;
            if(!replace.isChecked())for(int i=0;i<table.rowCount();++i)
                if(table.item(i,0)->checkState()==Qt::Checked){
                    ++count;
                    if(!appendPortable(result,backup.list[i]))valid=false;
                }
            if(!replace.isChecked())result.active=existing.active;
            apply.setText(replace.isChecked()?"Replace entire draft":"Add selected copies");
            apply.setEnabled(valid&&(replace.isChecked()||count));
            summary.setText(!valid?"Could not merge. Check the 100-profile limit and profile settings.":
                replace.isChecked()?QString("Replace %1 profiles with %2. Active cutter will be %3. Verify all bindings and permissions before saving.").arg(existing.list.size()).arg(backup.list.size()).arg(backup.current().name):
                QString("%1 selected    /    %2 profiles after merge    /    Cancel the editor to discard changes.").arg(count).arg(result.list.size()));
        };
        connect(&table,&QTableWidget::itemChanged,this,update);
        connect(&replace,&QCheckBox::toggled,this,update);
        connect(&apply,&QPushButton::clicked,this,&QDialog::accept);
        connect(bar,&QDialogButtonBox::rejected,this,&QDialog::reject);update();
    }
};

struct Editor:QDialog {
    Profiles draft;
    QComboBox profiles,port,baud,flow;
    QLineEdit name;
    QSpinBox timeout,speed,force,block;
    QComboBox resolution,protocol;
    QComboBox maker,models;
    QLineEdit &model=*new QLineEdit;
    QSpinBox delay;
    QCheckBox swapAxes{"Swap X/Y"},reverseX{"Reverse X"},reverseY{"Reverse Y"};
    QLabel mapping;
    QComboBox pivot;
    QDoubleSpinBox offset,overcut,maxWidth;
    QCheckBox allowTap{"Allow stationary PD / PU test (HP-GL, no delay)"};
    QCheckBox useSpeed{"Enable VS speed"},useForce{"Enable FS pressure"};
    QPushButton remove{"Delete"},copy{"Duplicate"},scan{"Refresh"};
    QLabel serialNotice;

    void ports(QString selected){
        port.clear();port.addItem("Choose when sending",QString());
        for(auto info:QSerialPortInfo::availablePorts())
            port.addItem(info.portName()+"  "+info.description(),info.portName());
        if(!selected.isEmpty()&&port.findData(selected)<0)port.addItem(selected+" (offline)",selected);
        port.setCurrentIndex(qMax(0,port.findData(selected)));
    }
    void capture(){
        auto &p=draft.list[draft.active];
        p.name=name.text().trimmed();
        if(!p.serialPending){
            p.port=port.currentData().toString();
            p.baud=baud.currentText().toInt();p.flow=flow.currentIndex();
        }
        p.timeout=timeout.value();
        p.pivotStep=pivot.currentData().toInt();
        p.offset=offset.value();p.overcut=overcut.value();
        p.driver={resolution.currentData().toInt(),block.value(),swapAxes.isChecked(),reverseX.isChecked(),reverseY.isChecked(),maxWidth.value()};
        p.maker=maker.currentText().trimmed();p.model=model.text().trimmed();p.dmpl=protocol.currentIndex()==1;p.delayMs=delay.value();
        p.allowTap=!p.dmpl&&!p.delayMs&&allowTap.isChecked();
        p.speed=!p.dmpl&&useSpeed.isChecked()?speed.value():0;p.force=!p.dmpl&&useForce.isChecked()?force.value():0;
    }
    void refresh(){
        QSignalBlocker profileSignals(profiles);
        profiles.clear();
        for(auto p:draft.list)profiles.addItem(p.name);
        profiles.setCurrentIndex(draft.active);
        auto p=draft.current();
        maker.setCurrentText(p.maker);model.setText(p.model);protocol.setCurrentIndex(p.dmpl?1:0);delay.setValue(p.delayMs);
        name.setText(p.name);ports(p.port);
        baud.setCurrentText(QString::number(p.baud));flow.setCurrentIndex(p.flow);timeout.setValue(p.timeout);
        const bool serialActive=!p.serialPending;
        serialNotice.setVisible(!serialActive);
        for(QWidget *w:{static_cast<QWidget*>(&port),static_cast<QWidget*>(&scan),static_cast<QWidget*>(&baud),static_cast<QWidget*>(&flow)})
            w->setEnabled(serialActive);
        pivot.setCurrentIndex(pivot.findData(p.pivotStep));
        offset.setValue(p.offset);overcut.setValue(p.overcut);
        maxWidth.setValue(p.driver.maxWidth);block.setValue(p.driver.block);resolution.setCurrentIndex(resolution.findData(p.driver.resolution));
        swapAxes.setChecked(p.driver.swapAxes);reverseX.setChecked(p.driver.reverseX);reverseY.setChecked(p.driver.reverseY);
        allowTap.setChecked(p.allowTap&&!p.dmpl&&!p.delayMs);
        useSpeed.setChecked(p.speed>0);speed.setEnabled(p.speed>0);speed.setValue(qMax(1,p.speed));
        useForce.setChecked(p.force>0);force.setEnabled(p.force>0);force.setValue(qMax(1,p.force));
        remove.setEnabled(draft.list.size()>1);copy.setEnabled(draft.list.size()<100);
    }
    explicit Editor(const Profiles &profilesIn,QWidget *owner):QDialog(owner),draft(profilesIn){
        setWindowTitle("Cutter profiles   /   Plotter output");resize(650,675);
        auto *layout=new QVBoxLayout(this);
        auto *top=new QHBoxLayout;
        top->addWidget(&profiles,1);top->addWidget(&copy);top->addWidget(&remove);layout->addLayout(top);
        auto *tabs=new QTabWidget;layout->addWidget(tabs);
        auto *general=new QWidget;tabs->addTab(general,"Connection and blade");
        auto *form=new QFormLayout(general);
        auto *driverTab=new QWidget;tabs->addTab(driverTab,"Driver and transmission");
        auto *driverForm=new QFormLayout(driverTab);
        auto catalog=machineCatalog();
        for(const auto &p:draft.list)if(!p.maker.isEmpty()&&!p.model.isEmpty()&&!catalog[p.maker].contains(p.model))
            catalog[p.maker]<<p.model;
        maker.setEditable(true);maker.addItem("");maker.addItems(catalog.keys());
        maker.lineEdit()->setMaxLength(60);maker.lineEdit()->setPlaceholderText("Select or type manufacturer");
        models.setEditable(true);models.setLineEdit(&model);
        model.setMaxLength(60);model.setPlaceholderText("Select or type model");
        connect(&maker,&QComboBox::currentTextChanged,this,[this,catalog](const QString &brand){
            models.clear();models.addItems(catalog.value(brand));models.setCurrentIndex(-1);
        });
        driverForm->addRow("Manufacturer",&maker);
        driverForm->addRow("Cutter model",&models);
        protocol.addItems({"HP-GL","DMPL mode 2 (experimental)"});
        driverForm->addRow("Protocol",&protocol);
        delay.setRange(0,1000);delay.setSuffix(" ms");delay.setSpecialValueText("No delay");
        driverForm->addRow("Command delay",&delay);
        for(int n=10;n<=1000;n+=10)resolution.addItem(QString::number(n)+" units/mm",n);
        driverForm->addRow("Resolution",&resolution);
        widthField(maxWidth);driverForm->addRow("Usable X width",&maxWidth);
        block.setToolTip("Maximum bytes per serial write. Keep flow control matched to the cutter.");block.setRange(16,1024);block.setSuffix(" bytes");block.setSingleStep(16);
        driverForm->addRow("Serial write block",&block);
        auto *axes=new QHBoxLayout;
        for(auto *box:{&reverseX,&reverseY,&swapAxes})axes->addWidget(box);
        driverForm->addRow("Sheet axes",axes);
        driverForm->addRow(&allowTap);
        auto enableTap=[this]{
            bool available=protocol.currentIndex()==0&&!delay.value();
            if(!available)allowTap.setChecked(false);
            allowTap.setEnabled(available);
        };
        connect(&protocol,QOverload<int>::of(&QComboBox::currentIndexChanged),this,enableTap);
        connect(&delay,QOverload<int>::of(&QSpinBox::valueChanged),this,enableTap);
        mapping.setMinimumHeight(66);
        mapping.setStyleSheet("background:#e3f3f1;color:#085c58;padding:12px;font-weight:bold");
        driverForm->addRow(&mapping);
        auto showMap=[this]{
            Driver d{resolution.currentData().toInt(),block.value(),swapAxes.isChecked(),reverseX.isChecked(),reverseY.isChecked(),maxWidth.value()};
            bool dm=protocol.currentIndex()==1;
            auto sample=d.encode("IN;PA;PU400,200;PU;",20,20);
            mapping.setText(d.description()+"\n10 × 5 mm from origin     "+QString::fromLatin1(dm?dmpl2(sample):sample));
            useSpeed.setEnabled(!dm);useForce.setEnabled(!dm);
            if(dm){useSpeed.setChecked(false);useForce.setChecked(false);}
        };
        for(auto *box:{&reverseX,&reverseY,&swapAxes})connect(box,&QCheckBox::toggled,this,showMap);
        connect(&protocol,QOverload<int>::of(&QComboBox::currentIndexChanged),this,showMap);
        connect(&protocol,QOverload<int>::of(&QComboBox::activated),this,[this](int index){
            if(name.text()=="Generic HP-GL"||name.text()=="Generic DMPL 2")
                name.setText(index?"Generic DMPL 2":"Generic HP-GL");
        });
        connect(&maxWidth,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,showMap);
        connect(&resolution,QOverload<int>::of(&QComboBox::currentIndexChanged),this,showMap);
        auto *help=new QLabel("Model labels do not select settings. Verify the dialect in the manual. Reversed axes send negative coordinates.");
        help->setWordWrap(true);driverForm->addRow(help);
        auto *backup=new QPushButton("Back up profiles...");
        auto *restore=new QPushButton("Restore profiles...");
        auto *files=new QHBoxLayout;files->addWidget(backup);files->addWidget(restore);driverForm->addRow(files);
        connect(backup,&QPushButton::clicked,this,[this]{
            capture();
            auto file=QFileDialog::getSaveFileName(this,"Back up cutter profiles","omega-cutters.json","Profiles (*.json)");
            if(!file.isEmpty()&&!draft.save(file))QMessageBox::warning(this,"Backup","Check profile names, settings and destination.");
        });
        connect(restore,&QPushButton::clicked,this,[this]{
            auto file=QFileDialog::getOpenFileName(this,"Restore cutter profiles",{},"Profiles (*.json)");
            if(file.isEmpty())return;
            Profiles imported;
            if(!QFileInfo(file).isFile()||!imported.load(file)){
                QMessageBox::warning(this,"Restore","Invalid cutter profile backup.");return;
            }
            capture();
            RestoreProfiles review(draft,imported,this);
            if(review.exec()==QDialog::Accepted){draft=review.result;refresh();}
        });
        name.setMaxLength(60);
        form->addRow("Profile name",&name);
        serialNotice.setText("USB serial is inactive for this profile. Configure baud, flow and COM port in Connection wizard (LAN and UDisk remain available).");
        serialNotice.setWordWrap(true);serialNotice.setStyleSheet("background:#e3eef6;color:#18364d;padding:7px;");
        form->addRow(&serialNotice);
        auto *portsRow=new QHBoxLayout;
        port.setMinimumContentsLength(14);port.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        portsRow->addWidget(&port,1);portsRow->addWidget(&scan);
        form->addRow("Serial port",portsRow);
        baud.addItems(rates());flow.addItems(flows());
        form->addRow("Baud rate   /   8N1",&baud);form->addRow("Flow control",&flow);
        timeout.setRange(2,120);timeout.setSuffix(" s");form->addRow("Stall timeout",&timeout);
        for(auto *box:{&offset,&overcut}){box->setSingleStep(.05);box->setSuffix(" mm");}
        offset.setRange(0,2);overcut.setRange(0,5);
        pivotChoices(pivot);form->addRow("Corner step",&pivot);
        form->addRow("Software blade offset",&offset);form->addRow("Closed-path overcut",&overcut);
        speed.setRange(1,100);force.setRange(1,100);
        form->addRow(&useSpeed,&speed);form->addRow(&useForce,&force);
        auto *note=new QLabel("Check protocol, scale and axes against the machine manual. DMPL mode 2 uses device speed and force. Test with the tool removed.");
        note->setWordWrap(true);note->setStyleSheet("background:#fff2dc;color:#754010;padding:10px;");
        layout->addWidget(note);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(&useSpeed,&QCheckBox::toggled,&speed,&QSpinBox::setEnabled);
        connect(&useForce,&QCheckBox::toggled,&force,&QSpinBox::setEnabled);
        connect(&name,&QLineEdit::textChanged,[this](const QString &text){
            profiles.setItemText(draft.active,text);
        });
        connect(&scan,&QPushButton::clicked,[this]{ports(port.currentData().toString());});
        connect(&profiles,QOverload<int>::of(&QComboBox::currentIndexChanged),[this](int index){
            if(index<0)return;
            capture();draft.active=index;refresh();
        });
        connect(&copy,&QPushButton::clicked,[this]{
            capture();auto p=portableProfile(draft.current());
            const QString stem=p.name.left(50).trimmed();
            QSet<QString> used;
            for(const auto &existing:draft.list)used.insert(existing.name.trimmed().toCaseFolded());
            QString candidate=stem+" copy";
            for(int n=2;used.contains(candidate.toCaseFolded());++n)
                candidate=stem.left(48)+" copy "+QString::number(n);
            p.name=candidate;
            draft.list<<p;draft.active=draft.list.size()-1;refresh();name.setFocus();name.selectAll();
        });
        connect(&remove,&QPushButton::clicked,[this]{
            if(draft.list.size()<=1)return;
            const QString target=draft.current().name;
            if(!qApp->arguments().contains("--test")&&
               QMessageBox::question(this,"Delete cutter profile",
                   "Delete \""+target+"\" from this draft? Click Cancel on Cutter profiles to discard all changes.",
                   QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            draft.list.removeAt(draft.active);draft.active=0;refresh();
        });
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,[this]{
            capture();QSet<QString> names;
            for(auto p:draft.list){
                if((p.isArc()||artCutTemplate(p.maker,p.model))&&!artCutWidth(p.driver.maxWidth)){
                    QMessageBox::warning(this,"Cutter width",p.name+" needs a measured usable X width greater than zero and at most 1219.2 mm.");return;
                }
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
inline QString openPort(QSerialPort &device,QString port,const Profile &p,bool receive=false){
    if(p.serialPending)return "USB serial is inactive. Confirm baud and flow in Connection wizard before opening a port.";
    if(port.isEmpty()||p.flow<0||p.flow>=flows().size()||!rates().contains(QString::number(p.baud)))
        return "Choose a port, supported baud rate and flow control.";
    if(!p.adapter.isEmpty()&&!matchesAdapter(p,connectedAdapter(port)))
        return "USB adapter mismatch or missing identity. Check the cable and review the binding in Connection wizard.";
    device.setPortName(port);
    const QSerialPort::FlowControl flow[]={QSerialPort::NoFlowControl,QSerialPort::HardwareControl,QSerialPort::SoftwareControl};
    if(!device.setBaudRate(p.baud)||!device.setDataBits(QSerialPort::Data8)||
       !device.setStopBits(QSerialPort::OneStop)||!device.setParity(QSerialPort::NoParity)||
       !device.setFlowControl(flow[p.flow])||!device.open(receive?QIODevice::ReadWrite:QIODevice::WriteOnly))
    {
        QString help;
        switch(device.error()){
        case QSerialPort::DeviceNotFoundError:
        case QSerialPort::ResourceError:
            help="Reconnect the adapter, check Device Manager and refresh ports.";break;
        case QSerialPort::PermissionError:
        case QSerialPort::OpenError:
            help="Close other programs using this port and check your access permissions.";break;
        case QSerialPort::UnsupportedOperationError:
            help="Check baud rate and flow control against the adapter documentation.";break;
        default:
            help="Check the USB serial driver, cable and 8N1 settings.";break;
        }
        return "Cannot open "+port+": "+device.errorString()+"\n"+help;
    }
    // Windows can reassign a port between enumeration and open. Check again
    // while holding the handle, before the caller can send any commands.
    if(!p.adapter.isEmpty()&&!matchesAdapter(p,connectedAdapter(port))){
        device.close();
        return "USB identity changed during open. Check the adapter and reconnect.";
    }
    if(device.baudRate()!=p.baud||device.dataBits()!=QSerialPort::Data8||
       device.stopBits()!=QSerialPort::OneStop||device.parity()!=QSerialPort::NoParity||
       device.flowControl()!=flow[p.flow]){
        device.close();
        return "Serial settings mismatch. Check the adapter driver.";
    }
    return {};
}
// Shared by the offline driver check and fixed-block serial transmission.
inline int writeSize(const QByteArray &data,int start,int block,int delayMs,bool dmpl){
    int size=qMin(block,data.size()-start);
    if(delayMs){
        int end=data.indexOf(dmpl?' ':';',start);
        if(end>=0)size=qMin(size,end+1-start);
    }
    return size;
}
// Queue at most one block at a time. Never resend a partially written block
// after cancellation, an I/O error, or a stall.
inline QString transfer(QSerialPort &device,const QByteArray &bytes,int seconds,QWidget *parent,int block=256,int delayMs=0,bool dmpl=false,QString context={},const RunInfo *run=nullptr,bool full=false,qint64 *sent=nullptr,
                        bool buffered=false,TransferReport *report=nullptr,BufferPolicy policy={}){
    if(sent)*sent=0;
    TransferReport stats;stats.policy=policy;
    if(report)*report=stats;
    if(buffered){
        if(!policy.valid()||(policy.batch&&delayMs))return "Check buffer settings. Batching requires zero command delay.";
        if(dmpl||!device.isReadable()||!bytes.endsWith(';'))return "Buffer checks require bidirectional HP-GL.";
        for(int start=0;start<bytes.size();){
            int end=bytes.indexOf(';',start)+1;
            if(end-start>block)return "Increase the block limit to fit the longest HP-GL command.";
            start=end;
        }
    }
    if(delayMs<0||delayMs>1000||block<16||block>1024||bytes.isEmpty())return "Invalid transfer size.";
    QString language=dmpl?"DMPL 2":"HP-GL";
    TransferPanel progress(parent,device.portName(),language,bytes.size(),context,run);
    auto &pause=progress.pause;auto &stop=progress.stop;
    bool paused=false;
    QElapsedTimer elapsed;elapsed.start();
    qint64 heldAt=0,heldTime=0;
    QEventLoop loop;
    QTimer stall,pacing,response;
    response.setSingleShot(true);
    int probeRemaining=0;
    BufferWindow window(policy);
    QElapsedTimer queryClock;
    bool asking=false,discardReply=false,lowSpace=false;
    Reply reply;
    pacing.setSingleShot(true);pacing.setTimerType(Qt::PreciseTimer);
    stall.setSingleShot(true);stall.setInterval(seconds*1000);
    QString failure;
    qint64 queued=0,written=0;
    QTimer heartbeat;
    auto update=[&]{
        progress.report(written,(paused?heldAt:elapsed.elapsed())-heldTime,paused);
        if(buffered)progress.showBuffer(stats,paused?"Paused":written==bytes.size()?"Sent":asking?"Checking":
            lowSpace?QString("Waiting %1 ms").arg(window.backoff):policy.batch?"Batch":"Single block");
    };
    QObject::connect(&heartbeat,&QTimer::timeout,&loop,update);
    bool done=false;
    auto finish=[&](QString message){
        if(done)return;
        done=true;failure=message;loop.quit();
    };
    auto pump=[&]{
        if(done||queued!=written)return;
        if(written==bytes.size()){finish({});return;}
        if(paused||pacing.isActive()||asking||probeRemaining)return;
        if(!stall.isActive())stall.start();
        if(buffered&&window.needsQuery()){
            window.clear();
            if(device.bytesAvailable()){finish("Unexpected input before buffer query.");return;}
            auto query=queryBytes(Inquiry::Buffer);
            asking=true;reply=Reply();probeRemaining=query.size();
            discardReply=false;queryClock.start();response.start(policy.replyMs);
            ++stats.queries;
            if(device.write(query)!=query.size())finish("Buffer query write failed.");
            return;
        }
        int size=writeSize(bytes,int(queued),block,delayMs,dmpl);
        if(buffered){
            bool extra=window.used>0;
            size=window.take(bytes,int(queued),size);
            if(!size){
                window.clear();
                // A partly spent grant never implies the cutter itself is full.
                if(extra){pacing.start(0);return;}
                lowSpace=true;++stats.waits;
                pacing.start(window.waitMs());return;
            }
            lowSpace=false;
        }
        auto n=device.write(bytes.constData()+queued,size);
        if(buffered&&n!=size){finish("Incomplete serial write. Check cutter buffer.");return;}
        if(n>0){stats.addBlock(int(n));if(buffered&&window.used>1)++stats.batched;}
        if(n<=0)finish("Serial write failed: "+device.errorString());
        else queued+=n;
    };
    if(buffered){
        QObject::connect(&response,&QTimer::timeout,&loop,[&]{finish(QString("No buffer reply within %1 ms. Check ESC . B support, baud and return wiring.").arg(policy.replyMs));});
        QObject::connect(&device,&QSerialPort::readyRead,&loop,[&]{
            if(done)return;
            auto input=device.readAll();
            if(!asking){
                if(input.replace("\r","").replace("\n","").size())finish("Unexpected input between buffer queries.");
                return;
            }
            for(char c:input)if(c!='\r'&&c!='\n'&&(c<'0'||c>'9')){
                finish("Invalid buffer reply. Check ESC . B support.");return;
            }
            reply.append(input,Inquiry::Buffer);
            if(!reply.error.isEmpty()){finish(reply.error);return;}
            if(!reply.complete)return;
            response.stop();asking=false;
            stats.sample(reply.number,queryClock.elapsed());
            if(!paused&&!discardReply)window.grant(reply.number);
            QTimer::singleShot(0,&loop,pump);
        });
    }
    QObject::connect(&pacing,&QTimer::timeout,&loop,pump);
    QObject::connect(&pause,&QPushButton::clicked,&loop,[&]{
        paused=!paused;
        if(paused)heldAt=elapsed.elapsed();else heldTime+=elapsed.elapsed()-heldAt;
        progress.phase.setText((paused?"PAUSED    /    ":"SENDING    /    ")+device.portName()+"    /    "+language);
        update();
        pause.setText(paused?"Resume sending":"Pause sending");
        if(paused){stall.stop();window.clear();discardReply=true;lowSpace=false;}
        else{if(!pacing.isActive())stall.start();QTimer::singleShot(0,&loop,pump);}
    });
    QObject::connect(&stop,&QPushButton::clicked,&progress,&QDialog::reject);
    QObject::connect(&progress,&QDialog::rejected,&loop,[&]{finish("Transfer cancelled.");});
    QObject::connect(&stall,&QTimer::timeout,&loop,[&]{
        QString reason=asking?"Awaiting ESC . B reply. Check the return cable and query support.":
            lowSpace?"Insufficient free space for the next command and reserve. Check online state and media.":
            "Serial write pending. Check handshake, cable and controller.";
        finish(QString("Transfer stalled after %1 s without payload progress at %2/%3 B. ").arg(seconds).arg(written).arg(bytes.size())+reason);
    });
    QObject::connect(&device,&QSerialPort::errorOccurred,&loop,[&](QSerialPort::SerialPortError e){
        if(e!=QSerialPort::NoError)finish("Serial error: "+device.errorString());
    });
    QObject::connect(&device,&QSerialPort::bytesWritten,&loop,[&](qint64 n){
        if(done||n<=0)return;
        // Query writes do not count as cut data or reset the no-progress timeout.
        if(probeRemaining){
            const qint64 take=qMin<qint64>(probeRemaining,n);
            probeRemaining-=int(take);
            n-=take;
            if(!probeRemaining)QTimer::singleShot(0,&loop,pump);
            if(n<=0)return;
        }
        written+=n;if(!paused)stall.start();
        if(written==bytes.size())update();
        if(delayMs&&written==queued&&written<bytes.size()&&bytes.at(int(written)-1)==(dmpl?' ':';')){
            stall.stop();pacing.start(delayMs);
        }else QTimer::singleShot(0,&loop,pump);
    });
    if(buffered)update();
    if(full)progress.showFullScreen();else progress.show();
    if(full)progress.expand.setText("Window   F11");
    heartbeat.start(200);stall.start();
    if(buffered)pacing.start(100);
    else QTimer::singleShot(0,&loop,pump);
    loop.exec();
    stats.activeMs=(paused?heldAt:elapsed.elapsed())-heldTime;
    if(report)*report=stats;
    if(!failure.isEmpty())device.clear(QSerialPort::Output);
    if(sent)*sent=written;
    recordTransfer(device.portName(),language,bytes,written,failure);
    return failure;
}
} // namespace cutter
