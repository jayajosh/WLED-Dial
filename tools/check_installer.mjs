// Check the exact staged bytes using the browser's preflight implementation.
import {readFile} from 'node:fs/promises';
import {createHash} from 'node:crypto';
import {inflateSync} from 'node:zlib';
import assert from 'node:assert/strict';
import {verify, write} from '../site/install/flash.mjs';
const base=new URL('../site/install/dist/',import.meta.url);
const read=name=>readFile(new URL(name,base));
const manifest=JSON.parse(await read('manifest.json'));
const bytes=await verify(manifest,await read('factory.bin'));
assert.deepEqual(bytes.subarray(0x10000),await read('application.bin'));
const notices=await read('notices.txt');
for (const name of ['Arduino-ESP32','LovyanGFX','lvgl','ArduinoJson','Adafruit NeoPixel',
                    'esptool-js','esp-flasher-stub','pako','atob-lite']) assert.ok(notices.includes(name));
if (process.env.GITHUB_ACTIONS==='true') assert.equal(manifest.commit,process.env.GITHUB_SHA);
assert.ok((await read('installation.txt')).includes('Browser installation'));
const {ESPLoader,Transport,getStubJsonByChipName}=await import(new URL('serial.mjs',base));
assert.equal(typeof ESPLoader.prototype.writeFlash,'function');
assert.equal(typeof Transport.prototype.disconnect,'function');
assert.ok((await getStubJsonByChipName('ESP32-S3',2)).decodedText.length);

// Run the bundled writer against an in-memory stub. Check the compressed
// packets, destination and verification order without opening a USB port.
async function simulate(mode, corrupt=false) {
  const loader=new ESPLoader({baudrate:115200, transport:{getInfo:()=>'fixture'},
    terminal:{clean(){},write(){},writeLine(){}}});
  loader.chip=loader.romFromChipId(9);
  loader.IS_STUB=true;
  const calls=[], blocks=[];
  let address, size, written;
  loader.checkCommand=async (_,op,packet)=>{
    const data=Buffer.from(packet??[]);
    switch(op) {
      case loader.ESP_ERASE_FLASH: calls.push('erase'); break;
      case loader.ESP_FLASH_DEFL_BEGIN:
        address=data.readUInt32LE(12);
        size=data.readUInt32LE(0);
        calls.push(address);
        blocks.length=0;
        break;
      case loader.ESP_FLASH_DEFL_DATA:
        assert.equal(data.readUInt32LE(4),blocks.length);
        blocks.push(data.subarray(16));
        break;
      case loader.ESP_FLASH_DEFL_END:
        written=inflateSync(Buffer.concat(blocks));
        assert.equal(written.length,size);
        assert.deepEqual(written,bytes.subarray(address,address+size));
        break;
      case loader.ESP_SPI_FLASH_MD5:
        calls.push('verify');
        assert.equal(data.readUInt32LE(0),address);
        assert.equal(data.readUInt32LE(4),size);
        if (corrupt) written[0]^=1;
        return createHash('md5').update(written).digest();
      default: assert.fail(`Unexpected serial command ${op}`);
    }
    return 0;
  };
  const attempt=write(loader,new Uint8Array(bytes),mode,true,()=>{});
  if (corrupt) await assert.rejects(attempt,/MD5/);
  else await attempt;
  return calls;
}
assert.deepEqual(await simulate('update'),[0x10000,'verify',0xe000,'verify']);
assert.deepEqual(await simulate('update',true),[0x10000,'verify']);
assert.deepEqual(await simulate('fresh'),['erase',0,'verify']);
console.log('Verified installer, application, factory image and ESP32-S3 serial bundle:',manifest.version);
