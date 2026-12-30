const test = require('node:test');
const assert = require('node:assert/strict');
const api = require('../src/preset_import.js');

const catalog = { effects: ['Solid', 'Flow', 'Blink'], palettes: ['Default', 'Ocean'] };
test('capture reads active lighting only and removes layout and inactive segments',async t=>{
  const original=global.fetch;
  t.after(()=>{global.fetch=original});
  global.fetch=async(url,options)=>{
    assert.equal(options?.method??'GET','GET');
    return Response.json({...catalog,state:sample(),info:{live:false}});
  };
  const result=await api.capture('example.invalid','Night');
  assert.equal(result.seg.length,1);
  assert.equal(result.seg[0].fx,'Flow');
  assert.equal(result.seg[0].id,undefined);
});
function sample() {
  return {
    n: 'Aurora', on: true, bri: 191, mainseg: 4, transition: 18, bs: 0,
    seg: [{ id: 4, start: 0, stop: 512, startY: 0, stopY: 4, grp: 2, of: 3, spc: 1, rev: true,
      mi: false, sel: true, m12: 3, set: 2, frz: false, lc: 7, n: 'Source',
      col: [[8, 16, 32, 64], 'FF200001', {r: 255, g: 0, b: 5, w: 9}],
      on: true, bri: 212, fx: 1, pal: 1, sx: 4, ix: 211, c1: 128, c2: 255, c3: 16,
      o1: false, o2: true, o3: false, si: 3, bm: 0, cct: 3800 },
    ...Array.from({length: 31}, () => ({stop: 0}))]
  };
}
function live() {
  const seg = [2, 9].map(id => ({
    id, start: id * 10, stop: id * 10 + 9, lc: 7, frz: false,
    c1: 1, c2: 2, c3: 3, o1: false, o2: false, o3: false, si: 0, bm: 0
  }));
  return { state: { on: false, bri: 2, seg }, info: { leds: { count: 200 } },
    effects: ['Solid', 'Blink', 'Flow'], palettes: ['Default', 'Ice', 'Ocean'] };
}

test('portable snapshot retains lighting, remaps effect and palette, targets current IDs only', () => {
  const raw = sample(), rows = api.list({0: {}, 19: raw, 255: raw}, catalog);
  assert.equal(rows.length, 1);
  raw.seg[0].col[0][0] = 99;
  raw.seg[0].ix = 0;
  raw.n = 'Changed';
  const stored = JSON.parse(JSON.stringify(rows[0].copy));
  assert.equal(stored.name, 'Aurora');
  assert.equal(stored.seg.length, 1);
  assert.equal(stored.seg[0].fx, 'Flow');
  assert.equal(stored.seg[0].pal, 'Ocean');
  assert(!JSON.stringify(stored).includes('Source'));
  const state = live(), before = JSON.stringify(state);
  const body = api.patch(stored, state);
  assert.equal(JSON.stringify(state), before);
  assert.deepEqual(body, { on: true, bri: 191, tt: 18, udpn: {nn: true},
    seg: [2, 9].map(id => ({id, on: true, bri: 212, fx: 2, pal: 2, sx: 4, ix: 211, cct: 3800,
      c1: 128, c2: 255, c3: 16, o1: false, o2: true, o3: false, si: 3, bm: 0,
      col: [[8, 16, 32, 64], [255, 32, 0, 1], [255, 0, 5, 9]]})) });
});

test('unreliable commands are flagged individually, never activated or partially imported', () => {
  const bad = [{playlist: {ps:[1,2]}}, {ps: 3}, {pdel: 1}, {psave: 4}, {win: 'T=2'}, {ledmap: 1},
    {wifi: {}}, {bri: '~'}, {seg: [{frz: true}]}, {seg: [{i:[1, 'FF0000']}]},
    {seg: [{fx: 200}]}, {seg: [{pal: 255}]}, {seg: [{col:['r']}]}, {seg: [{stop:0}]},
    {seg: [{col:[[128,0,0]]}, {c3:32}]}, {seg: [{on: 't'}]}];
  const data = Object.fromEntries(bad.map((p, i) => [i + 1, {...sample(), ...p}]));
  const rows = api.list({...data, 250: {bri: 10}}, catalog);
  assert(rows.slice(0, -1).every(row => row.issue && !row.copy));
  assert.deepEqual(rows.at(-1).copy, {name: 'Preset 250', bri: 10});
  assert(api.list({1: sample()}, {...catalog, effects:['Solid','RSVD']})[0].issue);
  assert(api.list({1: sample()}, {...catalog, effects:['Solid','Flow','Flow']})[0].issue);
});

test('layered looks require compatible segments; white or missing effects cause no partial apply', () => {
  const copy = api.list({1: sample()}, catalog)[0].copy;
  const state = live();
  state.state.seg[1].lc = 1;
  assert.throws(() => api.patch(copy, state), /White/);
  const warm = api.list({1: {seg: {col:[[255,255,255]], cct:2700}}}, catalog)[0].copy;
  assert.throws(() => api.patch(warm, state), /temperature/);
  assert.throws(() => api.patch(copy, {...live(), effects: ['Solid']}), /Effect/);
  const raw = {n: 'Two layers', tt: 0, seg: [{id: 15, col:[[0,0,0]], cct:127}, {id: 14, col:[[255,0,0]]}]};
  const layers = api.list({1: raw}, catalog)[0].copy;
  state.state.seg[0].lc = 1;
  const body = api.patch(layers, state);
  assert.equal(body.tt, 0);
  assert.deepEqual(body.seg, [{id:2, col:[[0,0,0]]}, {id:9, col:[[255,0,0]]}]);
  state.state.seg.pop();
  assert.throws(() => api.patch(layers, state), /Needs 2/);
});

test('duplicate names never replace a local copy and duplicate hosts appear once', () => {
  const originals = [{name: 'AURORA', on: false}, {name:'Aurora (2)', bri: 42}];
  const selected = [{name: 'Aurora', on:true}, {name: 'Aurora', on:false}];
  assert.deepEqual(api.uniqueCopies(selected, originals).map(p => p.name), ['Aurora (3)', 'Aurora (4)']);
  assert.equal(originals[0].on, false);
  assert.equal(api.devices({host:'192.0.2.1',links:[{host:'192.0.2.1'},{host:'192.0.2.2'}]}).length, 2);
});

test('read-only source and explicit, independent destination application', async t => {
  const calls = [];
  t.mock.method(global, 'fetch', async (url, options) => {
    calls.push([url, options.method || 'GET']);
    assert.equal(options.redirect, 'error');
    if (url.endsWith('/presets.json')) return Response.json({3: sample(), 42: {n:'Night', on:false}});
    if (url.endsWith('/json/state')) {
      const body = JSON.parse(options.body);
      assert.equal(body.seg[0].fx, 2);
      assert(!('ps' in body || 'psave' in body));
      return Response.json({success:true});
    }
    return Response.json(url.includes('192.0.2.1/') ? catalog : live());
  });
  const rows = await api.readDevice('192.0.2.1');
  const saved = api.uniqueCopies(rows.map(r => r.copy), []);
  assert.equal(saved.length, 2);
  assert.deepEqual(calls, [['http://192.0.2.1/presets.json', 'GET'], ['http://192.0.2.1/json', 'GET']]);
  await api.apply(saved[0], {host:'192.0.2.2'});
  assert.deepEqual(calls.slice(2), [['http://192.0.2.2/json', 'GET'], ['http://192.0.2.2/json/state', 'POST']]);
});
