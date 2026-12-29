#pragma once
#include <bitset>
#include <QtWidgets>
#include <algorithm>
#include <cmath>

namespace material {
struct Part { QPainterPath path; QColor colour; bool stroke=false; };
using Art=QVector<Part>;
struct Sheet {
    Art art;
    QVector<QRectF> boxes;
    QString label;
    double length=0;
};
enum Mode { Copies, Objects, Tiles, Contours };
struct Settings {
    double width=610,height=420,margin=5,gap=5,overlap=10;
    int copies=1;
    Mode mode=Copies;
    bool rotate=true,mirror=false;
};
struct Plan {
    QVector<Sheet> sheets;
    QString error;
    int rotations=0;
    double baseline=0,stockWidth=0,rowLength=0;
    bool shelfFallback=false;
    double length() const{
        double sum=0;
        for(const auto &sheet:sheets)sum+=sheet.length;
        return sum;
    }
    double occupied() const{
        double area=0;
        for(const auto &sheet:sheets)for(auto b:sheet.boxes)area+=b.width()*b.height();
        return area;
    }
};
inline QRectF bounds(const Art &art){
    QRectF box;
    for(const auto &part:art)box|=part.path.boundingRect();
    return box;
}
inline double roundUp(double mm){return std::ceil(mm*40-1e-7)/40;}
inline Art transformed(const Art &art,QRectF box,bool mirror,bool rotate,QPointF origin){
    QTransform t;
    t.translate(origin.x(),origin.y());
    if(rotate){t.translate(box.height(),0);t.rotate(90);}
    if(mirror){t.translate(box.width(),0);t.scale(-1,1);}
    t.translate(-box.x(),-box.y());
    Art result;
    for(const auto &part:art)result.append(Part{t.map(part.path),part.colour,part.stroke});
    return result;
}

// Clip open strokes as segments, never by closing the gap between their ends.
inline bool clipLine(QPointF &a,QPointF &b,const QRectF &box){
    double lo=0,hi=1;
    auto trim=[&](double start,double delta,double low,double high){
        if(qFuzzyIsNull(delta))return start>=low&&start<=high;
        double u=(low-start)/delta,v=(high-start)/delta;
        if(u>v)std::swap(u,v);
        lo=qMax(lo,u);hi=qMin(hi,v);
        return lo<hi;
    };
    QPointF d=b-a;
    if(!trim(a.x(),d.x(),box.left(),box.right())||!trim(a.y(),d.y(),box.top(),box.bottom()))return false;
    b=a+d*hi;a+=d*lo;
    return a!=b;
}
inline QPainterPath clip(const QPainterPath &source,QRectF box){
    auto b=source.boundingRect();
    if(b.left()>box.right()||b.right()<box.left()||b.top()>box.bottom()||b.bottom()<box.top())return {};
    if(box.contains(b))return source;
    QPainterPath closed,open,mask;
    mask.addRect(box);closed.setFillRule(source.fillRule());
    for(auto poly:source.toSubpathPolygons(QTransform::fromScale(20,20))){
        for(auto &pt:poly)pt/=20;
        if(poly.isClosed()){closed.addPolygon(poly);closed.closeSubpath();continue;}
        bool connect=false;
        for(int k=1;k<poly.size();k++){
            auto a=poly[k-1],end=poly[k];
            if(!clipLine(a,end,box)){connect=false;continue;}
            if(!connect||open.currentPosition()!=a)open.moveTo(a);
            open.lineTo(end);connect=true;
        }
    }
    auto result=closed.intersected(mask);
    result.addPath(open);
    return result;
}
inline Plan tiles(const Art &art,const Settings &s){
    Plan plan;
    const double w=s.width-2*s.margin,h=s.height-2*s.margin;
    if(s.overlap<0||s.overlap>=qMin(w,h)){
        plan.error="Overlap must be smaller than both usable panel dimensions.";return plan;
    }
    QRectF box=bounds(art);
    double dx=w-s.overlap,dy=h-s.overlap;
    auto count=[&](double size,double maxSize,double stride){
        return 1+int(qMin(501.,std::ceil(qMax(0.,size-maxSize-1e-7)/stride)));
    };
    int cols=count(box.width(),w,dx),rows=count(box.height(),h,dy);
    if(cols*rows*s.copies>500){plan.error="More than 500 panels. Reduce overlap or copies.";return plan;}
    Art source=transformed(art,box,s.mirror,false,{});
    for(int row=0;row<rows;row++)for(int col=0;col<cols;col++){
        QRectF tile(col*dx,row*dy,qMin(w,box.width()-col*dx),qMin(h,box.height()-row*dy));
        Sheet sheet;
        for(const auto &part:source){
            auto path=clip(part.path,tile);
            if(path.isEmpty())continue;
            path.translate(QPointF(s.margin,s.margin)-tile.topLeft());
            sheet.art.append(Part{path,part.colour,part.stroke});
        }
        if(sheet.art.isEmpty())continue;
        sheet.boxes<<QRectF(QPointF(s.margin,s.margin),tile.size());
        sheet.length=roundUp(tile.height()+2*s.margin);
        sheet.label=QString("R%1 C%2   |   X %3   Y %4 mm").arg(row+1).arg(col+1)
            .arg(tile.x(),0,'f',2).arg(tile.y(),0,'f',2);
        plan.sheets<<sheet;
    }
    auto original=plan.sheets;
    for(int copy=1;copy<s.copies;copy++)plan.sheets+=original;
    return plan;
}

struct Unit {Art art;QRectF box;};
struct Row { int sheet;double x,y,height; };
struct Placement {int unit,sheet;QPointF origin;bool rotated;};
struct Pack {
    QVector<double> lengths;
    QVector<Placement> placements;
    double total=0;
};
// First-fit shelves reuse space in existing rows before consuming roll length.
// Try unrotated, rotated and mixed layouts and keep the shortest feasible roll.
inline Pack pack(const QVector<Unit> &units,const Settings &s,int strategy){
    Pack result;
    QVector<Row> rows;
    const double w=s.width-2*s.margin,h=s.height-2*s.margin;
    for(int index=0;index<units.size();index++){
        for(int copy=0;copy<s.copies;copy++){
            QSizeF size=units[index].box.size();
            double best=1e100,bw=0,bh=0;
            int chosen=-1;
            bool rotated=false;
            for(int turn=0;turn<=1;turn++){
                if(strategy<2&&strategy!=turn)continue;
                double a=roundUp(turn?size.height():size.width());
                double b=roundUp(turn?size.width():size.height());
                if(a>w+1e-7||b>h+1e-7)continue;
                auto offer=[&](int row,double score){
                    if(score<best){chosen=row;best=score;bw=a;bh=b;rotated=turn;}
                };
                for(int r=0;r<rows.size();r++){
                    auto &shelf=rows[r];
                    if(b<=shelf.height+1e-7&&shelf.x+a<=w+1e-7)
                        offer(r,(shelf.height-b)*w+w-shelf.x-a);
                }
                bool fits=false;
                for(int k=0;k<result.lengths.size();k++){
                    if(result.lengths[k]+s.gap+b<=h+1e-7){
                        offer(-2-k,1e10+b);fits=true;break;
                    }
                }
                if(!fits)offer(-1,2e10+b);
            }
            if(best==1e100)return {};
            if(chosen<0){
                int sheet=chosen==-1?result.lengths.size():-chosen-2;
                double y=0;
                if(chosen==-1)result.lengths<<0.;
                else y=result.lengths[sheet]+s.gap;
                result.lengths[sheet]=y+bh;
                chosen=rows.size();rows.append(Row{sheet,0,y,bh});
            }
            auto &shelf=rows[chosen];
            QPointF pos(s.margin+shelf.x,s.margin+shelf.y);
            result.placements.append(Placement{index,shelf.sheet,pos,rotated});
            shelf.x+=bw+s.gap;
        }
    }
    for(double &length:result.lengths){length=roundUp(length+2*s.margin);result.total+=length;}
    return result;
}
#include "roll_rows.inc"
#include "gap_pack.inc"
inline Plan nest(QVector<Unit> units,const Settings &s){
    Plan plan;
    std::stable_sort(units.begin(),units.end(),[](const Unit &a,const Unit &b){
        return qMax(a.box.width(),a.box.height())>qMax(b.box.width(),b.box.height());
    });
    auto best=pack(units,s,0);
    if(s.mode==Copies&&units.size()==1){
        plan.baseline=best.total;
        auto rows=rollRows(units.first().box.size(),s);
        if(!rows.placements.isEmpty()&&(best.placements.isEmpty()||rows.total<best.total-1e-7))best=rows;
    }
    if(s.rotate)for(int strategy:{1,2}){
        auto option=pack(units,s,strategy);
        if(!option.placements.isEmpty()&&(best.placements.isEmpty()||option.total<best.total))best=option;
    }
    if((s.mode==Objects||s.mode==Copies)&&!best.placements.isEmpty()){
        plan.rowLength=best.total;
        for(bool vertical:{true,false}){
            auto option=gapPack(units,s,vertical);
            if(option.placements.size()==best.placements.size()&&option.lengths.size()<=best.lengths.size()&&
               option.total<best.total-1e-7)best=option;
        }
    }
    if(best.placements.isEmpty()){plan.error="A piece exceeds the usable area. Try rotation or panel tiling.";return plan;}
    for(double length:best.lengths){
        Sheet sheet;sheet.length=length;sheet.label=QString("Sheet %1").arg(plan.sheets.size()+1);
        plan.sheets<<sheet;
    }
    for(const auto &place:best.placements){
        auto &sheet=plan.sheets[place.sheet];
        const auto &unit=units[place.unit];
        auto placed=transformed(unit.art,unit.box,s.mirror,place.rotated,place.origin);
        sheet.boxes<<bounds(placed);
        sheet.art+=placed;
        if(place.rotated)++plan.rotations;
    }
    return plan;
}
#include "contour_pack.inc"
inline Plan make(const Art &art,Settings s){
    Plan plan;
    if(art.isEmpty()){plan.error="No visible artwork.";return plan;}
    s.width=std::floor(s.width*40)/40;s.height=std::floor(s.height*40)/40;
    s.margin=roundUp(s.margin);s.gap=roundUp(s.gap);
    if(s.margin<0||s.gap<0||2*s.margin>=qMin(s.width,s.height)||s.copies<1||s.copies>500){
        plan.error="Check material, margins and copies.";return plan;
    }
    qint64 nodes=0;
    for(auto &part:art)nodes+=part.path.elementCount();
    if(nodes*s.copies>500000||art.size()*s.copies>20000){
        plan.error="Split the job or reduce copies.";return plan;
    }
    if(s.mode==Tiles){
        plan=tiles(art,s);
        if(plan.sheets.isEmpty()&&plan.error.isEmpty())plan.error="No paths in panels.";
        return plan;
    }
    QVector<Unit> units;
    if(s.mode==Objects||s.mode==Contours){
        for(const auto &part:art)units.append(Unit{Art{part},part.path.boundingRect()});
    }else units.append(Unit{art,bounds(art)});
    if(units.size()*s.copies>2000){plan.error="Limit nesting to 2000 pieces.";return plan;}
    for(auto &unit:units)if(unit.box.isEmpty()){
        plan.error="A piece has zero width or height. Use grouped copies or tile the design.";return plan;
    }
    if(s.mode==Contours){
        plan=contourPack(units,s);
        plan.stockWidth=s.width;
        return plan;
    }
    return nest(units,s);
}
} // namespace material
