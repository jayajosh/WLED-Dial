// The settings browser reads WLED over the LAN. Only translated lighting
// values go to the dial. No source, preset number or segment ID is persisted.
'use strict';
const AllLights = (() => {
  const own = (obj, key) => Object.prototype.hasOwnProperty.call(obj, key);
  const object = value => value !== null && typeof value === 'object' && !Array.isArray(value);
  const check = (ok, message) => { if (!ok) throw new Error(message); };
  const range = (value, max = 255) => Number.isInteger(value) && value >= 0 && value <= max;
  const byteLength = text => new TextEncoder().encode(text).length;
  const label = text => typeof text === 'string' && text.trim() && byteLength(text) <= 96 &&
    !/[\x00-\x1f\x7f]/.test(text);
  const rootKeys = new Set(['n', 'ql', 'on', 'bri', 'transition', 'tt', 'bs', 'mainseg', 'seg']);
  const controls = {
    on: 'Power', bri: 'Brightness', sx: 'Speed', ix: 'Intensity', cct: 'Colour temperature',
    c1: 'Custom 1', c2: 'Custom 2', c3: 'Custom 3', o1: 'Option 1', o2: 'Option 2',
    o3: 'Option 3', si: 'Sound simulation', bm: 'Blend mode'
  };
  const flags = ['on', 'o1', 'o2', 'o3'];
  const limits = { c3: 31, si: 3, transition: 655, cct: 10091 };
  const partKeys = new Set([...Object.keys(controls), 'col', 'fx', 'pal']);
  // These are commonly present in a WLED save, even when the layout is
  // irrelevant. They must never be forwarded to another controller.
  const layout = new Set(['id', 'n', 'start', 'stop', 'len', 'startY', 'stopY', 'grp', 'spc',
    'of', 'set', 'lc', 'sel', 'rev', 'mi', 'rY', 'mY', 'tp', 'm12']);

  function value(key, raw) {
    const valid = flags.includes(key) ? typeof raw === 'boolean' :
      range(raw, limits[key] ?? 255) && !(key === 'cct' && raw > 255 && raw < 1900);
    check(valid, `Unsupported or relative value for ${key}.`);
    return raw;
  }

  function colour(raw) {
    if (typeof raw === 'string' && /^(?:[0-9a-f]{6}|[0-9a-f]{8})$/i.test(raw)) {
      raw = raw.match(/../g).map(s => parseInt(s, 16)); // WLED colorFromHexString: RRGGBB[WW]
    }
    if (object(raw) && Object.keys(raw).every(k => ['r', 'g', 'b', 'w'].includes(k))) {
      raw = (own(raw, 'w') ? ['r', 'g', 'b', 'w'] : ['r', 'g', 'b']).map(k => raw[k]);
    }
    check(Array.isArray(raw) && [3, 4].includes(raw.length) && raw.every(c => range(c)),
      'Needs fixed RGB or RGBW colours.');
    return raw.slice();
  }

  function catalogName(list, id, kind) {
    const name = Array.isArray(list) && range(id) && list[id];
    check(label(name) && !/^(?:RSVD|reserved|custom \d+)/i.test(name) &&
      list.indexOf(name) === list.lastIndexOf(name), `Missing, custom or ambiguous ${kind}.`);
    return name;
  }

  function part(raw, catalog) {
    check(object(raw), 'Invalid segment.');
    if (raw.stop === 0 && Object.keys(raw).every(k => layout.has(k))) return null;
    check(raw.stop !== 0 && !raw.frz && !own(raw, 'i'), 'Frozen, deleted or individual pixel data.');
    for (const k of Object.keys(raw)) {
      check(layout.has(k) || partKeys.has(k) || (k === 'frz' && raw.frz === false),
        `Unsupported segment command: ${k}.`);
    }
    const out = {};
    for (const key of Object.keys(controls)) if (own(raw, key)) out[key] = value(key, raw[key]);
    if (own(raw, 'col')) {
      check(Array.isArray(raw.col) && raw.col.length > 0 && raw.col.length <= 3, 'Invalid colour list.');
      out.col = raw.col.map(colour);
    }
    if (own(raw, 'fx')) out.fx = catalogName(catalog.effects, raw.fx, 'effect');
    if (own(raw, 'pal')) out.pal = catalogName(catalog.palettes, raw.pal, 'palette');
    check(Object.keys(out).length, 'Segment contains only layout data.');
    return out;
  }

  function translate(raw, name, catalog) {
    check(object(raw) && label(name), 'Missing or invalid preset name.');
    check(!['playlist', 'pl', 'ps', 'pd', 'win'].some(k => own(raw, k)),
      'Playlists, preset references and macros cannot be copied.');
    for (const key of Object.keys(raw)) check(rootKeys.has(key), `Unsupported command: ${key}.`);
    const copy = { name };
    for (const k of ['on', 'bri']) if (own(raw, k)) copy[k] = value(k, raw[k]);
    if (own(raw, 'transition') || own(raw, 'tt'))
      copy.transition = value('transition', own(raw, 'tt') ? raw.tt : raw.transition);
    if (own(raw, 'seg')) {
      const segments = (Array.isArray(raw.seg) ? raw.seg : [raw.seg]).map(s => part(s, catalog)).filter(Boolean);
      check(segments.length > 0 && segments.length <= 32, 'No usable segments or too many segments.');
      // A uniform look is portable to any number of segments. For a layered
      // look preserve each layer by order, never by source IDs or boundaries.
      const first = JSON.stringify(segments[0]);
      copy.seg = segments.every(s => JSON.stringify(s) === first) ? [segments[0]] : segments;
    }
    check(copy.seg || own(copy, 'bri') || own(copy, 'on'), 'No lighting values to import.');
    return copy;
  }

  function list(data, catalog) {
    check(object(data), 'Invalid presets.json.');
    const rows = [];
    for (let id = 1; id <= 250; ++id) {
      if (!own(data, id)) continue;
      const raw = data[id];
      const name = typeof raw?.n === 'string' && raw.n.trim() || `Preset ${id}`;
      try { rows.push({ name, copy: translate(raw, name, catalog) }); }
      catch (e) { rows.push({ name, issue: e.message }); }
    }
    return rows;
  }

  function uniqueCopies(selected, existing) {
    const used = new Set(existing.map(p => p.name.toLowerCase()));
    return selected.map(p => {
      let name = p.name;
      for (let i = 2; used.has(name.toLowerCase()); ++i) {
        const suffix = ` (${i})`, chars = [...p.name];
        while (byteLength(chars.join('') + suffix) > 96) chars.pop();
        name = chars.join('') + suffix;
      }
      used.add(name.toLowerCase());
      return { ...p, name };
    });
  }

  function resolve(list, name, kind) {
    const index = Array.isArray(list) ? list.indexOf(name) : -1;
    check(index >= 0 && catalogName(list, index, kind) === name, `${kind} unavailable: ${name}.`);
    return index;
  }

  // Rebuild a new request from an allowlist even for a locally edited preset.
  // Never spread a source object into a WLED request.
  function patch(copy, live) {
    const { state, info, effects, palettes } = live;
    check(info?.leds && typeof state?.on === 'boolean' && range(state.bri), 'No WLED state.');
    check(!info.live, 'Realtime input active.');
    const body = { udpn: { nn: true } };
    for (const k of ['on', 'bri']) if (own(copy, k)) body[k] = value(k, copy[k]);
    if (own(copy, 'transition')) body.tt = value('transition', copy.transition); // one change only
    if (!copy.seg) {
      check(own(body, 'bri') || own(body, 'on'), 'No lighting values.');
      return body;
    }
    const targets = Array.isArray(state.seg) ? state.seg.filter(s => s && s.stop !== 0) : [];
    const ids = new Set(targets.map(s => s.id));
    check(targets.length && targets.every(s => range(s.id)) && ids.size === targets.length,
      'Missing or ambiguous destination segments.');
    check(copy.seg.length === 1 || targets.length === copy.seg.length,
      `Needs ${copy.seg.length} active segments.`);
    body.seg = targets.map((target, i) => {
      const src = copy.seg[copy.seg.length === 1 ? 0 : i];
      const out = { id: target.id };
      const lc = target.lc ?? info.leds.seglc?.[i] ?? info.leds.lc;
      const rgb = lc == null ? true : !!(lc & 1);
      const white = lc == null ? !!info.leds.wv : !!(lc & 2);
      const cct = lc == null ? !!info.leds.cct : !!(lc & 4);
      check(!target.frz, 'A destination segment is frozen.');
      if (src.col) {
        out.col = src.col.map(c => {
          const channels = colour(c);
          check(rgb || !channels.slice(0, 3).some(Boolean), 'RGB not supported.');
          check(white || !channels[3], 'White channel not supported.');
          return white ? channels : channels.slice(0, 3);
        });
      }
      if (own(src, 'fx')) {
        out.fx = resolve(effects, src.fx, 'Effect');
        check(!/^2D\b/i.test(src.fx) || target.stopY - target.startY > 1, 'Needs a 2D segment.');
      }
      if (own(src, 'pal')) {
        out.pal = resolve(palettes, src.pal, 'Palette');
        check(rgb || out.pal === 0, 'Colour palettes not supported.');
      }
      for (const k of Object.keys(controls)) {
        if (!own(src, k)) continue;
        // WLED saves a default cct value even on RGB-only hardware.
        if (k === 'cct' && !cct) {
          check(src.col && (src.cct === 127 || src.cct === 128), 'Colour temperature not supported.');
          continue;
        }
        if (!['on', 'bri', 'sx', 'ix', 'cct'].includes(k) && !own(target, k)) {
          check(!src[k], `Destination lacks ${k}.`);
          continue;
        }
        out[k] = value(k, src[k]);
      }
      check(Object.keys(out).length > 1, 'No compatible segment values.');
      return out;
    });
    return body;
  }

  async function json(url, options = {}) {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), 15000);
    try {
      const res = await fetch(url, { cache: 'no-store', redirect: 'error', credentials: 'omit',
        signal: controller.signal, ...options });
      if (!res.ok) throw Error(url === '/library' ? await res.text() : `HTTP ${res.status}`);
      return await res.json();
    } finally { clearTimeout(timer); }
  }

  function devices(settings, onlyAll = false, reports = []) {
    const hosts = new Set();
    const result = [];
    for (const d of settings.pages ?? [settings, ...(settings.links || [])]) {
      if (!d.host || d.enabled === false || (onlyAll && d.all === false)) continue;
      const report = reports.find(r => r.host === d.host);
      const host = onlyAll && report?.ip || d.host;
      if (hosts.has(host) || (onlyAll && report?.state === 'Duplicate')) continue;
      hosts.add(host);
      result.push({ host, name: d.name || report?.name || d.host });
    }
    return result;
  }

  async function metadata(base) {
    // Older builds may omit the catalogues from the combined JSON response.
    const live = await json(base);
    for (const key of ['effects', 'palettes']) {
      if (!Array.isArray(live[key])) live[key] = await json(`${base}/${key}`).catch(() => []);
    }
    return live;
  }

  // Browsing/importing has no path to a WLED POST. Snapshot the translated
  // values at list time so a later source change cannot alter the selection.
  async function readDevice(host) {
    const base = `http://${host}/`;
    const data = await json(base + 'presets.json');
    const catalog = await metadata(base + 'json').catch(() => ({}));
    return list(data, catalog);
  }

  async function apply(copy, device, sent) {
    const base = `http://${device.host}/json`;
    const live = await metadata(base);
    const body = patch(copy, live);
    const mac = live.info?.mac?.replace(/[:-]/g, '').toLowerCase();
    if (sent && /^[a-f0-9]{12}$/.test(mac)) {
      check(!sent.has(mac), 'Skipped duplicate controller.');
      sent.add(mac);
    }
    const response = await json(base + '/state', {
      method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body)
    });
    check(response.success === true, 'No acknowledgement.');
  }

  async function capture(host,name) {
    const live=await metadata(`http://${host}/json`);
    check(!live.info?.live && Array.isArray(live.state?.seg),'No editable state.');
    const seg=live.state.seg.filter(s=>s.stop!==0).map(s=>{
      check(!s.frz,'Frozen segment.');
      return part(Object.fromEntries(Object.entries(s).filter(([k])=>partKeys.has(k) &&
        (k!=='cct'||(s.lc&4)))),live);
    });
    return {name,on:value('on',live.state.on),bri:value('bri',live.state.bri),seg};
  }
  return { devices, list, uniqueCopies, patch, readDevice, apply, json, controls, limits, label, capture };
})();

