#pragma once
#include "material.h"
#include "vector_edit.h"

namespace vinyl {
using Path=QPainterPath;
struct Layer {
    QColor colour;
    Path shape;
    bool weed=true;
    double pad=3;
    int original=0;
};
using Layers=QVector<Layer>;
struct Settings {
    double width=610,height=420,gap=5,margin=5,markSize=6,overlap=0;
    double scaleX=1,scaleY=1,offset=0;
    int copies=1,marks=1;
    bool mirror=false,knockout=false;
};
struct Pass {
    QColor colour;
    Path shape,box;
    double feed=0;
    int collapsed=0;
};
struct Plan {
    QVector<Pass> passes;
    Path marks;
    QString error;
    double width=0,feed=0,total=0;
    int collapsed=0;
    // All preview paths share one plane. Trim blank space only at the top
    // of a shorter sheet so the cutter's lower-left origin never moves.
    material::Art artwork(int index) const{
        auto &p=passes.at(index);
        material::Art art;
        if(p.shape.isEmpty())return art;
        for(auto *path:{&p.shape,&marks,&p.box})
            if(!path->isEmpty())art.append(material::Part{path->translated(0,p.feed-feed),p.colour});
        return art;
    }
};
inline Layers separate(const material::Art &art,bool weed){
    if(art.isEmpty())throw QString("Add visible artwork before separating colours.");
    Layers layers;
    int nodes=0;
    for(auto &part:art){
        nodes+=part.path.elementCount();
        if(nodes>150000||art.size()>5000)throw QString("Simplify the design or separate fewer objects at once.");
        if(part.stroke||!curves::closed(part.path)||part.path.boundingRect().isEmpty())
            throw QString("Use closed vinyl shapes. Hide open or centreline paths before separating colours.");
        // Moving this part down to an earlier same-colour layer is safe
        // only if it does not pass through any overlapping vinyl.
        int target=-1;
        for(int i=layers.size()-1;i>=0;--i){
            if(layers[i].colour.name()==part.colour.name()){target=i;break;}
            if(layers[i].shape.intersects(part.path))break;
        }
        if(target<0){
            layers.append(Layer{part.colour,part.path,weed,3,layers.size()});
            if(layers.size()>64)throw QString("Use up to 64 vinyl passes per job.");
        }else{
            auto &shape=layers[target].shape;
            shape=shape.united(part.path);
            if(shape.isEmpty())throw QString("Could not combine the paths for ")+part.colour.name();
        }
    }
    return layers;
}
inline Path registration(QRectF bounds,int kind,double size){
    Path marks;
    if(!kind)return marks;
    const double h=size/2,d=h+3;
    // Three corners identify orientation. Leave a gap outside all weed boxes.
    for(auto c:{bounds.topLeft()+QPointF(-d,-d),bounds.topRight()+QPointF(d,-d),bounds.bottomLeft()+QPointF(-d,d)}){
        if(kind==1)marks.addRect(QRectF(c-QPointF(h,h),QSizeF(size,size)));
        else{
            marks.moveTo(c+QPointF(-h,0));marks.lineTo(c+QPointF(0,-h));
            marks.lineTo(c+QPointF(h,0));marks.lineTo(c+QPointF(0,h));marks.closeSubpath();
        }
    }
    return marks;
}
// Boolean clipping can leave islands smaller than a device step. Compare
// on the same 40-unit grid as HP-GL after positioning each copy.
inline Path printable(const Path &path,int &collapsed){
    Path result;result.setFillRule(path.fillRule());
    for(auto poly:path.toSubpathPolygons(QTransform::fromScale(20,20))){
        QPolygonF points;
        bool area=false;
        for(auto p:poly){
            QPointF q(std::round(p.x()*2),std::round(p.y()*2));
            if(!points.isEmpty()&&points.last()==q)continue;
            if(!area&&points.size()>=2){
                auto a=points[1]-points[0],b=q-points[0];
                area=a.x()*b.y()!=a.y()*b.x();
            }
            points<<q;
        }
        if(!area){++collapsed;continue;}
        for(auto &p:points)p/=40;
        result.addPolygon(points);result.closeSubpath();
    }
    return result;
}
inline Plan make(const Layers &layers,const Settings &s){
    auto fail=[](QString reason){Plan result;result.error=reason;return result;};
    if(layers.isEmpty()||s.copies<1||s.copies>500||s.gap<0||s.overlap<0||s.margin<1||s.markSize<2)
        return fail("Check copies, margins, mark size and overlap.");
    QRectF design;
    for(auto &l:layers)design|=l.shape.boundingRect();
    if(design.isEmpty())return fail("No usable vinyl paths.");
    Plan plan;plan.width=s.width;plan.passes.resize(layers.size());
    QRectF extent;
    Path above;
    qint64 nodes=0;
    for(int i=layers.size()-1;i>=0;--i){
        auto &layer=layers[i];auto &pass=plan.passes[i];
        pass.colour=layer.colour;
        auto shape=layer.shape;
        if(s.knockout){
            if(!above.isEmpty()&&above.intersects(shape)){
                // Shrinking the upper mask leaves a narrow strip of
                // backing under the higher vinyl for alignment tolerance.
                auto mask=curves::offset(above,-s.overlap,Qt::RoundJoin,3);
                if(!mask.isEmpty())shape=shape.subtracted(mask);
            }
            above=above.isEmpty()?layer.shape:above.united(layer.shape);
        }
        if(shape.isEmpty())continue;
        nodes+=qint64(shape.elementCount())*s.copies;
        if(nodes>500000)return fail("Reduce copies or simplify the artwork.");
        pass.shape.setFillRule(shape.fillRule());
        for(int copy=0;copy<s.copies;++copy){
            QTransform t;
            t.translate(copy*(design.width()+s.gap),0);
            if(s.mirror){t.translate(design.left()+design.right(),0);t.scale(-1,1);}
            pass.shape.addPath(t.map(shape));
        }
        auto b=pass.shape.boundingRect();
        if(layer.weed){
            if(layer.pad<.5)return fail("Increase the weed box margin.");
            b.adjust(-layer.pad,-layer.pad,layer.pad,layer.pad);
            pass.box.addRect(b);
        }
        extent|=b;
    }
    if(extent.isEmpty())return fail("No vinyl remains after knockout.");
    plan.marks=registration(extent,s.marks,s.markSize);
    if(!plan.marks.isEmpty())extent|=plan.marks.boundingRect();
    const double edge=material::roundUp(qMax(s.margin,(s.offset+.05)/qMin(1.,qMin(s.scaleX,s.scaleY))));
    const double right=(extent.width()+edge)*qMax(1.,s.scaleX)+edge;
    const double baseline=extent.bottom()+edge;
    plan.feed=material::roundUp((baseline-extent.top())*qMax(1.,s.scaleY)+edge);
    if(right>s.width+1e-7||plan.feed>s.height+1e-7)
        return fail(QString("Needs %1 × %2 mm. Increase media, reduce copies or adjust marks and boxes.")
            .arg(material::roundUp(right)).arg(plan.feed));
    QPointF move(edge-extent.left(),plan.feed-baseline);
    for(auto &p:plan.passes){
        if(p.shape.isEmpty())continue;
        double top=(!p.box.isEmpty()?p.box:p.shape).boundingRect().top();
        p.feed=s.marks?plan.feed:material::roundUp((baseline-top)*qMax(1.,s.scaleY)+edge);
        plan.total+=p.feed;
        p.shape=printable(p.shape.translated(move),p.collapsed);p.box.translate(move);
        if(p.shape.isEmpty())return fail("All paths for "+p.colour.name()+" collapse at cutter resolution. Increase the size or change layering.");
        plan.collapsed+=p.collapsed;
    }
    plan.marks.translate(move);
    return plan;
}
inline QString filename(int step,QColor c){
    return QString("vinyl-%1-%2.plt").arg(step+1,2,10,QChar('0')).arg(c.name().mid(1));
}
}
