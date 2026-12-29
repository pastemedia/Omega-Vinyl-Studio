// Follow a drag knife's pivot ahead of its tip. At each change of direction
// the pivot swings about the fixed tip before moving along the next edge.
function toolPath(points,offset,extra,budget,fine,stats,pivotStep) {
    if(!offset&&!extra)return points;
    var result=[],end=points.length-1,closed=String(points[0])===String(points[end]);
    var lastAngle=null;
    function emit(p,angle){
        var x=Math.round(p[0]+offset*Math.cos(angle)),y=Math.round(p[1]+offset*Math.sin(angle));
        var prev=result[result.length-1];
        if(!prev||x!==prev[0]||y!==prev[1])result.push([x,y]);
        if(result.length>budget)throw Error("Too many compensated points. Simplify the job.");
    }
    function edge(i,limit){
        var p=points[i],q=points[i+1],dx=q[0]-p[0],dy=q[1]-p[1];
        var len=Math.sqrt(dx*dx+dy*dy),angle=Math.atan2(dy,dx);
        if(!len)return 0;
        if(offset&&lastAngle!==null){
            var diff=angle-lastAngle;
            var turn=Math.atan2(Math.sin(diff),Math.cos(diff));
            // Fine mode caps pivot chord sag at half a device unit before rounding.
            var step=Math.PI/12;
            if(fine&&Math.abs(turn)>=Math.PI/3){
                // Use finer angular steps around the tips of acute letters.
                step=Math.abs(turn)>=2*Math.PI/3?Math.PI/36:Math.PI/24;
                if(stats)stats.pivots++;
            }
            if(fine&&offset>0.5)step=Math.min(step,2*Math.acos(1-0.5/offset));
            // A smaller angular cap only refines the arc. Keep the calibrated radius.
            if(pivotStep)step=Math.min(step,pivotStep*Math.PI/180);
            var steps=Math.ceil(Math.abs(turn)/step);
            for(var j=1;j<steps;j++)emit(p,lastAngle+turn*j/steps);
        }
        emit(p,angle);
        var travel=Math.min(len,limit);
        emit([p[0]+dx*travel/len,p[1]+dy*travel/len],angle);
        lastAngle=angle;
        return travel;
    }
    for(var i=0;i<end;i++)edge(i,Infinity);
    if(closed){
        // Finish the swivel at the seam even when no repeat cut was requested.
        if((fine||pivotStep)&&offset&&!extra)edge(0,0);
        for(var k=0;k<end&&extra>0;k++)extra-=edge(k,extra);
        if(extra>1e-6)throw Error("Overcut exceeds a contour perimeter. Reduce overcut.");
    }
    return result;
}

// Single pass on the calibrated integer grid. Never smooth open strokes,
// consecutive vertices, or a corner turning by more than twelve degrees.
function fineContour(p,units,stats){
    var n=p.length-1;
    if(n<3||String(p[0])!==String(p[n]))return p;
    var out=[p[0]],skip=false,cos=Math.cos(Math.PI/15);
    for(var i=1;i<n;i++){
        var a=p[i-1],b=p[i],c=p[i+1];
        var x=b[0]-a[0],y=b[1]-a[1],u=c[0]-b[0],v=c[1]-b[1];
        var dot=x*u+y*v,cross=x*v-y*u,chord=(x+u)*(x+u)+(y+v)*(y+v);
        if(!skip&&n>=6&&dot>0&&dot*dot>=cos*cos*(x*x+y*y)*(u*u+v*v)&&
           chord<=4*units*units&&cross*cross<=chord){
            stats.smoothed++;skip=true;continue;
        }
        skip=false;out.push(b);
    }
    out.push(p[n]);
    // Start a small loop on a straight run, away from the fragile corner.
    var best=-1,clearance=0,split=0,l=Infinity,t=Infinity,r=-Infinity,h=-Infinity;
    // A tiny counter with up to six sides may have no 1 mm edge.
    // Keep sub-millimetre candidates separate so larger loops and ordinary
    // starts are unchanged. Require 0.25 mm clearance to both endpoints.
    var tiny=-1,tinyClearance=0,tinySplit=0;
    for(var k=0;k<out.length-1;k++){
        var pt=out[k],dx=out[k+1][0]-pt[0],dy=out[k+1][1]-pt[1];
        l=Math.min(l,pt[0]);r=Math.max(r,pt[0]);t=Math.min(t,pt[1]);h=Math.max(h,pt[1]);
        var length=dx*dx+dy*dy;
        var shortEdge=length<units*units;
        if((!shortEdge||(n<=6&&length>=units*units/4))&&length/4>clearance){
            // Only split at an exact grid point on the original edge.
            var a0=Math.abs(dx),b0=Math.abs(dy);
            while(b0){var rem=a0%b0;a0=b0;b0=rem;}
            // Maximise distance to the nearer corner. A shorter edge can
            // offer a better start when a long diagonal has few grid points.
            if(a0>=2){
                var fraction=Math.floor(a0/2)/a0;
                var margin=length*fraction*fraction;
                if(shortEdge){
                    if(margin>=units*units/16&&margin>tinyClearance){
                        tiny=k;tinyClearance=margin;tinySplit=fraction;
                    }
                }else if(margin>clearance){best=k;clearance=margin;split=fraction;}
            }
        }
    }
    if(best<0&&tiny>=0&&Math.max(r-l,h-t)<=3*units){best=tiny;split=tinySplit;}
    if(best<0||Math.max(r-l,h-t)>25*units)return out;
    var mid=[0,1].map(function(axis){
        return out[best][axis]+Math.round((out[best+1][axis]-out[best][axis])*split);
    });
    stats.starts++;
    return [mid].concat(out.slice(best+1,-1),out.slice(0,best+1),[mid]);
}