if (typeof module !== 'undefined') module.exports = AllLights;

// This section is outside the dial settings form: saving a copy neither
// restarts the dial nor submits unsaved network/controller edits.
async function openLibrary(settings, reports = []) {
  const el = id => document.getElementById(id);
  const root = el('allLights');
  if (root.dataset.opened) return;
  root.dataset.opened = '1';
  const api = AllLights, devices = api.devices(settings, false, reports);
  const source = el('source'), result = el('libraryResult'), toggle = el('importDevice');
  const picker = el('picker'), choices = el('available'), readResult = el('readResult');
  const submit = el('importSelected'), collection = el('collection');
  let library, rows = [], working = false;

  function node(tag, text, cls) {
    const element = document.createElement(tag);
    if (text != null) element.textContent = text;
    if (cls) element.className = cls;
    return element;
  }
  function button(text, handler, cls) {
    const b = node('button', text, cls);
    b.type = 'button';
    b.onclick = handler;
    return b;
  }
  function describe(p) {
    const s = p.seg?.[0];
    const summary = [];
    if (p.on === false) summary.push('Off');
    if (p.bri != null) summary.push(Math.round(p.bri * 100 / 255) + '%');
    if (s?.fx) summary.push(s.fx);
    if (s?.pal) summary.push(s.pal);
    if (p.seg?.length > 1) summary.push(`Needs ${p.seg.length} segments`);
    if (p.transition != null) summary.push(`${p.transition / 10} s`);
    return summary.join(' · ') || 'Lighting preset';
  }
  async function run(task) {
    if (working) return;
    working = true;
    root.inert = true;
    result.textContent = '';
    try { await task(); }
    catch (e) { result.textContent = e.message || 'Could not complete the request.'; }
    finally {
      working = false;
      root.inert = false;
      if (result.textContent) result.scrollIntoView({ block: 'nearest' });
    }
  }
  async function change(action) {
    result.textContent = 'Saving on the dial…';
    library = await api.json('/library', { method: 'POST',
      headers: { 'X-Dial': 'settings', 'Content-Type': 'application/json' },
      body: JSON.stringify({ revision: library.revision, ...action }) });
    render();
    result.textContent='Saved on the dial.';
  }

  function clearChoices() {
    rows = [];
    choices.replaceChildren();
    readResult.textContent = '';
    el('batch').hidden = true;
  }
  function showPicker(show) {
    picker.hidden = !show;
    toggle.setAttribute('aria-expanded', String(show));
    toggle.textContent = show ? 'Cancel import' : 'Import from Device';
    if (!show) clearChoices();
  }
  toggle.onclick = () => showPicker(picker.hidden);
  source.onchange = clearChoices;
  const selected = () => [...choices.querySelectorAll('input:checked')].map(b => rows[b.value].copy);
  choices.onchange = () => {
    const count = selected().length;
    submit.disabled = count === 0;
    submit.textContent = count ? `Import selected (${count})` : 'Import selected';
  };
  el('readPresets').onclick = () => run(async () => {
    clearChoices();
    readResult.textContent = 'Reading saved presets…';
    try { rows = await api.readDevice(devices[source.selectedIndex].host); }
    catch {
      readResult.textContent = 'Cannot read presets. Check that this browser can reach the controller on your Wi-Fi.';
      return;
    }
    let ready = 0;
    rows.forEach((row, i) => {
      const pick = node('label', null, 'pick'), input = node('input');
      input.type = 'checkbox';
      input.disabled = !!row.issue;
      input.value = i;
      const title = node('span', row.name);
      title.append(node('small', row.issue || describe(row.copy), row.issue ? 'issue' : ''));
      pick.append(input, title);
      choices.append(pick);
      if (row.copy) ++ready;
    });
    readResult.textContent = rows.length ? `${ready} of ${rows.length} can be imported.` : 'No saved presets found.';
    el('batch').hidden = !ready;
    choices.onchange();
  });
  submit.onclick = () => run(async () => {
    const batch = api.uniqueCopies(selected(), library.items);
    if (!batch.length) return;
    await change({ import: batch });
    showPicker(false);
    result.textContent = `Imported ${batch.length} onto this dial.`;
  });

  function editForm(item, index) {
    const draft = JSON.parse(JSON.stringify(item));
    const form = node('form', null, 'edit');
    function field(parent, title, obj, key, type) {
      const wrap = node('label', title), input = node('input');
      input.type = type || ({ number: 'number', string: 'text', boolean: 'checkbox' })[typeof obj[key]];
      if (input.type === 'checkbox') input.checked = obj[key];
      else {
        input.required = true;
        input.value = obj[key];
        if (input.type === 'number') {
          input.min = 0;
          input.max = api.limits[key] ?? 255;
        } else input.maxLength = 96;
      }
      input.oninput = () => {
        obj[key] = input.type === 'checkbox' ? input.checked :
          input.type === 'number' ? input.valueAsNumber : input.value.trim();
      };
      wrap.append(input);
      parent.append(wrap);
    }
    field(form, 'Local name', draft, 'name');
    draft.enabled ??= true;
    field(form,'Enabled',draft,'enabled');
    const target=node('select');
    target.add(new Option('All Lights',''));
    for(const p of settings.pages||[]) if(p.id)
      target.add(new Option(p.name||p.host,String(p.members??(1<<(p.id-1)))));
    if(draft.targets && ![...target.options].some(o=>+o.value===draft.targets))
      target.add(new Option('Previous selection',String(draft.targets)));
    target.value=draft.targets??'';
    const destination=node('label','Destination (saved members)');
    destination.append(target);form.append(destination);
    for(const p of settings.pages||[]) if(p.host){
      const label=node('label',`${p.name||p.host} brightness override (optional)`),input=node('input');
      input.type='number';input.min=0;input.max=255;input.value=draft.levels?.[p.id]??'';
      input.oninput=()=>{draft.levels??={};if(input.value==='')delete draft.levels[p.id];else draft.levels[p.id]=+input.value};
      label.append(input);form.append(label);
    }
    const omit=[];
    for(const k of ['on','bri','transition','seg']) if(k in draft){
      const include=node('label',`Include ${({on:'power',bri:'brightness',transition:'transition',seg:'segment settings'})[k]}`);
      const box=node('input');box.type='checkbox';box.checked=true;
      include.append(box);form.append(include);omit.push([k,box]);
    }
    for (const [k, title] of [['on', 'Power'], ['bri', 'Brightness / 255'], ['transition', 'Transition (0.1 s)']])
      if (k in draft) field(form, title, draft, k);
    (draft.seg || []).forEach((s, i) => {
      const part = node('details');
      part.open = draft.seg.length === 1;
      part.append(node('summary', draft.seg.length === 1 ? 'All segments' : `Segment ${i + 1}`));
      (s.col || []).forEach((c, j) => {
        const title = ['Primary', 'Secondary', 'Tertiary'][j];
        const wrap = node('label', title), input = node('input');
        input.type = 'color';
        input.value = '#' + c.slice(0, 3).map(v => v.toString(16).padStart(2, '0')).join('');
        input.oninput = () => c.splice(0, 3, ...input.value.slice(1).match(/../g).map(v => parseInt(v, 16)));
        wrap.append(input);
        part.append(wrap);
        if (c.length === 4) field(part, `${title} white`, c, 3);
      });
      if ('fx' in s) field(part, 'Effect name', s, 'fx');
      if ('pal' in s) field(part, 'Palette name', s, 'pal');
      for (const [key, title] of Object.entries(api.controls)) if (key in s) field(part, title, s, key);
      if ('cct' in s) part.append(node('small', 'Colour temperature: 0–255 or 1900–10091 K.'));
      form.append(part);
    });
    const save = node('button', 'Save local changes', 'primary');
    save.type = 'submit';
    const finish = () => {
      form.remove();
      toggle.disabled = !devices.length;
      collection.querySelectorAll('.actions').forEach(a => a.hidden = false);
    };
    showPicker(false);
    toggle.disabled = true;
    collection.querySelectorAll('.actions').forEach(a => a.hidden = true);
    form.append(save, button('Cancel', finish));
    form.onsubmit = e => {
      e.preventDefault();
      if (!api.label(draft.name)) { result.textContent = 'Enter a name up to 96 bytes.'; return; }
      if (!confirm(`Replace the local copy of “${item.name}” with these edits?`)) return;
      run(async () => {
        const edit={...draft};
        if(target.value)edit.targets=+target.value;else delete edit.targets;
        for(const [k,box] of omit)if(!box.checked)delete edit[k];
        await change({ index, edit, confirmed: true });
        result.textContent = 'Local preset updated.';
      });
    };
    return form;
  }

  async function applyToAll(item) {
    const saved=await api.json('/settings');
    const reports=await api.json('/controllers');
    const current = api.devices(saved,!item.targets,reports).map(d=>{
      const page=saved.pages.find(p=>p.host===d.host||reports.some(r=>r.host===p.host&&r.ip===d.host));
      return {...d,id:page?.id};
    }).filter(d=>!item.targets||(d.id&&(item.targets&(1<<(d.id-1)))));
    if (!current.length) { result.textContent = 'No enabled controllers match this selection.'; return; }
    if (!confirm(`Apply “${item.name}”? This changes live lighting on: ${current.map(d=>d.name).join(', ')}.`)) return;
    const latest = await api.json('/library');
    if (latest.revision !== library.revision) {
      result.textContent = 'Library changed. Reload before applying.';
      return;
    }
    result.textContent = 'Checking compatibility and applying…';
    const sent = new Set();
    const attempts = await Promise.allSettled(current.map(d => api.apply(
      item.levels?.[d.id]==null?item:{...item,bri:item.levels[d.id]}, d, sent)));
    const errors = [];
    attempts.forEach((outcome, i) => {
      if (outcome.status === 'rejected') errors.push(`${current[i].name}: ${outcome.reason.message}`);
    });
    result.textContent = [`Applied to ${current.length - errors.length}/${current.length} controllers.`, ...errors].join('\n');
  }

  function render() {
    toggle.disabled = !devices.length;
    collection.replaceChildren();
    const create=scene=>change({import:api.uniqueCopies([scene],library.items)});
    const restore=node('input');restore.type='file';restore.accept='.json';restore.setAttribute('aria-label','Restore scenes');
    restore.onchange=()=>run(async()=>{
      const file=restore.files[0];
      if(!file||file.size>98304)throw Error('Choose a library up to 96 KiB.');
      const data=JSON.parse(await file.text());
      if(data.version!==1||!Array.isArray(data.items))throw Error('Invalid library.');
      if(confirm('Replace local scenes? Check controller assignments before applying.'))
        await change({replace:data.items,confirmed:true});
    });
    collection.append(button('New scene',()=>run(()=>create({name:'New scene',on:true,bri:128,seg:[{fx:'Solid',col:[[255,160,80]]}]}))),
      button('Back up scenes',()=>{const a=node('a');a.href='/library';a.download='dial-scenes.json';a.click()}),
      node('label','Restore scenes from JSON'),restore);
    if(devices.length)collection.append(button('Capture selected device',()=>run(async()=>{
      if(picker.hidden){showPicker(true);result.textContent='Choose a source above, then press Capture again.';return}
      await create(await api.capture(devices[source.selectedIndex].host,'Captured scene'));
    })));
    el('libraryCount').textContent = `(${library.items.length})`;
    if (!library.items.length) collection.append(node('article', 'No local presets yet.'));
    library.items.forEach((item, index) => {
      const card = node('article', null, 'look'), header = node('div', null, 'caption');
      const dots = node('div', null, 'palette');
      for (const c of item.seg?.[0]?.col || []) {
        const dot = node('i');
        dot.style.background = `rgb(${c.slice(0, 3).join(',')})`;
        dots.append(dot);
      }
      header.append(node('strong', item.name), dots);
      const actions = node('div', null, 'actions');
      if(index)actions.append(button('Move up',()=>run(()=>{
        const replace=library.items.slice();replace.splice(index,1);replace.splice(index-1,0,item);
        return change({replace,confirmed:true});
      })));
      if(item.enabled!==false)actions.append(button(item.targets?'Apply to selection':'Apply to All Lights', () => run(() => applyToAll(item))));
      else header.append(node('small','Disabled'));
      actions.append(button('Duplicate',()=>run(()=>create(item))),
        button('Edit', () => {
          card.append(editForm(item, index));
          card.querySelector('input').focus();
        }),
        button('Remove', () => {
          if (!confirm(`Remove “${item.name}” from this dial?`)) return;
          run(async () => {
            await change({ index, remove: true, confirmed: true });
            result.textContent = 'Local preset removed.';
          });
        }, 'remove'));
      card.append(header, node('small', describe(item)), actions);
      collection.append(card);
    });
  }

  try {
    result.textContent = 'Loading local presets…';
    library = await api.json('/library');
    if (library.version !== 1 || !Array.isArray(library.items)) throw Error('Unsupported preset library.');
    source.replaceChildren(...devices.map(d => new Option(d.name === d.host ? d.name : `${d.name} · ${d.host}`)));
    result.textContent = devices.length ? '' : 'Save a WLED controller to import or apply presets.';
    render();
  } catch (e) {
    result.textContent = e.message;
    delete root.dataset.opened;
  }
}
