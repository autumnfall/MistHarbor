// Run from the repository root after make web. Uses a temporary, offline browser profile.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
let chromium;
try {({chromium}=require('playwright'));}
catch {({chromium}=require('node:module').createRequire(process.execPath)('playwright'));}
const url=pathToFileURL(path.resolve(process.argv[2]||'exports/MistHarbor.html')).href;
const dir='build/web-test';
const key='mistharbor.save.1';
fs.mkdirSync(dir,{recursive:true});
(async()=>{
  const installed=process.env.CHROME || 'C:/Program Files/Google/Chrome/Application/chrome.exe';
  const browser=await chromium.launch({
    executablePath:fs.existsSync(installed)?installed:undefined,headless:true,args:['--mute-audio']
  });
  try{
    const context=await browser.newContext({viewport:{width:360,height:720},hasTouch:true,offline:true});
    const page=await context.newPage(),errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.on('console',m=>{if(m.type()==='error')errors.push(m.text());});
    page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push('remote resource '+r.url());});
    await page.addInitScript(()=>{
      const original=WebAssembly.instantiate;
      window.played=[];
      const start=AudioBufferSourceNode.prototype.start;
      AudioBufferSourceNode.prototype.start=function(...args){
        played.push([this.buffer.sampleRate,this.buffer.length,this.loop]);
        return start.apply(this,args);
      };
      WebAssembly.instantiate=async (...args)=>{
        const result=await original(...args);
        window.game=result.instance.exports;
        return result;
      };
    });
    const shot=name=>page.screenshot({path:dir+'/'+name+'.png'});
    const state=()=>page.evaluate(()=>[game.page(),game.stage()]);
    const slot=()=>page.evaluate(k=>localStorage.getItem(k),key);
    const ready=()=>page.waitForFunction(()=>window.game && document.querySelector('#msg').hidden,null,{timeout:8500});
    const click=(x,y)=>page.mouse.click(x,y);
    const press=k=>page.keyboard.press(k);
    const pos=n=>[35+58*(n%6),339+58*Math.floor(n/6)];
    const drag=async cells=>{
      await page.mouse.move(...pos(cells[0]));
      await page.mouse.down();
      for(const n of cells.slice(1))await page.mouse.move(...pos(n),{steps:1});
    };
    const checkShield=async (expected,max=32)=> {
      const pixels=await page.evaluate(()=>{
        const c=document.querySelector('canvas');
        const data=c.getContext('2d').getImageData(0,100,178,124).data;
        let longest=0;
        for(let row=0;row<124;++row){
          let fill=0;
          for(let x=0;x<178;++x) {
            const p=(row*178+x)*4;
            if(data[p]===69 && data[p+1]===159 && data[p+2]===255)++fill;
          }
          longest=Math.max(fill,longest);
        }
        return longest;
      });
      assert.equal(pixels,Math.floor(expected*154/max));
    };
    await page.goto(url);
    await ready();
    await shot('home');
    assert.deepEqual(await state(),[0,0]);
    for(let i=0;i<3;++i) {
      await click(180,447);
      await click(150,372+113*i);
      await click(290,684);
      assert.deepEqual(await state(),[4,2]);
      const tails=[[35],[15,22,23,17],[8,10,16]];
      await drag([18,12,14,...tails[i]]);
      await shot('preview-'+i);
      if(i===2)await checkShield(4);
      if(i===1){
        await checkShield(8);
        await page.mouse.move(...pos(23));await checkShield(6);
        await page.mouse.move(...pos(17));await checkShield(8);
      }
      await page.mouse.up();
      assert.deepEqual(await state(),[8,i?2:3]);
      await shot('drill-'+i);
      await click(264,682);
      assert.deepEqual(await state(),[15,i?2:3]);
      await shot('report-'+i);
      if(i===1)await click(206,682);else await press('y');
      assert.deepEqual(await state(),[22,i?2:3]);
      await press('Enter');await press('ArrowRight');await press('ArrowRight');
      await shot('replay-incoming-'+i);
      await click(220,682);await press('ArrowRight');
      await shot('replay-summary-'+i);
      await press('x');await press('ArrowRight');await press('ArrowLeft');
      await click(302,682);assert.deepEqual(await state(),[15,i?2:3]);
      await press('Escape');
      assert.deepEqual(await state(),[8,i?2:3]);
      await press('Escape');
      assert.equal(await slot(),null);
    }
    // Step through all three lessons with separate taps, a sparse swipe, undo,
    // and the controller controls. No hint, trace or exercise should save.
    await click(180,447);await click(180,592);await click(314,683);
    await click(133,683);
    await checkShield(4);await shot('follow');
    await drag([18,12,14]);await page.mouse.up();
    await checkShield(4);await shot('follow-crab');
    await click(38,682);assert.deepEqual(await state(),[4,2]);
    for(let i of [8,9,10,16])await page.touchscreen.tap(...pos(i));
    await click(151,682);await click(99,682);
    await checkShield(4);await shot('follow-ready');await click(43,682);
    assert.deepEqual(await state(),[8,2]);
    await press('y');await press('x');await press('ArrowDown');
    for(let k=0;k<10;++k)await press('y');
    await shot('follow-long');await press('Enter');
    assert.deepEqual(await state(),[8,2]);
    await click(256,474);await press('x');await shot('follow-danger');
    await press('y');await press('x');await press('ArrowDown');
    await checkShield(10);
    for(let i of [7,8,13,14,9,2,3,4,10,15])await page.touchscreen.tap(...pos(i));
    await shot('follow-alive');await click(43,684);
    assert.deepEqual(await state(),[8,2]);await shot('follow-survived');
    await press('Escape');assert.equal(await slot(),null);
    // Select the locked Black Tide from the title, inspect it and win the
    // full-strength drill. The separate campaign has no saves or awards.
    await press('x');await press('ArrowUp');
    assert.deepEqual(await state(),[21,0]);await shot('locked-sea');
    await press('Enter');assert.deepEqual(await state(),[21,0]);
    await press('y');assert.deepEqual(await state(),[16,2]);
    await press('Enter');await shot('eclipse');
    for(let round=0;round<7;++round) {
      assert.deepEqual(await state(),[4,2]);
      await press('x');await press('Enter');
    }
    assert.deepEqual(await state(),[8,8]);await shot('black-won');
    await press('Escape');await click(150,635);
    assert.deepEqual(await state(),[21,0]);
    await click(144,595);await click(300,686);
    assert.deepEqual(await state(),[21,0]);await press('Escape');
    assert.equal(await slot(),null);
    // The locked campaign stays locked even after winning a high-tide drill.
    await click(180,447);await press('x');
    assert.deepEqual(await state(),[16,2]);
    await shot('opponents');
    await press('ArrowDown');await press('ArrowDown');await press('ArrowRight');
    await press('x');await shot('duel-tide');
    await press('y');assert.deepEqual(await state(),[6,2]);
    await press('x');await shot('try-cannon');
    for(const name of ['guard','gold','default']) {
      await click(220,682);await shot('try-'+name);
      assert.deepEqual(await state(),[6,2]);assert.equal(await slot(),null);
    }
    await press('Escape');await press('Enter');
    for(let round=0;round<15 && (await state())[0]===4;++round) {
      assert.deepEqual(await state(),[4,2]);
      await press('x');await press('Enter');
    }
    assert.deepEqual(await state(),[8,8]);
    await shot('duel-won');await press('x');
    assert.deepEqual(await state(),[15,8]);
    await press('Escape');await press('Enter');
    assert.deepEqual(await state(),[4,2]);
    await press('p');await click(147,553);
    assert.deepEqual(await state(),[0,0]);
    assert.equal(await slot(),null);
    // Practise a full second page of rivals, using both the page button and the D-pad.
    for(let n=0;n<7;n++){
      await click(180,447);await click(160,480);await press('x');
      await click(110,683);
      assert.deepEqual(await state(),[16,2]);
      if(!n)await shot('rivals');
      if(n&1)await press('ArrowRight');
      for(let i=0;i<Math.floor(n/2);++i)await press('ArrowDown');
      await click(313,683);
      assert.deepEqual(await state(),[4,2]);
      await shot('rival-'+n);
      await press('x');await press('Enter');
      assert.deepEqual(await state(),[4,2]);
      await press('x');await shot('rival-answer-'+n);
      await press('p');await click(148,553);
      assert.deepEqual(await state(),[0,0]);
      assert.equal(await slot(),null);
    }
    // The last card is a practice-only draw with replacement after fourteen names.
    await click(180,447);await click(160,480);await press('x');
    await press('ArrowLeft');await shot('draw1');
    await press('f');await shot('draw2');await click(260,600);await shot('draw3');
    assert.deepEqual(await state(),[16,2]);
    await press('Enter');assert.deepEqual(await state(),[4,2]);
    await press('p');await click(148,553);
    assert.deepEqual(await state(),[0,0]);assert.equal(await slot(),null);
    // An actual four-shield bite response, including the third-tile prompt.
    await click(180,447);await click(160,480);await press('x');
    await click(89,610);await click(302,682);
    assert.deepEqual(await state(),[4,2]);
    await shot('bite');
    await checkShield(4,41);
    // Crab inspection is a ghost, and selecting a row only changes the forecast.
    await page.touchscreen.tap(...pos(7));await shot('study');
    await checkShield(4,41);await press('Escape');
    await press('x');await checkShield(4,41);
    await click(97,683);await shot('plans');
    await click(152,540);await checkShield(4,41);
    await click(252,683);await shot('attack');await checkShield(4,41);
    await press('ArrowLeft');await checkShield(19,41);
    await press('y');await press('ArrowDown');await checkShield(4,41);
    await press('Escape');await checkShield(19,41);
    await press('Escape');await checkShield(4,41);
    assert.equal(await slot(),null);
    await drag([20,26,21]);await checkShield(13,41);await shot('bite-three');
    await page.mouse.move(...pos(28));await checkShield(15,41);await shot('bite-four');
    await page.mouse.up();await press('p');await press('x');
    assert.deepEqual(await state(),[15,2]);
    await shot('bite-check');
    await press('Escape');await click(148,553);
    assert.deepEqual(await state(),[0,0]);
    assert.equal(await slot(),null);
    await page.touchscreen.tap(180,374);
    await page.touchscreen.tap(290,683);
    assert.deepEqual(await state(),[4,1]);
    await shot('fork');await page.touchscreen.tap(128,408);
    assert.deepEqual(await state(),[4,2]);
    await checkShield(0);
    const fresh=await slot();
    assert.equal(Buffer.from(fresh,'base64').length,2048);
    await page.touchscreen.tap(...pos(14));await shot('study-real');
    await press('Escape');assert.equal(await slot(),fresh);
    await drag([18,12,13]);
    await page.mouse.move(pos(14)[0]-28,pos(14)[1]);await page.mouse.up();
    assert.equal(await slot(),fresh);
    await drag([18,12,14,21]);
    await page.mouse.up();
    assert.equal(await slot(),fresh);
    await drag([18,12,13,14,21,28,35]);
    await page.mouse.move(-2,100);await page.mouse.up();
    assert.equal(await slot(),fresh);
    await drag([18,12,14,35]);
    await page.mouse.up();
    assert.deepEqual(await state(),[4,3]);
    const prize=await slot();
    assert.notEqual(prize,fresh);
    await page.reload();await ready();await press('Enter');
    assert.deepEqual(await state(),[4,3]);
    await press('Enter');
    assert.deepEqual(await state(),[4,1]);
    await press('Tab');
    await page.setViewportSize({width:400,height:480});
    await shot('dual-map');
    await click(126,310);
    const live=await state();
    assert.ok([5,2].includes(live[1]));
    await press('p');assert.equal((await state())[0],5);
    await press('Escape');assert.deepEqual(await state(),live);
    const backup=await page.evaluate(k=>{const b=localStorage.getItem(k+'.bak');localStorage.setItem(k,'corrupt');return b;},key);
    await page.reload();
    await page.waitForFunction(()=>window.game && document.querySelector('#msg').textContent.includes('备用'));
    await press('Enter');
    assert.deepEqual(await state(),[4,1]);
    await press('Enter');
    assert.equal(await page.evaluate(k=>localStorage.getItem(k+'.bak'),key),backup);
    // Start new deterministic voyages in this disposable profile. Only the RNG
    // seed is set directly. All gameplay and port purchases use real input.
    const records=async()=>{
      const bytes=Buffer.from(await slot(),'base64');
      assert.equal(bytes.length,2048);
      assert.ok([3,5,6,7,8,9,10,11,12,13].includes(bytes.readUInt32LE(4)));
      return Array.from({length:6},(_,i)=>bytes.readUInt32LE(16+4*i));
    };
    const resume=async()=>{
      await page.reload();await ready();await press('Enter');
    };
    // Import an actual v1 file from before the rules upgrade. A cancelled or
    // repeated light purchase must not alter the account or reroll any cards.
    const previous=fs.readFileSync('tests/fixtures/v1-prize.bin').toString('base64');
    await page.evaluate(([k,s])=>localStorage.setItem(k,s),[key,previous]);
    await page.setViewportSize({width:360,height:720});
    await resume();
    assert.deepEqual(await state(),[4,3]);
    assert.equal(await slot(),previous);
    await click(69,682);
    const paid=await slot();
    assert.notEqual(paid,previous);
    assert.equal((await records())[0],13);
    await click(180,682);
    assert.deepEqual(await state(),[11,3]);
    await shot('lamp');
    await press('Escape');
    assert.equal(await slot(),paid);
    await click(180,682);await click(270,535);
    assert.deepEqual(await state(),[4,3]);
    const refreshed=await slot();
    assert.equal((await records())[0],12);
    await resume();await click(180,682);
    assert.equal(await slot(),refreshed);
    assert.deepEqual(await state(),[4,3]);
    const voyage=async()=>{
      const bytes=Buffer.from(await slot(),'base64');
      const start=16+60;
      return {day:bytes.readInt32LE(start+24),hp:bytes.readInt32LE(start+28),max:bytes.readInt32LE(start+32)};
    };
    // build/file_test --reference <seed> includes first set rewards. Seed 48950
    // also completes the full 30-stop ARM save comparison.
    const journeys=[
      [5,23,38,33,0,0,157,0],
      [13,20,41,28,0,0,128,0],
      [3,30,51,80,1,34,167,0],
      [27,30,55,74,1,37,132,0],
      [25,30,52,76,1,41,97,0],
      [4,25,42,30,0,0,121,0],
      [10,30,42,54,1,15,132,2],
      [21,30,40,67,1,41,147,0],
      [1,30,41,43,0,0,130,0],
      [50,30,45,79,1,34,153,0]
    ];
    for(const [seed,last,total,income,won,hull,coins,free=0] of journeys){
      await page.evaluate(k=>{localStorage.removeItem(k);localStorage.removeItem(k+'.bak');},key);
      await page.setViewportSize({width:360,height:720});
      await page.reload();await ready();
      await page.evaluate(s=>game.boot(s),979*seed);
      await press('Enter');await press('p');
      let turns=0,ports=0,stops=0,duel=0;
      for(let i=0;i<400;++i){
        const [where,stage]=await state();
        assert.equal(where,4);
        if(stage===8)break;
        if(stage===9){
          ++ports;
          await shot('camp'+ports);
          await click(153,371);
          await click(53,681);
          assert.deepEqual(await state(),[12,9]);
          await shot('rest'+ports);
          const hp=await voyage();
          await click(160,hp.hp<hp.max?372:594);
          assert.deepEqual(await state(),[4,9]);
          const inPort=await slot();
          await resume();
          assert.equal(await slot(),inPort);
          await click(50,682);
          assert.deepEqual(await state(),[4,9]); // Rest cannot be claimed twice.
          await click(305,682);
          assert.deepEqual(await state(),[4,1]);
          continue;
        }
        if(stage===1) {
          const {day}=await voyage();
          assert.equal(day,stops++);
          if(day%10===9)await shot('gate'+(day+1));
          if(day===0 || day===3 || day===20) {
            const current=await slot();
            await press('y');
            assert.deepEqual(await state(),[20,1]);
            await click(148,481);
            assert.deepEqual(await state(),[20,1]);
            await shot('scout-'+day);
            await press('ArrowUp');
            assert.equal(await slot(),current);
            if(!day) {
                await press('Escape');
                assert.deepEqual(await state(),[4,1]);
                assert.equal(await slot(),current);
            }
          }
          await press('Enter');
          if(day%10===9)await shot('boss'+(day+1));
        }else if(stage===2){
          if(stops===20 && ++duel===2) {
            const checkpoint=await slot();
            await resume();
            assert.equal(await slot(),checkpoint);
            await shot('slam');
          }
          await press('x');++turns;
          if(stops===20 && duel===2)await shot('parry');
          await press('Enter');
          if(stops===20 && duel===2 && (await state())[1]===2) {
            const after=await slot();
            await press('p');await press('x');
            assert.deepEqual(await state(),[15,2]);
            await shot('combat-report');
            await press('ArrowRight');await shot('report-next');
            await press('Escape');await press('Escape');
            assert.equal(await slot(),after);
          }
        }else if(stage===4){
          await click(144,460);await click(49,685);
          await press('Escape');
        }else if(stage===3)await press('Enter');
        else {
          await click(160,472);
          if((await state())[1]===stage)await click(160,590);
        }
      }
      assert.deepEqual(await state(),[4,8]);
      assert.equal(ports,Math.floor((last-1)/10));
      if(last>20)assert(duel>=2);
      assert.equal(stops,last);
      // Hourglass repairs cost an input but no combat turn.
      assert.equal(turns,total+free);
      assert.deepEqual(await records(),[income,0,0,0,1,won]);
      const checkpoint=Buffer.from(await slot(),'base64');
      assert.equal(checkpoint.readInt32LE(16+60+52),total);
      assert.equal(checkpoint.readInt32LE(16+60+28),hull);
      assert.equal(checkpoint.readInt32LE(16+60+36),coins);
      if(seed===50)assert.deepEqual(checkpoint,fs.readFileSync('build/web-end.sav'));
      await shot(won?'win':'sunk-'+seed);
      const end=await slot();
      await press('y');assert.deepEqual(await state(),[30,8]);
      await press('Escape');assert.deepEqual(await state(),[4,8]);
      assert.equal(await slot(),end);
      await press('x');assert.deepEqual(await state(),[15,8]);
      await shot(won?'win-review':'loss-review-'+seed);
      const beforePlayback=await slot();
      await press('y');await press('ArrowRight');await press('ArrowRight');
      assert.deepEqual(await state(),[22,8]);await press('Escape');
      assert.deepEqual(await state(),[15,8]);assert.equal(await slot(),beforePlayback);
      await press('Escape');assert.deepEqual(await state(),[4,8]);
      assert.equal(await slot(),end);
    }
    await press('Escape');await press('ArrowDown');await press('ArrowDown');await press('Enter');
    assert.deepEqual(await state(),[2,8]);
    await press('Enter');
    assert.deepEqual(await records(),[74,1,0,0,1,1]);
    await press('ArrowRight');await press('ArrowRight');
    await press('Enter');await shot('station');
    assert.deepEqual(await records(),[66,1,0,0,1,1]);
    await page.reload();await ready();
    assert.deepEqual(await records(),[66,1,0,0,1,1]);
    await press('Enter');await click(180,683);
    assert.equal((await state())[0],9);
    await press('ArrowRight');await shot('codex');await press('Escape');
    await press('x');await press('p');
    assert.equal((await state())[0],10);
    await press('Enter');
    assert.deepEqual(await state(),[4,1]);
    await press('Enter');
    assert.deepEqual(await state(),[4,2]);
    await shot('high-tide');
    assert.deepEqual(await page.evaluate(()=>played),[]);
    await press('p');
    await click(87,682);await click(268,682);
    assert.equal(await page.evaluate(()=>game.sound()&3),3);
    await press('p');await press('x');await press('Enter');
    await page.waitForTimeout(440);
    const clips=await page.evaluate(()=>played);
    assert.deepEqual(clips[0],[16000,320000,true]);
    assert(clips.length>=3 && clips.slice(1).every(t=>t[0]===16000 && !t[2]));
    await page.reload();await ready();
    assert.equal(await page.evaluate(()=>game.sound()&3),3);
    await click(65,567);await click(175,567);
    assert.equal(await page.evaluate(()=>game.sound()),0);
    {
    const pending=fs.readFileSync('build/contract.sav').toString('base64');
    const paid=fs.readFileSync('build/signed.sav').toString('base64');
    await page.evaluate(([k,s])=>localStorage.setItem(k,s),[key,pending]);
    await page.reload();await ready();await press('Enter');
    assert.deepEqual(await state(),[4,3]);await shot('bargain');
    await press('y');await press('ArrowDown');await shot('contract');
    assert.deepEqual(await state(),[23,3]);assert.equal(await slot(),pending);
    await press('Escape');assert.deepEqual(await state(),[4,3]);assert.equal(await slot(),pending);
    await click(181,680);await click(164,559);assert.equal(await slot(),pending);
    await click(268,684);
    assert.deepEqual(await state(),[4,1]);assert.equal(await slot(),paid);
    await resume();assert.equal(await slot(),paid);
    }
    // Use the same pre- and post-action checkpoints as the native controls test.
    const fixture=name=>fs.readFileSync('build/'+name+'.sav').toString('base64');
    const legacy=name=>fs.readFileSync('tests/fixtures/'+name+'.bin').toString('base64');
    const restore=async (name,source=fixture)=>{
      await page.evaluate(([k,s])=>{
        localStorage.setItem(k,s);
        localStorage.removeItem(k+'.bak');
      },[key,source(name)]);
      await resume();
      assert.equal(await slot(),source(name));
    };
    await restore('boarding');
    await drag([0,1,2,3]);await page.mouse.up();
    assert.equal(await slot(),fixture('boarding'));await shot('hard-shell-short');
    await page.touchscreen.tap(...pos(9));await shot('boarding-ready');
    await page.touchscreen.tap(...pos(3));await shot('boarding-paid');
    assert.equal(await slot(),fixture('boarding'));
    await drag([4,5]);await shot('diver-two');await page.mouse.up();
    assert.equal(await slot(),fixture('landed'));
    await resume();assert.equal(await slot(),fixture('landed'));
    await restore('boarding');await press('y');
    assert.deepEqual(await state(),[24,2]);await shot('mix-choice');
    await press('ArrowRight');await press('Enter');
    assert.deepEqual(await state(),[25,2]);await shot('compass-new');
    assert.equal(await slot(),fixture('newdeck'));
    await click(77,682);await shot('compass-original');
    assert.equal(await slot(),fixture('newdeck'));
    await click(277,682);assert.equal(await slot(),fixture('olddeck'));
    await resume();assert.equal(await slot(),fixture('olddeck'));
    await restore('boarding');await press('y');await press('ArrowRight');await press('Enter');
    await resume();assert.equal(await slot(),fixture('newdeck'));
    await restore('seek');await click(180,682);
    assert.deepEqual(await state(),[26,9]);await shot('seek-choice');
    await press('Escape');assert.equal(await slot(),fixture('seek'));
    await click(180,682);await press('Enter');await shot('seek-stock');
    assert.equal(await slot(),fixture('sought'));await resume();assert.equal(await slot(),fixture('sought'));
    console.log('PASS hard shell refusal, explicit boarding, two shields, compass save before comparison, both decks and one free stock replacement');
    for(const mode of ['touch','key','cancel']){
      await restore('mana');
      if(mode==='touch')await page.touchscreen.tap(222,682);
      else {await press('l');if(mode==='cancel')await press('l');}
      assert.equal(await slot(),fixture('mana'));
      await drag([0,1,2,3]);await shot('mana-high-'+mode);
      await page.mouse.move(...pos(2));await shot('mana-mid-'+mode);
      assert.equal(await slot(),fixture('mana'));
      await page.mouse.up();
      const result=fixture(mode==='cancel'?'bank':'cast');
      assert.equal(await slot(),result);
      await resume();assert.equal(await slot(),result);
      await shot('mana-resume-'+mode);
    }
    await restore('net');
    await drag([18,12,13,14]);await page.mouse.up();
    assert.deepEqual(await state(),[4,2]);assert.equal(await slot(),fixture('net'));
    await shot('net-targets');
    await drag([16,22,28]);await page.mouse.up();
    assert.deepEqual(await state(),[4,3]);assert.equal(await slot(),fixture('jump'));
    await shot('net-reward');
    // The intervening shield must not be picked even after a slow pass.
    await restore('net');
    await drag([18,12,13,14,15]);await page.waitForTimeout(330);await shot('net-near');
    assert.equal(await slot(),fixture('net'));
    await page.mouse.move(...pos(16),{steps:8});await shot('net-far');
    await page.mouse.move(...pos(28),{steps:6});await shot('net-chain');
    await page.mouse.up();
    assert.deepEqual(await state(),[4,3]);assert.equal(await slot(),fixture('jump'));
    await restore('net');
    // A near release locks in the shield. Undo only the landing, then
    // jump the same shield with a sparse two-cell gesture.
    await drag([18,12,13,14,15]);await page.mouse.up();
    assert.equal(await slot(),fixture('net'));await shot('net-picked-near');
    await page.touchscreen.tap(111,682);
    assert.equal(await slot(),fixture('net'));await shot('net-retarget');
    await drag([14,16,28]);await page.mouse.up();
    assert.deepEqual(await state(),[4,3]);assert.equal(await slot(),fixture('jump'));
    await restore('alert');
    await drag([18,12,6,7]);await shot('alert-guard');
    assert.equal(await slot(),fixture('alert'));
    for(const n of [8,14,20,26])await page.mouse.move(...pos(n));
    await shot('alert-flank');await page.mouse.up();
    assert.equal(await slot(),fixture('flank'));
    await resume();assert.equal(await slot(),fixture('flank'));
    await restore('rising');await shot('high-wave');
    await press('y');await shot('high-detail');
    assert.equal(await slot(),fixture('rising'));
    await press('Enter');assert.deepEqual(await state(),[4,2]);
    await press('x');await press('Enter');assert.equal(await slot(),fixture('rising-hit'));
    await resume();assert.equal(await slot(),fixture('rising-hit'));
    await restore('v6-high-051',legacy);await shot('high-051');
    await press('x');await press('Enter');assert.equal(await slot(),legacy('v6-high-051-next'));
    await resume();assert.equal(await slot(),legacy('v6-high-051-next'));
    await restore('v6-high-gate',legacy);await shot('high-050');
    await press('x');await press('Enter');assert.equal(await slot(),fixture('high-resume'));
    await resume();assert.equal(await slot(),fixture('high-resume'));
    console.log('PASS High Tide fifth elite, cold restart, 0.5.1 ghost and 0.5.0 gate turns match native saves');
    for(const name of ['pursuit','gate']){
      await restore(name);await shot(name);
      await press('y');assert.deepEqual(await state(),[20,1]);
      await shot(name+'-details');
      if(name==='pursuit')for(let lane=1;lane<=2;lane++){
        await press('ArrowRight');await shot(name+'-details-'+lane);
      }
      await press('Escape');assert.deepEqual(await state(),[4,1]);
      assert.equal(await slot(),fixture(name));
    }
    for(const [name,after,source] of [['slam','parry',fixture],['v5-slam','v5-parry',legacy],['v5-alert','v5-flank',legacy]]){
      await restore(name,source);await shot(name);
      await drag([18,12,6,7,8,14,20,26]);await shot(name+'-preview');
      assert.equal(await slot(),source(name));await page.mouse.up();
      assert.equal(await slot(),source(after));
      await resume();assert.equal(await slot(),source(after));
    }
    await restore('v4-night',legacy);
    for(let i=0;i<6;++i){await press('x');await press('Enter');}
    assert.deepEqual(await state(),[4,8]);
    assert.equal(await slot(),legacy('v4-night-win'));
    await restore('deep');
    await drag([3,2]);await shot('calibrate-aim');
    await page.mouse.move(...pos(1),{steps:5});await page.mouse.move(...pos(0),{steps:5});
    await page.mouse.up();await shot('calibrate-edge');
    assert.equal(await slot(),fixture('deep'));
    await page.mouse.move(...pos(5));await page.mouse.down();
    await shot('deep-wrap');await page.mouse.up();
    assert.equal(await slot(),fixture('folded'));
    await resume();assert.equal(await slot(),fixture('folded'));
    await restore('shelf');
    assert.deepEqual(await state(),[4,9]);
    await click(108,682);
    assert.equal(await slot(),fixture('refresh'));await shot('port-redraft');
    await resume();await click(108,682);
    assert.equal(await slot(),fixture('refresh'));
    await restore('academy');
    assert.deepEqual(await state(),[1,0]);
    await page.touchscreen.tap(244,683);
    assert.deepEqual(await state(),[27,0]);
    await shot('academy');
    await press('ArrowRight');await press('ArrowLeft');
    assert.equal(await slot(),fixture('academy'));
    await page.touchscreen.tap(221,683);
    assert.equal(await slot(),fixture('trained'));
    await shot('equipped');
    await resume();
    assert.deepEqual(await state(),[1,0]);
    await press('p');
    assert.deepEqual(await state(),[10,0]);
    await shot('supplies');
    await page.touchscreen.tap(163,493);
    assert.deepEqual(await state(),[4,1]);
    const equipped=Buffer.from(await slot(),'base64');
    assert.equal(equipped.readUInt32LE(4),13);
    assert.equal(equipped.readUInt32LE(16+60+1400-630-216-90),1);
    await shot('flask-map');
    await click(57,681);await shot('study-log');
    assert.deepEqual(await state(),[6,1]);
    console.log('PASS v7 academy to v13 voyage, lamp spending, free navigation, cold restart, equipped course, provisions and log');
    // Compare a phone trial and the paid preference against native saves.
    const enterArts=async()=>{
      await click(152,484);await click(243,683);
      assert.deepEqual(await state(),[27,0]);
      await click(180,683);
      assert.deepEqual(await state(),[35,0]);
    };
    await restore('art-school');await enterArts();
    await click(145,598);await shot('art-school');
    await click(180,683);assert.deepEqual(await state(),[4,2]);
    await click(221,683);await drag([0,1,2,3,4,9,8,7,6]);
    await shot('art-ward');await page.mouse.up();
    await page.waitForTimeout(900);
    await click(303,683);assert.deepEqual((await state())[0],5);
    await click(155,548);assert.deepEqual(await state(),[35,0]);
    assert.equal(await slot(),fixture('art-school'));
    await click(244,682);assert.deepEqual(await state(),[36,0]);
    await click(98,683);assert.deepEqual(await state(),[35,0]);
    assert.equal(await slot(),fixture('art-school'));
    await click(244,682);await click(266,683);
    assert.deepEqual(await state(),[35,0]);
    assert.equal(await slot(),fixture('art-open'));
    await resume();await enterArts();await click(145,376);await click(244,682);
    assert.equal(await slot(),fixture('art-original'));
    await click(145,598);await click(244,682);
    assert.equal(await slot(),fixture('art-open'));
    await press('Escape');await press('Escape');assert.deepEqual(await state(),[1,0]);
    await press('p');assert.deepEqual(await state(),[4,1]);
    const artRun=Buffer.from(await slot(),'base64');
    assert.equal(artRun.readUInt32LE(4),13);
    // v13 stores this voyage's slot after the unlock mask and three preferences.
    assert.equal(artRun[16+2011+4],2);
    await resume();assert.deepEqual(await state(),[4,1]);
    assert.deepEqual(Buffer.from(await slot(),'base64'),artRun);
    console.log('PASS v13 trial and cancel preserve saves, exact one-time payment, free switching, new voyage and restart');
    assert.deepEqual(errors,[]);
    console.log('PASS offline Chrome: contracts and exact payment, three exercises, split strokes, ten cells, shuffle rescue, medals and Black Tide, replay controls, all seven opponents on page two, crab study, compare and undo, edge cancellation, shield pixels, touch, dual screens, v1 migration, lamps, four new rivals, ten voyages, route scouting, endings checked by seed, exact 48950 end save, v4 night boss unchanged, v5 alert bypass, claw support, 0.4.8 saved fights, calibration, stored shell and map transfer, net jump by lift, continuous drag, near release and undo, port redraft checkpoints, both ports, loss and victory, growth, high tide, audio persistence');
  } finally {await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
