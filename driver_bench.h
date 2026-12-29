#pragma once
#include "driver_setup.h"
#include "connection_wizard.h"

namespace cutter {
// A trial never changes the active profile or adopts hardware permissions.
struct DriverBench:QDialog {
    Profile draft;
    CommandCheck checks;
    QCheckBox swap{"Swap X and Y"},reverseX{"Reverse sheet X"},reverseY{"Reverse sheet Y"};
    QSpinBox block,delay,timeout;
    QLabel reference,ports;
    QPushButton apply{"Use in draft"},probe{"Test connection..."};
    static QString inventorySummary(const SerialInventory &found){
        if(found.isEmpty())return "No serial ports detected. Check the cable and USB serial driver, then refresh in Test connection.";
        QSet<QString> ids,duplicate;
        for(auto &port:found){
            if(port.identity.isEmpty())continue;
            if(ids.contains(port.identity))duplicate.insert(port.identity);
            ids.insert(port.identity);
        }
        auto text=QString("%1 ports detected    /    %2 unique USB IDs").arg(found.size()).arg(ids.size()-duplicate.size());
        return text+(duplicate.isEmpty()?"\nVerify the connected cutter before testing.":"\nDuplicate USB identity. Check the adapter before testing.");
    }
    DriverBench(Profile profile,QJSEngine &js,QWidget *owner):QDialog(owner),draft(portableProfile(profile)){
        setWindowTitle("Driver compatibility test");resize(1100,655);
        auto *grid=new QGridLayout(this);
        auto *left=new QVBoxLayout;grid->addLayout(left,0,0);grid->addWidget(&checks,0,1);grid->setColumnStretch(1,1);
        checks.tests.verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        auto heading=[&](QString title){
            auto *label=new QLabel(title);
            label->setStyleSheet("background:#18364d;color:white;font-weight:bold;padding:9px;");
            left->addWidget(label);
        };
        heading("01    /    DEVICE AXES");
        swap.setChecked(draft.driver.swapAxes);reverseX.setChecked(draft.driver.reverseX);reverseY.setChecked(draft.driver.reverseY);
        for(auto *box:{&swap,&reverseX,&reverseY})left->addWidget(box);
        for(auto *label:{&reference,&ports}){
            label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setFixedWidth(290);
            label->setStyleSheet("background:#e4eef4;color:#19334c;padding:9px;");
        }
        left->addWidget(&reference);
        heading("02    /    SERIAL PACING");
        auto *form=new QFormLayout;left->addLayout(form);
        block.setRange(16,1024);block.setSuffix(" B");block.setValue(draft.driver.block);
        delay.setRange(0,1000);delay.setSuffix(" ms");delay.setValue(draft.delayMs);
        timeout.setRange(2,120);timeout.setSuffix(" s");timeout.setValue(draft.timeout);
        for(auto *box:{&block,&delay,&timeout})box->setKeyboardTracking(false);
        form->addRow("Write limit",&block);form->addRow("Command delay",&delay);form->addRow("Stall timeout",&timeout);
        auto *slow=new QPushButton("Small buffer   /   32 B, 20 ms");left->addWidget(slow);
        heading("03    /    OPTIONAL PORT TEST");
        left->addWidget(&ports);left->addWidget(&probe);left->addStretch();
        auto *footer=new QHBoxLayout;grid->addLayout(footer,1,0,1,2);
        auto *hint=new QLabel("Use in draft copies axes and timing only. Confirm the draft in the library to activate it.");
        hint->setWordWrap(true);footer->addWidget(hint,1);
        auto *cancel=new QPushButton("Cancel");footer->addWidget(cancel);footer->addWidget(&apply);
        apply.setStyleSheet("QPushButton{background:#087870;color:white;font-weight:bold;padding:9px;}QPushButton:disabled{background:#657787;}");
        for(auto *button:{cancel,slow,&probe,&apply})button->setAutoDefault(false);
        auto inventory=inventorySummary(serialInventory());
        auto update=[this,&js,inventory]{
            draft.driver.swapAxes=swap.isChecked();draft.driver.reverseX=reverseX.isChecked();draft.driver.reverseY=reverseY.isChecked();
            draft.driver.block=block.value();draft.delayMs=delay.value();draft.timeout=timeout.value();
            auto target=draft.driver.axes(QPoint(10,5)*draft.driver.resolution);
            reference.setText(QString("Sheet X 10 mm, Y 5 mm\nDevice X %1, Y %2 steps").arg(target.x()).arg(target.y()));
            int row=checks.tests.currentRow(),stream=checks.stream.currentIndex();
            checks.run(js,draft);
            if(checks.passed&&row>=0){checks.tests.setCurrentCell(row,0);checks.stream.setCurrentIndex(stream);}
            apply.setEnabled(checks.passed);probe.setEnabled(checks.passed);
            ports.setText(inventory);
            ports.setToolTip("Detected when the draft test opened. Test connection refreshes the port list.");
        };
        for(auto *box:{&swap,&reverseX,&reverseY})connect(box,&QCheckBox::toggled,this,update);
        for(auto *box:{&block,&delay,&timeout})connect(box,QOverload<int>::of(&QSpinBox::valueChanged),this,update);
        connect(slow,&QPushButton::clicked,this,[this]{block.setValue(32);delay.setValue(20);});
        connect(&probe,&QPushButton::clicked,this,[this]{
            ConnectionWizard wizard(draft,this,{},true);
            if(wizard.exec()==QDialog::Accepted&&wizard.passed){
                QStringList result{wizard.draft.port+" access passed. No port saved."};
                if(!wizard.identityResult.text().isEmpty())result<<"OI   "+wizard.identityResult.text().section('\n',0,0);
                if(!wizard.statusResult.text().isEmpty())result<<"OS   "+wizard.statusResult.text().section('\n',0,0);
                ports.setText(result.join("\n"));
            }else ports.setText("Test cancelled or incomplete. No port saved.");
            ports.setToolTip("Port access cannot confirm physical motion or language compatibility.");
        });
        connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
        connect(&apply,&QPushButton::clicked,this,&QDialog::accept);
        update();
    }
};
}
