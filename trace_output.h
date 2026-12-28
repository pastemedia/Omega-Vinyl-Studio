#pragma once
#include "tracing.h"
#include "art_export.h"

namespace tracing {
// Maximise the between-class variance of opaque pixels. Choose the middle
// of an equal-score plateau so flat two-colour logos have room for edits.
struct Mono {int threshold=128;bool light=false;};
inline Mono estimateMono(const QImage &source){
    auto img=source.convertToFormat(QImage::Format_ARGB32);
    if(img.isNull())return {};
    qint64 bins[256]={},count=0,sum=0,left=0,total=0;
    for(int y=0;y<img.height();++y){
        auto line=reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for(int x=0;x<img.width();++x){
            if(qAlpha(line[x])<128)continue;
            int v=qGray(line[x]);++bins[v];++count;sum+=v;
        }
    }
    if(!count)return {};
    double best=-1;int low=128,high=128;
    for(int i=1;i<=255;++i){
        left+=bins[i-1];total+=bins[i-1]*(i-1);
        if(!left||left==count)continue;
        double gap=double(total)/left-double(sum-total)/(count-left);
        double score=double(left)*(count-left)*gap*gap;
        if(score>best){best=score;low=high=i;}
        else if(score==best)high=i;
    }
    if(best<0)return {128,sum/count>=128};
    int threshold=(low+high)/2;
    auto edge=edgeColour(img);
    return {threshold,edge.isValid()&&qGray(edge.rgb())<threshold};
}
inline exporting::Page svgPage(const Result &result,QSize pixels,double width,QColor pass={}){
    if(!result.error.isEmpty())throw result.error;
    if(pixels.isEmpty()||!(width>0&&width<=50000))throw QString("Check the image width.");
    double scale=width/pixels.width();
    exporting::Page page;page.mm={width,pixels.height()*scale};
    auto t=QTransform::fromScale(scale,scale);
    for(const auto &layer:result.layers){
        if(pass.isValid()&&pass!=layer.colour)continue;
        if(layer.path.isEmpty())continue;
        page.layers.append({t.map(layer.path),layer.colour,result.centreline});
    }
    exporting::validate(page,exporting::Svg,300);
    return page;
}
inline void writePasses(const exporting::Page &page,const QTemporaryDir &dir){
    exporting::writeFile(dir.filePath("all-colours.svg"),page,exporting::Svg,300);
    int index=0;
    for(auto colour:page.colours()){
        auto name=QString("pass-%1-%2.svg").arg(++index,2,10,QChar('0')).arg(colour.mid(1));
        exporting::writeFile(dir.filePath(name),page.separate(colour),exporting::Svg,300);
    }
}
inline QString exportPasses(const exporting::Page &page,const QString &parent){
    QTemporaryDir dir(QDir(parent).filePath("Omega-trace-XXXXXX"));
    if(!dir.isValid())throw QString("Cannot create the SVG set folder.");
    writePasses(page,dir);
    dir.setAutoRemove(false);return dir.path();
}
}
