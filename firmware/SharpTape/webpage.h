#pragma once
#include <pgmspace.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>PocketTape</title>
<style>
:root{--bg:#f4f1ea;--card:#fff;--fg:#222;--mut:#777;--acc:#b8352a;--ok:#2d7a3a;--line:#ddd6c8}
@media (prefers-color-scheme:dark){:root{--bg:#1b1a18;--card:#262421;--fg:#eee;--mut:#999;--acc:#e0584b;--ok:#5cb46a;--line:#3a3733}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px system-ui,sans-serif}
main{max-width:720px;margin:0 auto;padding:16px}
h1{font-size:22px;margin:4px 0 12px;letter-spacing:.5px}h1 small{color:var(--mut);font-weight:normal;font-size:13px}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px;margin-bottom:14px}
.deck{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
button{font:inherit;border:1px solid var(--line);background:var(--bg);color:var(--fg);border-radius:8px;padding:8px 12px;cursor:pointer}
button.big{font-size:17px;padding:10px 18px}button.rec{color:#fff;background:var(--acc);border-color:var(--acc)}
button:disabled{opacity:.4;cursor:default}
#state{font-weight:bold}#msg{color:var(--mut);margin-top:8px;font-size:14px;word-break:break-word}
.bar{height:6px;background:var(--line);border-radius:3px;margin-top:10px;overflow:hidden}.bar i{display:block;height:100%;width:0;background:var(--acc)}
table{width:100%;border-collapse:collapse}td{padding:7px 4px;border-top:1px solid var(--line);vertical-align:middle}
table.cmd{width:auto;margin:6px 0 8px}table.cmd th,table.cmd td{border:0;padding:2px 14px 2px 0;text-align:left;font-weight:normal}
table.cmd th{color:var(--mut);font-size:12px}table.cmd td{vertical-align:top}table.cmd td,table.cmd th{white-space:nowrap}.cmdw{overflow-x:auto}
td.n{word-break:break-all}td.a{text-align:right;white-space:nowrap}td.a button{padding:5px 8px;margin-left:2px}
tr.sel td.n{font-weight:bold}.mut{color:var(--mut);font-size:13px}
label{display:block;margin:6px 0}.diag{font-family:ui-monospace,monospace;font-size:13px;color:var(--mut)}
.dot{display:inline-block;width:10px;height:10px;border-radius:50%;background:var(--line);vertical-align:middle}.dot.on{background:var(--ok)}
</style></head><body><main>
<h1>&#9673; PocketTape <small>digital tape recorder for pocket computers (Sharp, TI-74)</small></h1>

<div class="card">
 <div class="deck">
  <button class="big rec" id="bRec" onclick="post('/api/rec')">&#9679; REC</button>
  <button class="big" id="bStop" onclick="post('/api/stop')">&#9632; STOP</button>
  <span>State: <span id="state">-</span></span>
 </div>
 <div class="bar"><i id="prog"></i></div>
 <div id="msg"></div>
 <div class="diag" id="diag"></div>
</div>

<div class="card">
 <div class="deck" style="justify-content:space-between">
  <b>Files on the SD card</b>
  <span><input type="file" id="up" accept=".wav,audio/wav" multiple hidden onchange="upload(this.files)">
  <button onclick="document.getElementById('up').click()">&#8679; Upload WAV</button>
  <button onclick="list()">&#8635;</button></span>
 </div>
 <div class="mut"><span id="upmax"></span> <span id="upmsg"></span></div>
 <table id="files"></table>
</div>

<div class="card">
 <b>Settings</b>
 <label><input type="checkbox" id="wifiOff" onchange="saveSet()"> Turn Wi-Fi off during PLAY/REC (more precise timing; the page reconnects at the end)</label>
 <label><input type="checkbox" id="invIn" onchange="saveSet()"> Invert the signal when recording</label>
 <label><input type="checkbox" id="invOut" onchange="saveSet()"> Invert the signal when playing</label>
 <label id="jxRow"><input type="checkbox" id="joyInvX" onchange="saveSet()"> Joystick: swap left/right</label>
 <label id="jyRow"><input type="checkbox" id="joyInvY" onchange="saveSet()"> Joystick: swap up/down</label>
 <label id="rotRow"><input type="checkbox" id="lcdRot" onchange="saveSet()"> Display rotated by 180&deg; (until restart; the fixed value is LCD_ROTATE_180 in config.h)</label>
 <label id="lcdRow">Display contrast
  <button type="button" onclick="contr(-2)">&minus;</button>
  <input type="range" id="lcdC" min="20" max="100" oninput="lcdTouch()" onchange="lcdTouch();saveSet()">
  <button type="button" onclick="contr(2)">+</button> <span id="lcdV"></span></label>
 <div class="mut">Commands on the pocket:
 <div class="cmdw"><table class="cmd">
  <tr><th></th><th>Save</th><th>Load</th><th>Verify</th></tr>
  <tr><td><b>PC-1260<br>PC-1261</b></td><td><code>CSAVE "NAME"</code><br><code>CSAVE</code></td>
   <td><code>CLOAD "NAME"</code><br><code>CLOAD</code></td>
   <td><code>CLOAD? "NAME"</code><br><code>CLOAD?</code></td></tr>
  <tr><td><b>PC-E500</b></td><td><code>SAVE "CAS:NAME"</code></td><td><code>LOAD "CAS:NAME"</code></td>
   <td><span class="mut">not tested yet</span></td></tr>
  <tr><td><b>TI-74</b></td><td><code>SAVE "1.NAME"</code><br><span class="mut">name required</span></td>
   <td><code>OLD "1.NAME"</code><br><code>OLD "1."</code> <span class="mut">(the next one)</span></td>
   <td><code>VERIFY "1.NAME"</code></td></tr>
 </table></div>
 To record, press REC first, then give the save command. To load, give the load command on the
 pocket first, then press PLAY.</div>
</div>
</main>
<script>
const $=id=>document.getElementById(id);
let st={},files=[],busy=false;
const enc=encodeURIComponent;
function esc(s){return s.replace(/[&<>"']/g,c=>'&#'+c.charCodeAt(0)+';')}
function fmtT(s){s=Math.max(0,s);return Math.floor(s/60)+':'+String(Math.floor(s%60)).padStart(2,'0')}
async function post(url){
  try{const r=await fetch(url,{method:'POST'});const j=await r.json();$('msg').textContent=j.msg;}
  catch(e){$('msg').textContent='Device not reachable (Wi-Fi paused during the tape?)';}
  setTimeout(status,400);
}
async function status(){
  try{
    const r=await fetch('/api/status');st=await r.json();
    const names={idle:'stopped',armed:'waiting for the signal...',rec:'RECORDING',play:'PLAYING'};
    $('state').textContent=names[st.state]+(st.file?' - '+st.file:'');
    $('msg').textContent=st.msg;
    const p=st.state=='play'&&st.total>0?100*st.pos/st.total:(st.state=='rec'?100:0);
    $('prog').style.width=p+'%';
    $('diag').innerHTML='MT OUT <span class="dot '+(st.level?'on':'')+'"></span> '+
      (st.state!='idle'?' &middot; '+fmtT(st.pos)+(st.total?' / '+fmtT(st.total):'')+' &middot; edges '+st.edges+
      ' &middot; jitter '+st.jitter+' us'+(st.overruns?' &middot; OVERRUN '+st.overruns:'')+(st.underruns?' &middot; UNDERRUN '+st.underruns:''):'');
    $('bRec').disabled=st.state!='idle';
    for(const k of ['wifiOff','invIn','invOut'])$(k).checked=st[k];
    $('upmax').textContent=st.upMax?'(max '+st.upMax+' KB)':'';
    $('rotRow').style.display=st.lcd?'':'none';
    $('lcdRow').style.display=st.lcd?'':'none';
    if(Date.now()-lcdEdit>3000){$('lcdC').value=st.lcdC;$('lcdV').textContent=st.lcdC;}
    $('jxRow').style.display=st.joy?'':'none';
    $('jyRow').style.display=st.joy?'':'none';
    $('joyInvX').checked=st.joyInvX;
    $('joyInvY').checked=st.joyInvY;
    $('lcdRot').checked=st.lcdRot;
    const wasBusy=busy;busy=st.state!='idle';
    if(wasBusy&&!busy)list();
    renderFiles();
  }catch(e){$('state').textContent='not reachable';}
}
async function list(){
  try{const r=await fetch('/api/list');const j=await r.json();files=Array.isArray(j)?j:[];if(!Array.isArray(j))$('upmsg').textContent=j.msg;}
  catch(e){files=[];}
  files.sort((a,b)=>a.name.localeCompare(b.name));renderFiles();
}
function renderFiles(){
  const idle=st.state=='idle',dis=idle?'':'disabled';
  $('files').innerHTML=files.length?files.map((f,i)=>'<tr class="'+(f.name==st.sel?'sel':'')+'"><td class="n">'+esc(f.name)+
   '<div class="mut">'+(f.dur>=0?fmtT(f.dur)+' &middot; '+f.rate+' Hz &middot; ':'')+Math.round(f.size/1024)+' KB</div></td><td class="a">'+
   '<button title="Play" '+dis+' onclick="act(\'play\','+i+')">&#9654;</button>'+
   '<button title="Select for the PLAY button" onclick="act(\'select\','+i+')">&#9733;</button>'+
   '<button title="Download" onclick="act(\'download\','+i+')">&#8681;</button>'+
   '<button title="Rename" '+dis+' onclick="act(\'rename\','+i+')">&#9998;</button>'+
   '<button title="Delete" '+dis+' onclick="act(\'delete\','+i+')">&#10005;</button></td></tr>').join('')
   :'<tr><td class="mut">No WAV files</td></tr>';
}
async function act(a,i){
  const name=files[i].name,f=enc(name);
  if(a=='download'){location.href='/api/download?f='+f;return;}
  if(a=='delete'&&!confirm('Delete '+name+'?'))return;
  let extra='';
  if(a=='rename'){const to=prompt('New name (.wav)',name);if(!to)return;extra='&to='+enc(to);}
  await post('/api/'+a+'?f='+f+extra);
  if(a=='delete'||a=='rename')list();
}
// Contrast: while it is being adjusted, the periodic status read must not move the slider back
let lcdEdit=0;
function lcdTouch(){lcdEdit=Date.now();$('lcdV').textContent=$('lcdC').value;}
function contr(d){const e=$('lcdC');e.value=Math.min(+e.max,Math.max(+e.min,+e.value+d));lcdTouch();saveSet();}
async function saveSet(){await post('/api/settings?wifiOff='+($('wifiOff').checked?1:0)+'&invIn='+($('invIn').checked?1:0)+'&invOut='+($('invOut').checked?1:0)+'&lcdC='+$('lcdC').value+'&lcdRot='+($('lcdRot').checked?1:0)+'&joyInvX='+($('joyInvX').checked?1:0)+'&joyInvY='+($('joyInvY').checked?1:0));}
// Older firmware turned Wi-Fi off after an upload to copy the file to the SD card ("staged"):
// wait until the device is reachable and idle again before going on. Now uploads are written
// straight to the SD card and the reply always has staged:false.
async function waitOnline(){
  const t0=Date.now();
  await new Promise(r=>setTimeout(r,2500));
  while(Date.now()-t0<180000){
    try{const r=await fetch('/api/status',{cache:'no-store'});const j=await r.json();
      if(j.state=='idle'&&!j.copying)return j;}catch(e){}
    await new Promise(r=>setTimeout(r,1000));
  }
  return null;
}
function upload(fl){
  const q=[...fl];const next=()=>{
    if(!q.length){$('up').value='';list();return;}
    const f=q.shift(),fd=new FormData(),x=new XMLHttpRequest();fd.append('file',f,f.name);
    x.upload.onprogress=e=>{$('upmsg').textContent=f.name+': '+Math.round(100*e.loaded/e.total)+'%'};
    x.onload=async()=>{
      let j=null;try{j=JSON.parse(x.responseText)}catch(e){}
      if(!j){$('upmsg').textContent='Error';next();return;}
      $('upmsg').textContent=j.msg;
      if(j.ok&&j.staged){const s=await waitOnline();$('upmsg').textContent=s?s.msg:'Device not reachable after the copy';}
      next();
    };
    x.onerror=()=>{$('upmsg').textContent='Network error';next()};
    x.open('POST','/api/upload');x.send(fd);};
  next();
}
list();status();setInterval(status,1000);
</script></body></html>)HTML";
