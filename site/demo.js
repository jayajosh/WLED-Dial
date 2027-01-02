// A local UI model for the project page. No device or network connection.
(() => {
  'use strict';
  const $ = id => document.getElementById(id);
  const all = q => Array.from(document.querySelectorAll(q));
  const clamp = (n, low, high) => Math.min(high, Math.max(low, n));
  const wrap = (n, size) => ((n % size) + size) % size;
  const demo = $('demo');
  const knob = $('knob');
  const level = $('level');
  const presets = [
    { name: 'Aurora', hue: 161, brightness: 74, tones: [153, 170, 199, 240] },
    { name: 'Violet', hue: 267, brightness: 55, tones: [291, 267, 253, 267] },
    { name: 'Ember', hue: 24, brightness: 41, tones: [9, 23, 38, 23] }
  ];
  const defaults = () => ({power:true, brightness:72, hue:170, preset:null});
  const modeNames = ['Brightness', 'Colour', 'Presets'];
  let state = defaults(), mode = 0, selected = 0, pending = null, previous = null;
  const lights=[state,{...defaults(),hue:285,brightness:35}];
  let target=0;
  $('target').onchange=()=>{
    lights[target]=state;
    target=$('target').selectedIndex;
    state=lights[target];
    previous=null;
    knob.setAttribute('aria-label',$('target').value+' light power');
    setMode(mode);
  };
  let gesture;
  const pixels = Array.from({length:20}, () => $('strip').appendChild(document.createElement('i')));
  const setAttr = (name, attr, value) => $(name).setAttribute(attr, String(value));
  const pressed = (node, value) => node.setAttribute('aria-pressed',String(value));
  const paint = (name, on) => { $(name).style.display = on ? '' : 'none'; };
  function setTheme(light) {
    document.documentElement.dataset.theme = light ? 'light' : 'dark';
    const label = light ? 'Switch to dark mode' : 'Switch to light mode';
    $('theme').title = label;
    $('theme').setAttribute('aria-label', label);
    document.querySelector('meta[name=theme-color]').content = light ? '#ffffff' : '#0d1117';
  }
  try { setTheme(localStorage.getItem('wled-dial-theme') === 'light'); } catch {}
  $('theme').addEventListener('click', () => {
    setTheme(document.documentElement.dataset.theme !== 'light');
    try { localStorage.setItem('wled-dial-theme', document.documentElement.dataset.theme); } catch {}
  });
  const nav = all('.links a[href^="#"]');
  const sections = nav.map(link=>document.querySelector(link.hash));
  function updateNav() {
    const top = document.querySelector('header').offsetHeight + 48;
    let current = 0;
    sections.forEach((section,i) => { if (section.getBoundingClientRect().top <= top) current = i; });
    if (Math.ceil(scrollY + innerHeight) >= document.documentElement.scrollHeight - 4) current = sections.length - 1;
    nav.forEach((item,i) => i===current ? item.setAttribute('aria-current','location') : item.removeAttribute('aria-current'));
  }
  window.addEventListener('scroll', updateNav, {passive:true});
  window.addEventListener('resize', updateNav);
  updateNav();

  function render() {
    const {hue,brightness,power,preset} = state;
    const slot = presets[selected];
    const tint = 'hsl(' + hue + ' 93% 55%)';
    demo.style.setProperty('--light',tint);
    demo.style.setProperty('--light-level',power ? String(.08+brightness*.0037) : '0');
    ['brightness','colour','presets'].forEach((item,i) => paint(item, power && mode===i));
    paint('dots',power && mode===0);
    paint('displayOff',!power);
    $('percent').textContent = brightness + '%';
    setAttr('meter','stroke-dasharray', String(542.45*brightness/100)+' 550');
    setAttr('marker','transform','rotate('+hue+' 160 153)');
    setAttr('marker-colour','fill',tint);
    const stops=$('gem').querySelectorAll('stop');
    stops.forEach((s,i)=>s.setAttribute('stop-color','hsl('+hue+' 91% '+[85,65,51,35][i]+'%)'));
    setAttr('colour-chip','stroke','hsl('+hue+' 95% 88%)');
    $('count').textContent = (selected+1)+' / '+presets.length;
    setAttr('preset-pointer','transform','rotate('+(selected*120)+' 160 153)');
    setAttr('wave','stroke',$('p'+selected).getAttribute('stroke'));
    $('preset-label').textContent = slot.name;
    pressed(knob,power);
    pressed($('power'),power);
    $('power').querySelector('span').textContent = power?'On':'Off';
    all('[data-mode]').forEach((node,i) => pressed(node, i===mode));
    all('[data-preset]').forEach((node,i) => {
      pressed(node,selected===i);
      node.disabled=!power;
    });
    $('readout').textContent = !power ? 'Off' : [brightness+'%', hue+'°', slot.name][mode];
    level.hidden = mode===2;
    level.min = mode===0 ? 1 : 0;
    level.max = mode===0 ? 100 : 359;
    level.classList.toggle('hue', mode===1);
    level.value = mode===0 ? brightness : hue;
    level.setAttribute('aria-label', modeNames[mode]);
    level.setAttribute('aria-valuetext', $('readout').textContent);
    level.disabled=!power;
    document.querySelector('.preset-list').hidden=mode!==2;
    $('minus').disabled=!power || (mode===0 && brightness===1);
    $('plus').disabled=!power || (mode===0 && brightness===100);
    $('minus').setAttribute('aria-label',['Dim','Previous hue','Previous preset'][mode]);
    $('plus').setAttribute('aria-label',['Brighten','Next hue','Next preset'][mode]);
    $('undo').hidden=!power || mode!==2 || !previous || pending!==null;
    const effects = preset!==null ? presets[preset].tones : [hue];
    pixels.forEach((pixel,i) => {
      const h = effects[Math.floor(i/5) % effects.length];
      pixel.style.color = power ? 'hsl('+h+' 96% '+(4+brightness*.57)+'%)' : '#1c242d';
    });
    let advice = [
      preset===null?'Adjust the brightness without changing the colour.':'The '+presets[preset].name+' preset stays active as you dim the light.',
      'Turning in Colour switches the light to Solid.',
      pending!==null?'Selecting '+slot.name+'…':preset===selected?slot.name+' is active.':'Choose a preset or turn the dial. Pause briefly to apply it.'
    ][mode];
    if(!power) advice='Press the dial or the power button to turn it back on.';
    if ($('hint').textContent!==advice) $('hint').textContent=advice;
  }

  function cancelRecall() {
    if(pending!==null) { clearTimeout(pending); pending=null; }
  }
  function setMode(i) {
    cancelRecall();
    mode=wrap(i,3);
    selected=state.preset??0;
    render();
  }
  function togglePower() {
    cancelRecall();
    state.power=!state.power;
    selected=state.preset??0;
    render();
  }
  function recall(index) {
    if(!state.power) return;
    cancelRecall();
    selected=wrap(index,presets.length);
    pending=setTimeout(()=>{
      pending=null;
      const item=presets[selected];
      if(state.preset!==selected || state.brightness!==item.brightness) previous={...state};
      state={power:true, hue:item.hue, brightness:item.brightness, preset:selected};
      render();
    },450);
    render();
  }
  function adjust(value) {
    if(!state.power) return;
    if(mode===2) return recall(value);
    if(mode===0) state.brightness=clamp(value,1,100);
    if(mode===1) { state.hue=wrap(value,360); state.preset=null; }
    previous=null;
    render();
  }
  function turn(steps) {
    adjust([state.brightness+steps*5,state.hue+steps*5,selected+steps][mode]);
  }
  function reset() {
    cancelRecall();
    state=defaults();
    previous=null;
    setMode(0);
    knob.focus({preventScroll:true});
  }

  const trailer = document.querySelector('#trailer video');
  const playTrailer = $('play-trailer');
  if (trailer && playTrailer) {
    trailer.hidden = true;
    playTrailer.hidden = false;
    playTrailer.addEventListener('click', () => {
      playTrailer.hidden = true;
      trailer.hidden = false;
      trailer.focus({preventScroll:true});
      trailer.play().catch(error => {
        if (error.name !== 'AbortError') $('trailer-error').hidden = false;
      });
    });
    trailer.addEventListener('playing', () => $('trailer-error').hidden = true);
  }

  all('[data-open]').forEach(button=>button.addEventListener('click',()=>{
    trailer?.pause();
    setMode(+button.dataset.open);
    demo.showModal();
    demo.scrollTop=0;
    knob.focus({preventScroll:true});
  }));
  $('reset').addEventListener('click',reset);
  for(const id of ['close','done']) $(id).addEventListener('click',()=>demo.close());
  demo.addEventListener('close',()=>{cancelRecall();gesture=null;});
  demo.addEventListener('click',e=>{
    if(e.target!==demo) return;
    const b=demo.getBoundingClientRect();
    if (e.clientX<b.left||e.clientX>b.right||e.clientY<b.top||e.clientY>b.bottom) demo.close();
  });
  all('[data-mode]').forEach((button,i)=>button.addEventListener('click',()=>setMode(i)));
  all('[data-preset]').forEach((button,i)=>button.addEventListener('click',()=>recall(i)));
  $('power').addEventListener('click',togglePower);
  $('plus').addEventListener('click',()=>turn(1));
  $('minus').addEventListener('click',()=>turn(-1));
  level.addEventListener('input',()=>adjust(+level.value));
  $('undo').addEventListener('click',()=>{
    if(!previous) return;
    state=previous;
    previous=null;
    selected=state.preset??0;
    render();
  });
  knob.addEventListener('keydown',event=>{
    const keys = {ArrowLeft:()=>turn(-1),ArrowRight:()=>turn(1),ArrowUp:()=>setMode(mode+1),ArrowDown:()=>setMode(mode-1)};
    if(Object.hasOwn(keys,event.key)) {
      event.preventDefault();
      keys[event.key]();
    }
  });
  // Native click keeps Enter, Space and assistive technologies working.
  let ignoreClick=false;
  knob.addEventListener('click',e=>{
    if(e.detail===0 || !ignoreClick) togglePower();
    ignoreClick=false;
  });
  const radians=(x,y)=>Math.atan2(y,x);
  knob.addEventListener('pointerdown',event=>{
    if(event.button!==0||!event.isPrimary) return;
    const b=knob.getBoundingClientRect();
    const cx=b.left+b.width/2,cy=b.top+b.height*.48;
    const x=event.clientX-cx,y=event.clientY-cy;
    ignoreClick=false;
    gesture={id:event.pointerId,cx,cy,x,y,angle:radians(x,y),distance:0,
      rim:Math.hypot(x,y)>b.width*.30,action:null};
    knob.setPointerCapture(event.pointerId);
  });
  knob.addEventListener('pointermove',event=>{
    const g=gesture;
    if(!g || event.pointerId!==g.id) return;
    const x=event.clientX-g.cx,y=event.clientY-g.cy,dx=x-g.x,dy=y-g.y;
    if(!g.action && Math.hypot(dx,dy)<7) return;
    ignoreClick=true;
    if(!g.action) g.action=g.rim?'rim':Math.abs(dy)>Math.abs(dx)?'swipe':'slide';
    if(g.action==='swipe') return;
    if(g.action==='rim') {
      const angle=radians(x,y);
      let delta=angle-g.angle;
      g.angle=angle;
      if(Math.abs(delta)>Math.PI) delta-=Math.sign(delta)*2*Math.PI;
      g.distance+=delta*180/Math.PI;
    } else {
      g.distance+=dx;
      g.x=x;
    }
    const step=g.action==='rim'?[11.2,5,54][mode]:[8,4,36][mode];
    const n=Math.trunc(g.distance/step);
    if(n) {
      g.distance-=n*step;
      turn(n);
    }
  });
  knob.addEventListener('pointerup',event=>{
    const g=gesture;
    if(!g||event.pointerId!==g.id) return;
    const dy=event.clientY-g.cy-g.y;
    if(g.action==='swipe'&&Math.abs(dy)>24) setMode(mode-Math.sign(dy));
    gesture=null;
  });
  knob.addEventListener('pointercancel',()=>{gesture=null;ignoreClick=true;});
  render();
})();
