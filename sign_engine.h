#pragma once
#include "lettering.h"
#include "vector_edit.h"

namespace signs {
using Path=QPainterPath;
enum Ink { Face,Inner,Outer,Depth,Inset,Frame,InkCount };
struct Style {
    QString text="OMEGA",family="Arial";
    bool bold=true,italic=false;
    double size=60,top=-.22,bottom=-.12;
    QPointF corners[4]={{0,0},{1,0},{1,1},{0,1}};
    double inner=1.6,outer=2,inlineGap=1.2,inlineWidth=0,dx=4,dy=5,padding=8,rim=1.5;
    int join=0,frame=2;
    QColor inks[InkCount]={"#116962","#ffffff","#183458","#cc7428","#ffffff","#183458"};
    Path source; // Original closed path or the last shaped glyphs, before effects.
    bool valid() const {
        if(text.size()>256||family.size()>256||size<1||size>1000||join<0||join>2||frame<0||frame>4)return false;
        for(double v:{size,top,bottom,inner,outer,inlineGap,inlineWidth,dx,dy,padding,rim})
            if(!std::isfinite(v))return false;
        for(double v:{inner,outer,inlineGap,inlineWidth,padding,rim})if(v<0||v>100)return false;
        for(auto c:inks)if(!c.isValid())return false;
        for(auto p:corners)if(!(std::abs(p.x())<=2&&std::abs(p.y())<=2))return false;
        return std::abs(top)<=.75&&std::abs(bottom)<=.75&&std::abs(dx)<=100&&std::abs(dy)<=100&&rim>0;
    }
};
struct Object {
    Style style;
    material::Art art;
    QTransform placement;
    int face=0;
    bool active() const{return !art.isEmpty();}
    material::Art layers(QColor ink) const{
        auto result=art;result[face].colour=ink;return result;
    }
    void transform(const QTransform &t){
        for(auto &part:art)part.path=t.map(part.path);
        placement*=t;
    }
    Path footprint() const{
        Path p;
        for(auto &part:art)p=p.isEmpty()?part.path:p.united(part.path);
        return p;
    }
};
inline QDataStream &operator<<(QDataStream &out,const Object &obj){
    out<<obj.active();
    if(!obj.active())return out;
    auto &s=obj.style;
    out<<s.text<<s.family<<s.bold<<s.italic<<s.size<<s.top<<s.bottom;
    for(auto p:s.corners)out<<p;
    out<<s.inner<<s.outer<<s.inlineGap<<s.inlineWidth<<s.dx<<s.dy<<s.padding<<s.rim<<s.join<<s.frame;
    for(auto c:s.inks)out<<c;
    out<<s.source<<obj.placement<<obj.face<<int(obj.art.size());
    for(auto &part:obj.art)out<<part.path<<part.colour;
    return out;
}
inline QDataStream &operator>>(QDataStream &in,Object &obj){
    bool present=false;in>>present;
    if(!present)return in;
    auto &s=obj.style;
    in>>s.text>>s.family>>s.bold>>s.italic>>s.size>>s.top>>s.bottom;
    for(auto &p:s.corners)in>>p;
    in>>s.inner>>s.outer>>s.inlineGap>>s.inlineWidth>>s.dx>>s.dy>>s.padding>>s.rim>>s.join>>s.frame;
    for(auto &c:s.inks)in>>c;
    int count=0;
    in>>s.source>>obj.placement>>obj.face>>count;
    if(!s.valid()||s.source.isEmpty()||!obj.placement.isInvertible()||count>InkCount||obj.face<0||obj.face>=count){
        in.setStatus(QDataStream::ReadCorruptData);return in;
    }
    for(int i=0;i<count;++i){
        material::Part part;in>>part.path>>part.colour;
        if(part.path.isEmpty()||!part.colour.isValid())in.setStatus(QDataStream::ReadCorruptData);
        obj.art<<part;
    }
    return in;
}
struct Warp {
    QTransform perspective;
    double top=0,bottom=0;
    QSizeF size;
    QPointF map(double x,double y) const{
        y+=4*x*(1-x)*(top*(1-y)+bottom*y);
        auto q=perspective.map(QPointF(x,y));
        return {q.x()*size.width(),q.y()*size.height()};
    }
    bool setup(const Style &s){
        top=s.top;bottom=s.bottom;size=s.source.boundingRect().size();
        if(size.isEmpty()||1+bottom-top<.08)return false;
        QPolygonF quad;
        for(int i=0;i<4;++i){
            auto a=s.corners[(i+1)%4]-s.corners[i],b=s.corners[(i+2)%4]-s.corners[(i+1)%4];
            if(a.x()*b.y()-a.y()*b.x()<.025)return false;
            quad<<s.corners[i];
        }
        if(!QTransform::squareToQuad(quad,perspective))return false;
        // The bowed edges can extend outside the unit square. Keep the
        // entire envelope on the finite side of the projective horizon.
        for(double x:{0.,1.})for(double y:{qMin(0.,top),1+qMax(0.,bottom)})
            if(perspective.m13()*x+perspective.m23()*y+perspective.m33()<.05)return false;
        return true;
    }
    Path apply(const Path &source) const{
        auto p=source.translated(-source.boundingRect().topLeft());
        if(top==0&&bottom==0&&perspective.isIdentity())return p;
        Path result;result.setFillRule(p.fillRule());
        auto point=[&](QPointF q){return map(q.x()/size.width(),q.y()/size.height());};
        // Subdivide straight edges too, so an envelope bends long stems.
        auto segment=[&](auto &&self,QPointF a,QPointF b,int depth)->void{
            auto mid=(a+b)/2;
            if(depth<12&&QLineF(point(mid),(point(a)+point(b))/2).length()>.025){
                self(self,a,mid,depth+1);self(self,mid,b,depth+1);
            }else result.lineTo(point(b));
        };
        for(auto poly:p.toSubpathPolygons(QTransform::fromScale(10,10))){
            if(poly.size()<3)continue;
            result.moveTo(point(poly.first()/10));
            for(int i=1;i<poly.size();++i){
                segment(segment,poly[i-1]/10,poly[i]/10,0);
                if(result.elementCount()>18000)return {};
            }
            result.closeSubpath();
        }
        return result;
    }
};
inline Path extrude(const Path &p,QPointF delta){
    // Sweep each boundary edge along the depth vector. Give every side
    // the same winding so overlapping faces and counters combine correctly.
    Path sides;sides.setFillRule(Qt::WindingFill);
    for(auto poly:p.toSubpathPolygons(QTransform::fromScale(6,6))){
        for(int i=1;i<poly.size();++i){
            auto a=poly[i-1]/6,b=poly[i]/6,d=b-a;
            double cross=d.x()*delta.y()-d.y()*delta.x();
            if(qFuzzyIsNull(cross))continue;
            if(cross<0)std::swap(a,b);
            sides.moveTo(a);sides.lineTo(b);sides.lineTo(b+delta);sides.lineTo(a+delta);sides.closeSubpath();
        }
    }
    return p.united(p.translated(delta)).united(sides.simplified());
}
inline Path border(QRectF box,const Style &s){
    Path path;
    auto add=[&](double gap){
        auto r=box.adjusted(-gap,-gap,gap,gap);
        if(s.frame==3){
            double d=qMin(qMin(r.width(),r.height())*.17,1.5*gap);
            path.moveTo(r.left()+d,r.top());path.lineTo(r.right()-d,r.top());
            path.lineTo(r.right(),r.top()+d);path.lineTo(r.right(),r.bottom()-d);
            path.lineTo(r.right()-d,r.bottom());path.lineTo(r.left()+d,r.bottom());
            path.lineTo(r.left(),r.bottom()-d);path.lineTo(r.left(),r.top()+d);path.closeSubpath();
        }else if(s.frame==4)path.addEllipse(r);
        else path.addRoundedRect(r,gap,gap);
    };
    if(s.frame==4){
        auto centre=box.center();box.setSize(box.size()*std::sqrt(2.));box.moveCenter(centre);
    }
    add(s.padding);add(s.padding+s.rim);
    if(s.frame==2){add(s.padding+3*s.rim);add(s.padding+5*s.rim);}
    return path;
}
struct Result {Object object;Warp warp;QString error;};
inline Result render(Style s){
    Result r;
    auto fail=[&](QString message){r.error=message;r.object.art.clear();return r;};
    if(!s.valid())return fail("Check the sign settings.");
    if(s.source.isEmpty()){
        lettering::Style font;font.text=s.text;font.family=s.family;font.size=s.size;font.bold=s.bold;font.italic=s.italic;
        auto shaped=lettering::render(font);
        if(!shaped.error.isEmpty())return fail(shaped.error);
        s.source=shaped.object.face;
    }
    if(s.source.elementCount()>6000)return fail("Simplify the artwork or use shorter text.");
    if(!r.warp.setup(s))return fail("Keep corners convex and the two curves apart.");
    auto face=r.warp.apply(s.source);
    if(face.isEmpty()||face.elementCount()>18000)return fail("Simplify the artwork or reduce distortion.");
    auto join=QVector<Qt::PenJoinStyle>{Qt::RoundJoin,Qt::MiterJoin,Qt::BevelJoin}.at(s.join);
    auto add=[&](const Path &p,int ink){r.object.art.append(material::Part{p,s.inks[ink]});};
    auto backing=curves::offset(face,s.inner+s.outer,join,3);
    if(backing.isEmpty())return fail("Could not build the outline.");
    QRectF bounds=backing.boundingRect();
    if(s.dx||s.dy){
        auto depth=extrude(backing,{s.dx,s.dy});
        if(depth.isEmpty())return fail("Reduce the extrusion depth.");
        add(depth,Depth);bounds|=depth.boundingRect();
    }
    if(s.outer)add(backing,Outer);
    if(s.inner)add(s.outer?curves::offset(face,s.inner,join,3):backing,Inner);
    r.object.face=r.object.art.size();add(face,Face);
    if(s.inlineWidth){
        auto a=curves::offset(face,-s.inlineGap,join,3);
        auto b=curves::offset(face,-s.inlineGap-s.inlineWidth,join,3);
        auto line=a.subtracted(b);
        if(line.isEmpty())return fail("Inline is too far inside. Reduce inset or use heavier text.");
        add(line,Inset);
    }
    if(s.frame)add(border(bounds,s),Frame);
    for(auto &part:r.object.art)if(part.path.isEmpty()||part.path.elementCount()>50000)return fail("Reduce the effect complexity.");
    r.object.style=s;
    return r;
}
}
