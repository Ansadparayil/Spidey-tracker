// The page you see on your phone. Plain HTML, stored in flash.
#pragma once
static const char PHONE_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Tracker settings</title>
<style>
:root{--bg:#180e22;--card:#3c1e4e;--line:#f6a83c;--text:#f6e6c8;--soft:#b9a6bd;--go:#32ce96;--bad:#ff8f7d}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:17px/1.45 ui-monospace,Menlo,Consolas,monospace}
main{max-width:460px;margin:0 auto;padding:20px 16px 48px}
h1{font-size:24px;margin:4px 0 18px}h2{font-size:18px;margin:0 0 10px;color:var(--line)}
section{background:var(--card);border:3px solid var(--line);padding:16px;margin-bottom:16px}
label{display:block;margin:10px 0 4px}
input,select,button{font:inherit;width:100%;min-height:48px;padding:10px 12px;border-radius:0;border:2px solid var(--soft);background:var(--bg);color:var(--text)}
button{background:var(--line);border-color:var(--line);color:#180e22;font-weight:700;margin-top:12px;cursor:pointer}
button.quiet{background:none;color:var(--text);border-color:var(--soft);font-weight:400}
button:disabled{opacity:.5}
:focus-visible{outline:3px solid var(--go);outline-offset:2px}
p{margin:0 0 8px}.soft{color:var(--soft)}.msg{min-height:1.4em;margin:10px 0 0}.bad{color:var(--bad)}
.switch{display:flex;align-items:center;justify-content:space-between;gap:12px;min-height:48px;margin:0}
.switch input{width:26px;height:26px;min-height:0;accent-color:var(--go);flex:none}
.big{font-size:22px;margin:0}
</style></head><body><main>
<h1>Tracker settings</h1>
<section><h2>Weather now</h2><p class="big" id="now">Loading...</p><p class="soft" id="tip"></p></section>
<section><h2>1. Wi-Fi</h2><p id="net" class="soft"></p>
<form id="wifi"><label for="ssid">Network</label><input id="ssid" list="nets" maxlength="32" autocapitalize="off" autocorrect="off" required>
<datalist id="nets"></datalist><button type="button" class="quiet" id="scan">Find networks</button>
<label for="pass">Password</label><input id="pass" type="password" maxlength="63" autocomplete="off">
<button>Connect</button></form>
<button class="quiet" id="forget" hidden>Forget this Wi-Fi</button><p class="msg" id="wifiMsg" role="status"></p></section>
<section><h2>2. Location</h2><p id="place" class="soft"></p>
<form id="search"><label for="q">Town or city</label><input id="q" maxlength="60" required><button>Search</button></form>
<div id="found"></div><p class="msg" id="placeMsg" role="status"></p></section>
<section><h2>3. Switches</h2>
<label class="switch">Background scene<input type="checkbox" id="background"></label>
<label class="switch">Balance: keep it upright<input type="checkbox" id="balance"></label>
<label class="switch">Show Fahrenheit<input type="checkbox" id="fahrenheit"></label>
<p class="msg" id="setMsg" role="status"></p></section>
<p class="soft">Weather data by Open-Meteo.com. It is sent your town's rough position, not your Wi-Fi details.</p>
</main><script>
const $=id=>document.getElementById(id);
const say=(id,text,bad)=>{$(id).textContent=text;$(id).classList.toggle('bad',!!bad)};
async function call(path,data){
  const o=data?{method:'POST',headers:{'X-Tracker':'1'},body:new URLSearchParams(data)}:{};
  const r=await fetch(path,o),j=await r.json();
  if(!r.ok)throw Error(j.error||'Something went wrong');
  return j}
const lost='Lost touch with the tracker. Check your phone is on the same Wi-Fi.';
const why=e=>e instanceof TypeError?lost:e.message;
let s={};
async function refresh(){
  try{s=await call('/api/state')}catch(e){say('now',lost);say('tip','');return}
  const t=s.hasWeather?Math.round(s.fahrenheit?s.temp*1.8+32:s.temp)+(s.fahrenheit?'\u00b0F ':'\u00b0C ')+s.sky.toLowerCase():'';
  say('now',t||(!s.online?'Connect to Wi-Fi first':s.place?'Fetching the weather...':'Choose a location'));
  say('tip',s.hasWeather?s.place+'. '+s.advice:'');
  say('net',s.online?'Connected to '+s.wifi+'. Next time, join that Wi-Fi and open http://spidey.local or http://'+s.address
    :s.joining?'Connecting to '+s.wifi+'...':s.wifi?'Not connected to '+s.wifi+'. Check the password.':'Not connected yet.');
  say('place',s.place?'Using '+s.place:'Not chosen yet.');
  $('forget').hidden=!s.wifi;
  for(const k of['background','balance','fahrenheit'])if(document.activeElement!==$(k)||!busy)$(k).checked=s[k]}
let busy=false;
$('scan').onclick=async e=>{e.target.disabled=true;say('wifiMsg','Looking...');
  try{const l=[...new Set(await call('/api/scan'))];$('nets').replaceChildren(...l.map(n=>new Option(n,n)));
    say('wifiMsg',l.length?'Found '+l.length+'. Tap the Network box to choose.':'None found. Type the name instead.')}
  catch(x){say('wifiMsg',why(x),1)}e.target.disabled=false};
$('wifi').onsubmit=async e=>{e.preventDefault();
  try{await call('/api/wifi',{ssid:$('ssid').value,pass:$('pass').value});$('pass').value='';say('wifiMsg','Saved. Connecting can take 20 seconds.')}
  catch(x){say('wifiMsg',why(x),1)}};
$('forget').onclick=async()=>{if(!confirm('Forget this Wi-Fi?'))return;
  try{await call('/api/forget',{x:1});say('wifiMsg','Forgotten.')}catch(x){say('wifiMsg',why(x),1)}refresh()};
$('search').onsubmit=async e=>{e.preventDefault();say('placeMsg','Searching...');$('found').replaceChildren();
  try{const l=await call('/api/search?q='+encodeURIComponent($('q').value.trim()));
    say('placeMsg',l.length?'Choose one:':'Nothing found. Check the spelling.');
    $('found').replaceChildren(...l.map(p=>{const b=document.createElement('button');b.className='quiet';
      b.textContent=[p.name,p.admin1,p.country].filter(Boolean).join(', ');
      b.onclick=async()=>{try{await call('/api/place',{name:p.name,lat:p.lat,lon:p.lon});$('found').replaceChildren();say('placeMsg','Saved '+p.name+'.');refresh()}catch(x){say('placeMsg',why(x),1)}};
      return b}))}
  catch(x){say('placeMsg',why(x),1)}};
for(const k of['background','balance','fahrenheit'])$(k).onchange=async e=>{busy=true;
  try{await call('/api/settings',{[k]:e.target.checked?1:0});say('setMsg','Saved.')}
  catch(x){e.target.checked=!e.target.checked;say('setMsg',why(x),1)}busy=false;refresh()};
refresh();setInterval(()=>{if(!busy&&!document.hidden)refresh()},4000);
</script></body></html>)HTML";
