// Air Hockey Robot Goalie - web page served by the board at http://192.168.4.1/ (no external resources).
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
#pragma once

static const char WEB_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Air hockey goalie</title><link rel="icon" href="data:,">
<style>
body{font-family:Helvetica,Arial,sans-serif;margin:0;padding:12px;background:#10141a;color:#eef;max-width:560px}
h1{font-size:20px;margin:0 0 8px}
#score{font-size:44px;font-weight:bold;text-align:center;margin:6px 0}
#score span{display:inline-block;min-width:70px}
.lab{font-size:12px;color:#9ab;text-align:center}
#st{text-align:center;font-size:16px;margin:6px 0}
#msg{text-align:center;color:#fc6;min-height:20px}
.row{display:flex;gap:8px;margin:10px 0}
button{flex:1;font-size:20px;padding:14px 0;border:0;border-radius:8px;color:#fff}
#go{background:#2a8f4a}#stop{background:#c43030}#cal{background:#3a62b0;font-size:16px}
label{display:block;margin:8px 0 2px;font-size:14px}
input[type=range]{width:100%}select{font-size:16px}
.bars{display:flex;gap:3px;height:70px;align-items:flex-end;background:#1b222c;padding:4px;border-radius:6px;position:relative}
.bar{flex:1;height:100%;background:#223;position:relative}
.fill{position:absolute;left:0;right:0;bottom:0;background:#4c9}
.th{position:absolute;left:0;right:0;height:2px;background:#f55}
#info{font-size:13px;color:#9ab;margin-top:6px}
details{margin:10px 0;background:#1b222c;border-radius:6px;padding:6px}summary{font-size:15px}
.b{background:#556;font-size:15px;padding:10px 0}#brep{font-size:13px;color:#fc6;min-height:18px}
</style></head><body>
<h1>Air hockey goalie</h1>
<div id="score"><span id="rob">0</span> : <span id="pla">0</span></div>
<div class="lab">robot : you</div>
<div id="st">-</div><div id="msg"></div>
<div class="row"><button id="go">GO</button><button id="stop">STOP</button></div>
<div class="row"><button id="cal">CALIBRATE (empty table)</button></div>
<label>Difficulty <select id="diff"><option>1</option><option>2</option><option>3</option><option>4</option><option>5</option></select></label>
<label>Blower <span id="fanv"></span> %</label><input id="fan" type="range" min="20" max="80" step="1">
<label>Game to <select id="to"></select> goals</label>
<details id="bench"><summary>First start (bench)</summary>
<div class="row"><button class="b" id="dirt">Direction test</button><button class="b" id="home">Home</button></div>
<div class="row"><button class="b" id="m1">x -50</button><button class="b" id="m2">x 0</button><button class="b" id="m3">x +50</button></div>
<div class="row"><button class="b" id="fon">Blower on</button><button class="b" id="foff">Blower off</button></div>
<div id="brep"></div></details>
<label>Row A (centre line)</label><div class="bars" id="ba"></div>
<label>Row B (robot half)</label><div class="bars" id="bb"></div>
<div id="info"></div>
<script>
var $=function(i){return document.getElementById(i)};
for(var n=3;n<=15;n++){var o=document.createElement('option');o.text=n;$('to').add(o);}
function mk(id){var b=$(id),a=[];for(var k=0;k<12;k++){var d=document.createElement('div');d.className='bar';
 var f=document.createElement('div');f.className='fill';d.appendChild(f);
 var t=document.createElement('div');t.className='th';d.appendChild(t);b.appendChild(d);a.push([f,t]);}return a;}
var BA=mk('ba'),BB=mk('bb'),editing=0,note='',noteT=0;
function get(p){return fetch(p,{cache:'no-store'}).then(function(r){return r.json();});}
function act(p){get(p).then(function(j){if(j.error){note=j.error;noteT=Date.now()+2000;}poll();}).catch(function(){});}
$('go').onclick=function(){act('/api/go');};
$('stop').onclick=function(){act('/api/stop');};
$('cal').onclick=function(){act('/api/cal');};
function bench(q){get('/api/bench?'+q).then(function(j){$('brep').textContent=j.reply||j.error;poll();}).catch(function(){});}
$('dirt').onclick=function(){bench('c=dirtest');};$('home').onclick=function(){bench('c=home');};
$('m1').onclick=function(){bench('c=move&x=-50');};$('m2').onclick=function(){bench('c=move&x=0');};
$('m3').onclick=function(){bench('c=move&x=50');};
$('fon').onclick=function(){bench('c=fan&duty='+$('fan').value);};$('foff').onclick=function(){bench('c=fan&duty=0');};
function set(){editing=0;act('/api/set?difficulty='+$('diff').value+'&fan='+$('fan').value+'&to='+$('to').value);}
$('diff').onchange=set;$('to').onchange=set;$('fan').onchange=set;
$('fan').oninput=function(){editing=1;$('fanv').textContent=$('fan').value;};
function poll(){get('/api/state').then(function(j){
 $('rob').textContent=j.robot;$('pla').textContent=j.player;
 $('st').textContent=j.state+(j.homed?'':' (not homed)');
 $('msg').textContent=Date.now()<noteT?note:(j.fault?('fault: '+j.fault):j.msg);
 if(!editing&&document.activeElement.tagName!='SELECT'){$('diff').value=j.difficulty;$('fan').value=j.fan;
  $('fanv').textContent=j.fan;$('to').value=j.to;}
 $('info').textContent='carriage x '+j.x+' mm, target '+j.target+' mm, last predicted x '+(j.pred===null?'-':j.pred+' mm');
}).catch(function(){$('st').textContent='no connection';});}
function draw(B,v,t){var m=1;for(var k=0;k<12;k++)m=Math.max(m,v[k],t[k]);for(k=0;k<12;k++){
 B[k][0].style.height=(100*v[k]/m)+'%';B[k][0].style.background=(t[k]>=0&&v[k]>t[k])?'#fc4':'#4c9';
 B[k][1].style.display=t[k]<0?'none':'block';B[k][1].style.bottom=(100*t[k]/m)+'%';}}
function sens(){get('/api/sensors').then(function(j){draw(BA,j.a,j.ta);draw(BB,j.b,j.tb);}).catch(function(){});}
setInterval(poll,250);setInterval(sens,100);poll();
</script></body></html>
)HTML";
