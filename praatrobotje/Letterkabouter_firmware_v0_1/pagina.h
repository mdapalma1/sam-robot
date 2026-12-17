// Letterkabouter - webpagina's (instellen en bediening)
#pragma once
#include <Arduino.h>

const char INSTEL_HTML[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="nl"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Kabouter instellen</title>
<style>body{font:17px system-ui;background:#fff8ec;color:#2b2340;padding:18px;max-width:420px;margin:auto}
input,button{font:inherit;width:100%;padding:10px;margin:6px 0;border:2px solid #2b2340;border-radius:12px}button{background:#ffe08a}</style>
<h1>Kabouter instellen</h1><p>Kies het wifi-netwerk van thuis.</p>
<form method="POST" action="/api/wifi"><input name="ssid" placeholder="naam van de wifi" required>
<input name="pw" type="password" placeholder="wachtwoord van de wifi"><button>Opslaan</button></form></html>)HTML";

const char BEDIENING_HTML[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="nl"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Letterkabouter</title>
<style>body{font:17px system-ui;background:#fff8ec;color:#2b2340;padding:18px;max-width:520px;margin:auto}
section{background:#fff;border:2px solid #2b2340;border-radius:16px;padding:12px 14px;margin:12px 0}
input,button{font:inherit;padding:8px 12px;border:2px solid #2b2340;border-radius:12px}button{background:#ffe08a;cursor:pointer}
input[type=text]{width:100%}.let{background:#fff3cd;padding:8px;border-radius:10px}small{color:#666}</style>
<h1>Letterkabouter</h1>
<p class="let">Alleen voor gebruik onder toezicht van een volwassene.</p>
<section><h2>Brein op de pc</h2>
<p><small>Het adres van de pc waarop brein.py draait, bv. <b>192.168.1.20:8765</b> of <b>naam-van-pc.local:8765</b>.</small></p>
<input type="text" id="brein"> <p><button onclick="zet('brein='+encodeURIComponent(brein.value))">Opslaan</button>
<button onclick="api('hallo')">Verbinding testen</button></p><p id="bs"></p></section>
<section><h2>Bediening</h2><p><button onclick="api('luister')">Luister (zoals een tik)</button> <button onclick="zet('slapen=1')">Slapen</button> <button onclick="zet('slapen=0')">Wakker</button></p>
<p>Laatst verstaan: <b id="vs">-</b><br>Antwoord: <span id="zg">-</span></p></section>
<section><h2>Instellingen</h2>
<p>Volume <input type="range" min="0" max="100" id="vol" onchange="zet('volume='+this.value)"></p>
<p>Helderheid <input type="range" min="5" max="100" id="hel" onchange="zet('helder='+this.value)"></p>
<p>Tik-gevoeligheid <input type="range" min="20" max="150" id="tik" onchange="zet('tik='+this.value)"> <small id="sch"></small></p></section>
<section><h2>Info</h2><pre id="info" style="white-space:pre-wrap;font-size:13px"></pre>
<p><a href="/update">Nieuwe firmware laden</a> · <a href="/beveiliging">Wachtwoord daarvoor</a> · <button onclick="if(confirm('Wifi vergeten?'))fetch('/api/wifi-vergeten')">Wifi vergeten</button></p></section>
<script>
let S={},eerst=true;
async function api(n){const r=await fetch('/api/'+n);S=await r.json();toon()}
function zet(q){api('instelling?'+q)}
function toon(){if(eerst){brein.value=S.brein||'';vol.value=S.volume;hel.value=S.helder;tik.value=Math.round(S.tikDrempel*100);eerst=false}
vs.textContent=S.verstaan||'-';zg.textContent=S.zeg||'-';bs.textContent=S.breinOk?'Verbonden, stand '+S.stand:'Nog geen verbinding met het brein';
sch.textContent='grootste schok nu: '+S.schok;info.textContent=JSON.stringify(S,null,1)}
api('status');setInterval(()=>api('status'),1500);
</script></html>)HTML";
