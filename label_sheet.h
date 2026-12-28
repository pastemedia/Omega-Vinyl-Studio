#pragma once
#include "layout_engine.h"
#include "codes.h"
#include <QPdfWriter>

namespace labelsheet {
struct Settings {
    QSizeF paper{210,297},label{88,40};
    double margin=10,gap=4;
    int count=12,start=1,step=1,digits=4;
    QString title="OMEGA",value="ID-{number}";
    codes::Kind kind=codes::Text;
    bool marks=true;
};
struct Sheet {
    exporting::Page print,cut;
    int labels=0;
};
struct Batch {
    QVector<Sheet> sheets;
    int columns=0,rows=0,total=0;
    double minimum=1e9;
    QString error;
};
inline QString expand(const QString &pattern,const layoutjob::Table &csv,int i,const Settings &s){
    static const QRegularExpression token("\\{([^{}]+)\\}");
    auto rest=pattern;rest.remove(token);
    if(rest.contains('{')||rest.contains('}'))throw QString("Check the braces in the field pattern.");
    auto matches=token.globalMatch(pattern);
    int offset=0;
    QString result;
    while(matches.hasNext()){
        auto m=matches.next();
        result+=pattern.mid(offset,m.capturedStart()-offset);
        auto key=m.captured(1);
        if(key=="number")result+=QString::number(s.start+qint64(i)*s.step).rightJustified(s.digits,'0');
        else{
            int col=csv.fields.indexOf(key);
            if(col<0||i>=csv.rows.size())throw QString("Unknown CSV field {%1}.").arg(key);
            result+=csv.rows[i][col];
        }
        offset=m.capturedEnd();
        if(result.size()>2048)throw QString("Expanded field exceeds 2,048 characters.");
    }
    result+=pattern.mid(offset);
    if(result.size()>2048)throw QString("Expanded field exceeds 2,048 characters.");
    return result;
}

inline void lettering(exporting::Page &page,QString text,QRectF area,bool bold,bool centred){
    if(text.isEmpty())return;
    if(text.size()>256||text.contains('\n')||text.contains('\r'))
        throw QString("Use a shorter single line of label text.");
    QFont font("Arial");font.setPixelSize(100);font.setBold(bold);
    QPainterPath glyphs;glyphs.addText(0,0,font,text);
    auto b=glyphs.boundingRect();
    if(b.isEmpty())throw QString("Empty label text.");
    double scale=qMin(area.width()/b.width(),area.height()/b.height());
    if(b.height()*scale<1.2)throw QString("Text too small. Shorten the field or enlarge the label.");
    QTransform t;
    t.translate(centred?area.center().x()-b.width()*scale/2:area.left(),area.center().y()-b.height()*scale/2);
    t.scale(scale,scale);t.translate(-b.left(),-b.top());
    auto path=t.map(glyphs);path.setFillRule(Qt::WindingFill);
    page.layers.append({path,Qt::black,false});
}
inline void cropMarks(exporting::Page &page,QRectF b,double length){
    QPainterPath lines;
    for(int x:{-1,1})for(int y:{-1,1}){
        QPointF corner(x<0?b.left():b.right(),y<0?b.top():b.bottom());
        for(auto axis:{QPointF(x,0),QPointF(0,y)}){
            lines.moveTo(corner+axis*.35);lines.lineTo(corner+axis*length);
        }
    }
    page.layers.append({lines,Qt::black,true});
}
inline Batch compose(const Settings &s,const layoutjob::Table &csv={}){
    Batch result;
    int record=0;
    try{
        if(!csv.error.isEmpty())throw csv.error;
        result.total=csv.rows.isEmpty()?s.count:csv.rows.size();
        if(result.total<1||result.total>500)throw QString("Choose 1 to 500 labels.");
        double w=s.label.width(),h=s.label.height();
        if(w<20||h<15||s.margin<0||s.gap<0||s.paper.width()>2000||s.paper.height()>2000)
            throw QString("Check label and sheet dimensions.");
        result.columns=int(std::floor((s.paper.width()-2*s.margin+s.gap+1e-8)/(w+s.gap)));
        result.rows=int(std::floor((s.paper.height()-2*s.margin+s.gap+1e-8)/(h+s.gap)));
        if(result.columns<1||result.rows<1)throw QString("No label fits. Reduce dimensions or margins.");
        int capacity=result.columns*result.rows;
        double mark=qMin(3.,qMin(s.margin-.15,s.gap/2-.15));
        if(s.marks&&mark<.6)throw QString("Crop marks need at least 1 mm margin and 1.5 mm spacing.");
        if(s.gap<.1)throw QString("Leave at least 0.1 mm between cutting outlines.");
        qint64 nodes=0;
        for(int i=0;i<result.total;++i){
            record=i+1;
            if(i%capacity==0){
                Sheet fresh;fresh.print.mm=fresh.cut.mm=s.paper;
                fresh.print.pen=.15;fresh.cut.pen=.1;
                result.sheets<<fresh;
            }
            auto &sheet=result.sheets.last();
            int n=sheet.labels++;
            QRectF b(s.margin+n%result.columns*(w+s.gap),s.margin+n/result.columns*(h+s.gap),w,h);
            QPainterPath cut;cut.addRect(b);sheet.cut.layers.append({cut,Qt::black,true});
            int previous=sheet.print.layers.size();
            if(s.marks)cropMarks(sheet.print,b,mark);
            QString title=expand(s.title,csv,i,s).trimmed(),value=expand(s.value,csv,i,s);
            if(value.trimmed().isEmpty())throw QString("Missing code value.");
            double pad=qMin(2.,h*.08);
            auto inner=b.adjusted(pad,pad,-pad,-pad);
            codes::Settings opts;opts.data=value;opts.kind=s.kind;
            bool qr=s.kind==codes::Text;
            if(qr&&value.toUtf8().size()>512)throw QString("Limit label QR data to 512 bytes.");
            double header=title.isEmpty()?0:qMin(5.,inner.height()*.19);
            double footer=qMin(4.,inner.height()*.16);
            bool horizontal=qr&&w>=1.6*h;
            if(horizontal){
                opts.width=inner.height();
                auto right=inner.adjusted(opts.width+1,0,0,0);
                lettering(sheet.print,title,{right.left(),right.center().y()-header-1,right.width(),header},true,false);
                lettering(sheet.print,value,{right.left(),right.center().y()+(title.isEmpty()?-footer/2:1),right.width(),footer},false,false);
            }else{
                double available=inner.height()-header-footer-2;
                opts.width=qr?qMin(inner.width(),available):inner.width();
                opts.height=available;
                lettering(sheet.print,title,{inner.left(),inner.top(),inner.width(),header},true,true);
                if(s.kind==codes::Ean13)codes::ean(value);
                lettering(sheet.print,value,{inner.left(),inner.bottom()-footer,inner.width(),footer},false,true);
            }
            auto symbol=codes::generate(opts);
            if(!symbol.error.isEmpty())throw symbol.error;
            if(symbol.pitch<.1)throw QString("Module below 0.1 mm. Shorten the data or enlarge the label.");
            result.minimum=qMin(result.minimum,symbol.pitch);
            QPointF at=horizontal?inner.topLeft():QPointF(inner.center().x()-symbol.mm.width()/2,
                inner.center().y()+(header-footer)/2-symbol.mm.height()/2);
            sheet.print.layers.append({symbol.path.translated(at),Qt::black,false});
            for(int j=previous;j<sheet.print.layers.size();++j)nodes+=sheet.print.layers[j].path.elementCount();
            if(nodes>2000000)throw QString("Too many vector points. Split the batch.");
        }
    }catch(const QString &message){
        result.sheets.clear();
        result.error=record?QString("Record %1 — %2").arg(record).arg(message):message;
    }
    return result;
}

inline void paint(QPainter &p,const exporting::Page &page){
    for(const auto &layer:page.layers){
        p.setPen(exporting::linePen(layer,page.pen));p.setBrush(exporting::fill(layer));p.drawPath(layer.path);
    }
}
inline void pdf(const Batch &batch,QString path){
    if(batch.sheets.isEmpty())throw QString("No labels to export.");
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly))throw file.errorString();
    {
        QPdfWriter writer(&file);writer.setResolution(600);writer.setTitle("Omega label sheets");
        if(!writer.setPageSize(QPageSize(batch.sheets.first().print.mm,QPageSize::Millimeter,"Labels",QPageSize::ExactMatch))||
           !writer.setPageMargins(QMarginsF(),QPageLayout::Millimeter))throw QString("Unsupported sheet dimensions.");
        QPainter p(&writer);
        if(!p.isActive())throw QString("Cannot create the label PDF.");
        for(int i=0;i<batch.sheets.size();++i){
            if(i&&!writer.newPage())throw QString("Cannot create another PDF sheet.");
            p.save();p.scale(writer.resolution()/25.4,writer.resolution()/25.4);
            paint(p,batch.sheets[i].print);p.restore();
        }
        if(!p.end())throw QString("Cannot finish label PDF.");
    }
    if(!file.commit())throw file.errorString();
}
inline QString exportSet(const Batch &batch,const QString &directory){
    QTemporaryDir out(QDir(directory).filePath("Omega-labels-XXXXXX"));
    if(!out.isValid())throw QString("Cannot create an output folder.");
    pdf(batch,out.filePath("labels.pdf"));
    for(int i=0;i<batch.sheets.size();++i){
        auto id=QString("sheet-%1").arg(i+1,3,10,QChar('0'));
        auto &sheet=batch.sheets[i];
        exporting::writeFile(out.filePath(id+"-print.svg"),sheet.print,exporting::Svg,300);
        exporting::writeFile(out.filePath(id+"-cut.svg"),sheet.cut,exporting::Svg,300);
    }
    out.setAutoRemove(false);return out.path();
}
}