function testPattern(w,h,options,pattern,cell) {
    function trial(paths){
        if(cell!==undefined){
            if(cell!==Math.floor(cell)||cell<0||cell>8)throw Error("Invalid calibration cell");
            paths=paths.map(function(path){
                return path.map(function(p){return [p[0]+25*(cell%3),p[1]-25*Math.floor(cell/3)];});
            });
        }
        return prepare(paths,w,h,1,0,false,false,40,null,options);
    }
    if(pattern===5||pattern===6||pattern===7){
        // Closed A and E outlines with a counter, acute tips and inside corners.
        // Keep the same nominal centre for all sizes on the 25 mm cell pitch.
        var size=pattern===5?8:pattern===6?5:3,scale=size/8;
        var letters=[
            [[2.25,3],[3,5.5],[3.75,3],[2.25,3]],
            [[0,0],[2.25,8],[3.75,8],[6,0],[4.5,0],[4.125,1.5],[1.875,1.5],[1.5,0],[0,0]],
            [[8,0],[8,8],[13,8],[13,6.5],[9.5,6.5],[9.5,4.75],[12.5,4.75],
             [12.5,3.25],[9.5,3.25],[9.5,1.5],[13,1.5],[13,0],[8,0]]
        ];
        return trial(letters.map(function(path){
            return path.map(function(p){return [12.5+(p[0]-6.5)*scale,h-12.5-(p[1]-4)*scale];});
        }));
    }
    if(pattern===9){
        // 3 mm figure eight. Cut both six-sided counters before the outline.
        function counter(y){
            return [[-.35,y-.35],[.35,y-.35],[.5,y],[.35,y+.35],[-.35,y+.35],[-.5,y],[-.35,y-.35]];
        }
        var outline=[[-.7,-1.5],[.7,-1.5],[1,-1.2],[1,-.3],[.75,0],[1,.3],[1,1.2],
                     [.7,1.5],[-.7,1.5],[-1,1.2],[-1,.3],[-.75,0],[-1,-.3],[-1,-1.2],[-.7,-1.5]];
        return trial([counter(-.7),counter(.7),outline].map(function(path){
            return path.map(function(p){return [12.5+p[0],h-12.5-p[1]];});
        }));
    }
    if(pattern===8){
        // A triangular opening and a concave star in one coupon.
        var star=[];
        for(var k=0;k<10;k++){
            var theta=Math.PI/2+k*Math.PI/5,r=k%2?3.5:8;
            star.push([12.5+r*Math.cos(theta),h-12.5-r*Math.sin(theta)]);
        }
        star.push(star[0]);
        return trial([[[11,h-11],[14,h-11],[12.5,h-14],[11,h-11]],star]);
    }
    if(pattern===3)return trial([[[5,h-5],[10,h-5],[10,h-10],[15,h-10],[15,h-15],[20,h-15],[20,h-20]]]);
    if(pattern===4)return trial([[[5,h-5],[20,h-20]],[[5,h-20],[20,h-5]]]);
    if(pattern===1){
        var circle=[];
        for(var i=0;i<64;i++){
            var a=i*Math.PI/32;
            circle.push([12.5+7.5*Math.cos(a),h-12.5+7.5*Math.sin(a)]);
        }
        circle.push(circle[0]);
        return trial([circle,[[8,h-12.5],[12.5,h-17],[17,h-12.5],[12.5,h-8],[8,h-12.5]]]);
    }
    if(pattern===2)return trial([[[5,h-5],[20,h-5],[20,h-20],[15,h-20],[15,h-15],[10,h-15],[10,h-10],[5,h-10],[5,h-5]]]);

    // A single 15 mm square with a triangle, 5 mm from the lower-left origin.
    return trial([[[5,h-5],[20,h-5],[20,h-20],[5,h-20],[5,h-5]],
                    [[8,h-8],[17,h-8],[12.5,h-17],[8,h-8]]]);
}

