#pragma once
#include "connection_wizard.h"

namespace cutter {
// Port enumeration is passive. Only the explicit wizard opens a port.
struct Connectivity:QDialog {
    Profiles fleet;
    SerialInventory ports;
    QTableWidget table;
    QTimer timer;
    QLabel counts,advice,description;
    QComboBox detected;
    QPushButton configure{"Review connection..."},rescan{"Refresh"},closeButton{"Close"};
    std::function<bool(int,Profile)> save;
    void select(){
        int index=table.currentRow();
        configure.setEnabled(index>=0);
        if(index<0)return;
        const auto &p=fleet.list[index];
        auto match=matchPort(p,ports);
        QStringList shared;
        if(!match.port.isEmpty())for(int i=0;i<fleet.list.size();++i){
            const auto &other=fleet.list[i];
            if(i!=index&&(other.port==match.port||(!p.adapter.isEmpty()&&other.adapter==p.adapter)))shared<<other.name;
        }
        auto text=match.advice;
        if(!shared.isEmpty())text+="\nAlso used by "+shared.mid(0,3).join(", ")+". Check the destination before sending.";
        advice.setText(text);
        advice.setStyleSheet(QString("padding:10px;color:white;background:%1;font-weight:bold;")
            .arg(match.blocked?"#943c20":match.moved||!shared.isEmpty()?"#855019":"#12645f"));
        int port=detected.findData(match.port);
        detected.setCurrentIndex(port);
        if(port<0)description.setText(ports.isEmpty()?"No serial ports found. Check the cable, power and USB serial driver.":
            "No unique port selected. Choose a detected port here to inspect its details.");
        configure.setText(match.moved?"Review "+match.port+"...":"Review connection...");
    }
    void refresh(const SerialInventory &inventory){
        ports=inventory;
        detected.clear();
        for(auto it=ports.cbegin();it!=ports.cend();++it)detected.addItem(it.key(),it.key());
        int selected=table.currentRow(),moved=0,blocked=0;
        QSignalBlocker guard(table);
        table.setRowCount(fleet.list.size());
        for(int i=0;i<fleet.list.size();++i){
            const auto &p=fleet.list[i];
            auto m=matchPort(p,ports);
            moved+=m.moved;blocked+=m.blocked;
            QStringList values{p.name,p.machine().isEmpty()?p.language():p.machine(),p.port.isEmpty()?"—":p.port,
                m.port.isEmpty()?"—":m.port,m.state,QString("%1 · %2").arg(p.baud).arg(flows().value(p.flow))};
            for(int col=0;col<values.size();++col){
                auto *item=new QTableWidgetItem(values[col]);
                item->setToolTip(values[col]+"\n"+m.advice);
                if(col==4){
                    item->setBackground(QColor(m.blocked?"#ffe1d6":m.moved?"#ffebc4":p.adapter.isEmpty()?"#e7eef4":"#d2f3eb"));
                    auto font=item->font();font.setBold(true);item->setFont(font);
                }
                table.setItem(i,col,item);
            }
        }
        counts.setText(QString("USB / SERIAL    •    %1 ports    /    %2 profiles    /    %3 moved    /    %4 binding issues")
            .arg(ports.size()).arg(fleet.list.size()).arg(moved).arg(blocked));
        table.setCurrentCell(selected<0?fleet.active:selected,0);select();
    }
    void review(){
        int i=table.currentRow();if(i<0)return;
        timer.stop();
        ConnectionWizard wizard(fleet.list[i],this,fleet.list);
        if(wizard.exec()==QDialog::Accepted&&wizard.passed&&save&&save(i,wizard.draft))
            fleet.list[i]=wizard.draft;
        refresh(serialInventory());timer.start();
    }
    Connectivity(const Profiles &profiles,QWidget *parent):QDialog(parent),fleet(profiles){
        setWindowTitle("Cutter connections   /   Omega Vinyl Studio");resize(1000,555);
        auto *layout=new QVBoxLayout(this);
        auto *top=new QHBoxLayout;layout->addLayout(top);
        counts.setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:12px;");
        top->addWidget(&counts,1);top->addWidget(&rescan);
        table.setColumnCount(6);
        table.setHorizontalHeaderLabels({"Cutter profile","Model","Saved","Detected","USB binding","Baud · Flow"});
        table.verticalHeader()->hide();table.verticalHeader()->setDefaultSectionSize(36);
        table.horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        for(int col:{0,1})table.horizontalHeader()->setSectionResizeMode(col,QHeaderView::Stretch);
        table.horizontalHeader()->setMinimumSectionSize(95);
        table.setAlternatingRowColors(true);table.setSelectionMode(QAbstractItemView::SingleSelection);
        table.setSelectionBehavior(QAbstractItemView::SelectRows);table.setEditTriggers(QAbstractItemView::NoEditTriggers);
        table.setStyleSheet("QTableWidget{gridline-color:#d5e1ea;alternate-background-color:#eff5f9;color:#14334c;}"
            "QHeaderView::section{background:#e1edf5;color:#173750;border:0;padding:7px;font-weight:bold;}"
            "QTableWidget::item:selected{background:#087870;color:white;}");
        layout->addWidget(&table,1);
        auto *inventory=new QHBoxLayout;layout->addLayout(inventory);
        inventory->addWidget(new QLabel("PORT DETAILS"));inventory->addWidget(&detected);
        for(auto label:{&advice,&description}){label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setMinimumHeight(64);}
        description.setStyleSheet("background:#e3eef5;color:#19344d;padding:8px;");inventory->addWidget(&description,1);
        layout->addWidget(&advice);
        auto *note=new QLabel("Auto-refresh every 2 seconds. No port opens automatically. Saving updates the selected profile only. Queued jobs keep their original settings.");
        note->setWordWrap(true);layout->addWidget(note);
        auto *bar=new QHBoxLayout;layout->addLayout(bar);
        configure.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:9px;");
        bar->addStretch();bar->addWidget(&configure);bar->addWidget(&closeButton);
        for(auto *b:{&configure,&rescan,&closeButton})b->setAutoDefault(false);
        connect(&table,&QTableWidget::currentCellChanged,this,[this]{select();});
        connect(&detected,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{
            description.setText(ports.value(detected.currentData().toString()).description);
        });
        connect(&closeButton,&QPushButton::clicked,this,&QDialog::accept);
        connect(&configure,&QPushButton::clicked,this,[this]{review();});
        connect(&rescan,&QPushButton::clicked,this,[this]{refresh(serialInventory());});
        connect(&timer,&QTimer::timeout,this,[this]{
            if(detected.view()->isVisible())return;
            auto found=serialInventory();if(found!=ports)refresh(found);
        });
        refresh(serialInventory());timer.start(2000);
    }
};
}
