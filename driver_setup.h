#pragma once
#include <QJSEngine>
#include "plotter.h"
#include "spool.h"

namespace cutter {
inline QStringList driverPatterns(){
    return {"Square + triangle","Circle + diamond","Stepped corners","Axis steps","Diagonal cross",
            "Lettering 8 mm","Lettering 5 mm","Lettering 3 mm","Star + opening","Figure 8 (3 mm)"};
}
// A dry check exercises the same pattern generator, device grid and wire encoder
// as the preview. No serial connection is opened, even for an existing profile.
struct CommandCheck:QWidget {
    QTableWidget tests;
    QLabel heading,status;
    QPlainTextEdit sample;
    QVector<QByteArray> payloads,routes;
    QComboBox stream;
    QLabel transfer;
    Profile settings;
    QVector<bool> encoded;
    void showSample(){
        int row=tests.currentRow();
        auto bytes=(stream.currentIndex()?routes:payloads).value(row);
        sample.setPlainText(QString::fromLatin1(bytes));
        transfer.clear();
        if(!encoded.value(row))return;
        int writes=0,peak=0,pauses=0;
        for(int i=0;i<bytes.size();){
            int n=writeSize(bytes,i,settings.driver.block,settings.delayMs,settings.dmpl);
            if(n<=0)return;
            ++writes;peak=qMax(peak,n);i+=n;
            if(settings.delayMs&&i<bytes.size()&&bytes[i-1]==(settings.dmpl?' ':';'))++pauses;
        }
        if(settings.serialPending){transfer.setText(QString("%1 bytes    /    USB serial inactive").arg(bytes.size()));return;}
        transfer.setText(QString("%1 writes   /   Largest %2 B   /   8N1 wire time %3 ms   /   Pacing %4 ms")
            .arg(writes).arg(peak).arg(qCeil(bytes.size()*10000./settings.baud)).arg(pauses*settings.delayMs));
    }
    bool passed=false;
    CommandCheck(){
        auto *layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);layout->setSpacing(4);
        heading.setTextFormat(Qt::PlainText);heading.setWordWrap(true);
        heading.setStyleSheet("background:#18364d;color:white;font-weight:bold;padding:6px;");
        layout->addWidget(&heading);
        tests.setColumnCount(5);tests.setHorizontalHeaderLabels({"Pattern","Result","Cut bytes","Travel bytes","Path size (mm)"});
        tests.setStyleSheet("QHeaderView::section{background:#214864;color:white;padding:5px;border:none;}QTableWidget::item:selected{background:#087870;color:white;}");
        tests.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        tests.horizontalHeader()->setSectionResizeMode(2,QHeaderView::ResizeToContents);
        tests.verticalHeader()->setMinimumSectionSize(22);
        tests.verticalHeader()->setDefaultSectionSize(23);
        tests.verticalHeader()->hide();tests.setEditTriggers(QAbstractItemView::NoEditTriggers);
        tests.setAlternatingRowColors(true);tests.setSelectionBehavior(QAbstractItemView::SelectRows);
        tests.setSelectionMode(QAbstractItemView::SingleSelection);tests.setMinimumHeight(210);
        layout->addWidget(&tests,1);
        stream.addItems({"Cut commands","Tool-up route and return to zero"});
        layout->addWidget(&stream);
        connect(&stream,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{showSample();});
        sample.setReadOnly(true);sample.setLineWrapMode(QPlainTextEdit::NoWrap);
        sample.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);sample.setMaximumHeight(58);
        sample.setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        sample.setStyleSheet("background:#142b40;color:#bcf3e8;padding:6px;");
        transfer.setToolTip("Fixed blocks. Wire time assumes 10 bits per byte. Delays can overlap transmission. Excludes flow-control stalls and cutter motion.");
        layout->addWidget(&sample);layout->addWidget(&transfer);status.setWordWrap(true);layout->addWidget(&status);
        connect(&tests,&QTableWidget::currentCellChanged,this,[this]{
            showSample();
        });
    }
    void run(QJSEngine &js,const Profile &p,double width=100,double height=100){
        const auto patterns=driverPatterns();
        if(p.serialPending)heading.setText(p.name+"    /    "+p.language()+"    /    "+p.driver.description()+"\nUSB serial inactive    /    Offline command test");
        else heading.setText(QString("%1    /    %2    /    %3\n%4 baud    /    8N1    /    %5 flow    /    %6 B blocks    /    %7 ms delay    /    %8 s timeout")
            .arg(p.name,p.language(),p.driver.description()).arg(p.baud).arg(flows().value(p.flow)).arg(p.driver.block).arg(p.delayMs).arg(p.timeout));
        settings=p;encoded.clear();transfer.clear();tests.setRowCount(0);payloads.clear();routes.clear();sample.clear();stream.setCurrentIndex(0);
        tests.setRowCount(patterns.size());int successes=0,firstFailed=-1;
        for(int i=0;i<patterns.size();++i){
            QString travel;QByteArray wire,route;
            try{
                if(!p.valid())throw QString("Invalid profile settings.");
                auto result=js.globalObject().property("testPattern").call({width,height,js.toScriptValue(p.options()),i});
                if(result.isError())throw result.toString();
                cutting::Plan plan(result,height);
                auto data=p.driver.encode(plan.output(1),width,height);
                if(data.isEmpty())throw QString("Check usable X width, step size and scale.");
                auto rect=spool::Job{"Offline",data,p,width,height,1}.inspect().boundingRect();
                wire=p.wire(data);
                if(wire.isEmpty())throw QString("Unsupported command sequence for this protocol.");
                cutting::TravelCheck up(plan,height,1);
                auto moves=p.driver.encode(up.route,width,height);
                route=p.wire(moves);
                if(!up.valid()||!moves.startsWith("IN;PA;PU;")||!moves.endsWith("PU0,0;PU;")||
                   moves.contains("PD")||moves.contains("VS")||moves.contains("FS")||route.isEmpty()||
                   (p.dmpl&&(route.contains(" D")||!route.endsWith("U0,0 "))))
                    throw QString("Tool-up route failed. Check mapping and protocol.");
                travel=QString("%1 × %2").arg(rect.width(),0,'f',3).arg(rect.height(),0,'f',3);
                payloads<<wire;routes<<route;++successes;
            }catch(const QString &message){
                if(firstFailed<0)firstFailed=i;
                wire.clear();route.clear();payloads<<message.toLatin1();routes<<message.toLatin1();travel="Check settings";
            }
            encoded<<!wire.isEmpty();
            QStringList values{patterns[i],wire.isEmpty()?"Blocked":"Encoded",QString::number(wire.size()),QString::number(route.size()),travel};
            for(int col=0;col<values.size();++col){
                auto *item=new QTableWidgetItem(values[col]);tests.setItem(i,col,item);
                if(col==1)item->setForeground(QColor(wire.isEmpty()?"#a53a23":"#087870"));
            }
        }
        passed=successes==patterns.size();
        tests.setCurrentCell(passed?0:firstFailed,0);
        showSample();
        status.setStyleSheet(QString("background:%1;color:white;padding:9px;font-weight:bold;").arg(passed?"#07655e":"#913813"));
        status.setText(QString("%1 / %2 encoded offline    •    %3 × %4 mm test sheet    •    Encoding only\n%5")
            .arg(successes).arg(patterns.size()).arg(width).arg(height).arg(passed?"Confirm physical scale and direction with a pen before cutting.":"Select a blocked row to inspect the error."));
    }
};

