#pragma once
#include "design.h"
#include "material.h"

namespace symbols {
using material::Art;
using Path=QPainterPath;
struct Entry {
    QString id,name,category;
    Art art;
    bool personal() const{return id.startsWith("user-");}
};
inline Path radial(int sides,double inner=1){
    Path p;
    int n=inner<1?sides*2:sides;
    for(int i=0;i<n;++i){
        double a=2*std::acos(-1.)*i/n,r=i%2?50*inner:50;
        QPointF pt(r*std::sin(a),-r*std::cos(a));
        if(i)p.lineTo(pt);else p.moveTo(pt);
    }
    p.closeSubpath();return p;
}
inline Path polygon(std::initializer_list<QPointF> points){
    Path p;for(auto pt:points){if(p.elementCount())p.lineTo(pt);else p.moveTo(pt);}
    p.closeSubpath();return p;
}
inline QVector<Entry> catalogue(){
    QVector<Entry> entries;
    QString category="Geometry";
    auto add=[&](QString name,Path path){
        entries.append(Entry{name.toLower().replace(' ','-'),name,category,{{path,QColor("#106f73")}}});
    };
    add("Star",radial(5,.45));add("Polygon",radial(6));
    add("Heart",design::symbol(0));add("Diamond",radial(4));
    add("Triangle",radial(3));add("Rounded box",design::symbol(2));
    Path oval;oval.addEllipse(-50,-30,100,60);add("Oval",oval);
    Path disc;disc.addEllipse(-50,-50,100,100);add("Circle",disc);
    category="Arrows";
    auto arrow=design::symbol(1);
    add("Right arrow",arrow);add("Left arrow",QTransform().rotate(180).map(arrow));
    add("Up arrow",QTransform().rotate(-90).map(arrow));add("Down arrow",QTransform().rotate(90).map(arrow));
    add("Double arrow",polygon({{0,30},{26,0},{26,20},{74,20},{74,0},{100,30},{74,60},{74,40},{26,40},{26,60}}));
    auto chevron=polygon({{0,0},{24,0},{50,40},{24,80},{0,80},{26,40}});
    add("Chevron",chevron);chevron.addPath(chevron.translated(36,0));add("Twin chevron",chevron);
    add("Turn arrow",polygon({{0,84},{0,22},{55,22},{55,0},{99,34},{55,68},{55,46},{24,46},{24,84}}));
    category="Banners";
    add("Ribbon",polygon({{0,0},{120,0},{104,24},{120,48},{0,48},{16,24}}));
    add("Pennant",polygon({{0,0},{110,34},{0,68}}));
    add("Bookmark",polygon({{0,0},{48,0},{48,90},{24,70},{0,90}}));
    add("Flag",polygon({{0,0},{100,0},{81,27},{100,54},{8,54},{8,90},{0,90}}));
    Path tag=polygon({{0,25},{25,0},{100,0},{100,50},{25,50}});tag.addEllipse(14,20,10,10);add("Price tag",tag);
    add("Scroll",polygon({{0,0},{110,0},{110,15},{128,15},{115,32},{128,49},{96,49},{96,37},{14,37},{14,49},{-18,49},{-5,32},{-18,15},{0,15}}));
    category="Badges";
    add("Seal",radial(16,.85));add("Burst",radial(12,.58));
    Path shield;shield.moveTo(0,0);shield.lineTo(90,0);shield.cubicTo(90,68,84,80,45,104);
    shield.cubicTo(6,80,0,68,0,0);shield.closeSubpath();add("Shield",shield);
    auto medal=disc;medal.addPath(radial(5,.44)*QTransform::fromScale(.71,.71));add("Star badge",medal);
    auto ring=disc;ring.addEllipse(-38,-38,76,76);add("Ring",ring);
    auto crest=radial(6);crest.addPath(radial(6)*QTransform::fromScale(.78,.78));add("Hex badge",crest);
    category="Frames";
    Path frame;frame.addRect(0,0,110,75);frame.addRect(5,5,100,65);add("Box frame",frame);
    frame.addRect(9,9,92,57);frame.addRect(11,11,88,53);add("Double frame",frame);
    auto soft=design::symbol(2);soft.addRoundedRect(5,5,90,50,5,5);add("Soft frame",soft);
    oval.addEllipse(-44,-24,88,48);add("Oval frame",oval);
    Path corners;auto elbow=polygon({{0,0},{28,0},{28,6},{6,6},{6,24},{0,24}});
    for(int x:{-1,1})for(int y:{-1,1})corners.addPath(QTransform::fromScale(x,y).map(elbow.translated(-55,-36)));
    add("Corners",corners);
    auto plaque=polygon({{0,13},{13,0},{107,0},{120,13},{120,57},{107,70},{13,70},{0,57}});
    plaque.addPath(QTransform::fromScale(.88,.8).map(plaque).translated(7.2,7));add("Plaque",plaque);
    category="Decorative";
    add("Sparkle",radial(4,.27));add("Sun",radial(20,.73));
    Path moon;moon.moveTo(70,0);moon.cubicTo(-18,-4,-18,106,70,100);moon.cubicTo(18,80,18,20,70,0);moon.closeSubpath();add("Crescent",moon);
    Path leaf;leaf.moveTo(0,80);leaf.cubicTo(0,18,34,0,80,0);leaf.cubicTo(80,49,56,80,0,80);leaf.closeSubpath();add("Leaf",leaf);
    Path flower;for(int i=0;i<8;++i){
        Path petal;petal.addEllipse(-8,-50,16,26);flower.addPath(QTransform().rotate(45*i).map(petal));
    }
    flower.addEllipse(-17,-17,34,34);add("Flower",flower);
    Path drop;drop.moveTo(32,0);drop.cubicTo(45,30,64,43,64,65);drop.cubicTo(64,108,0,108,0,65);
    drop.cubicTo(0,43,19,30,32,0);drop.closeSubpath();add("Droplet",drop);
    category="Signs and safety";
    add("Cross",polygon({{0,30},{30,30},{30,0},{60,0},{60,30},{90,30},{90,60},{60,60},{60,90},{30,90},{30,60},{0,60}}));
    auto stop=disc;stop.addRect(-36,-9,72,18);add("No entry",stop);
    add("Lightning",polygon({{45,0},{77,0},{51,39},{83,39},{14,108},{34,58},{5,58}}));
    auto caution=polygon({{50,0},{100,90},{0,90}});
    caution.addRect(46,34,8,30);caution.addEllipse(45,70,10,10);add("Warning",caution);
    auto info=disc;info.addRect(-6,-5,12,33);info.addEllipse(-7,-26,14,14);add("Information",info);
    add("Check mark",polygon({{0,46},{14,32},{37,55},{86,6},{100,20},{37,83}}));
    return entries;
}
inline QRectF boundsOf(const Art &art){
    double x=1e12,y=x,r=-x,b=-x;
    for(const auto &part:art){
        auto box=part.path.boundingRect();
        x=qMin(x,box.left());y=qMin(y,box.top());r=qMax(r,box.right());b=qMax(b,box.bottom());
    }
    return art.isEmpty()?QRectF():QRectF(x,y,r-x,b-y);
}
inline Art prepare(const Entry &entry,int sides,double inner,double span,double angle,QColor ink){
    Art art=entry.art;
    if(entry.id=="star"||entry.id=="polygon")art[0].path=radial(sides,entry.id=="star"?inner:1.);
    auto box=boundsOf(art);
    double longest=qMax(box.width(),box.height());
    if(longest<=0)return {};
    QTransform t;t.rotate(angle);t.scale(span/longest,span/longest);t.translate(-box.center().x(),-box.center().y());
    for(auto &part:art){
        part.path=t.map(part.path);
        if(!entry.personal())part.colour=ink;
    }
    return art;
}
}
