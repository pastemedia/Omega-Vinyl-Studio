#pragma once
#include <QtWidgets>
#include <QJSValue>
#include <algorithm>
#include <limits>

namespace cutting {
struct Path {
    QPolygonF points;
    QRectF box;
    QString kind;
    QByteArray code;
};
struct Plan {
    QVector<Path> paths;
    QVector<int> order;
    QByteArray header;
    int points=0;
    double height;
    explicit Plan(const QJSValue &job,double h):height(h){
        auto lines=job.property("paths").toVariant().toList();
        auto kinds=job.property("kinds").toVariant().toStringList();
        auto boxes=job.property("bounds").toVariant().toList();
        // Keep each compensated PU...PD...PU; command block byte-for-byte.
        auto bytes=job.property("hpgl").toString().toLatin1();
        int start=bytes.indexOf("PU");
        if(start<0||lines.size()!=kinds.size()||boxes.size()!=lines.size())return;
        header=bytes.left(start);
        for(int i=0;i<lines.size();++i){
            auto box=boxes[i].toList();
            int end=bytes.indexOf("PU;",start);
            if(end<0||box.size()!=4){order.clear();return;}
            Path path;
            path.kind=kinds[i];
            path.code=bytes.mid(start,end+3-start);start=end+3;
            path.box=QRectF(QPointF(box[0].toDouble(),box[1].toDouble()),
                            QPointF(box[2].toDouble(),box[3].toDouble())).adjusted(-.5,-.5,.5,.5);
            for(auto point:lines[i].toList()){
                auto xy=point.toList();
                path.points<<QPointF(xy[0].toDouble()/40,h-xy[1].toDouble()/40);
            }
            points+=path.points.size();
            order<<i;paths<<path;
        }
        if(start!=bytes.size())order.clear();
    }
    QByteArray output(int passes) const{
        if(order.isEmpty()||passes<1||passes>8||points*passes>500000)return {};
        QByteArray bytes=header;
        for(int i:order)bytes+=paths[i].code.repeated(passes);
        return bytes;
    }
    double travel(const QVector<int> &sequence) const{
        QPointF last(0,height);
        double distance=0;
        for(int i:sequence){
            distance+=QLineF(last,paths[i].points.first()).length();
            last=paths[i].points.last();
        }
        return distance;
    }
    bool optimize(){
        if(paths.size()>2000)return false;
        QVector<int> pending(paths.size()),candidate,finish;
        // Preserve the original small-first order wherever bounds overlap.
        for(int i=0;i<paths.size();++i){
            if(paths[i].kind!="Art"){finish<<i;pending[i]=-1;continue;}
            for(int j=0;j<i;++j)
                if(paths[j].kind=="Art"&&paths[j].box.intersects(paths[i].box))++pending[i];
        }
        QPointF last(0,height);
        while(candidate.size()+finish.size()<paths.size()){
            int best=-1;double minimum=std::numeric_limits<double>::infinity();
            for(int i=0;i<paths.size();++i)if(!pending[i]){
                auto d=QLineF(last,paths[i].points.first()).length();
                if(d<minimum){best=i;minimum=d;}
            }
            if(best<0)return false;
            candidate<<best;pending[best]=-1;last=paths[best].points.last();
            for(int i=best+1;i<paths.size();++i)
                if(pending[i]>0&&paths[i].box.intersects(paths[best].box))--pending[i];
        }
        candidate+=finish;
        if(travel(candidate)>=travel(order))return false;
        order=candidate;return true;
    }
};

struct Preview:QWidget {
    Plan &plan;
    QGraphicsScene scene;
    QGraphicsView screen{&scene};
    QListWidget list;
    QSpinBox passes;
    QComboBox speed;
    QLabel stats,status,position;
    QVector<int> starts;
    QSlider slider{Qt::Horizontal};
    QTimer clock;
    QPushButton play{"Play"};
    QVector<double> distances;
    QPolygonF route;
    QGraphicsEllipseItem *head=nullptr;
    QGraphicsPathItem *focusPath=nullptr;
    void highlight(){
        int row=list.currentRow();
        QPainterPath p;
        if(row>=0)p.addPolygon(plan.paths[plan.order[row]].points);
        if(focusPath)focusPath->setPath(p);
    }
    void pause(){clock.stop();play.setText("Play");}
    void seek(int tick){
        double at=distances.last()*tick/10000;
        int i=int(std::upper_bound(distances.cbegin(),distances.cend(),at)-distances.cbegin());
        if(i>=route.size())head->setPos(route.last());
        else head->setPos(QLineF(route[i-1],route[i]).pointAt((at-distances[i-1])/(distances[i]-distances[i-1])));
        int step=int(std::upper_bound(starts.cbegin(),starts.cend(),i)-starts.cbegin())-1;
        auto action=i>=route.size()?"Complete":i==starts[step]?"Travel":"Cut";
        position.setText(QString("%1%    /    %2    /    Path %3 of %4    /    Pass %5 of %6    /    X %7   Y %8 mm")
            .arg(tick/100.,0,'f',1).arg(action).arg(1+step/passes.value()).arg(plan.order.size())
            .arg(1+step%passes.value()).arg(passes.value()).arg(head->pos().x(),0,'f',2).arg(plan.height-head->pos().y(),0,'f',2));
    }
    void rebuild(int row=-1){
        pause();QSignalBlocker blockSlider(slider);slider.setValue(0);
        QSignalBlocker block(list);
        list.clear();scene.clear();scene.addRect(scene.sceneRect(),QPen(Qt::gray,0));
        route.clear();distances.clear();starts.clear();
        route<<QPointF(0,plan.height);distances<<0;
        QPainterPath travel,cut,weed;
        double up=0,down=0;
        for(int i:plan.order){
            auto &path=plan.paths[i];
            list.addItem(QString("%1   %2  #%3").arg(list.count()+1).arg(path.kind).arg(i+1));
            (path.kind=="Art"?cut:weed).addPolygon(path.points);
            for(int pass=0;pass<passes.value();++pass){
                starts<<route.size();
                travel.moveTo(route.last());travel.lineTo(path.points.first());
                for(int j=0;j<path.points.size();++j){
                    auto pt=path.points[j];
                    double d=QLineF(route.last(),pt).length();
                    (j?down:up)+=d;
                    distances<<distances.last()+d;route<<pt;
                }
            }
        }
        scene.addPath(travel,QPen(QColor("#c88245"),0,Qt::DashLine));
        scene.addPath(cut,QPen(QColor("#007975"),0));
        scene.addPath(weed,QPen(QColor("#8556ba"),0));
        focusPath=scene.addPath(QPainterPath(),QPen(QColor("#196cee"),2));
        auto pen=focusPath->pen();pen.setCosmetic(true);focusPath->setPen(pen);
        list.setCurrentRow(row);highlight();
        head=scene.addEllipse(-5,-5,10,10,QPen(Qt::white,0),QBrush(QColor("#e04036")));
        head->setFlag(QGraphicsItem::ItemIgnoresTransformations);seek(0);
        stats.setText(QString("Cut %1 mm     /     Travel %2 mm     /     %3 knife lifts")
            .arg(down,0,'f',1).arg(up,0,'f',1).arg(plan.order.size()*passes.value()));
    }
    Preview(Plan &p,double width,bool fixed):plan(p){
        setStyleSheet("QListWidget {background:#f4f8fb;border:1px solid #ccd9e5;}"
            "QListWidget::item {padding:5px 8px;} QListWidget::item:selected {background:#216b9f;color:white;}"
            "QPushButton {padding:4px 9px;} QLabel {color:#204566;}");
        play.setStyleSheet("background:#087870;color:white;font-weight:bold;border-radius:3px;min-width:60px;");
        stats.setStyleSheet("font-weight:bold;color:#12615f;");
        auto *layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);
        auto *body=new QHBoxLayout;layout->addLayout(body,1);
        scene.setSceneRect(0,0,width,p.height);
        screen.setRenderHint(QPainter::Antialiasing);
        body->addWidget(&screen,1);
        auto *side=new QVBoxLayout;body->addLayout(side);
        side->addWidget(new QLabel("CUT SEQUENCE"));
        list.setFixedWidth(205);list.setUniformItemSizes(true);
        side->addWidget(&list,1);
        connect(&list,&QListWidget::currentRowChanged,this,[this]{highlight();});
        passes.setRange(1,qMin(8,500000/p.points));passes.setPrefix("Passes per path   ");
        if(!fixed){
            auto *buttons=new QHBoxLayout;side->addLayout(buttons);
            for(int delta:{-1,1}){
                auto *button=new QPushButton(delta<0?"Move up":"Move down");buttons->addWidget(button);
                connect(button,&QPushButton::clicked,this,[this,delta]{
                    int row=list.currentRow(),to=row+delta;
                    if(row<0||to<0||to>=plan.order.size())return;
                    plan.order.swapItemsAt(row,to);rebuild(to);
                    status.setText("Manual order. Check inner cuts before outer cuts.");
                });
            }
            auto *opt=new QPushButton("Reduce travel");side->addWidget(opt);
            opt->setEnabled(p.paths.size()<=2000);
            opt->setToolTip("Up to 2,000 paths. Preserves overlapping contour order.");
            connect(opt,&QPushButton::clicked,this,[this]{
                bool changed=plan.optimize();rebuild();
                status.setText(changed?"Shorter route applied.":"No shorter safe route found.");
            });
            auto *reset=new QPushButton("Reset order");side->addWidget(reset);
            connect(reset,&QPushButton::clicked,this,[this]{
                std::sort(plan.order.begin(),plan.order.end());rebuild();status.clear();
            });
            side->addWidget(&passes);
            connect(&passes,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{rebuild(list.currentRow());});
        }
        auto *summary=new QHBoxLayout;
        summary->addWidget(&stats);summary->addStretch();
        summary->addWidget(new QLabel("<font color='#007975'>Art</font> &nbsp; <font color='#8556ba'>Weeding</font> &nbsp; <font color='#af652b'>Travel</font> &nbsp; <font color='#196cee'>Selected</font>"));
        layout->addLayout(summary);layout->addWidget(&status);
        position.setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:7px;");
        layout->addWidget(&position);
        auto *controls=new QHBoxLayout;layout->addLayout(controls);
        controls->addWidget(&play);controls->addWidget(&slider,1);controls->addWidget(&speed);
        speed.addItems({"0.5x","1x","2x","4x"});speed.setCurrentIndex(1);
        slider.setRange(0,10000);
        connect(&slider,&QSlider::valueChanged,this,[this](int t){seek(t);});
        connect(&slider,&QSlider::sliderPressed,this,[this]{pause();});
        connect(&clock,&QTimer::timeout,this,[this]{
            slider.setValue(slider.value()+(10<<speed.currentIndex()));
            if(slider.value()==slider.maximum())pause();
        });
        connect(&play,&QPushButton::clicked,this,[this]{
            if(clock.isActive())return pause();
            if(slider.value()==slider.maximum())slider.setValue(0);
            play.setText("Pause");clock.start(25);
        });
        rebuild();
    }
};
}
