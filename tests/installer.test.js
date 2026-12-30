const {test}=require('node:test');
const assert=require('node:assert/strict');
const {createHash}=require('node:crypto');
const api=import('../site/install/flash.mjs');

function fixture() {
  const image=new Uint8Array(0x40000);
  image.set([0xe9,0,2,0x4f]);
  image[12]=9;
  image.set([0xaa,0x50],0x8000);
  image[0x10000]=0xe9;
  image[0x1000c]=9;
  image.set([0x32,0x54,0xcd,0xab],0x10020);
  image.set(Buffer.from('WLED-DIAL:CROWPANEL-128:S3:16M:OTA1'),0x10080);
  const hash=data=>createHash('sha256').update(data).digest('hex');
  const manifest={version:'1.2.3-rc.1',bytes:image.length,sha256:hash(image),
    applicationSha256:hash(image.subarray(0x10000)),
    offsets:{'bootloader.bin':0,'partitions.bin':0x8000,'boot_app0.bin':0xe000,'firmware.bin':0x10000}};
  const calls=[];
  const loader={
    detectChip:async()=>{}, readReg:async()=>0,
    chip:{CHIP_NAME:'ESP32-S3',EFUSE_BLOCK1_ADDR:0x60007044,getPsramCap:async()=>1,postConnect:async()=>{}},
    getSecurityInfo:async()=>({parsedFlags:{SECURE_BOOT_EN:false,SECURE_DOWNLOAD_ENABLE:false},flashCryptCnt:0}),
    runStub:async()=>{}, IS_STUB:true, canVerifyWrittenFlashMd5:()=>true,
    detectFlashSize:async()=>'16MB',readFlash:async(a,n)=>image.slice(a,a+n),
    eraseFlash:async()=>calls.push('erase'),writeFlash:async options=>calls.push(options)
  };
  return {loader,image,manifest,calls};
}

test('installer rejects altered firmware, application digest and offsets before USB',async()=>{
  const {verify}=await api;
  const {image,manifest}=fixture();
  assert.equal(await verify(manifest,image),image);
  await assert.rejects(verify({...manifest,applicationSha256:'x'},image));
  await assert.rejects(verify({...manifest,offsets:{}},image));
  image[200000]^=1;
  await assert.rejects(verify(manifest,image));
});

test('installation refuses incompatible chips, memory, protected flash and mismatched upgrades',async()=>{
  const {inspect}=await api;
  for (const change of [
    l=>l.chip.CHIP_NAME='ESP32', l=>l.chip.getPsramCap=async()=>2,
    l=>l.readReg=async()=>1<<19,
    l=>l.detectFlashSize=async()=>'4MB', l=>l.IS_STUB=false, l=>l.canVerifyWrittenFlashMd5=()=>false,
    l=>l.getSecurityInfo=async()=>({parsedFlags:{SECURE_BOOT_EN:true},flashCryptCnt:0}),
    l=>l.getSecurityInfo=async()=>({parsedFlags:{},flashCryptCnt:1}),
    l=>l.readFlash=async(a,n)=>new Uint8Array(n),
    (l,image)=>l.readFlash=async(a,n)=>a===0x8000?image.slice(a,a+n):new Uint8Array(n)
  ]) {
    const {loader,image,calls}=fixture();
    change(loader,image);
    await assert.rejects(inspect(loader,image,'update'));
    assert.deepEqual(calls,[]);
  }
});

test('update checks the layout, then writes only app0 and the OTA selector in order',async()=>{
  const {inspect,write}=await api;
  const {loader,image,calls}=fixture();
  await inspect(loader,image,'update');
  await assert.rejects(write(loader,image,'update',false,()=>{}));
  assert.deepEqual(calls,[]);
  await write(loader,image,'update',true,()=>{});
  assert.equal(calls.length,1);
  assert.equal(calls[0].eraseAll,false);
  assert.deepEqual(calls[0].fileArray,[
    {address:0x10000,data:image.slice(0x10000)},
    {address:0xe000,data:image.slice(0xe000,0x10000)}
  ]);
});

test('fresh install requires confirmation and stops on an erase failure',async()=>{
  const {inspect,write}=await api;
  const {loader,image,calls}=fixture();
  await inspect(loader,image,'fresh');
  await assert.rejects(write(loader,image,'fresh',false,()=>{}));
  await assert.rejects(write(loader,image,'other',true,()=>{}));
  await assert.rejects(write({...loader,eraseFlash:async()=>{throw Error();}},image,'fresh',true,()=>{}));
  assert.deepEqual(calls,[]);
  await write(loader,image,'fresh',true,()=>{});
  assert.equal(calls[0],'erase');
  assert.deepEqual(calls[1].fileArray,[{address:0,data:image}]);
});

test('backup requires every chunk; verification errors propagate',async()=>{
  const {backup,write}=await api;
  const {loader,image}=fixture();
  loader.readFlash=async(a,n)=>new Uint8Array(n);
  assert.equal((await backup(loader,()=>{})).size,16777216);
  loader.readFlash=async()=>new Uint8Array(42);
  await assert.rejects(backup(loader,()=>{}));
  loader.writeFlash=async()=>{throw Error('verification failed');};
  await assert.rejects(write(loader,image,'update',true,()=>{}),/verification failed/);
});
