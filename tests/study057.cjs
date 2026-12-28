// Validate the local handbook against the exported, aggregate tables.
const fs=require('node:fs'),assert=require('node:assert/strict');
module.exports=async (page,shot,dir='docs/trials')=>{
  const read=k=>{
    const rows=fs.readFileSync(dir+'/v057-'+k+'.csv','utf8').trim().split(/\r?\n/);
    const labels=rows.shift().split(',');
    return rows.map(line=>{
      const fields=line.split(',');
      assert.equal(labels.length,fields.length);
      return Object.fromEntries(fields.map((x,j)=>[labels[j],x]));
    });
  };
  const pct=r=>(100*r.wins/r.n).toFixed(1)+'%';
  const x=r=>[pct(r),r.wins+'/'+r.n];
  const cases=['sea','choices','orders','pilot','navigation','growth','forks','wealth'];
  const [sea,kits,orders,pilot,paths,career,forks,wealth]=cases.map(read);
  const panels=await page.evaluate(()=>{
    const el=id=>document.getElementById(id+'57');
    const set=(id,value)=>{
      const input=el(id);
      if(typeof value==='number')input.selectedIndex=value;
      else input.value=value;
      input.dispatchEvent(new Event('change'));
    };
    const values=id=>Array.from(el(id).querySelectorAll('button'),b=>[
      b.querySelector('b').firstChild.textContent,b.querySelector('small').textContent.replace(/[ ,]/g,''),
      b.querySelector('span').textContent,b.querySelector('em').textContent]);
    const crew=[],kits=[],variants=[],routes={},wallet=[],forks={},wealth={};
    for(const i of [2,1,0]){
      set('tide',i);
      for(const path of ['555','532','222','333','444']){
        set('path',path);
        el('crew').querySelectorAll('button').forEach((button,b)=>{
          button.click();
          const cards=Array.from(el('gates').querySelectorAll('strong'),e=>e.textContent);
          crew.push([...values('crew')[b],cards]);
        });
      }
    }
    for(const t of ['2','1'])for(const path of ['555','532'])for(const stop of ['10','20','30']){
      set('replayTide',t);set('replayPath',path);set('replayGate',stop);
      for(let b=0;b<7;b++){
        set('replayHero',b);
        const summary=values('forkList');
        forks[[t,path,stop,b-1].join('-')]=Array.from(el('forkList').querySelectorAll('button'),(item,i)=>{
          item.click();
          const note=el('forkRead').textContent;
          const flip=i?note.match(/(\d+) 场从败转胜，(\d+) 场从胜转败/):null;
          return [...summary[i].slice(0,2),...(i?flip.slice(1):['0','0'])];
        });
      }
    }
    for(const path of ['555','532']){
      set('kitPath',path);
      for(let b=0;b<=6;b++){
        set('kitHero',b);
        if(el('gift').disabled!==(b===0))throw Error('relic selector');
        for(const gift of [2,0,1]){
          set('gift',gift);kits.push([path,b-1,gift,values('kitsList')]);
        }
      }
    }
    for(const t of ['2','1'])for(const path of ['555','532'])for(const b of ['4','5']){
      set('cashTide',t);set('cashPath',path);set('cashBranch',b);
      const result=values('cashList');
      wealth[[t,path,b].join('-')]=Array.from(el('cashList').querySelectorAll('button'),(btn,j)=>{
        btn.click();
        return [...result[j].slice(0,3),el('cashNote').textContent];
      });
    }
    for(const mode of ['pilot','orders']){
      set('mode',mode);
      if(el('pilotTide').hidden!==(mode==='orders'))throw Error('trial tide selector');
      for(const t of mode==='pilot'?[2,1]:[2]){
        set('challenge',String(t));
        for(const path of ['555','532']){
          set('trialRoute',path);
          for(let b=0;b<7;b++){
            set('trialHero',b);
            variants.push([mode,t,path,b-1,values('trialsList').map(x=>x.slice(0,2))]);
          }
        }
      }
    }
    for(let b=0;b<7;b++){
      set('mapHero',b);
      for(const j of [2,3,4,5]){
        set('first',String(j));
        for(const btn of el('seaGrid').querySelectorAll('button')){
          btn.click();
          if(btn.getAttribute('aria-pressed')!=='true')throw Error('route not selected');
          routes[btn.dataset.path+'-'+(b-1)]=[
            btn.textContent,Array.from(el('survival').querySelectorAll('.loss57 span'),e=>Number(e.textContent.split(' ').pop()))];
        }
      }
    }
    for(let c=0;c<4;c++){
      set('account',c);
      for(let i=1;i<=36;i++){
        el('turn').value=String(i);el('turn').dispatchEvent(new Event('input'));
        if(el('history').children[i-1].className!=='mark57')throw Error('wrong selection');
        wallet.push(el('wallet').textContent.replaceAll(',',''));
      }
    }
    for(const [k,v] of [['cashTide','2'],['cashPath','555'],['cashBranch','5'],['replayTide','2'],['replayPath','555'],['replayHero',0],['replayGate','20'],['account',0],['turn','18'],['first','5'],['mapHero',0],['tide',2],
                          ['path','555'],['kitPath','555'],['kitHero',1],['gift',2],['mode','pilot'],
                          ['challenge','2'],['trialRoute','555'],['trialHero',0]])set(k,v);
    el('crew').querySelector('button').click();
    el('seaGrid').querySelector('[data-path="532"]').click();
    return {crew,kits,variants,routes,wallet,forks,wealth};
  });
  let j=0;
  for(const r of sea.filter(r=>r.case==='live')){
    const old=sea.find(y=>y.case==='prior' && y.route===r.route && y.tide===r.tide && y.branch===r.branch);
    const summaries=[1,2,3].map(i=>r['sea'+i+'_cleared']+' / '+r['sea'+i+'_arrived']+' 胜');
    assert.deepEqual(panels.crew[j++],[...x(r),r.name,pct(old),summaries]);
  }
  assert.equal(j,105);
  for(const [path,b,gift,items] of panels.kits){
    const group=kits.filter(r=>r.route===path && +r.branch===b && (+r.slot<0 || (b!==-1 && r.case.endsWith('p'+gift))));
    assert.equal(group.length,b===-1?7:10);
    assert.deepEqual(items.map(row=>row.slice(0,3)),group.map(r=>[...x(r),r.supply]));
  }
  for(const [mode,t,path,b,list] of panels.variants){
    assert.deepEqual(list,(mode==='pilot'?pilot:orders).filter(r=>r.route===path && +r.branch===b &&
        r.tide===['平潮','涨潮','黑潮'][t]).map(x));
  }
  assert.match(await page.locator('#forkList57 .cap57 b').innerText(),/获胜 \/ 入场/);
  assert.match(await page.locator('#crew57 .cap57 b').innerText(),/通关 \/ 出航/);
  const modes=['current','patch5','full','charge3','fullcharge','fixed','cap10','cap20'];
  assert.equal(forks.length,672);
  for(const r of forks){
    const key=[r.tide,r.route,r.stop,r.branch].join('-');
    const item={wins:r.wins,n:r.encounters};
    assert.deepEqual(panels.forks[key][modes.indexOf(r.variant)],[...x(item),r.won_after_loss,r.lost_after_win]);
  }
  assert.equal(wealth.length,48);
  for(const r of wealth){
    const k=[['平潮','涨潮','黑潮'].indexOf(r.tide),r.route,r.branch].join('-');
    const entry=panels.wealth[k][r.policy];
    assert.deepEqual(entry.slice(0,3),[...x(r),r.selection]);
    assert(entry[3].includes('平均花 '+Number(r.paid)+' 金'));
  }
  assert.equal(paths.length,448);
  for(const r of paths)assert.deepEqual(panels.routes[r.route+'-'+r.branch],[pct(r),
    [...['1-9','10','11-19','20','21-29','30'].map(b=>+r['sunk_'+b]),+r.wins]]);
  assert.equal(career.length,144);
  career.forEach((r,i)=>{
    const summary=panels.wallet[i];
    assert(summary.includes('余额中位数 '+Number(r['余额中位数'])+' 灯火'));
    assert(summary.includes('研习全满 '+r['研习点满']+'　'));
    if(r['版本']==='057')assert(summary.includes('本局带专属出航 '+r['预领出航']+'。'));
    else assert(summary.includes('尚未引入遗物传承'));
  });
  for(const id of ['rates','replay','kits','cash','test','map','growth']){
    await page.locator('#'+id+'57').evaluate(e=>e.scrollIntoView({block:'start'}));
    await shot(id+'57');
  }
};
