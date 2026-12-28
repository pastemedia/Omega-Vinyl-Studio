// Conservative occupancy grid. Each marked cell covers the outline and half
// the requested spacing. Only the original vector paths go to the plotter.
using MaskRow=std::bitset<128>;
struct Footprint {
    Part part;
    QSizeF size;
    QVector<MaskRow> rows;
    int turn;
};
inline Footprint footprint(const Part &part,int turn,bool mirror,double pitch,double pad){
    QTransform t;
    t.rotate(90*turn);
    if(mirror)t.scale(-1,1);
    auto path=t.map(part.path);
    auto box=path.boundingRect();
    path.translate(-box.topLeft());
    Footprint f{{path,part.colour,part.stroke},box.size(),{},turn};
    bool solid=part.stroke;
    for(auto p:path.toSubpathPolygons())if(!p.isClosed())solid=true;
    int cols=int(std::ceil((box.width()+2*pad)/pitch));
    int rows=int(std::ceil((box.height()+2*pad)/pitch));
    f.rows.resize(rows);
    for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
        QRectF cell(x*pitch-2*pad,y*pitch-2*pad,pitch+2*pad,pitch+2*pad);
        if(solid||path.intersects(cell))f.rows[y].set(x);
    }
    return f;
}
inline Plan contourPack(QVector<Unit> units,const Settings &s){
    Plan result;
    if(units.size()*s.copies>200){
        result.error="Limit contour nesting to 200 pieces or use rectangular nesting.";return result;
    }
    auto fallback=nest(units,s);
    if(!fallback.error.isEmpty())return fallback;
    fallback.shelfFallback=true;
    fallback.baseline=result.baseline=fallback.length();
    std::stable_sort(units.begin(),units.end(),[](const Unit &a,const Unit &b){
        return a.box.width()*a.box.height()>b.box.width()*b.box.height();
    });
    const double w=s.width-2*s.margin,h=s.height-2*s.margin;
    const double pad=s.gap/2,pitch=roundUp(qMax(w+s.gap,h+s.gap)/96);
    QVector<QVector<MaskRow>> masks;
    // Bound synchronous work for complex imports and deep multi-sheet jobs.
    qint64 budget=80000000;
    for(auto &u:units){
        QVector<Footprint> variants;
        for(int k=0;k<(s.rotate?4:1);++k){
            auto size=k%2?u.box.size().transposed():u.box.size();
            if(size.width()>w+1e-7||size.height()>h+1e-7)continue;
            budget-=qint64(u.art.first().path.elementCount())*
                int(std::ceil((size.width()+s.gap)/pitch))*int(std::ceil((size.height()+s.gap)/pitch));
            if(budget<0)return fallback;
            variants<<footprint(u.art.first(),k,s.mirror,pitch,pad);
        }
        if(variants.isEmpty())return fallback;
        for(int copy=0;copy<s.copies;++copy){
            int best=-1,page=0,bx=0,by=0;
            double bottom=1e100;
            for(int i=0;i<=masks.size()&&best<0;++i){
                for(int v=0;v<variants.size();++v){
                    const auto &f=variants[v];
                    for(int y=0;y*pitch+f.size.height()<=qMin(h,bottom)+1e-7;++y){
                        bool found=false;
                        for(int x=0;x*pitch+f.size.width()<=w+1e-7;++x){
                            if((budget-=f.rows.size())<0)return fallback;
                            bool clear=true;
                            if(i<masks.size())for(int j=0;j<f.rows.size();++j)
                                if(((f.rows[j]<<x)&masks[i][y+j]).any()){clear=false;break;}
                            if(!clear)continue;
                            double edge=y*pitch+f.size.height();
                            if(edge<bottom-1e-7||(edge<=bottom+1e-7&&x<bx)){
                                best=v;page=i;bx=x;by=y;bottom=edge;
                            }
                            found=true;break;
                        }
                        if(found)break;
                    }
                }
            }
            if(best<0)return fallback;
            if(page==masks.size()){
                masks.append(QVector<MaskRow>(128));
                Sheet sheet;sheet.label=QString("Sheet %1").arg(page+1);result.sheets<<sheet;
            }
            auto &sheet=result.sheets[page];
            auto &f=variants[best];
            for(int j=0;j<f.rows.size();++j)masks[page][by+j]|=f.rows[j]<<bx;
            auto part=f.part;
            part.path.translate(s.margin+bx*pitch,s.margin+by*pitch);
            sheet.art<<part;sheet.boxes<<part.path.boundingRect();
            sheet.length=qMax(sheet.length,roundUp(bottom+2*s.margin));
            if(f.turn)++result.rotations;
        }
    }
    if(result.length()>=fallback.length()&&result.sheets.size()>=fallback.sheets.size())return fallback;
    if(result.sheets.size()>fallback.sheets.size()||result.length()>fallback.length())return fallback;
    return result;
}
