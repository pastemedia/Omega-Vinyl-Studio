#pragma once
#include <QJSEngine>
#include "plotter.h"
#include "spool.h"

namespace cutter {
// A dry check exercises the same pattern generator, device grid and wire encoder
// as the preview. No serial connection is opened, even for an existing profile.
struct CommandCheck:QWidget {
    QTableWidget tests;
    QLabel heading,status;
    QPlainTextEdit sample;
    QVector<QByteArray> payloads;
    bool passed=false;
    CommandCheck(){
        auto *layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);
        heading.setTextFormat(Qt::PlainText);heading.setWordWrap(true);
        heading.setStyleSheet("background:#18364d;color:white;font-weight:bold;padding:10px;");
        layout->addWidget(&heading);
        tests.setColumnCount(4);tests.setHorizontalHeaderLabels({"Pattern","Result","Wire bytes","Path size (mm)"});
        tests.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        tests.horizontalHeader()->setSectionResizeMode(2,QHeaderView::ResizeToContents);
        tests.verticalHeader()->setMinimumSectionSize(24);
        tests.verticalHeader()->setDefaultSectionSize(26);
        tests.verticalHeader()->hide();tests.setEditTriggers(QAbstractItemView::NoEditTriggers);
        tests.setAlternatingRowColors(true);tests.setSelectionBehavior(QAbstractItemView::SelectRows);
        tests.setSelectionMode(QAbstractItemView::SingleSelection);tests.setMinimumHeight(230);
        layout->addWidget(&tests,1);
        sample.setReadOnly(true);sample.setLineWrapMode(QPlainTextEdit::NoWrap);sample.setMaximumHeight(90);
        sample.setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        sample.setStyleSheet("background:#142b40;color:#bcf3e8;padding:6px;");
        layout->addWidget(&sample);status.setWordWrap(true);layout->addWidget(&status);
        connect(&tests,&QTableWidget::currentCellChanged,this,[this](int row){
            sample.setPlainText(QString::fromLatin1(payloads.value(row)));
        });
    }
    void run(QJSEngine &js,const Profile &p){
        const QStringList patterns{"Square + triangle","Circle + diamond","Stepped corners","Axis steps","Diagonal cross","Lettering 8 mm","Lettering 5 mm"};
        heading.setText(QString("%1    /    %2    /    %3\n%4 baud    /    8N1    /    %5 flow    /    %6 B blocks    /    %7 ms delay")
            .arg(p.name,p.language(),p.driver.description()).arg(p.baud).arg(flows().value(p.flow)).arg(p.driver.block).arg(p.delayMs));
        tests.setRowCount(0);payloads.clear();sample.clear();
        tests.setRowCount(patterns.size());int successes=0,firstFailed=-1;
        for(int i=0;i<patterns.size();++i){
            QString travel;QByteArray wire;
            try{
                if(!p.valid())throw QString("Invalid profile settings.");
                auto result=js.globalObject().property("testPattern").call({100,100,js.toScriptValue(p.options()),i});
                if(result.isError())throw result.toString();
                auto data=p.driver.encode(cutting::Plan(result,100).output(1),100,100);
                if(data.isEmpty())throw QString("Check usable X width, step size and scale.");
                auto rect=spool::Job{"Offline",data,p,100,100,1}.inspect().boundingRect();
                wire=p.wire(data);
                if(wire.isEmpty())throw QString("Unsupported command sequence for this protocol.");
                travel=QString("%1 × %2").arg(rect.width(),0,'f',3).arg(rect.height(),0,'f',3);
                payloads<<wire;++successes;
            }catch(const QString &message){
                if(firstFailed<0)firstFailed=i;
                payloads<<message.toLatin1();travel="Check settings";
            }
            QStringList values{patterns[i],wire.isEmpty()?"Blocked":"Encoded",QString::number(wire.size()),travel};
            for(int col=0;col<values.size();++col){
                auto *item=new QTableWidgetItem(values[col]);tests.setItem(i,col,item);
                if(col==1)item->setForeground(QColor(wire.isEmpty()?"#a53a23":"#087870"));
            }
        }
        passed=successes==patterns.size();
        tests.setCurrentCell(passed?0:firstFailed,0);
        status.setStyleSheet(QString("background:%1;color:white;padding:9px;font-weight:bold;").arg(passed?"#07655e":"#913813"));
        status.setText(QString("%1 / %2 encoded offline    •    100 × 100 mm test sheet    •    No commands sent\n%3")
            .arg(successes).arg(patterns.size()).arg(passed?"Confirm physical scale and direction with a pen before cutting.":"Select a blocked row to inspect the error."));
    }
};

