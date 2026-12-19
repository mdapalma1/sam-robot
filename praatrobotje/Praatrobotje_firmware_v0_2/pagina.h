// Praatrobotje - webpagina's (op het robotje zelf). Afgeleid van SAM v1.1 (pagina.h): wifi instellen,
// bediening en testdashboard. Camera, servo's en "midden bijstellen" zijn eruit; thema en helderheid erbij.
#pragma once

static const char INSTEL_HTML[] PROGMEM = R"HTML(<!doctype html><html lang="nl"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Praatrobotje instellen</title>
<style>body{font-family:system-ui,sans-serif;background:#111;color:#eee;max-width:420px;margin:auto;padding:20px}
h1{color:#e8b64c}label{display:block;margin:14px 0 4px}input{width:100%;padding:10px;font-size:16px;border-radius:8px;border:1px solid #444;background:#222;color:#eee;box-sizing:border-box}
button{margin-top:20px;width:100%;padding:12px;font-size:17px;border:0;border-radius:8px;background:#e8b64c;color:#111;font-weight:600}
p{color:#aaa;font-size:14px}</style></head><body>
<h1>Praatrobotje instellen</h1>
<p>Vul de naam en het wachtwoord van je eigen wifi in. Het robotje bewaart ze alleen op zichzelf.</p>
<form method="post" action="/api/wifi">
<label>Wifi-naam</label><input name="ssid" autocomplete="off" required>
<label>Wachtwoord</label><input name="pw" type="password" autocomplete="off">
<button type="submit">Opslaan en verbinden</button></form>
<p>Lukt het niet? Dan komt het robotje na 20 seconden vanzelf terug in deze instelmodus.</p>
</body></html>)HTML";

static const char BEDIENING_HTML[] PROGMEM = R"HTML(<!doctype html><html lang="nl"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Praatrobotje</title>
<style>
:root{--goud:#e8b64c;--bg:#111;--kaart:#1c1c1c;--rand:#333}
body{font-family:system-ui,sans-serif;background:var(--bg);color:#eee;max-width:560px;margin:auto;padding:14px}
h1{color:var(--goud);margin:4px 0 2px;font-size:26px}small{color:#888}
section{background:var(--kaart);border:1px solid var(--rand);border-radius:12px;padding:12px;margin:12px 0}
h2{font-size:15px;margin:0 0 10px;color:#ccc;font-weight:600}
.knoppen{display:flex;flex-wrap:wrap;gap:6px}
button{background:#2a2a2a;color:#eee;border:1px solid #444;border-radius:8px;padding:8px 11px;font-size:14px;cursor:pointer}
button.aan{background:var(--goud);color:#111;border-color:var(--goud)}
button:active{transform:scale(.97)}
#pad{width:100%;aspect-ratio:2/1;background:#0b0b0b;border:1px solid #444;border-radius:10px;position:relative;touch-action:none}
#stip{position:absolute;width:22px;height:22px;margin:-11px;border-radius:50%;background:var(--goud)}
.rij{display:flex;align-items:center;gap:10px;margin:6px 0}.rij label{min-width:90px;color:#bbb;font-size:14px}
input[type=range]{flex:1}
#info{font-size:12px;color:#888;white-space:pre-wrap}
</style></head><body>
<h1>Praatrobotje</h1><small id="kop">verbinden...</small> <a href="/test" style="color:#e8b64c;float:right">testdashboard &rarr;</a>

<section><h2>Soort ogen</h2><div class="knoppen" id="stijl"></div></section>
<section><h2>Plaatjes</h2><div class="knoppen" id="symb"></div></section>

<section><h2>Kleuren</h2><div class="knoppen" id="thema"></div>
<div class="knoppen" style="margin-top:8px"><button id="bMond" onclick="schakel('mond')">mondje</button><button id="bGlans" onclick="schakel('glans')">glans in de ogen</button></div>
<div class="rij"><label>Helderheid</label><input type="range" id="hel" min="5" max="100" oninput="zetLater('helder',this.value)"><span id="helw"></span></div></section>

<section><h2>Uitdrukking</h2><div class="knoppen" id="uit"></div></section>

<section><h2>Wat het robotje hoort</h2><div style="height:14px;background:#0b0b0b;border:1px solid #444;border-radius:7px;overflow:hidden"><div id="meter" style="height:100%;width:0;background:var(--goud)"></div></div>
<div class="knoppen" style="margin-top:8px"><button id="bMic" onclick="schakel('micReageren')">reageren op geluid</button></div>
<small id="micw"></small></section>

<section><h2>Kijken (sleep of tik)</h2><div id="pad"><div id="stip"></div></div>
<div class="knoppen" style="margin-top:8px"><button onclick="kijk(0,0)">recht vooruit</button><button onclick="api('knipper')">knipper</button></div></section>

<section><h2>Geluid</h2><div class="knoppen" id="gel"></div>
<div class="rij"><label>Volume</label><input type="range" id="vol" min="0" max="100" oninput="zetLater('volume',this.value)"><span id="volw"></span></div></section>

<section><h2>Gedrag</h2><div class="knoppen">
<button id="bLeven" onclick="schakel('leven')">zelf rondkijken</button>
<button id="bGeluid" onclick="schakel('geluid')">geluid</button>
<button id="bAdem" onclick="schakel('ademen')">ademen</button>
<button id="bSlapen" onclick="schakel('slapen')">slapen</button></div></section>

<section><h2>Info</h2><div id="info"></div>
<div class="knoppen" style="margin-top:8px"><button onclick="if(confirm('Wifi vergeten? Het robotje start dan in instelmodus.'))fetch('/api/wifi-vergeten')">wifi vergeten</button><button onclick="location.href='/beveiliging'">wachtwoord voor nieuwe firmware</button></div></section>

<script>
let S={},timers={};
const $=id=>document.getElementById(id);
async function api(p,q=''){const r=await fetch('/api/'+p+(q?'?'+q:''));S=await r.json();teken()}
function zetLater(k,v){clearTimeout(timers[k]);timers[k]=setTimeout(()=>api('instelling',k+'='+v),180)}
function schakel(k){api('instelling',k+'='+(S[k]?0:1))}
function kijk(x,y){api('kijk','x='+x.toFixed(2)+'&y='+y.toFixed(2))}
const GELUIDEN=['hallo','piep','blij','vraag','verrast','verdrietig'];
$('gel').innerHTML=GELUIDEN.map(g=>`<button onclick="api('geluid','n=${g}')">${g}</button>`).join('');
let gebouwd=false;
function teken(){
  if(!gebouwd&&S.uitdrukkingen){$('uit').innerHTML=S.uitdrukkingen.map(u=>`<button data-u="${u}" onclick="api('uitdrukking','n=${u}')">${u}</button>`).join('');gebouwd=true}
  if(S.themas&&!$('thema').children.length)$('thema').innerHTML=S.themas.map((n,i)=>`<button data-t="${i}" onclick="api('instelling','thema=${i}')">${n}</button>`).join('');
  document.querySelectorAll('[data-t]').forEach(b=>b.classList.toggle('aan',+b.dataset.t===S.thema));
  if(S.stijlen&&!$('stijl').children.length)$('stijl').innerHTML=S.stijlen.map((n,i)=>`<button data-s="${i}" onclick="api('instelling','stijl=${i}')">${n}</button>`).join('');
  document.querySelectorAll('[data-s]').forEach(b=>b.classList.toggle('aan',+b.dataset.s===S.stijl));
  if(S.symbolen&&!$('symb').children.length)$('symb').innerHTML=S.symbolen.map(n=>`<button onclick="api('symbool','n=${n}&ms=5000')">${n.replace('_',' ')}</button>`).join('')+`<button onclick="api('symbool','n=uit')">uit</button>`;
  document.querySelectorAll('[data-u]').forEach(b=>b.classList.toggle('aan',b.dataset.u===S.uitdrukking));
  $('bMond').classList.toggle('aan',S.mond);$('bGlans').classList.toggle('aan',S.glans);
  $('kop').textContent='v'+S.versie+' - '+(S.wifi||'')+' - '+S.ip;
  $('bLeven').classList.toggle('aan',S.leven);$('bGeluid').classList.toggle('aan',S.geluid);$('bSlapen').classList.toggle('aan',S.slapen);$('bAdem').classList.toggle('aan',S.ademen);$('bMic').classList.toggle('aan',S.micReageren);
  $('meter').style.width=Math.min(100,100*Math.log10(1+S.micNiveau)/4.3)+'%';$('micw').textContent='niveau '+S.micNiveau+' - achtergrond '+S.micVloer;
  if(document.activeElement!==$('vol')){$('vol').value=S.volume}$('volw').textContent=S.volume+'%';
  if(document.activeElement!==$('hel')){$('hel').value=S.helder}$('helw').textContent=S.helder+'%';
  if(!slepen){$('stip').style.left=((S.kijkX+1)/2*100)+'%';$('stip').style.top=((S.kijkY+1)/2*100)+'%'}
  $('info').textContent=`scherm ${S.scherm?'OK':'NIET'} (paneel ${S.paneel}) - geluid ${S.i2s?'OK':'NIET'} - microfoon ${S.mic?'OK':'NIET'} - geheugen PSRAM ${S.psram?'OK':'NIET'}\nwifi-sterkte ${S.rssi} dBm`;
}
let slepen=false,laatst=0;
function padNaar(e){const r=$('pad').getBoundingClientRect();const x=Math.min(1,Math.max(0,(e.clientX-r.left)/r.width)),y=Math.min(1,Math.max(0,(e.clientY-r.top)/r.height));
  $('stip').style.left=(x*100)+'%';$('stip').style.top=(y*100)+'%';const n=Date.now();
  if(n-laatst>120||e.type==='pointerup'){laatst=n;kijk(x*2-1,y*2-1)}}
$('pad').addEventListener('pointerdown',e=>{slepen=true;$('pad').setPointerCapture(e.pointerId);padNaar(e)});
$('pad').addEventListener('pointermove',e=>{if(slepen)padNaar(e)});
$('pad').addEventListener('pointerup',e=>{padNaar(e);slepen=false});
api('status');setInterval(()=>api('status'),1000);
</script></body></html>)HTML";

static const char TEST_HTML[] PROGMEM = R"HTML(<!doctype html><html lang="nl"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Praatrobotje test</title>
<style>:root{--goud:#e8b64c}body{font-family:system-ui,sans-serif;background:#111;color:#eee;max-width:640px;margin:auto;padding:14px}
h1{color:var(--goud);margin:4px 0}a{color:var(--goud)}section{background:#1c1c1c;border:1px solid #333;border-radius:12px;padding:12px;margin:12px 0}
h2{font-size:15px;margin:0 0 8px;color:#ccc}p,small{color:#999;font-size:13px}
button,select{background:#2a2a2a;color:#eee;border:1px solid #444;border-radius:8px;padding:8px 11px;font-size:14px;cursor:pointer;margin:2px}
button.aan{background:var(--goud);color:#111}textarea{width:100%;box-sizing:border-box;background:#0b0b0b;color:#eee;border:1px solid #444;border-radius:8px;padding:8px;font-size:15px}
.meter{height:14px;background:#0b0b0b;border:1px solid #444;border-radius:7px;overflow:hidden}.meter div{height:100%;width:0;background:var(--goud)}
audio{width:100%;margin-top:8px}</style></head><body>
<a href="/">&larr; bediening</a><h1>Praatrobotje testdashboard</h1>

<section><h2>1. Microfoon: opnemen en terugluisteren</h2>
<div class="meter"><div id="m"></div></div><small id="mw"></small><br>
<button onclick="neemOp(3)">neem 3 s op</button><button onclick="neemOp(6)">neem 6 s op</button>
<small id="ops"></small><audio id="op" controls></audio>
<p>Praat tijdens de opname op 50 cm afstand. Hoor je jezelf duidelijk, dan is de microfoon goed genoeg voor spraak.
De opname wordt automatisch harder gezet.</p></section>

<section><h2>2. Luidspreker van het robotje</h2><div id="gel"></div>
<p>Deze geluidjes komen uit het robotje zelf. Hoor je niets? Zet het volume hoger op de bedieningspagina.</p></section>

<section><h2>3. Stem (voorproef via deze computer)</h2>
<textarea id="tekst" rows="2">Hello! I am your little talking robot. Nice to meet you.</textarea>
<div><select id="stem"></select><br> toonhoogte <input type="range" id="toon" min="0.5" max="2" step="0.1" value="1.4"> snelheid <input type="range" id="snel" min="0.6" max="1.6" step="0.1" value="1.05"></div>
<div><label><input type="radio" name="soort" value="brabbel" checked> brabbel (robotstemmetje)</label><br>
<label><input type="radio" name="soort" value="stem"> stem van deze computer</label></div>
<button onclick="zeg()">zeg het</button>
<p>Tijdens het spreken laat het robotje de stand <b>praten</b> zien. De echte stem komt later van het pc-brein (Gemini).</p></section>

<section><h2>4. Gezicht</h2><div id="stijl"></div><hr style="border-color:#333"><div id="thema"></div><div><button id="bMond" onclick="api('instelling','mond='+(S.mond?0:1))">mondje</button><button id="bGlans" onclick="api('instelling','glans='+(S.glans?0:1))">glans</button></div><hr style="border-color:#333"><div id="uit"></div>
<button onclick="api('kijk','x=-1&y=0')">links</button><button onclick="api('kijk','x=0&y=0')">midden</button><button onclick="api('kijk','x=1&y=0')">rechts</button>
<button onclick="api('kijk','x=0&y=-1')">omhoog</button><button onclick="api('kijk','x=0&y=1')">omlaag</button></section>

<script>
const $=id=>document.getElementById(id);let S={};
async function api(p,q=''){const r=await fetch('/api/'+p+(q?'?'+q:''));S=await r.json();teken();return S}
function teken(){$('m').style.width=Math.min(100,100*Math.log10(1+S.micNiveau)/4.3)+'%';$('mw').textContent='niveau '+S.micNiveau+' - achtergrond '+S.micVloer+(S.mic?'':' - MICROFOON NIET GEVONDEN');
 if(S.themas&&!$('thema').children.length)$('thema').innerHTML=S.themas.map((n,i)=>`<button data-t="${i}" onclick="api('instelling','thema=${i}')">${n}</button>`).join('');
 document.querySelectorAll('[data-t]').forEach(b=>b.classList.toggle('aan',+b.dataset.t===S.thema));
 if(S.stijlen&&!$('stijl').children.length)$('stijl').innerHTML=S.stijlen.map((n,i)=>`<button data-s="${i}" onclick="api('instelling','stijl=${i}')">${n}</button>`).join('');
 document.querySelectorAll('[data-s]').forEach(b=>b.classList.toggle('aan',+b.dataset.s===S.stijl));$('bMond').classList.toggle('aan',S.mond);$('bGlans').classList.toggle('aan',S.glans);
 if(!$('uit').children.length&&S.uitdrukkingen)$('uit').innerHTML=S.uitdrukkingen.map(u=>`<button onclick="api('uitdrukking','n=${u}')">${u}</button>`).join('')}
async function neemOp(s){$('ops').textContent=' opnemen... praat nu ('+s+' s)';const r=await fetch('/opname.wav?s='+s);
 if(!r.ok){$('ops').textContent=' mislukt: '+await r.text();return}const b=await r.blob();$('op').src=URL.createObjectURL(b);$('ops').textContent=' klaar';$('op').play()}
$('gel').innerHTML=['hallo','piep','blij','vraag','verrast','verdrietig','toon'].map(g=>`<button onclick="api('geluid','n=${g}')">${g}</button>`).join('');
function stemmen(){const v=speechSynthesis.getVoices();$('stem').innerHTML=v.map((x,i)=>`<option value="${i}" ${/en/i.test(x.lang)?'selected':''}>${x.name} (${x.lang})</option>`).join('')}
speechSynthesis.onvoiceschanged=stemmen;stemmen();
function zeg(){if(document.querySelector('input[name=soort]:checked').value==='brabbel')return brabbel($('tekst').value);
 const u=new SpeechSynthesisUtterance($('tekst').value);const v=speechSynthesis.getVoices()[$('stem').value];if(v){u.voice=v;u.lang=v.lang}
 u.pitch=$('toon').value;u.rate=$('snel').value;u.onstart=()=>api('uitdrukking','n=praten');u.onend=()=>api('uitdrukking','n=blij&ms=1500');speechSynthesis.cancel();speechSynthesis.speak(u)}
let ac;
function brabbel(tekst){ac=ac||new AudioContext();const hoog=+$('toon').value,snel=+$('snel').value;
 const zinnen=tekst.match(/[^.!?]+[.!?]?/g)||[tekst];let t=ac.currentTime+.05;const basis=420*hoog;
 const uit=ac.createGain();uit.gain.value=.22;const bp=ac.createBiquadFilter();bp.type='bandpass';bp.Q.value=1.2;bp.connect(uit);uit.connect(ac.destination);
 for(const zin of zinnen){const vraag=/\?\s*$/.test(zin),uitroep=/!\s*$/.test(zin);
  const grepen=(zin.toLowerCase().match(/[^aeiouyáéíóú\s,]*[aeiouyáéíóú]+[^aeiouyáéíóú\s,]*|,/g)||[]);
  grepen.forEach((g,i)=>{if(g===','){t+=.12/snel;return}const pos=i/Math.max(1,grepen.length-1);
   let f=basis*(1+.18*Math.sin(i*1.7)+(Math.random()-.5)*.12);if(vraag&&pos>.7)f*=1+(pos-.7)*1.6;else if(!uitroep&&pos>.8)f*=1-(pos-.8)*1.2;if(uitroep)f*=1.15;
   const d=(.07+g.length*.018)/snel,o=ac.createOscillator(),o2=ac.createOscillator(),g1=ac.createGain();o.type='square';o2.type='sine';
   o.frequency.setValueAtTime(f,t);o.frequency.linearRampToValueAtTime(f*(/[ie]/.test(g)?1.12:.94),t+d);o2.frequency.setValueAtTime(f*2,t);
   bp.frequency.setValueAtTime(/[ie]/.test(g)?2200:/[ou]/.test(g)?800:1400,t);
   g1.gain.setValueAtTime(0,t);g1.gain.linearRampToValueAtTime(1,t+.01);g1.gain.setValueAtTime(1,t+d*.7);g1.gain.linearRampToValueAtTime(0,t+d);
   o.connect(g1);o2.connect(g1);g1.connect(bp);o.start(t);o2.start(t);o.stop(t+d);o2.stop(t+d);t+=d+.025/snel});
  t+=.28/snel}
 api('uitdrukking','n=praten');setTimeout(()=>api('uitdrukking','n=blij&ms=1500'),(t-ac.currentTime)*1000)}
api('status');setInterval(()=>api('status'),700);
</script></body></html>)HTML";
