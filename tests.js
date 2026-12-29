function check(ok){if(!ok)throw Error("Regression");}
var ring=trace(["111","101","111"]);
check(ring.length===2);
var job=prepare(ring.concat([ring[0].slice().reverse()]),10,10,2,1,false,false,40);
check(job.paths.length===4&&job.duplicates===1&&job.open===0);
check(job.hpgl.indexOf("IN;PA;PU80,360;")===0);
check(job.paths[2][0][0]===240);
var line=prepare([[[4,4],[6,5]]],10,10,1,0,true,true,40);
check(line.open===1&&line.paths.length===2&&line.hpgl.indexOf("PU240,240;PD160,200;")>0);
var failures=0;
[[],[[[-1,0],[1,1]]],[[[0,0],[11,0]]],[[[0,0],[0,0]]]].forEach(function(p){
try{prepare(p,10,10,1,0,false,false,40);}catch(e){failures++;}
});
check(failures===4);
check(trace(["10","01"]).length===2);
check(trace(["01","10"]).length===2);
check(trace(["00","00"]).length===0);
check(prepare([[[0,0],[10,10]]],10,10,1,0,false,false,40).hpgl==="IN;PA;PU0,400;PD400,0;PU;");
var art=[[[10,10],[20,20]],[[40,20],[45,25]]];
var all=prepare(art,100,60,2,5,true,false,40);
var one=prepare(art,100,60,2,5,true,false,40,[true,false]);
var two=prepare(art,100,60,2,5,true,false,40,[false,true]);
check(one.paths.length===2&&two.paths.length===2);
check(one.paths[0][0][0]===1800&&two.paths[0][0][0]===600);
check(one.paths[1][0][0]===3400&&two.paths[1][0][0]===2200);
check(JSON.stringify(all.paths)===JSON.stringify([one.paths[0],two.paths[0],one.paths[1],two.paths[1]]));
var plain=testPattern(600,400,{});
check(plain.hpgl===testPattern(60,45,{}).hpgl);
check(plain.paths.length===2&&plain.paths[0].length===4&&plain.paths[1].length===5);
check(plain.hpgl.indexOf("VS")===-1&&plain.hpgl.indexOf("FS")===-1);
var adjusted=testPattern(60,45,{speed:7,force:3,offset:0.25,overcut:0.5});
check(adjusted.hpgl.indexOf("IN;PA;VS7;FS3;")===0);
var square=adjusted.paths[1];
check(String(square[0])==="210,200"&&String(square[1])==="810,200");
check(String(square[square.length-1])==="230,200"&&square.length>10);
var openLine=prepare([[[1,1],[2,1]]],5,5,1,0,false,false,40,null,{offset:0.25,overcut:1});
check(openLine.hpgl==="IN;PA;PU50,160;PD90,160;PU;");
var cross=toolPath([[0,0],[2,0],[2,10],[0,0]],0,4,100);
check(String(cross[cross.length-1])==="2,2");
var rejected=0;
[{force:-2},{offset:3},{speed:1.5},{overcut:8},{offset:0.5}].forEach(function(settings){
    try{testPattern(20,20,settings);}catch(e){rejected++;}
});
check(rejected===5);
var divided=prepare(art,100,60,1,5,true,true,40,null,{lines:true});
check(divided.kinds.join()==="Art,Art,Line,Box");
check(divided.paths[2][0][0]===1000&&divided.footprint===861);
check(prepare(ring,10,10,1,1,false,false,40,null,{lines:true}).paths.length===2);
var scaled=prepare([[[1,2],[3,4]]],10,10,1,0,false,false,40,null,{scaleX:1.05,scaleY:0.95});
check(scaled.hpgl==="IN;PA;PU42,304;PD126,228;PU;");
var blocked=false;
try{prepare([[[1,2],[10,4]]],10,10,1,0,false,false,40,null,{scaleX:1.05});}catch(e){blocked=true;}
check(blocked);

