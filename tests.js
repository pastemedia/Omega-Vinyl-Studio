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
true;
