// Compare the offline table with the independent aggregate files. Exercise
// every available filter, including transitions between mismatched cohorts.
const fs=require('node:fs'),assert=require('node:assert/strict');
module.exports=async (page,shot,dir='docs/trials')=>{
  const read=key=>{
    const lines=fs.readFileSync(dir+'/v058-'+key+'.csv','utf8').trim().split(/\r?\n/);
    const fields=lines.shift().split(',');
    return lines.map(line=>{
      const raw=line.split(',');
      assert.equal(raw.length,fields.length);
      return Object.fromEntries(fields.map((k,i)=>[k,raw[i]]));
    });
  };
  const result=await page.evaluate(()=>{
    const el=id=>document.getElementById(id+'58');
    const choose=(id,val)=>{
      const elem=el(id);
      elem.value=String(val);
      elem.dispatchEvent(new Event(elem.type==='range'?'input':'change'));
      if(elem.value!==String(val))throw new Error(id+' failed to select '+val);
    };
    const list=id=>Array.from(el(id).querySelectorAll('button'));
    const number=s=>Number(s.replace(/[% ,]/g,''));
    const checks=(id,pressed)=>{
      const enabled=list(id).filter(b=>b.getAttribute('aria-pressed')==='true');
      if(enabled.length!==1||enabled[0]!==pressed)throw new Error(id+' pressed state');
    };
    const bars={},growth={};
    choose('suite','baseline');choose('tide',0);
    choose('suite','flags');
    if(el('tide').value!=='2'||!el('tide').options[0].disabled)throw new Error('tide reset');
    choose('kit',1);choose('tide',1);
    choose('suite','long');
    if(!el('tide').disabled||el('tide').value!=='2'||el('kit').value!=='1')throw new Error('long restrictions');
    choose('suite','baseline');
    if(!el('kit').disabled||el('kit').value!=='0')throw new Error('kit reset');
    for(const [suite,tides,builds] of [['baseline',[0,1,2],[0]],['flags',[1,2],[0,1]],['long',[2],[0,1]]]){
      choose('suite',suite);
      for(const tide of tides)for(const route of ['555','532'])for(const build of builds)for(let b=0;b<=6;b++){
        choose('tide',tide);choose('route',route);choose('kit',build);choose('branch',b);
        const items=list('flagsList');
        if(items.length!==(suite==='baseline'?5:4))throw new Error('policy rows');
        for(const button of items){
          const code=button.dataset.id;
          button.querySelector('b').click();checks('flagsList',button);
          const legs=Array.from(el('legs').children,card=>{
            const tally=Array.from(card.querySelectorAll('b'),x=>number(x.textContent));
            const paid=/达标 ([\d,]+) · 交付 ([\d,]+)达标后沉船 ([\d,]+)/.exec(card.textContent);
            if(paid){
              if(number(paid[1])-number(paid[2])!==number(paid[3]))throw new Error('lost after credit');
              tally.push(number(paid[1]),number(paid[2]));
            }else tally.push(0,0);
            return tally;
          });
          const key=[suite,el('tide').selectedOptions[0].text,route,build,code,b-1].join('-');
          const hint=el('plan').textContent;
          if(!hint.includes(el('branch').selectedOptions[0].text))throw new Error('missing branch');
          const deltas=button.querySelector('em').textContent;
          const impact=el('costs').textContent.match(/海险的有 ([\d,]+) 局，影响黄金舰队的有 ([\d,]+) 局/);
          const costs=el('costs').textContent.match(/平均付 ([\d.]+) 灯火，委托带回 ([\d.]+)/);
          bars[key]=[button.querySelector('b').firstChild.textContent,
            ...button.querySelector('small').textContent.split('/').map(number),legs,deltas,
            impact?impact.slice(1).map(number):null,costs?costs.slice(1).map(Number):null];
        }
      }
    }
    for(const style of ['tour','climb']){
      choose('style',style);
      for(let n=1;n<=36;n++){
        choose('round',n);
        if(el('roundLabel').textContent!=='第 '+n+' 局')throw new Error('round');
        for(const metric of ['n','med','win','titles']){
          choose('metric',metric);
          for(const button of list('careerList')){
            const key=[style,button.dataset.id,n].join('-');
            if(!growth[key])growth[key]={};
            const card=growth[key];
            card[metric]=button.querySelector('b').firstChild.textContent;
            if(metric!=='n')continue;
            button.click();checks('careerList',button);
            const book=el('book').textContent;
            if(book.includes('−0'))throw new Error('negative zero');
            const stats=Array.from(el('book').querySelectorAll('b'),x=>number(x.textContent));
            const totals=el('accounts').textContent.match(/满建设 (\d+) 个 · 集齐九称号 (\d+) 个/);
            card.titlesByHero=Array.from(el('titleGrid').children,item=>[item.querySelector('small').textContent.replace(' · ','')+'称号',number(item.querySelector('span').textContent.split('/')[0])]);
            card.detail=[...stats,...totals.slice(1).map(Number),number(book.match(/合计结余 ([\d,]+)/)[1])];
          }
        }
      }
    }
    return {bars,growth};
  });
  const num=v=>Number(v).toLocaleString('en-US');
  const sign=x=>x>0?'+'+x.toFixed(2):x<0?'−'+(-x).toFixed(2):'0.00';
  assert.equal(Object.keys(result.bars).length,546);
  assert.equal(Object.keys(result.growth).length,288);
  for(const suite of ['baseline','flags','long'])for(const r of read(suite)){
    const key=[suite,r.tide,r.route,r.loadout,r.policy,r.branch].join('-');
    const seas=[1,2,3].map(s=>['entered','gate','survived','ready','delivered'].map(k=>Number(r[k+s])));
    const ctrl=r.policy===(suite==='baseline'?'old':'000');
    const drops=r.policy==='old'||(+r.branch>=0&&+r.branch<4)?null:[+r.insurance,+r.fleet];
    const avg=v=>Number((v/r.runs).toFixed(1));
    const costs=['000','old'].includes(r.policy)?null:[avg(r.flagCost),avg(3*seas.reduce((sum,s)=>sum+s[4],0))];
    assert.deepEqual(result.bars[key],[(100*r.wins/r.runs).toFixed(2)+'%',+r.wins,+r.runs,seas,ctrl?'对照':sign(+r.diff),drops,costs],key);
  }
  for(const r of read('growth')){
    const key=[r.节奏,r.委托策略,r.航次].join('-');
    assert.deepEqual(result.growth[key],{n:r.全预领+' / '+r.账号,med:num(r.余额中位数)+' 灯火',
      win:(100*r.累计通关/(r.航次*r.账号)).toFixed(1)+'%',titles:(r.称号合计/r.账号).toFixed(2)+' 个',
      titlesByHero:Object.keys(r).filter(k=>k.endsWith('称号')&&['炮手','铁卫','私掠者'].some(s=>k.startsWith(s))).map(k=>[k,+r[k]]),
      detail:[+r.累计接取,+r.累计升旗,+r.累计交付,+r.满建设,+r.全称号,+r.结余合计]},key);
  }
  await page.selectOption('#suite58','flags');await page.selectOption('#kit58','1');
  await page.selectOption('#route58','555');await page.selectOption('#branch58','6');
  await page.locator('#flagsList58 button[data-id="555"]').click();
  await page.locator('#flags58').evaluate(e=>e.scrollIntoView());
  await shot('flag-study');
  await page.selectOption('#style58','tour');await page.selectOption('#metric58','n');
  await page.locator('#round58').fill('18');
  await page.locator('#careerList58 button[data-id="reserve"]').click();
  await page.locator('#growth58').evaluate(e=>e.scrollIntoView());
  await shot('growth-study');
};