// Compare device-grid geometry without rewriting the actual tool path.
// Ignore points on a straight run, but retain reversals and retraced edges.
function comparisonVertices(p,closed){
    function straight(a,b,c){
        var x=b[0]-a[0],y=b[1]-a[1],u=c[0]-b[0],v=c[1]-b[1];
        return x*v===y*u && x*u+y*v>0;
    }
    var result=[],n=p.length-(closed?1:0);
    for(var j=0;j<n;j++){
        if((closed||(j>0&&j<n-1))&&straight(p[(j+n-1)%n],p[j],p[(j+1)%n]))continue;
        result.push(p[j]);
    }
    return result;
}
// Least cyclic shift, including contours that visit a vertex more than once.
function contourKey(points,closed){
    var a=points.map(String),n=a.length,i=0,j=1,k=0;
    if(!closed)return "O"+a.join("/");
    while(i<n&&j<n&&k<n){
        var x=a[(i+k)%n],y=a[(j+k)%n];
        if(x===y){k++;continue;}
        if(x>y){i+=k+1;if(i===j)i++;}
        else {j+=k+1;if(i===j)j++;}
        k=0;
    }
    var start=Math.min(i,j);
    return "C"+a.slice(start).concat(a.slice(0,start)).join("/");
}
// Plan in the original artwork grid. Mirror, repeat and calibrate each path
// through the same pipeline as the artwork. Rectangles include holes and dots.
function weedLayout(paths,settings,pad,units,offset,scale,resolution){
    var mode=settings.mode,spacing=settings.spacing,protect=settings.protect;
    if(["box","rows","columns","panels","letters"].indexOf(mode)<0||
       !isFinite(spacing)||spacing<0||spacing>5000||!isFinite(protect)||protect<0||protect>50||
       ["both","art","weed"].indexOf(settings.output)<0)throw Error("Check weeding options.");
    // Allow both knife pivots plus grid and final device rounding.
    var clearance=Math.ceil((2*offset+2+units/resolution)/scale);
    if(pad<clearance)throw Error("Increase weed margin to at least "+(clearance/units).toFixed(3)+" mm for this blade and scale.");
    var strips=Math.ceil(spacing*units),lines=[],boxes=[],area=0,protectedCount=0;
    function union(a,b){
        return [Math.min(a[0],b[0]),Math.min(a[1],b[1]),Math.max(a[2],b[2]),Math.max(a[3],b[3])];
    }
    function expand(a,d){return [a[0]-d,a[1]-d,a[2]+d,a[3]+d];}
    function measure(a){return (a[2]-a[0])*(a[3]-a[1]);}
    function frame(a){
        area+=measure(a);
        boxes.push([[a[0],a[1]],[a[2],a[1]],[a[2],a[3]],[a[0],a[3]],[a[0],a[1]]]);
    }
    var outer=paths[0].box;
    var zones=paths.map(function(path){
        var a=path.box;
        outer=union(outer,a);
        var small=protect>0&&Math.min(a[2]-a[0],a[3]-a[1])<=protect*units;
        if(small)protectedCount++;
        return {box:a,guard:small?pad:Math.max(clearance,Math.ceil(pad/2))};
    });
    outer=expand(outer,pad);
    if(mode==="letters"){
        var groups=[],checks=0;
        zones.forEach(function(zone){
            var box=expand(zone.box,pad),guard=zone.guard;
            // Recheck after every merge: a larger rectangle may enclose another glyph.
            for(var i=groups.length-1;i>=0;){
                if(++checks>4000000)throw Error("Too many letter boxes. Try panels or a smaller selection.");
                var g=groups[i],a=g.box;
                var gap=Math.max(clearance,guard===pad||g.guard===pad?pad:0);
                if(box[0]>a[2]+gap||a[0]>box[2]+gap||box[1]>a[3]+gap||a[1]>box[3]+gap){i--;continue;}
                box=union(box,a);guard=Math.max(guard,g.guard);
                groups.splice(i,1);i=groups.length-1;
            }
            groups.push({box:box,guard:guard});
        });
        groups.forEach(function(group){frame(group.box);});
    }else{
        frame(outer);
        // Only split between disjoint projections. Each panel row can then
        // choose its own vertical gaps, including staggered rows of type.
        function split(items,axis,lo,hi,partition){
            var sorted=items.slice().sort(function(a,b){return a.box[axis]-a.guard-(b.box[axis]-b.guard);});
            var end=sorted[0].box[axis+2]+sorted[0].guard,first=0;
            for(var i=1;i<sorted.length;i++){
                var z=sorted[i],start=z.box[axis]-z.guard,mid=Math.floor((end+start)/2);
                if(start>end&&mid-lo>=strips&&hi-mid>=strips){
                    partition(sorted.slice(first,i),lo,mid);first=i;lo=mid;
                }
                end=Math.max(end,z.box[axis+2]+z.guard);
            }
            partition(sorted.slice(first),lo,hi);
        }
        function row(items,top,bottom){
            if(bottom!==outer[3])lines.push([[outer[0],bottom],[outer[2],bottom]]);
            if(mode==="panels"||mode==="columns")
                split(items,0,outer[0],outer[2],function(group,l,r){
                    if(r!==outer[2])lines.push([[r,top],[r,bottom]]);
                });
        }
        if(mode==="rows"||mode==="panels")split(zones,1,outer[1],outer[3],row);
        else if(mode==="columns")row(zones,outer[1],outer[3]);
    }
    return {lines:lines,boxes:boxes,extent:outer,area:area,outer:measure(outer),protectedCount:protectedCount,clearance:clearance};
}

