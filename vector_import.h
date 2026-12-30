#pragma once
#include <QtGui>
#include <cmath>

namespace artwork {
struct Drawing {
    QVector<QPainterPath> paths;
    QString error;
    QSet<QString> skipped;
    double mm=1;
    bool unitless=false;
    int nodes=0;
    void append(const QPainterPath &p){
        if(p.isEmpty())return;
        nodes+=p.elementCount();
        if(nodes>500000||paths.size()>=10000){error="Too many paths or nodes. Split the drawing.";return;}
        paths.append(p);
    }
    // Both file formats use upward-positive Y. Preserve all relative offsets.
    QRectF normalize(){
        if(paths.isEmpty()&&error.isEmpty())error="No supported drawing paths found.";
        if(!error.isEmpty())return {};
        QRectF box;
        auto t=QTransform::fromScale(mm,-mm);
        for(auto &p:paths){
            p=t.map(p);
            QRectF b=p.boundingRect();
            if(!std::isfinite(b.width())||!std::isfinite(b.height())||
               !std::isfinite(b.x())||!std::isfinite(b.y())){
                error="Invalid drawing coordinates.";return {};
            }
            box|=b;
        }
        if(box.width()>50000||box.height()>50000){error="Drawing exceeds 50000 mm. Check source units.";return {};}
        for(auto &p:paths)p.translate(QPointF(10,10)-box.topLeft());
        return box;
    }
};

inline Drawing plot(const QByteArray &data){
    Drawing out;
    out.mm=1./40;
    bool down=false,absolute=true;
    QPointF pos;
    QPainterPath stroke;
    auto finish=[&]{out.append(stroke);stroke=QPainterPath();};
    auto move=[&](QPointF next){
        if(down){
            if(stroke.isEmpty())stroke.moveTo(pos);
            stroke.lineTo(next);
        }
        pos=next;
    };
    const QString input=QString::fromLatin1(data).toUpper();
    const QRegularExpression number(R"([+-]?(?:\d+(?:\.\d*)?|\.\d+))");
    int i=0;
    while(i<input.size()&&out.error.isEmpty()){
        if(input[i].isSpace()||input[i]==';'){++i;continue;}
        QString op=input.mid(i,2);i+=2;
        if(op=="IN"||op=="DF"){
            finish();absolute=true;down=false;
            if(op=="IN")pos={};
            continue;
        }
        if(op=="PU"){finish();down=false;}
        else if(op=="PD")down=true;
        else if(op=="PA")absolute=true;
        else if(op=="PR")absolute=false;
        else if(op!="SP"&&op!="VS"&&op!="FS"&&op!="CI"&&op!="AA"&&op!="AR"){
            out.error="Unsupported or malformed HP-GL command: "+op;break;
        }
        QVector<double> args;
        while(i<input.size()&&input[i]!=';'&&!input[i].isLetter()){
            if(input[i].isSpace()||input[i]==','){++i;continue;}
            auto m=number.match(input,i,QRegularExpression::NormalMatch,QRegularExpression::AnchoredMatchOption);
            if(!m.hasMatch()){out.error="Invalid HP-GL number.";break;}
            bool ok=false;double v=m.captured().toDouble(&ok);
            if(!ok||!std::isfinite(v)||qAbs(v)>1e8){out.error="HP-GL value out of range.";break;}
            args<<v;i=m.capturedEnd();
            if(args.size()>1000000){out.error="Too many coordinates.";break;}
        }
        if(!out.error.isEmpty())break;
        if(op=="SP"||op=="VS"||op=="FS")continue; // Never send imported device settings.
        if(op=="CI"){
            if(args.isEmpty()||args.size()>2||!args[0]){out.error="Invalid circle.";break;}
            finish();QPainterPath circle;circle.addEllipse(pos,qAbs(args[0]),qAbs(args[0]));out.append(circle);
        }else if(op=="AA"||op=="AR"){
            if(args.size()<3||args.size()>4||qAbs(args[2])>360){out.error="Invalid HP-GL arc.";break;}
            QPointF centre(args[0],args[1]);if(op=="AR")centre+=pos;
            QLineF radius(centre,pos);
            double r=radius.length();
            if(!r){out.error="Zero radius arc.";break;}
            QPainterPath arc;arc.moveTo(pos);
            arc.arcTo(centre.x()-r,centre.y()-r,2*r,2*r,radius.angle(),-args[2]);
            if(down){
                if(stroke.isEmpty())stroke.moveTo(pos);
                stroke.connectPath(arc);
            }
            pos=arc.currentPosition();
        }else{
            if(args.size()%2){out.error="Missing HP-GL coordinate.";break;}
            for(int j=0;j<args.size();j+=2){
                QPointF p(args[j],args[j+1]);move(absolute?p:pos+p);
            }
        }
        if(stroke.elementCount()>500000)out.error="Too many plotter points.";
    }
    finish();return out;
}

struct Field {int code;QByteArray value;};
struct Vertex {QPointF p;double bulge=0;};
inline void segment(QPainterPath &path,Vertex from,QPointF to){
    double b=from.bulge;
    QPointF d=to-from.p;
    if(!std::isfinite(b)||qAbs(b)<1e-8||qAbs(b)>1e4||d.isNull()){path.lineTo(to);return;}
    QPointF centre=(to+from.p)/2+QPointF(-d.y(),d.x())*((1-b*b)/(4*b));
    QLineF radius(centre,from.p);
    double r=radius.length();
    if(!std::isfinite(r)||!(r>0)||r>1e8){path.lineTo(to);return;}
    path.arcTo(centre.x()-r,centre.y()-r,2*r,2*r,radius.angle(),-4*std::atan(b)*180/std::acos(-1.));
    path.setElementPositionAt(path.elementCount()-1,to.x(),to.y());
}

inline Drawing dxf(const QByteArray &data){
    Drawing out;out.unitless=true;
    if(data.contains('\0')){out.error="Use ASCII DXF, not binary DXF.";return out;}
    QBuffer file;file.setData(data);file.open(QIODevice::ReadOnly);
    bool entities=false,section=false,units=false,poly=false,closed=false;
    QVector<Vertex> vertices;
    auto flush=[&]{
        if(vertices.size()<2){out.error="Incomplete DXF polyline.";return;}
        QPainterPath p;p.moveTo(vertices.first().p);
        for(int k=1;k<vertices.size();++k)segment(p,vertices[k-1],vertices[k].p);
        if(closed){segment(p,vertices.last(),vertices.first().p);p.closeSubpath();}
        out.append(p);vertices.clear();
    };
    QByteArray type;
    QVector<Field> fields;
    auto process=[&]{
        if(type.isEmpty()||!out.error.isEmpty())return;
        auto value=[&](const Field &f){
            bool ok=false;double v=f.value.toDouble(&ok);
            if(!ok||!std::isfinite(v)||qAbs(v)>1e10)out.error="Invalid DXF number.";
            return v;
        };
        auto get=[&](int code,double fallback=0.,bool required=false){
            for(const auto &f:fields)if(f.code==code)return value(f);
            if(required)out.error="Missing coordinate in "+QString::fromLatin1(type);
            return fallback;
        };
        auto point=[&](int code){return QPointF(get(code,0,true),get(code+10,0,true));};
        if(get(67)==1)return; // Paper space
        if(get(210)||get(220)||get(230,1)!=1){out.error="DXF uses a non-XY extrusion. Flatten it first.";return;}
        if(type=="POLYLINE"){
            if(poly||int(get(70))&126){out.error="Use simple 2D DXF polylines.";return;}
            poly=true;closed=int(get(70))&1;return;
        }
        if(type=="VERTEX"&&poly){
            if(vertices.size()>=500000){out.error="DXF polyline too large.";return;}
            double bulge=get(42);
            if(qAbs(bulge)>1e4){out.error="Invalid DXF bulge.";return;}
            vertices.append(Vertex{point(10),bulge});return;
        }
        if(type=="SEQEND"&&poly){poly=false;flush();return;}
        if(poly){out.error="DXF polyline missing SEQEND.";return;}
        QPainterPath p;
        if(type=="LINE"){p.moveTo(point(10));p.lineTo(point(11));}
        else if(type=="CIRCLE"||type=="ARC"){
            QPointF c=point(10);double r=get(40);
            if(!(r>0)){out.error="Invalid DXF radius.";return;}
            if(type=="CIRCLE")p.addEllipse(c,r,r);
            else{
                double start=get(50,0,true),end=get(51,0,true);
                double span=std::fmod(end-start,360.);
                if(span<=0)span+=360;
                QRectF rect(c.x()-r,c.y()-r,2*r,2*r);
                p.arcMoveTo(rect,-start);p.arcTo(rect,-start,-span);
            }
        }else if(type=="LWPOLYLINE"){
            closed=int(get(70))&1;
            bool awaitingY=false;
            for(const auto &f:fields){
                if(f.code==10){
                    if(awaitingY){out.error="Missing vertex Y.";return;}
                    if(vertices.size()>=500000){out.error="DXF polyline too large.";return;}
                    vertices.append(Vertex{QPointF(value(f),0),0});awaitingY=true;
                }else if(f.code==20&&awaitingY){vertices.last().p.setY(value(f));awaitingY=false;}
                else if(f.code==42&&!vertices.isEmpty()){
                    double bulge=value(f);
                    if(qAbs(bulge)>1e4){out.error="Invalid DXF bulge.";return;}
                    vertices.last().bulge=bulge;
                }
            }
            if(awaitingY||get(90,vertices.size())!=vertices.size()){out.error="Invalid DXF vertex count.";return;}
            flush();return;
        }else{out.skipped.insert(QString::fromLatin1(type));return;}
        out.append(p);
    };
    while(!file.atEnd()&&out.error.isEmpty()){
        QByteArray key=file.readLine().trimmed();
        if(key.isEmpty()&&file.atEnd())break;
        if(key.startsWith("\xef\xbb\xbf"))key.remove(0,3);
        bool ok=false;int code=key.toInt(&ok);
        if(!ok||file.atEnd()){out.error="Malformed ASCII DXF group.";break;}
        QByteArray val=file.readLine().trimmed().toUpper();
        if(code==999)continue;
        if(code==0){
            if(entities)process();
            fields.clear();type.clear();
            section=val=="SECTION";
            if(val=="ENDSEC"||val=="EOF"||section)entities=false;
            else if(entities)type=val;
            if(val=="EOF")break;
        }else if(section&&code==2){entities=val=="ENTITIES";section=false;}
        else if(entities){
            if(fields.size()>=500000){out.error="DXF entity too large.";break;}
            fields.append(Field{code,val});
        }else if(code==9)units=val=="$INSUNITS";
        else if(units&&code==70){
            units=false;
            const QMap<int,double> factors{{1,25.4},{2,304.8},{4,1},{5,10},{6,1000},{9,0.0254},{10,914.4},{14,100}};
            int unit=val.toInt();
            if(factors.contains(unit)){out.mm=factors[unit];out.unitless=false;}
        }
    }
    if(entities||poly)out.error="Incomplete DXF section or polyline.";
    return out;
}
} // namespace artwork
