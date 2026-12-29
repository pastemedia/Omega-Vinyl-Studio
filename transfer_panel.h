#pragma once
#include <QtWidgets>
#include <cmath>
#include "transmission.h"

namespace cutter {
inline QString durationText(double seconds){
    qint64 n=qint64(std::ceil(qMax(0.,seconds)));
    return QString("%1:%2:%3").arg(n/3600,2,10,QChar('0')).arg(n/60%60,2,10,QChar('0')).arg(n%60,2,10,QChar('0'));
}

// Measurements use the encoded tool path. The serial driver cannot report head position.
struct RunInfo {
    QPainterPath path;
    QSizeF sheet;
    double cut=0,travel=0,feed=0;
    int lifts=0,rate=100;
    std::function<QWidget*(QWidget*)> monitor;
    RunInfo()=default;
    RunInfo(QPainterPath p,double width,double height):path(p),sheet(width,height){
        QPointF last(0,height);
        for(int i=0;i<p.elementCount();++i){
            auto e=p.elementAt(i);
            double distance=QLineF(last,QPointF(e.x,e.y)).length();
            if(e.isMoveTo()){travel+=distance;++lifts;}else cut+=distance;
            last={e.x,e.y};
        }
    }
    double seconds()const{return cut/rate+(travel+feed)/300.+.15*lifts;}
};

inline QString transferEta(qint64 total,qint64 sent,qint64 ms,bool paused){
    if(sent>=total)return "Complete";
    if(paused)return "Paused";
    if(ms<250||sent<=0)return "Sampling";
    double seconds=(total-sent)*double(ms)/(1000.*sent);
    if(seconds>=86400)return "Over 24 hours";
    return durationText(seconds)+"   /   "+QTime::currentTime().addSecs(qCeil(seconds)).toString("HH:mm:ss");
}
struct RunMap:QWidget {
    const RunInfo &run;
    explicit RunMap(const RunInfo &info):run(info){setMinimumSize(290,165);}
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.fillRect(rect(),QColor("#dce6ed"));
        if(run.sheet.isEmpty()||run.path.isEmpty())return;
        p.setRenderHint(QPainter::Antialiasing);
        double scale=qMin((width()-54)/run.sheet.width(),(height()-54)/run.sheet.height());
        p.translate((width()-run.sheet.width()*scale)/2,(height()-run.sheet.height()*scale)/2);
        p.scale(scale,scale);
        QRectF paper(QPointF(),run.sheet);
        p.fillRect(paper.translated(4/scale,4/scale),QColor("#bdcdd8"));p.fillRect(paper,Qt::white);
        QPen ink(QColor("#087870"),1.4);ink.setCosmetic(true);p.setPen(ink);p.drawPath(run.path);
        p.setPen(Qt::NoPen);p.setBrush(QColor("#183850"));p.drawEllipse(paper.bottomLeft(),4/scale,4/scale);
        if(run.feed>0){
            auto end=run.path.currentPosition(),target=end-QPointF(0,run.feed);
            QPen arrow(QColor("#cc5c16"),2,Qt::DashLine);arrow.setCosmetic(true);
            p.setPen(arrow);p.drawLine(end,target);p.setBrush(arrow.color());p.drawEllipse(target,4/scale,4/scale);
        }
    }
};
inline void fullScreenButton(QDialog *owner,QPushButton *button){
    button->setText("Full screen   F11");button->setAutoDefault(false);
    auto *key=new QShortcut(QKeySequence(Qt::Key_F11),owner);key->setAutoRepeat(false);
    QObject::connect(key,&QShortcut::activated,button,&QPushButton::click);
    QObject::connect(button,&QPushButton::clicked,owner,[owner,button]{
        if(owner->isFullScreen())owner->showNormal();else owner->showFullScreen();
        button->setText(owner->isFullScreen()?"Window   F11":"Full screen   F11");
    });
}
struct TransferPanel:QDialog {
    QLabel phase,elapsed,rate,left,remaining,buffer;
    void showBuffer(const TransferReport &stats,QString state){
        auto reading=stats.replies?QString("Last free %1 B    /    Low %2 B    /    Reply %3 ms    /    Peak %4 ms")
            .arg(stats.lastFree).arg(stats.freeMin).arg(stats.lastMs).arg(stats.peakMs):QString("Awaiting first free-space reply");
        buffer.setText(QString("BUFFER    /    %1    /    Reserve %2 B    /    %3 waits    /    %4 writes    /    %5 queries\n%6")
            .arg(state).arg(stats.policy.reserve).arg(stats.waits).arg(stats.blocks).arg(stats.queries).arg(reading));
        buffer.show();
    }
    QQueue<QPair<qint64,qint64>> samples;
    QProgressBar bar;
    QPushButton pause{"Pause sending"},stop{"Stop sending   F12"},expand;
    qint64 total;
    TransferPanel(QWidget *owner,QString port,QString language,qint64 bytes,QString context,const RunInfo *run)
        :QDialog(owner),total(bytes){
        setObjectName("serialTransfer");setWindowModality(Qt::ApplicationModal);
        setWindowTitle("Cutting controller   /   "+port);
        resize(run?1000:680,run?650:315);
        QGridLayout *grid=new QGridLayout(this);grid->setSpacing(10);
        phase.setTextFormat(Qt::PlainText);phase.setText("SENDING    /    "+port+"    /    "+language);
        phase.setStyleSheet("background:#183850;color:white;font-size:17px;font-weight:bold;padding:12px;");
        grid->addWidget(&phase,0,0,1,3);grid->addWidget(&expand,0,3);fullScreenButton(this,&expand);
        if(run){
            grid->addWidget(new RunMap(*run),1,0,1,3);grid->setRowStretch(1,1);
            auto *job=new QLabel(context.left(112)+QString("\n\nPLANNED CUT\n%1 mm    /    Lifts %2\n\nMOTION ESTIMATE\n%3 at %4 mm/s\n\n%5")
                .arg(run->cut,0,'f',1).arg(run->lifts).arg(durationText(run->seconds())).arg(run->rate)
                .arg(run->feed>0?"Pen-up feed included":"Automatic feed off"));
            job->setMinimumWidth(280);job->setAlignment(Qt::AlignTop|Qt::AlignLeft);job->setWordWrap(true);job->setTextFormat(Qt::PlainText);
            job->setStyleSheet("background:#e0efef;color:#105752;padding:12px;font-weight:bold;font-size:14px;");
            grid->addWidget(job,1,3);
            if(run->monitor)grid->addWidget(run->monitor(this),6,0,1,4);
        }
        buffer.setStyleSheet("background:#174b60;color:white;font-weight:bold;padding:10px;");
        buffer.setWordWrap(true);buffer.setMinimumHeight(62);buffer.hide();
        grid->addWidget(&buffer,7,0,1,4);
        bar.setRange(0,int(bytes));bar.setValue(0);bar.setFormat("%p% transmitted");bar.setAlignment(Qt::AlignCenter);
        bar.setStyleSheet("QProgressBar{border:1px solid #aac0ce;background:#edf4fa;color:#132f48;font-weight:bold;height:38px;}QProgressBar::chunk{background:#66d3bc;}");
        grid->addWidget(&bar,2,0,1,4);
        rate.setWordWrap(true);
        int col=0;
        for(auto *label:{&elapsed,&rate,&left,&remaining}){
            label->setStyleSheet("background:#e6eef5;color:#183850;font-weight:bold;padding:10px;");
            grid->addWidget(label,3,col);grid->setColumnStretch(col++,1);
        }
        auto *note=new QLabel("Progress measures serial output. Check physical completion at the cutter. Pause and stop affect new bytes only. Use the machine stop for buffered motion.");
        note->setWordWrap(true);note->setStyleSheet("color:#804213;background:#fff0dc;padding:9px;");
        grid->addWidget(note,4,0,1,4);
        pause.setObjectName("pauseTransfer");stop.setObjectName("stopTransfer");
        pause.setAutoDefault(false);stop.setAutoDefault(false);
        pause.setStyleSheet("background:#185e81;color:white;font-weight:bold;font-size:17px;padding:14px;");
        stop.setStyleSheet("background:#ae2938;color:white;font-weight:bold;font-size:17px;padding:14px;");
        grid->addWidget(&pause,5,0,1,2);grid->addWidget(&stop,5,2,1,2);
        auto *abortKey=new QShortcut(QKeySequence(Qt::Key_F12),this);abortKey->setAutoRepeat(false);
        connect(abortKey,&QShortcut::activated,this,&QDialog::reject);
        report(0,0,false);
    }
    void keyPressEvent(QKeyEvent *event)override{
        // The native shortcut may not yet be active while the dialog takes focus.
        if(event->key()==Qt::Key_F12){event->accept();reject();return;}
        QDialog::keyPressEvent(event);
    }
    void report(qint64 written,qint64 activeMs,bool held){
        bar.setValue(int(written));
        elapsed.setText("ACTIVE TIME\n"+durationText(activeMs/1000));
        left.setText("BYTES LEFT\n"+QString::number(total-written));
        bool known=activeMs>=250&&written>0;
        double bps=written*1000./qMax<qint64>(1,activeMs);
        // The transfer clock excludes time spent paused. Discard any
        // partly written block on resume when computing the recent rate.
        if(held)samples.clear();
        else{
            if(!samples.isEmpty()&&activeMs-samples.last().first>2500)samples.clear();
            if(!samples.isEmpty()&&samples.last().first==activeMs)samples.removeLast();
            samples.enqueue(qMakePair(activeMs,written));
            while(samples.size()>1&&samples.at(1).first<=activeMs-2000)samples.dequeue();
        }
        QString recent=held?"Paused":"Sampling";
        if(!samples.isEmpty()&&activeMs-samples.head().first>=250)
            recent=QString::number((written-samples.head().second)*1000./(activeMs-samples.head().first),'f',0)+" B/s";
        rate.setText("RECENT   /   MEAN\n"+recent+"   /   "+(known?QString::number(bps,'f',0)+" B/s":QString("Sampling")));
        rate.setToolTip("Recent serial throughput over about two active seconds. Mean rate and ETA use the entire active transfer.");
        remaining.setText("TRANSFER ETA\n"+transferEta(total,written,activeMs,held));
    }
};
}
