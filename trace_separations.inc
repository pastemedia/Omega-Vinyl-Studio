// Resolve assignments once, in source colour space. Combining labels before
// island removal and tracing eliminates internal boundaries of touching inks.
inline QVector<QRgb> separate(const QVector<QRgb> &source,QVector<int> &labels,
                              const Settings &s,Result &result){
    QVector<QRgb> inks;
    QVector<int> lookup;
    result.detected=source;
    result.coverage.fill(0,source.size());
    for(auto rgb:source){
        QColor target=s.assignments.value(rgb,QColor::fromRgb(rgb));
        if(!target.isValid()){lookup<<-1;continue;}
        int index=inks.indexOf(target.rgb());
        if(index<0){index=inks.size();inks<<target.rgb();}
        lookup<<index;
    }
    for(auto &label:labels)if(label>=0){
        ++result.coverage[label];
        label=lookup[label];
    }
    return inks;
}

// Round only gentle turns. Trimming at most half each incident segment keeps
// neighbouring arcs in order. A quadratic deviates from the original vertex
// by at most half the trim distance. Sharp corners and endpoints stay fixed.
inline void appendContour(QPainterPath &path,const QPolygonF &p,const Settings &s){
    if(!s.curves||s.tolerance<=0||p.size()<4){
        path.addPolygon(p);if(p.isClosed())path.closeSubpath();return;
    }
    bool closed=p.isClosed();
    int n=p.size()-int(closed);
    double cutoff=std::cos(qMin(65,s.corner?s.corner:65)*std::acos(-1.)/180);
    QPointF start=closed?(p[n-1]+p[0])/2:p[0];
    path.moveTo(start);
    for(int i=closed?0:1;i<(closed?n:n-1);++i){
        QPointF a=p[(i+n-1)%n]-p[i],b=p[(i+1)%n]-p[i];
        double u=std::hypot(a.x(),a.y()),v=std::hypot(b.x(),b.y());
        double cosine=(u>0&&v>0)?-QPointF::dotProduct(a,b)/(u*v):0;
        if(cosine<=cutoff||cosine>.99999){path.lineTo(p[i]);continue;}
        double trim=qMin(2*s.tolerance,qMin(u,v)*.5);
        path.lineTo(p[i]+a*(trim/u));
        path.quadTo(p[i],p[i]+b*(trim/v));
    }
    if(closed)path.closeSubpath();else path.lineTo(p.last());
}
