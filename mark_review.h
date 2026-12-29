#pragma once
#include "sticker.h"

namespace sticker {
// Raw sight readings stay in this dialog. The sheet stores only tool coordinates.
struct MarkReview:QDialog {
    const Sheet &sheet;
    Marks initial,converted;
    QCheckBox optical{"Convert raw optical sight readings"};
    QTableWidget table;
    QDoubleSpinBox input[16],tool[4];
    QLabel instructions,summary,offset;
    QPushButton apply{"Use tool coordinates"};
    Alignment fit;
    static QString mm(double value){return QString::number(value,'f',3);}
    static QString pair(QPointF p){return mm(p.x())+"  /  "+mm(p.y());}
    void updateFit(){
        apply.setEnabled(false);converted.clear();fit=Alignment{};
        offset.clear();
        for(int i=0;i<table.rowCount();++i)for(int col=3;col<7;++col){
            table.item(i,col)->setText("—");table.item(i,col)->setBackground(QBrush());
        }
        auto report=[this](QString text,bool good=false){
            summary.setText(text);
            summary.setStyleSheet(QString("background:%1;color:white;padding:10px;font-weight:bold;").arg(good?"#07655e":"#88451d"));
        };
        if(!sheet.settings.four||(table.rowCount()!=5&&table.rowCount()!=8))
            return report("Choose a four-corner sheet with independent checks.");
        Marks raw;
        for(int i=0;i<table.rowCount();++i){
            QPointF p(input[2*i].value(),input[2*i+1].value());
            if(p.x()<0||p.y()<0)return report(QString("Enter both readings for mark %1.").arg(QChar('A'+i)));
            if(!QRectF(QPointF(),sheet.settings.paper).contains(p))
                return report(QString("Mark %1 is outside the sheet. Check the input and origin.").arg(QChar('A'+i)));
            raw<<p;
        }
        QPointF shift;
        if(optical.isChecked()){
            for(auto &box:tool)if(box.value()<0)return report("Enter the tool-centred readings for A and D.");
            auto a=QPointF(tool[0].value(),tool[1].value())-raw[0];
            auto d=QPointF(tool[2].value(),tool[3].value())-raw[3];
            double spread=QLineF(a,d).length();
            shift=(a+d)/2;
            offset.setText("Tool minus sight    /    X "+mm(shift.x())+"    Y "+mm(shift.y())+
                " mm     •     A–D disagreement "+mm(spread)+" mm");
            if(spread>sheet.settings.tolerance+1e-8)return report("Sight offsets disagree beyond the check tolerance. Re-centre both references.");
        }
        for(auto p:raw){
            auto q=p+shift;
            if(!QRectF(QPointF(),sheet.settings.paper).contains(q))
                return report("Converted mark outside the sheet. Check the offset direction and origin.");
            converted<<QPointF(qRound(q.x()*1000)/1000.,qRound(q.y()*1000)/1000.);
        }
        fit=align(sheet,converted);
        double squares=0;
        for(int i=0;i<converted.size();++i){
            table.item(i,3)->setText(pair(converted[i]));
            if(i<4){
                table.item(i,6)->setText("Corner");
            }else if(i-4<fit.errors.size()){
                double error=fit.errors[i-4];squares+=error*error;
                auto delta=fit.deltas[i-4];
                table.item(i,4)->setText(mm(delta.x()));table.item(i,5)->setText(mm(delta.y()));
                table.item(i,6)->setText(mm(error));
                table.item(i,6)->setBackground(QColor(error>sheet.settings.tolerance+1e-8?"#ffd2c4":"#c7efe4"));
            }
        }
        if(!fit.error.isEmpty())return report(fit.error);
        report(QString("Checks %1    /    RMS %2 mm    /    Largest %3 at %4    /    Limit %5 mm\nX scale %6%    /    Y scale %7%    /    Rotation %8° clockwise")
            .arg(fit.errors.size()).arg(mm(std::sqrt(squares/fit.errors.size())),mm(fit.residual),fit.checkName(),
                mm(sheet.settings.tolerance),mm(100*fit.sx),mm(100*fit.sy),mm(fit.angle)),true);
        apply.setEnabled(true);
    }
    MarkReview(const Sheet &s,Marks readings,const QStringList &labels,QWidget *owner)
        :QDialog(owner),sheet(s),initial(readings){
        setWindowTitle("Registration accuracy    /    Sheet "+QString::number(s.pageIndex+1));resize(1050,700);
        auto *layout=new QVBoxLayout(this);
        auto *title=new QLabel("REGISTRATION    /    A–D fit the corners    •    Edge marks independently check the fit");
        title->setStyleSheet("background:#18364d;color:white;font-weight:bold;padding:12px;");
        layout->addWidget(title);layout->addWidget(&optical);
        instructions.setWordWrap(true);layout->addWidget(&instructions);
        auto setup=[this](QDoubleSpinBox &box,int axis){
            box.setDecimals(3);box.setRange(-1,axis?sheet.settings.paper.height():sheet.settings.paper.width());
            box.setSpecialValueText("?");box.setSingleStep(.01);box.setValue(-1);box.setKeyboardTracking(false);
            connect(&box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{updateFit();});
        };
        auto *refs=new QWidget;auto *row=new QHBoxLayout(refs);row->setContentsMargins(0,0,0,0);
        for(int j=0;j<4;++j){
            if(j%2==0)row->addWidget(new QLabel(j?"Tool at D":"Tool at A"));
            setup(tool[j],j%2);tool[j].setPrefix(j%2?"Y  ":"X  ");row->addWidget(&tool[j],1);
        }
        layout->addWidget(refs);layout->addWidget(&offset);
        table.setColumnCount(7);table.setRowCount(s.marks.size());
        table.setHorizontalHeaderLabels({"Mark","Input X","Input Y","Tool X / Y","ΔX","ΔY","Error"});
        table.verticalHeader()->hide();table.verticalHeader()->setDefaultSectionSize(34);
        table.setEditTriggers(QAbstractItemView::NoEditTriggers);table.setSelectionMode(QAbstractItemView::NoSelection);
        table.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table.horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
        table.horizontalHeader()->setSectionResizeMode(3,QHeaderView::Fixed);table.setColumnWidth(3,185);
        table.setAlternatingRowColors(true);
        table.setStyleSheet("QHeaderView::section{background:#214864;color:white;font-weight:bold;padding:6px;border:none;}QTableWidget{alternate-background-color:#eef5f9;}");
        for(int i=0;i<s.marks.size();++i){
            table.setItem(i,0,new QTableWidgetItem(labels[i]));
            for(int j=0;j<2;++j){
                auto &box=input[i*2+j];setup(box,j);
                // Preserve out-of-sheet readings for review instead of clamping them to a valid edge.
                box.setMaximum(3000);table.setCellWidget(i,j+1,&box);
            }
            for(int j=3;j<7;++j)table.setItem(i,j,new QTableWidgetItem);
        }
        layout->addWidget(&table,1);
        layout->addWidget(new QLabel("Millimetres from lower left    /    +X right, +Y up    /    Δ = measured tool position minus predicted position"));
        summary.setWordWrap(true);layout->addWidget(&summary);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
        apply.setStyleSheet("QPushButton{background:#087870;color:white;font-weight:bold;padding:8px;}QPushButton:disabled{background:#657786;}");
        buttons->addButton(&apply,QDialogButtonBox::AcceptRole);layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        auto change=[this,refs](bool raw){
            refs->setVisible(raw);offset.setVisible(raw);
            instructions.setText(raw?"With onboard correction off, centre the sight on each mark. Independently centre a tool pointer at A and D using the same origin. Enter the two pointer readings above the table. Switching modes discards edits.":
                "Enter tool-centred coordinates. Use optical conversion only for uncompensated readings. Switching modes discards edits.");
            for(auto &box:tool){QSignalBlocker lock(box);box.setValue(-1);}
            for(int i=0;i<table.rowCount();++i){
                auto p=raw?QPointF(-1,-1):initial.value(i,QPointF(-1,-1));
                for(int j=0;j<2;++j){
                    auto &box=input[i*2+j];QSignalBlocker lock(box);box.setValue(j?p.y():p.x());
                }
            }
            updateFit();
        };
        connect(&optical,&QCheckBox::toggled,this,change);change(false);
    }
};
}
