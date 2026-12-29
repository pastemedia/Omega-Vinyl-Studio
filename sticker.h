#pragma once
#include "material.h"
#include "tracing.h"
#include <QPdfWriter>
#include <array>

namespace sticker {
struct Picture {QImage image; QTransform transform;};
struct Source {
    QVector<Picture> pictures;
    QVector<Source> records;
    material::Art art;
    QImage image;
    QRectF imageBox;
    material::Art background;
    QRectF bounds;
    QPainterPath silhouette;
    QString error;
};
inline Source vectors(const material::Art &art){
    Source source;
    source.art=art;
    source.bounds=material::bounds(art);
    int count=0;
    for(const auto &part:art)count+=part.path.elementCount();
    if(art.isEmpty()||source.bounds.isEmpty())source.error="Choose a bitmap or add visible filled artwork.";
    else if(count>40000||art.size()>1000)source.error="Simplify the artwork before creating a sticker sheet.";
    if(!source.error.isEmpty())return source;
    // Perform boolean operations at enlarged scale for small curves.
    auto scale=QTransform::fromScale(20,20);
    for(const auto &part:art){
        auto shape=scale.map(part.path);
        for(auto poly:shape.toSubpathPolygons()){
            if(!poly.isClosed()){
                source.error="Open paths found. Close or hide them before printing.";
                return source;
            }
        }
        source.silhouette=source.silhouette.united(shape);
    }
    source.silhouette=QTransform::fromScale(.05,.05).map(source.silhouette);
    return source;
}

inline Source bitmap(QJSEngine &js,const QImage &original,bool white){
    Source source;
    source.image=original;
    source.bounds=QRectF(QPointF(),original.size());
    // Trace only a small mask. Keep the original colour pixels for the PDF.
    auto mask=original;
    if(qMax(mask.width(),mask.height())>1200)
        mask=mask.scaled(1200,1200,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    if(mask.isNull()){source.error="Cannot read image.";return source;}
    mask=mask.convertToFormat(QImage::Format_ARGB32);
    for(int y=0;y<mask.height();y++){
        auto *line=reinterpret_cast<QRgb*>(mask.scanLine(y));
        for(int x=0;x<mask.width();x++){
            auto c=line[x];
            bool background=qAlpha(c)<128||(white&&qMin(qRed(c),qMin(qGreen(c),qBlue(c)))>=245);
            line[x]=background?qRgb(255,255,255):qRgb(0,0,0);
        }
    }
    tracing::Settings settings;
    settings.minimumArea=1;
    auto traced=tracing::run(js,mask,settings);
    if(!traced.error.isEmpty()){source.error=traced.error;return source;}
    auto t=QTransform::fromScale(double(original.width())/mask.width(),double(original.height())/mask.height());
    source.silhouette=t.map(traced.layers.first().path);
    return source;
}

struct Options {
    QSizeF paper{210,297};
    double width=50,gap=4,offset=2,inset=10;
    int copies=1; // zero fills the sheet
    bool rectangle=false,holes=false,four=false;
    double tolerance=.5,bleed=0,arm=3,stroke=.35;
    bool perimeter=false;
};
using Marks=QVector<QPointF>;
struct Sheet {
    Options settings;
    QVector<QTransform> copies;
    QPainterPath contour;
    Marks marks;
    QString error;
    int pageIndex=0,columns=0,rows=0,capacity=0,first=0,pages=1;
};

// Discard contours inside another ring unless the operator wants inner cuts.
inline QPainterPath outlines(const QPainterPath &shape,bool holes){
    auto loops=shape.toSubpathPolygons();
    std::sort(loops.begin(),loops.end(),[](const QPolygonF &a,const QPolygonF &b){
        auto u=a.boundingRect(),v=b.boundingRect();
        return u.width()*u.height()>v.width()*v.height();
    });
    QPainterPath path;
    for(auto poly:loops){
        if(poly.size()<3||(!holes&&path.contains(poly.first())))continue;
        path.addPolygon(poly);
        path.closeSubpath();
    }
    return path;
}
inline Sheet arrange(const Source &src,const Options &o){
    Sheet s;
    s.settings=o;
    if(!src.error.isEmpty()){s.error=src.error;return s;}
    double w=o.paper.width(),h=o.paper.height(),m=o.inset;
    if(!(o.arm>=2&&o.arm<=4&&o.stroke>=.2&&o.stroke<=.8)){
        s.error="Check registration cross size and line width.";return s;
    }
    s.marks={QPointF(m,m),QPointF(w-m,m),QPointF(m,h-m)};
    if(o.four)s.marks<<QPointF(w-m,h-m)<<QPointF(w/2,m);
    if(o.perimeter){
        if(!o.four||w-2*m<60||h-2*m<24){
            s.error="Edge checks need four corners and at least 60 × 24 mm between corner centres.";return s;
        }
        s.marks<<QPointF(w/2,h-m)<<QPointF(m,h/2)<<QPointF(w-m,h/2);
    }
    if(o.bleed<0||(o.bleed>0&&(src.art.isEmpty()||!src.image.isNull()||!src.records.isEmpty()))){
        s.error="Use vector artwork for edge bleed.";return s;
    }
    if(w<=2*(m+6)||h<=2*(m+6)||m<6||o.gap<0||o.width<=0||o.offset<0||src.bounds.isEmpty()){
        s.error="Check paper, margins and sticker dimensions.";return s;
    }
    double scale=o.width/src.bounds.width();
    QTransform local;
    local.scale(scale,scale);local.translate(-src.bounds.x(),-src.bounds.y());
    QRectF artBox=local.mapRect(src.bounds);
    QPainterPath cut;
    if(o.rectangle)cut.addRect(artBox.adjusted(-o.offset,-o.offset,o.offset,o.offset));
    else{
        auto shape=QTransform::fromScale(20,20).map(local.map(src.silhouette));
        if(o.offset>0){
            QPainterPathStroker stroke;
            stroke.setWidth(o.offset*40);stroke.setJoinStyle(Qt::RoundJoin);stroke.setCapStyle(Qt::RoundCap);
            shape=shape.united(stroke.createStroke(shape));
        }
        cut=QTransform::fromScale(.05,.05).map(outlines(shape,o.holes));
    }
    if(cut.isEmpty()){s.error="No contour. Try a rectangular cut.";return s;}
    auto box=artBox.adjusted(-o.bleed,-o.bleed,o.bleed,o.bleed).united(cut.boundingRect());
    double border=m+6;
    double dx=box.width()+o.gap,dy=box.height()+o.gap;
    s.columns=int(std::floor((w-2*border+o.gap+1e-7)/dx));
    s.rows=int(std::floor((h-2*border+o.gap+1e-7)/dy));
    s.capacity=int(qMin<qint64>(500,qint64(s.columns)*s.rows));
    if(s.capacity<1){s.error="Sticker exceeds the printable area. Reduce width or offset.";return s;}
    int n=o.copies?o.copies:s.capacity;
    if(n<1||n>s.capacity){
        s.error=QString("Only %1 copies fit. Reduce copies or choose Fill sheet.").arg(s.capacity);return s;
    }
    if(qint64(cut.elementCount())*n>500000){s.error="Simplify contours or use fewer copies.";return s;}
    int usedColumns=qMin(n,s.columns),usedRows=(n+s.columns-1)/s.columns;
    double left=(w-usedColumns*dx+o.gap)/2,top=(h-usedRows*dy+o.gap)/2;
    for(int k=0;k<n;k++){
        QPointF origin(left+k%s.columns*dx,top+k/s.columns*dy);
        auto shift=origin-box.topLeft();
        s.copies<<local*QTransform::fromTranslate(shift.x(),shift.y());
        s.contour.addPath(cut.translated(shift));
    }
    return s;
}

// Each page uses its own centred grid, including the partial final page.
inline Sheet recordPage(const Source &src,Options o,int page){
    if(src.records.isEmpty()&&o.copies<=1)return arrange(src,o);
    Options original=o;
    o.copies=1;
    auto test=arrange(src,o);
    if(!test.error.isEmpty())return test;
    int n=src.records.isEmpty()?original.copies:src.records.size(),capacity=test.capacity;
    int pages=(n+capacity-1)/capacity;
    int first=qBound(0,page,pages-1)*capacity;
    o.copies=qMin(capacity,n-first);
    auto result=arrange(src,o);
    result.settings=original;
    result.pageIndex=first/capacity;
    result.first=first;result.pages=pages;
    return result;
}

inline QPainterPath crosses(const Sheet &s){
    QPainterPath marks;
    for(auto p:s.marks){
        marks.moveTo(p-QPointF(s.settings.arm,0));marks.lineTo(p+QPointF(s.settings.arm,0));
        marks.moveTo(p-QPointF(0,s.settings.arm));marks.lineTo(p+QPointF(0,s.settings.arm));
    }
    // A small dot distinguishes the first (top-left) mark on the print.
    marks.addEllipse(s.marks[0]+QPointF(2.5,2.5),.6,.6);
    return marks;
}
inline void paintSource(QPainter &p,const Source &source){
    for(const auto &part:source.background)p.fillPath(part.path,part.colour);
    if(!source.image.isNull())p.drawImage(source.imageBox.isEmpty()?source.bounds:source.imageBox,source.image);
    for(const auto &pic:source.pictures){
        p.save();p.setWorldTransform(pic.transform,true);
        p.drawImage(QRectF(QPointF(),pic.image.size()),pic.image);p.restore();
    }
    for(const auto &part:source.art)p.fillPath(part.path,part.colour);
}
inline void printLayer(QPainter &p,const Source &source,const Sheet &sheet){
    p.save();
    p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    p.setPen(Qt::NoPen);
    int record=sheet.first;
    for(auto t:sheet.copies){
        p.save();
        p.setWorldTransform(t,true);
        if(sheet.settings.bleed>0){
            // Extend edge colours underneath the original fills, in source units.
            for(const auto &part:source.art)
                p.strokePath(part.path,QPen(part.colour,2*sheet.settings.bleed/t.m11(),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        }
        paintSource(p,source.records.isEmpty()?source:source.records.at(record++));
        p.restore();
    }
    p.setPen(QPen(Qt::black,sheet.settings.stroke));p.setBrush(Qt::NoBrush);p.drawPath(crosses(sheet));
    if(sheet.pages>1){
        QFont font=p.font();font.setPixelSize(3);p.setFont(font);
        auto page=QString("%1 / %2").arg(sheet.pageIndex+1).arg(sheet.pages);
        if(sheet.settings.perimeter){
            // Keep the page number in the clear lane between C and F.
            auto c=sheet.marks[2];
            p.drawText(QRectF(c.x()+5,c.y()-3,sheet.marks[5].x()-c.x()-10,6),Qt::AlignCenter,page);
        }else p.drawText(QPointF(sheet.settings.paper.width()/2-6,sheet.marks[2].y()),page);
    }
    p.restore();
}
inline bool pdf(QString filename,const Source &source,const Sheet &sheet){
    if(!sheet.error.isEmpty()||sheet.copies.isEmpty())return false;
    QSaveFile file(filename);
    if(!file.open(QIODevice::WriteOnly))return false;
    {
        QPdfWriter writer(&file);
        writer.setTitle("Omega Vinyl Studio - Print at actual size");
        writer.setResolution(600);
        if(!writer.setPageSize(QPageSize(sheet.settings.paper,QPageSize::Millimeter,"Sticker sheet",QPageSize::ExactMatch))||
           !writer.setPageMargins(QMarginsF(),QPageLayout::Millimeter))return false;
        QPainter p(&writer);
        if(!p.isActive())return false;
        p.scale(writer.resolution()/25.4,writer.resolution()/25.4);
        for(int page=0;page<sheet.pages;++page){
            auto current=sheet.pages==1?sheet:recordPage(source,sheet.settings,page);
            if(!current.error.isEmpty()||(page&&!writer.newPage()))return false;
            printLayer(p,source,current);
        }
        if(!p.end())return false;
    }
    return file.commit();
}

// Measured points are absolute cutter coordinates in mm (positive Y up).
// Solve in top-left artwork space. The HP-GL engine flips Y once at output.
inline Marks nominal(const Sheet &s){
    auto m=s.marks;
    for(auto &p:m)p.setY(s.settings.paper.height()-p.y());
    return m;
}
struct Alignment {
    QTransform transform;
    QString error;
    double sx=1,sy=1,angle=0,residual=0,skew=0;
    QPointF checkDelta;
    QVector<double> errors;
    Marks deltas;
    int worst=4;
    QString checkName()const{return QString(QChar('A'+worst));}
};
inline Alignment align(const Sheet &s,Marks measured){
    Alignment a;
    auto paper=s.settings.paper;
    if(!s.error.isEmpty()||measured.size()!=s.marks.size()||measured.size()!=(s.settings.four?(s.settings.perimeter?8:5):3)){
        a.error="Incomplete registration.";return a;
    }
    for(int i=0;i<measured.size();i++)if(measured[i].x()<0||measured[i].y()<0){
        a.error=i>=4?QString("Measure check cross %1 independently to verify alignment.").arg(QChar(65+i)):
                QString("Enter both coordinates for corner %1 on this sheet.").arg(QString("ABCD").mid(i,1));
        return a;
    }
    for(auto &p:measured){
        if(!std::isfinite(p.x())||!std::isfinite(p.y())||p.x()<0||p.y()<0||p.x()>paper.width()||p.y()>paper.height()){
            a.error="Registration mark outside sheet. Check the cutter origin.";return a;
        }
        p.setY(paper.height()-p.y());
    }
    auto x=(measured[1]-measured[0])/(s.marks[1].x()-s.marks[0].x());
    auto y=(measured[2]-measured[0])/(s.marks[2].y()-s.marks[0].y());
    a.sx=std::hypot(x.x(),x.y());a.sy=std::hypot(y.x(),y.y());
    a.angle=std::atan2(x.y(),x.x())*180/std::acos(-1.);
    if(x.x()*y.y()-x.y()*y.x()<=0||a.sx<.9||a.sx>1.1||a.sy<.9||a.sy>1.1||
       qAbs(QPointF::dotProduct(x,y))>.06||qAbs(a.angle)>15){
        a.error="Check mark order, orientation and scale. Reload the sheet squarely.";return a;
    }
    a.skew=std::atan2(QPointF::dotProduct(x,y),x.x()*y.y()-x.y()*y.x())*180/std::acos(-1.);
    auto origin=measured[0]-s.marks[0].x()*x-s.marks[0].y()*y;
    a.transform=QTransform(x.x(),x.y(),y.x(),y.y(),origin.x(),origin.y());
    if(s.settings.four){
        // Fit A, B, D, C in perimeter order. Check marks never participate in the fit.
        auto oppositeX=(measured[3]-measured[2])/(s.marks[1].x()-s.marks[0].x());
        auto oppositeY=(measured[3]-measured[1])/(s.marks[2].y()-s.marks[0].y());
        if(QLineF(x,oppositeX).length()>.05||QLineF(y,oppositeY).length()>.05||
           QLineF({},oppositeX).length()<.9||QLineF({},oppositeX).length()>1.1||
           QLineF({},oppositeY).length()<.9||QLineF({},oppositeY).length()>1.1){
            a.error="Excessive distortion. Check D and reload the sheet.";return a;
        }
        auto quad=[](const Marks &m){return QPolygonF()<<m[0]<<m[1]<<m[3]<<m[2];};
        if(!QTransform::quadToQuad(quad(s.marks),quad(measured),a.transform)){
            a.error="Cannot fit the measured corners.";return a;
        }
        for(int i=4;i<measured.size();++i){
            auto delta=measured[i]-a.transform.map(s.marks[i]);
            delta.setY(-delta.y());
            double error=std::hypot(delta.x(),delta.y());
            if(!std::isfinite(error)){a.error="Invalid projected check position.";return a;}
            a.errors<<error;a.deltas<<delta;
            if(error>a.residual){
                a.worst=i;a.residual=error;a.checkDelta=delta;
            }
        }
        if(!(a.residual<=s.settings.tolerance+1e-8)){
            a.error=QString("%1 error %2 mm exceeds %3 mm. Recheck the corners and edge marks.")
                .arg(a.checkName()).arg(a.residual,0,'f',3).arg(s.settings.tolerance);return a;
        }
    }
    if(!QRectF(QPointF(),paper).contains(a.transform.map(s.contour).boundingRect()))
        a.error="Corrected contour extends outside the paper.";
    return a;
}
} // namespace sticker
