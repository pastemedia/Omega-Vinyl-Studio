// Grouped copies stay intact. First find the shortest row combination for
// each possible panel quantity, then split the run at feasible panel breaks.
inline Pack rollRows(QSizeF box,const Settings &s){
    const int n=s.copies;
    const double width=s.width-2*s.margin;
    struct RowChoice{double height=1e100;int pieces=0;bool turn=false;};
    struct Split{double total=1e100;int pieces=0,panels=0;};
    QVector<RowChoice> rows(n+1);
    QVector<Split> split(n+1);
    rows[0].height=split[0].total=0;
    for(int k=1;k<=n;++k){
        for(int turn=0;turn<=(s.rotate?1:0);++turn){
            double w=roundUp(turn?box.height():box.width());
            double h=roundUp(turn?box.width():box.height());
            for(int m=1;m<=k&&m*w+(m-1)*s.gap<=width+1e-7;++m){
                double used=h+(k==m?0:s.gap+rows[k-m].height);
                if(used<rows[k].height-1e-7)rows[k]={used,m,bool(turn)};
            }
        }
        for(int m=k;m>=1;--m){
            double length=roundUp(rows[m].height+2*s.margin);
            if(length>s.height+1e-7||split[k-m].total>=1e99)continue;
            double total=length+split[k-m].total;
            int panels=1+split[k-m].panels;
            if(total<split[k].total-1e-7||(qAbs(total-split[k].total)<1e-7&&panels<split[k].panels))
                split[k]={total,m,panels};
        }
    }
    Pack out;
    if(!split[n].pieces)return out;
    for(int k=n;k>0;k-=split[k].pieces){
        int m=split[k].pieces;
        int sheet=out.lengths.size();
        out.lengths<<roundUp(rows[m].height+2*s.margin);
        double y=s.margin;
        while(m>0){
            auto row=rows[m];
            double w=roundUp(row.turn?box.height():box.width());
            for(int i=0;i<row.pieces;++i)
                out.placements.append({0,sheet,{s.margin+i*(w+s.gap),y},row.turn});
            y+=roundUp(row.turn?box.width():box.height())+s.gap;
            m-=row.pieces;
        }
    }
    out.total=split[n].total;
    return out;
}
