// Read the public, aggregate CSVs independently of the handbook generator.
const fs=require('node:fs'),assert=require('node:assert/strict');
module.exports=async function testRates(page,screenshot,version){
  const load=(name,id=version)=>fs.readFileSync('docs/trials'+'/v'+id+'-'+name+'.csv','utf8')
      .trim().split(/\r?\n/).slice(1).map(row=>row.split(','));
  const names=['重炮压制','破蟹连射','盾壁反击','盾炮轮转','赏金火力','财富积累','合计'];
  const seas=['平潮','涨潮','黑潮'];
  const routes=load('routes'),orders=load('orders'),packs=load('packs'),harms=load('attrition');
  const table=(items,title)=>items.map(r=>[title(r),(100*(+r[8])/(+r[7])).toFixed(2)+'%',r[8]+'/'+r[7]]);
  await page.locator('#ratesStudy55').scrollIntoViewIfNeeded();
  await page.selectOption('#version56',version);
  await page.selectOption('#routeVersion56',version);
  await page.selectOption('#kind55','routes');
  await page.selectOption('#tide55','黑潮');
  await page.selectOption('#cond55',{index:4});
  const change=await page.locator('#rates55 em').allTextContents();
  if(version==='056'){
    const rates=id=>load('routes',id).filter(r=>r[0]==='黑潮' && r[1]==='5' && r[2]==='14' && r[3]==='主动配装');
    const old=rates('055');
    assert.deepEqual(change,rates('056').map((r,i)=>{
      const slope=100*(+r[8]-old[i][8])/r[7];
      return slope?(slope>0?'↑ ':'↓ ')+Math.abs(slope).toFixed(2):'持平';
    }));
  }else assert.equal(change.length,0);
  assert.equal(await page.locator('#kind55').inputValue(),'routes');
  assert.equal(await page.locator('#tide55').inputValue(),'黑潮');
  await screenshot('six-flow-'+version);
  const panels=await page.evaluate(()=>{
    const el=id=>document.getElementById(id+'55');
    const set=(id,value)=>{const e=el(id);e.value=value;e.dispatchEvent(new Event('change'));};
    const panels=[];
    const capture=()=>{
      const lines=Array.from(el('rates').children,e=>[e.firstChild.textContent,e.querySelector('strong').textContent,
        e.querySelector('small').textContent.replaceAll(',','').replaceAll(' ','')]);
      const risks=el('risk').hidden?[]:[...el('risk').querySelectorAll('i')].map(e=>e.title);
      if([...el('bench').querySelectorAll('select')].some(s=>!s.closest('[hidden]') && s.getBoundingClientRect().right>innerWidth)
          ||document.documentElement.scrollWidth>innerWidth)throw new Error('0.5.5 playtest overflow');
      panels.push([el('kind').value,el('tide').value,el('branch').value,el('cond').value,lines,risks]);
    };
    for(const mode of ['routes','orders','packs','new','path']){
      set('kind',mode);
      const locked=mode==='packs'||mode==='new';
      if(el('tide').disabled!==locked)throw new Error('Unclear tide constraint');
      for(const tide of locked?[el('tide').value]:[...el('tide').options].map(o=>o.value)){
        if(!locked)set('tide',tide);
        for(const branch of mode==='routes'?[6]:[0,1,2,3,4,5,6]){
          set('branch',branch);
          if(el('cond').closest('[hidden]'))capture();
          else for(const option of el('cond').options){set('cond',option.value);capture();}
        }
      }
    }
    return panels;
  });
  let i=0,riskCount=0;
  const checks=routes.filter(r=>r[4]==='未开启'&&r[3]!=='零建设');
  const seen=new Set();
  for(const [kind,tide,b,c,actual,risks] of panels){
    assert(seas.includes(tide));
    const match=r=>r[0]===tide && r[6]===names[b];
    let wanted;
    if(kind==='routes'){
      const group=checks.filter(r=>r[0]===tide).slice(7*i,7*i+7);
      if((i+1)*7===checks.filter(r=>r[0]===tide).length)i=0;else ++i;
      wanted=table(group,r=>r[6]);
      const [sea,limit,cap,mode]=group[0];
      if(cap==='14'&&mode==='主动配装'){
        const deaths=harms.filter(r=>r[0]===sea && r[1]===limit);
        assert.equal(risks.length,30);riskCount+=30;
        assert.deepEqual(risks,deaths.map(r=>'第 '+r[2]+' 站，'+r[4]+' / '+r[3]+' 沉没，'+(100*r[4]/r[3]).toFixed(2)+'%'));
      }else assert(!risks.length);
    }else if(kind==='orders')wanted=table(orders.filter(match),r=>r[4]);
    else if(kind==='packs'){
      assert.equal(tide,'黑潮');wanted=table(packs.filter(r=>match(r)&&r[1]===c),r=>r[5]);
    }else if(kind==='new'){
      assert.equal(tide,'平潮');wanted=table(routes.filter(r=>match(r)&&r[3]==='零建设'),r=>'每笔 ≤ '+r[2]+' 格');
    }else if(kind==='path'){
      wanted=c==='0'?table(checks.filter(r=>match(r)&&r[2]==='14'&&r[1]==='5'),r=>r[3]):
        table(checks.filter(r=>match(r)&&r[2]===c&&r[3]==='主动配装'),r=>'每海 '+r[1]+' 强敌');
    }
    assert(wanted.length && !seen.has([kind,tide,b,c].join('/')));
    seen.add([kind,tide,b,c].join('/'));
    assert.deepEqual(actual,wanted,[kind,tide,b,c].join('/'));
  }
  assert.equal(riskCount,360);
  assert.equal(panels.length,30+7*(3+2+1+8));
  await page.selectOption('#kind55','orders');
  await page.locator('#bench55').scrollIntoViewIfNeeded();
  await screenshot('challenges-'+version);
  await page.selectOption('#kind55','packs');
  await screenshot('supplies-'+version);
  const plans=load('itineraries').filter(r=>r[1]==='合计');
  const extra=load('hold').filter(r=>r[1]==='合计');
  const map=await page.evaluate(()=>{
    const field=id=>document.getElementById(id);
    let result=[];
    for(let i=2;i<=5;i++){
      const first=field('first55');first.value=i;first.dispatchEvent(new Event('change'));
      if(field('sail55').querySelectorAll('button').length!==16)throw Error('Missing 4-by-4 choices');
      for(let j=2;j<=5;j++)for(let k=2;k<=5;k++){
        const code=''+i+j+k;
        field('sail55').querySelector('[data-route="'+code+'"]').click();
        const active=Array.from(field('sail55').querySelectorAll('button[aria-pressed="true"]'));
        if(active.length!==1 || active[0].dataset.route!==code || active[0].scrollWidth>active[0].clientWidth ||
              document.documentElement.scrollWidth>innerWidth)throw new Error('Route selection '+code+' at '+innerWidth);
        const detail=Array.from(field('dead55').children,e=>+e.textContent.split(' ').pop());
        result.push([code,active[0].textContent,field('travel55').textContent,field('verify55').textContent,detail]);
      }
    }
    field('sail55').querySelector('[data-route="522"]').click();return result;
  });
  assert.equal(map.length,64);
  for(const [i,[code,button,travel,verify,deaths]] of map.entries()){
    const row=plans[i],follow=extra.find(r=>r[0]===code);
    assert.equal(code,row[0]);
    assert.equal(button,(+row[3]*100/270).toFixed(1)+'%');
    assert(travel.includes('通关 '+row[3]+' 局，通关率 '+(+row[3]*100/270).toFixed(2)+'%'));
    assert.deepEqual(deaths,[5,6,7,8,3].map(j=>+row[j]));
    if(follow)assert(verify.includes(follow[3]+' / 1,080，通关率 '+(+follow[3]*100/1080).toFixed(2)+'%'));
    else assert.equal(verify,'本路线只有首批模拟。');
  }
  await page.locator('#map55').scrollIntoViewIfNeeded();
  await screenshot('route-map-'+version);
  assert.match(await page.locator('#change56').innerText(),/复测.*↓ 13\.43 个百分点/);

};
