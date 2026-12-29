// Try both guillotine splits. Each unused rectangle belongs to one sheet and
// excludes the gap next to every placed piece, including rotated copies.
inline Pack gapPack(const QVector<Unit> &units,const Settings &s,bool vertical){
    struct Space {int sheet;QRectF box;};
    QVector<Space> spaces;
    Pack out;
    const QRectF empty(s.margin,s.margin,s.width-2*s.margin,s.height-2*s.margin);
    for(int i=0;i<units.size();++i){
        const double w=roundUp(units[i].box.width()),h=roundUp(units[i].box.height());
        for(int copy=0;copy<s.copies;++copy){
            int pick=-1;
            double extra=1e100,waste=1e100;
            bool rotated=false;
            QSizeF chosen;
            for(int j=0;j<=spaces.size();++j){
                bool fresh=j==spaces.size();
                if(fresh&&pick>=0)break;
                auto box=fresh?empty:spaces[j].box;
                for(int turn=0;turn<=(s.rotate?1:0);++turn){
                    QSizeF size=turn?QSizeF(h,w):QSizeF(w,h);
                    if(size.width()>box.width()+1e-7||size.height()>box.height()+1e-7)continue;
                    double end=box.top()+size.height()+s.margin;
                    double added=fresh?end:qMax(0.,end-out.lengths[spaces[j].sheet]);
                    double unused=box.width()*box.height()-w*h;
                    if(added<extra-1e-7||(qAbs(added-extra)<1e-7&&unused<waste)){
                        pick=j;extra=added;waste=unused;rotated=turn;chosen=size;
                    }
                }
            }
            if(pick<0)return {};
            if(pick==spaces.size()){
                spaces.append(Space{out.lengths.size(),empty});out.lengths<<0.;
            }
            auto free=spaces.takeAt(pick);
            auto b=free.box;
            out.placements.append(Placement{i,free.sheet,b.topLeft(),rotated});
            auto &length=out.lengths[free.sheet];
            length=qMax(length,b.top()+chosen.height()+s.margin);
            double x=b.left()+chosen.width()+s.gap,y=b.top()+chosen.height()+s.gap;
            if(x<b.right())spaces.append(Space{free.sheet,{x,b.top(),b.right()-x,vertical?b.height():chosen.height()}});
            if(y<b.bottom())spaces.append(Space{free.sheet,{b.left(),y,vertical?chosen.width():b.width(),b.bottom()-y}});
        }
    }
    for(auto &length:out.lengths){length=roundUp(length);out.total+=length;}
    return out;
}
