// Web Serial protocol adapter. No access to a port until the user selects one.
export const usb = {usbVendorId:0x303a, usbProductId:0x1001};
const marker = 'WLED-DIAL:CROWPANEL-128:S3:16M:OTA1';
const app = 0x10000, selector = 0xe000, table = 0x8000;
export class InstallError extends Error {}

async function sha256(bytes) {
  const hash = new Uint8Array(await crypto.subtle.digest('SHA-256',bytes));
  return Array.from(hash,b=>b.toString(16).padStart(2,'0')).join('');
}

function dialImage(bytes) {
  return bytes[0]===0xe9 && bytes[12]===9 && bytes[13]===0 &&
    new DataView(bytes.buffer,bytes.byteOffset).getUint32(32,true)===0xabcd5432 &&
    new TextDecoder().decode(bytes.subarray(0,131072)).includes(marker);
}

export async function verify(manifest, bytes) {
  const offsets=manifest.offsets;
  if (!/^\d+\.\d+\.\d+(-[a-z0-9.]+)?$/.test(manifest.version) ||
      offsets?.['bootloader.bin']!==0 || offsets['partitions.bin']!==table ||
      offsets['boot_app0.bin']!==selector || offsets['firmware.bin']!==app ||
      bytes.length!==manifest.bytes || bytes.length<=app+4096 || bytes.length>app+6553600 ||
      bytes[0]!==0xe9 || bytes[12]!==9 || bytes[13]!==0 || bytes[3]>>4!==4 ||
      bytes[table]!==0xaa || bytes[table+1]!==0x50 || !dialImage(bytes.subarray(app)) ||
      await sha256(bytes)!==manifest.sha256 || await sha256(bytes.subarray(app))!==manifest.applicationSha256)
    throw new InstallError('Firmware check failed. Reload this page before connecting.');
  return bytes;
}

export async function inspect(loader, image, mode) {
  await loader.detectChip();
  if (loader.chip?.CHIP_NAME!=='ESP32-S3') throw new InstallError('Wrong chip. Select the ESP32-S3 CrowPanel.');
  const security=await loader.getSecurityInfo();
  if (loader.secureDownloadMode || security.parsedFlags.SECURE_BOOT_EN ||
      security.parsedFlags.SECURE_DOWNLOAD_ENABLE || security.flashCryptCnt!==0)
    throw new InstallError('This board has security features that the installer cannot support.');
  // esptool-js 0.8 reports only the two low capacity bits. Check the
  // additional S3 bit as in esptool 4.9 before accepting an 8 MB part.
  if (await loader.chip.getPsramCap(loader)!==1 ||
      (await loader.readReg(loader.chip.EFUSE_BLOCK1_ADDR+5*4) & (1<<19)))
    throw new InstallError('This dial requires an ESP32-S3 with 8 MB embedded PSRAM.');
  await loader.chip.postConnect(loader);
  await loader.runStub();
  if (!loader.IS_STUB || !loader.canVerifyWrittenFlashMd5())
    throw new InstallError('Could not start the verified USB writer. Reconnect the dial.');
  if (await loader.detectFlashSize()!=='16MB') throw new InstallError('Expected 16 MB of flash. Check your board.');
  if (mode==='update') {
    const layout=await loader.readFlash(table,3072);
    if (layout.length!==3072 || !layout.every((v,i)=>v===image[table+i]) ||
        !dialImage(await loader.readFlash(app,131072)))
      throw new InstallError('A compatible WLED Dial installation was not found. Check the board and back up before using Fresh install.');
  } else if (mode!=='fresh') throw new InstallError('Choose an installation type.');
}

export async function write(loader, image, mode, confirmed, report) {
  if (!confirmed || !['fresh','update'].includes(mode)) throw new InstallError('Confirmation required.');
  // Keep NVS, LittleFS, bootloader and partition table untouched on update.
  // Select app0 only after its write has been verified, even after an OTA.
  const fresh=mode==='fresh';
  const fileArray=fresh ? [{address:0,data:image}] : [
    {address:app,data:image.subarray(app)},
    {address:selector,data:image.subarray(selector,app)}
  ];
  if (fresh) {
    report('Erasing the dial. This can take two minutes…',null);
    await loader.eraseFlash();
  }
  report('Writing firmware…',0);
  await loader.writeFlash({
    fileArray, eraseAll:false, compress:true,
    flashMode:'keep', flashFreq:'keep', flashSize:'keep',
    reportProgress(index,done,total) {
      const percent=index ? 99 : Math.floor((fresh?100:98)*done/total);
      report(done===total?'Verifying flash…':index?'Selecting the new application…':'Writing firmware…',percent);
    }
  });
}

export async function backup(loader, report) {
  const total=16*1024*1024, chunk=128*1024;
  const bytes=new Uint8Array(total);
  for (let offset=0;offset<total;offset+=chunk) {
    const part=await loader.readFlash(offset,chunk);
    if (part.length!==chunk) throw new InstallError('Incomplete backup. Reconnect and try again.');
    bytes.set(part,offset);
    report('Reading a private flash backup…',Math.floor(100*(offset+chunk)/total));
  }
  return new Blob([bytes],{type:'application/octet-stream'});
}
