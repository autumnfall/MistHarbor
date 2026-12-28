// Run after make web. Two windows share the same temporary offline profile.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
let chromium;
try {({chromium}=require('playwright'));}
catch {({chromium}=require('node:module').createRequire(process.execPath)('playwright'));}
const url=pathToFileURL(path.resolve(process.argv[2]||'exports/MistHarbor.html')).href;
const dir='build/web-test', key='mistharbor.save.1';
const fixture=s=>fs.readFileSync('tests/fixtures/'+s+'.bin');
fs.mkdirSync(dir,{recursive:true});
(async()=>{
  const installed=process.env.CHROME || 'C:/Program Files/Google/Chrome/Application/chrome.exe';
  const browser=await chromium.launch({
    executablePath:fs.existsSync(installed)?installed:undefined,headless:true,args:['--mute-audio']
  });
  try{
    const context=await browser.newContext({viewport:{width:360,height:720},hasTouch:true,offline:true});
    const errors=[];
    context.on('page',p=>p.on('pageerror',e=>errors.push(e.message)));
    context.on('request',r=>{if(/^https?:/.test(r.url()))errors.push('remote '+r.url());});
    await context.addInitScript(()=>{
      const instantiate=WebAssembly.instantiate;
      WebAssembly.instantiate=async (...args)=>{
        const result=await instantiate(...args);
        window.game=result.instance.exports;
        return result;
      };
      const put=Storage.prototype.setItem;
      Storage.prototype.setItem=function(k,v){
        if(k===window.failWrite)throw new DOMException('test','QuotaExceededError');
        return put.call(this,k,v);
      };
    });
    const ready=p=>p.waitForFunction(()=>!!window.game && document.querySelector('#msg').hidden);
    const open=async()=>{const p=await context.newPage();await p.goto(url);await ready(p);return p;};
    const page=await open();
    // Enable Chromium's file chooser interception before the first import click.
    page.on('filechooser',()=>{});
    const state=()=>page.evaluate(()=>[game.page(),game.stage(),game.transfer()]);
    const slot=(suffix='')=>page.evaluate(k=>localStorage.getItem(k),key+suffix);
    const click=(x,y)=>page.mouse.click(x,y);
    const shot=n=>page.screenshot({path:dir+'/file-'+n+'.png'});
    let picks=0;
    const send=async data=>{
      let f;
      if(++picks<=2){
        [f]=await Promise.all([page.waitForEvent('filechooser',{timeout:8000}),click(148,477)]);
      }else{
        // Chromium throttles rapid file dialogs. Exercise the same input
        // and change callback without opening the native picker a dozen times.
        await page.evaluate(()=>document.querySelector('#backup').onclick=e=>e.preventDefault());
        await click(148,477);
        assert.equal(await page.evaluate(()=>game.transfer()),2);
        f={setFiles:v=>page.locator('#backup').setInputFiles(v)};
      }
      if(!data)await f.setFiles([]);
      else await f.setFiles({name:'MistHarbor.sav',mimeType:'application/octet-stream',buffer:data});
      await page.waitForFunction(()=>!game.transfer(),null,{timeout:4000});
    };
    const download=async label=>{
      const [d]=await Promise.all([page.waitForEvent('download',{timeout:5000}),click(148,374)]);
      assert.match(d.suggestedFilename(),/^MistHarbor-[0-9]+\.sav$/);
      const file=dir+'/'+label+'.sav';
      await d.saveAs(file);
      return fs.readFileSync(file);
    };
    await click(180,374);await click(290,683);await click(128,408);
    const first=await slot();
    assert.equal(Buffer.from(first,'base64').length,2048);
    await page.reload();await ready(page);await click(300,567);
    assert.deepEqual(await state(),[17,2,0]);
    await shot('manage');
    const saved=await download('voyage');
    assert.equal(saved.toString('base64'),first);
    await click(148,602); // No recovery point on a clean install.
    const bad=Buffer.from(saved);bad[128]^=8;
    for(const data of [null,saved,bad,saved.subarray(0,2047),Buffer.concat([saved,Buffer.alloc(1)])]){
      await send(data);
      assert.deepEqual(await state(),[17,2,0]);
      assert.equal(await slot(),first);
      assert.equal(await slot('.undo'),null);
    }
    await send(fixture('v1-end'));
    assert.deepEqual(await state(),[18,2,0]);
    await page.keyboard.press('Enter'); // cancel is the default
    assert.deepEqual(await state(),[17,2,0]);
    assert.equal(await slot(),first);
    await send(fixture('v2-camp'));await shot('confirm');
    for(const fail of [key+'.undo',key+'.bak',key]){
      await page.evaluate(k=>window.failWrite=k,fail);
      await click(264,681);
      assert.deepEqual(await state(),[18,2,0]);
      assert.equal(await slot(),first);assert.equal(await slot('.undo'),null);
    }
    await page.evaluate(()=>window.failWrite=null);
    await click(264,681);
    assert.deepEqual(await state(),[0,9,0]);
    assert.equal(await slot('.undo'),first);
    assert.equal(Buffer.from(await slot(),'base64').readInt32LE(4),3);
    await page.reload();await ready(page);
    assert.deepEqual(await state(),[0,9,0]);
    await click(175,567); // Ordinary saves rotate .bak, never .undo.
    const soundOn=await slot();
    assert.equal(await page.evaluate(()=>game.sound()&3),2);
    await click(300,567);await click(148,602);
    assert.deepEqual(await state(),[18,9,0]);
    await shot('undo');await click(264,681);
    assert.deepEqual(await state(),[0,2,0]);
    assert.equal(await page.evaluate(()=>game.sound()&3),2);
    assert.equal(await slot('.undo'),soundOn);
    await click(175,567);assert.equal(await slot(),first);
    await click(300,567);
    await send(Buffer.from(soundOn,'base64'));await click(264,681);
    assert.equal(await page.evaluate(()=>game.sound()&3),0);
    await click(300,567);await send(fixture('v3-boss'));await click(264,681);
    assert.deepEqual(await state(),[0,2,0]);
    // Optionally exchange silent current-version checkpoints with a 3DS
    // emulator or Android test build. Confirm the real downloaded bytes.
    for(const [i,file] of process.argv.slice(3).entries()){
      const external=fs.readFileSync(file);
      const before=await slot();
      await click(300,567);await send(external);
      assert.equal((await state())[0],18);
      await click(264,681);
      assert.equal(await slot(),external.toString('base64'));
      await click(300,567);
      assert.deepEqual(await download('roundtrip-'+i),external);
      await click(148,602);await click(264,681);
      assert.equal(await slot(),before);
      console.log('PASS external .sav byte roundtrip',path.basename(file));
    }
    const boss=await slot(),undo=await slot('.undo');
    const other=await open();
    await other.mouse.click(175,567);
    const newest=await slot();
    assert.notEqual(newest,boss);
    await click(300,567);await send(saved);await click(264,681);
    assert.deepEqual(await state(),[18,2,0]);
    assert.equal(await slot(),newest);assert.equal(await slot('.undo'),undo);
    await shot('conflict');await click(80,681);await page.keyboard.press('Escape');
    await click(65,567);
    assert.equal(await slot(),newest);
    await click(300,567);
    const alt=await download('other-window');
    assert.notEqual(alt.toString('base64'),newest);
    assert.equal(await slot(),newest);
    assert.deepEqual(errors,[]);
    console.log('PASS local export, v1 cancel, v2 restore, v3 import, bad files, failure recovery, device audio and two-window protection');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