var preflight=prepare([[[1,1],[5,1],[5,5],[1,5],[1,1]],[[3,1],[1,1],[1,5],[5,5],[5,1],[3,1]],
                       [[1,1],[5,1],[4,2]]],10,10,1,0,false,false,40);
check(preflight.duplicates===1&&preflight.examples[0]==="#2 = #1"&&preflight.shared===1&&preflight.open===1);
var backtrack=prepare([[[1,1],[4,1],[2,1]],[[1,1],[2,1]]],10,10,1,0,false,false,40);
check(backtrack.paths.length===2&&backtrack.duplicates===0);
check(contourKey([[1,1],[2,1],[1,1],[1,3]],true)===contourKey([[1,1],[1,3],[1,1],[2,1]],true));
var tiny=false;
try{prepare([[[.125,1],[.15,1]]],10,10,1,0,false,false,40,null,{scaleX:.9});}catch(e){tiny=true;}
check(tiny);
var compensatedJob=prepare([[[1,1],[6,1],[6,6],[1,1]]],10,10,1,0,false,false,40,null,{offset:.25,overcut:.5});
check(compensatedJob.nominal.length===1&&compensatedJob.nominal[0].length===4&&compensatedJob.paths[0].length>4);
check(job.nominal.length===0);
true;

for(var cell=0;cell<9;cell++){
    var coupon=testPattern(85,85,{speed:9,force:15},0,cell);
    check(coupon.hpgl.indexOf("PU"+(200+1000*(cell%3))+","+(200+1000*Math.floor(cell/3))+";")>20);
    check(coupon.hpgl.indexOf("IN;PA;VS9;FS15;PU"+(320+1000*(cell%3))+","+(320+1000*Math.floor(cell/3))+";")===0);
}
var rejectedCells=0;
[9,-1,1.5,8].forEach(function(n){try{testPattern(60,60,{},1,n);}catch(e){rejectedCells++;}});
check(rejectedCells===4);
true;

var glyph=[[5,5],[5.5,5.025],[6,5],[15,5],[15,15],[5,15],[5,5]];
var fine=prepare([glyph,glyph.slice().reverse()],20,20,1,0,false,false,40,null,{fine:true});
check(fine.duplicates===1&&fine.detail.smoothed===1&&fine.detail.starts===1);
check(fine.paths[0].length===7&&String(fine.paths[0][0])===String(fine.paths[0][6]));
var sharp=[[5,5],[10,5],[10,10],[5,10],[5,5]];
var knife=prepare([sharp],20,20,1,0,false,false,40,null,{fine:true,offset:2});
check(knife.nominal[0].length===6&&knife.paths[0].length>30);
check(knife.hpgl.indexOf("PU380,600;")>0);
var plainLine=[[[1,1],[2,1],[2,2]]];
check(prepare(plainLine,5,5,1,0,false,false,40,null,{fine:true}).hpgl===prepare(plainLine,5,5,1,0,false,false,40).hpgl);
var jitter=[[5,5],[5.5,5.05],[6,5],[15,5],[15,15],[5,15],[5,5]];
check(prepare([jitter],20,20,1,0,false,false,40,null,{fine:true}).detail.smoothed===0);
check(prepare([sharp],20,20,1,0,false,false,40,null,{fine:false}).hpgl===prepare([sharp],20,20,1,0,false,false,40).hpgl);
true;

