'use strict';

const Controllers = (() => {
  const max = 8;
  const device = p => p.id > 0 && p.id <= max;
  const bit = p => 1 << (p.id - 1);

  function normalize(raw) {
    if (typeof raw !== 'string') throw Error('Missing controller address.');
    const host = raw.trim().toLowerCase();
    const parts = host.split('.');
    if (parts.length === 4 && parts.every(v => /^(0|[1-9][0-9]{0,2})$/.test(v) && +v <= 255) &&
        +parts[0] && +parts[0] !== 127 && +parts[0] < 224) return host;
    const dns = host.replace(/\.$/, '');
    if (host.length <= 96 && dns !== 'localhost' && !/(^|\.)([0-9]+|0x[0-9a-f]*)$/.test(dns) &&
        dns.split('.').every(v => /^[a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?$/.test(v))) return dns;
    throw Error('Use an IPv4 address or hostname without a port, path or http:// prefix.');
  }

  function discoveries(items) {
    const found = new Map();
    for (const item of items) {
      const ip = typeof item === 'string' ? item : item?.ip;
      if (typeof ip !== 'string' || !/^\d+\.\d+\.\d+\.\d+$/.test(ip)) continue;
      try { normalize(ip); } catch { continue; }
      const name = typeof item.name === 'string' ? item.name.trim() : '';
      if (!found.has(ip) || name) found.set(ip, name);
    }
    return found;
  }

  function validate(pages) {
    if (!Array.isArray(pages) || pages.length > 2 * max + 1) throw Error('Invalid page list.');
    const ids = new Set(), hosts = new Set();
    let devices = 0;
    const result = pages.map(p => {
      const id = p.id;
      if (!Number.isInteger(id) || id < 0 || id > 2 * max || ids.has(id)) throw Error('Invalid page ID.');
      ids.add(id);
      if (p.hidden!==undefined && typeof p.hidden!=='boolean') throw Error('Invalid page visibility.');
      const visibility=p.hidden?{hidden:true}:{};
      if (!id) return {id,...visibility};
      if (typeof p.name !== 'string' || /[\x00-\x1f\x7f]/.test(p.name) ||
          new TextEncoder().encode(p.name).length > 48) throw Error('Use a name up to 48 bytes long.');
      const name = p.name.trim();
      if (!device(p)) {
        if (!name) throw Error('Give each group a name.');
        if (!Number.isInteger(p.members) || p.members < 1 || p.members >= 1 << max)
          throw Error('Select at least one controller for each group.');
        const group={id,name,members:p.members,...visibility};
        if(p.segments!==undefined){
          if(!p.segments||typeof p.segments!=='object'||Array.isArray(p.segments))throw Error('Invalid segment assignments.');
          for(const [deviceId,seg] of Object.entries(p.segments)){
            if(!/^[1-8]$/.test(deviceId)||!Number.isInteger(seg)||seg<0||seg>255)throw Error('Use a segment ID from 0 to 255.');
            if(p.members&(1<<(deviceId-1)))(group.segments??={})[deviceId]=seg;
          }
        }
        return group;
      }
      if (typeof p.enabled !== 'boolean' || typeof p.all !== 'boolean') throw Error('Invalid controller options.');
      const host = normalize(p.host);
      if (hosts.has(host)) throw Error('Use a different address for each controller.');
      hosts.add(host);
      devices |= bit(p);
      return {id, name, host, enabled: p.enabled, all: p.all,...visibility};
    });
    if (!ids.has(0) || result.some(p => p.members & ~devices)) throw Error('Invalid group membership.');
    return result;
  }

  function fromBackup(data) {
    if (data.version === 2 || data.version === 3) return validate(data.pages);
    if (data.version !== 1 || typeof data.host !== 'string' ||
        !Array.isArray(data.links ?? []) || (data.links ?? []).length > 7) throw Error('Invalid backup.');
    const old = [...(data.host ? [data] : []), ...(data.links ?? [])];
    return validate([{id: 0}, ...old.map(({host, name}, i) =>
      ({id: i + 1, host, name, enabled: true, all: true}))]);
  }

  function stepPercent({version, brightnessStep, relative}) {
    if (relative !== undefined && typeof relative !== 'boolean') throw Error('Invalid group setting.');
    if (![1, 2, 3].includes(version) || !Number.isInteger(brightnessStep) ||
        brightnessStep < 1 || brightnessStep > (version === 3 ? 10 : 64))
      throw Error('Invalid brightness step.');
    if (version === 3) return brightnessStep;
    return Math.max(1, Math.min(10, Math.round(brightnessStep * 100 / 255)));
  }

  function wakeGroup({wakeGroup = true}) {
    if (typeof wakeGroup !== 'boolean') throw Error('Invalid group brightness option.');
    return wakeGroup;
  }

  // Membership uses stable device IDs, independent of page order.
  function remove(pages, page) {
    const mask = device(page) ? bit(page) : 0;
    return pages.filter(p => p !== page && !(mask && p.members === mask)).map(p => {
      if(p.id<=max)return p;
      const next={...p,members:p.members&~mask};
      if(mask&&p.segments){next.segments={...p.segments};delete next.segments[page.id]}
      return next;
    });
  }

  function wakeTarget({wakePage = 0, wakeMode = 0}, pages) {
    if (!Number.isInteger(wakeMode) || wakeMode < 0 || wakeMode > 3 ||
        !pages.some(p => p.id === wakePage)) throw Error('Invalid wake target.');
    return {wakePage, wakeMode};
  }

  function editor(multiple) {
    const el = id => document.getElementById(id);
    const root = el('pages'), addDevice = el('addDevice'), addGroup = el('addGroup');
    const reports = new Map(), tested = new Map();
    let pages = [], labels = [], loading = false;
    if (!multiple) {
      el('orderHelp').textContent = 'Single-controller firmware: the knob targets the first enabled controller. Install the room build for swipe navigation and groups.';
      addGroup.hidden = true;
    }
    function node(tag, text, cls) {
      const n = document.createElement(tag);
      if (text != null) n.textContent = text;
      if (cls) n.className = cls;
      return n;
    }
    function button(text, click, cls) {
      const b = node('button', text, cls);
      b.type = 'button';
      b.onclick = click;
      return b;
    }
    function input(p, key, title, placeholder) {
      const label = node('label', title), field = node('input');
      field.value = p[key];
      field.required = key === 'host' || !device(p);
      field.maxLength = key === 'host' ? 96 : 48;
      field.placeholder = placeholder;
      field.autocapitalize = 'off';
      field.spellcheck = false;
      field.oninput = () => { p[key] = field.value; update(); };
      label.append(field);
      return label;
    }
    function check(text, checked, change) {
      const label = node('label'), box = node('input');
      box.type = 'checkbox';
      box.checked = checked;
      box.onchange = () => { change(box.checked); update(); };
      label.append(box, text);
      return label;
    }
    function address(p) {
      try { return normalize(p.host); } catch { return ''; }
    }
    const report = p => tested.get(address(p)) || reports.get(address(p));
    const name = p => p.name.trim() || report(p)?.name || p.host.trim() || `Controller ${p.id}`;
    const wake = el('wakePage');
    wake.parentElement.hidden = !multiple;
    function update() {
      labels.forEach(fn => fn());
      for(const b of el('found').querySelectorAll('button')) {
        const ip=b.dataset.ip;
        const added=pages.some(p=>device(p)&&(address(p)===ip||report(p)?.ip===ip));
        b.disabled=added||addDevice.disabled;
        b.textContent=(added?'Added: ':'+ ')+b.dataset.label;
      }
      const id = +wake.value;
      const options = pages.map(p => [!p.id ? 'All Lights' : device(p) ? name(p) :
        p.name.trim() || 'New group', p.id]);
      if (wake.length === options.length && options.every(([text, value], i) =>
        wake.options[i].textContent === text && +wake.options[i].value === value)) return;
      wake.replaceChildren(...options.map(([text, value]) => new Option(text, value)));
      wake.value = pages.some(p => p.id === id) ? id : 0;
    }
    function duplicate(p) {
      const host = address(p);
      const ip = report(p)?.ip || host;
      return host && pages.some(q => q !== p && device(q) &&
        (host === address(q) || ip === (report(q)?.ip || address(q))));
    }
    async function test(p, btn, note) {
      btn.disabled = true;
      note.textContent = 'Reading WLED…';
      const host = address(p);
      try {
        if (!host) throw Error('Check the IPv4 address or hostname.');
        const r = await fetch('/test', {method: 'POST', headers: {'X-Dial': 'settings'}, body: host});
        if (!r.ok) throw Error(await r.text());
        const data = await r.json();
        tested.set(host, {...data, state: 'Online'});
        note.textContent = `WLED responded${data.name ? ': ' + data.name : ''}.`;
      } catch (e) {
        note.textContent = e.message;
        if (host) tested.set(host, {state: 'Offline'});
      } finally {
        btn.disabled = false;
        if (address(p) !== host) note.textContent = '';
        update();
      }
    }
    function render(focus) {
      labels = [];
      root.replaceChildren();
      const devices = pages.filter(device);
      addDevice.disabled = devices.length >= max;
      addGroup.disabled = !devices.length || pages.length - devices.length - 1 >= max;
      pages.forEach((p, i) => {
        const card = node('article'), head = node('div', null, 'head');
        const info = node('div'), title = node('strong'), sub = node('small');
        const moves = node('div', null, 'move');
        for (const delta of [-1, 1]) {
          const move = button(delta < 0 ? '↑' : '↓', () => {
            pages.splice(i, 1);
            pages.splice(i + delta, 0, p);
            render(p);
          });
          move.disabled = !pages[i + delta];
          move.setAttribute('aria-label', delta < 0 ? 'Move page up' : 'Move page down');
          moves.append(move);
        }
        info.append(title, sub);
        head.append(info, moves);
        card.append(head);
        card.append(check('Show page on dial',!p.hidden,v=>p.hidden=!v));
        const checks = node('div', null, 'checks'), actions = node('div', null, 'row');
        if (!p.id) {
          title.textContent = 'All Lights';
          labels.push(() => {
            const count = devices.filter(d => d.enabled && d.all).length;
            sub.textContent = `${count} included · Automatic group`;
          });
          card.append(node('small', 'New controllers join automatically. Clear “In All Lights” on a controller to exclude it.', 'note'));
        } else if (device(p)) {
          const note = node('small', '', 'note');
          labels.push(() => {
            title.textContent = name(p);
            const state = duplicate(p) ? 'Duplicate' : !p.enabled ? 'Disabled' : report(p)?.state || 'Untested';
            sub.dataset.state = state;
            const r=report(p);
            const caps=['RGB','White','CCT'].filter((_,i)=>r?.lc&(1<<i));
            sub.textContent = [`Controller`,state,r?.version,...caps].filter(Boolean).join(' · ');
          });
          const host = input(p, 'host', 'IPv4 address or hostname', 'e.g. lamp.local');
          host.addEventListener('input', () => note.textContent = '');
          card.append(host, input(p, 'name', 'Custom name', 'Use WLED name'));
          checks.append(check('Enabled', p.enabled, yes => p.enabled = yes),
                        check('In All Lights', p.all, yes => p.all = yes));
          const btn = button('Test', () => test(p, btn, note));
          actions.append(btn);
          card.append(checks, note);
        } else {
          labels.push(() => {
            title.textContent = p.name.trim() || 'New group';
            sub.textContent = `Group · ${devices.filter(d => d.enabled && (p.members & bit(d))).length} enabled`;
          });
          card.append(input(p, 'name', 'Group name', 'e.g. Reading lights'));
          card.append(node('small','Optional segment IDs apply to advanced controls. Leave blank for main. Basic power and brightness control the device.'));
          for (const d of devices) {
            const caption = node('span');
            labels.push(() => caption.textContent = name(d) + (d.enabled ? '' : ' (disabled)'));
            checks.append(check(caption, !!(p.members & bit(d)), yes => {
              p.members = yes ? p.members | bit(d) : p.members & ~bit(d);
              if(!yes&&p.segments)delete p.segments[d.id];
              render();
            }));
            if(p.members&bit(d)){
              const seg=node('input'),label=node('label','Segment ID');
              seg.type='number';seg.min=0;seg.max=255;seg.value=p.segments?.[d.id]??'';
              seg.oninput=()=>{p.segments??={};if(seg.value==='')delete p.segments[d.id];else p.segments[d.id]=+seg.value};
              label.append(seg);checks.append(label);
            }
          }
          card.append(checks);
        }
        if (p.id) {
          actions.append(button('Remove', () => {
            const next = remove(pages, p);
            const empty = pages.filter(q => q !== p && !next.some(item => item.id === q.id));
            const extra = empty.length ? ` This also removes groups left empty: ${empty.map(q => q.name).join(', ')}.` : '';
            if (!confirm(`Remove ${title.textContent} from this dial?${extra}`)) return;
            pages = next;
            render();
          }, 'remove'));
          card.append(actions);
        }
        root.append(card);
        if (focus === p) card.scrollIntoView({block: 'nearest'});
      });
      update();
    }
    function add(group,host='') {
      let id = group ? max + 1 : 1;
      while (pages.some(p => p.id === id)) ++id;
      const p = group ? {id, name: '', members: 0} : {id, name: '', host, enabled: true, all: true};
      pages.push(p);
      render(p);
      root.lastElementChild.querySelector('input').focus();
    }
    addDevice.onclick = () => add(false);
    async function scan(){
      const trigger=el('discover');
      if(trigger.disabled)return;
      trigger.disabled=true;
      const out=el('found');
      out.textContent='Looking for advertised WLED services…';
      try {
        const response=await fetch('/discover',{method:'POST',headers:{'X-Dial':'settings'}});
        if(!response.ok)throw Error();
        const hosts=discoveries(await response.json());
        out.textContent=hosts.size?'Select a controller, then Test before saving.':'No WLED services found. Add an address manually.';
        for(const [ip,name] of hosts){
          const b=button('',()=>add(false,ip));
          b.dataset.ip=ip;
          b.dataset.label=name?`${name} · ${ip}`:ip;
          out.append(b);
        }
        update();
      }catch{out.textContent='Scan unavailable. Connect the dial to Wi-Fi or add an address manually.'}
      finally{trigger.disabled=false}
    }
    el('discover').onclick=scan;
    addGroup.onclick = () => add(true);
    return {
      scan,
      load(next) { pages = next; tested.clear(); render(); },
      read() {
        const result = validate(pages);
        if (pages.some(p => device(p) && p.enabled && duplicate(p)))
          throw Error('Two addresses refer to the same controller. Remove the duplicate.');
        return result;
      },
      async refresh() {
        if (loading) return;
        loading = true;
        try {
          const r = await fetch('/controllers', {cache: 'no-store'});
          if (!r.ok) return;
          for (const item of await r.json()) {
            reports.set(item.host, item);
            if (item.state === 'Online' || item.state === 'Offline') tested.delete(item.host);
          }
          update();
          return [...reports.values()];
        } catch { /* Editing works during a network interruption. */ }
        finally { loading = false; }
      }
    };
  }
  return {normalize, discoveries, fromBackup, stepPercent, wakeGroup, wakeTarget, validate, remove, editor};
})();

if (typeof module !== 'undefined') module.exports = Controllers;