function prepare(input,w,h,n,gap,mirror,border,units,enabled,options) {
    if (!input.length) throw Error("Nothing to cut");
    if (!(w>0 && h>0 && units>0 && n>=1 && n<=500 && n===Math.floor(n) && gap>=0))
        throw Error("Invalid job settings");
    var seen={}, paths=[], left=Infinity,top=Infinity,right=-Infinity,bottom=-Infinity;
    var duplicates=0, open=0, count=0, edges={},shared=0,examples=[];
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
        var vertices=comparisonVertices(p,closed);
        var id=[contourKey(vertices,closed),contourKey(vertices.slice().reverse(),closed)].sort()[0];
        if(seen[id]){
            duplicates++;
            if(examples.length<6)examples.push("#"+(index+1)+" = #"+seen[id]);
            return;
        }
        seen[id]=index+1;
        count+=p.length;
        if(count*n>500000)throw Error("Simplify the job or reduce copies");
        for(var e=closed?0:1;e<vertices.length;e++){
            var a=String(vertices[(e+vertices.length-1)%vertices.length]),b=String(vertices[e]);
            var edge=a<b?a+"/"+b:b+"/"+a;
            if(edges[edge])shared++;
            edges[edge]=true;
        }
        if(!closed)open++;
        var area=0;
        for(var i=1;i<p.length;i++)area+=p[i-1][0]*p[i][1]-p[i][0]*p[i-1][1];
        var box=[Infinity,Infinity,-Infinity,-Infinity];
        p.forEach(function(pt){
            for(var axis=0;axis<2;axis++){
                box[axis]=Math.min(box[axis],pt[axis]);
                box[axis+2]=Math.max(box[axis+2],pt[axis]);
            }
        });
        var boxLast=options&&options.lastBox&&index===input.length-1;
        var rank=closed?(box[2]-box[0])*(box[3]-box[1]):-1;
        paths.push({points:p,box:box,rank:rank,area:boxLast?Infinity:(closed?Math.abs(area):0),kind:boxLast?"Box":"Art"});
    });
    if(!paths.length)throw Error("Nothing to cut");
    // A strictly enclosed loop has smaller bounds even for winding paths
    // whose signed areas cancel. Keep open strokes first and weed boxes last.
    paths.sort(function(a,b){
        if(a.kind==="Art"&&b.kind==="Art"){
            if(a.rank!==b.rank)return a.rank-b.rank;
        }
        return a.area-b.area;
    });
    var weedMM=options&&options.weedMM!==undefined?options.weedMM:3;
    if(border&&(!isFinite(weedMM)||weedMM<1||weedMM>50))throw Error("Weed border must be 1 to 50 mm");
    var pad=border?Math.ceil(weedMM*units-1e-7):0, step=right-left+2*pad+Math.round(gap*units);
    var W=Math.floor(w*units),H=Math.floor(h*units+1e-7);
    if(!(options&&options.weeding)&&(left<pad||top<pad||right+pad+(n-1)*step>W||bottom+pad>H))
        throw Error("Job exceeds material. Check position, copies and any weed margin.");
    options=options||{};
    function setting(key,max,integer){
        var v=options[key]===undefined?0:options[key];
        if(typeof v!=="number"||!isFinite(v)||v<0||v>max||(integer&&v!==Math.floor(v)))
            throw Error("Invalid cutter setting: "+key);
        return v;
    }
    var offset=setting("offset",2,false)*units,extra=setting("overcut",5,false)*units;
    var pivotStep=setting("pivotStep",10,true);
    if([0,3,5,10].indexOf(pivotStep)<0)throw Error("Invalid corner step");
    var speed=setting("speed",100,true),force=setting("force",100,true);
    var sx=options.scaleX===undefined?1:setting("scaleX",1.1,false);
    var sy=options.scaleY===undefined?1:setting("scaleY",1.1,false);
    if(sx<0.9||sy<0.9)throw Error("Invalid calibration");
    var kinds=[],bounds=[],out=[],nominal=[],cmd=["IN;PA;"],budget=500000;
    if(speed)cmd.push("VS"+speed+";");
    if(force)cmd.push("FS"+force+";");
    var detail={smoothed:0,starts:0,pivots:0,limited:0,small:0},processed={};
    // Audit after compensation on the final cutter grid. Keep the original
    // commands intact because nominally different features may coincide here.
    var deviceSeen={},deviceRepeats=0,deviceExamples=[];
    function checkDevicePath(path){
        var grid=[],resolution=options.resolution||units;
        path.forEach(function(pt){
            var x=Math.round(pt[0]*resolution/units),y=Math.round(pt[1]*resolution/units);
            var last=grid[grid.length-1];
            if(!last||last[0]!==x||last[1]!==y)grid.push([x,y]);
        });
        if(grid.length<2)return;
        var closed=String(grid[0])===String(grid[grid.length-1]);
        var verts=comparisonVertices(grid,closed);
        var key=[contourKey(verts,closed),contourKey(verts.slice().reverse(),closed)].sort()[0];
        var id=out.length+1;
        if(deviceSeen[key]){
            deviceRepeats++;
            if(deviceExamples.length<6)deviceExamples.push("#"+id+" = #"+deviceSeen[key]);
        }else deviceSeen[key]=id;
    }
    function add(p,kind){
        if(sx!==1||sy!==1)p=p.map(function(pt){
            return [Math.round(pt[0]*sx),Math.round(pt[1]*sy)];
        });
        var fine=options.fine&&kind==="Art";
        if(fine&&String(p[0])===String(p[p.length-1])){
            p=fineContour(p,units,detail);
            var verts=comparisonVertices(p,true);
            var key=[contourKey(verts,true),contourKey(verts.slice().reverse(),true)].sort()[0];
            if(processed[key]){duplicates++;return;}
            processed[key]=true;
        }
        var box=[Infinity,Infinity,-Infinity,-Infinity];
        p.forEach(function(pt){
            for(var axis=0;axis<2;axis++){
                box[axis]=Math.min(box[axis],pt[axis]);
                box[axis+2]=Math.max(box[axis+2],pt[axis]);
            }
        });
        bounds.push(box);kinds.push(kind||"Art");
        if(offset||extra)nominal.push(p);
        var repeat=extra;
        if(fine&&String(p[0])===String(p[p.length-1])&&Math.max(box[2]-box[0],box[3]-box[1])<=25*units){
            detail.small++;
            // Leave at least half the entry segment untouched on the repeat.
            var dx=p[1][0]-p[0][0],dy=p[1][1]-p[0][1];
            repeat=Math.min(extra,Math.floor(Math.sqrt(dx*dx+dy*dy)/2));
            if(repeat<extra)detail.limited++;
        }
        p=toolPath(p,offset,repeat,budget,fine,detail,kind==="Art"?pivotStep:0);
        if(p.length<2||!p.some(function(pt){return pt[0]!==p[0][0]||pt[1]!==p[0][1];}))
            throw Error("A path collapses at this calibration. Enlarge the artwork.");
        budget-=p.length;
        if(budget<0)throw Error("Too many plotter points.");
        for(var k=0;k<p.length;k++)
            if(p[k][0]<0||p[k][1]<0||p[k][0]>W||p[k][1]>H)
                throw Error("Calibration or blade compensation exceeds the material. Increase the margin.");
        if(kind==="Art"&&(offset||extra||sx!==1||sy!==1||options.resolution<units||n>1))
            checkDevicePath(p);
        out.push(p);
        cmd.push("PU"+p[0]+";");
        for(var i=1;i<p.length;i++)cmd.push("PD"+p[i]+";");
        cmd.push("PU;");
    }
    // Split only empty bands between complete contour projections.
    function channels(axis){
        if(!border||!options.lines)return [];
        var sorted=paths.slice().sort(function(a,b){return a.box[axis]-b.box[axis];});
        var end=sorted[0].box[axis+2],cuts=[];
        sorted.forEach(function(path){
            var start=path.box[axis];
            if(start-end>=Math.ceil((4*units+2*offset)/0.9))cuts.push(Math.round((start+end)/2));
            end=Math.max(end,path.box[axis+2]);
        });
        return cuts;
    }
    var studio=options.weeding,report=null;
    if(studio){
        if(!border||options.lastBox)throw Error("Weeding requires an independent margin.");
        var layout=weedLayout(paths,studio,pad,units,offset,Math.min(sx,sy),options.resolution||units);
        // Inactive colours define the shared mirror axis and copy pitch only.
        var extent=layout.extent,firstX=mirror?left+right-extent[2]:extent[0],lastX=mirror?left+right-extent[0]:extent[2];
        if(firstX<0||extent[1]<0||lastX+(n-1)*step>W||extent[3]>H)
            throw Error("Weed frame exceeds material. Check placement, copies and margin.");
        if(n>1&&step-(lastX-firstX)<=layout.clearance)
            throw Error("Increase copy spacing to keep adjacent weed cuts separate.");
        report={boxes:layout.boxes.length*n,lines:layout.lines.length*n,protectedCount:layout.protectedCount*n,
            area:layout.area*n/(units*units),outer:layout.outer*n/(units*units),output:studio.output};
    }
    var vertical=channels(0),horizontal=channels(1);
    for(var j=0;j<n;j++){
        if(!studio||studio.output!=="weed")paths.forEach(function(path){
            add(path.points.map(function(a){
                return [(mirror?left+right-a[0]:a[0])+j*step,H-a[1]];
            }),path.kind);
        });
        if(border&&!studio){
            var l=left+j*step-pad,r=right+j*step+pad,t=H-top+pad,b=H-bottom-pad;
            vertical.forEach(function(x){
                x=(mirror?left+right-x:x)+j*step;
                add([[x,t],[x,b]],"Line");
            });
            horizontal.forEach(function(y){add([[l,H-y],[r,H-y]],"Line");});
            add([[l,t],[r,t],[r,b],[l,b],[l,t]],"Box");
        }
    }
    if(studio&&studio.output!=="art"){
        function finish(items,kind){
            for(var copy=0;copy<n;copy++)items.forEach(function(points){
                add(points.map(function(a){return [(mirror?left+right-a[0]:a[0])+copy*step,H-a[1]];}),kind);
            });
        }
        finish(layout.lines,"Line");finish(layout.boxes,"Box");
        if(studio.output==="weed"){open=0;duplicates=0;shared=0;examples=[];}
    }
    return {paths:out,deviceRepeats:deviceRepeats,deviceExamples:deviceExamples,weeding:report,detail:detail,nominal:nominal,kinds:kinds,bounds:bounds,footprint:studio?report.outer:(right-left+2*pad)*(bottom-top+2*pad)*n/(units*units),hpgl:cmd.join(""),open:open,duplicates:duplicates,shared:shared,examples:examples};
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

// Uncorrected pen geometry. Short witness marks sit outside the two rails.
function travelReference(span){
    if([100,250,500,1000,2000,5000].indexOf(span)<0)throw Error("Unsupported travel length");
    var paths=[[[10,10],[110,10],[110,span+10],[10,span+10],[10,10]]];
    for(var y=250;y<span;y+=250){
        paths.push([[4,y+10],[8,y+10]],[[112,y+10],[116,y+10]]);
    }
    return prepare(paths,120,span+20,1,0,false,false,40);
}
