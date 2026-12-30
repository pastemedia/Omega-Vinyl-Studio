#pragma once
#include "desktop.h"
#include "driver_setup.h"
#include "serial_inventory.h"

namespace cutter {
inline Profile penTrial(Profile p){
    p.speed=p.force=p.pivotStep=0;
    p.offset=p.overcut=0;
    p.allowTap=false;
    return p;
}

// Only compare profiles that can refer to the same physical serial endpoint.
// Similar names and USB bridge families do not establish identity.
inline QStringList settingConflicts(const Profiles &fleet,int index,const SerialInventory &ports,QStringList *details=nullptr){
    const auto &p=fleet.list[index];
    if(p.serialPending)return {};
    auto detected=matchPort(p,ports).port;
    QStringList conflicts;
    for(int i=0;i<fleet.list.size();++i){
        if(i==index)continue;
        const auto &other=fleet.list[i];
        if(other.serialPending)continue;
        if((p.adapter.isEmpty()||p.adapter!=other.adapter)&&
           (p.port.isEmpty()||p.port!=other.port)&&
           (detected.isEmpty()||detected!=matchPort(other,ports).port))continue;
        QStringList diff,values;
        auto compare=[&](QString label,QString a,QString b){
            if(a==b)return;
            diff<<label;
            values<<"  "+label+"    /    "+a+"    vs    "+b;
        };
        auto timing=[](const Profile &v){
            return QString("%1 B, %2 ms delay, %3 s timeout").arg(v.driver.block).arg(v.delayMs).arg(v.timeout);
        };
        auto axes=[](const Profile &v){
            auto point=v.driver.axes({1,2});
            return QString("(1, 2) → (%1, %2)").arg(point.x()).arg(point.y());
        };
        compare("baud",QString::number(p.baud),QString::number(other.baud));
        compare("flow",flows().value(p.flow),flows().value(other.flow));
        compare("language",p.language(),other.language());
        compare("resolution",QString::number(p.driver.resolution),QString::number(other.driver.resolution));
        compare("axes",axes(p),axes(other));
        compare("timing",timing(p),timing(other));
        if(!diff.isEmpty()){
            conflicts<<other.name+"   /   "+diff.join(", ");
            if(details)*details<<p.name+"    vs    "+other.name<<values;
        }
    }
    return conflicts;
}

struct DriverReview:QDialog {
    CommandCheck checks;
    QLabel banner,connection,conflict,commands,inspection;
    QPushButton wizard{"Connection wizard..."},pen{"Preview with pen..."},cut{"Preview test cut..."},log{"Record inspection..."};
    QPushButton rescan{"Refresh ports"},exportText{"Review report..."};
    QStringList observations,differences;
    QLabel totals;
    QString reportText()const{
        QStringList lines{banner.text(),
                          QString("Environment    /    %1 (%2, %3-bit)    /    Qt %4    /    %5")
                              .arg(QSysInfo::prettyProductName(),QSysInfo::currentCpuArchitecture())
                              .arg(sizeof(void*)*8).arg(qVersion(),QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm")),
                          checks.heading.text(),connection.text(),differences.join("\n"),commands.text(),
                          checks.status.text(),totals.text(),"","TEST PATTERNS    /    OPERATOR INSPECTIONS"};
        for(int i=0;i<checks.tests.rowCount();++i)
            lines<<checks.tests.item(i,0)->text()+"    /    "+checks.tests.item(i,1)->text()+"    /    "+
                   (checks.encoded.value(i)?observations.value(i):QString::fromLatin1(checks.payloads.value(i)));
        lines<<""
             <<"HARDWARE QUALIFICATION CHECKLIST    /    COMPLETE ON TARGET PC"
             <<"[ ] USB / LAN / UDisk transport verified on target computer"
             <<"[ ] Pen dimensions, axis direction, tool lift and origin return verified"
             <<"[ ] Physical cutter stop and F12 host cancel recovery verified"
             <<"[ ] Scrap vinyl blade offset, corner closure, weeding and feed tracking verified"
             <<"Cutter firmware / driver version: ____________________________"
             <<"Operator sign-off & date:         ____________________________";
        return lines.join("\n")+"\n";
    }
    DriverReview(QWidget *owner):QDialog(owner){
        setWindowTitle("Driver setup review");desktop::fitScreen(this,1180,710);
        auto *grid=new QGridLayout(this);grid->setColumnStretch(1,1);grid->setRowStretch(1,1);
        auto *steps=new QVBoxLayout;
        grid->addWidget(&banner,0,0,1,2);grid->addLayout(steps,1,0);grid->addWidget(&checks,1,1);
        banner.setTextFormat(Qt::PlainText);
        banner.setStyleSheet("background:#17374f;color:white;font-weight:bold;padding:10px;");
        auto heading=[&](QString text){
            auto *h=new QLabel(text);h->setStyleSheet("font-weight:bold;color:#144562;padding:4px;");steps->addWidget(h);
        };
        for(auto *label:{&connection,&conflict,&commands,&inspection}){
            label->setWordWrap(true);label->setFixedWidth(335);label->setTextFormat(Qt::PlainText);
            label->setStyleSheet("background:#e3edf4;color:#183850;padding:8px;");
        }
        heading("01    /    CHECK THE SERIAL LINK");
        steps->addWidget(&connection);steps->addWidget(&conflict);
        auto *bar=new QHBoxLayout;bar->addWidget(&rescan);bar->addWidget(&wizard);steps->addLayout(bar);
        heading("02    /    VERIFY MODE AND SCALE");
        steps->addWidget(&commands);steps->addWidget(&pen);
        heading("03    /    TEST ON SCRAP");
        steps->addWidget(&cut);steps->addWidget(&inspection);steps->addWidget(&log);steps->addStretch();
        checks.tests.setColumnCount(6);
        auto *checkLayout=static_cast<QVBoxLayout*>(checks.layout());
        checkLayout->insertWidget(1,&totals);
        checks.tests.setHorizontalHeaderItem(5,new QTableWidgetItem("Inspection"));
        checks.tests.verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        checks.tests.horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
        checks.tests.horizontalHeader()->setSectionResizeMode(3,QHeaderView::ResizeToContents);
        auto *footer=new QHBoxLayout;grid->addLayout(footer,2,0,1,2);
        footer->addWidget(new QLabel("Port presence and local encoding cannot verify physical motion. Inspect the sample before recording a result."));
        footer->addStretch();footer->addWidget(&exportText);
        auto *close=new QPushButton("Close");footer->addWidget(close);
        for(auto *b:findChildren<QPushButton*>())b->setAutoDefault(false);
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&checks.tests,&QTableWidget::currentCellChanged,this,[this]{select();});
        connect(&exportText,&QPushButton::clicked,this,[this]{
            QDialog report(this);report.resize(800,550);report.setWindowTitle("Setup report");
            QVBoxLayout layout(&report);
            QPlainTextEdit text;text.setReadOnly(true);text.setPlainText(reportText());layout.addWidget(&text);
            QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Close);layout.addWidget(&buttons);
            connect(&buttons,&QDialogButtonBox::accepted,&report,&QDialog::accept);
            connect(&buttons,&QDialogButtonBox::rejected,&report,&QDialog::reject);
            if(report.exec()!=QDialog::Accepted)return;
            auto file=QFileDialog::getSaveFileName(this,"Save setup review","driver-review.txt","Text (*.txt)");
            if(file.isEmpty())return;
            QSaveFile out(file);auto bytes=reportText().toUtf8();
            if(!out.open(QIODevice::WriteOnly)||out.write(bytes)!=bytes.size()||!out.commit())
                QMessageBox::warning(this,"Setup review","Could not save the report.");
        });
    }
    bool active=false,blocked=false;
    void select(){
        int row=checks.tests.currentRow();
        bool ok=checks.encoded.value(row);
        inspection.setText(ok?observations.value(row):"Select an encoded test pattern.");
        pen.setEnabled(active&&ok&&!blocked);
        cut.setEnabled(pen.isEnabled());
        log.setEnabled(active&&ok&&!checks.settings.model.isEmpty());
        log.setToolTip(checks.settings.model.isEmpty()?"Enter the model in Edit profile first.":"Record only a physical cut.");
    }
    void scan(const Profiles &fleet,int index,const SerialInventory &ports){
        const auto &p=fleet.list[index];
        active=index==fleet.active;
        auto match=matchPort(p,ports);
        blocked=match.blocked||match.moved;
        wizard.setEnabled(active);
        banner.setText(QString("SETUP REVIEW    /    ")+p.name+"    /    "+(p.machine().isEmpty()?p.language():p.machine())+
                       (active?"    /    Active":"    /    Make active in Driver Manager to test"));
        connection.setText(QString("Saved %1    /    %2%3\n").arg(p.port.isEmpty()?"—":p.port,match.state,
            match.moved?" → "+match.port:QString())+match.advice);
        connection.setToolTip(ports.value(match.port).description);
        differences.clear();
        auto issues=settingConflicts(fleet,index,ports,&differences);
        conflict.setVisible(!issues.isEmpty());
        conflict.setStyleSheet("background:#ffebd6;color:#813a0d;padding:8px;");
        conflict.setText(issues.isEmpty()?QString():QString("Shared link    /    Review report for details\n")+issues.first());
        conflict.setToolTip(differences.join("\n"));
        commands.setText(p.dmpl?"DMPL 2 experimental   /   ECN, A, L0, U, D\nCheck dialect and step size. Fit a pen for the first plot.":
            "HP-GL   /   IN, PA, PU, PD"+QString(p.speed?", VS":"")+QString(p.force?", FS":"")+
            "\nConfirm these commands in the manual. Fit a pen and verify direction and scale.");
        select();
    }
    void run(QJSEngine &js,const Profiles &fleet,int index,double width,double height,QSettings &records,
             const std::function<QString(const Profile&,int,const QByteArray&)> &key){
        const auto &p=fleet.list[index];
        observations.clear();
        checks.run(js,p,width,height);
        int passed=0,failed=0,pending=0;
        for(int i=0;i<checks.tests.rowCount();++i){
            auto text=checks.encoded[i]?records.value(key(p,i,checks.payloads[i])).toString():QString();
            observations<<(text.isEmpty()?QString("No physical inspection recorded."):text);
            auto verdict=text.isEmpty()?QString("—"):text.section("   /   ",1,1);
            if(verdict=="Passed")++passed;
            else if(verdict=="Failed")++failed;
            else if(checks.encoded[i])++pending;
            auto *cell=new QTableWidgetItem(verdict);cell->setToolTip(text);
            if(verdict=="Passed")cell->setBackground(QColor("#d4f1ea"));
            if(verdict=="Failed")cell->setBackground(QColor("#ffe2d9"));
            checks.tests.setItem(i,5,cell);
        }
        totals.setText(QString("Physical inspections    /    %1 passed    /    %2 failed    /    %3 unrecorded").arg(passed).arg(failed).arg(pending));
        totals.setStyleSheet(QString("background:%1;padding:7px;font-weight:bold;").arg(failed?"#ffe4d8;color:#873610":"#deedf6;color:#17374f"));
        scan(fleet,index,serialInventory());
    }
};
}
