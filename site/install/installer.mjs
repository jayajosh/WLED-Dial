import {usb, verify, inspect, write, backup, InstallError} from './flash.mjs';

const $=id=>document.getElementById(id);
const theme='wled-dial-theme';
function setTheme(name) {
  document.documentElement.dataset.theme=name;
  $('theme').setAttribute('aria-label',name==='dark'?'Switch to light mode':'Switch to dark mode');
  document.querySelector('meta[name=theme-color]').content=name==='dark'?'#0d1117':'#ffffff';
}
try { if (localStorage.getItem(theme)==='light') setTheme('light'); } catch {}
$('theme').onclick=()=>{
  setTheme(document.documentElement.dataset.theme==='dark'?'light':'dark');
  try { localStorage.setItem(theme,document.documentElement.dataset.theme); } catch {}
};

let image, serial, session, busy=false;
function show(id) {
  for(const name of ['choose','review','done','unavailable']) $(name).hidden=name!==id;
}
function notice(text,error=false) {
  $('status').textContent=text;
  $('status').toggleAttribute('data-error',error);
}
function progress(text,percent) {
  notice(percent===null?text:`${text} ${percent}%`);
  $('progress').hidden=false;
  if (percent===null) $('progress').removeAttribute('value');
  else $('progress').value=percent;
}
function lock(active) {
  busy=active;
  for(const id of ['modes','connect','backup','cancel','confirm']) $(id).disabled=active;
  $('install').disabled=active||!$('confirm').checked;
  if (!active) $('progress').hidden=true;
}
window.addEventListener('beforeunload',event=>{
  if (!busy && !session) return;
  event.preventDefault();
  event.returnValue=true;
});

async function release(reset) {
  const current=session;
  session=null;
  if (!current) return true;
  let ok=true;
  if (reset && current.loader.chip) {
    try { await current.loader.after('hard_reset'); } catch { ok=false; }
  }
  try { await current.transport.disconnect(); } catch { ok=false; }
  return ok;
}
async function restart(text,error=false,reset=true) {
  lock(true);
  const closed=await release(reset);
  $('confirm').checked=false;
  show('choose');
  lock(false);
  notice(text+(closed?'':' Unplug and reconnect the dial.'),error);
  $('connect').focus();
}

$('connect').onclick=async()=>{
  if (busy || session || !image || !serial) return;
  const mode=document.querySelector('input[name=mode]:checked').value;
  lock(true);
  notice('Select the CrowPanel USB port in the browser prompt.');
  try {
    const port=await navigator.serial.requestPort({filters:[usb]});
    const info=port.getInfo();
    if (info.usbVendorId!==usb.usbVendorId || info.usbProductId!==usb.usbProductId)
      throw new InstallError('Select the CrowPanel’s native USB Serial/JTAG port.');
    const transport=new serial.Transport(port);
    const loader=new serial.ESPLoader({transport,baudrate:115200,romBaudrate:115200,
      terminal:{clean(){},write(){},writeLine(){}}});
    session={loader,transport,mode,port};
    progress('Checking chip, memory and compatibility…',null);
    await inspect(loader,image,mode);
    const fresh=mode==='fresh';
    $('reviewTitle').textContent=fresh?'Review fresh install':'Review update';
    $('confirm').checked=false;
    $('confirmText').textContent=fresh?
      'This is my CrowPanel 1.28″. Erase all its data, including settings, scenes and the previous firmware.':
      'This is my CrowPanel 1.28″. Update its firmware and keep the saved settings and scenes.';
    $('install').classList.toggle('destructive',fresh);
    $('install').textContent=fresh?'Erase and install':'Install update';
    show('review');
    lock(false);
    notice('Connected. No changes have been written.');
    $('backup').focus();
  } catch(error) {
    const cancelled=error.name==='NotFoundError';
    await restart(cancelled?'Port selection cancelled.':error instanceof InstallError?error.message:
      'Connection failed. Close serial monitors, reconnect the USB cable and try again.',!cancelled);
  }
};
$('confirm').onchange=()=>{ $('install').disabled=busy||!$('confirm').checked; };
$('cancel').onclick=()=>restart('Disconnected. No firmware changes made.');
navigator.serial?.addEventListener('disconnect',event=>{
  if (!busy && session?.port===event.target) restart('USB disconnected. Reconnect and try again.',true,false);
});
$('backup').onclick=async()=>{
  if (!session || busy) return;
  lock(true);
  $('confirm').checked=false;
  progress('Reading a private flash backup…',0);
  try {
    const blob=await backup(session.loader,progress);
    const link=document.createElement('a');
    link.download='WLED-Dial-private-backup.bin';
    link.href=URL.createObjectURL(blob);
    link.click();
    setTimeout(()=>URL.revokeObjectURL(link.href),60000);
    lock(false);
    notice('Backup read. Check that the 16 MB download completed before continuing.');
  } catch {
    await restart('Could not read a complete backup. Reconnect the dial. No changes written.',true);
  }
};
$('install').onclick=async()=>{
  if (!session || busy || !$('confirm').checked) return;
  const {mode,loader}=session;
  lock(true);
  show(null);
  try {
    await write(loader,image,mode,$('confirm').checked,progress);
  } catch {
    await restart('Installation or verification failed. Flash may be incomplete. Reconnect the dial and retry. See recovery help below.',true,false);
    return;
  }
  progress('Verified. Restarting the dial…',100);
  const reset=await release(true);
  $('confirm').checked=false;
  lock(false);
  show('done');
  $('next').textContent=mode==='fresh'?
    'Join the setup Wi-Fi shown on the dial. Open http://192.168.4.1, save your 2.4 GHz Wi-Fi and add lights under WLED Controllers.':
    'Check that the dial starts and your lights reconnect. Hold the screen for 1.5 seconds to find the settings address.';
  notice(reset?'Restart requested. Check the display to confirm boot.':'Unplug and reconnect the dial to restart it.');
  $('again').focus();
};
$('again').onclick=()=>{
  document.querySelector('[value="update"]').checked=true;
  restart('Ready to connect.');
};

