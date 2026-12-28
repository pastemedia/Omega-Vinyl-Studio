#pragma once
#include <QtWidgets>
#include <cmath>

namespace exporting {
enum Format {Svg,Dxf,Pdf,Eps,Png};
inline QStringList extensions(){return {"svg","dxf","pdf","eps","png"};}
struct Layer {QPainterPath path;QColor colour;bool stroke;};
using Layers=QVector<Layer>;
constexpr double hairline=.2;

// A compound fill must retain its holes. Open subpaths and closed pen loops
// are stroked separately so they never acquire an implicit closing edge.
inline void append(Layers &out,const QPainterPath &path,QColor colour,bool centreline){
    QPainterPath fills,lines,part;
    fills.setFillRule(path.fillRule());
    auto flush=[&]{
        if(part.isEmpty())return;
        if(centreline||QPointF(part.elementAt(0))!=part.currentPosition())lines.addPath(part);
        else fills.addPath(part);
    };
    for(int i=0;i<path.elementCount();++i){
        auto e=path.elementAt(i);
        if(e.isMoveTo()){flush();part=QPainterPath();part.moveTo(e);}
        else if(e.isLineTo())part.lineTo(e);
        else{part.cubicTo(e,path.elementAt(i+1),path.elementAt(i+2));i+=2;}
    }
    flush();
    if(!fills.isEmpty())out.append({fills,colour,false});
    if(!lines.isEmpty())out.append({lines,colour,true});
}
inline QRectF extent(const Layers &art){
    QRectF result;
    for(auto &layer:art){
        auto box=layer.path.boundingRect();
        if(layer.stroke)box.adjust(-hairline/2,-hairline/2,hairline/2,hairline/2);
        result|=box;
    }
    return result;
}
struct Page {
    Layers layers;
    QSizeF mm;
    double pen=hairline;
    QSize pixels(int dpi) const{
        return {qMax(1,qRound(mm.width()*dpi/25.4)),qMax(1,qRound(mm.height()*dpi/25.4))};
    }
    QStringList colours() const{
        QStringList result;
        for(auto &part:layers)if(!result.contains(part.colour.name()))result<<part.colour.name();
        return result;
    }
    Page separate(QString colour) const{
        if(colour.isEmpty())return *this;
        Page subset;subset.mm=mm;subset.pen=pen;
        for(auto &part:layers)if(part.colour.name()==colour)subset.layers<<part;
        return subset;
    }
};
inline Page compose(const Layers &art,QRectF frame,QSizeF size){
    if(art.isEmpty()||frame.isEmpty()||size.isEmpty())throw QString("Select visible artwork with a positive size.");
    if(!frame.adjusted(-1e-6,-1e-6,1e-6,1e-6).contains(extent(art)))
        throw QString("Artwork extends beyond the sheet. Choose artwork bounds or move it inside.");
    Page page;page.mm=size;
    double x=size.width()/frame.width(),y=size.height()/frame.height();
    QTransform t(x,0,0,y,-frame.left()*x,-frame.top()*y);
    page.pen=hairline*qMin(x,y);
    for(const auto &part:art)page.layers.append({t.map(part.path),part.colour,part.stroke});
    return page;
}
inline QPen linePen(const Layer &part,double pen){
    return part.stroke?QPen(part.colour,pen,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin):QPen(Qt::NoPen);
}
inline QBrush fill(const Layer &part){return part.stroke?QBrush(Qt::NoBrush):QBrush(part.colour);}
inline QByteArray num(double value){
    QByteArray s=QByteArray::number(value,'f',7);
    while(s.endsWith('0'))s.chop(1);
    if(s.endsWith('.'))s.chop(1);
    return s=="-0"?QByteArray("0"):s;
}
inline QByteArray pair(QPointF pt){return num(pt.x())+" "+num(pt.y());}

// SVG and the two page description languages share the same cubic geometry.
inline QByteArray commands(const QPainterPath &p,Format format){
    QByteArray data;
    QPointF start,last;
    auto close=[&]{
        if(start==last)data+=format==Svg?"Z ":format==Pdf?"h\n":"closepath\n";
    };
    for(int i=0;i<p.elementCount();++i){
        auto e=p.elementAt(i);
        if(e.isMoveTo()){
            if(i)close();
            start=last=e;
            if(format==Svg)data+="M"+pair(e)+" ";
            else data+=pair(e)+(format==Pdf?" m\n":" moveto\n");
        }else if(e.isLineTo()){
            last=e;
            if(format==Svg)data+="L"+pair(e)+" ";
            else data+=pair(e)+(format==Pdf?" l\n":" lineto\n");
        }else{
            last=p.elementAt(i+2);
            QByteArray points=pair(e)+" "+pair(p.elementAt(i+1))+" "+pair(last);
            if(format==Svg)data+="C"+points+" ";
            else data+=points+(format==Pdf?" c\n":" curveto\n");
            i+=2;
        }
    }
    if(!p.isEmpty())close();
    return data;
}
inline QByteArray svg(const Page &page){
    auto w=num(page.mm.width()),h=num(page.mm.height());
    QByteArray data="<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""+w+"mm\" height=\""+h+
        "mm\" viewBox=\"0 0 "+w+" "+h+"\">\n";
    for(auto &layer:page.layers){
        auto colour=layer.colour.name().toLatin1();
        data+="<path ";
        if(layer.stroke)data+="fill=\"none\" stroke=\""+colour+"\" stroke-width=\""+num(page.pen)+
            "\" stroke-linejoin=\"round\" stroke-linecap=\"round\" ";
        else data+="fill=\""+colour+"\" fill-rule=\""+(layer.path.fillRule()==Qt::OddEvenFill?"evenodd":"nonzero")+"\" ";
        data+="d=\""+commands(layer.path,Svg)+"\"/>\n";
    }
    return data+"</svg>\n";
}

inline QByteArray document(const Page &page,Format format){
    const bool pdf=format==Pdf;
    double factor=72./25.4;
    auto width=num(page.mm.width()*factor),height=num(page.mm.height()*factor);
    auto scale=num(factor);
    QByteArray body;
    if(pdf)body="q\n"+scale+" 0 0 -"+scale+" 0 "+height+" cm\n1 J 1 j "+num(page.pen)+" w\n";
    else body="gsave\n0 "+height+" translate "+scale+" -"+scale+" scale\n1 setlinecap 1 setlinejoin "+num(page.pen)+" setlinewidth\n";
    for(auto &layer:page.layers){
        auto c=layer.colour;
        body+=num(c.redF())+" "+num(c.greenF())+" "+num(c.blueF());
        body+=pdf?(layer.stroke?" RG\n":" rg\n"):" setrgbcolor\nnewpath\n";
        body+=commands(layer.path,format);
        bool even=layer.path.fillRule()==Qt::OddEvenFill;
        if(layer.stroke)body+=pdf?"S\n":"stroke\n";
        else if(pdf)body+=even?"f*\n":"f\n";
        else body+=even?"eofill\n":"fill\n";
    }
    if(!pdf){
        QByteArray header="%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 ";
        header+=num(std::ceil(page.mm.width()*factor))+" "+num(std::ceil(page.mm.height()*factor));
        header+="\n%%HiResBoundingBox: 0 0 "+width+" "+height+"\n%%EndComments\n";
        return header+body+"grestore\nshowpage\n%%EOF\n";
    }
    // Write exact fractional points for the MediaBox (Qt 5 rounds page sizes).
    body+="Q\n";
    QByteArray result="%PDF-1.4\n",xref="xref\n0 5\n0000000000 65535 f \n";
    int index=0;
    auto object=[&](const QByteArray &value){
        xref+=QByteArray::number(result.size()).rightJustified(10,'0')+" 00000 n \n";
        result+=QByteArray::number(++index)+" 0 obj\n"+value+"\nendobj\n";
    };
    object("<< /Type /Catalog /Pages 2 0 R >>");
    object("<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
    object("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 "+width+" "+height+"] /Resources << >> /Contents 4 0 R >>");
    object("<< /Length "+QByteArray::number(body.size())+" >>\nstream\n"+body+"endstream");
    return result+xref+"trailer\n<< /Size 5 /Root 1 0 R >>\nstartxref\n"+QByteArray::number(result.size())+"\n%%EOF\n";
}

inline QByteArray dxf(const Page &page){
    QByteArray data="0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n9\n$INSUNITS\n70\n4\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nLAYER\n5\n2\n330\n0\n100\nAcDbSymbolTable\n70\n";
    int handle=16;
    auto nextHandle=[&]{return QByteArray::number(handle++,16).toUpper();};
    auto colours=page.colours();data+=QByteArray::number(colours.size())+"\n";
    for(auto name:colours){
        data+="0\nLAYER\n5\n"+nextHandle()+"\n330\n2\n100\nAcDbSymbolTableRecord\n100\nAcDbLayerTableRecord\n2\nVINYL_"+name.mid(1).toLatin1()+
            "\n70\n0\n62\n7\n420\n"+QByteArray::number(QColor(name).rgb()&0xffffff)+"\n6\nCONTINUOUS\n";
    }
    data+="0\nENDTAB\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n";
    for(auto &layer:page.layers){
        for(auto poly:layer.path.toSubpathPolygons(QTransform::fromScale(40,40))){
            bool closed=poly.isClosed();
            if(closed)poly.removeLast();
            if(poly.size()<2)continue;
            data+="0\nLWPOLYLINE\n5\n"+nextHandle()+"\n100\nAcDbEntity\n8\nVINYL_"+layer.colour.name().mid(1).toLatin1()+
                "\n420\n"+QByteArray::number(layer.colour.rgb()&0xffffff)+"\n100\nAcDbPolyline\n90\n"+
                QByteArray::number(poly.size())+"\n70\n"+(closed?"1\n":"0\n");
            for(auto pt:poly)data+="10\n"+num(pt.x()/40)+"\n20\n"+num(page.mm.height()-pt.y()/40)+"\n";
        }
    }
    data+="0\nENDSEC\n0\nEOF\n";
    return data.replace("\n","\r\n");
}
inline void validate(const Page &page,Format format,int dpi){
    if(page.layers.isEmpty()||page.mm.isEmpty())throw QString("Nothing to export.");
    if(format==Pdf&&qMax(page.mm.width(),page.mm.height())>5080)
        throw QString("PDF pages cannot exceed 5080 mm. Reduce the size or choose SVG.");
    if(format==Png){
        if(dpi<36||dpi>1200)throw QString("Choose 36 to 1200 dpi.");
        auto size=page.pixels(dpi);
        if(qint64(size.width())*size.height()>40000000||qMax(size.width(),size.height())>32000)
            throw QString("PNG exceeds 40 megapixels or 32,000 pixels on one side. Reduce size or DPI.");
    }
}
inline void writeFile(QString filename,const Page &page,Format format,int dpi){
    validate(page,format,dpi);
    QSaveFile out(filename);
    if(!out.open(QIODevice::WriteOnly))throw out.errorString();
    if(format==Png){
        auto size=page.pixels(dpi);
        QImage image(size,QImage::Format_ARGB32_Premultiplied);
        if(image.isNull())throw QString("Not enough memory for this image.");
        image.fill(Qt::transparent);
        image.setDotsPerMeterX(qRound(dpi/.0254));image.setDotsPerMeterY(qRound(dpi/.0254));
        QPainter painter(&image);painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(size.width()/page.mm.width(),size.height()/page.mm.height());
        for(auto &part:page.layers){
            painter.setBrush(fill(part));painter.setPen(linePen(part,page.pen));painter.drawPath(part.path);
        }
        painter.end();
        if(!image.save(&out,"PNG"))throw QString("PNG encoding failed.");
    }else{
        auto data=format==Svg?svg(page):format==Dxf?dxf(page):document(page,format);
        if(out.write(data)!=data.size())throw QString("Could not write the full file.");
    }
    if(!out.commit())throw out.errorString();
}
} // namespace exporting
