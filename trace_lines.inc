// Zhang-Suen thinning. A one-pixel frame makes border strokes behave like
// interior strokes. Only neighbours of a deletion need to be tested again.
inline bool centrePaths(const QVector<int> &labels,int w,int colour,QVector<QPolygonF> &out){
    const int h=labels.size()/w,stride=w+2;
    const int d[]={-stride,-stride+1,1,stride+1,stride,stride-1,-1,-stride-1};
    QVector<quint8> ink((h+2)*stride),queued(ink.size());
    for(int i=0;i<labels.size();++i)if(labels[i]==colour)ink[(i/w+1)*stride+1+i%w]=1;
    QVector<int> work[2],drop;
    auto enqueue=[&](int i){
        if(!ink[i])return;
        for(int phase:{0,1})if(!(queued[i]&(1<<phase))){
            queued[i]|=1<<phase;work[phase]<<i;
        }
    };
    for(int i=stride+1;i<ink.size()-stride-1;++i)
        if(ink[i]&&(!ink[i-1]||!ink[i+1]||!ink[i-stride]||!ink[i+stride]))enqueue(i);
    while(!work[0].isEmpty()||!work[1].isEmpty()){
        for(int phase:{0,1}){
            drop.clear();
            for(int i:work[phase]){
                queued[i]&=~(1<<phase);
                if(!ink[i])continue;
                int n=0,transitions=0;
                for(int k=0;k<8;++k){
                    n+=ink[i+d[k]];
                    if(!ink[i+d[k]]&&ink[i+d[(k+1)%8]])++transitions;
                }
                if(n<2||n>6||transitions!=1)continue;
                bool north=ink[i-stride],east=ink[i+1],south=ink[i+stride],west=ink[i-1];
                if(phase==0?(east&&south&&(north||west)):(north&&west&&(east||south)))continue;
                drop<<i;
            }
            work[phase].clear();
            for(int i:drop)ink[i]=0;
            for(int i:drop)for(int step:d)enqueue(i+step);
        }
    }

    // Build undirected edges. Suppress diagonal shortcuts at 90-degree bends.
    QVector<quint8> edges(ink.size()),degree(ink.size());
    int count=0;
    for(int i=0;i<ink.size();++i)if(ink[i]){
        for(int k=0;k<8;++k){
            if(!ink[i+d[k]])continue;
            if((k&1)&&(ink[i+d[k-1]]||ink[i+d[(k+1)%8]]))continue;
            edges[i]|=1<<k;++degree[i];
            if(++count>240000)return false;
        }
    }
    auto point=[stride](int i){return QPointF(i%stride-.5,i/stride-.5);};
    // First walk from endpoints and junctions. The remaining edges are cycles.
    for(int pass:{0,1})for(int i=0;i<edges.size();++i){
        if(!pass&&degree[i]==2)continue;
        while(edges[i]){
            int at=i;
            QPolygonF line;line<<point(at);
            do{
                int k=0;while(!(edges[at]&(1<<k)))++k;
                edges[at]&=~(1<<k);at+=d[k];
                edges[at]&=~(1<<((k+4)%8));line<<point(at);
            }while(degree[at]==2&&edges[at]);
            out<<line;
        }
    }
    return true;
}
