// Offline regression for the optional stand-alone 0.4.6 study page.
const fs=require('node:fs');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
let chromium;
try {({chromium}=require('playwright'));}
catch {({chromium}=require('node:module').createRequire(process.execPath)('playwright'));}
const file=path.resolve(process.argv[2]||'exports/0.4.6/MistHarbor-Trials.html');
const rows=fs.readFileSync('docs/trials/v046-branches.csv','utf8').trim().split(/\r?\n/).slice(1).map(s=>s.split(','));
assert.equal(rows.length,72);
(async()=>{
  const exe=process.env.CHROME||'C:/Program Files/Google/Chrome/Application/chrome.exe';
  const browser=await chromium.launch({headless:true,executablePath:fs.existsSync(exe)?exe:undefined,args:['--mute-audio']});
  try {
    const ctx=await browser.newContext({offline:true,hasTouch:true,viewport:{width:1200,height:940}});
    const page=await ctx.newPage(),errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.on('console',msg=>{if(msg.type()==='error')errors.push(msg.text())});
    page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())});
    await page.goto(pathToFileURL(file).href);
    await page.waitForSelector('#rates button');
    const detail=()=>page.locator('#ways tbody tr.current td').allTextContents();
    assert.deepEqual(await detail(),['119683.1%','87861.0%','55038.2%','97267.5%']);
    const overflow=()=>page.evaluate(()=>Array.from(document.querySelectorAll('body, main, .panels, .panel, button, th, td, #ways, #opening, nav, .notes, footer'))
      .filter(el=>el.clientWidth && el.scrollWidth>el.clientWidth+1).map(e=>[e.tagName,e.className,e.scrollWidth,e.clientWidth]));
    fs.mkdirSync('build/branches',{recursive:true});
    await page.locator('details:first-of-type summary').click();
    assert.equal(await page.locator('#opening tbody tr').count(),6);
    for(const width of [1200,950,768,390,360,320]){
      await page.setViewportSize({width,height:950});
      assert.deepEqual(await overflow(),[],width+' px');
      if([320,390,1200].includes(width))await page.screenshot({path:'build/branches/report-'+width+'.png',fullPage:true});
    }
    await page.locator('#rates button').first().tap();
    assert.equal(await page.locator('#selection').innerText(),'重炮压制 · 平潮');
    await page.setViewportSize({width:1200,height:940});
    let visited=0;
    for(const length of [7,10])for(const mode of [1,2]) {
      await page.locator('#length button[data-n="'+length+'"]').click();
      await page.locator('#mode button[data-n="'+mode+'"]').click();
      for(const route of [0,1,2,3,4]){
        await page.selectOption('#route',String(route));
        const cells=await page.evaluate(()=>{
          const result=[];
          for(const b of document.querySelectorAll('#rates button')){
            b.click();
            const title=document.querySelector('#selection').innerText;
            const active=document.querySelector('#ways tbody tr.current');
            if(b.getAttribute('aria-pressed')!=='true'||!active)throw Error('state');
            const [who,tide]=title.split(' · ');
            const [one,two,won,full]=Array.from(active.querySelectorAll('td')).map(el=>[el.firstChild.textContent,el.lastChild.textContent]);
            if(won[1]!==b.textContent)throw Error('detail mismatch '+title);
            result.push([who,tide,one[0],two[0],...won,...full]);
          }
          return result;
        });
        assert.equal(cells.length,route===4?6:18);
        visited+=cells.length;
        if(route===0)for(const [name,tide,...values] of cells){
          const expect=rows.find(r=>+r[0]===length && r[1]===tide && r[3]===name && r[4]===(mode===1?'只优先':'优先并重选'));
          assert.deepEqual(values,[6,7,8,9,15,16].map(i=>expect[i]));
        }
        assert.deepEqual(await overflow(),[]);
      }
    }
    assert.equal(visited,312);
    assert.equal(await page.evaluate(()=>localStorage.length),0);
    for(const dest of await page.locator('footer a').evaluateAll(all=>all.map(a=>a.getAttribute('href'))))
      assert(fs.existsSync(path.join(path.dirname(file),dest)));
    assert.deepEqual(errors,[]);
    console.log('PASS offline report, 312 selections, 72 CSV comparisons, six viewports from 320 to 1200 px, no network or saves');
  }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