(function(){
    function rect(x,y,w,h){return [[x,y],[x+w,y],[x+w,y+h],[x,y+h],[x,y]];}
    var shapes=[rect(10,10,12,12),rect(14,14,3,3),rect(35,10,20,12),rect(10,34,27,18),rect(47,34,8,18)];
    function job(mode,output,spacing,protect,input,margin,offset,gap){
        return prepare(input||shapes,160,80,2,gap===undefined?6:gap,true,true,40,null,
            {weedMM:margin||3,offset:offset||0,scaleX:1.01,scaleY:.99,weeding:{mode:mode,output:output,spacing:spacing,protect:protect}});
    }
    var full=job("panels","both",0,8),art=job("panels","art",0,8),weed=job("panels","weed",0,8);
    check(full.kinds.join()==="Art,Art,Art,Art,Art,Art,Art,Art,Art,Art,Line,Line,Line,Line,Line,Line,Box,Box");
    check(full.hpgl===art.hpgl+weed.hpgl.slice(6));
    check(job("rows","both",0,8).weeding.lines===2);
    check(job("columns","both",0,8).weeding.lines===0);
    check(job("panels","both",50,8).weeding.lines===0);
    var letters=job("letters","both",0,8);
    check(letters.weeding.boxes===8&&letters.weeding.area<letters.weeding.outer);
    check(job("box","both",0,8).weeding.boxes===2);
    var close=[rect(10,10,5,5),rect(20,10,5,5)];
    check(job("columns","both",0,0,close).weeding.lines===2&&job("columns","both",0,8,close).weeding.lines===0);
    check(job("letters","both",0,0,close).weeding.boxes===2);
    var errors=0;
    try{job("box","both",0,0,close,1,1);}catch(e){errors++;}
    try{job("box","both",0,0,close,3,0,0);}catch(e){errors++;}
    check(errors===2);
    var colours=[rect(0,0,4,4),rect(15,15,10,10)];
    var opts={weedMM:3,weeding:{mode:"box",spacing:0,protect:8,output:"both"}};
    var selected=prepare(colours,40,40,1,0,false,true,40,[false,true],opts);
    check(selected.footprint===256&&selected.paths.length===2);
    var blocked=false;
    try{prepare(colours,40,40,1,0,true,true,40,[false,true],opts);}catch(e){blocked=true;}
    check(blocked);
})();
true;

(function(){
    var odd=[[2,2],[4.025,2],[4.025,3.025],[2,3.025],[2,2]];
    function job62(paths,opts){return prepare(paths,50,50,1,0,false,false,40,null,opts);}
    var capped=job62([odd],{fine:true,overcut:5});
    check(capped.detail.starts===1&&capped.detail.limited===1&&capped.detail.small===1);
    check(String(capped.paths[0][0])==="120,1920"&&String(capped.paths[0].slice(-1)[0])==="140,1920");
    var blade=job62([odd],{fine:true,offset:.25});
    check(blade.detail.pivots===4&&String(blade.paths[0][0])===String(blade.paths[0].slice(-1)[0]));
    var open=odd.slice(0,-1);
    check(job62([open],{fine:true,overcut:3}).hpgl===job62([open],{}).hpgl);
    var large=[[3,3],[35,3],[35,35],[3,35],[3,3]];
    check(job62([large],{fine:true,overcut:4}).detail.limited===0);
    var inner=[[9,9],[15,9],[15,15],[9,15],[9,9]];
    var nested=job62([large,inner],{fine:true});
    check(nested.bounds[0][0]===360&&nested.bounds[1][0]===120);
})();
var longRun=travelReference(5000);
check(longRun.paths.length===39&&longRun.open===38&&longRun.hpgl.indexOf("PU400,200400;")>=0);
check(travelReference(100).paths.length===1);
var badSpan=false;
try{travelReference(5001);}catch(e){badSpan=true;}
check(badSpan);
true;

