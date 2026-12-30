const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
const url=pathToFileURL(path.resolve(process.argv[2]||'docs/captains.html')).href;
// The CSV columns are plain numbers and labels without quotes. Read these
// independently from the rendered page to catch stale exports and filters.
function trial(max,mode,shop) {
  const rows=fs.readFileSync(`docs/trials/v3-${max}.csv`,'utf8').trim().split(/\r?\n/);
  const names=rows.shift().split(',');
  const matches=rows.map(row=>Object.fromEntries(row.split(',').map((v,j)=>[names[j],v])))
    .filter(r=>r.mode===mode && r.shop===shop);
  assert.deepEqual(matches.map(r=>r.captain),['炮手','铁卫','私掠者']);
  return {wins:matches.map(r=>r.wins+' / '+r.runs),income:matches.map(r=>r.total_light_per_run)};
}
let chromium;
fs.mkdirSync('build/web-test',{recursive:true});
try{({chromium}=require('playwright'));}
catch{({chromium}=require('node:module').createRequire(process.execPath)('playwright'));}
(async()=>{
  const executable=process.env.CHROME || 'C:/Program Files/Google/Chrome/Application/chrome.exe';
  const browser=await chromium.launch({headless:true,args:['--mute-audio'],executablePath:fs.existsSync(executable)?executable:undefined});
  try{
    for(const w of [1200,390,320]){
      const page=await browser.newPage({viewport:{width:w,height:900},offline:true});
      const errors=[];
      page.on('pageerror',e=>errors.push(e.message));
      page.on('requestfailed',r=>errors.push(r.url()));
      page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push('remote resource '+r.url());});
      await page.goto(url);
      const screenshot=async name=>{
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),name+' at '+w);
        if(w!==320 || name==='elite-curve')await page.screenshot({path:'build/web-test/draft-'+w+'-'+name+'.png'});
      };
      for(const i of [0,1,2]){
        await page.locator('.role').nth(i).click();
        assert.equal(await page.locator('#perks .line').count(),6);
        assert.equal(await page.locator('#poolTitle').innerText(),['炮手','铁卫','私掠者'][i]+'专属遗物 · 6 件');
        await screenshot('role'+i);
      }
      assert.match(await page.locator('#spellName').innerText(),/夺炮令/);
      const result=page.locator('#castSummary');
      assert.match(await result.innerText(),/中档.*余 2/);
      assert.match(await page.locator('#raidState').innerText(),/无法抵消夜袭/);
      await page.check('#spellInvoice');
      assert.match(await page.locator('#raidState').innerText(),/可以击退夜袭，扣 1 蓝，剩 3 蓝/);
      await page.selectOption('#spellHunts','2');assert.match(await page.locator('#raidState').innerText(),/还差 2 蓝/);
      await page.selectOption('#spellHunts','4');
      assert.match(await result.innerText(),/中档.*返 2.*余 4/);
      await page.selectOption('#spellCoins','4');
      assert.match(await result.innerText(),/高档.*返 2.*余 2/);
      await page.uncheck('#spellArmed');
      assert.match(await result.innerText(),/蓄力.*余 9/);
      await page.selectOption('#spellBonus','2');
      assert.match(await page.locator('#spellResult').innerText(),/溢出 2 点/);
      await page.check('#spellArmed');
      await page.selectOption('#spellCoins','0');
      await page.selectOption('#spellBank','0');
      assert.match(await result.innerText(),/只充能.*余 2/);
      await page.selectOption('#spellBank','1');
      assert.match(await result.innerText(),/低档.*余 0/);
      await page.selectOption('#spellBonus','0');
      await page.selectOption('#spellCoins','3');
      await page.selectOption('#spellBank','5');
      await page.selectOption('#spellCrab','3');
      assert.match(await result.innerText(),/低档.*余 2/);
      await page.selectOption('#spellCrab','4');
      assert.match(await result.innerText(),/还差 1 金.*保留 5 蓝/);
      await page.selectOption('#spellBonus','2');
      assert.match(await result.innerText(),/还差 1 金.*保留 5 蓝/);
      await page.selectOption('#spellCoins','4');
      assert.match(await result.innerText(),/中档.*返 2.*余 3/);
      await page.locator('#skillDemo').scrollIntoViewIfNeeded();await screenshot('boarding-cost');
      await page.selectOption('#spellCoins','3');await page.selectOption('#spellBonus','0');
      await page.selectOption('#spellCrab','0');
      await page.locator('#skillDemo').scrollIntoViewIfNeeded();await screenshot('active');
      await page.locator('.role').nth(1).click();
      assert.equal(await page.locator('#invoiceControl').isVisible(),false);
      assert.match(await page.locator('#spellResult').innerText(),/9 盾/);
      assert.match(await result.innerText(),/中档.*余 2/);
      await page.locator('.role').nth(0).click();
      assert.match(await page.locator('#spellResult').innerText(),/穿甲 4/);
      assert.equal(await page.locator('#deepCards .line').count(),8);
      assert.equal(await page.locator('#common .line').count(),32);
      await page.locator('#deep').scrollIntoViewIfNeeded();
      await screenshot('deep');
      const nav=page.locator('nav button');
      await nav.nth(1).click();await screenshot('route');
      const rivals=page.locator('.rivals article');
      assert.equal(await rivals.count(),4);
      await page.locator('.rivals').evaluate(el=>el.scrollIntoView({block:'center'}));
      for(const [i,answer] of [0,1,1,0].entries()){
        const card=rivals.nth(i),buttons=card.locator('button'),note=card.locator('[data-feedback]');
        await buttons.nth(1-answer).click();
        assert((await note.innerText()).startsWith('再想一想'));
        await buttons.nth(answer).click();
        assert((await note.innerText()).startsWith('化解成功'));
        assert.equal(await card.locator('[aria-pressed=true]').count(),1);
      }
      await page.locator('.rivals').evaluate(el=>el.scrollIntoView({block:'center'}));
      await screenshot('rivals');
      const reference=JSON.parse(fs.readFileSync('docs/captains.html','utf8').match(/const samples=(\[.*?\]);/)[1]);
      const tried=await page.evaluate(table=>{
        const elem=id=>document.getElementById(id);
        const choose=(id,i)=>{elem(id).selectedIndex=i;elem(id).dispatchEvent(new Event('change'));};
        let count=0;
        for(let j=0;j<table.length;++j){
          choose('sampleEnemy',Math.floor(j/9));choose('sampleHero',j%3);choose('sampleTide',Math.floor(j/3)%3);
          const [base,claw,,life,,...moves]=table[j];
          for(let k=0;k<moves.length;++k){
            const b=elem('strokes').children[k];
            b.click();
            const [hit,counter,,block,hurt,incoming]=moves[k];
            const expect=[life+' → '+(life-hit-counter),base+claw+' → '+incoming,String(block),hurt>=32?'沉没':(32-hurt)+' / 32'];
            if(b.getAttribute('aria-pressed')!=='true' ||
               elem('strokeChain').children.length!==[3,4,5,4,5,8,8,8][k] ||
               ['afterLife','afterHit','afterBlock','afterHull'].some((id,n)=>elem(id).textContent!==expect[n]))
              throw Error('bad combat example '+j+' move '+k);
            ++count;
          }
        }
        return count;
      },reference);
      assert.equal(tried,288);
      await page.locator('#strokes button').nth(1).click();
      assert.equal(await page.locator('#afterHull').innerText(),'沉没');
      await page.locator('#strokes button').nth(5).click();
      assert.equal(await page.locator('#afterHull').innerText(),'13 / 32');
      await page.locator('#firstTurn').evaluate(el=>el.scrollIntoView({block:'center'}));
      await screenshot('skirmish');
      const pairs=JSON.parse(fs.readFileSync('docs/captains.html','utf8').match(/const pairedExamples=(\[.*?\]);/)[1]);
      const both=await page.evaluate(table=>{
        const elem=id=>document.getElementById(id);
        const choose=(id,i)=>{elem(id).selectedIndex=i;elem(id).dispatchEvent(new Event('change'));};
        const rows=document.querySelectorAll('.pickPair');
        let count=0;
        table.forEach((set,i)=>{
          const scenario=Math.floor(i/9);
          choose('twoFoe',scenario?0:1);
          choose('twoWho',i%3);
          choose('twoTide',Math.floor(i/3)%3);
          choose('twoGold',scenario?scenario-1:3);
          if(elem('twoWallet').hidden!==!scenario)throw Error('bad purse visibility');
          set.slice(2).forEach((start,j)=>{
            rows[0].children[j].click();
            const [wave,,,,,dmg,attack,claws]=start;
            if(!elem('twoWave').textContent.endsWith(' '+wave))throw Error('wrong first attack');
            start.slice(9).forEach((end,k)=>{
              rows[1].children[k].click();
              const [incoming,,,hp,,gold,,hit,counter]=end;
              const expect=[(attack+claws)+' → '+incoming,String(dmg+hit+counter),String(gold),hp?hp+' / 32':'沉没'];
              if(['twoAttack','twoDamage','twoLeft','twoHull'].some((id,n)=>elem(id).textContent!==expect[n]) ||
                 rows[0].children[j].getAttribute('aria-pressed')!=='true' ||
                 rows[1].children[k].getAttribute('aria-pressed')!=='true')throw Error('bad paired example '+[i,j,k]);
              ++count;
            });
          });
        });
        return count;
      },pairs);
      assert.equal(both,720);
      await page.selectOption('#twoWho',{index:1});
      await page.selectOption('#twoTide',{index:0});
      await page.locator('.pickPair').first().locator('button').first().click();
      await page.locator('.pickPair').last().locator('button').nth(1).click();
      assert.match(await page.locator('#threeStory').innerText(),/反击.*夺回 3 金/);
      await page.locator('#twoTurns').evaluate(el=>el.scrollIntoView({block:'center'}));
      await screenshot('pair');
      await page.locator('.pickPair').last().locator('button').first().click();
      assert.match(await page.locator('#threeStory').innerText(),/直伤拦截.*夺回 3 金/);
      await page.selectOption('#twoFoe',{index:1});
      assert(await page.locator('#twoWallet').isHidden());
      await page.locator('.pickPair').first().locator('button').nth(1).click();
      assert.match(await page.locator('#twoStory').innerText(),/四连截断/);
      await screenshot('charge');
      const action=s=>page.locator('[data-op="'+s+'"]');
      const stats=()=>page.locator('#demoStats b').allInnerTexts();
      const offers=()=>page.locator('#demoContent .choice b').allInnerTexts();
      const seeDemo=()=>page.locator('#demo').evaluate(e=>e.scrollIntoView());
      assert.deepEqual(await stats(),['18/32','18','1','1 灯火']);
      assert(await action('light').isDisabled());
      const group1=await offers();
      await action('coin').click();
      const group2=await offers();
      assert.equal(new Set([...group1,...group2]).size,6);
      assert(await action('coin').isDisabled());
      await action('light').click();await action('cancel').click();
      assert.deepEqual(await stats(),['18/32','14','1','1 灯火']);
      assert.deepEqual(await offers(),group2);
      await action('light').click();await action('spend').click();
      assert.equal(new Set([...group1,...group2,...await offers()]).size,9);
      assert(await action('light').isDisabled());
      assert.deepEqual(await stats(),['18/32','14','0','1 灯火']);
      await seeDemo();await screenshot('reward');
      await action('take0').click();
      await seeDemo();await screenshot('port');
      const paid=14;
      await action('buy2').click();
      assert(await action('buy2').isDisabled());
      assert(await action('refresh').isDisabled());
      assert.equal((await stats())[1],String(24-paid));
      await action('supply').click();
      assert.equal(await action('repair').count(),0);
      assert.equal((await stats())[1],String(30-paid));
      await action('leave').click();
      assert.equal(await action('buy0').count(),0);
      await page.locator('#restart').click();
      await page.selectOption('#demoRole',{index:0});
      await action('take0').click();
      await page.selectOption('#restStat',{index:1});
      await action('tune').click();await action('buy2').click();
      assert.deepEqual(await stats(),['23/32','14','1','1 灯火']);
      assert((await page.locator('#demoContent').innerText()).includes('护盾每段 +2'));
      await page.selectOption('#demoRole',{index:1});
      await action('take0').click();await action('repair').click();
      assert.deepEqual(await stats(),['30/32','28','1','2 灯火']);
      const oldStock=await offers();
      await action('refresh').click();
      const newStock=await offers();
      assert(newStock.length===3 && oldStock.every((name,i)=>name!==newStock[i]));
      assert.deepEqual(await stats(),['30/32','24','1','2 灯火']);
      assert(await action('refresh').isDisabled());
      await page.locator('#restart').click();
      await action('take0').click();await action('supply').click();await action('refresh').click();
      assert.deepEqual(await stats(),['18/32','34','1','3 灯火']);
      assert(await action('refresh').isDisabled());
      await page.locator('#restart').click();await action('take0').click();
      await page.selectOption('#restStat',{index:3});await action('tune').click();
      assert.match(await page.locator('#demoContent').innerText(),/每战首段金币回蓝 \+1/);
      await page.locator('#eclipse').scrollIntoViewIfNeeded();
      assert.equal(await page.locator('#seaBeats').innerText(),'46 / 65 / 51');
      assert.match(await page.locator('#seaTip').innerText(),/留 6 蓝击退夜袭，降至 39。击退耗 3 蓝。每蟹供甲 6/);
      await page.selectOption('#seaVersion',{index:1});
      assert.match(await page.locator('#seaTip').innerText(),/留 3 蓝击退夜袭，降至 39。击退不耗蓝/);
      await page.selectOption('#seaVersion',{index:0});
      for(const [tide,base,step] of [[1,[37,32,43],5],[2,[42,35,47],7]]){
        await page.selectOption('#seaTide',{index:tide});
        for(let n=0;n<=5;n++){
          await page.selectOption('#hunts',{index:n});
          const extra=tide===2?[4,2,0,1,2,3][n]:0;
          const raid=5+Math.min(3,5-n)*step;
          const values=base.map((v,i)=>v+extra+(n===5?4:0)+(i===1?raid:0));
          assert.equal(await page.locator('#seaBeats').innerText(),values.join(' / '));
          if(n>=2 && n<5)assert((await page.locator('#seaNext').innerText()).includes('夜袭 -'+step));
          const deficit=Math.min(3,5-n),note=await page.locator('#seaTip').innerText();
          assert(note.includes('留 '+(3+deficit)+' 蓝击退夜袭'));
          assert(note.includes(tide===2 && deficit?'击退耗 '+deficit+' 蓝':'击退不耗蓝'));
          assert.equal(note.includes('每蟹供甲 '+(deficit*tide)),!!deficit);
        }
      }
      await page.selectOption('#seaTide',{index:1});
      await page.selectOption('#gate',{index:1});
      for(let n=2;n<=5;n++){
        await page.selectOption('#hunts',{index:n});
        const extra=2*(n-2)+4*Number(n===5);
        assert.equal(await page.locator('#seaBeats').innerText(),[30,39,23].map(v=>v+extra).join(' / '));
        assert.match(await page.locator('#seaLife').innerText(),new RegExp('生命 '+(201+12*(n-2))));
        if(n<5)assert((await page.locator('#seaNext').innerText()).includes('每击 +'+(n===4?6:2)));
      }
      await page.selectOption('#gate',{index:2});
      await page.selectOption('#seaTide',{index:2});
      await page.locator('#night57').scrollIntoViewIfNeeded();
      const currentNight=await page.evaluate(()=>{
        const el=id=>document.getElementById(id);
        const triples=[];
        for(const row of ambush59){
          ['sea57','hunt57','bank57'].forEach((key,i)=>el(key).value=String(row[i]));
          el('bank57').dispatchEvent(new Event('change'));
          const [need,price,armor]=row[9];
          if(!el('terms59').textContent.includes('需留 '+need+' 蓝') ||
             (armor&&!el('terms59').textContent.includes(armor+' 点护甲')))throw Error('Wrong reserve or armor');
          for(const [id,result] of [['a',row[7]],['b',row[8]]]){
            const [fee,left,cut,incoming,blocked,hurt,bell,after,counter]=result;
            const line=k=>el(k+'57'+id).textContent;
            if(line('after')!=='剩 '+after+' 船体　'+left+' 蓝' ||
               line('keep').includes('击退夜袭')!==!!cut ||
               line('keep').includes('耗 '+price+' 蓝')!==!!(cut && price) ||
               !line('hurt').includes(incoming+' − 格挡 '+blocked+' = 穿透 '+hurt) ||
               line('hurt').includes('反击')!==!!counter ||
               line('bell').includes('消耗')!==!!bell)throw Error(JSON.stringify([row,id,fee]));
            triples.push([after,left,bell]);
          }
        }
        return triples;
      });
      assert.equal(currentNight.length,160);
      await page.selectOption('#hunt57','2');await page.selectOption('#bank57','3');
      await page.locator('#nightDemo57').evaluate(e=>e.scrollIntoView({block:'center'}));await screenshot('night59');
      await page.selectOption('#bank57','8');
      await page.selectOption('#rule57',{index:1});
      assert.equal(await page.locator('#bank57').inputValue(),'6');
      const night=await page.evaluate(()=>{
        const observations=[];
        for(const row of ambush57){
          ['sea57','hunt57','bank57'].forEach((key,i)=>document.getElementById(key).value=String(row[i]));
          document.getElementById('bank57').dispatchEvent(new Event('change'));
          for(const [id,forecast] of [['a',row[7]],['b',row[8]]]){
            const [fee,left,cut,incoming,blocked,hurt,bell,after,counter]=forecast;
            const msg=x=>document.getElementById(x+'57'+id).textContent;
            if(msg('after')!=='剩 '+after+' 船体　'+left+' 蓝' ||
                msg('keep').includes('击退夜袭')!==!!cut ||
                !msg('hurt').includes(incoming+' − 格挡 '+blocked+' = 穿透 '+hurt) ||
                msg('bell').includes('消耗')!==!!bell ||
                msg('hurt').includes('反击')!==!!counter)throw Error(JSON.stringify([row,id]));
            observations.push([after,left,bell]);
          }
        }
        return observations;
      });
      assert.equal(night.length,64);
      assert.deepEqual(night.slice(32,34),[[13,3,0],[10,0,1]]);
      assert.deepEqual(night[39],[25,3,0]);
      await page.selectOption('#hunt57','2');await page.selectOption('#bank57','0');
      assert.match(await page.locator('#compare57').innerText(),/省下返魂钟/);
      await page.locator('#nightDemo57').evaluate(e=>e.scrollIntoView({block:'center'}));
      await screenshot('night57');
      await page.selectOption('#bank57','9');
      assert.match(await page.locator('#compare57').innerText(),/开技能少受 12/);
      await page.selectOption('#hunts',{index:0});
      await page.selectOption('#seaVersion',{index:2});
      assert.equal(await page.locator('#seaBeats').innerText(),'44 / 37 / 49');
      await page.selectOption('#hunts',{index:1});await page.selectOption('#cycle',{index:2});
      await page.selectOption('#rage',{index:1});
      assert.equal(await page.locator('#seaBeats').innerText(),'55 / 48 / 60');
      assert((await page.locator('#seaTip').innerText()).includes('降至 39'));
      await screenshot('black-tide');
      for(const [sea,wins,stroke,hp,atk,dmg] of [[0,4,0,12,3,36],[1,1,0,0,1,36],[1,2,3,16,4,36],
          [1,4,0,48,11,12],[2,0,0,10,3,36],[2,1,0,38,8,36],[2,2,0,56,12,25],
          [2,3,1,61,12,23],[2,4,2,92,13,36],[2,4,0,92,13,19],[2,4,4,92,13,19],[2,4,5,92,13,36]]){
        await page.selectOption('#alertSea',{index:sea});
        await page.selectOption('#alertWins',{index:wins});
        await page.selectOption('#alertPlay',{index:stroke});
        assert.equal(await page.locator('#alertResult').innerText(),'实际直伤 '+dmg);
        const text=await page.locator('#alertStats').textContent();
        assert(text.includes('生命 +'+hp) && text.includes('每击 +'+atk));
      }
      await page.selectOption('#alertEnemy',{index:1});
      for(const [index,hp,atk] of [[1,38,8],[2,68,14],[3,75,15],[4,110,17]]){
        await page.selectOption('#alertWins',{index});
        const text=await page.locator('#alertStats').textContent();
        assert(text.includes('生命 +'+hp) && text.includes('每击 +'+atk));
      }
      await page.locator('#escortArmor').scrollIntoViewIfNeeded();await screenshot('black-alert');
      await page.selectOption('#gate',{index:1});await page.selectOption('#hunts',{index:2});
      assert.equal(await page.locator('#seaBeats').innerText(),'35 / 42 / 26');
      await page.selectOption('#cycle',{index:0});
      for(let i=0;i<=5;i++){
        await page.selectOption('#hunts',{index:i});
        const hp=[185,185,185,197,209,221][i],bonus=[4,2,0,2,4,10][i];
        assert((await page.locator('#seaLife').textContent()).includes(String(hp)));
        assert.equal(await page.locator('#seaBeats').innerText(),[29,36,20].map(v=>v+bonus).join(' / '));
        assert((await page.locator('#seaTip').textContent()).includes('降至 '+(20+bonus)));
      }
      await page.locator('#restart').click();await action('take0').click();
      await page.selectOption('#restStat',{index:3});await action('tune').click();
      assert.match(await page.locator('#demoContent').innerText(),/每战首段金币回蓝 \+1/);
      await page.locator('#eclipse').scrollIntoViewIfNeeded();await screenshot('claw-support');
      assert(await page.locator('#rage').isDisabled());
      await page.selectOption('#gate',{index:0});await page.selectOption('#cycle',{index:3});
      assert.equal(await page.locator('#seaBeats').innerText(),'31 / 39 / 28');
      assert.match(await page.locator('#seaBonus').innerText(),/次击落锚 \+15/);
      assert.match(await page.locator('#seaTip').innerText(),/降至 24/);
      await page.selectOption('#cycle',{index:0});
      for(const [tide,base,life,amount,pressure] of [[1,[15,8,12],69,3,0],[2,[15,8,12],71,5,1]]){
        await page.selectOption('#seaTide',{index:tide});
        for(let n=2;n<=5;++n){
          await page.selectOption('#hunts',{index:n});
          const k=n-2,growth=k*pressure+4*(n===5);
          assert.equal(await page.locator('#seaBeats').innerText(),base.map((v,i)=>v+growth+(i===1?k*amount:0)).join(' / '));
          assert.match(await page.locator('#seaLife').innerText(),new RegExp('生命 '+(life+(tide===1?4:8)*k)));
          const tip=await page.locator('#seaTip').innerText();
          assert.equal(tip.includes('解除落锚'),!!k);
          if(k)assert(tip.includes('降至 '+(8+growth)));
          if(n<5)assert((await page.locator('#seaNext').innerText()).includes('次击另加 '+amount));
        }
      }
      await screenshot('anchor-forecast');
      await page.selectOption('#seaTide',{index:0});await page.selectOption('#gate',{index:2});
      await page.selectOption('#cycle',{index:0});await page.selectOption('#rage',{index:0});
      assert.equal(await page.locator('#seaBeats').innerText(),'18 / 18 / 30');
      await page.selectOption('#seaTide',{index:1});
      assert.equal(await page.locator('#seaBeats').innerText(),'38 / 33 / 44');
      await page.selectOption('#hunts',{index:4});
      assert.match(await page.locator('#seaNext').innerText(),/每击 \+4/);
      assert.equal(await page.locator('#seaBeats').innerText(),'34 / 29 / 40');
      await nav.nth(2).click();await screenshot('lamp');
      const all57=new Set();
      for(let who=0;who<3;who++){
        await page.selectOption('#captain57',{index:who});
        for(let i=0;i<6;i++){
          await page.selectOption('#piece57',{index:i});
          const name=await page.locator('#name57').innerText();
          assert.equal(name,await page.locator('#piece57 option:checked').innerText());
          assert((await page.locator('#power57').innerText()).length>8);
          assert.match(await page.locator('#bind57').innerText(),/可以解锁.+余 0/);
          all57.add(name);
        }
      }
      assert.equal(all57.size,18);
      await page.selectOption('#room57',{index:1});
      await page.uncheck('#station57');
      await page.selectOption('#lamps57','29');
      await page.locator('.seals57 button').first().click();
      assert.match(await page.locator('#bind57').innerText(),/船长室升至 2 级，再集 1 枚不同印记，建造补给站，再攒 1 灯火/);
      await page.locator('.seals57 button').first().click();
      await page.locator('.seals57 button').nth(1).click();
      assert.match(await page.locator('#star57').innerText(),/三印齐全/);
      await page.selectOption('#room57',{index:2});
      await page.check('#station57');
      await page.selectOption('#lamps57','60');
      assert.match(await page.locator('#bind57').innerText(),/解锁后余 30/);
      await page.locator('#folio57').scrollIntoViewIfNeeded();await screenshot('folio');
      assert.equal(await page.locator('#syllabus54 tr').count(),9);
      for(const id of ['crabs55','wind55','hunger55'])await page.locator('#'+id).check();
      assert.equal(await page.locator('#extra55').innerText(),'+18 灯火');
      assert.match(await page.locator('#blueprints55').innerText(),/悬赏状、蓄电池、备件箱/);
      await page.locator('#orders55').scrollIntoViewIfNeeded();await screenshot('orders');
      await page.selectOption('#bosses55',{index:2});
      assert.equal(await page.locator('#extra55').innerText(),'+12 灯火');
      assert.match(await page.locator('#blueprints55').innerText(),/仍需/);
      const fromSource=url===pathToFileURL(path.resolve('docs/captains.html')).href;
      const manualVersion=(await page.locator('header small').innerText()).split('/').at(-1).trim();
      const baseLink=fromSource?'../exports/'+manualVersion+'/':'';
      assert.deepEqual(await page.locator('a[href$="MistHarbor-Logbook.html"]').evaluateAll(
        a=>a.map(link=>link.getAttribute('href'))),Array(2).fill(baseLink+'MistHarbor-Logbook.html'));
      assert.equal(await page.locator('a.play').getAttribute('href'),baseLink+'MistHarbor.html');
      assert.equal(await page.locator('#delta').innerText(),'+11 灯火');
      await page.selectOption('#seaReward','4');
      assert.equal(await page.locator('#delta').innerText(),'+15 灯火');
      await page.selectOption('#seaReward','12');
      assert.equal(await page.locator('#delta').innerText(),'+23 灯火');
      await page.selectOption('#finish','quit');
      assert.equal(await page.locator('#delta').innerText(),'+3 灯火');
      assert(await page.locator('#seaReward').isDisabled());
      await nav.nth(1).click();
      await action('leave').click();await action('calc').click();
      assert.equal(await page.locator('#delta').innerText(),'+12 灯火');
      assert.equal(await page.locator('#gold').inputValue(),'28');
      assert.equal(await page.locator('#reroll').inputValue(),'0');
      await page.locator('#gold').evaluate(n=>{n.value=9;n.dispatchEvent(new Event('input'));});
      assert.equal(await page.locator('#delta').innerText(),'+10 灯火');
      await page.locator('#gold').evaluate(n=>{n.value=10;n.dispatchEvent(new Event('input'));});
      await page.selectOption('#finish','sunk');
      assert.equal(await page.locator('#delta').innerText(),'+6 灯火');
      await page.locator('#orders58').scrollIntoViewIfNeeded();
      await screenshot('orders58');
      const tested=await page.evaluate(()=>{
        const select=(id,i)=>{const e=document.getElementById(id);e.selectedIndex=i;e.dispatchEvent(new Event('change'));};
        const balance=value=>{const e=document.getElementById('lamps58');e.value=value;e.dispatchEvent(new Event('input'));};
        const marks=[...document.querySelectorAll('#marks58 button')];
        const seen=id=>document.getElementById(id).textContent;
        const titles=new Set();
        for(let hero=0;hero<3;++hero)for(let task=0;task<3;++task){
          select('hero58',hero);select('mission58',task);
          if(!seen('title58').startsWith('1 / 3'))return 'selection did not keep separate marks';
          marks[0].click();balance(120);
          if(!seen('wallet58').includes('先免费'))return 'locked';
          marks[0].click();balance(17);
          if(!seen('wallet58').includes('还差 1'))return 'not enough';
          balance(18);
          if(!seen('wallet58').includes('剩 0 灯火'))return 'exact debit';
          balance(47);
          if(!seen('wallet58').includes('还差 1'))return 'bind short';
          balance(48);
          if(!seen('wallet58').includes('支付 1 件'))return 'bind available';
          marks[1].click();marks[2].click();
          if(!seen('title58').includes('已获得'))return 'honor incomplete';
          titles.add(seen('title58'));
        }
        return titles.size;
      });
      assert.equal(tested,9);
      await nav.nth(3).click();await screenshot('compare');
      await require('./study060.cjs')(page,screenshot);
      await require('./study059.cjs')(page,screenshot);
      await require('./study058.cjs')(page,screenshot);
      await require('./study057.cjs')(page,screenshot);
      for(const version of ['056','055'])await require('./study055.cjs')(page,screenshot,version);
      for(const [batch,name] of ['combined','main','hold'].entries()){
        const data=fs.readFileSync('docs/trials/v053-'+name+'.csv','utf8').trim().split(/\r?\n/).slice(1).map(row=>row.split(','));
        await page.selectOption('#manaCohort',{index:batch});
        for(let mode=0;mode<3;mode++){
          await page.selectOption('#manaView',{index:mode});
          const actual=await page.locator('#manaBody tr,#manaTotal tr').evaluateAll(rows=>rows.map(row=>
            [...row.querySelectorAll('small')].map(item=>item.textContent)));
          assert.equal(actual.length,7);
          for(let i=0;i<7;i++)assert.deepEqual(actual[i],[0,1,2].map(j=>{
            const r=data[i+7*(mode===2?2:mode?2+j:j)];
            return mode===2?r[11+j]+'/'+(+r[11]+(+r[12])+(+r[13])):r[3]+'/'+r[2];
          }));
          if(!batch)await screenshot('mana-view-'+mode);
        }
      }
      const table53=label=>fs.readFileSync('docs/trials/v053-'+label+'.csv','utf8')
        .trim().split(/\r?\n/).slice(1).map(r=>r.split(','));
      const links53=table53('links');
      const visible53=await page.evaluate(()=>{
        const route=document.getElementById('linkRoute'),build=document.getElementById('linkBuild');
        const numbers=id=>document.getElementById(id).textContent.replace(/,/g,'').match(/\d+/g).map(Number);
        const rows=[];
        for(let t=0;t<5;++t)for(let n=0;n<7;++n){
          route.selectedIndex=t;build.selectedIndex=(n+1)%7;
          route.dispatchEvent(new Event('change'));
          rows.push([...numbers('linkSample'),...numbers('linkStats')]);
        }
        return rows;
      });
      assert.deepEqual(visible53,links53.map(row=>row.slice(2).map(Number)));
      await page.locator('#audit53').scrollIntoViewIfNeeded();
      await screenshot('links53');await page.locator('#scoring53 summary').click();
      const scores53=await page.locator('#scoreNames53 dt').evaluateAll(items=>items.flatMap(e=>
        e.nextElementSibling.textContent.split('、').map(name=>[name,parseInt(e.textContent)])));
      assert.deepEqual(scores53.sort(),table53('weights').map(r=>[r[1],+r[2]]).sort());
      await page.locator('#scoring53 summary').click();
      const data51=label=>fs.readFileSync('docs/trials/'+(['weights','subsets'].includes(label)?'v051-':'v052-')+label+'.csv','utf8')
        .trim().split(/\r?\n/).slice(1).map(r=>r.split(','));
      const subsets51=data51('subsets');
      const weights51=data51('weights');
      const trial51=await page.evaluate(()=>{
        const group=document.getElementById('policyBranch'),current=()=>document.querySelector('#choiceResult div:nth-child(2) small').textContent;
        const boxes=[...document.querySelectorAll('#choices51 input')];
        const results=[];
        for(let branch=0;branch<7;branch++){
          group.selectedIndex=branch;
          for(let mask=0;mask<64;mask++){
            boxes.forEach((b,i)=>b.checked=!!(mask&(1<<i)));
            group.dispatchEvent(new Event('change'));
            results.push(current());
          }
        }
        group.selectedIndex=0;
        group.dispatchEvent(new Event('change'));
        return results;
      });
      assert.equal(trial51.length,448);
      for(let i=0;i<448;i++){
        const branch=i>>6,mask=i%64;
        assert.equal(trial51[i],subsets51[mask][branch?26+branch:8]+' / '+(branch?960:5760));
      }
      const current51=page.locator('#choiceResult div').nth(1);
      await page.locator('#plain51').click();assert.match(await current51.innerText(),/9\.97%/);
      await page.locator('#choices51 input').first().check();assert.match(await current51.innerText(),/18\.82%/);
      await page.locator('#three51').click();assert.match(await current51.innerText(),/44\.57%/);
      assert.deepEqual(await page.locator('#choices51 input').evaluateAll(nodes=>nodes.map(n=>n.checked)),
        [true,false,true,false,false,true]);
      await page.locator('#all51').click();assert.match(await current51.innerText(),/55\.31%/);
      await page.locator('#choiceCard').scrollIntoViewIfNeeded();await screenshot('policy');
      await page.locator('#scoring51 summary').click();
      const grades=await page.locator('#scoreNames dd').allInnerTexts();
      assert.equal(grades.join('、').split('、').length,58);
      for(const [,name,score]of weights51)assert.ok(grades[[10,9,8,7,6,4].indexOf(+score)].split('、').includes(name));
      await page.locator('#scoreNames').scrollIntoViewIfNeeded();await screenshot('weights');
      await page.locator('#scoring51 summary').click();
      const curve51=data51('high-stops');
      for(const [i,label] of ['合计','重炮压制','破蟹连射','盾壁反击','盾炮轮转','赏金火力','财富积累','随机','补货','避险'].entries()){
        await page.selectOption('#tideGroup',{index:i});
        const labels=await page.locator('#tideList em').allInnerTexts();
        assert.equal(labels.length,10);
        const paired=curve51.filter(r=>r[1]===label);
        for(let v=0;v<2;v++){
          const series=paired.slice(30*v,30*v+30);
          for(const [j,[a,b]]of [[0,10],[10,19],[19,20],[20,29],[29,30]].entries()){
            const lost=series.slice(a,b).reduce((s,x)=>s+Number(x[6]),0);
            assert.equal(labels[2*j+v],lost+' 局 · '+(lost*100/+series[a][3]).toFixed(2)+'%');
          }
        }
      }
      await page.selectOption('#tideGroup',{index:0});
      await page.locator('#tideCard').scrollIntoViewIfNeeded();await screenshot('tide-curve');
      const waves52=data51('high-waves');
      assert.equal(waves52.length,80);
      const trips52=data51('high-elites');
      for(const policy of ['普通','主动配装']){
        await page.selectOption('#elitePolicy',{label:policy});
        for(const [index,foe] of ['合计','沉舰鲸','铁拳虾','幽帆号'].entries()){
          await page.selectOption('#eliteRival',{index});
          const cards=await page.locator('#eliteGrid .test52').evaluateAll(nodes=>nodes.map(node=>
            [node.querySelector('strong').textContent,node.querySelector('small').textContent]));
          assert.equal(cards.length,10);
          assert(await page.locator('#eliteGrid > span').evaluateAll(nodes=>nodes.every(el=>{
            const range=document.createRange();
            range.selectNodeContents(el);
            return el.scrollWidth<=el.clientWidth && range.getClientRects().length===1;
          })));
          const description=await page.locator('#eliteResult').innerText();
          for(const [v,ver] of ['0.5.1','0.5.2'].entries()){
            const trip=trips52.find(r=>r[0]===policy&&r[1]===ver&&r[2]==='六派合计');
            assert(description.includes((100*trip[4]/5760).toFixed(2)+'%'));
            const points=waves52.filter(r=>r[0]===policy&&r[1]===ver&&r[3]===foe);
            assert.equal(points.length,5);
            for(const [j,row]of points.entries()){
              assert.deepEqual(cards[2*j+v],[(100*row[5]/row[4]).toFixed(2)+'%',row[5]+' / '+row[4]]);
            }
          }
          assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
        }
      }
      await page.selectOption('#elitePolicy',{index:0});
      await page.selectOption('#eliteRival',{index:0});
      const insurance=data51('insurance').find(r=>r[0]==='财富积累'&&r[1]==='10'&&r[2]==='20'&&r[3]==='合计');
      for(const n of insurance.slice(5,7))assert((await page.locator('#insuranceNote').innerText()).includes(Number(n).toLocaleString('zh-CN')));
      await page.locator('#eliteCard').scrollIntoViewIfNeeded();await screenshot('elite-curve');
      await page.locator('#olderRules > summary').click();
      const study=(label,kind='branches')=>{
        const prefix=label==='prior-force10'?'v048-candidate-equipped':'v049-'+label;
        const lines=fs.readFileSync('docs/trials/'+prefix+(kind?'-'+kind:'')+'.csv','utf8').trim().split(/\r?\n/);
        return lines.slice(1).map(line=>line.split(','));
      };
      const combined=study('combined','');
      const rates=label=>study(label);
      for(const [index,sample] of ['main14','hold14','prior-main14','main10','short7'].entries()){
        await page.selectOption('#trialCohort',{index});
        const stats=rates(sample);
        const table=await page.locator('#trialBody tr').evaluateAll(rows=>rows.map(r=>Array.from(r.querySelectorAll('span'),el=>el.textContent)));
        assert.equal(table.length,6);
        for(let i=0;i<6;++i)assert.deepEqual(table[i],[12,6,0].map(offset=>stats[i+offset][9]));
      }
      await page.selectOption('#trialCohort',{index:5});
      assert.match(await page.locator('#lengthNote').innerText(),/38,880 局里有 38,659 局/);
      const pooled=await page.locator('#trialBody tr').evaluateAll(rows=>rows.map(r=>Array.from(r.querySelectorAll('span'),e=>e.textContent)));
      for(let i=0;i<6;i++)assert.deepEqual(pooled[i],[0,7,14].map(j=>combined[i+j][7]));
      const strategies=[['two14','three14','four14','force14'],
        ['prior-force14','force14','hold-force14'],
        ['prior-elite14','elite14','hold-elite14'],
        ['prior-force10','force10','hold-force10']];
      for(const [index,methods] of strategies.entries()){
        await page.selectOption('#trialPolicy',{index});
        const table=await page.locator('#pursuitBody tr').evaluateAll(rows=>rows.map(r=>Array.from(r.querySelectorAll('span'),el=>el.textContent)));
        assert.equal(table.length,6);
        const samples=methods.map(rates);
        for(let i=0;i<6;++i){
          const expected=samples.map(sheet=>sheet[i][9]);
          if(index)expected.push(combined[14+index*7+i][7]);
          assert.deepEqual(table[i],expected);
        }
      }
      await page.selectOption('#trialCohort',{index:5});await page.selectOption('#trialPolicy',{index:1});
      await page.locator('#crewStudy').scrollIntoViewIfNeeded();await screenshot('pressure');
      for(const [index,cap] of [14,10].entries()){
        await page.selectOption('#riskLength',{index});
        const series=['prior-force','force','hold-force'].map(label=>study(label+cap,'curve'));
        for(let k=0;k<=6;k++){
          await page.selectOption('#riskBranch',{index:k});
          const table=await page.locator('#riskBody tr').evaluateAll(rows=>rows.map(r=>Array.from(r.cells).slice(1).map(c=>[c.querySelector('span').textContent,c.querySelector('small').textContent])));
          assert.equal(table.length,7);
          for(let j=0;j<7;j++)assert.deepEqual(table[j],series.map(group=>{
            const row=group[18*k+11+j];
            return [row[8],row[7]+'/'+row[5]];
          }));
        }
        const foes=['force','hold-force'].map(label=>study(label+cap,'foes'));
        const totals=await page.locator('#foeRisk tr').evaluateAll(rows=>rows.map(r=>Array.from(r.querySelectorAll('small'),e=>e.textContent)));
        assert.equal(totals.length,3);
        for(let i=0;i<3;i++)for(let j=0;j<3;j++){
          const sum=k=>foes.reduce((s,group)=>s+Number(group[6+3*j+i][k]),0);
          assert.equal(totals[i][j],sum(5)+'/'+sum(4));
        }
      }
      await page.selectOption('#riskBranch',{index:0});await page.selectOption('#riskLength',{index:0});
      await page.locator('#encounterRisk').scrollIntoViewIfNeeded();await screenshot('encounters');
      const longRuns=fs.readFileSync('docs/trials/v049-long-chains.csv','utf8').trim().split(/\r?\n/).slice(1).map(row=>row.split(','));
      for(let i=0;i<=6;i++){
        await page.selectOption('#longBranch',{index:i});
        const table=await page.locator('#longBody tr').evaluateAll(rows=>rows.map(r=>Array.from(r.querySelectorAll('small'),el=>el.textContent)));
        const count=k=>longRuns[k][i?i+2:9]+'/'+(i?200:1200);
        assert.deepEqual(table,[0,1,2,3].map(k=>[count(k),count(k+4)]));
      }
      await page.selectOption('#longBranch',{index:0});
      await page.locator('#longStudy').scrollIntoViewIfNeeded();await screenshot('long');
      async function compareOptions(max,hard){
        const rows=fs.readFileSync(`docs/trials/plans-${max}.csv`,'utf8').trim().split(/\r?\n/);
        const keys=rows.shift().split(',');
        const table=await page.locator('#planRows tr').evaluateAll(trs=>trs.map(tr=>[...tr.cells].slice(1).map(c=>Number(c.textContent))));
        assert.equal(table.length,7);
        for(let i=0;i<7;i++){
          const selected=rows.map(s=>s.split(',').map(Number)).filter(r=>r[0]===hard && r[2]===i);
          assert.equal(selected.length,3);
          assert.deepEqual(table[i],['wins','final','switches','shuffles'].map(k=>selected.reduce((n,r)=>n+r[keys.indexOf(k)],0)));
        }
      }
      await compareOptions(7,0);
      const wins=()=>page.locator('#liveResults h3 b').allInnerTexts();
      assert.deepEqual(await wins(),trial(7,'平潮零建设','买').wins);
      await page.selectOption('#length',{index:1});
      assert.deepEqual(await wins(),trial(10,'平潮零建设','买').wins);await compareOptions(10,0);
      await page.selectOption('#tide',{index:1});await page.selectOption('#buy',{index:1});
      assert.deepEqual(await wins(),trial(10,'涨潮满建设','存').wins);
      assert.deepEqual(await page.locator('#liveDelta td:last-child').allInnerTexts(),trial(10,'涨潮满建设','存').income);
      await compareOptions(10,1);
      await page.selectOption('#length',{index:0});await compareOptions(7,1);
      await page.locator('details summary').last().click();
      assert.deepEqual(await page.locator('#trials .proposed b').allInnerTexts(),['215','204','197']);
      assert.deepEqual(await page.locator('#economy td:last-child').allInnerTexts(),['0.23','0.11','0.49']);
      await page.selectOption('#mode',{index:1});await page.selectOption('#shop',{index:1});
      assert.deepEqual(await page.locator('#trials .proposed b').allInnerTexts(),['95','74','50']);
      assert.deepEqual(await page.locator('#economy td:last-child').allInnerTexts(),['1.90','2.32','1.92']);
      await nav.nth(2).click();await page.locator('#tryRefresh').click();
      assert(await page.locator('#demo').isVisible());
      await page.reload();
      assert(await page.locator('#demo').isVisible());
      assert.equal(await page.evaluate(()=>localStorage.length),0);
      await page.goto(url+'#folio57');await page.reload();
      assert.equal(await nav.nth(2).getAttribute('aria-pressed'),'true');
      assert(await page.locator('#piece57').isVisible());
      for(const target of ['rates60','flags58','growth58','map56','ratesStudy56','map55','ratesStudy55','choiceCard','tideCard','scoring51','eliteCard']){
        await page.goto(url+'#'+target);await page.reload();
        assert.equal(await nav.nth(3).getAttribute('aria-pressed'),'true');
        assert(await page.locator('#'+target).isVisible());
        if(target==='scoring51')assert(await page.locator('#scoreNames').isVisible());
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      }
      if(w===390 && process.argv[2]){
        const release=(await page.locator('header small').innerText()).split('/').at(-1).trim();
        await page.locator('a.play').click();
        await page.waitForFunction(()=>document.querySelector('#msg')?.hidden && document.querySelector('canvas')?.width===360,null,{timeout:8500});
        const source=url===pathToFileURL(path.resolve('docs/captains.html')).href;
        assert.equal(page.url(),new URL((source?'../exports/'+release+'/':'')+'MistHarbor.html',url).href);
      }
      assert.deepEqual(errors,[]);
      await page.close();
    }
    console.log('PASS nine active skills, 288 paired 0.6.0 rows, 952 matched 0.5.9 route and loadout rows, 504 career points, 546 matched 0.5.8 mission and flag rows, 288 growth records, nine titles, 0.5.7 voyage, replay, spending and career panels, 0.5.5 and 0.5.6 in 256 views, 2x64 routes and 720 stops, spell ranks and refunds, six-branch 0.5.3 figures, 35 equipment summaries, 448 decision profiles, 58 current and 58 historical weights, 100 High Tide stage comparisons, 80 per-rival High Tide points, 288 single and 720 paired combat examples, three role tabs, four sections, 320/390/1200 px, reroll confirmation, shop, rest, calculator and trial filters');
  } finally {await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
