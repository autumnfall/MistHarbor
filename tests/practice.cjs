// Headless practice checks run offline without accessing a player's real profile.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {createHash}=require('node:crypto');
const {pathToFileURL}=require('node:url');
const file=path.resolve(process.argv[2]||'exports/MistHarbor-Practice.html');
const source=fs.readFileSync(file,'utf8');
const sha=bytes=>createHash('sha256').update(bytes).digest('hex');
const payload=Buffer.from(source.match(/const payload='([A-Za-z0-9+/=]+)'/)[1],'base64');
assert.deepEqual(payload,fs.readFileSync('build/game.wasm'));
assert(!/localStorage|sessionStorage|indexedDB|AudioContext|<iframe|<audio/.test(source));
assert(source.includes('SIL OPEN FONT LICENSE') && !source.includes('__RELEASE__'));
const data=JSON.parse(source.match(/const drills=(\{[^\n]+\});/)[1]);
assert.deepEqual(data,JSON.parse(fs.readFileSync('build/practice.json')));
assert.equal(Object.keys(data.sets).length,114);
const wasm=new WebAssembly.Module(payload);
const m=new WebAssembly.Instance(wasm,{}).exports;
m.__wasm_call_ctors();
const slot=Buffer.from(m.memory.buffer,m.slot(),2048);
let count=0;
for(const [ref,boards] of Object.entries(data.sets)){
 const [branch,foe,rank]=ref.split('-').map(Number);
 assert(branch>=0 && branch<6 && data.enemies[foe]);
 assert.equal(boards.length,3);
 assert.equal(new Set(boards.map(x=>x.seed)).size,3);
 assert.equal(boards[0].opening.length,14,ref);
 for(const r of boards){
  m.boot(10663*r.seed);m.resize(count%2?720:0);
  const src=Buffer.from(r.data,'base64');
  assert.equal(src.length,2048);
  slot.set(src);assert(m.load());m.key(4);
  assert.equal(m.page(),4);assert.equal(m.stage(),2);assert.equal(m.sound()&3,0);
  assert(m.store());assert.deepEqual(slot,src);
  if(foe===8){
    assert.equal(r.day,20);assert.equal(r.life,185+12*(rank-2));
    assert.deepEqual(r.attacks,[16,33,17].map(x=>x+2*(rank-2)));
  }else{
    assert(r.day>=21 && r.day<30);
    assert.equal(r.armor,[0,0,18,20,30][rank-1]);
  }
  // Independently navigate the cursor, vertical first. No pilot-only command exists in the game.
  let from=18;
  for(const tile of r.opening){
   const dx=tile%6-from%6,dy=Math.floor(tile/6)-Math.floor(from/6);
   for(let n=0;n<Math.abs(dy);n++)m.key(dy>0?1:0);
   for(let n=0;n<Math.abs(dx);n++)m.key(dx>0?3:2);
   m.key(4);from=tile;
  }
  assert(m.store());assert.deepEqual(slot,src);
  m.key(9);assert(m.store());
  assert.equal(sha(slot),r.after,ref+' seed '+r.seed);
  count++;
 }
}
console.log('PASS',count,'opening moves, 114 full-length first boards and byte-exact results');