struct GuidedSetup:QWizard {
    QComboBox maker,model,language,units,baud,flow;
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
    GuidedSetup(QJSEngine &engine,const Profiles &fleet,QWidget *owner):QWizard(owner),js(engine){
        for(const auto &p:fleet.list)names.insert(p.name.trimmed().toCaseFolded());
        setWindowTitle("Guided cutter setup");setWizardStyle(QWizard::ModernStyle);resize(865,700);
        auto *setup=new QWizardPage;setup->setTitle("01    Match the controller");
        setup->setSubTitle("For Chinese vinyl cutters and other serial plotters. Read the controller panel or manual. Model names alone do not establish compatibility.");
        auto *form=new QFormLayout(setup);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto catalog=machineCatalog();
        for(auto *box:{&maker,&model}){box->setEditable(true);box->lineEdit()->setMaxLength(60);}
        maker.addItems(catalog.keys());maker.setCurrentText("Generic");name.setMaxLength(60);
        language.addItems({"Select command language","HP-GL","DMPL mode 2 (experimental)","GP-GL or other"});
        units.addItem("Select step size",0);
        for(int n=10;n<=1000;n+=10)units.addItem(QString("%1 units/mm    /    %2 mm per step").arg(n).arg(1./n,0,'g',5),n);
        widthField(width);baud.addItems(rates());flow.addItems(flows());
        form->addRow("Manufacturer",&maker);form->addRow("Model",&model);form->addRow("New profile",&name);
        advice.setWordWrap(true);advice.setStyleSheet("background:#e3eef6;color:#18364d;padding:9px;");form->addRow(&advice);
        form->addRow("Command mode",&language);form->addRow("Resolution",&units);
        form->addRow("Usable X width",&width);form->addRow("Baud rate    /    8N1",&baud);form->addRow("Flow control",&flow);
        form->addRow(&slow);
        error.setWordWrap(true);error.setStyleSheet("color:#a13c21;font-weight:bold;");form->addRow(&error);
        auto reset=[this]{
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
        addPage(setup);
        auto *proof=new QWizardPage;proof->setTitle("02    Review the command tests");
        proof->setSubTitle("Select any pattern to review the encoded output. Saving activates a new profile and clears the material override. Speed, pressure and tool tap start off.");
        auto *body=new QVBoxLayout(proof);body->addWidget(&check,1);body->addWidget(&confirm);body->addWidget(&configure);
        configure.setChecked(true);addPage(proof);setButtonText(FinishButton,"Save and activate");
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
        draft.baud=baud.currentText().toInt();draft.flow=flow.currentIndex();
        if(slow.isChecked()){draft.driver.block=32;draft.delayMs=20;}
        if(language.currentIndex()!=1&&language.currentIndex()!=2)error.setText("Select a supported command mode. GP-GL is unsupported.");
        else if(!draft.valid()||draft.maker.isEmpty()||draft.model.isEmpty())error.setText("Enter the maker, model, name, resolution, baud rate and flow control.");
        else if(names.contains(draft.name.toCaseFolded()))error.setText("Choose a unique profile name.");
        else if(names.size()>=100)error.setText("The library already has 100 profiles.");
        else return true;
        return false;
    }
};
}
