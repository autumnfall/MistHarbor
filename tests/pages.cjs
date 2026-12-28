// Compare a real deployment with the staged files and play a fresh, isolated save.
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const {createHash} = require('node:crypto');
const assert = require('node:assert/strict');
let chromium;
try {({chromium}=require('playwright'));}
catch {({chromium}=require('node:module').createRequire(process.execPath)('playwright'));}
const dir=process.argv[2]||'exports/pages', live=process.argv[3];
const sha=data=>createHash('sha256').update(data).digest('hex');
const input=name=>fs.readFileSync(path.join(dir,name));
const game='index.html', manual='MistHarbor-Design.html',reports='MistHarbor-Logbook.html';
const target='build/web-test';
fs.mkdirSync(target,{recursive:true});
(async()=>{
  let server,browser;
  try {
    let address=live;
    if(!address) {
      server=http.createServer((req,res)=>{
        const name=new URL(req.url,'http://localhost').pathname.slice(1)||game;
        if(name!==game && name!==manual && name!==reports){res.writeHead(404).end();return;}
        res.writeHead(200,{'Content-Type':'text/html; charset=utf-8'});
        res.end(input(name));
      });
      await new Promise(ok=>server.listen(0,'127.0.0.1',ok));
      address='http://127.0.0.1:'+server.address().port+'/';
    }
    const installed=process.env.CHROME || 'C:/Program Files/Google/Chrome/Application/chrome.exe';
    browser=await chromium.launch({
      executablePath:fs.existsSync(installed)?installed:undefined,headless:true,args:['--mute-audio'],
      proxy:live && process.env.MH_PAGES_PROXY?{server:process.env.MH_PAGES_PROXY}:undefined
    });
    const ctx=await browser.newContext({viewport:{width:360,height:720},hasTouch:true});
    const navTimeout=live?420000:120000;
    ctx.setDefaultNavigationTimeout(navTimeout);
    if(live)ctx.setDefaultTimeout(90000);
    const page=await ctx.newPage(),errors=[];
    if(live)ctx.on('response',res=>console.log(res.status(),new URL(res.url()).pathname));
    ctx.on('request',req=>{
      if(req.method()!=='GET' || new URL(req.url()).origin!==new URL(address).origin)errors.push(req.method()+' '+req.url());
    });
    page.on('pageerror',err=>errors.push(err.message));
    await page.addInitScript(()=>{
      const run=WebAssembly.instantiate;
      WebAssembly.instantiate=async function(...args) {
        const result=await run(...args);
        window.game=result.instance.exports;
        return result;
      };
    });
    const ready=()=>page.waitForFunction(()=>window.game && document.querySelector('#msg').hidden,null,{timeout:30000});
    const tap=(x,y)=>page.touchscreen.tap(x,y);
    const state=()=>page.evaluate(()=>[game.page(),game.stage()]);
    const saved=()=>page.evaluate(()=>localStorage.getItem('mistharbor.save.1'));
    const hit=await page.goto(address,{timeout:navTimeout,waitUntil:'domcontentloaded'});
    assert.equal(hit.status(),200);
    assert.equal(sha(await hit.body()),sha(input(game)),'game file differs');
    await ready();
    assert.deepEqual(await state(),[0,0]);
    assert.equal(await saved(),null);
    await tap(180,374);await tap(290,683);
    assert.deepEqual(await state(),[4,1]);
    await tap(128,408);
    assert.deepEqual(await state(),[4,2]);
    const start=await saved();
    assert.equal(Buffer.from(start,'base64').length,2048);
    assert.equal(Buffer.from(start,'base64').readUInt32LE(4),12);
    await page.mouse.move(35,513);await page.mouse.down();
    for(const [x,y] of [[35,455],[151,455],[325,629]])await page.mouse.move(x,y);
    await page.mouse.up();
    assert.deepEqual(await state(),[4,3]);
    const prize=await saved();
    assert.notEqual(prize,start);
    await page.reload({timeout:navTimeout,waitUntil:'domcontentloaded'});await ready();
    await page.keyboard.press('Enter');
    assert.deepEqual(await state(),[4,3]);
    assert.equal(await saved(),prize);
    await page.keyboard.press('Enter');
    await page.setViewportSize({width:1200,height:840});
    await page.getByRole('button',{name:'切换双屏'}).click();
    assert.deepEqual(await state(),[4,1]);
    assert.equal(await page.locator('canvas').getAttribute('width'),'400');
    await page.screenshot({path:target+(live?'/online':'/pages')+'-dual.png'});
    const link=page.locator('#handbook');
    assert.ok(await link.isVisible());
    const [ref]=await Promise.all([ctx.waitForEvent('page'),link.click()]);
    await ref.waitForLoadState('domcontentloaded');
    assert.equal(new URL(ref.url()).pathname,new URL(manual,address).pathname);
    assert.ok(await ref.locator('h1').isVisible());
    const version=input('README.md').toString('utf8').match(/网页版 \*\*(\d+\.\d+\.\d+)\*\*/);
    assert.ok(version,'the staged readme must declare its version');
    assert.equal((await ref.locator('header small').innerText()).split('/').at(-1).trim(),version[1]);
    await ref.locator('.role').nth(2).click();
    await ref.check('#spellInvoice');
    assert.match(await ref.locator('#castSummary').innerText(),/中档.*返 2.*余 4/);
    if(await ref.locator('#links53').count()){
      assert.match(await ref.locator('#links53').innerText(),/九件装备/);
      await ref.selectOption('#spellCrab','4');
      assert.match(await ref.locator('#castSummary').innerText(),/还差 1 金.*保留 5 蓝/);
      await ref.selectOption('#spellCoins','4');
      assert.match(await ref.locator('#castSummary').innerText(),/低档.*余 2/);
      console.log('PASS handbook boarding cost and spell tier after four coins');
    }
    await ref.locator('nav button').nth(3).click();
    if(await ref.locator('#rates59').count()){
      const shown=ref.locator('#bars59 button');
      assert.equal(await shown.count(),7);
      assert.match(await shown.first().innerText(),/420 \/ 1,944/);
      await ref.selectOption('#mode59','fixed');
      await ref.selectOption('#route59','532');
      assert.match(await shown.first().innerText(),/1,080 \/ 1,944/);
      await ref.selectOption('#suite59','supply');
      assert.match(await ref.locator('#bars59 button[data-id="flask"]').innerText(),/662 \/ 1,620/);
      await ref.selectOption('#suite59','cargo');
      assert.match(await shown.last().innerText(),/762 \/ 1,620/);
      await ref.selectOption('#suite59','port');
      assert(await ref.locator('#tide59').isDisabled());
      assert.match(await ref.locator('#bars59 button[data-id="7"]').innerText(),/1,223 \/ 1,296/);
      assert.equal(await ref.locator('#policies59 button').count(),7);
      assert.equal(await ref.locator('#honors59>div').count(),9);
      await ref.selectOption('#style59','climb');
      await ref.locator('#round59').fill('11');
      await ref.locator('#policies59 button[data-id="always-aim"]').click();
      assert.match(await ref.locator('#captains59').innerText(),/第 11 局[\s\S]*累计通关率变化/);
      console.log('PASS 0.5.9 opening choices, clear rates and commission pursuit');
    }
    if(await ref.locator('#flags58').count()){
      assert.equal(await ref.locator('#flagsList58 button').count(),4);
      await ref.selectOption('#suite58','long');
      await ref.selectOption('#kit58','1');
      await ref.selectOption('#route58','532');
      assert.match(await ref.locator('#flagsList58 button').first().innerText(),/900 \/ 1,080/);
      await ref.selectOption('#suite58','baseline');
      assert(await ref.locator('#kit58').isDisabled());
      assert.equal(await ref.locator('#flagsList58 button').count(),5);
      assert.match(await ref.locator('#accounts58').innerText(),/62 \/ 108 个港口/);
      console.log('PASS 0.5.8 paid and free orders, career unlocks, and late-route comparison');
    }
    if(await ref.locator('#rates57').count()){
      assert.equal(await ref.locator('#crew57 button').count(),7);
      assert.match(await ref.locator('#crew57 button').first().innerText(),/370 \/ 1,620/);
      await ref.selectOption('#path57','532');
      assert.match(await ref.locator('#crew57 button').first().innerText(),/1,028 \/ 1,620/);
      await ref.selectOption('#replayGate57','30');
      assert.match(await ref.locator('#forkList57 button').first().innerText(),/370 \/ 728/);
      assert.equal(await ref.locator('#seaGrid57 button').count(),16);
      await ref.selectOption('#kitHero57','6');
      assert.equal(await ref.locator('#kitsList57 button').count(),10);
      await ref.selectOption('#account57',{index:3});
      assert.match(await ref.locator('#wallet57').innerText(),/余额中位数 431 灯火/);
      console.log('PASS offline 0.5.7 captain, replay, route, kit and account comparisons');
    }
    assert.equal(await ref.locator('#rates55 .row55').count(),7);
    await ref.selectOption('#first55','5');
    await ref.locator('#sail55 [data-route="522"]').click();
    assert.match(await ref.locator('#verify55').innerText(),/846 \/ 1,080/);
    await ref.selectOption('#routeVersion56','055');
    assert.match(await ref.locator('#verify55').innerText(),/991 \/ 1,080/);
    await ref.selectOption('#routeVersion56','056');
    assert.match(await ref.locator('#change56').innerText(),/13\.43 个百分点/);
    assert.equal(await ref.locator('#manaBody tr').count(),6);
    assert.match(await ref.locator('#manaCaption').innerText(),/50,400/);
    const guide=await ctx.request.get(new URL(manual,address).href,{timeout:navTimeout});
    assert.equal(guide.status(),200);
    assert.equal(sha(await guide.body()),sha(input(manual)),'manual differs');
    assert.equal(await ref.locator('a.play').getAttribute('href'),'index.html');
    const log=await ctx.request.get(new URL(reports,address).href,{timeout:navTimeout});
    assert.equal(log.status(),200);assert.equal(sha(await log.body()),sha(input(reports)),'viewer differs');
    await ref.locator('nav button').nth(2).click();
    await ref.locator('a.report55').click();
    await ref.locator('#demo').click();
    const inline=input(reports).toString('utf8').match(/const demo=utf8\.decode\(bytes\('([a-zA-Z0-9+/=]+)'\)\)/);
    assert.ok(inline,'missing local demonstration CSV');
    const ends=Buffer.from(inline[1],'base64').toString('utf8').trimEnd()
      .split(/\r?\n/).slice(1).map(row=>row.split(',')[2]);
    const count=status=>ends.filter(v=>v==='"'+status+'"').length;
    assert.equal(ends.length,17);
    assert.equal(count('通关')+count('沉没'),15);
    assert.equal(count('放弃'),1);
    assert.equal(count('进行中'),1);
    assert.ok((await ref.locator('#stats').innerText()).includes(count('通关')+' 通关 · '+count('沉没')+' 沉没'));
    const checkpoint=await saved();
    assert.notEqual(checkpoint,prize);
    const dual=await ctx.newPage();
    dual.on('pageerror',err=>errors.push(err.message));
    const direct=await dual.goto(new URL('#dual',address).href,{timeout:navTimeout,waitUntil:'domcontentloaded'});
    assert.equal(direct.status(),200);
    await dual.waitForFunction(()=>document.querySelector('#msg').hidden);
    assert.deepEqual(await dual.locator('canvas').evaluate(c=>[c.width,c.height]),[400,480]);
    assert.equal(await dual.locator('#screen').textContent(),'切换竖屏');
    assert.equal(await dual.evaluate(()=>localStorage.getItem('mistharbor.save.1')),checkpoint);
    await dual.keyboard.press('Tab');
    assert.equal(await dual.locator('canvas').getAttribute('width'),'360');
    assert.equal(await saved(),checkpoint);
    await dual.close();
    await page.setViewportSize({width:360,height:720});
    await page.reload({timeout:navTimeout,waitUntil:'domcontentloaded'});await ready();
    // Exercise import, export and recovery with a synthetic previous-release
    // fixture. Disconnect after boot so all save data stays in this profile.
    await ctx.setOffline(true);
    const legacy=fs.readFileSync('tests/fixtures/v4-night.bin');
    assert.equal(legacy.length,2048);
    await tap(300,567);
    assert.equal((await state())[0],17);
    const [picker]=await Promise.all([page.waitForEvent('filechooser',{timeout:8000}),tap(148,477)]);
    await picker.setFiles({name:'MistHarbor.sav',mimeType:'application/octet-stream',buffer:legacy});
    await page.waitForFunction(()=>game.page()===18);
    assert.equal(await saved(),checkpoint);
    await tap(264,681);
    assert.deepEqual(await state(),[0,2]);
    assert.equal(await saved(),legacy.toString('base64'));
    await tap(300,567);
    const [file]=await Promise.all([page.waitForEvent('download',{timeout:8000}),tap(148,374)]);
    assert.match(file.suggestedFilename(),/^MistHarbor-[0-9]+\.sav$/);
    assert.deepEqual(fs.readFileSync(await file.path()),legacy);
    await tap(148,602);await tap(264,681);
    assert.equal(await saved(),checkpoint);
    // Continue the 3DS fixture in this isolated profile, with networking still disabled.
    // A downgraded cast and a first-cast refund must match the ARM/desktop save.
    const mana=fs.readFileSync('build/mana.sav');
    await tap(300,567);
    const [loadMana]=await Promise.all([page.waitForEvent('filechooser',{timeout:8000}),tap(148,477)]);
    await loadMana.setFiles({name:'MistHarbor.sav',mimeType:'application/octet-stream',buffer:mana});
    await page.waitForFunction(()=>game.page()===18);
    await tap(264,681);
    assert.equal(await saved(),mana.toString('base64'));
    await page.keyboard.press('Enter');
    assert.deepEqual(await state(),[4,2]);
    await page.keyboard.press('l');
    await page.mouse.move(35,339);await page.mouse.down();
    for(const x of [93,151,209,151])await page.mouse.move(x,339);
    await page.screenshot({path:target+(live?'/online':'/pages')+'-mana.png'});
    assert.equal(await saved(),mana.toString('base64'));
    await page.mouse.up();
    assert.deepEqual(Buffer.from(await saved(),'base64'),fs.readFileSync('build/cast.sav'));
    assert.deepEqual(errors,[]);
    console.log('PASS v6 import, L, high to middle tier, after-cast refund and exact checkpoint');
    console.log('PASS previous Black Tide save, local import/export and rollback with network disconnected');
    console.log('PASS',address,'all three files match, new touch voyage, first victory, saved reward after reload, toolbar and direct #dual with shared progress, companion manual');
  } finally {
    if(browser)await browser.close();
    if(server)server.close();
  }
})().catch(e=>{console.error(e);process.exitCode=1;});
