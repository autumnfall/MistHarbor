// Compare each interactive row with the independently read voyage summaries.
const fs=require('node:fs'),assert=require('node:assert/strict');

module.exports=async (page,shot)=>{
  let checks=0;
  for(const suite of ['arts','deep','expert','rotate']){
    const lines=fs.readFileSync('docs/trials/v060-'+suite+'.csv','utf8').trim().split(/\r?\n/);
    const fields=lines.shift().split(',');
    const expected=lines.map(line=>{
      const row=line.split(',');
      const get=k=>row[fields.indexOf(k)];
      return [get('tide'),get('route'),3*Number(get('branch'))+Number(get('form')),
        get('skill'),get('wins')+' / '+get('runs'),(100*Number(get('wins'))/Number(get('runs'))).toFixed(1)+'%',
        get('gained'),get('lost'),get('procs'),get('raidSaves')];
    });
    const rendered=await page.evaluate(suite=>{
      const by=id=>document.getElementById(id);
      function choose(id,i){
        const e=by(id);
        e.selectedIndex=i;
        e.dispatchEvent(new Event('change'));
      }
      const all=[];
      by('suite60').value=suite;
      by('suite60').dispatchEvent(new Event('change'));
      const tide=by('tide60');
      for(const t of tide.disabled?[2]:[2,1,0])for(let k=0;k<2;++k){
        if(!tide.disabled)choose('tide60',t);
        choose('route60',k);
        const rows=Array.from(by('rows60').querySelectorAll('button'));
        rows.forEach((button,i)=>{
          button.click();
          const marked=by('rows60').querySelectorAll('[aria-pressed=true]');
          if(marked.length!==1||marked[0]!==button)throw new Error('selection was lost');
          all.push([tide.options[tide.selectedIndex].value,by('route60').value,i,
            button.getAttribute('aria-label'),button.textContent,by('detail60').textContent]);
        });
      }
      return all;
    },suite);
    assert.equal(rendered.length,expected.length);
    for(const [tide,route,i,skill,score,rate,plus,minus,procs,saves] of expected){
      const row=rendered.find(a=>a[0]===tide&&a[1]===route&&a[2]===i);
      assert.ok(row&&row[3].includes(skill+' '+score),[suite,tide,route,i]);
      assert.equal(row[4],rate);
      assert.ok(row[5].includes(score));
      if(i%3){
        assert.ok(row[5].includes(plus+' 局转胜、'+minus+' 局转败'));
        assert.ok(row[5].includes('条件触发 '+procs+' 次'));
        if(skill==='回流令'||skill==='引火连射')assert.ok(row[5].includes(saves+' 次靠返蓝'));
      }
      ++checks;
    }
  }
  assert.equal(checks,288);
  const roles=page.locator('.role');
  await page.selectOption('#suite60','arts');
  await page.locator('nav button').nth(0).click();
  await roles.nth(0).click();
  await page.selectOption('#spellCrab','0');
  await page.selectOption('#spellBank','3');
  await page.selectOption('#spellCoins','3');
  await page.selectOption('#spellBonus','0');
  await page.check('#spellArmed');
  const result=()=>page.locator('#spellResult').innerText();
  const cast=()=>page.locator('#castSummary').innerText();
  await page.selectOption('#art60','1');
  assert.match(await result(),/最多减 5 攻/);
  await page.uncheck('#trigger60');assert.match(await result(),/不足四炮/);
  await page.selectOption('#art60','2');
  await page.check('#double60');assert.match(await cast(),/返 4.*余 4/);
  await page.uncheck('#trigger60');assert.match(await cast(),/返 3.*余 3/);
  await page.uncheck('#double60');
  await roles.nth(1).click();
  await page.selectOption('#art60','1');assert.match(await result(),/11 点反击/);
  await page.uncheck('#trigger60');assert.match(await result(),/未挡满/);
  await page.selectOption('#art60','2');assert.match(await result(),/7 盾/);
  await page.uncheck('#trigger60');assert.match(await result(),/下笔盾取消/);
  await roles.nth(2).click();
  await page.selectOption('#art60','1');assert.match(await result(),/双倍伤害/);
  await page.selectOption('#spellCoins','0');assert.match(await result(),/不足三金/);
  await page.selectOption('#spellCoins','3');
  await page.selectOption('#art60','2');
  await page.check('#spellInvoice');
  await page.fill('#purse60','17');assert.match(await cast(),/返 2.*余 2/);
  await page.fill('#purse60','18');assert.match(await cast(),/返 4.*余 4/);
  await page.selectOption('#spellHunts','4');
  await page.selectOption('#spellNight','2');
  assert.match(await page.innerText('#raidState'),/可以击退/);
  await page.uncheck('#spellArmed');assert.doesNotMatch(await cast(),/返/);
  await page.check('#spellArmed');await shot('skill-reflux');
  await page.click('#compare60');
  const chosen=page.locator('#rows60 button[aria-pressed=true]');
  assert.match(await chosen.getAttribute('aria-label'),/财富积累.*回流令/);
  await page.locator('#rates60').evaluate(el=>el.scrollIntoView());
  await shot('skills');
};
