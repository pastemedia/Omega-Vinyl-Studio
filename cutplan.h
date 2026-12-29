#pragma once
#include <cmath>
#include <QtWidgets>
#include <QJSValue>
#include <algorithm>
#include <limits>
#include <map>
#include <tuple>
#include <numeric>

namespace cutting {
struct Path {
    QPolygonF points,nominal;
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
        auto nominal=job.property("nominal").toVariant().toList();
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
            if(i<nominal.size())for(auto point:nominal[i].toList()){
                auto xy=point.toList();
                path.nominal<<QPointF(xy[0].toDouble()/40,h-xy[1].toDouble()/40);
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
    // Only lifted-tool moves change with path order. Positive scene Y rewinds stock.
    double rewind(const QVector<int> &sequence) const{
        double y=height,mm=0;
        for(int i:sequence){
            mm+=qMax(0.,paths[i].points.first().y()-y);
            y=paths[i].points.last().y();
        }
        return mm;
    }
    bool canSwap(int row,int next)const{
        if(row<0||row>=order.size()||next<0||next>=order.size()||qAbs(row-next)!=1)return false;
        const auto &a=paths[order[row]],&b=paths[order[next]];
        return a.kind=="Art"&&b.kind=="Art"&&!a.box.intersects(b.box);
    }
    bool optimize(bool roll=false){
        if(paths.size()>2000||order.isEmpty())return false;
        if(!roll)return reorder(false,false);
        // A nearby enclosing contour can pull a nearest-first route ahead a
        // whole row. Also try a forward sweep with the same dependency rules.
        Plan sweep=*this;
        bool changed=reorder(true,false);
        if(sweep.reorder(true,true)){
            double delta=sweep.rewind(sweep.order)-rewind(order);
            if(delta<-1e-6||(qAbs(delta)<=1e-6&&travel(sweep.order)<travel(order))){
                order=sweep.order;
                return true;
            }
        }
        return changed;
    }
    double reach(int index) const{
        const auto &path=paths[index];
        return qMax(0.,height-path.points.boundingRect().top());
    }
    // Section numbers are measured from the lower-left feed origin. Schedule
    // each whole contour where its furthest compensated point fits. Respect
    // the source order for overlapping artwork even across band boundaries.
    QVector<int> bySection(int length){
        if(length<1||paths.size()>2000||order.isEmpty())return {};
        QVector<int> band(paths.size(),-1);
        for(int i=0;i<paths.size();++i){
            if(paths[i].kind!="Art")continue;
            band[i]=qMax(0,int(std::ceil((reach(i)-1e-7)/length))-1);
            for(int j=0;j<i;++j)
                if(band[j]>band[i]&&paths[i].box.intersects(paths[j].box))band[i]=band[j];
        }
        Plan sweep=*this;
        if(!reorder(false,false,&band))return {};
        if(sweep.reorder(true,true,&band)&&rollCost(sweep.order)<rollCost(order))order=sweep.order;
        return band;
    }
private:
    double rollCost(const QVector<int> &sequence) const{
        return travel(sequence)+4*rewind(sequence);
    }
    bool reorder(bool roll,bool forward,const QVector<int> *band=nullptr){
        QVector<int> pending(paths.size()),candidate,finish;
        auto cost=[roll](QPointF a,QPointF b){
            return QLineF(a,b).length()+(roll?4*qMax(0.,b.y()-a.y()):0.);
        };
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
                const auto &start=paths[i].points.first();
                double d=cost(last,start);
                if(band&&best>=0){
                    if(band->at(i)>band->at(best))continue;
                    if(band->at(i)<band->at(best))minimum=std::numeric_limits<double>::infinity();
                }
                if(forward&&best>=0&&(!band||band->at(i)==band->at(best))){
                    double y=paths[best].points.first().y();
                    if(start.y()<y)continue;
                    if(start.y()>y)minimum=std::numeric_limits<double>::infinity();
                }
                if(d<minimum){best=i;minimum=d;}
            }
            if(best<0)return false;
            candidate<<best;pending[best]=-1;last=paths[best].points.last();
            for(int i=best+1;i<paths.size();++i)
                if(pending[i]>0&&paths[i].box.intersects(paths[best].box))--pending[i];
        }
        candidate+=finish;
        // Refine nearest-first travel with adjacent exchanges. Only disjoint
        // artwork can trade places, keeping nesting and finishing cuts intact.
        for(int round=0;round<6;++round){
            bool improved=false;
            for(int i=0;i+1<candidate.size()-finish.size();++i){
                if(band&&band->at(candidate[i])!=band->at(candidate[i+1]))continue;
                auto &a=paths[candidate[i]].points;
                auto &b=paths[candidate[i+1]].points;
                if(paths[candidate[i]].box.intersects(paths[candidate[i+1]].box))continue;
                auto from=i?paths[candidate[i-1]].points.last():QPointF(0,height);
                auto distance=[&](const QPolygonF &x,const QPolygonF &y){
                    double total=cost(from,x.first())+cost(x.last(),y.first());
                    if(i+2<candidate.size())total+=cost(y.last(),paths[candidate[i+2]].points.first());
                    return total;
                };
                if(distance(b,a)+1e-7<distance(a,b)){candidate.swapItemsAt(i,i+1);improved=true;}
            }
            if(!improved)break;
        }
        // Move a whole contour past a short run of independent neighbours.
        // Evaluate only changed links, including asymmetric open-path ends.
        int count=candidate.size()-finish.size();
        for(int i=1;i<count;++i){
            int id=candidate[i],best=i;
            const auto &move=paths[id].points;
            auto end=paths[candidate[i-1]].points.last();
            double removal=cost(end,move.first()),gain=1e-7;
            if(i+1<candidate.size()){
                auto next=paths[candidate[i+1]].points.first();
                removal+=cost(move.last(),next)-cost(end,next);
            }
            for(int j=i-1;j>=qMax(0,i-12);--j){
                int other=candidate[j];
                if((band&&band->at(other)!=band->at(id))||paths[id].box.intersects(paths[other].box))break;
                auto from=j?paths[candidate[j-1]].points.last():QPointF(0,height);
                auto to=paths[other].points.first();
                double saved=removal+cost(from,to)-cost(from,move.first())-cost(move.last(),to);
                if(saved>gain){gain=saved;best=j;}
            }
            if(best!=i)candidate.move(i,best);
        }
        if(band){
            // Compare against stable grouping using the same cost as this sweep.
            auto stable=order;
            std::stable_sort(stable.begin(),stable.end(),[&](int a,int b){
                if(band->at(a)<0)return false;
                return band->at(b)<0||band->at(a)<band->at(b);
            });
            if(roll?rollCost(stable)<rollCost(candidate):travel(stable)<travel(candidate))candidate=stable;
        }else if(roll){
            double saved=rewind(order)-rewind(candidate);
            if(saved<=1e-6||travel(candidate)-travel(order)>4*saved)return false;
        }else if(travel(candidate)>=travel(order))return false;
        order=candidate;return true;
    }
};

