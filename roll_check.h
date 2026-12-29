#pragma once
#include <climits>
#include "plotter.h"
#include "spool.h"

namespace cutting {
// Work from the same rounded device coordinates that the queue will send.
struct RollCheck {
    double reach=0,target=0,remaining=0;
    QByteArray motion;
    QVector<spool::Job> jobs;
    QVector<int> counts;
    QStringList labels;
    QVector<QPair<double,double>> ranges;
    RollCheck(const spool::Job &job,const Plan &plan,const QVector<int> &bands){
        if(job.profile.dmpl)throw QString("Roll check requires absolute HP-GL.");
        auto bounds=job.inspect().boundingRect();
        reach=job.height-bounds.top();
        if(bands.isEmpty()){
            jobs<<job;labels<<"Whole job";counts<<plan.order.size();
            ranges<<qMakePair(job.height-bounds.bottom(),reach);
            return;
        }
        // Split the validated stream only at complete contour/pass boundaries.
        const QString invalid="Section order changed. Apply Sections again in preview.";
        if(bands.size()!=plan.paths.size()||plan.order.size()!=bands.size()||
           !job.data.startsWith(plan.header))throw invalid;
        int cursor=plan.header.size(),previous=-1;
        QSet<int> seen;
        for(int id:plan.order){
            if(id<0||id>=bands.size()||seen.contains(id))throw invalid;
            seen.insert(id);
            int band=bands[id]<0?INT_MAX:bands[id];
            if(band<previous)throw invalid;
            if(band!=previous){
                labels<<(band==INT_MAX?QString("Finish"):QString("S%1").arg(band+1));
                jobs<<spool::Job{job.title,plan.header,job.profile,job.width,job.height,job.passes};
                counts<<0;previous=band;
            }
            int begin=cursor;
            for(int copy=0;copy<job.passes;copy++){
                int end=job.data.indexOf("PU;",cursor);
                if(end<0)throw invalid;
                cursor=end+3;
            }
            jobs.last().data.append(job.data.constData()+begin,cursor-begin);
            ++counts.last();
        }
        if(cursor!=job.data.size()||jobs.isEmpty())throw invalid;
        for(int i=0;i<jobs.size();++i){
            jobs[i].title=QString("Roll %1/%2   %3   /   ").arg(i+1).arg(jobs.size()).arg(labels[i])+job.title;
            auto box=jobs[i].inspect().boundingRect();
            ranges<<qMakePair(job.height-box.bottom(),job.height-box.top());
        }
    }
    void prepare(double clearance,double grip){
        motion.clear();
        const auto &job=jobs.first();
        const auto &driver=job.profile.driver;
        if(!(clearance>=0&&clearance<=500&&grip>=0&&grip<=500))return;
        int u=driver.resolution;
        int steps=qRound(reach*u)+qCeil(clearance*u-1e-7);
        target=double(steps)/u;
        remaining=job.height-target;
        if(steps<=0||remaining+1e-7<grip)return;
        motion="PU;PA;"+TravelCheck::move(driver.axes({0,steps}))+"PU0,0;PU;";
    }
};

struct RollDialog:QDialog {
    RollCheck check;
    QDoubleSpinBox clearance,grip,drift,slip,tolerance;
    QLabel travel,advice;
    QCheckBox verified{"I measured this roll and verified the return to zero"};
    QCheckBox fixed{"Keep the same origin across starts and leave automatic advance off"};
    QPushButton feed{"Test feed and rewind..."},record{"Record readings"},queue{"Queue checked job"};
    std::function<void(QByteArray,QString)> send;
    std::function<void(QString)> log;
    QString report() const{
        return QString("Feed %1 mm   /   Grip reserve %2 mm   /   Edge drift %3 mm (%4 mm/m)   /   Return error %5 mm   /   Limit ±%6 mm")
            .arg(check.target,0,'f',3).arg(grip.value()).arg(drift.value())
            .arg(drift.value()*1000/check.target,0,'f',3).arg(slip.value()).arg(tolerance.value());
    }
    bool measured() const{return drift.value()>=-500&&slip.value()>=-500;}
    bool within() const{return measured()&&qAbs(drift.value())<=tolerance.value()&&qAbs(slip.value())<=tolerance.value();}
    bool canQueue() const{
        return !check.motion.isEmpty()&&verified.isChecked()&&within()&&(check.jobs.size()==1||fixed.isChecked());
    }
    void refresh(){
        check.prepare(clearance.value(),grip.value());
        bool fits=!check.motion.isEmpty();
        travel.setText(QString("CUT REACH    %1 mm      /      FEED TO    %2 mm      /      LEFT ON ROLL    %3 mm")
            .arg(check.reach,0,'f',3).arg(check.target,0,'f',3).arg(check.remaining,0,'f',3));
        QString message;
        bool fault=!fits||(measured()&&!within());
        if(!fits)message="Insufficient travel or roller grip. Check loaded length, clearance and reserve.";
        else if(!measured())message="Enter both readings after return. Use zero only for an exact match.";
        else if(!within()){
            if(qAbs(drift.value())>tolerance.value())message+="Square the vinyl and check pinch roller placement. ";
            if(qAbs(slip.value())>tolerance.value())message+="Check roller pressure, slack and slip. ";
            message+="Retest before queuing.";
        }else if(!verified.isChecked())message="Mark the edge and start position. Enter measured errors after the roll returns, including zero if exact.";
        else message=report()+"   /   Within tolerance";
        advice.setText(message);
        advice.setStyleSheet(QString("background:%1;color:white;padding:10px;font-weight:bold;")
            .arg(fault?"#923e20":verified.isChecked()?"#07655e":"#34516b"));
        feed.setEnabled(fits);feed.setToolTip(QString::fromLatin1(check.motion));
        verified.setEnabled(fits&&measured());
        record.setEnabled(fits&&verified.isChecked());
        queue.setEnabled(canQueue());
    }
    void invalidate(){
        verified.setChecked(false);fixed.setChecked(false);drift.setValue(drift.minimum());slip.setValue(slip.minimum());
        refresh();
    }
    RollDialog(const spool::Job &job,const Plan &plan,const QVector<int> &bands,QWidget *parent=nullptr)
        :QDialog(parent),check(job,plan,bands){
        setWindowTitle("Long roll check   /   HP-GL");resize(950,705);
        auto *body=new QVBoxLayout(this);
        auto *title=new QLabel("ROLL CHECK     /     "+job.profile.name+"     /     "+job.title);
        title->setTextFormat(Qt::PlainText);title->setWordWrap(true);
        title->setStyleSheet("background:#18364d;color:white;font-weight:bold;padding:12px;");body->addWidget(title);
        auto *row=new QHBoxLayout;body->addLayout(row);
        auto number=[](QDoubleSpinBox &box,double lo,double hi,double value){
            box.setRange(lo,hi);box.setValue(value);box.setSuffix(" mm");box.setKeyboardTracking(false);
        };
        number(clearance,0,500,10);number(grip,0,500,20);
        row->addWidget(new QLabel(QString("Loaded length   %1 mm").arg(job.height)));row->addStretch();
        row->addWidget(new QLabel("Beyond cut"));row->addWidget(&clearance);
        row->addWidget(new QLabel("Roller reserve"));row->addWidget(&grip);
        travel.setStyleSheet("background:#e2f2ef;color:#105451;padding:10px;font-weight:bold;");body->addWidget(&travel);
        auto *table=new QTableWidget(check.jobs.size(),5);
        table->setHorizontalHeaderLabels({"Run order","Section","Paths","Lowest Y (mm)","Highest Y (mm)"});
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->verticalHeader()->hide();table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionMode(QAbstractItemView::NoSelection);table->setAlternatingRowColors(true);
        for(int i=0;i<check.jobs.size();i++){
            const auto span=check.ranges[i];
            QStringList values{QString::number(i+1),check.labels[i],QString::number(check.counts[i]),
                QString::number(span.first,'f',3),QString::number(span.second,'f',3)};
            for(int column=0;column<values.size();column++){
                auto *item=new QTableWidgetItem(values[column]);item->setTextAlignment(Qt::AlignCenter);
                table->setItem(i,column,item);
            }
        }
        body->addWidget(table,1);
        auto *notice=new QLabel(check.jobs.size()>1?
            "Start each job manually in the order shown. Confirm that IN preserves the origin. Long contours may cross sections.":
            "One continuous job. For separate runs choose Sections in cut preview. Whole contours stay intact.");
        notice->setWordWrap(true);body->addWidget(notice);
        auto *instructions=new QLabel("Remove the tool. Confirm X0 Y0, free roll travel and roller clearance. The test feeds once and returns. Measure the change in edge gap and the signed return error in mm.");
        instructions->setWordWrap(true);instructions->setStyleSheet("background:#fff0da;color:#783b12;padding:8px;");body->addWidget(instructions);
        auto *measures=new QHBoxLayout;body->addLayout(measures);
        for(auto *box:{&drift,&slip}){
            number(*box,-500.01,500,-500.01);
            box->setSpecialValueText("Unmeasured");box->setButtonSymbols(QAbstractSpinBox::NoButtons);
        }
        number(tolerance,.01,50,.5);
        measures->addWidget(new QLabel("Edge drift"));measures->addWidget(&drift);
        measures->addWidget(new QLabel("Return error"));measures->addWidget(&slip);
        measures->addWidget(new QLabel("Allowed ±"));measures->addWidget(&tolerance);
        advice.setWordWrap(true);body->addWidget(&advice);
        body->addWidget(&verified);body->addWidget(&fixed);fixed.setVisible(check.jobs.size()>1);
        if(check.jobs.size()>1)queue.setText(QString("Queue %1 separate runs").arg(check.jobs.size()));
        auto *buttons=new QHBoxLayout;body->addLayout(buttons);
        auto *close=new QPushButton("Close");
        buttons->addWidget(&feed);buttons->addWidget(&record);buttons->addStretch();buttons->addWidget(close);buttons->addWidget(&queue);
        feed.setStyleSheet("QPushButton:enabled{background:#17506b;color:white;padding:8px;font-weight:bold;}");
        queue.setStyleSheet("QPushButton:enabled{background:#087870;color:white;padding:8px;font-weight:bold;}");
        for(auto *b:{&feed,&record,&queue,close})b->setAutoDefault(false);
        for(auto *box:{&clearance,&grip})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{invalidate();});
        for(auto *box:{&drift,&slip,&tolerance})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{
            verified.setChecked(false);refresh();
        });
        for(auto *box:{&verified,&fixed})connect(box,&QCheckBox::toggled,this,[this]{refresh();});
        connect(&feed,&QPushButton::clicked,this,[this]{
            invalidate();
            if(send&&!check.motion.isEmpty())send(check.motion,QString("Roll check to Y %1 mm and back").arg(check.target,0,'f',3));
        });
        connect(&record,&QPushButton::clicked,this,[this]{
            if(log&&record.isEnabled())log(report()+(within()?"   /   Within tolerance":"   /   Retest"));
        });
        connect(&queue,&QPushButton::clicked,this,[this]{if(canQueue())accept();});
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        refresh();
    }
};
}
