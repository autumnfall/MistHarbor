'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const {pathToFileURL}=require('node:url');
let chromium;
try{({chromium}=require('playwright'));}
catch{({chromium}=require('node:module').createRequire(process.execPath)('playwright'));}
const url=pathToFileURL(path.resolve(process.argv[2]||'exports/MistHarbor-Logbook.html')).href;
const dir='build/records-test';
fs.mkdirSync(dir,{recursive:true});
const csv=fs.readFileSync('build/voyages.csv');
const file=(buffer,name='synthetic.csv')=>({name,mimeType:'text/csv',buffer:Buffer.from(buffer)});
(async()=>{
  const exe=process.env.CHROME||'C:/Program Files/Google/Chrome/Application/chrome.exe';
  const browser=await chromium.launch({executablePath:fs.existsSync(exe)?exe:undefined,headless:true,args:['--mute-audio']});
  try{
    const ctx=await browser.newContext({offline:true,acceptDownloads:true});
    const errors=[];
    ctx.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url());});
    const p=await ctx.newPage();
    p.setDefaultTimeout(6000);
    p.on('pageerror',e=>errors.push(e.message));
    p.on('console',m=>{if(m.type()==='error')errors.push(m.text().slice(0,150));});
    await p.goto(url);
    const text=sel=>p.locator(sel).innerText();
    const click=id=>p.locator('#'+id).click();
    const add=async files=>{
      await p.locator('#files').setInputFiles(files);
      await p.waitForFunction(()=>!document.querySelector('#add').disabled);
      assert.deepEqual(errors,[]);
      return text('#status');
    };
    const download=async()=>{
      const [d]=await Promise.all([p.waitForEvent('download'),click('export')]);
      assert.match(d.suggestedFilename(),/^MistHarbor-(sample|merged)-\d+\.csv$/);
      await d.saveAs(dir+'/verify.csv');return fs.readFileSync(dir+'/verify.csv');
    };
    const snap=async name=>{
      const width=await p.evaluate(()=>[document.documentElement.scrollWidth,innerWidth]);
      assert(width[0]<=width[1],name+' overflows '+width);
      await p.screenshot({path:dir+'/'+name+'.png',fullPage:true});
    };
    // Count sea two directly from the native example, independently of
    // the browser parser. Numeric cells contain no quoting or separators.
    const example=fs.readFileSync('build/example.csv','utf8').trimEnd().split('\r\n').slice(1).map(line=>line.split(','));
    const deliveries=example.reduce((n,r)=>n+(+r[63])+(+r[68])+(+r[73]),0);
    const flags=example.filter(r=>+r[59]).length,lights=example.reduce((n,r)=>n+(+r[59]),0);
    const sample=example.filter(r=>['"通关"','"沉没"'].includes(r[2]));
    const won=sample.filter(r=>r[2]==='"通关"').length;
    assert.equal(sample.length,15);
    assert(won>0 && won<sample.length && flags && lights && deliveries);
    assert.equal(new Set(sample.map(r=>r[75])).size,9);
    const here=sample.filter(r=>+r[5]>=11);
    const encounters=here.filter(r=>+r[5]>=20);
    const fewest=Math.min(...encounters.map(r=>+r[24]));
    const group=encounters.filter(r=>+r[24]===fewest),n=group.length;
    const avg=f=>(group.map(f).reduce((a,b)=>a+b,0)/n).toFixed(1);
    const risk=[String(fewest),String(n),avg(r=>r[27]-r[30]),avg(r=>+r[30]),
      group.filter(r=>+r[5]===20).length+' / '+n,avg(r=>r[50]===r[51]?100:0)+'%'];
    assert(n>0 && here.length>encounters.length);
    for(const width of [320,390,1120]){
      await p.setViewportSize({width,height:840});await snap(width+'-empty');
      await click('demo');
      assert((await text('#stats')).includes((100*won/sample.length).toFixed(1)+'%'));
      assert((await text('#stats')).includes(won+' 通关 · '+(sample.length-won)+' 沉没'));
      assert.match(await text('#stats'),/1 放弃 · 1 在途/);
      await p.locator('#ordersPanel > summary').click();
      assert((await text('#orderStats')).includes('交付 '+deliveries+' 项'));
      assert((await text('#orderStats')).includes('升旗支出 '+lights+' 灯火'));
      assert.equal(await p.locator('#bySkill tbody tr').count(),9);
      await p.selectOption('#skill','引火连射');
      const selected=example.filter(r=>r[75]==='"引火连射"').length;
      assert((await text('#range')).includes(selected+' / 17'));
      assert.match(await text('#detail'),/主动 · 引火连射/);
      assert.equal(await p.locator('#bySkill tbody tr').count(),1);
      await click('all');
      await p.selectOption('#mission','flag');
      assert((await text('#range')).includes(flags+' / 17'));
      await click('all');
      await p.locator('#routes > summary').click();
      await p.selectOption('#level','16');
      assert.match(await text('#range'),/17 \/ 17/);
      await p.selectOption('#supply','预支薪金');
      assert.match(await text('#range'),/6 \/ 17/);
      await p.selectOption('#level','0');
      assert.match(await text('#range'),/0 \/ 17/);
      await click('all');
      await p.selectOption('#seaIndex','1');
      assert((await text('#routeNote')).startsWith('进入本海 '+here.length+' 局，途中沉没 '+(here.length-encounters.length)+' 局'));
      assert.deepEqual(await p.locator('#dangerPath tbody tr').first().locator('td').allTextContents(),risk);
      await snap(width+'-example');
      assert.match(await text('#defense'),/落锚化解率/);
      assert.match(await text('#defense'),/15 局有明细/);
      assert.match(await text('#defense'),/夜袭击退率/);
      assert.match(await text('#defense'),/满血迎战终王/);
      await click('next');assert.match(await text('#detail'),/471885/);
      await click('next');assert.match(await text('#detail'),/220213/);
      await click('prev');await click('prev');
      await p.selectOption('#hero','铁卫');await p.selectOption('#trial','7');
      assert.match(await text('#range'),/0 \/ 17/);
      await click('all');
      assert.match(await add('build/logbook.sav'),/已读取 1/);
      assert.match(await text('#stats'),/50\.0%/);
      assert.match(await text('#stats'),/1 通关 · 1 沉没/);
      assert.match(await text('#source'),/v13/);
      assert.match(await text('#detail'),/蓄电池/);
      assert.match(await text('#summary'),/4 局/);
      assert.deepEqual(await download(),csv);
      await p.locator('#harbor > summary').click();
      await p.locator('.relics > summary').first().click();
      assert.equal(await p.locator('.relics tbody tr').count(),18);
      await p.locator('#list button').last().click();
      assert.match(await text('#detail'),/贯穿弹头/);
      assert.match(await text('#detail'),/穿透伤害/);
      await snap(width+'-real');
      assert.match(await add(['build/voyages.csv','build/journal.sav']),/已读取 2/);
      assert.match(await text('#summary'),/7 条重复/);
      assert.match(await text('#summary'),/4 局/);
      assert.deepEqual(await download(),csv);
      await click('reset');assert.equal(await p.locator('#career').isVisible(),false);
    }
    for(const width of [320,390,1120]){
      await p.setViewportSize({width,height:840});
      await add('build/folio.sav');
      await p.locator('#harbor').evaluate(e=>e.open=true);
      await p.locator('.relics > summary').nth(1).click();
      assert.match(await text('#profile'),/已解锁 1\/18/);
      assert.match(await text('#profile'),/三印齐备 1\/18/);
      assert.match(await text('#profile'),/可解锁 1 件/);
      assert.match(await text('#careerStats'),/港口 4 \/ 16 级/);
      assert.equal(await p.locator('.relics [aria-label*="已点亮"]').count(),7);
      await snap(width+'-folio');
      await add('build/claim.sav');
      assert.match(await text('#profile'),/已解锁 2\/18/);
      assert.match(await text('#detail'),/预领 · 撞角/);
      assert.match(await text('#detail'),/首胜改领战备/);
      assert.match(await text('#detail'),/首领战开局 \+3 蓝/);
      await p.selectOption('#level','partial');await p.selectOption('#supply','*');
      assert.match(await text('#range'),/1 \/ 2/);
      await p.selectOption('#supply','撞角');assert.match(await text('#range'),/1 \/ 2/);
      assert.deepEqual(await download(),fs.readFileSync('build/claim.csv'));
      await add('tests/fixtures/v9-logbook.bin');
      assert.match(await text('#source'),/v9/);
      assert.match(await text('#coverage'),/已有分项 3 局/);
      await click('reset');
    }
    for(const width of [320,390,1120]){
      await p.setViewportSize({width,height:840});
      await add('build/commission.sav');
      await p.locator('#harbor').evaluate(e=>e.open=true);
      await p.locator('.honors > summary').nth(1).click();
      assert.match(await text('#profile'),/委托印记 2\/27/);
      assert.match(await text('#profile'),/重钳克星/);
      assert.equal(await p.locator('.honors tbody tr').count(),9);
      assert.equal(await p.locator('.honors [aria-label*="已集印"]').count(),2);
      await p.locator('#ordersPanel > summary').click();
      assert.match(await text('#orderStats'),/新印 1 枚/);
      assert.match(await text('#detail'),/碎甲旗/);
      assert.match(await text('#detail'),/3 \/ 3/);
      assert.match(await text('#detail'),/交付 \+3 灯火/);
      await snap(width+'-orders');
      await click('reset');
      // A newer payment or sign on the same turn must supersede the preview.
      for(const pair of [['cash','debit'],['debit','cash'],['lighthouse','flag'],['flag','lighthouse']]){
        await add(pair.map(n=>'build/'+n+'.sav'));
        assert.match(await text('#summary'),/1 条重复/);
        if(pair.includes('flag')){
          assert.match(await text('#detail'),/升旗 18 灯火/);
          await p.selectOption('#mission','破甲');
          assert.match(await text('#range'),/1 \/ 1/);
        }else{
          assert.match(await text('#detail'),/舰队降档 1 笔/);
          assert.match(await text('#detail'),/海险失效 1 笔/);
        }
        await click('reset');
      }
      await add(['build/powder.sav','build/claim.sav','build/free.sav']);
      await p.selectOption('#mission','plain');
      assert.match(await text('#range'),/1 \/ 3/);
      await click('all');
      await p.selectOption('#prize','火药');
      assert.match(await text('#range'),/1 \/ 3/);
      assert.match(await text('#detail'),/首胜 · 火药 · 每场首领战首段炮伤 \+6/);
      await add('tests/fixtures/v11-powder.bin');
      await p.selectOption('#edition','0.5.8');await p.selectOption('#prize','火药');
      assert.match(await text('#detail'),/首胜 · 火药 · 下战首段炮伤 \+6/);
      await click('reset');
      await add(['build/held.sav','tests/fixtures/v12-held.bin','tests/fixtures/v11-held.bin']);
      await p.selectOption('#edition','0.5.8');
      assert.match(await text('#detail'),/留 3 蓝[\s\S]+成功不耗蓝/);
      assert.doesNotMatch(await text('#detail'),/每蟹供甲|共耗/);
      await p.selectOption('#edition','0.5.9');
      assert.match(await text('#detail'),/夜袭 \+26[\s\S]+留 6 蓝[\s\S]+成功耗 3 蓝[\s\S]+每蟹供甲 6/);
      assert.match(await text('#detail'),/击退共耗 3 蓝/);
      assert.equal(await p.locator('#charts').isVisible(),false);
      await p.selectOption('#edition','0.6.0');
      assert.match(await text('#detail'),/击退共耗 3 蓝/);
      assert.match(await text('#detail'),/主动 · /);
      await click('reset');
      await add('build/spent.sav');
      assert.match(await text('#detail'),/击退 0 次，未击退 1 次。击退共耗 0 蓝/);
      await click('reset');
      await add('build/raid.sav');
      await p.locator('#routes > summary').click();
      assert.equal(await p.locator('#nightRisk').isVisible(),false);
      await p.selectOption('#seaIndex','2');
      assert.equal(await p.locator('#nightRisk').isVisible(),true);
      assert.match(await text('#nightGroups'),/黑潮[\s\S]+留 6 蓝[\s\S]+2 \/ 2[\s\S]+共耗 6 蓝[\s\S]+0 \/ 1/);
      await snap(width+'-night');
      await click('reset');
    }
    const convoy=fs.readFileSync('build/convoy-voyages.csv');
    assert.equal(convoy.toString().split('\r\n')[0].split(',').length,75);
    await add(['tests/fixtures/v12-logbook.bin','build/convoy-voyages.csv']);
    assert.match(await text('#source'),/v12/);
    assert.deepEqual(await download(),convoy);
    assert.equal(await p.locator('#skillLabel').isVisible(),false);
    await click('reset');
    const folio=fs.readFileSync('build/folio-voyages.csv');
    assert.equal(folio.toString().split('\r\n')[0].split(',').length,56);
    assert.match(await add(['tests/fixtures/v10-logbook.bin','build/folio-voyages.csv']),/已读取 2/);
    assert.deepEqual(await download(),folio);
    assert.equal(await p.locator('#decisions').isVisible(),false);
    assert.match(await text('#source'),/v10/);
    await click('reset');
    const anchored=fs.readFileSync('build/anchor-voyages.csv');
    assert.equal(anchored.toString().split('\r\n')[0].split(',').length,48);
    assert.match(await add(['tests/fixtures/v9-logbook.bin','build/anchor-voyages.csv']),/已读取 2/);
    assert.deepEqual(await download(),anchored);
    assert.doesNotMatch(await text('#defense'),/夜袭/);
    await click('reset');
    assert.match(await add(['build/raid.sav','build/raid.csv']),/已读取 2/);
    assert.match(await text('#detail'),/击退夜袭 2 ?\/ ?2/);
    assert.match(await text('#defense'),/满血迎战终王[\s\S]+1 \/ 1 次入场/);
    assert.deepEqual(await download(),fs.readFileSync('build/raid.csv'));
    await click('reset');
    const legacy=fs.readFileSync('build/legacy-voyages.csv');
    assert.match(await add(['tests/fixtures/v8-logbook.bin','build/legacy-voyages.csv']),/已读取 2/);
    assert.deepEqual(await download(),legacy);
    assert.match(await text('#source'),/v8/);
    assert.match(await text('#detail'),/0\.5\.5/);
    assert.equal(await p.locator('#defense').isVisible(),false);
    await add(['tests/fixtures/v9-logbook.bin','build/anchor-voyages.csv']);
    assert.match(await text('#source'),/v9/);
    await add('tests/fixtures/v10-logbook.bin');
    assert.match(await text('#source'),/v10/);
    await add(['tests/fixtures/v11-logbook.bin','build/task-voyages.csv']);
    assert.match(await text('#source'),/v11/);
    await add(['tests/fixtures/v12-logbook.bin','build/convoy-voyages.csv']);
    await add('build/logbook.sav');
    assert.match(await text('#source'),/v13/);
    // The same artificial seeds under different rules remain distinct.
    assert.match(await text('#summary'),/24 局/);
    assert.match(await text('#hint'),/混合多个版本/);
    for(const edition of ['0.5.5','0.5.6','0.5.7','0.5.8','0.5.9','0.6.0']){
      await p.selectOption('#edition',edition);
      assert.match(await text('#range'),/4 \/ 24/);
      assert.equal(await p.locator('#defense').isVisible(),edition!=='0.5.5');
    }
    const both=await download();assert.equal(both.toString('utf8').trimEnd().split('\r\n').length,25);
    await click('reset');
    await add(file(both));await add(['tests/fixtures/v8-logbook.bin','build/voyages.csv']);
    assert.match(await text('#summary'),/8 条重复/);
    assert.deepEqual(await download(),both);
    await click('reset');
    const lifetimeDownload=async()=>{
      const [d]=await Promise.all([p.waitForEvent('download'),click('exportCareer')]);
      assert.match(d.suggestedFilename(),/^MistHarbor-career-\d+\.csv$/);
      const path=dir+'/career.csv';
      await d.saveAs(path);
      return fs.readFileSync(path,'utf8');
    };
    for(const width of [320,390,1120]){
      await p.setViewportSize({width,height:840});
      await add(['build/career.sav','build/career.sav','build/logbook.sav']);
      assert.match(await text('#source'),/v13/);
      assert.match(await text('#coverage'),/已有分项 45 局 · 旧档无明细 11 局/);
      assert.equal(await p.locator('#lifetimeTable tbody tr').count(),9);
      await p.selectOption('#tide','涨潮');
      const saved=await lifetimeDownload();
      const counts=saved.trim().split('\r\n');
      assert.equal(counts.length,10);
      assert.match(counts[0],/累计结算,累计通关,旧档无明细/);
      assert.equal(counts[1],'v13,56,24,11,平潮,炮手,3,1,1,4,75.0%');
      assert.equal(counts[8],'v13,56,24,11,黑潮,铁卫,2,2,1,4,50.0%');
      assert.equal(counts[9],'v13,56,24,11,黑潮,私掠者,1,3,1,4,25.0%');
      await p.locator('#career').screenshot({path:dir+'/'+width+'-career.png'});
      assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await click('reset');await add(['build/logbook.sav','build/career.sav']);
      assert.equal(await lifetimeDownload(),saved);
      await click('reset');await add('build/voyages.csv');
      assert.equal(await p.locator('#lifetime').isVisible(),false);
      await click('reset');
    }
    console.log('PASS nine career groups, 45 measured after rollover, 11 unknown, order-independent duplicate backups, standalone CSV');
    const fixtures=fs.readdirSync('tests/fixtures').filter(s=>/^v[1-9].*\.bin$/.test(s)).map(s=>'tests/fixtures/'+s);
    for(const f of [...fixtures,'build/academy.sav','build/trained.sav','build/web-end.sav','build/journal.sav','build/mana.sav']){
      assert.match(await add(f),/已读取 1/,f+' · '+await text('#status'));
      if(f.endsWith('mana.sav')){
        assert.match(await text('#detail'),/旧档快照/);
        assert.match(await text('#hint'),/暂不计算/);
        assert.match(await text('#coverage'),/已有分项 0 局/);
        assert.equal(await p.locator('#lifetimeTable').isVisible(),false);
        assert.match((await lifetimeDownload()).split('\r\n')[1],/平潮,炮手,,,,,$/);
        await snap('legacy');
      }
      await click('reset');
    }
    // In-progress backups may arrive before or after settlement. Never
    // pick a winner when two reloads give contradictory terminal states.
    const [header,current,retreat,sunk,cleared]=csv.toString('utf8').split('\r\n');
    const partial=retreat.replace('"放弃"','"进行中"');
    for(const [a,b] of [[partial,retreat],[retreat,partial]]){
      await add(file([header,a,b].join('\n')));
      assert.match(await text('#summary'),/1 局/);
      assert.match(await text('#detail'),/放弃/);
      await click('reset');
    }
    await add(file([header,cleared,cleared.replace('"通关"','"放弃"'),sunk].join('\n')));
    assert.match(await text('#summary'),/冲突，排除 1 局/);
    assert.match(await text('#stats'),/0 通关 · 1 沉没/);
    assert.equal((await download()).toString('utf8'),header+'\r\n'+sunk+'\r\n');
    await click('reset');
    const broken=fs.readFileSync('build/logbook.sav');broken[140]^=16;
    const tamper=(row,i,value)=>{
      const split=row.split(',');assert.equal(split.length,76);
      split[i]=value;return file(header+'\n'+split.join(','));
    };
    await add(file([header,current,current.replace('"舷侧齐射"','"压制齐射"')].join('\n')));
    assert.match(await text('#summary'),/2 局可用/);
    await click('reset');
    const badFiles=[tamper(sunk,75,'""'),tamper(sunk,75,'"夹击令"'),tamper(sunk,75,'"未知"'),
      tamper(current,47,'"0.5.9"'),tamper(sunk,56,'"盾板"'),tamper(sunk,57,1),tamper(sunk,58,1),tamper(sunk,59,18),
      tamper(sunk,60,'"未登记"'),tamper(sunk,61,1),tamper(sunk,62,1),tamper(sunk,63,1),tamper(sunk,64,1),
      tamper(sunk,66,0),tamper(cleared,73,1),tamper(current,47,'"0.5.7"'),tamper(sunk,45,255),tamper(sunk,41,1),tamper(sunk,43,1),
      tamper(sunk,38,0),tamper(sunk,47,'"0.5.5"'),tamper(sunk,47,'"unknown"'),
      tamper(cleared,29,''),tamper(cleared,48,0),tamper(cleared,49,31),tamper(cleared,55,255),tamper(sunk,54,1),tamper(current,8,'"撞角"'),tamper(current,8,'"贯穿弹头"'),tamper(current,8,'"未知"'),
      tamper(current,44,0),tamper(current,42,2),tamper(current,38,''),
      file(broken,'broken.sav'),file(broken.slice(0,2047),'short.sav'),file('a,b,c'),
      file(header+'\n'+current+'\n'+sunk.replace('"裂潮兽"','"=1+2"')),
      file(header+'\n'+current.replace('"蓄电池"','"unclosed')),
      file(header+'\n'+current.replace('434,','-1,'))];
    for(const bad of badFiles){
      assert.match(await add(bad),/跳过 1/);
      assert.equal(await p.locator('#career').isVisible(),false);
    }
    const hostile=current.replace('"裂潮兽"','"<svg onload=alert(1)>"');
    await add(file(header+'\n'+hostile));assert.equal(await p.locator('#detail svg').count(),0);
    assert.match(await text('#detail'),/<svg/);
    await click('reset');
    await p.evaluate(content=>{
      const dt=new DataTransfer();
      dt.items.add(new File([content],'drop.csv',{type:'text/csv'}));
      window.dispatchEvent(new DragEvent('drop',{dataTransfer:dt}));
    },csv.toString('utf8'));
    await p.waitForFunction(()=>!document.querySelector('#results').hidden);
    assert.deepEqual(await download(),csv);
    assert.equal(await p.evaluate(()=>localStorage.length+sessionStorage.length),0);
    await p.reload();assert.equal(await p.locator('#results').isVisible(),false);
    assert.deepEqual(errors,[]);
    console.log('PASS offline log viewer on 320, 390, 1120px, v1–13, '+fixtures.length+' old fixtures, exact CSV round trip, drag, deduplication, filters, conflicting endings, damaged inputs, no network or persistent storage');
  }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