#include "smart_cut.inc"
#include "route_compare.inc"

struct Preview:QWidget {
    Plan &plan;
    const Plan original;
    Plan baseline;
    SmartCut audit;
    QCheckBox trim{"Cut shared edges once"};
    QSpinBox cutRate,travelRate,liftTime,turnTime;
    QDoubleSpinBox rewindLimit;
    QLabel tracking;
    bool blocked=false;
    QLabel savings,warning;
    void compare(){
        Motion before(baseline,passes.value()),after(plan,passes.value());
        auto duration=[&](const Motion &m){return m.seconds(cutRate.value(),travelRate.value(),liftTime.value(),turnTime.value());};
        blocked=rewindLimit.value()>0&&after.reverse>rewindLimit.value()+1e-7;
        tracking.setStyleSheet(blocked?"background:#ffebed;color:#99233e;padding:6px;font-weight:bold;":
                                         "background:#eaf1fa;color:#18364d;padding:6px;font-weight:bold;");
        tracking.setText(QString("%1Reverse feed %2 → %3 mm    /    Tool up %4 mm    /    Cutting %5 mm")
            .arg(blocked?"OUTPUT BLOCKED    /    ":"").arg(before.reverse,0,'f',2).arg(after.reverse,0,'f',2)
            .arg(after.upReverse,0,'f',2).arg(after.reverse-after.upReverse,0,'f',2));
        double delta=duration(before)-duration(after);
        savings.setText(QString("Cut %1 → %2 mm     Travel %3 → %4 mm     Estimate %5 → %6 s     %7 %8 s")
            .arg(before.cut,0,'f',1).arg(after.cut,0,'f',1).arg(before.travel,0,'f',1).arg(after.travel,0,'f',1)
            .arg(duration(before),0,'f',1).arg(duration(after),0,'f',1)
            .arg(delta<-.05?"Added":"Saved").arg(std::abs(delta),0,'f',1));
    }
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
    QCheckBox inspect{"Inspect path"};
    QGraphicsPathItem *design=nullptr,*travelLines=nullptr;
    QLabel legend;
    void showLegend(bool detail){
        travelLines->setVisible(!detail);
        legend.setText(detail?
            "<font color='#196cee'>Holder path</font> &nbsp; <font color='#a54c18'>Dashed design</font> &nbsp; Ring = entry":
            "<font color='#007975'>Art</font> &nbsp; <font color='#8556ba'>Weeding</font> &nbsp; <font color='#af652b'>Travel</font> &nbsp; <font color='#196cee'>Selected</font>");
    }
    QGraphicsEllipseItem *entry=nullptr;
    int inspectRow() const{return inspect.isChecked()?list.currentRow():-1;}
    void inspectPath(){
        pause();
        int row=inspectRow();
        showLegend(row>=0);
        entry->setVisible(row>=0);design->setVisible(row>=0);
        if(row>=0){
            auto &part=plan.paths[plan.order[row]];
            QPainterPath outline;
            if(!part.nominal.isEmpty())outline.addPolygon(part.nominal);
            design->setPath(outline);
            if(outline.isEmpty())legend.setText("<font color='#196cee'>Selected path</font> &nbsp; Ring = entry");
            entry->setPos(part.points.first());
            auto box=part.points.boundingRect();
            if(!outline.isEmpty())box|=outline.boundingRect();
            double pad=qMax(.5,.12*qMax(box.width(),box.height()));
            screen.fitInView(box.adjusted(-pad,-pad,pad,pad),Qt::KeepAspectRatio);
        }else screen.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
        slider.setValue(0);seek(0);
    }
    QSpinBox section;
    QVector<int> bands;
    QLabel stock;
    // Path geometry stays in sheet coordinates. Separate dwell and motion
    // intervals keep the simulated holder stationary at lifts and corners.
    QVector<double> arrivals,departures;
    QElapsedTimer playback;
    double startTick=0;
    void timing(){
        pause();
        arrivals.fill(0,route.size());departures.fill(0,route.size());
        int next=0;
        QPointF previous;
        for(int i=1;i<route.size();++i){
            bool up=next<starts.size()&&starts[next]==i;
            auto v=route[i]-route[i-1];
            double hold=0;
            if(up){
                ++next;previous={};hold=liftTime.value()/1000.;
            }else if(!v.isNull()){
                if(!previous.isNull()){
                    double cross=previous.x()*v.y()-previous.y()*v.x();
                    hold=std::atan2(std::abs(cross),QPointF::dotProduct(previous,v))*2/std::acos(-1.)*turnTime.value()/1000.;
                }
                previous=v;
            }
            departures[i]=arrivals[i-1]+hold;
            arrivals[i]=departures[i]+QLineF(route[i-1],route[i]).length()/(up?travelRate.value():cutRate.value());
        }
        if(head)seek(slider.value());
    }
    QPair<int,int> interval() const{
        int row=inspectRow();
        return {row<0?0:starts[row*passes.value()],
                row<0||row+1==plan.order.size()?route.size()-1:starts[(row+1)*passes.value()]-1};
    }
    double seconds() const{
        auto span=interval();
        return arrivals[span.second]-arrivals[span.first];
    }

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
        int row=inspectRow();
        auto span=interval();
        int first=span.first,last=span.second;
        double at=arrivals[first]+seconds()*tick/10000.;
        int i=tick>=10000?last+1:int(std::upper_bound(arrivals.cbegin()+first,arrivals.cbegin()+last+1,at)-arrivals.cbegin());
        if(i>last)head->setPos(route[last]);
        else if(at<=departures[i])head->setPos(route[i-1]);
        else head->setPos(QLineF(route[i-1],route[i]).pointAt((at-departures[i])/(arrivals[i]-departures[i])));
        int step=int(std::upper_bound(starts.cbegin(),starts.cend(),i)-starts.cbegin())-1;
        if(i>last)step=row<0?starts.size()-1:(row+1)*passes.value()-1;
        bool up=i<=last&&i==starts[step];
        auto action=i>last?"Complete":at<departures[i]?(up?"Lift":"Turn"):up?"Travel":"Cut";
        position.setText((row>=0?QString("DETAIL    /    "):QString())+QString("%1%    /    %2    /    Path %3 of %4    /    Pass %5 of %6    /    X %7   Y %8 mm")
            .arg(tick/100.,0,'f',1).arg(action).arg(1+step/passes.value()).arg(plan.order.size())
            .arg(1+step%passes.value()).arg(passes.value()).arg(head->pos().x(),0,'f',2).arg(plan.height-head->pos().y(),0,'f',2)
            +QString("    /    %1 s").arg(at-arrivals[first],0,'f',2));
    }
    void rebuild(int row=-1){
        pause();QSignalBlocker blockSlider(slider);slider.setValue(0);
        QSignalBlocker block(list);
        list.clear();scene.clear();scene.addRect(scene.sceneRect(),QPen(Qt::gray,0));
        route.clear();starts.clear();
        route<<QPointF(0,plan.height);
        double reach=0;
        QSet<int> used;
        for(int i:plan.order){
            reach=qMax(reach,plan.reach(i));
            if(!bands.isEmpty()&&bands[i]>=0)used.insert(bands[i]);
        }
        double width=scene.sceneRect().width();
        stock.setText(QString("Roll from origin    %1 mm    /    %2 m²").arg(reach,0,'f',2).arg(width*reach/1e6,0,'f',4)
            +(used.isEmpty()?QString():QString("    /    %1 sections").arg(used.size())));
        for(int band:used){
            double bottom=plan.height-band*section.value();
            double top=qMax(0.,bottom-section.value());
            auto *zone=scene.addRect(0,top,width,bottom-top,QPen(QColor("#a5bfce"),0,Qt::DashLine),
                                     QBrush(QColor(band%2?"#eef6fb":"#f2faf7")));
            zone->setZValue(-1);
        }
        QPainterPath travel,cut,weed;

        for(int i:plan.order){
            auto &path=plan.paths[i];
            QString group=bands.isEmpty()?QString():bands[i]<0?QString("Finish   "):QString("S%1   ").arg(bands[i]+1);
            list.addItem(group+QString("%1   %2  #%3").arg(list.count()+1).arg(path.kind).arg(i+1));
            (path.kind=="Art"?cut:weed).addPolygon(path.points);
            for(int pass=0;pass<passes.value();++pass){
                starts<<route.size();
                travel.moveTo(route.last());travel.lineTo(path.points.first());
                route+=path.points;
            }
        }
        travelLines=scene.addPath(travel,QPen(QColor("#c88245"),0,Qt::DashLine));
        showLegend(false);
        scene.addPath(cut,QPen(QColor("#007975"),0));
        scene.addPath(weed,QPen(QColor("#8556ba"),0));
        focusPath=scene.addPath(QPainterPath(),QPen(QColor("#196cee"),2));
        auto pen=focusPath->pen();pen.setCosmetic(true);focusPath->setPen(pen);
        if(audit.affected&&!trim.isChecked()){
            QPen mark(QColor("#e13356"),3.5);mark.setCosmetic(true);
            scene.addPath(audit.marks,mark);
        }
        QPen nominalPen(QColor("#cd622b"),2,Qt::DashLine);nominalPen.setCosmetic(true);
        design=scene.addPath(QPainterPath(),nominalPen);design->hide();
        entry=scene.addEllipse(-7,-7,14,14,QPen(QColor("#19334c"),2),Qt::NoBrush);
        entry->setFlag(QGraphicsItem::ItemIgnoresTransformations);entry->hide();
        list.setCurrentRow(inspect.isChecked()?qMax(0,row):row);highlight();
        head=scene.addEllipse(-5,-5,10,10,QPen(Qt::white,0),QBrush(QColor("#e04036")));
        head->setFlag(QGraphicsItem::ItemIgnoresTransformations);
        timing();if(inspect.isChecked())inspectPath();else seek(0);
        compare();
        stats.setText(QString("%1 paths   /   %2 knife lifts").arg(plan.order.size()).arg(plan.order.size()*passes.value()));
    }
    Preview(Plan &p,double width,bool fixed,bool protectedJob=false):plan(p),original(p),baseline(p),audit(p){
        std::sort(baseline.order.begin(),baseline.order.end());
        setStyleSheet("QListWidget {background:#f4f8fb;border:1px solid #ccd9e5;}"
            "QListWidget::item {padding:5px 8px;} QListWidget::item:selected {background:#216b9f;color:white;}"
            "QPushButton {padding:4px 9px;} QLabel {color:#204566;}");
        play.setStyleSheet("background:#087870;color:white;font-weight:bold;border-radius:3px;min-width:60px;");
        stats.setStyleSheet("font-weight:bold;color:#12615f;");
        auto *layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);
        protectedJob=protectedJob||audit.compensated;
        auto *rates=new QHBoxLayout;
        auto rate=[&](QSpinBox &box,QString label,int value,int minimum,QString suffix){
            box.setRange(minimum,5000);box.setValue(value);box.setSuffix(suffix);
            rates->addWidget(new QLabel(label));rates->addWidget(&box);
            connect(&box,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{timing();compare();});
        };
        rate(cutRate,"Cut",100,1," mm/s");rate(travelRate,"Travel",300,1," mm/s");rate(liftTime,"Lift cycle",150,0," ms");
        rate(turnTime,"90° turn",15,0," ms");
        turnTime.setToolTip("Estimated delay per 90 degrees of tool-down direction change. Set zero for distance-only timing.");
        rates->addStretch();rates->addWidget(new QLabel("Estimate only"));
        layout->addLayout(rates);
        if(fixed)for(int i=0;i<rates->count();++i)if(auto *w=rates->itemAt(i)->widget())w->hide();
        if(audit.affected&&!fixed){
            auto *review=new QHBoxLayout;layout->addLayout(review);
            warning.setStyleSheet("background:#ffebed;color:#99233e;padding:5px;");
            review->addWidget(&warning,1);review->addWidget(&trim);
            trim.setEnabled(!protectedJob&&audit.reduced.points<=500000&&!audit.reduced.order.isEmpty());
            warning.setText(QString("Red edges repeat %1 mm per pass. %2").arg(audit.repeated,0,'f',2)
                .arg(protectedJob?"Removal locked for offset or overcut.":trim.isEnabled()?"Removal may open contours.":"Removal exceeds job limits."));
            trim.setToolTip("Rebuilds artwork paths and resets manual ordering. Review the result before cutting.");
        }
        auto *body=new QHBoxLayout;layout->addLayout(body,1);
        scene.setSceneRect(0,0,width,p.height);
        screen.setRenderHint(QPainter::Antialiasing);
        body->addWidget(&screen,1);
        auto *side=new QVBoxLayout;body->addLayout(side);
        side->addWidget(new QLabel("CUT SEQUENCE"));
        list.setFixedWidth(205);list.setUniformItemSizes(true);
        side->addWidget(&list,1);
        connect(&list,&QListWidget::currentRowChanged,this,[this]{highlight();if(inspect.isChecked())inspectPath();});
        inspect.setObjectName("inspectPath");
        inspect.setToolTip("Magnify the selected path. Dashed orange shows the design, blue the holder path and the ring the entry point.");
        side->addWidget(&inspect);
        connect(&inspect,&QCheckBox::toggled,this,[this](bool on){
            if(on&&list.currentRow()<0)list.setCurrentRow(0);
            else inspectPath();
        });
        passes.setRange(1,qMin(8,500000/p.points));passes.setPrefix("Passes per path   ");
        if(!fixed){
            auto *buttons=new QHBoxLayout;side->addLayout(buttons);
            for(int delta:{-1,1}){
                auto *button=new QPushButton(delta<0?"Move up":"Move down");buttons->addWidget(button);
                connect(button,&QPushButton::clicked,this,[this,delta]{
                    int row=list.currentRow(),to=row+delta;
                    if(row<0||to<0||to>=plan.order.size())return;
                    if(!plan.canSwap(row,to)){
                        status.setText("Order locked for overlapping artwork and finishing cuts.");return;
                    }
                    bands.clear();plan.order.swapItemsAt(row,to);rebuild(to);
                    status.setText("Manual order. Check inner cuts before outer cuts.");
                });
            }
            auto *routes=new QPushButton("Compare routes...");
            routes->setObjectName("compareRoutes");
            routes->setEnabled(plan.paths.size()<=2000);
            routes->setToolTip("Compare travel, reverse feed and estimated time for up to 2,000 paths.");
            routes->setStyleSheet("QPushButton:enabled{background:#19334c;color:white;font-weight:bold;}");
            side->addWidget(routes);
            connect(routes,&QPushButton::clicked,this,[this]{
                pause();
                RouteOptions options(plan,bands,section.value(),passes.value(),cutRate.value(),travelRate.value(),
                                     liftTime.value(),turnTime.value(),rewindLimit.value());
                if(options.rows.isEmpty())return;
                RouteDialog review(options,rewindLimit.value(),passes.value(),this);
                if(review.exec()!=QDialog::Accepted||!review.apply.isEnabled())return;
                const auto &row=options.rows[review.table.currentRow()];
                plan.order=row.order;bands=row.bands;rebuild();
                status.setText(row.name+" applied. Review the sequence before sending.");
            });
            auto *opt=new QPushButton("Reduce travel");side->addWidget(opt);
            opt->setEnabled(p.paths.size()<=2000);
            opt->setToolTip("Up to 2,000 paths. Preserves overlapping contour order.");
            connect(opt,&QPushButton::clicked,this,[this]{
                bands.clear();bool changed=plan.optimize();rebuild();
                status.setText(changed?"Shorter route applied.":"No shorter safe route found.");
            });
            auto *feed=new QPushButton("Reduce reverse feed");side->addWidget(feed);
            feed->setEnabled(plan.paths.size()<=2000);feed->setObjectName("reduceRewind");
            feed->setToolTip("Prioritize forward progression. Can add sideways travel. Review the new estimate.");
            connect(feed,&QPushButton::clicked,this,[this]{
                bands.clear();bool changed=plan.optimize(true);rebuild();
                status.setText(changed?"Less reverse feed. Check travel and time.":"No better feed order found.");
            });
            auto *sections=new QHBoxLayout;side->addLayout(sections);
            auto *group=new QPushButton("Sections");group->setObjectName("sectionOrder");
            group->setStyleSheet("QPushButton{background:#087870;color:white;font-weight:bold;border-radius:3px;}QPushButton:disabled{background:#7a8b97;}");
            group->setEnabled(p.paths.size()<=2000);
            section.setRange(10,50000);section.setValue(250);section.setSuffix(" mm");section.setKeyboardTracking(false);
            section.setToolTip("Section length from the feed origin. Whole contours stay together. No physical stops.");
            group->setToolTip("Order up to 2,000 paths by feed section. May increase travel. Review the estimate.");
            sections->addWidget(group);sections->addWidget(&section,1);
            connect(group,&QPushButton::clicked,this,[this]{
                bands=plan.bySection(section.value());rebuild();
                status.setText(bands.isEmpty()?"Section ordering unavailable.":"Whole paths by feed section. Continuous output. Finishing paths last.");
            });
            connect(&section,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{
                if(bands.isEmpty())return;
                bands.clear();rebuild();status.setText("Order retained. Click Sections to apply the new length.");
            });
            auto *reset=new QPushButton("Reset order");side->addWidget(reset);
            connect(reset,&QPushButton::clicked,this,[this]{
                bands.clear();std::sort(plan.order.begin(),plan.order.end());rebuild();status.clear();
            });
            if(audit.affected)connect(&trim,&QCheckBox::toggled,this,[this,opt,feed,group,routes](bool on){
                bands.clear();plan=on?audit.reduced:original;
                opt->setEnabled(plan.paths.size()<=2000);feed->setEnabled(opt->isEnabled());group->setEnabled(opt->isEnabled());routes->setEnabled(opt->isEnabled());
                status.clear();rebuild();
                warning.setStyleSheet(on?"background:#e1f5f1;color:#08584e;padding:5px;":"background:#ffebed;color:#99233e;padding:5px;");
                warning.setText(on?QString("Removed %1 mm per pass. Review open ends before cutting.").arg(audit.repeated,0,'f',2):
                    QString("Red edges repeat %1 mm per pass. Removal may open contours.").arg(audit.repeated,0,'f',2));

            });
            side->addWidget(&passes);
            connect(&passes,QOverload<int>::of(&QSpinBox::valueChanged),this,[this,protectedJob]{
                trim.setEnabled(!protectedJob&&!audit.reduced.order.isEmpty()&&audit.reduced.points*passes.value()<=500000);
                rebuild(list.currentRow());
            });
        }
        if(!fixed){
            rewindLimit.setRange(0,1000000);rewindLimit.setSuffix(" mm");rewindLimit.setSpecialValueText("Off");
            rewindLimit.setToolTip("Maximum cumulative reverse Y movement across the entire preview, including every pass.");
            rewindLimit.setKeyboardTracking(false);
            auto *limits=new QHBoxLayout;limits->addWidget(&tracking,1);limits->addWidget(new QLabel("Reverse limit"));
            limits->addWidget(&rewindLimit);layout->addLayout(limits);
            connect(&rewindLimit,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{compare();});
            savings.setStyleSheet("background:#e1f5f1;color:#08584e;padding:6px;font-weight:bold;");
            layout->addWidget(&savings);
        }
        auto *summary=new QHBoxLayout;
        summary->addWidget(&stats);summary->addStretch();summary->addWidget(&stock);summary->addStretch();
        legend.setMinimumWidth(315);
        summary->addWidget(&legend);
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
            double scale=.5*(1<<speed.currentIndex());
            double ticks=playback.elapsed()*10.*scale/qMax(.000001,seconds());
            slider.setValue(int(qMin(10000.,startTick+ticks)));
            if(slider.value()==slider.maximum())pause();
        });
        connect(&speed,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{
            if(clock.isActive()){startTick=slider.value();playback.restart();}
        });
        connect(&play,&QPushButton::clicked,this,[this]{
            if(clock.isActive())return pause();
            if(slider.value()==slider.maximum())slider.setValue(0);
            startTick=slider.value();playback.start();
            play.setText("Pause");clock.start(25);
        });
        rebuild();
    }
};
}
