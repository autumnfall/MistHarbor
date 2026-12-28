// Compare the visible HTML with the CSV files on disk, including denominators,
// previous-version markers and the bands for every length and provisioning rule.
const assert=require('node:assert/strict');
const fs=require('node:fs');
module.exports=async(page,shot,dir='docs/trials')=>{
  const read=id=>{
    const lines=fs.readFileSync(dir+'/v059-'+id+'.csv','utf8').trim().split(/\r?\n/);
    const fields=lines.shift().split(',');
    return lines.map(line=>{
      const raw=line.split(',');
      assert.equal(raw.length,fields.length);
      return Object.fromEntries(fields.map((field,i)=>[field,raw[i]]));
    });
  };
  const result=await page.evaluate(()=>{
    const el=id=>document.getElementById(id+'59');
    const check=(v,msg)=>{if(!v)throw new Error(msg);};
    function choose(id,value){
      const e=el(id);
      check(!e.disabled && !e.closest('label').hidden,id+' hidden');
      e.value=String(value);
      e.dispatchEvent(new Event(e.type==='range'?'input':'change'));
      check(e.value===String(value),id+' lost '+value);
    }
    const buttons=list=>Array.from(el(list).querySelectorAll('button'));
    const select=(id,b)=>{
      b.querySelector('b').click();
      const active=buttons(id).filter(k=>k.getAttribute('aria-pressed')==='true');
      check(active.length===1 && b===active[0],id+' must select exactly one row');
    };
    const n=text=>Number(text.replace(/[ ,]/g,''));
    const bars={},growth={};
    const bounds=()=>{
      const holder=el('bars');
      check(holder.scrollWidth<=holder.clientWidth+1,'bars overflow');
      check(document.documentElement.scrollWidth<=innerWidth,'body overflow');
    };
    choose('suite','rates');choose('tide',0);choose('suite','flags');
    check(el('tide').value==='2' && el('tide').options[0].disabled,'flags need a higher tide');
    const branches=[0,1,2,3,4,5,6],both=['555','532'],openings=['rotate','fixed'];
    for(const [s,tides,routes,plans,tags,packs] of [
      ['rates',[0,1,2],both,openings,['routes','long'],['tide','route','mode','limit']],
      ['curve',[1,2],[null],openings,['curve'],['tide','mode','hero']],
      ['supply',[1,2],both,['open'],['supply'],['tide','route','hero']],
      ['cargo',[1,2],both,['carry'],['cargo'],['tide','route','hero']],
      ['flags',[1,2],both,openings,['flags'],['tide','route','mode','hero']],
      ['port',[0],both,['port'],['empty','grown'],['route','hero','port']]
    ]){
      choose('suite',s);
      for(const id of ['tide','route','mode','limit','hero','port']){
        const on=packs.includes(id);
        check(el(id).disabled!==on && el(id).closest('label').hidden!==on,s+' '+id+' visibility');
      }
      for(const tide of tides)for(const route of routes)for(const plan of plans)for(const tag of tags){
        if(s!=='port')choose('tide',tide);
        if(route)choose('route',route);
        if(packs.includes('mode'))choose('mode',plan);
        if(s==='rates')choose('limit',tag);
        if(s==='port')choose('port',tag);
        for(const k of s==='rates'?[0]:branches){
          if(s!=='rates')choose('hero',k);
          const items=buttons('bars');
          check(items.length===({rates:7,supply:7,cargo:3,flags:4,port:5,curve:5})[s],s+' count');
          check(el('condition').textContent.includes(['平潮','涨潮','黑潮'][tide]),s+' tide');
          for(const b of items){
            const id=b.dataset.id,arm=['rates','curve'].includes(s)?'v59':s==='port'?tag:id;
            const suite=s==='port'?'first'+id:tag;
            const key=[suite,['平潮','涨潮','黑潮'][tide],route||id,plan,arm,(s==='rates'?+id:k)-1].join('/');
            check(!bars[key],'duplicate '+key);
            select('bars',b);
            const legs=Array.from(el('fate').children,e=>{
              const counts=Array.from(e.querySelectorAll('b'),cell=>n(cell.textContent));
              return [e.querySelector('strong').textContent,...counts];
            });
            const marker=b.querySelector('i');
            const tail=el('outcome').textContent;
            const fin=/平均支出 ([\d.]+) 金，结束时剩 ([\d.]+) 金/.exec(tail);
            check(fin&&tail.includes('局到达终王'),key+' missing details');
            const interval=el('diff').textContent.match(/95% 区间为 ([+−\d.]+) 至 ([+−\d.]+)/);
            bars[key]={
              label:b.firstElementChild.textContent,rate:b.querySelector('b').firstChild.textContent,
              pair:b.querySelector('small').textContent.split('/').map(n),legs,
              gap:b.querySelector('em').textContent,ref:marker?parseFloat(marker.style.getPropertyValue('--ref')):null,
              spend:fin.slice(1),band:interval?interval.slice(1):null,
              previous:el('diff').textContent.includes('0.5.8 通关')
            };
          }
        }
      }
      bounds();
    }
    for(const style of ['tour','climb']){
      choose('style',style);
      for(let round=1;round<=36;++round){
        choose('round',round);
        check(el('roundLabel').textContent==='第 '+round+' 局','round');
        for(const metric of ['n','all','w','med']){
          choose('metric',metric);
          for(const b of buttons('policies')){
            const id=b.dataset.id,key=[style,id,round].join('/');
            const card=growth[key]||(growth[key]={});
            card[metric]=b.querySelector('b').firstChild.textContent;
            if(metric!=='w')continue;
            select('policies',b);
            card.honors=Array.from(el('honors').children,e=>n(e.querySelector(':scope > span').textContent.split('/')[0]));
            card.sums=['captains','lights'].flatMap(k=>Array.from(el(k).querySelectorAll('.counts58 b'),cell=>n(cell.textContent)));
            card.compare=el('captains').textContent.includes('累计通关率变化');
            check(el('lights').textContent.includes('结余 '),'balance statement');
          }
        }
      }
    }
    return {bars,growth};
  });
  const key=(suite,r,arm=r.arm)=>[suite,r.tide,r.route,r.build,arm,r.branch].join('/');
  const percent=(w,n)=>+n?(100*w/n).toFixed(2)+'%':'—';
  const signed=x=>(x>0?'+':x<0?'−':'')+Math.abs(x).toFixed(2);
  const selected=new Set();
  for(const suite of ['routes','long','curve','first6','first7','first8','first10','first14','supply','cargo','flags']){
    const raw=read(suite),index=new Map(raw.map(r=>[key(suite,r),r]));
    const rates=['routes','long'].includes(suite);
    for(const r of raw){
      if(r.arm==='v58')continue;
      const k=key(suite,r);
      const info=result.bars[k],ref=index.get(key(suite,r,r.base));
      assert.ok(info,k);
      selected.add(k);
      if(rates)assert.equal(info.label,r.name,k);
      assert.equal(info.rate,percent(r.wins,r.runs),k);
      assert.deepEqual(info.pair,[+r.wins,+r.runs],k);
      assert.equal(info.previous,rates,k);
      const legs=[1,2,3].map(j=>{
        const start=+r['entered'+j],gate=+r['gate'+j],end=+r['survived'+j];
        return [percent(end,start),start-gate,gate-end,end];
      });
      assert.deepEqual(info.legs,legs,k);
      assert.deepEqual(info.spend,[(r.paid/r.runs).toFixed(1),(r.gold/r.runs).toFixed(1)],k);
      const intro=suite.startsWith('first');
      if(suite==='curve'||intro){
        assert.equal(info.ref,null,k);
        assert.equal(info.gap,intro?Number((r.cells/r.turns).toFixed(3)).toFixed(1)+' 格':percent(r.gate3,r.runs),k);
      }else{
        assert.ok(Math.abs(info.ref-100*ref.wins/ref.runs)<1e-6,k);
        assert.equal(info.gap,r.arm===r.base?'对照':signed(r.diff),k);
        assert.deepEqual(info.band,r.arm===r.base?null:[signed(r.low95),signed(r.high95)],k);
      }
    }
  }
  assert.equal(selected.size,952);
  assert.equal(Object.keys(result.bars).length,selected.size);
  assert.equal(Object.keys(result.growth).length,504);
  for(const r of read('growth')){
    const k=[r.节奏,r.委托策略,r.航次].join('/');
    const title=Object.keys(r).filter(s=>/^(炮手|铁卫|私掠者).+称号$/.test(s)).map(s=>+r[s]);
    const med=Number(r.余额中位数).toLocaleString('en-US');
    assert.deepEqual(result.growth[k],{
      n:r.全预领+' 港',all:r.全称号+' 港',w:percent(r.累计通关,r.账号*r.航次),med:med+' 灯',
      honors:title,sums:[r.满建设,r.全预领,r.全称号,r.累计接取,r.累计交付,r.累计升旗].map(Number),
      compare:r.委托策略.endsWith('-aim')
    },k);
  }
  await page.selectOption('#suite59','rates');
  await page.selectOption('#tide59','2');
  await page.selectOption('#mode59','fixed');
  await page.selectOption('#route59','532');
  await page.selectOption('#limit59','routes');
  await page.locator('#bars59 button[data-id="2"]').click();
  await page.locator('#rates59').evaluate(e=>e.scrollIntoView());
  await shot('convoy-rates');
  await page.selectOption('#suite59','supply');
  await page.selectOption('#hero59','0');
  await page.locator('#bars59 button[data-id="flask"]').click();
  await page.locator('#rates59').evaluate(e=>e.scrollIntoView());
  await shot('convoy-supply');
  await page.selectOption('#style59','tour');await page.selectOption('#metric59','all');
  await page.locator('#round59').fill('36');
  await page.locator('#policies59 button[data-id="free-aim"]').click();
  await page.locator('#growth59').evaluate(e=>e.scrollIntoView());
  assert.match(await page.locator('#lastOrders59').textContent(),/守潮铁卫.*3 个港口.*92 个.*6 蓝/);
  await shot('convoy-career');
};
