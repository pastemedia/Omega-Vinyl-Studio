#pragma once
#include <QtWidgets>
#include <QJSEngine>
#include <cmath>

namespace tracing {
struct Settings {
    int colours=1, threshold=128, minimumArea=2, smoothing=0;
    double tolerance=0.6;
    bool ignoreWhite=true, invert=false;
    QColor ink=Qt::black;
};
struct Layer {
    QColor colour;
    QPainterPath path;
};
struct Result {
    QVector<Layer> layers;
    int inputNodes=0, nodes=0, contours=0;
    QString error;
};

// A 5-bit histogram bounds the cost of clustering photographs. Keep full RGB
// sums so a flat artwork colour is reproduced without rounding to a bin.
struct Bin {
    int n=0,r=0,g=0,b=0;
    void add(QRgb c){++n;r+=qRed(c);g+=qGreen(c);b+=qBlue(c);}
    void merge(const Bin &v){n+=v.n;r+=v.r;g+=v.g;b+=v.b;}
    QRgb mean() const {return qRgb(r/n,g/n,b/n);}
};
inline int bucket(QRgb c){return (qRed(c)>>3)*1024+(qGreen(c)>>3)*32+(qBlue(c)>>3);}
inline int distance(QRgb a, QRgb b){
    int r=qRed(a)-qRed(b),g=qGreen(a)-qGreen(b),u=qBlue(a)-qBlue(b);
    return r*r+g*g+u*u;
}
inline int nearest(QRgb c,const QVector<QRgb> &palette){
    int best=0;
    for(int i=1;i<palette.size();++i)
        if(distance(c,palette[i])<distance(c,palette[best]))best=i;
    return best;
}
inline QVector<QRgb> classify(const QImage &img,const Settings &s,QVector<int> &labels){
    QVector<Bin> histogram(32768);
    labels.fill(-1,img.width()*img.height());
    for(int y=0;y<img.height();y++){
        const auto *row=reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for(int x=0;x<img.width();x++){
            QRgb c=row[x];
            if(qAlpha(c)<128)continue;
            int &label=labels[y*img.width()+x];
            if(s.colours==1){
                if((qGray(c)<s.threshold)!=s.invert)label=0;
            }else{
                if(s.ignoreWhite&&qMin(qRed(c),qMin(qGreen(c),qBlue(c)))>=245)continue;
                label=bucket(c);histogram[label].add(c);
            }
        }
    }
    if(s.colours==1)return {s.ink.rgb()};
    QVector<int> active;
    for(int k=0;k<histogram.size();++k)if(histogram[k].n)active<<k;
    QVector<QRgb> palette;
    // Seed with the largest bin, then the most significant unrepresented colour.
    while(palette.size()<s.colours){
        int choice=-1;
        double best=0;
        for(int k:active){
            QRgb c=histogram[k].mean();
            double score=histogram[k].n;
            if(!palette.isEmpty())score*=distance(c,palette[nearest(c,palette)]);
            if(score>best){best=score;choice=k;}
        }
        if(choice<0)break;
        palette<<histogram[choice].mean();
    }
    if(palette.isEmpty())return palette;
    for(int pass=0;pass<8;pass++){
        QVector<Bin> groups(palette.size());
        for(int k:active)groups[nearest(histogram[k].mean(),palette)].merge(histogram[k]);
        auto previous=palette;
        for(int i=0;i<groups.size();++i)if(groups[i].n)palette[i]=groups[i].mean();
        if(previous==palette)break;
    }
    QVector<int> lookup(histogram.size());
    for(int k:active)lookup[k]=nearest(histogram[k].mean(),palette);
    for(auto &label:labels)if(label>=0)label=lookup[label];
    return palette;
}

inline double area(const QPolygonF &p){
    double a=0;
    for(int i=1;i<p.size();++i)a+=p[i-1].x()*p[i].y()-p[i].x()*p[i-1].y();
    return a/2;
}
// Split a closed ring into two arcs and simplify each by maximum chord error.
inline QPolygonF reduce(const QPolygonF &p,double tolerance,bool closed=true){
    if(tolerance<=0||p.size()<=(closed?4:2))return p;
    int farthestIndex=1;
    auto sq=[](QPointF a){return QPointF::dotProduct(a,a);};
    for(int i=2;i<p.size()-1;i++)if(sq(p[i]-p[0])>sq(p[farthestIndex]-p[0]))farthestIndex=i;
    QVector<bool> keep(p.size(),false);
    keep[0]=keep[farthestIndex]=keep.last()=true;
    QVector<QPair<int,int>> stack{{0,farthestIndex},{farthestIndex,p.size()-1}};
    if(!closed){keep[farthestIndex]=false;stack={{0,p.size()-1}};}
    int budget=64*p.size();
    while(!stack.isEmpty()){
        auto range=stack.takeLast();
        int a=range.first,b=range.second,index=-1;
        QPointF chord=p[b]-p[a];
        double limit=tolerance*tolerance,len=sq(chord);
        for(int i=a+1;i<b;i++){
            if(--budget<0)return p;
            QPointF v=p[i]-p[a];
            double t=len?qBound(0.,QPointF::dotProduct(v,chord)/len,1.):0;
            double d=sq(v-chord*t);
            if(d>limit){index=i;limit=d;}
        }
        if(index>=0){
            keep[index]=true;
            stack.append(qMakePair(a,index));stack.append(qMakePair(index,b));
        }
    }
    QPolygonF out;
    for(int i=0;i<p.size();i++)if(keep[i])out<<p[i];
    if(!closed)return out;
    return out.size()>=4&&area(out)*area(p)>0?out:p;
}

inline QPolygonF smooth(QPolygonF p,int passes){
    int n=p.size()-1;
    for(int k=0;k<passes;k++){
        QPolygonF next=p;
        for(int i=0;i<n;i++){
            QPointF a=p[(i+n-1)%n]-p[i],b=p[(i+1)%n]-p[i];
            // Keep deliberate corners between long straight runs.
            if(a.manhattanLength()>=4&&b.manhattanLength()>=4)continue;
            next[i]+=(a+b)*0.2;
        }
        next[n]=next[0];
        if(area(p)*area(next)<=0)break;
        p=next;
    }
    return p;
}

inline Result run(QJSEngine &js,const QImage &image,const Settings &s){
    Result result;
    QVector<int> labels;
    auto palette=classify(image.convertToFormat(QImage::Format_ARGB32),s,labels);
    auto trace=js.globalObject().property("trace");
    for(int k=0;k<palette.size();k++){
        QVariantList rows;
        for(int y=0;y<image.height();y++){
            QString row(image.width(),'0');
            for(int x=0;x<image.width();x++)if(labels[y*image.width()+x]==k)row[x]='1';
            rows<<row;
        }
        auto loops=trace.call({js.toScriptValue(rows)});
        if(loops.isError()){result.error=loops.toString();return result;}
        Layer layer{QColor::fromRgb(palette[k]),QPainterPath()};
        layer.path.setFillRule(Qt::OddEvenFill);
        for(auto loop:loops.toVariant().toList()){
            QPolygonF ring;
            for(auto v:loop.toList()){
                auto pair=v.toList();
                ring<<QPointF(pair[0].toDouble(),pair[1].toDouble());
            }
            if(ring.size()<4||qAbs(area(ring))<s.minimumArea)continue;
            result.inputNodes+=ring.size()-1;
            ring=reduce(smooth(ring,s.smoothing),s.tolerance);
            result.nodes+=ring.size()-1;
            ++result.contours;
            layer.path.addPolygon(ring);layer.path.closeSubpath();
        }
        if(!layer.path.isEmpty())result.layers<<layer;
    }
    if(result.layers.isEmpty())result.error="No shapes found. Adjust threshold, background or minimum area.";
    return result;
}
} // namespace tracing
