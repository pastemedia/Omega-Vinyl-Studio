#pragma once
#include "sticker_dialog.h"
#include "label_sheet.h"
#include "label_type.h"
namespace printstudio {
enum Type { Text,QR,Barcode,Ean,Artwork };
struct Layer {
    int type=Text;
    QString value;
    QPointF at;
    double width=30,angle=0;
    bool locked=false,visible=true;
    sticker::Source asset;
    LabelType font;
};
struct Design {
    double w=82,h=42,bleed=2,inset=3;
    int shape=0;
    QColor colour{"#fff2cf"};
    QVector<Layer> layers{{Text,"OMEGA",{6,18},40},{QR,"OVS-0001",{49,6},30}};
};
inline QByteArray encode(const Design &d){
    QJsonArray rows;bool styled=false;
    for(auto &l:d.layers){
        QJsonObject obj{{"type",l.type},{"value",l.value},{"x",l.at.x()},{"y",l.at.y()},
            {"width",l.width},{"angle",l.angle},{"locked",l.locked},{"visible",l.visible}};
        if(l.font.enabled){obj["typography"]=l.font.json();styled=true;}
        if(!l.asset.image.isNull()){
            QBuffer buf;buf.open(QIODevice::WriteOnly);
            if(!l.asset.image.save(&buf,"PNG"))throw QString("Cannot embed image.");
            obj["png"]=QString::fromLatin1(buf.data().toBase64());
        }else if(l.type==Artwork){
            QJsonArray parts;
            for(auto &part:l.asset.art){
                QJsonArray path;
                for(int i=0;i<part.path.elementCount();i++){
                    auto e=part.path.elementAt(i);path.append(QJsonArray{int(e.type),e.x,e.y});
                }
                parts.append(QJsonObject{{"ink",part.colour.name(QColor::HexArgb)},{"points",path},
                    {"winding",part.path.fillRule()==Qt::WindingFill}});
            }
            obj["vectors"]=parts;
        }
        rows.append(obj);
    }
    auto bytes=QJsonDocument(QJsonObject{{"format",styled?"OmegaLabel2":"OmegaLabel1"},{"width",d.w},{"height",d.h},
        {"bleed",d.bleed},{"safe",d.inset},{"shape",d.shape},{"background",d.colour.name()},{"layers",rows}}).toJson(QJsonDocument::Compact);
    if(bytes.size()>32000000)throw QString("Reduce the embedded artwork to save within 32 MB.");
    return bytes;
}
inline Design decode(QJSEngine &js,const QByteArray &bytes){
    QString bad="Invalid or unsupported label project.";
    if(bytes.size()>32000000)throw bad;
    auto root=QJsonDocument::fromJson(bytes).object();
    auto rows=root["layers"].toArray();
    if((root["format"].toString()!="OmegaLabel1"&&root["format"].toString()!="OmegaLabel2")||rows.isEmpty()||rows.size()>32)throw bad;
    auto number=[&](QJsonValue value,double low,double high){
        double n=value.toDouble(low-1);
        if(!(n>=low&&n<=high))throw bad;
        return n;
    };
    Design d;d.layers.clear();
    d.w=number(root["width"],20,1000);d.h=number(root["height"],20,1000);
    d.bleed=number(root["bleed"],0,10);d.inset=number(root["safe"],.5,9);
    d.shape=int(number(root["shape"],0,2));d.colour=QColor(root["background"].toString());
    if(!d.colour.isValid())throw bad;
    qint64 pixels=0;int nodes=0;
    for(auto row:rows){
        auto o=row.toObject();Layer l;
        if(o.contains("typography"))l.font=LabelType::read(o["typography"].toObject());
        l.type=int(number(o["type"],0,Artwork));l.value=o["value"].toString();
        if(l.value.size()>512||!o["visible"].isBool()||!o["locked"].isBool())throw bad;
        l.at={number(o["x"],-1000,1000),number(o["y"],-1000,1000)};
        l.width=number(o["width"],1,1000);l.angle=number(o["angle"],-180,180);
        l.locked=o["locked"].toBool();l.visible=o["visible"].toBool();
        if(l.type==Artwork&&o.contains("png")){
            QBuffer buf;buf.setData(QByteArray::fromBase64(o["png"].toString().toLatin1()));buf.open(QIODevice::ReadOnly);
            QImageReader reader(&buf,"PNG");auto dims=reader.size();
            pixels+=qint64(dims.width())*dims.height();
            if(dims.isEmpty()||pixels>24000000)throw bad;
            l.asset=sticker::bitmap(js,reader.read(),false);
        }else if(l.type==Artwork){
            material::Art art;
            for(auto entry:o["vectors"].toArray()){auto part=entry.toObject();
                auto points=part["points"].toArray();nodes+=points.size();
                QColor ink(part["ink"].toString());
                if(!ink.isValid()||nodes>40000||points.isEmpty()||art.size()>=1000)throw bad;
                QPainterPath path;path.setFillRule(part["winding"].toBool()?Qt::WindingFill:Qt::OddEvenFill);
                auto point=[&](int i,int type){
                    auto a=points.at(i).toArray();
                    if(a.size()!=3||a.at(0).toInt(-1)!=type)throw bad;
                    return QPointF(number(a.at(1),-1e6,1e6),number(a.at(2),-1e6,1e6));
                };
                for(int i=0;i<points.size();i++){
                    int cmd=points.at(i).toArray().at(0).toInt(-1);
                    if(cmd==0)path.moveTo(point(i,0));
                    else if(!i)throw bad;
                    else if(cmd==1)path.lineTo(point(i,1));
                    else if(cmd==2&&i+2<points.size()){
                        path.cubicTo(point(i,2),point(i+1,3),point(i+2,3));i+=2;
                    }else throw bad;
                }
                art.append({path,ink});
            }
            l.asset=sticker::vectors(art);
        }
        if(!l.asset.error.isEmpty())throw l.asset.error;
        d.layers.append(l);
    }
    return d;
}
inline QPainterPath expanded(QPainterPath path,double distance){
    if(distance<=0)return path;
    QPainterPathStroker pen;pen.setJoinStyle(Qt::RoundJoin);pen.setWidth(distance*2);
    return path.united(pen.createStroke(path));
}
struct Proof {
    sticker::Source label;
    QPainterPath safe;
    QVector<QRectF> boxes;
};
inline Proof compose(const Design &d,const layoutjob::Table &csv={},int record=0){
    Proof result;auto &out=result.label;
    auto &boxes=result.boxes;boxes.resize(d.layers.size());
    QRectF trim(0,0,d.w,d.h);
    auto inner=trim.adjusted(d.inset,d.inset,-d.inset,-d.inset);
    result.safe.addRect(inner);
    out.bounds=trim.adjusted(-d.bleed,-d.bleed,d.bleed,d.bleed);
    QPainterPath envelope;
    for(int i=0;i<d.layers.size();++i){
        auto &l=d.layers[i];if(!l.visible)continue;
        try{
            material::Art art;QRectF local;QPainterPath frame;
            double scale=1;
            if(l.type==Artwork){
                local=l.asset.bounds;art=l.asset.art;frame=l.asset.silhouette;
                if(local.isEmpty())throw QString("Missing artwork.");
                scale=l.width/local.width();
            }else{
                QString text=labelsheet::expand(l.value,csv,record,{});
                if(text.trimmed().isEmpty())throw QString("Empty field.");
                if(l.type==Text&&l.font.enabled){
                    art=l.font.draw(text,l.width);
                    local=material::bounds(art);
                }else if(l.type==Text){
                    exporting::Page letters;
                    labelsheet::lettering(letters,text,{0,0,l.width,12},true,false);
                    auto path=letters.layers.first().path;local=path.boundingRect();
                    art.append({path,QColor("#102c43")});
                }else{
                    codes::Settings opts;opts.kind=l.type==QR?codes::Text:l.type==Barcode?codes::Code128:codes::Ean13;
                    opts.width=l.width;opts.height=16;opts.data=text;
                    auto code=codes::generate(opts);
                    if(!code.error.isEmpty())throw code.error;
                    if(code.pitch<.2)throw QString("Enlarge the code to at least 0.2 mm per module.");
                    local=QRectF(QPointF(),code.mm);
                    QPainterPath white;white.addRect(local);
                    art.append({white,Qt::white});art.append({code.path,Qt::black});
                }
                frame.addRect(local);
            }
            QTransform t;t.rotate(l.angle);t.scale(scale,scale);
            auto delta=l.at-t.mapRect(local).topLeft();
            t*=QTransform::fromTranslate(delta.x(),delta.y());
            auto box=boxes[i]=t.mapRect(local);
            if(!l.asset.image.isNull())out.pictures.append({l.asset.image,t});
            for(auto &part:art)out.art.append({t.map(part.path),part.colour});
            envelope=envelope.united(t.map(frame));
            if(!inner.adjusted(-.0001,-.0001,.0001,.0001).contains(box))throw QString("Outside the safe area.");
            for(int j=0;j<i;j++)if(boxes[j].intersects(box))throw QString("Overlaps layer %1.").arg(j+1);
        }catch(const QString &msg){
            if(out.error.isEmpty())out.error=QString("Layer %1 — %2").arg(i+1).arg(msg);
        }
    }
    if(envelope.isEmpty()&&out.error.isEmpty())out.error="Show at least one layer.";
    if(d.shape==2&&!envelope.isEmpty()){
        out.silhouette=sticker::outlines(expanded(envelope,d.inset),false);result.safe=envelope;
    }else if(d.shape==1)out.silhouette.addRect(trim);
    else out.silhouette.addRoundedRect(trim,qMin(5.,d.inset*2),qMin(5.,d.inset*2));
    out.background.append({expanded(out.silhouette,d.bleed),d.colour});
    return result;
}
inline sticker::Source batch(const Design &d,const layoutjob::Table &csv){
    if(!csv.error.isEmpty())throw csv.error;
    if(!csv.rows.isEmpty()&&d.shape==2)throw QString("Use a fixed rectangular or rounded trim for CSV sheets.");
    sticker::Source output;
    qint64 nodes=0;
    for(int i=0;i<qMax(1,csv.rows.size());i++){
        auto label=compose(d,csv,i).label;
        if(!label.error.isEmpty())throw QString("Record %1 — %2").arg(i+1).arg(label.error);
        for(auto &part:label.art)nodes+=part.path.elementCount();
        if(nodes>2000000)throw QString("Split the batch or simplify the artwork.");
        if(!i)output=label;
        if(!csv.rows.isEmpty())output.records.append(label);
    }
    return output;
}
}