async function start() {
  if (!window.isSecureContext || !['http:','https:'].includes(location.protocol)) {
    $('version').textContent='USB installer';
    notice('Open this installer over HTTPS or localhost in desktop Chrome or Edge.',true);
    return;
  }
  try {
    const response=await fetch('./dist/manifest.json',{cache:'no-store'});
    if (!response.ok) throw Error();
    const manifest=await response.json();
    const firmware=await fetch('./dist/factory.bin',{cache:'no-store'});
    if (!firmware.ok) throw Error();
    image=await verify(manifest,new Uint8Array(await firmware.arrayBuffer()));
    $('version').textContent=`v${manifest.version} · ${manifest.version.includes('-rc')?'Release candidate':'Room'}`;
    $('factoryHash').textContent=manifest.sha256;
    $('appHash').textContent=manifest.applicationSha256;
    if (/^[0-9a-f]{40}$/.test(manifest.commit))
      $('source').href=`https://github.com/jayajosh/WLED-Dial/tree/${manifest.commit}`;
    // Download the same verified bytes even if the host deploys a new build
    // while the user is reviewing this page.
    const prefix=`WLED-Dial-${manifest.version}-ESP32S3`;
    for (const [id,name,data] of [
      ['application',prefix+'.bin',image.subarray(manifest.offsets['firmware.bin'])],
      ['factory',prefix+'-Factory.bin',image]
    ]) {
      $(id).download=name;
      $(id).href=URL.createObjectURL(new Blob([data],{type:'application/octet-stream'}));
    }
    $('guide').href='./dist/installation.txt';
    $('files').hidden=false;
  } catch(error) {
    $('version').textContent='Firmware unavailable';
    show('unavailable');
    notice(error instanceof InstallError?error.message:'USB installation is disabled on this page.',true);
    return;
  }
  if (!navigator.serial?.requestPort || window.top!==window) {
    notice('USB installation needs desktop Chrome or Edge. Open this page directly in a browser with Web Serial.',true);
    return;
  }
  try {
    serial=await import('./dist/serial.mjs');
    $('connect').disabled=false;
    notice('Connecting restarts the dial. You’ll review the board before installing.');
  } catch {
    notice('USB tools could not load. Reload this page or use PlatformIO.',true);
  }
}
start();