(function(){
    // First edge has three grid intervals. The vertical edge gives more clearance.
    var seam=fineContour([[0,0],[99,3],[99,95],[0,0]],40,{starts:0});
    check(String(seam[0])==="99,49");
    var triangle=[[0,0],[12,37],[23,0],[0,0]];
    var shifted=fineContour(triangle,40,{starts:0});
    check(String(shifted[0])==="12,0"&&String(shifted[4])==="12,0");
    check(String(shifted.slice(1,4))===String(triangle.slice(0,3)));
    var narrow=[[0,0],[9,10],[18,0],[0,0]];
    check(String(fineContour(narrow,40,{starts:0}))===String(narrow));
    [5,6,7,9].forEach(function(pattern){
        for(var cell=0;cell<9;cell++){
            var opts={offset:.25,overcut:1,fine:true,speed:8,force:10};
            var trial=testPattern(85,85,opts,pattern,cell);
            check(trial.open===0&&trial.paths.length===3&&trial.detail.small===3);
            if(pattern===7||pattern===9)check(trial.detail.starts===3);
            check(trial.detail.pivots>0&&trial.detail.limited>0);
            check(trial.hpgl.indexOf("IN;PA;VS8;FS10;")===0);
            var lowX=cell%3*1000,lowY=Math.floor(cell/3)*1000;
            trial.paths.forEach(function(path){path.forEach(function(p){
                check(p[0]>lowX&&p[0]<lowX+1000&&p[1]>lowY&&p[1]<lowY+1000);
            });});
            opts.fine=false;
            check(testPattern(85,85,opts,pattern,cell).hpgl!==trial.hpgl);
        }
    });
})();
true;

// Registration and pen output must be unaffected by blade arc sampling.
(function(){
    var plain=testPattern(85,85,{offset:0.5},8,4);
    var dense=testPattern(85,85,{offset:0.5,pivotStep:3},8,4);
    check(plain.paths.length===2&&dense.open===0&&dense.hpgl.length>plain.hpgl.length);
    check(JSON.stringify(plain.nominal)===JSON.stringify(dense.nominal));
    check(testPattern(85,85,{pivotStep:5},8).hpgl===testPattern(85,85,{},8).hpgl);
    [2,4,15,-1,3.5,"5"].forEach(function(value){
        var refused=false;
        try{testPattern(85,85,{pivotStep:value},0);}catch(e){refused=true;}
        check(refused);
    });
    [3,5,10].forEach(function(step){
        for(var i=0;i<9;i++){
            var star=testPattern(85,85,{offset:.3,pivotStep:step,fine:true},8,i);
            check(star.paths.length===2&&star.detail.small===2&&star.open===0);
            star.paths.forEach(function(path){
                check(String(path[0])===String(path[path.length-1]));
                path.forEach(function(p){
                    check(Math.floor(p[0]/1000)===i%3&&Math.floor(p[1]/1000)===Math.floor(i/3));
                });
            });
        }
    });
})();
true;
(function(){
    var close=[[[1,1],[3,1]],[[3,1.025],[2,1.025],[1,1.025]],[[1,1.1],[3,1.1]]];
    var low=prepare(close,5,5,1,0,false,false,40,null,{resolution:10});
    check(low.deviceRepeats===1&&low.deviceExamples.length===1&&low.paths.length===3&&low.duplicates===0);
    check(prepare(close,5,5,1,0,false,false,40,null,{resolution:40}).deviceRepeats===0);
    var shape=[[1,1],[3,1],[3,3],[1,3],[1,1]];
    var other=[[3.025,3],[3.025,1],[1,1],[1,3],[3.025,3]];
    var pair=prepare([shape,other],5,5,1,0,false,false,40,null,{resolution:10});
    check(pair.deviceRepeats===1&&pair.paths.length===2);
})();
true;

// Small polygon counters may use shorter straight runs only on the exact grid.
(function(){
    var pentagon=[[0,0],[30,0],[36,16],[15,28],[-6,16],[0,0]];
    var shifted=fineContour(pentagon,40,{starts:0,smoothed:0});
    check(String(shifted[0])==="15,0"&&String(shifted.slice(1,-1))===String(pentagon.slice(1)));
    var tiny=pentagon.map(function(p){return [Math.round(p[0]/2),Math.round(p[1]/2)];});
    check(String(fineContour(tiny,40,{starts:0,smoothed:0}))===String(tiny));
    var open=pentagon.slice(0,-1);
    check(String(fineContour(open,40,{}))===String(open));
})();
true;
