#pragma once
#include <QtWidgets>
#include <cmath>
#include "material.h"

namespace lettering {
enum Mode { Straight, Arch, ReverseArch, Circle, Follow, Wave, Envelope, Vertical, Taper };
struct GlyphEdit {
    double x=0,y=0,rotation=0,scale=100;
    bool identity() const{return !x&&!y&&!rotation&&scale==100;}
    bool valid() const{return x>=-500&&x<=500&&y>=-500&&y<=500&&rotation>=-360&&rotation<=360&&scale>=10&&scale<=500;}
};
struct Style {
    QMap<int,GlyphEdit> edits;
    bool weld=false;
    double outer=0;
    QColor rim{"#102d48"};
    bool studio() const{return weld||outer>0||!edits.isEmpty();}
    void writeStudio(QDataStream &out) const{
        out<<weld<<outer<<rim<<int(edits.size());
        for(auto i=edits.cbegin();i!=edits.cend();++i){
            const auto &e=i.value();
            out<<i.key()<<e.x<<e.y<<e.rotation<<e.scale;
        }
    }
    bool readStudio(QDataStream &in){
        int count=0;in>>weld>>outer>>rim>>count;
        if(count<0||count>4096||!(outer>=0&&outer<=30)||!rim.isValid())return false;
        edits.clear();
        for(int i=0;i<count;++i){
            int index=-1;GlyphEdit e;
            in>>index>>e.x>>e.y>>e.rotation>>e.scale;
            if(index<0||index>=4096||edits.contains(index)||!e.valid())return false;
            edits.insert(index,e);
        }
        return in.status()==QDataStream::Ok;
    }
    QString text,family;
    bool bold=false,italic=false;
    int mode=Straight,alignment=1;
    double size=25,tracking=0,leading=1.2,radius=80,angle=0,amount=25;
    double outline=0,dx=0,dy=0;
    QColor border{"#ebae35"},shadow{"#233651"};
    QPainterPath guide;
    bool kerning=true,reverse=false;
    int direction=0;
    QString pair;
    double adjustment=0;
    double wordGap=0,stretch=100,position=-1,baseline=0;
    bool advanced() const{
        return mode>Envelope||!pair.isEmpty()||adjustment||!kerning||reverse||direction||wordGap||stretch!=100||position!=-1||baseline;
    }
    void writeExtras(QDataStream &out) const{
        out<<kerning<<reverse<<direction<<wordGap<<stretch<<position<<baseline<<pair<<adjustment;
    }
    bool readExtras(QDataStream &in){
        in>>kerning>>reverse>>direction>>wordGap>>stretch>>position>>baseline>>pair>>adjustment;
        return in.status()==QDataStream::Ok&&direction>=0&&direction<=2&&pair.size()<=2&&adjustment>=-25&&adjustment<=25&&
            wordGap>=-25&&wordGap<=100&&stretch>=25&&stretch<=400&&
            (position==-1||(position>=0&&position<=100))&&baseline>=-500&&baseline<=500;
    }
};
struct Object {
    Style style;
    QPainterPath face,back,shade,outerBack;
    QTransform placement;
    bool active() const{return !style.text.isEmpty();}
    void transform(const QTransform &t){
        face=t.map(face);back=t.map(back);shade=t.map(shade);outerBack=t.map(outerBack);
        placement*=t;
    }
    void draw(QPainter *p,QColor ink) const{
        if(!shade.isEmpty())p->fillPath(shade,style.shadow);
        if(!outerBack.isEmpty())p->fillPath(outerBack,style.rim);
        if(!back.isEmpty())p->fillPath(back,style.border);
        p->fillPath(face,ink);
    }
    material::Art layers(QColor ink) const{
        material::Art result;
        if(!shade.isEmpty())result.append({shade,style.shadow});
        if(!outerBack.isEmpty())result.append({outerBack,style.rim});
        if(!back.isEmpty())result.append({back,style.border});
        result.append({face,ink});
        return result;
    }
    QPainterPath footprint() const{
        QPainterPath p=outerBack.isEmpty()?(back.isEmpty()?face:back):outerBack;
        if(!shade.isEmpty())p=p.united(shade);
        return p;
    }
};
inline QDataStream &operator<<(QDataStream &out,const Object &obj){
    const Style &v=obj.style;
    out<<obj.active();
    if(!obj.active())return out;
    return out<<v.text<<v.family<<v.bold<<v.italic<<v.mode<<v.alignment
        <<v.size<<v.tracking<<v.leading<<v.radius<<v.angle<<v.amount
        <<v.outline<<v.dx<<v.dy<<v.border<<v.shadow<<v.guide
        <<obj.face<<obj.back<<obj.shade<<obj.placement;
}
inline QDataStream &operator>>(QDataStream &in,Object &obj){
    bool active=false;in>>active;
    if(!active)return in;
    Style &v=obj.style;
    in>>v.text>>v.family>>v.bold>>v.italic>>v.mode>>v.alignment
      >>v.size>>v.tracking>>v.leading>>v.radius>>v.angle>>v.amount
      >>v.outline>>v.dx>>v.dy>>v.border>>v.shadow>>v.guide
      >>obj.face>>obj.back>>obj.shade>>obj.placement;
    if(v.text.trimmed().isEmpty()||v.text.size()>1024||v.mode<0||v.mode>Taper||
       v.alignment<0||v.alignment>2||obj.face.isEmpty()||!obj.placement.isInvertible())
        in.setStatus(QDataStream::ReadCorruptData);
    return in;
}

struct Result {Object object;QVector<QPainterPath> glyphs;QString error;QStringList fonts;double guideStart=0,inkWidth=0;};

inline QStringList clusters(const QString &text){
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme,text);
    QStringList result;
    int start=0;
    for(int end=finder.toNextBoundary();end>=0;end=finder.toNextBoundary()){
        result<<text.mid(start,end-start);start=end;
    }
    return result;
}
// Shape entire lines first so contextual forms, bidi text and combining marks
// retain the positions chosen by Qt's font engine.
inline Result render(const Style &s,bool underline=false){
    Result result;
    result.object.style=s;
    auto fail=[&](QString message){result.error=message;return result;};
    if(s.text.trimmed().isEmpty())return fail("Enter lettering.");
    if(s.text.size()>1024)return fail("Use up to 1024 characters.");
    bool curved=s.mode>=Arch&&s.mode<=Follow;
    if((curved||s.mode==Vertical)&&s.text.contains('\n'))return fail("Use one line for curved or vertical lettering.");
    if(s.size<=0||s.radius<=0)return fail("Check the type size and radius.");
    if(s.mode!=Vertical&&s.adjustment!=0&&!QRegularExpression("^[a-zA-Z0-9]{2}$").match(s.pair).hasMatch())
        return fail("Enter two Latin letters or digits for pair spacing.");
    QFont font(s.family);
    font.setBold(s.bold);font.setItalic(s.italic);
    font.setPixelSize(256);font.setHintingPreference(QFont::PreferNoHinting);
    double unit=s.size/256;
    font.setKerning(s.kerning);
    if(s.mode!=Vertical)font.setWordSpacing(s.wordGap/unit);
    if(s.mode!=Vertical&&s.tracking!=0)font.setLetterSpacing(QFont::AbsoluteSpacing,s.tracking/unit);
    QVector<QPainterPath> rows;
    QVector<double> advances;
    double span=0;
    const auto lines=s.mode==Vertical?clusters(s.text):s.text.split('\n');
    for(const auto &text:lines){
        QTextLayout layout(text,font);
        if(s.mode!=Vertical&&s.adjustment!=0){
            QVector<QTextLayout::FormatRange> ranges;
            for(int i=0;i+1<text.size();++i)if(text.mid(i,2)==s.pair){
                QTextLayout::FormatRange range;
                range.start=i;range.length=1;
                range.format.setFontLetterSpacingType(QFont::AbsoluteSpacing);
                range.format.setFontLetterSpacing((s.tracking+s.adjustment)/unit);
                ranges<<range;
            }
            layout.setFormats(ranges);
        }
        QTextOption option;
        option.setTextDirection(s.direction==1?Qt::LeftToRight:s.direction==2?Qt::RightToLeft:Qt::LayoutDirectionAuto);
        option.setAlignment(Qt::AlignLeft|Qt::AlignAbsolute);
        layout.setTextOption(option);
        layout.beginLayout();
        auto line=layout.createLine();
        if(!line.isValid()){layout.endLayout();rows<<QPainterPath();advances<<0.;continue;}
        line.setLineWidth(1000000);
        layout.endLayout();
        QPainterPath row;row.setFillRule(Qt::WindingFill);
        for(const auto &run:line.glyphRuns()){
            auto raw=run.rawFont();
            if(!result.fonts.contains(raw.familyName()))result.fonts<<raw.familyName();
            auto indices=run.glyphIndexes();auto positions=run.positions();
            for(int i=0;i<indices.size();++i){
                if(!indices[i])return fail("Missing glyph. Choose a font that supports this script.");
                auto glyph=raw.pathForGlyph(indices[i]);
                if(glyph.isEmpty())continue;
                int index=result.glyphs.size();
                if(index>=4096)return fail("Split the text into shorter runs.");
                result.glyphs<<glyph;
                // Apply edits to shaped outlines without changing line advances
                // or re-shaping neighbouring letters and ligatures.
                auto edit=s.edits.value(index);
                if(!edit.identity()){
                    auto c=glyph.boundingRect().center();
                    QTransform t;
                    t.translate(c.x()+edit.x/unit,c.y()+edit.y/unit);
                    t.rotate(edit.rotation);t.scale(edit.scale/100,edit.scale/100);
                    t.translate(-c.x(),-c.y());glyph=t.map(glyph);
                }
                row.addPath(glyph.translated(positions[i]-QPointF(0,line.ascent())));
            }
        }
        double advance=line.naturalTextWidth()*unit;
        // Add the rule before warping so it follows the same baseline as the glyphs.
        if(underline&&!row.isEmpty()&&advance>0){
            QFontMetricsF metrics(font);
            double weight=qMax(10.,metrics.lineWidth());
            row.addRect(0,qMax(18.,metrics.underlinePos()),advance/unit,weight);
        }
        advances<<advance;span=qMax(span,advance);
        rows<<QTransform::fromScale(unit,unit).map(row);
    }
    QPainterPath base;base.setFillRule(Qt::WindingFill);
    double yOffset=0;
    for(int i=0;i<rows.size();i++){
        double dx=(span-advances[i])*(s.mode==Vertical?1:s.alignment)*.5;
        base.addPath(rows[i].translated(dx,yOffset));
        double step=s.leading*s.size;
        if(s.mode==Vertical){
            step+=s.tracking+(lines[i].trimmed().isEmpty()?s.wordGap:0);
            if(step<=0)return fail("Increase the vertical spacing.");
        }
        yOffset+=step;
    }
    if(s.stretch!=100){
        base=QTransform::fromScale(s.stretch/100,1).map(base);span*=s.stretch/100;
    }
    if(base.isEmpty()||span<=0)return fail("No printable glyph outlines.");
    if(base.elementCount()>100000)return fail("Too many nodes. Split the lettering.");
    const auto b=base.boundingRect();
    double pi=std::acos(-1.),angle=s.angle*pi/180;
    double radius=s.mode==Circle?span/(2*pi):s.radius;
    if((s.mode==Arch||s.mode==ReverseArch)&&span>radius*2*pi)
        return fail("Increase the radius or reduce the type size.");
    if(s.mode==ReverseArch&&radius<=-b.top())return fail("Increase the inner radius.");
    const auto guide=s.reverse?s.guide.toReversed():s.guide;
    double length=guide.length();
    double start=(length-span)*s.alignment*.5;
    if(s.mode==Follow){
        int moves=0;
        for(int i=0;i<s.guide.elementCount();i++)if(s.guide.elementAt(i).isMoveTo())moves++;
        if(moves!=1||length<=0)return fail("Select a single continuous guide path.");
        if(s.position>=0)start=(length-b.width())*s.position/100-b.left();
        result.guideStart=start+b.left();result.inkWidth=b.width();
        if(start+b.left()<-.001||start+b.right()>length+.001||span>length)
            return fail("Lettering exceeds the guide. Reduce size or spacing, or centre it.");
    }
    auto warp=[&](QPointF p)->QPointF{
        double x=p.x(),y=p.y(),u=(x-b.left())/b.width();
        if(s.mode==Wave)return {x,y-s.size*s.amount/100*std::sin(2*pi*u)};
        if(s.mode==Taper){
            double factor=1+s.amount/100*(u-.5);
            return {x,b.center().y()+(y-b.center().y())*factor};
        }
        if(s.mode==Envelope){
            double k=1+s.amount/100*std::sin(pi*u);
            return {x,b.center().y()+(y-b.center().y())*k};
        }
        if(s.mode==Follow){
            double t=guide.percentAtLength(qBound(0.,start+x,length));
            double a=-guide.angleAtPercent(t)*pi/180;
            return guide.pointAtPercent(t)+QPointF(-std::sin(a),std::cos(a))*(y+s.baseline);
        }
        double sign=s.mode==ReverseArch?-1.:1.;
        double a=(x-(s.mode==Circle?0.:span/2))/radius+angle;
        double r=radius-sign*y;
        return {r*std::sin(a),-sign*r*std::cos(a)};
    };
    auto &obj=result.object;
    if(s.mode==Straight||s.mode==Vertical)obj.face=base;
    else{
        obj.face.setFillRule(Qt::WindingFill);
        // Subdivide straight glyph edges as well as curves before bending.
        const double resolution=qBound(.05,s.size/35,1.);
        for(auto poly:base.toSubpathPolygons(QTransform::fromScale(20,20))){
            if(poly.size()<3)continue;
            if(!poly.isClosed())poly.append(QPointF(poly.first()));
            obj.face.moveTo(warp(poly.first()/20));
            for(int i=1;i<poly.size();i++){
                QLineF edge(poly[i-1]/20,poly[i]/20);
                int steps=qMax(1,int(std::ceil(edge.length()/resolution)));
                if(obj.face.elementCount()+steps>150000)return fail("Too many nodes. Split the lettering.");
                for(int j=1;j<=steps;j++)obj.face.lineTo(warp(edge.pointAt(double(j)/steps)));
            }
            obj.face.closeSubpath();
        }
    }
    if(obj.face.isEmpty())return fail("Lettering has no geometry.");
    if(s.weld){
        if(obj.face.elementCount()>25000)return fail("Split long lettering before welding.");
        // Resolve winding on a finer grid so a Boolean merge does not leave
        // interior cut lines or visibly polygonal small counters.
        const auto detail=QTransform::fromScale(32,32);
        obj.face=detail.inverted().map(detail.map(obj.face).simplified());
        if(obj.face.isEmpty())return fail("No outlines remain after welding.");
    }
    if(s.outline>0||s.outer>0){
        if(obj.face.elementCount()>25000)return fail("Split long lettering before outlining.");
        auto backing=[&](double width){
            QPainterPathStroker stroke;
            stroke.setWidth(2*width);stroke.setJoinStyle(Qt::RoundJoin);
            auto joined=obj.face.united(stroke.createStroke(obj.face));
            // Round joins on subdivided curves can leave microscopic loops.
            // Drop only generated contours smaller than one HP-GL grid step.
            QPainterPath clean;clean.setFillRule(joined.fillRule());
            for(auto poly:joined.toSubpathPolygons(QTransform::fromScale(20,20))){
                auto box=poly.boundingRect();
                if(qMax(box.width(),box.height())<20./40)continue;
                for(auto &pt:poly)pt/=20;
                clean.addPolygon(poly);clean.closeSubpath();
            }
            return clean;
        };
        if(s.outline>0)obj.back=backing(s.outline);
        if(s.outer>0)obj.outerBack=backing(s.outline+s.outer);
    }
    if(s.dx!=0||s.dy!=0){
        auto &support=obj.outerBack.isEmpty()?(obj.back.isEmpty()?obj.face:obj.back):obj.outerBack;
        obj.shade=support.translated(s.dx,s.dy);
    }
    return result;
}
} // namespace lettering
