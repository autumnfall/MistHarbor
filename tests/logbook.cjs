// Isolated, silent profile. Native checkpoints and wasm exports must agree.
'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const {pathToFileURL}=require('node:url');
let chromium;
try {({chromium}=require('playwright'));}
catch {({chromium}=require('node:module').createRequire(process.execPath)('playwright'));}
const url=pathToFileURL(path.resolve(process.argv[2]||'exports/MistHarbor.html')).href;
const dir='build/web-test',key='mistharbor.save.1';
const file=n=>fs.readFileSync('build/'+n+'.sav').toString('base64');
const reference=fs.readFileSync('build/voyages.csv');
fs.mkdirSync(dir,{recursive:true});
(async()=>{
  const exe=process.env.CHROME||'C:/Program Files/Google/Chrome/Application/chrome.exe';
  const browser=await chromium.launch({executablePath:fs.existsSync(exe)?exe:undefined,
    headless:true,args:['--mute-audio']});
  try {
    const ctx=await browser.newContext({offline:true,viewport:{width:360,height:720},hasTouch:true});
    const errors=[];
    ctx.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url());});
    await ctx.addInitScript(()=>{
      const old=WebAssembly.instantiate;
      WebAssembly.instantiate=async (...args)=>{
        const result=await old(...args);
        window.game=result.instance.exports;
        return result;
      };
    });
    const p=await ctx.newPage();
    p.on('pageerror',e=>errors.push(e.message));
    const tap=(x,y)=>p.touchscreen.tap(x,y),keyDown=k=>p.keyboard.press(k);
    const state=async (page,stage)=>assert.deepEqual(await p.evaluate(()=>[game.page(),game.stage(),game.transfer()]),[page,stage,0]);
    const ready=()=>p.waitForFunction(()=>window.game && document.querySelector('#msg').hidden,null,{timeout:5000});
    const slot=()=>p.evaluate(key=>localStorage.getItem(key),key);
    const screenshot=n=>p.screenshot({path:dir+'/report-'+n+'.png'});
    async function restore(name){
      await p.evaluate(([k,s])=>{localStorage.clear();localStorage.setItem(k,s);},[key,file(name)]);
      await p.reload();await ready();assert.equal(await slot(),file(name));
    }
    async function journal(stage){
      await tap(300,567);await state(17,stage);
      await tap(269,681);await state(30,stage);
    }
    async function download(name,touch=false){
      const [d]=await Promise.all([p.waitForEvent('download',{timeout:4500}),touch?tap(215,681):keyDown('x')]);
      assert.match(d.suggestedFilename(),/^MistHarbor-voyages-[0-9]{14}\.csv$/);
      const file=dir+'/'+name+'.csv';
      await d.saveAs(file);
      const data=fs.readFileSync(file);
      assert.deepEqual([...data.subarray(0,3)],[239,187,191]);
      return data;
    }
    await p.goto(url);await ready();
    await journal(0);await keyDown('x');await state(30,0);
    assert.equal(await p.evaluate(()=>game.csvLength()),0);
    await screenshot('empty');
    await restore('logbook');await journal(2);
    await screenshot('current');
    await keyDown('l');await state(30,2);await screenshot('current-orders');
    await tap(270,624);await state(30,2);
    await keyDown('y');await screenshot('waiting');
    await tap(174,624);await state(30,2);
    for(const label of ['retreat','sunk','cleared']){
      await tap(136,682);await state(30,2);await screenshot(label);
    }
    assert.deepEqual(await download('complete',true),reference);
    await keyDown('ArrowLeft');assert.deepEqual(await download('again'),reference);
    await state(30,2);assert.equal(await slot(),file('logbook'));
    await keyDown('Escape');await state(17,2);await keyDown('Escape');await state(0,2);
    await tap(180,374);await state(4,2);await screenshot('double');
    const oldBook=fs.readFileSync('tests/fixtures/v8-logbook.bin').toString('base64');
    await p.evaluate(([key,s])=>{localStorage.clear();localStorage.setItem(key,s);},[key,oldBook]);
    await p.reload();await ready();await journal(2);await keyDown('y');await screenshot('v8-no-defense');
    assert.deepEqual(await download('v8'),fs.readFileSync('build/legacy-voyages.csv'));
    assert.equal(await slot(),oldBook);
    const folioBook=fs.readFileSync('tests/fixtures/v10-logbook.bin').toString('base64');
    await p.evaluate(([key,s])=>{localStorage.clear();localStorage.setItem(key,s);},[key,folioBook]);
    await p.reload();await ready();await journal(2);
    assert.deepEqual(await download('v10'),fs.readFileSync('build/folio-voyages.csv'));
    assert.equal(await slot(),folioBook);
    await restore('mana');await journal(2);
    const legacy=(await download('legacy')).toString('utf8').trim().split('\r\n');
    assert.equal(legacy.length,2);
    const cols=legacy[0].split(','),row=legacy[1].split(',');
    assert.equal(row.length,cols.length);assert.equal(row[0],'"旧档快照"');
    for(const c of ['一海战损','低档施法','战术触发战数','开局港口总等级'])assert.equal(row[cols.indexOf(c)],'');
    assert.equal(await slot(),file('mana'));await screenshot('legacy');
    const oldAnchor=fs.readFileSync('tests/fixtures/v9-anchored.bin').toString('base64');
    await p.evaluate(([k,s])=>{localStorage.clear();localStorage.setItem(k,s);},[key,oldAnchor]);
    await p.reload();await ready();await tap(180,374);await state(4,2);
    await p.mouse.move(35,513);await p.mouse.down();
    for(const x of [93,151,209])await p.mouse.move(x,513);
    await p.mouse.up();
    await p.waitForFunction(([k,s])=>localStorage.getItem(k)!==s,[key,oldAnchor],{timeout:3000});
    assert.equal(await slot(),fs.readFileSync('tests/fixtures/v9-secured.bin').toString('base64'));
    await p.reload();await ready();await journal(2);
    assert.match((await download('v9')).toString('utf8'),/"0\.5\.6"\r\n$/);
    await restore('anchored');
    await tap(180,374);await state(4,2);
    await screenshot('anchor');
    await p.mouse.move(35,513);await p.mouse.down();
    for(const x of [93,151])await p.mouse.move(x,513);
    await screenshot('three-ward');await p.mouse.move(209,513);await screenshot('four-ward');
    await p.mouse.up();
    await p.waitForFunction(([key,old])=>localStorage.getItem(key)!==old,[key,file('anchored')],{timeout:3000});
    assert.equal(await slot(),file('secured'));
    await p.reload();await ready();await journal(2);await keyDown('y');await screenshot('defense');
    const extended=(await download('secured')).toString('utf8').trim().split('\r\n');
    assert.equal(extended.length,2);
    const ids=extended[0].split(','),values=extended[1].split(',');
    assert.equal(ids.length,75);
    assert.deepEqual(['累计连格','落锚次数','化解落锚','航程规则'].map(c=>values[ids.indexOf(c)]),['8','1','1','"0.5.9"']);
    await restore('career');
    await keyDown('x');await keyDown('l');await state(21,1);await screenshot('career');
    await keyDown('ArrowUp');await tap(46,336);await screenshot('career-medals');
    await tap(46,336);await screenshot('career-tap');
    await keyDown('Escape');await state(0,1);assert.equal(await slot(),file('career'));
    for(const mode of ['mission','midcast']){
      await restore(mode);await keyDown('Enter');await state(4,2);
      await keyDown('x');await keyDown('y');await keyDown('ArrowDown');await screenshot(mode+'-choices');
      await keyDown('Enter');await keyDown('ArrowDown');
      for(let i=0;i<(mode==='mission'?14:4);++i)await keyDown('y');
      await screenshot(mode+'-trace');assert.equal(await slot(),file(mode));
      await keyDown('Enter');
      await p.waitForFunction(([k,s])=>localStorage.getItem(k)!==s,[key,file(mode)],{timeout:3000});
      assert.equal(await slot(),file(mode+'-shot'));
      await p.reload();await ready();await keyDown('Enter');await state(4,2);
      assert.equal(await slot(),file(mode+'-shot'));await screenshot(mode+'-witness');
    }
    console.log('PASS lifetime ledger toggles and untouched save, 14-cell crab chain, mid cast and both cold checkpoints');
    for(const mode of ['held','spent']){
      await restore('ambush');await tap(180,374);await state(4,2);
      if(mode==='spent')await keyDown('l');
      await p.mouse.move(35,397);await p.mouse.down();
      for(const x of [93,151])await p.mouse.move(x,397);
      await screenshot('raid-'+mode);
      await p.mouse.up();
      await p.waitForFunction(([key,old])=>localStorage.getItem(key)!==old,[key,file('ambush')],{timeout:3000});
      assert.equal(await slot(),file(mode));
      await p.reload();await ready();await journal(2);
      await keyDown('y');await screenshot('raid-journal-'+mode);
      const raid=(await download('raid-'+mode)).toString('utf8').trim().split('\r\n');
      assert.deepEqual(raid[0].split(',').slice(52,56),['终王入场船体','终王入场上限','夜袭次数','击退夜袭']);
      assert.deepEqual(raid[1].split(',').slice(52,56),['47','47','1',mode==='held'?'1':'0']);
    }
    console.log('PASS same coins, hold vs cast, cold resume and incoming raid CSV');
    await restore('journal');
    await tap(180,374);await state(1,8);await tap(321,683);await state(10,8);
    await tap(305,682);await state(28,8);
    for(const y of [370,489,602])await tap(152,y);
    await screenshot('all');await tap(295,683);await state(29,8);
    await tap(152,370);await tap(268,681);assert.equal(await slot(),file('journal'));
    await tap(154,489);await screenshot('plan');await tap(271,683);await state(29,8);
    assert.equal(await slot(),file('refitted'));
    await tap(271,682);
    assert.notEqual(await slot(),file('refitted'));assert.notEqual(await slot(),file('journal'));
    await tap(271,682);assert.equal(await slot(),file('refitted'));
    await keyDown('Escape');await state(28,8);await keyDown('Escape');await state(10,8);
    await screenshot('battery');await tap(143,492);await state(4,1);await tap(150,370);await state(4,2);
    const campaign=await slot();assert.equal(Buffer.from(campaign,'base64').readUInt32LE(4),12);
    await p.reload();await ready();await journal(2);
    const report=(await download('selected')).toString('utf8').trim().split('\r\n');
    assert.equal(report.length,5);assert.match(report[1],/"蓄电池",1,"无",0,1,1,1,/);
    assert.equal(await slot(),campaign);
    await restore('folio');await tap(80,500);await state(2,0);
    await keyDown('y');await state(31,0);await screenshot('folio-port');
    await keyDown('Enter');assert.equal(await slot(),file('folio'));
    await keyDown('Enter');assert.equal(await slot(),file('bound'));
    await p.reload();await ready();await state(0,0);
    await keyDown('Enter');await state(1,0);await keyDown('Enter');await state(10,0);
    await tap(218,682);await state(31,0);await screenshot('folio');
    await tap(144,370);await tap(227,683);await state(4,1);await screenshot('heirloom');
    const armed=await slot();assert.notEqual(armed,file('bound'));
    await p.reload();await ready();await journal(1);await keyDown('y');
    await screenshot('heirloom-log');
    assert.match((await download('heirloom')).toString('utf8'),/"铁卫",1,"",4,"撞角",1,"无",0,/);
    assert.equal(await slot(),armed);
    await restore('claim');await journal(3);
    assert.deepEqual(await download('claim'),fs.readFileSync('build/claim.csv'));
    await keyDown('Escape');await keyDown('Escape');await keyDown('Enter');await state(4,3);
    await screenshot('preclaimed');await tap(142,486);await state(4,1);
    const paidOut=await slot();assert.equal(paidOut,file('powder'));
    await p.reload();await ready();await keyDown('Enter');await state(4,1);
    assert.equal(await slot(),paidOut);
    console.log('PASS offline HTML v9 byte-identical anchor, v12 touch and keyboard relic unlock, cold restart, mixed rules, single first prize and exact CSV');
    for(const touch of [true,false]){
      await restore('lighthouse');await keyDown('Enter');await state(4,1);
      if(touch)await tap(224,682);else await keyDown('l');
      await state(33,1);
      if(touch)await tap(172,484);else await keyDown('ArrowDown');
      await screenshot('mission');
      if(touch)await tap(297,682);else await keyDown('y');
      await state(34,1);await screenshot('authorize');
      await keyDown('Escape');await state(33,1);
      assert.equal(await slot(),file('lighthouse'));
      if(touch)await tap(297,682);else await keyDown('y');
      if(touch)await tap(260,682);else await keyDown('Enter');
      await state(4,1);assert.equal(await slot(),file('flag'));
      await p.reload();await ready();await keyDown('Enter');await keyDown('l');await state(33,1);
      await keyDown('y');await state(33,1);assert.equal(await slot(),file('flag'));
      await restore('lighthouse');await keyDown('Enter');await keyDown('l');
      await keyDown('ArrowDown');await tap(178,682);await state(4,1);assert.equal(await slot(),file('free'));
      await restore('cash');await keyDown('Enter');await state(4,9);
      await tap(145,372);await state(32,9);await screenshot('payment');
      if(touch)await tap(72,682);else await keyDown('Escape');
      await state(4,9);assert.equal(await slot(),file('cash'));
      await tap(145,372);await state(32,9);
      if(touch)await tap(271,682);else await keyDown('Enter');
      await state(4,9);assert.equal(await slot(),file('debit'));
      await p.reload();await ready();await journal(9);
      const payment=(await download('debit')).toString('utf8').trim().split('\r\n')[1].split(',');
      assert.deepEqual(payment.slice(57,60),['1','1','0']);
      assert.equal(await slot(),file('debit'));
    }
    await restore('commission');await journal(3);
    // Keyboard input draws a focus ring on the footer. Compare the
    // actual report body between the touch and shoulder-button views.
    const area=()=>p.screenshot({clip:{x:0,y:310,width:360,height:274}});
    await tap(258,622);await state(30,3);await screenshot('order-page');
    const orderPage=await area();
    await keyDown('y');await screenshot('order-defense');
    assert(!orderPage.equals(await area()));
    await keyDown('l');await screenshot('order-again');
    assert(orderPage.equals(await area()));
    const orders=(await download('orders')).toString('utf8').trim().split('\r\n')[1].split(',');
    assert.deepEqual(orders.slice(65,70),['"破甲"','3','1','1','1']);
    console.log('PASS offline keyboard and touch, free sign, paid flag, cash cancellation, two drops, v10 and v12 CSV');
    assert.deepEqual(errors,[]);
    console.log('PASS offline HTML journal, v12 four wards restored exactly, v8 original export, exact native CSV twice, blank legacy counters, trial selection, blueprint purchase, free swaps, battery and cold restart');
  } finally {await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
