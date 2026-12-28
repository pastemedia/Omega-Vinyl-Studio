// Input is ARGB32. Auto removal only visits the background connected to an edge.
inline QColor edgeColour(const QImage &image){
    QVector<Bin> histogram(32768);
    int best=-1,transparent=0;
    auto count=[&](int x,int y){
        QRgb c=image.pixel(x,y);
        if(qAlpha(c)<128){++transparent;return;}
        int k=bucket(c);histogram[k].add(c);
        if(best<0||histogram[k].n>histogram[best].n)best=k;
    };
    for(int x=0;x<image.width();++x){count(x,0);count(x,image.height()-1);}
    for(int y=1;y<image.height()-1;++y){count(0,y);count(image.width()-1,y);}
    if(best<0||histogram[best].n<=transparent)return {};
    return QColor::fromRgb(histogram[best].mean());
}
inline QImage maskImage(QImage image,const Settings &s,Result &result){
    if(!s.background)return image;
    int w=image.width(),h=image.height();
    result.removed=s.background==2?s.sample:edgeColour(image);
    if(!result.removed.isValid())return image;
    auto *pixels=reinterpret_cast<QRgb*>(image.bits());
    const int stride=image.bytesPerLine()/4;
    QRgb target=result.removed.rgb();
    QVector<int> queue;
    auto visit=[&](int x,int y){
        QRgb &c=pixels[y*stride+x];
        if(qAlpha(c)<128||distance(c,target)>s.range*s.range)return;
        c=0;++result.backgroundPixels;
        if(s.background==1)queue<<y*w+x;
    };
    if(s.background!=1){
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)visit(x,y);
        return image;
    }
    for(int x=0;x<w;++x){visit(x,0);visit(x,h-1);}
    for(int y=0;y<h;++y){visit(0,y);visit(w-1,y);}
    for(int i=0;i<queue.size();++i){
        int x=queue[i]%w,y=queue[i]/w;
        if(x)visit(x-1,y);
        if(x+1<w)visit(x+1,y);
        if(y)visit(x,y-1);
        if(y+1<h)visit(x,y+1);
    }
    return image;
}

// Remove isolated islands before vectorisation, without filling holes.
inline void despeckle(QVector<int> &labels,int w,int minimum){
    if(minimum<=1)return;
    QBitArray seen(labels.size());
    QVector<int> queue;
    for(int i=0;i<labels.size();++i){
        if(labels[i]<0||seen.testBit(i))continue;
        int colour=labels[i];queue.clear();queue<<i;seen.setBit(i);
        for(int j=0;j<queue.size();++j){
            int k=queue[j],x=k%w;
            for(int dy:{-w,0,w})for(int dx:{-1,0,1}){
                int next=k+dy+dx;
                if(x+dx<0||x+dx>=w||next<0||next>=labels.size())continue;
                if(labels[next]==colour&&!seen.testBit(next)){seen.setBit(next);queue<<next;}
            }
        }
        if(queue.size()<minimum)for(int k:queue)labels[k]=-1;
    }
}
