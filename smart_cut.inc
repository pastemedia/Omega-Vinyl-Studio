// Included inside namespace cutting, after Plan. Compare integer HP-GL
// coordinates, so neither a near miss nor a crossing counts as a shared cut.
struct SmartCut {
    using Key=std::tuple<int,int,qint64>;
    using Ranges=std::map<int,int>;
    QPainterPath marks;
    double repeated=0;
    int affected=0;
    bool compensated=false;
    Plan reduced;
    explicit SmartCut(const Plan &source):reduced(source){
        std::map<Key,Ranges> lines;
        reduced.paths.clear();reduced.order.clear();reduced.points=0;
        auto append=[&](const Path &part){
            reduced.order<<reduced.paths.size();reduced.paths<<part;reduced.points+=part.points.size();
        };
        for(const auto &path:source.paths){
            if(path.kind!="Art"){append(path);continue;}
            const auto &geometry=path.nominal.isEmpty()?path.points:path.nominal;
            compensated|=!path.nominal.isEmpty();
            QVector<QPolygonF> runs;
            bool changed=false;
            auto device=[&](QPointF p){return QPoint(qRound(p.x()*40),qRound((source.height-p.y())*40));};
            auto scene=[&](QPoint p){return QPointF(p.x()/40.,source.height-p.y()/40.);};
            for(int i=1;i<geometry.size();++i){
                QPoint a=device(geometry[i-1]),b=device(geometry[i]);
                if(a==b)continue;
                QPoint delta=b-a;
                int divisor=std::gcd(delta.x(),delta.y());
                int dx=delta.x()/divisor,dy=delta.y()/divisor;
                if(dx<0||(!dx&&dy<0)){dx=-dx;dy=-dy;}
                Key key{dx,dy,qint64(dx)*a.y()-qint64(dy)*a.x()};
                auto &covered=lines[key];
                int start=dx?a.x():a.y(),end=dx?b.x():b.y();
                int lo=qMin(start,end),hi=qMax(start,end),cursor=lo;
                auto point=[&](int t){
                    int steps=(t-start)/(dx?dx:dy);
                    return scene(a+QPoint(dx*steps,dy*steps));
                };
                auto it=covered.lower_bound(lo);
                if(it!=covered.begin()&&std::prev(it)->second>=lo)--it;
                QVector<QPair<int,int>> pieces;
                int left=lo,right=hi;
                while(it!=covered.end()&&it->first<=hi){
                    int l=qMax(lo,it->first),r=qMin(hi,it->second);
                    if(r>l){
                        if(cursor<l)pieces.append({cursor,l});
                        auto from=point(l),to=point(r);
                        marks.moveTo(from);marks.lineTo(to);
                        repeated+=QLineF(from,to).length();
                        cursor=r;changed=true;
                    }
                    left=qMin(left,it->first);right=qMax(right,it->second);
                    it=covered.erase(it);
                }
                covered.emplace(left,right);
                if(cursor<hi)pieces.append({cursor,hi});
                if(start>end)std::reverse(pieces.begin(),pieces.end());
                for(auto piece:pieces){
                    if(start>end)std::swap(piece.first,piece.second);
                    auto from=point(piece.first),to=point(piece.second);
                    if(runs.isEmpty()||runs.last().last()!=from)runs.append(QPolygonF()<<from);
                    runs.last()<<to;
                }
            }
            if(changed)++affected;
            if(!changed||compensated){append(path);continue;}
            // A clipped loop can straddle its original start point.
            if(runs.size()>1&&runs.first().first()==runs.last().last()){
                auto tail=runs.takeLast();tail.removeLast();tail+=runs.first();runs.first()=tail;
            }
            for(const auto &run:runs){
                Path part;part.kind=path.kind;part.box=path.box;part.points=run;
                for(int i=0;i<run.size();++i){
                    auto pt=device(run[i]);
                    part.code+=(i?"PD":"PU")+QByteArray::number(pt.x())+","+QByteArray::number(pt.y())+";";
                }
                part.code+="PU;";append(part);
            }
        }
    }
};

struct Motion {
    double cut=0,travel=0,reverse=0,upReverse=0,turns=0;
    int lifts=0;
    Motion(const Plan &plan,int passes){
        travel=plan.travel(plan.order);
        upReverse=plan.rewind(plan.order);
        for(const auto &path:plan.paths){
            QPointF prev;
            for(int i=1;i<path.points.size();++i){
                auto v=path.points[i]-path.points[i-1];
                if(v.isNull())continue;
                cut+=passes*QLineF(QPointF(),v).length();
                reverse+=passes*qMax(0.,v.y());
                if(!prev.isNull()){
                    double cross=prev.x()*v.y()-prev.y()*v.x();
                    turns+=passes*std::atan2(std::abs(cross),QPointF::dotProduct(prev,v))/(std::acos(-1.)/2);
                }
                prev=v;
            }
            upReverse+=(passes-1)*qMax(0.,path.points.first().y()-path.points.last().y());
            travel+=(passes-1)*QLineF(path.points.last(),path.points.first()).length();
            lifts+=passes;
        }
        reverse+=upReverse;
    }
    double seconds(int down,int up,int liftMs,int turnMs=0)const{
        return cut/down+travel/up+(lifts*double(liftMs)+turns*turnMs)/1000.;
    }
};
