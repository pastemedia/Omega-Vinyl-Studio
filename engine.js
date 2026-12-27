function prepare(input,w,h,n,gap,mirror,border,units,enabled) {
    if (!input.length) throw Error("Nothing to cut");
    if (!(w>0 && h>0 && units>0 && n>=1 && n<=500 && n===Math.floor(n) && gap>=0))
        throw Error("Invalid job settings");
    var seen={}, paths=[], left=Infinity,top=Infinity,right=-Infinity,bottom=-Infinity;
    var duplicates=0, open=0, count=0;
    input.forEach(function(raw,index){
        var p=[];
        raw.forEach(function(a){
            if(!isFinite(a[0])||!isFinite(a[1])) throw Error("Invalid point");
            var x=Math.round(a[0]*units),y=Math.round(a[1]*units);
            if(!p.length||p[p.length-1][0]!==x||p[p.length-1][1]!==y)p.push([x,y]);
            left=Math.min(x,left); top=Math.min(y,top);
            right=Math.max(x,right); bottom=Math.max(y,bottom);
        });
        // Use all visible colours for shared mirror axes and copy spacing.
        if(enabled && !enabled[index])return;
        if(p.length<2) throw Error("Path too small for device resolution");
        var closed=String(p[0])===String(p[p.length-1]);
        function key(a){
            if(!closed)return a.join("/");
            a=a.slice(0,-1);
            var k=0;
            for(var i=1;i<a.length;i++) if(String(a[i])<String(a[k]))k=i;
            return a.slice(k).concat(a.slice(0,k)).join("/");
        }
        var id=[key(p),key(p.slice().reverse())].sort()[0];
        if(seen[id]){duplicates++;return;}
        seen[id]=1;
        if(!closed)open++;
        var area=0;
        for(var i=1;i<p.length;i++)area+=p[i-1][0]*p[i][1]-p[i][0]*p[i-1][1];
        count+=p.length;
        paths.push({points:p,area:closed?Math.abs(area):0});
    });
    if(!paths.length)throw Error("Nothing to cut");
    if(count*n>500000)throw Error("Simplify the job or reduce copies");
    paths.sort(function(a,b){return a.area-b.area;});
    var pad=border?3*units:0, step=right-left+2*pad+Math.round(gap*units);
    var W=Math.floor(w*units),H=Math.floor(h*units);
    if(left<pad||top<pad||right+pad+(n-1)*step>W||bottom+pad>H)
        throw Error("Job exceeds material. Check position, copies and 3 mm weed margin.");
    var out=[],cmd=["IN;PA;"];
    function add(p){
        out.push(p);
        cmd.push("PU"+p[0]+";");
        for(var i=1;i<p.length;i++)cmd.push("PD"+p[i]+";");
        cmd.push("PU;");
    }
    for(var j=0;j<n;j++){
        paths.forEach(function(path){
            add(path.points.map(function(a){
                return [(mirror?left+right-a[0]:a[0])+j*step,H-a[1]];
            }));
        });
        if(border){
            var l=left+j*step-pad,r=right+j*step+pad,t=H-top+pad,b=H-bottom-pad;
            add([[l,t],[r,t],[r,b],[l,b],[l,t]]);
        }
    }
    return {paths:out,hpgl:cmd.join(""),open:open,duplicates:duplicates};
}

// Outline foreground pixels with clockwise edges. Keep holes as independent contours.
function trace(rows){
    var edges={},keys=[],size=0;
    function edge(x,y,u,v){
        if(++size>120000)throw Error("Too many edges. Reduce noise or resolution.");
        var k=x+","+y;
        if(!edges[k]){edges[k]=[];keys.push(k);}
        edges[k].push([u,v]);
    }
    for(var y=0;y<rows.length;y++){
        for(var x=rows[y].indexOf("1");x>=0;x=rows[y].indexOf("1",x+1)){
            if(!y||rows[y-1][x]!=="1")edge(x,y,x+1,y);
            if(rows[y][x+1]!=="1")edge(x+1,y,x+1,y+1);
            if(!rows[y+1]||rows[y+1][x]!=="1")edge(x+1,y+1,x,y+1);
            if(rows[y][x-1]!=="1")edge(x,y+1,x,y);
        }
    }
    var out=[];
    keys.forEach(function(start){
        while(edges[start].length){
            var k=start,p=[start.split(",").map(Number)];
            do{
                var b=p[p.length-1],c=p[p.length-2],choices=edges[k];
                if(c&&choices.length===2){
                    var next=choices[0];
                    if((b[0]-c[0])*(next[1]-b[1])-(b[1]-c[1])*(next[0]-b[0])>0)choices.reverse();
                }
                var a=choices.pop();
                if(c&&(b[0]-c[0])*(a[1]-b[1])===(b[1]-c[1])*(a[0]-b[0]))p.pop();
                p.push(a); k=String(a);
            }while(k!==start);
            out.push(p);
        }
    });
    return out;
}
