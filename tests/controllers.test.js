const {test} = require('node:test');
const assert = require('node:assert/strict');
const config = require('../src/controllers.js');
const presets = require('../src/preset_import.js');

test('discovery merges repeated advertisements and skips invalid addresses',()=>{
  const items=['192.0.2.1',{ip:'192.0.2.1',name:'Shelf'},null,{ip:'999.0.0.1'},'127.0.0.1','192.0.2.2'];
  assert.deepEqual([...config.discoveries(items)],[['192.0.2.1','Shelf'],['192.0.2.2','']]);
});

test('hidden devices and segment targets survive moves and clear on removal',()=>{
  const pages=config.fromBackup(old);
  pages[1].hidden=true;
  pages.push({id:9,name:'Group',members:3,segments:{1:7,2:0}});
  const valid=config.validate(pages);
  assert.equal(valid[1].hidden,true);
  assert.deepEqual(config.remove(valid,valid[1]).at(-1).segments,{2:0});
  pages.at(-1).segments[2]=256;
  assert.throws(()=>config.validate(pages));
});

test('wake targets follow stable IDs and older backups use All Lights brightness', () => {
  const pages = [{id: 8}, {id: 0}, {id: 16}];
  assert.deepEqual(config.wakeTarget({}, pages), {wakePage: 0, wakeMode: 0});
  const choice = {wakePage: 16, wakeMode: 2};
  assert.deepEqual(config.wakeTarget(choice, pages.reverse()), choice);
  assert.throws(() => config.wakeTarget(choice, pages.slice(1)));
  assert.equal(config.wakeTarget({wakeMode: 3}, pages).wakeMode, 3);
  for (const wakeMode of [null, '1', -1, 4, 0.1]) assert.throws(() => config.wakeTarget({wakeMode}, pages));
});

const old = {version: 1, host: '192.0.2.1', name: 'Main',
  links: [{host: '192.0.2.2', name: 'Shelf'}, {host: '192.0.2.3', name: ''}]};

test('v0.6 migration keeps the order and opts all shortcuts into the dial and All Lights', () => {
  const pages = config.fromBackup(old);
  assert.deepEqual(pages.map(p => p.id), [0, 1, 2, 3]);
  assert(pages.slice(1).every(p => p.enabled && p.all));
  assert.deepEqual(config.fromBackup({version: 2, pages}), pages);
  assert.deepEqual(config.fromBackup({version: 3, pages}), pages);
  assert.equal(config.fromBackup({...old, host: ''})[1].name, 'Shelf');
  assert.deepEqual(config.fromBackup({version: 1, host: ''}), [{id: 0}]);
  assert.throws(() => config.fromBackup({version: 4, pages}));
});

test('rotary steps migrate raw WLED units once and validate 1–10% on new backups', () => {
  for (const version of [1, 2]) {
    for (const [brightnessStep, expected] of [[1, 1], [5, 2], [10, 4], [12, 5], [25, 10], [64, 10]]) {
      assert.equal(config.stepPercent({version, brightnessStep}), expected);
      assert.equal(config.stepPercent({version, brightnessStep, relative: true}), expected);
      assert.equal(config.stepPercent({version: 3, brightnessStep: expected}), expected);
    }
    assert.throws(() => config.stepPercent({version, brightnessStep: 65}));
  }
  assert.throws(() => config.stepPercent({version: 2, brightnessStep: 12, relative: 1}));
  for (const brightnessStep of [undefined, null, '5', 0, 1.25, 11, 64])
    assert.throws(() => config.stepPercent({version: 3, brightnessStep}));
  for (let brightnessStep = 1; brightnessStep <= 10; brightnessStep++)
    assert.equal(config.stepPercent({version: 3, brightnessStep}), brightnessStep);
});

test('mixed group brightness wakes off members by default and respects a saved opt-out', () => {
  for (const version of [1, 2, 3]) assert.equal(config.wakeGroup({version}), true);
  for (const wakeGroup of [true, false]) assert.equal(config.wakeGroup({wakeGroup}), wakeGroup);
  for (const wakeGroup of [1, 0, 'false', null]) assert.throws(() => config.wakeGroup({wakeGroup}));
});

test('DNS labels, address normalization and duplicate rejection', () => {
  assert.equal(config.normalize('  My-LED.Local. '), 'my-led.local');
  assert.equal(config.normalize('lamp'), 'lamp');
  for (const bad of ['127.0.0.1', '0.0.0.0', '0x7f000001', '0x7f.0.0.1', '203.0.113.01',
                     'lamp..local', 'host:80', '-host', 'host-.local', 'http://host', 'localhost', ''])
    assert.throws(() => config.normalize(bad));
  const pages = config.fromBackup(old);
  pages[1].host = 'duplicate.local';
  pages[2].host = 'DUPLICATE.local.';
  assert.throws(() => config.validate(pages), /different address/);
});

test('reordering and removal preserve membership without admitting a reused ID', () => {
  const pages = config.fromBackup(old);
  pages.unshift({id: 9, name: 'A', members: 3}, {id: 10, name: 'B', members: 6});
  pages.reverse();
  assert.deepEqual(config.validate(pages), pages);
  const next = config.remove(pages, pages.find(p => p.id === 2));
  assert.deepEqual(next.filter(p => p.members).map(p => p.members), [4, 1]);
  assert.doesNotThrow(() => config.validate(next));
  const last = config.remove(next, next.find(p => p.id === 1));
  assert.deepEqual(config.validate(last).map(p => p.id), [3, 0, 10]);
  assert.throws(() => config.validate([...last, {id: 9, name: 'A', members: 0}]), /at least one/);
  assert.throws(() => config.validate([...next, {id: 11, name: 'C', members: 2}]), /membership/);
});

test('excluded lights can supply presets; disabled lights and groups are never targets', () => {
  const pages = config.fromBackup(old);
  pages[2].enabled = false;
  pages[3].all = false;
  pages.push({id: 9, name: 'Pair', members: 5});
  assert.deepEqual(presets.devices({pages}).map(p => p.host), ['192.0.2.1', '192.0.2.3']);
  assert.deepEqual(presets.devices({pages}, true), [{host: '192.0.2.1', name: 'Main'}]);
  pages[3].all = true;
  pages[3].host = 'main.local';
  assert.equal(presets.devices({pages}, true, [{host: 'main.local', ip: '192.0.2.1'}]).length, 1);
  assert.equal(presets.devices({pages}, true, [{host: 'main.local', state: 'Duplicate'}]).length, 1);
});

test('two browser aliases of the same WLED MAC issue at most one preset write', async t => {
  let posts = 0;
  t.mock.method(global, 'fetch', async (_, options) => {
    if (options.method === 'POST') {
      ++posts;
      return Response.json({success: true});
    }
    return Response.json({info: {mac: '020000000001', leds: {count: 10}}, state: {on: true, bri: 32, seg: []},
      effects: [], palettes: []});
  });
  const seen = new Set();
  const results = await Promise.allSettled(['a.local', 'b.local'].map(host =>
    presets.apply({name: 'Dim', bri: 3}, {host}, seen)));
  assert.equal(posts, 1);
  assert.equal(results.filter(r => r.status === 'fulfilled').length, 1);
});