let chromium;
try{({chromium}=require('playwright'));}
catch{({chromium}=require('node:module').createRequire(process.execPath)('playwright'));}
(async()=>{
 const installed=process.env.CHROME||'C:/Program Files/Google/Chrome/Application/chrome.exe';
 const browser=await chromium.launch({headless:true,args:['--mute-audio'],executablePath:fs.existsSync(installed)?installed:undefined});
 const errors=[];
 try{
   fs.mkdirSync('build/web-test',{recursive:true});
   const context=await browser.newContext({offline:true,hasTouch:true,viewport:{width:1200,height:900}});
   await context.addInitScript(()=>{
     const instantiate=WebAssembly.instantiate;
     WebAssembly.instantiate=async(...args)=>{
       const result=await instantiate(...args);
       window.probe=result.instance.exports;
       return result;
     };
     localStorage.setItem('mistharbor.save.1','existing-game');
     for(const name of ['getItem','setItem','removeItem','clear']){
       const old=Storage.prototype[name];Storage.prototype[name]=function(...args){
         window.touched=true;return old.apply(this,args);
       };
     }
   });
   const page=await context.newPage();
   page.on('pageerror',e=>errors.push(e.message));
   page.on('console',msg=>{if(msg.type()==='error')errors.push(msg.text());});
   page.on('download',()=>errors.push('unexpected download'));
   page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url());});
   await page.goto(pathToFileURL(file).href);
   await page.waitForFunction(()=>document.getElementById('message').hidden,null,{timeout:9000});
   const click=s=>page.locator('#'+s).click();
   const selected=async(s,i)=>page.locator('#'+s+' button').nth(i).click();
   const snap=async name=>{
     await page.screenshot({path:'build/web-test/practice-'+name+'.png'});
     const layout=await page.evaluate(()=>{
       const rect=document.querySelector('canvas').getBoundingClientRect();
       return [document.documentElement.scrollWidth<=innerWidth,rect.left>=-1,rect.top>=-1,
               rect.right<=innerWidth+1,rect.bottom<=innerHeight+1,
               [...document.querySelectorAll('button')].filter(x=>x.offsetWidth).every(x=>x.scrollWidth<=x.clientWidth+1)];
     });
     assert(layout.every(Boolean),name+' '+layout);
   };
   const save=()=>page.evaluate(()=>{
     if(!probe.store())throw Error('cannot read snapshot');
     return btoa(String.fromCharCode(...new Uint8Array(probe.memory.buffer,probe.slot(),2048)));
   });
   const initial=data.sets['0-8-5'][0];
   assert.equal(await save(),initial.data);
   const faces=await page.locator('.face').evaluateAll(nodes=>nodes.map(n=>getComputedStyle(n).backgroundImage.startsWith('url("data:image/webp;base64,')));
   assert.deepEqual(faces,[true,true,true]);
   await snap('gate');
   await click('example');
   await page.waitForFunction(()=>document.getElementById('example').textContent==='照此出手');
   await snap('opening');
   assert.equal(await save(),initial.data);
   await click('example');
   assert.equal(sha(Buffer.from(await save(),'base64')),initial.after);
   assert(await page.locator('#example').isDisabled());
   await click('reset');assert.equal(await save(),initial.data);
   await click('example');await click('example');
   const field=await page.locator('canvas').boundingBox();
   await page.touchscreen.tap(field.x+field.width/6,field.y+field.height*(1-32/720));
   assert.equal(sha(Buffer.from(await save(),'base64')),initial.after);
   await click('reset');
   // Repeat through the visible controls with the exact sequence used in the page.
   const played=await page.evaluate(()=>{
     const outcomes=[];
     const choose=(id,i)=>document.getElementById(id).children[i].click();
     const example=document.getElementById('example');
     for(let b=0;b<6;b++){
       choose('roles',Math.floor(b/2));choose('flow',b%2);
       for(const [slot,id] of [8,9,13,14].entries()){
         choose('act',Number(id!==8));if(id!==8)choose('enemy',slot-1);
         const min=id===8?2:1;
         for(let i=min;i<=5;i++){
           choose('ranks',i-min);
           for(let s=0;s<3;s++){
             choose('boards',s);
             example.click();example.click();example.click();
             if(!probe.store())throw Error('snapshot');
             const bytes=new Uint8Array(probe.memory.buffer,probe.slot(),2048);
             outcomes.push([b+'-'+id+'-'+i,s,btoa(String.fromCharCode(...bytes))]);
           }
         }
       }
     }
     return outcomes;
   });
   assert.equal(played.length,count);
   for(const [key,i,raw] of played)assert.equal(sha(Buffer.from(raw,'base64')),data.sets[key][i].after,key+' deck '+i);
   await selected('act',0);
   await selected('roles',0);await selected('flow',0);
   await selected('roles',1);await selected('flow',1);await selected('act',1);
   await selected('enemy',2);await selected('ranks',4);await selected('boards',2);
   const ghost=data.sets['3-14-5'][2];
   assert.equal(await save(),ghost.data);
   await click('switch');await snap('ghost');
   await click('example');await click('example');await click('example');
   assert.equal(sha(Buffer.from(await save(),'base64')),ghost.after);
   await page.keyboard.press('r');await click('switch');
   assert.equal(await save(),ghost.data);
   for(const [width,height] of [[960,700],[800,600],[390,844],[320,568],[680,375]]){
     await page.setViewportSize({width,height});
     await page.waitForTimeout(140);
     await snap('board-'+width);
     if(width<=780){
       await page.tap('#pick');await snap('setup-'+width);await page.tap('#close');
     }
   }
   assert(!await page.evaluate(()=>window.touched));
   assert.equal(await page.evaluate(()=>localStorage['mistharbor.save.1']),'existing-game');
   assert.deepEqual(errors,[]);
   console.log('PASS offline Chrome, silent, isolated, rerun, boss and elite selection, demonstration, phone and dual screens');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
