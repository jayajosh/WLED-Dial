#pragma once
// Self-contained: setup must work on a phone with no internet access.
#include "version.h"
static const char page[] = R"DIAL(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>WLED Dial · Settings</title>
<style>
*{box-sizing:border-box}html{touch-action:manipulation;color-scheme:dark}
body{background:#111;color:white;margin:0;text-align:center;font:16px/2 Verdana,sans-serif}
main{padding-bottom:48px}nav,section{width:min(100%,520px);margin:auto}
button,a{font:20px Verdana,sans-serif;cursor:pointer;background:#333;border:3px solid #333;
 border-radius:24px;color:white;padding:8px 12px;min-width:48px;margin:12px 6px 8px;text-decoration:none;transition:background .25s,border-color .25s}
button:hover,a:hover{background:#555;border-color:#555}button:disabled{opacity:.5}
nav button,nav a{display:grid;place-items:center;width:calc(100% - 40px);margin:2vh auto 0;
 height:max(54px,9vh);border-radius:9vh;padding:0;font-size:clamp(1rem,6vw,2rem)}
[hidden]{display:none!important}header{position:sticky;top:0;background:#222;border-bottom:2px groove #666;z-index:1;padding-bottom:6px}
#choices a{height:auto;min-height:72px;padding:10px 20px;font-size:21px;overflow-wrap:anywhere}
#choices small{display:block}
#controllers{padding:0 10px;overflow-wrap:anywhere}
#controllers h1{margin-bottom:4px}
#controllers button{font-size:16px;margin:5px 2px;padding:8px 12px}
#controllers .primary{background:#1965b3;border-color:#1965b3}
#controllers .remove{color:#ffb599}
#pages article{text-align:left;line-height:1.5;margin:10px auto;padding:12px 14px;scroll-margin-top:75px}
#pages .head,#pages .row{display:flex;align-items:center;justify-content:space-between;gap:6px}
#pages .head strong{display:block;line-height:1.3}
#pages .head small{display:block;color:#a7cfff;font-size:13px}
#pages .move{flex-shrink:0}
#pages .move button{min-width:40px;font-size:20px;margin:0 0 0 4px;padding:5px 9px}
#pages input:not([type=checkbox]){display:block;width:100%;margin:4px 0 0;padding:4px}
#pages input[type=checkbox]{accent-color:#28f}
#pages .checks{display:flex;flex-wrap:wrap;gap:0 20px}
#pages .checks label{font-size:15px;cursor:pointer;padding:4px 0}
#pages .row{margin-top:8px}
#pages .note{display:block;margin:6px 0 0}
#pages [data-state=Online]{color:#6e9}
#pages [data-state=Offline],#pages [data-state=Duplicate]{color:#ffc578}
#pages [data-state=Disabled]{color:#aaa}
#help{position:absolute;left:0}h1{font-size:24px;margin:18px 0}h2{margin:10px 0;font-size:19px}
article{padding:8px 12px 18px;margin:12px auto;background:#222;border-radius:20px}
p,small{margin:0;font-size:14px;line-height:1.6;color:#ddd}label{display:block;margin-top:12px}
input,select{font:16px Verdana,sans-serif;background:#333;color:#fff;border:.5ch solid #333;max-width:100%;margin:2px}
input:disabled{color:#888}input:invalid{color:#f44}input[type=number]{width:6em}
input[type=checkbox]{transform:scale(1.5);margin-right:10px}
input[type=range]{width:80%;display:block;margin:6px auto 14px;accent-color:#28f;cursor:pointer}
output{font-variant-numeric:tabular-nums;font-weight:bold}#status{color:#fa0}#status.online{color:#6e9}
#msg:not(:empty){background:#444;color:#fff;padding:14px;margin:14px auto;max-width:500px;border-radius:6px;position:sticky;bottom:8px}
#reset{color:#fa0}#version{margin:22px 0 0}
#wifi article{padding:12px 10px 18px}#wifi h2{margin:10px 0 16px}
#wifi label{margin:5px auto}#wifi .wide{width:min(100%,230px)}
#wifi .address{display:flex;justify-content:center;align-items:center}
#wifi .address input{width:3.65em;min-width:0;text-align:center}
#wifi hr{width:260px;max-width:90%;border:0;border-top:1px solid #999;margin:14px auto}
#wifi #scan{margin:0 auto 8px}#wifi .profile{border:none;margin:0;padding:0;min-width:0}
#wifi [name=apChannel]{width:4em}#wifi select{max-width:95%}
#wifi .plus{font-size:24px;padding:4px 12px;margin:2px}
#localURL{color:#68adff;overflow-wrap:anywhere}
#allLights{padding:0 10px;overflow-wrap:anywhere}
#allLights h1{margin-bottom:2px}#allLights h2{margin:16px auto 8px}
#allLights article{margin:10px auto;padding:14px 16px}
#allLights button{font-size:16px;margin:6px 3px;padding:8px 13px}
#allLights .primary{background:#1965b3;border-color:#1965b3}
#allLights .primary:hover{background:#287ccc}
#allLights button:disabled{cursor:default}#allLights .remove{color:#ffb599}
#allLights .look,#allLights .pick{text-align:left;line-height:1.5}
#allLights .pick{display:flex;align-items:center;padding:12px 2px;border-bottom:1px solid #484848;margin:0;gap:5px}
#allLights .pick input{flex-shrink:0;accent-color:#28f}
#allLights small{display:block;font-size:13px}#allLights .issue{color:#ffc578}
#allLights .palette{display:flex;gap:4px;align-items:center}
#allLights .palette i{width:19px;height:19px;border-radius:50%;border:1px solid #777}
#allLights .caption{display:flex;align-items:center;justify-content:space-between;gap:10px}
#allLights .actions{display:flex;flex-wrap:wrap;gap:4px;margin-top:6px}
#allLights .actions button{margin:4px 0}#allLights .actions button:first-child{margin-right:auto}
#allLights .edit{border-top:1px solid #555;margin-top:10px;padding-top:8px}
#allLights .edit label{display:flex;align-items:center;justify-content:space-between;gap:8px;margin:4px 0;font-size:14px}
#allLights .edit input{max-width:55%}#allLights input[type=color]{padding:0;width:80px;height:40px}
#allLights details{padding:8px 0}#allLights summary{cursor:pointer;color:#9bcaff}
#allLights #source{max-width:96%;margin:6px auto}
#allLights #available{max-height:45vh;overflow-y:auto;margin-bottom:8px}
#allLights #libraryResult{white-space:pre-line;color:#baddff;margin:8px auto;scroll-margin-top:80px}
@media(max-width:400px){header button{font-size:16px;padding:8px;margin-inline:3px}#help{min-width:38px}article{margin-inline:6px}}
:focus-visible{outline:3px solid #ffcb54;outline-offset:3px}
button{min-height:44px}pre{white-space:pre-wrap;overflow-wrap:anywhere;text-align:left}
@media(max-width:480px){input,select{max-width:94%}label{overflow-wrap:anywhere}.actions{flex-wrap:wrap}}
</style>
<main>
<nav id="menu" aria-label="WLED Dial Config">
<a id="controller" hidden>Go to WLED</a>
<button data-page="wifi">WiFi &amp; Network</button>
<button data-page="controllers">WLED Controllers</button>
<button data-page="allLights">All Lights Presets</button>
<button data-page="leds">LED &amp; Hardware</button>
<button data-page="controls">Rotary Controls</button>
<button data-page="sec">Security &amp; Updates</button>
<p id="version">WLED Dial )DIAL" DIAL_VERSION R"DIAL(</p><p id="status">Connecting</p>
</nav>
<header hidden id="top"><button id="help" aria-label="Help">?</button>
<button id="back">Back</button><button form="settings" id="save" disabled>Save &amp; Connect</button></header>
<form id="settings" method="post" action="/settings" autocomplete="off" hidden>
<section hidden id="wifi"><h1>WiFi &amp; Network Settings</h1>
<article><h2>Wireless network</h2>
<button type="button" id="scan">Scan</button><select id="networks" aria-label="Available networks" hidden></select>
<div id="profiles"></div>
<template id="profile">
<fieldset class="profile"><hr>
<label>Network name (SSID, empty to not connect):<br><input class="wide" data-key="ssid" maxlength="32"></label>
<label>Network password:<br><input class="wide" data-key="password" type="password" autocomplete="new-password" minlength="8" maxlength="63"></label>
<label>BSSID (optional): <input data-key="bssid" size="17" maxlength="17" placeholder="AA:BB:CC:DD:EE:FF"></label>
<div class="addresses"></div>
</fieldset></template>
<hr><button class="plus" type="button" id="addWifi" aria-label="Add wireless network">+</button>
<button class="plus" type="button" id="removeWifi" aria-label="Remove last wireless network" hidden>−</button>
<p>2.4 GHz · Networks are tried in order.</p></article>
<article><h2>Dial address</h2>
<div id="localURL"></div><p id="localIP"></p>
<small>Use this address to open the dial’s settings on your network.</small></article>
<article><h2>Configure Access Point</h2>
<label>AP SSID (leave empty for no AP):<br><input class="wide" name="apSsid" maxlength="32"></label>
<label>Hide AP name: <input name="apHidden" type="checkbox"></label>
<label>AP password (leave empty for open):<br><input class="wide" id="apPass" type="password" autocomplete="new-password" minlength="8" maxlength="63"></label>
<label>Access Point WiFi channel: <input name="apChannel" type="number" min="1" max="13" required></label>
<label>AP opens: <select name="apMode">
<option value="0">No connection after boot</option><option value="1">Disconnected</option>
<option value="2">Always</option><option value="3">Never (not recommended)</option>
<option value="4">Temporary (no connection after boot)</option></select></label>
<div>AP IP: <span id="apIP">Not active</span></div></article></section>
<section hidden id="controllers"><h1>WLED Controllers</h1>
<p id="orderHelp">Use ↑ and ↓ to set the swipe order. The dial starts on the first available page. Swipe left or right when two or more controllers are enabled.</p>
<button type="button" id="discover">Scan again</button><div id="found" role="status"></div>
<div id="pages"></div>
<button type="button" id="addDevice" class="primary">+ Add controller</button>
<button type="button" id="addGroup">+ Add group</button>
<p>Test reads WLED over the dial’s Wi-Fi. Leave a name blank to follow the controller’s name. Edits take effect after Save &amp; Restart.</p></section>
<section hidden id="leds"><h1>LED &amp; Hardware Settings</h1><p>Dial display and five RGB LEDs</p>
<article><h2>Brightness</h2>
<label>Screen <output></output><input type="range" name="display" min="5" max="100" data-unit="%"></label>
<label>RGB ring <output></output><input type="range" name="ring" min="0" max="100" data-unit="%"></label>
<small>The ring follows WLED brightness up to this limit.</small></article>
<article><h2>Sleep</h2><label>Idle timeout (seconds)<input type="number" name="timeout" min="0" max="3600" required></label>
<small>0 keeps the dial awake. The first touch, press or turn wakes the dial without changing lights.</small>
<label>Wake page <select id="wakePage"></select></label>
<label>Wake mode <select id="wakeMode"><option value="0">Brightness</option><option value="1">Colour</option><option value="2">Presets</option></select></label>
<small>Unavailable pages fall back to All Lights or the first available page. Unsupported modes fall back to Brightness.</small></article></section>
<section hidden id="controls"><h1>Rotary Controls</h1><p>Fine-tune each click of the knob.</p>
<article><h2>Navigation</h2>
<label>Second page <select name="palettePage"><option value="0">Colour</option><option value="1">Palette</option></select></label>
<small>Swipe from Brightness to this page, then Presets. Unavailable pages are skipped.</small>
<input type="hidden" name="modeOrder"><label hidden><input type="checkbox" name="advanced"></label>
<label><input type="checkbox" name="invertSwipe">Reverse swipes</label>
<label><input type="checkbox" name="accelerate">Triple fast brightness and colour steps</label>
<label><input type="checkbox" name="startAtWake">Use wake defaults on startup</label>
<label><input type="checkbox" name="rememberPage">Remember page and basic mode during sleep</label>
<label>Dim after <output></output><input type="range" name="dimAfter" min="0" max="3600" data-unit=" s"></label>
<small>Zero disables dimming. Choose a time shorter than sleep.</small>
<label>Knob press<select name="pressAction"><option value="0">Power</option><option value="1">Undo</option><option value="2">Next mode</option><option value="3">Disabled</option></select></label>
<label>Double tap<select name="tapAction"><option value="0">Power</option><option value="1">Undo</option><option value="2">Next mode</option><option value="3">Disabled</option></select></label></article>
<article><h2>Optional pages</h2>
<small>Check a page to add it after Presets. Uncheck it to remove it. Only supported controls appear.</small>
<input type="hidden" name="extraPages">
<label><input type="checkbox" data-extra="q">Palette Presets</label>
<div id="paletteList" hidden>
<label>Palette names in order<input name="palettePresets" maxlength="512" placeholder="Ocean|Rainbow|Forest"></label>
<small>Leave blank for all visible palettes. Separate exact WLED names with |. Turn and pause to change only the palette. Some effects ignore palettes.</small></div>
<label><input type="checkbox" data-extra="x"><span id="alternate">Palette</span></label>
<label><input type="checkbox" data-extra="t">White temperature</label>
<label><input type="checkbox" data-extra="s">Scenes</label>
<label><input type="checkbox" data-extra="e">Effects</label>
<label><input type="checkbox" data-extra="a">Effect parameters</label>
<label><input type="checkbox" data-extra="c">Colour slots, saturation, value and white</label>
<label><input type="checkbox" data-extra="g">Segment controls</label>
</article>
<article><h2>Rotation</h2>
<label for="brightnessStep">Brightness step <output for="brightnessStep"></output><input type="range" id="brightnessStep" name="brightnessStep" min="1" max="10" step="1" data-unit="%" aria-describedby="stepHelp"></label>
<small id="stepHelp"></small>
<p>Turning down to 0% switches the light off. Start a new turn in either direction to resume its previous brightness.</p>
<label>Colour step <output></output><input type="range" name="hueStep" min="1" max="45" data-unit="°"></label>
<label hidden>Colour slot step <output></output><input type="range" name="colourStep" min="1" max="25" data-unit="%"></label>
<div id="paletteOptions">
<label>Favourite effects and palettes first<input name="favourites" maxlength="512"></label>
<label>Hide effects and palettes<input name="hiddenNames" maxlength="512"></label>
<small>Use exact WLED names separated by |. Example: Ocean|Rainbow</small></div>
<label><input type="checkbox" name="reverse">Reverse direction on all pages</label></article>
<article id="groupControls" hidden><h2>Group controls</h2>
<label><input type="checkbox" name="wakeGroup">Include switched-off lights in brightness changes</label>
<label><input type="checkbox" name="groupRelative">Adjust each member from its own brightness</label>
<small>When some lights are on, adjust the whole group or uncheck to adjust only those already on. If all are off, a new turn brings the group back on at its remembered average.</small>
<p>Leave unchecked for one shared brightness. Effects and palettes stay as they are.</p>
<p>On All Lights, press to turn everything off. If all lights are off, press to turn them all on.</p></article>
<article><h2>Presets</h2><label>Selection delay <output></output><input type="range" name="presetDelay" min="100" max="3000" data-unit=" ms"></label>
<small>Pause for this long after turning to apply the highlighted preset or palette.</small></article></section>
<button type="button" id="discard">Discard edits</button>
</form>
<section hidden id="allLights">
<h1>All Lights Presets</h1>
<p>Local copies saved on this dial. Importing and editing leave the lights as they are.</p>
<button id="importDevice" class="primary" aria-expanded="false" aria-controls="picker" disabled>Import from Device</button>
<article hidden id="picker">
<label for="source">WLED controller</label>
<select id="source"></select><br>
<button id="readPresets">Load presets</button>
<p id="readResult" role="status"></p>
<div id="available"></div>
<div id="batch" hidden>
<small>Existing names get a numbered copy.</small>
<button id="importSelected" class="primary" disabled>Import selected</button></div>
</article>
<p id="libraryResult" role="status" aria-live="polite"></p>
<h2>On this dial <span id="libraryCount"></span></h2>
<div id="collection"></div>
<small>Apply changes real lights. An explicit destination uses its saved member IDs, even outside All Lights. Review assignments after changing controllers.</small>
</section>
<section hidden id="sec"><h1>Security &amp; Update Setup</h1><p>WLED Dial )DIAL" DIAL_VERSION R"DIAL( · CrowPanel 1.28″</p>
<article><h2>Backup &amp; restore</h2><p>Download saved settings without the Wi-Fi password. Import a backup to review before saving.</p>
<button id="backup">Backup configuration</button><button id="import">Restore configuration</button><input hidden type="file" id="file" accept=".json"></article>
<article><h2>Maintenance</h2><p>Hold the touchscreen for 1.5 seconds to see the code for updates and resets.</p>
<label>Maintenance code<input type="password" id="code" inputmode="numeric" maxlength="8" autocomplete="off"></label>
<label>Firmware image<input type="file" id="image" accept=".bin"></label>
<small>Use the CrowPanel firmware.bin application only. Keep power connected.</small><br>
<button id="update">Manual OTA Update</button><progress hidden id="progress" aria-label="Upload progress" max="100"></progress></article>
<article><h2>System information</h2><button id="diagnose">Refresh diagnostics</button>
<pre role="status" id="diagnostics"></pre><a href="/diagnostics" download="dial-diagnostics.json">Download sanitised report</a></article>
<article><h2>Factory reset</h2><p>Clear saved dial settings and local All Lights presets, then return to the setup hotspot.</p><button id="reset">Reset dial</button></article>
</section>
<section hidden id="wled"><h1>Go to WLED</h1><nav id="choices" aria-label="Choose a WLED controller"></nav></section>
<p id="msg" role="status" aria-live="polite"></p>
</main>
<script src="/preset-import.js"></script>
<script src="/controllers.js"></script>
<script>
const $=id=>document.getElementById(id),form=$('settings'),fields=form.elements;
let saved,busy=false,device={},scanTarget,editor,reports=[];
const simple=['apSsid','apHidden','apChannel','apMode','display','ring','timeout','brightnessStep','hueStep','presetDelay','reverse','wakeGroup','groupRelative','favourites','hiddenNames','colourStep'];
const defaults={extraPages:'',palettePresets:'',palettePage:0,groupRelative:false,favourites:'',hiddenNames:'',colourStep:5,dimAfter:0,pressAction:0,tapAction:1,accelerate:false,invertSwipe:false,rememberPage:false,startAtWake:false,advanced:true,modeOrder:'htpsefacg'};
const extras=[...form.querySelectorAll('[data-extra]')];
simple.push(...Object.keys(defaults).filter(k=>!simple.includes(k)));
$('diagnose').onclick=async()=>{
 try{$('diagnostics').textContent=JSON.stringify(await (await fetch('/diagnostics')).json(),null,2)}
 catch{$('diagnostics').textContent='Could not read the dial.'}
};
function route(){
 const page=$(location.hash.slice(1));
 const visible=page?.tagName==='SECTION';
 document.querySelectorAll('section').forEach(s=>s.hidden=s!==page);
 $('menu').hidden=visible;$('top').hidden=!visible;
 form.hidden=$('save').hidden=!visible||!form.contains(page);
 $('save').textContent=page===$('wifi')?'Save & Connect':'Save & Restart';
 $('msg').textContent='';window.scrollTo(0,0);
 if(page===$('allLights')&&saved)openLibrary(saved,reports);
 if(page===$('controllers')&&editor){refreshReports();editor.scan()}
}
function openPage(id){history.replaceState(null,'','#'+id);route()}
document.querySelectorAll('#menu button').forEach(t=>t.onclick=()=>location.hash=t.dataset.page);
$('back').onclick=()=>location.hash='';
$('help').onclick=()=>alert('Settings apply to the dial only. Save to restart with all your edits. Hold the touchscreen for the web address and maintenance code. For recovery, hold the knob while powering on.');
window.onhashchange=route;route();
function refresh(){
 const palette=fields.palettePage.value==='1';
 const enabled=extras.filter(x=>x.checked).map(x=>x.dataset.extra).join('');
 fields.extraPages.value=enabled;
 $('alternate').textContent=palette?'Colour':'Palette';
 $('paletteList').hidden=!enabled.includes('q');
 fields.colourStep.parentElement.hidden=!enabled.includes('c');
 $('wakeMode').options[1].textContent=palette?'Palette':'Colour';
 $('paletteOptions').hidden=!palette&&!/[qxe]/.test(enabled);
 fields.hueStep.parentElement.hidden=palette&&!/[xc]/.test(enabled);
 form.querySelectorAll('[type=range]').forEach(x=>x.previousElementSibling.value=x.value+x.dataset.unit);
 const step=Number($('brightnessStep').value);
 $('brightnessStep').setAttribute('aria-valuetext',step+'% per click');
 $('stepHelp').textContent='1–10% per click. One step up takes 50% to '+(50+step)+'%.';
}
form.oninput=refresh;
const profileRows=()=>[...$('profiles').children];
const field=(row,k)=>row.querySelector('[data-key="'+k+'"]');
function passwordBox(box,keep){
 box.value=keep?'********':'';
 box.dataset.keep=keep?'1':'';
 box.oninput=()=>box.dataset.keep='';
 box.onfocus=()=>{if(box.dataset.keep)box.select()};
}
function wifiButtons(){
 const count=profileRows().length;
 $('addWifi').hidden=count>=4;$('removeWifi').hidden=count<=1;
}
function addWifi(data={}){
 const row=$('profile').content.firstElementChild.cloneNode(true);
 const ssid=field(row,'ssid'),pw=field(row,'password');
 ssid.value=data.ssid||'';field(row,'bssid').value=data.bssid||'';
 passwordBox(pw,!!ssid.value&&[saved,...(saved.extra||[])].some(p=>p.ssid===ssid.value));
 ssid.oninput=()=>{if(pw.dataset.keep)passwordBox(pw,false)};
 ssid.onfocus=()=>scanTarget=ssid;
 for(const [key,label,initial] of [['ip','Static IP (leave at 0.0.0.0 for DHCP)','0.0.0.0'],['gateway','Static gateway:','0.0.0.0'],['mask','Static subnet mask:','255.255.255.0']]){
  const wrap=document.createElement('div'),group=document.createElement('div');
  wrap.textContent=label;group.className='address';group.dataset.key=key;
  const parts=(data[key]??initial).split('.');
  if(parts.length!==4||parts.some(v=>!/^[0-9]{1,3}$/.test(v)||+v>255))throw Error('Invalid IP field.');
  parts.forEach((part,i)=>{
   const input=document.createElement('input');
   input.inputMode='numeric';input.maxLength=3;input.required=true;input.pattern='[0-9]{1,3}';
   input.value=part;input.setAttribute('aria-label',key+' octet '+(i+1));
   input.onfocus=()=>input.select();
   if(i)group.append('.');group.append(input);
  });
  wrap.append(group);row.querySelector('.addresses').append(wrap);
 }
 $('profiles').append(row);scanTarget=ssid;wifiButtons();
}
function readWifi(row){
 const p={ssid:field(row,'ssid').value,bssid:field(row,'bssid').value.trim()};
 const pw=field(row,'password');
 if(!pw.dataset.keep)p.password=pw.value;
 for(const key of ['ip','gateway','mask']){
  p[key]=[...field(row,key).children].map(x=>Number(x.value)).join('.');
 }
 return p;
}
$('addWifi').onclick=()=>{addWifi();scanTarget.focus()};
$('removeWifi').onclick=()=>{$('profiles').lastElementChild.remove();scanTarget=field($('profiles').lastElementChild,'ssid');wifiButtons()};
$('scan').onclick=async()=>{
 const b=$('scan'),list=$('networks');b.disabled=true;b.textContent='Scanning…';list.hidden=true;
 try{
  const r=await fetch('/scan',{method:'POST',headers:{'X-Dial':'settings'}});
  if(!r.ok)throw Error();
  const names=await r.json();list.replaceChildren(new Option('Select network',''));
  for(const name of names)list.add(new Option(name,name));
  list.hidden=!names.length;$('msg').textContent=names.length?'':'No networks found.';
 }catch{$('msg').textContent='Scan unavailable. Enter the network name manually.'}
 finally{b.disabled=false;b.textContent='Scan'}
};
$('networks').onchange=e=>{
 if(!e.target.value||!scanTarget)return;
 const row=scanTarget.closest('fieldset');
 if(scanTarget.value!==e.target.value){passwordBox(field(row,'password'),false);field(row,'bssid').value=''}
 scanTarget.value=e.target.value;field(row,'password').focus();e.target.value='';
};
function destinations(s){
 const all=AllLights.devices(s,false,reports);
 if(!all.length)return;
 $('controller').hidden=false;
 $('controller').href=all.length===1?'http://'+all[0].host+'/':'#wled';
 $('choices').replaceChildren();
 for(const item of all){
  const a=document.createElement('a');
  a.href='http://'+item.host+'/';
  a.textContent=item.name||item.host;
  if(item.name!==item.host){
   const sub=document.createElement('small');sub.textContent=item.host;a.append(sub);
  }
  $('choices').append(a);
 }
}
async function refreshReports(){
 const result=await editor.refresh();
 if(result){reports=result;destinations(saved)}
}
function fill(data){
 data={...defaults,...data};
 if(typeof data.extraPages!=='string'||/[^qxtseacg]/.test(data.extraPages)||new Set(data.extraPages).size!==data.extraPages.length)throw Error('Invalid optional pages.');
 const pages=Controllers.fromBackup(data);
 const wake=Controllers.wakeTarget(data,pages);
 data={apSsid:saved.apSsid,apChannel:1,apMode:0,apHidden:false,...data,brightnessStep:Controllers.stepPercent(data),wakeGroup:Controllers.wakeGroup(data)};
 if(typeof data.ssid!=='string'||!Array.isArray(data.extra??[])||(data.extra??[]).length>3)throw Error();
 for(const k of simple){
  if(typeof data[k]!==typeof saved[k])throw Error('Incomplete backup.');
  const x=fields.namedItem(k);
  if(x.type==='select-one'&&![...x.options].some(o=>o.value===String(data[k])))throw Error('Invalid option.');
  if(x.type==='range' && (!Number.isInteger(data[k])||data[k]<+x.min||data[k]>+x.max))throw Error('Invalid backup range.');
 }
 for(const k of simple){
  const x=fields.namedItem(k);
  if(x.type==='checkbox')x.checked=data[k];else x.value=data[k];
 }
 for(const x of extras)x.checked=data.extraPages.includes(x.dataset.extra);
 $('groupControls').hidden=device.multiple===false;
 editor.load(pages);
 $('wakePage').value=wake.wakePage;
 $('wakeMode').value=wake.wakeMode===3?0:wake.wakeMode;
 $('profiles').replaceChildren();addWifi(data);(data.extra||[]).forEach(addWifi);
 scanTarget=field($('profiles').firstElementChild,'ssid');
 passwordBox($('apPass'),device.apProtected);refresh();
}
async function statusCheck(){
 if(busy)return;
 try{const r=await fetch('/status');if(!r.ok)throw Error();$('status').textContent=await r.text()}
 catch{$('status').textContent='Offline'}
 $('status').classList.toggle('online',$('status').textContent==='WLED connected');
 if(editor&&(!$('controllers').hidden||!$('menu').hidden))refreshReports();
}
statusCheck();setInterval(statusCheck,8000);
Promise.all(['/settings','/device'].map(url=>fetch(url).then(r=>r.json()))).then(([s,info])=>{
 device=info;
 $('localURL').textContent=info.url;$('localIP').textContent=info.ip?'Dial IP: '+info.ip:'';
 $('apIP').textContent=info.apIP||'Not active';
 editor=Controllers.editor(info.multiple!==false);
  saved={...defaults,...s};fill(s);$('save').disabled=false;
 destinations(s);refreshReports();
 if(!$('controllers').hidden)editor.scan();
 if(!$('allLights').hidden)openLibrary(s,reports);
 if(!s.ssid&&!location.hash)location.hash='wifi';
})
 .catch(()=>$('msg').textContent='Could not read settings. Reload this page.');
$('discard').onclick=()=>{if(saved)fill(saved);$('msg').textContent='Edits discarded.'};
async function post(path,body){
 if(busy)return;
 busy=true;
 const headers={'X-Dial':'settings'};
 if(path==='/settings')headers['Content-Type']='application/json';
 else headers['X-Dial-Code']=$('code').value;
 $('msg').textContent=path==='/update'?'Installing firmware… keep power connected.':'Saving…';
 try{
  const r=path!=='/update'?await fetch(path,{method:'POST',headers,body}):await new Promise((resolve,reject)=>{
   const xhr=new XMLHttpRequest();xhr.open('POST',path);
   for(const [k,v] of Object.entries(headers))xhr.setRequestHeader(k,v);
   const bar=$('progress');bar.hidden=false;bar.value=0;
   xhr.upload.onprogress=e=>{if(e.lengthComputable)bar.value=100*e.loaded/e.total};
   xhr.onerror=()=>reject(Error('Connection lost. Check the running version before retrying.'));
   xhr.onload=()=>resolve(new Response(xhr.responseText,{status:xhr.status}));xhr.send(body);
  });
  if(!r.ok)throw Error(await r.text());
  $('msg').textContent=path==='/reset'||(path==='/settings'&&!JSON.parse(body).ssid)?'Restarting. Join the Wi-Fi shown on the dial.':'Restarting. Rejoin your Wi-Fi and open '+device.url+' or the address on the dial.';
  $('status').textContent='Restarting';
 }catch(e){busy=false;$('msg').textContent=e.message}
}
form.addEventListener('invalid',e=>{
 openPage(e.target.closest('section').id);
},true);
form.onsubmit=e=>{
 e.preventDefault();if(!saved)return;
 refresh();
 const names=fields.palettePresets.value.split('|').map(s=>s.trim()).filter(Boolean);
 fields.palettePresets.value=[...new Set(names)].join('|');
 if(new TextEncoder().encode(fields.palettePresets.value).length>512||names.some(n=>new TextEncoder().encode(n).length>96)){
  openPage('controls');$('msg').textContent='Use up to 96 bytes per palette name and 512 bytes in total.';return
 }
 let pages;
 try{pages=editor.read()}catch(err){openPage('controllers');$('msg').textContent=err.message;return}
 const profiles=profileRows().map(readWifi).filter(p=>p.ssid);
 const data={version:3,pages,wakePage:+$('wakePage').value,wakeMode:+$('wakeMode').value,
  ...(profiles[0]||{ssid:'',password:''}),extra:profiles.slice(1)};
 for(const k of simple){
  const x=fields.namedItem(k);
  data[k]=x.type==='checkbox'?x.checked:['range','number','select-one'].includes(x.type)?+x.value:x.value;
 }
 const hosts=pages.map(x=>x.host).filter(Boolean);
 if(!$('apPass').dataset.keep)data.apPassword=$('apPass').value;
 if(profiles.some(p=>p.ip!=='0.0.0.0'&&hosts.includes(p.ip))){openPage('controllers');$('msg').textContent='The dial needs its own IP, different from each WLED controller.';return}
 post('/settings',JSON.stringify(data));
};
$('backup').onclick=()=>{
 if(!saved)return;
 const a=document.createElement('a');a.download='dial-settings.json';
 a.href=URL.createObjectURL(new Blob([JSON.stringify(saved,null,2)],{type:'application/json'}));
 a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
};
$('import').onclick=()=>$('file').click();
$('file').onchange=async e=>{
  try{const f=e.target.files[0];if(!f||f.size>8192)throw Error();fill(JSON.parse(await f.text()));openPage('wifi');
 $('msg').textContent='Backup loaded. Review settings and re-enter Wi-Fi credentials if needed before saving.'}
 catch{$('msg').textContent='Invalid settings backup.'}e.target.value='';
};
$('update').onclick=async()=>{
 const f=$('image').files[0];
 if(!f||!f.name.toLowerCase().endsWith('.bin')){$('msg').textContent='Choose a firmware.bin file.';return}
 const h=new Uint8Array(await f.slice(0,36).arrayBuffer());
 if(f.size<4096||f.size>6553600||h[0]!==233||h[12]!==9||h[13]!==0||h[32]!==50||h[33]!==84||h[34]!==205||h[35]!==171){
  $('msg').textContent='Select the ESP32-S3 application. Factory images are USB only.';return;
 }
 if(confirm('Install this firmware and restart the dial?'))post('/update',f);
};
$('reset').onclick=()=>{if(confirm('Erase all saved dial settings and local All Lights presets, then restart in setup mode?'))post('/reset','')};
</script></html>)DIAL";