struct GuidedSetup:QWizard {
    QComboBox maker,model,language,units,baud,flow,source;
    bool standalone=false;
    QCheckBox serial{"Configure a verified USB serial (8N1) connection"};
    QCheckBox swap{"Swap X/Y"},reverseX{"Reverse X"},reverseY{"Reverse Y"};
    QSpinBox block,delay,timeout;
    QLineEdit name;
    QDoubleSpinBox width;
    QCheckBox slow{"Small serial buffer    /    32-byte writes with 20 ms pacing"};
    QCheckBox confirm{"I verified the language, units and serial settings against this cutter"};
    QCheckBox configure{"Open Connection wizard after saving"};
    QLabel advice,error;
    CommandCheck check;
    Profile draft;
    QSet<QString> names;
    QJSEngine &js;
    GuidedSetup(QJSEngine &engine,const Profiles &fleet,QWidget *owner,QString presetMaker={}):QWizard(owner),js(engine){
        for(const auto &p:fleet.list)names.insert(p.name.trimmed().toCaseFolded());
        setWindowTitle("Guided cutter setup");setWizardStyle(QWizard::ModernStyle);resize(865,700);
        auto *setup=new QWizardPage;setup->setTitle("01    Match the controller");
        setup->setSubTitle("Check the panel or manual for the active protocol and serial settings. Model names alone do not establish compatibility.");
        standalone=presetMaker=="ARC Sign";
        auto *form=new QFormLayout(setup);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto catalog=machineCatalog();
        source.addItem("Manual setup");
        for(auto &p:fleet.list){
            source.addItem(p.name);
            if(!p.maker.isEmpty()&&!p.model.isEmpty()&&!catalog[p.maker].contains(p.model))catalog[p.maker]<<p.model;
        }
        source.setToolTip("Copy command mode, axes, width and communication settings only. Verify each against the new controller.");
        if(!standalone)form->addRow("Start from",&source);
        for(auto *box:{&maker,&model}){box->setEditable(true);box->lineEdit()->setMaxLength(60);}
        maker.addItems(catalog.keys());maker.setCurrentText("Generic");name.setMaxLength(60);
        language.addItems({"Select command language","HP-GL","DMPL mode 2 (experimental)","GP-GL or other"});
        units.addItem("Select step size",0);
        for(int n=10;n<=1000;n+=10)units.addItem(QString("%1 units/mm    /    %2 mm per step").arg(n).arg(1./n,0,'g',5),n);
        widthField(width);baud.addItems(rates());flow.addItems(flows());
        if(!standalone){form->addRow("Manufacturer",&maker);form->addRow("Model",&model);}
        form->addRow("New profile",&name);
        advice.setWordWrap(true);advice.setStyleSheet("background:#e3eef6;color:#18364d;padding:9px;");form->addRow(&advice);
        form->addRow("Command mode",&language);form->addRow("Resolution",&units);
        form->addRow("Usable X width",&width);
        if(standalone)form->addRow(&serial);
        else serial.hide();
        form->addRow("Baud rate    /    8N1",&baud);form->addRow("Flow control",&flow);
        auto *axes=new QHBoxLayout;
        for(auto *box:{&swap,&reverseX,&reverseY})axes->addWidget(box);
        form->addRow("Sheet axes",axes);
        block.setRange(16,1024);block.setSuffix(" B");
        delay.setRange(0,1000);delay.setSuffix(" ms");
        timeout.setRange(2,120);timeout.setSuffix(" s");
        auto *serialTiming=new QWidget;
        auto *timing=new QHBoxLayout(serialTiming);timing->setContentsMargins(0,0,0,0);
        timing->addWidget(&block);timing->addWidget(new QLabel("Delay"));timing->addWidget(&delay);
        form->addRow("Write block",serialTiming);
        form->addRow("Transfer timeout",&timeout);
        form->addRow(&slow);
        connect(&slow,&QCheckBox::toggled,this,[this](bool on){block.setEnabled(!on);delay.setEnabled(!on);});
        error.setWordWrap(true);error.setStyleSheet("color:#a13c21;font-weight:bold;");form->addRow(&error);
        auto reset=[this]{
            QSignalBlocker guard(source);source.setCurrentIndex(0);
            block.setValue(256);delay.setValue(0);timeout.setValue(10);
            for(auto *box:{&swap,&reverseX,&reverseY})box->setChecked(false);
            name.setText((maker.currentText()+" "+model.currentText()).trimmed());
            language.setCurrentIndex(0);units.setCurrentIndex(0);width.setValue(0);
            baud.setCurrentIndex(-1);flow.setCurrentIndex(-1);slow.setChecked(false);error.clear();
        };
        auto change=[this,catalog,reset]{
            QSignalBlocker guard(model);model.clear();model.addItems(catalog.value(maker.currentText()));
            advice.setText(machineGuide(maker.currentText()));reset();
        };
        connect(&maker,&QComboBox::currentTextChanged,this,change);
        connect(&model,&QComboBox::currentTextChanged,this,reset);change();
        connect(&source,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this,fleet,reset](int index){
            if(index<=0){reset();return;}
            const auto p=fleet.list.at(index-1);
            maker.setCurrentText(p.maker.isEmpty()?QString("Generic"):p.maker);
            model.setCurrentText(p.model.isEmpty()?QString("Other serial plotter"):p.model);
            reset();
            QSignalBlocker guard(source);source.setCurrentIndex(index);
            name.setText(p.name.left(53)+" copy");
            language.setCurrentIndex(p.dmpl?2:1);units.setCurrentIndex(units.findData(p.driver.resolution));
            width.setValue(p.driver.maxWidth);baud.setCurrentText(QString::number(p.baud));flow.setCurrentIndex(p.flow);
            swap.setChecked(p.driver.swapAxes);reverseX.setChecked(p.driver.reverseX);reverseY.setChecked(p.driver.reverseY);
            block.setValue(p.driver.block);delay.setValue(p.delayMs);timeout.setValue(p.timeout);
        });
        if(artCutModels().contains(presetMaker)){
            maker.setCurrentText(presetMaker);
            model.setCurrentText(artCutModels().value(presetMaker));
            name.setText(maker.currentText()+" "+model.currentText()+" - ArtCut");
            source.setItemText(0,"Manual entry from ArtCut");
            source.setEnabled(false);maker.setEnabled(false);model.setEnabled(false);
            setWindowTitle("ArtCut settings   /   "+maker.currentText()+" "+model.currentText());
            setup->setTitle("01    "+maker.currentText()+" "+model.currentText()+"    /    USB serial");
            setup->setSubTitle("Match ArtCut Cut/Plot and the cutter panel. Use only a confirmed 8N1 COM interface. If your device uses a printer queue or proprietary USB, cancel serial setup.");
            confirm.setText("I verified ArtCut settings, axes and usable width on this machine");
            configure.setText("Open Connection wizard to detect USB and check the COM port");
        }
        addPage(setup);
        auto *proof=new QWizardPage;proof->setTitle("02    Review the command tests");
        proof->setSubTitle("Select any pattern to review the encoded output. Saving activates a new profile and clears the material override. Speed, pressure and tool tap start off.");
        auto *body=new QVBoxLayout(proof);body->addWidget(&check,1);body->addWidget(&confirm);body->addWidget(&configure);
        configure.setChecked(true);
        if(standalone){
            maker.setCurrentText("ARC Sign");model.setCurrentText("X1200TF");
            setWindowTitle("ARC Sign X1200TF   /   Standalone setup");
            setup->setTitle("01    X1200TF    /    Controller settings");
            setup->setSubTitle("Use the controller manual to verify command mode and resolution. LAN and UDisk work without serial setup. No third-party software is required.");
            source.setItemText(0,"Standalone setup");source.setToolTip({});
            for(auto *box:{&source,&maker,&model})box->setEnabled(false);
            confirm.setText("I verified the command language, resolution, usable width and axis directions");
            auto serialMode=[this,form,serialTiming](bool enabled){
                error.clear();
                for(QWidget *field:{static_cast<QWidget*>(&baud),static_cast<QWidget*>(&flow),serialTiming}){
                    field->setVisible(enabled);
                    if(auto *lbl=form->labelForField(field))lbl->setVisible(enabled);
                }
                slow.setVisible(enabled);
                baud.setEnabled(enabled);flow.setEnabled(enabled);slow.setEnabled(enabled);
                if(!enabled)slow.setChecked(false);
                block.setEnabled(enabled&&!slow.isChecked());delay.setEnabled(enabled&&!slow.isChecked());
                configure.setEnabled(enabled);configure.setChecked(enabled);
            };
            connect(&serial,&QCheckBox::toggled,this,serialMode);serialMode(false);
            resize(800,630);
        }
        addPage(proof);setButtonText(FinishButton,"Save and activate");
        auto gate=[this]{button(FinishButton)->setEnabled(check.passed&&confirm.isChecked());};
        connect(&confirm,&QCheckBox::toggled,this,gate);
        connect(this,&QWizard::currentIdChanged,this,[this,gate](int id){
            if(id==1){confirm.setChecked(false);check.run(js,draft);gate();}
        });
    }
    bool validateCurrentPage() override{
        if(currentId()==1)return check.passed&&confirm.isChecked();
        draft=Profile();draft.maker=maker.currentText().trimmed();draft.model=model.currentText().trimmed();
        draft.name=name.text().trimmed();draft.dmpl=language.currentIndex()==2;
        draft.driver.resolution=units.currentData().toInt();draft.driver.maxWidth=width.value();
        draft.serialPending=standalone&&!serial.isChecked();
        if(!draft.serialPending){draft.baud=baud.currentText().toInt();draft.flow=flow.currentIndex();}
        draft.driver.swapAxes=swap.isChecked();draft.driver.reverseX=reverseX.isChecked();draft.driver.reverseY=reverseY.isChecked();
        draft.driver.block=block.value();draft.delayMs=delay.value();draft.timeout=timeout.value();
        if(slow.isChecked()){draft.driver.block=32;draft.delayMs=20;}
        if(language.currentIndex()!=1&&language.currentIndex()!=2)error.setText("Select a supported command mode. GP-GL is unsupported.");
        else if((draft.isArc()||artCutTemplate(draft.maker,draft.model))&&!artCutWidth(draft.driver.maxWidth))
            error.setText("Enter the measured usable X width above zero and at most 1219.2 mm.");
        else if(standalone&&serial.isChecked()&&(baud.currentIndex()<0||flow.currentIndex()<0))
            error.setText("Choose the verified baud rate and flow control, or disable USB serial.");
        else if(standalone&&!draft.driver.resolution)error.setText("Select the verified resolution in units/mm.");
        else if(!draft.valid()||draft.maker.isEmpty()||draft.model.isEmpty())error.setText("Enter the maker, model, name, resolution, baud rate and flow control.");
        else if(names.contains(draft.name.toCaseFolded()))error.setText("Choose a unique profile name.");
        else if(names.size()>=100)error.setText("The library already has 100 profiles.");
        else return true;
        return false;
    }
};
}
