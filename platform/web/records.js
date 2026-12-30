'use strict';
(()=>{
const $=id=>document.getElementById(id);
const utf8=new TextDecoder('utf-8',{fatal:true});
const bytes=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0));
const demo=utf8.decode(bytes('__DEMO__'));
const header=demo.split(/\r?\n/)[0], columns=header.split(',');
const oldHeader=columns.slice(0,38).join(','),anchorHeader=columns.slice(0,48).join(','),folioHeader=columns.slice(0,56).join(',');
const taskHeader=columns.slice(0,75).join(','),skills=__ARTS__;
const seas=['平潮','涨潮','黑潮'],heroes=['炮手','铁卫','私掠者'];
const trials=['双蟹','逆风','缺粮'],buildings=['造船厂','招募所','藏宝阁','炮手','铁卫','私掠者','补给站','灯塔'];
const bosses=['龟背礁','巨钳海沟','永夜之眼'];
const units={'预支薪金':' 金','蓄能瓶':' 蓝','应急浮舱':' 减伤','悬赏状':' 金','蓄电池':' 蓝','备件箱':' 修理'};
const relics=__RELICS__,prices=__PRICES__;
const ownerOf=new Map(relics.map(([name,who])=>[name,heroes[+who]]));
const tasks=__MISSIONS__,[priceFlag,taskPay,insurance,fleet]=__TERMS__;
const firstPrizes=['3 金币','火药','盾板'];
const raidTable=__RAID__,[gatePowder,gateShield,shellArmor]=__CARGO__;
const dropLabel=n=>n===7?'7+':n;
const strings=new Set([0,2,3,4,6,8,10,35,47,56,60,65,70,75]);
const optional=new Set([7,9,11,18,22,26,27,28,29,30,31,32,33,34,38,39,40,41,42,43,44,45,46,48,49,50,51,52,53,54,55]);
const cap=[0,4294967295,0,0,0,30,0,16,0,255,0,255,1,1,1,47,47,9999,65535,65535,36,30,30,10,10,10,65535,65535,65535,65535,65535,65535,255,255,255,0,999999,999999,65535,65535,255,255,255,255,255,255,255,0,47,47,47,47,47,47,255,255,
  0,7,7,priceFlag*3,0,3,1,1,1,0,3,1,1,1,0,3,1,1,1,0];
if(cap.length!==columns.length)throw Error('战报表头与本版不符');
function el(tag,text,cls){
  const item=document.createElement(tag);
  if(text!=null)item.textContent=String(text);
  if(cls)item.className=cls;
  return item;
}
function tag(text,color=''){return el('span',text,'tag '+color);}
function show(id,on){$(id).hidden=!on;}
function note(text,error=false){$('status').textContent=text;$('status').className=error?'error':'';}
const pct=(w,n)=>n?(w*100/n).toFixed(1)+'%':'—';
const mean=arr=>arr.length?(arr.reduce((a,b)=>a+b,0)/arr.length).toFixed(1):'—';
const known=arr=>arr.filter(x=>x!==null);
const sum=arr=>arr.reduce((a,b)=>a+b,0);
const visible=n=>n??'—';
const tone=r=>r.state==='通关'?'good':r.state==='沉没'?'bad':r.state==='放弃'?'':'gold';
const count=(rows,state)=>rows.filter(r=>r.state===state).length;
function ensure(ok,message){if(!ok)throw Error(message);}
function fields(line,width){
  // Game-generated UTF-8 CSV has no embedded line breaks. Handle quoted
  // delimiters and escaped quotes, and reject any trailing unquoted data.
  const result=[];
  const token=/(?:"((?:[^"]|"")*)"|([^",]*))(?:,|$)/y;
  let i=0;
  do{
    token.lastIndex=i;
    const m=token.exec(line);
    ensure(m && result.length<width,'CSV 引号或列数不正确');
    result.push(m[1]===undefined?m[2]:m[1].replaceAll('""','"'));
    i=token.lastIndex;
  }while(i<line.length);
  // Older voyages in an extended export have an empty final field.
  if(line.endsWith(','))result.push('');
  ensure(result.length===width,'CSV 缺少数据列');
  return result;
}
function rowFrom(line,width){
  ensure(line.length<=4096,'CSV 行太长');
  const a=fields(line,width).map((s,i)=>{
    if(s==='' && i>=56)return null;
    if(strings.has(i)){
      ensure(s.length<=(i===35?1800:60) && !/[\x00-\x1f\x7f]/.test(s) &&
        !/^\s*[=+@＝＋＠－-]/u.test(s),'文本列包含不支持的内容');
      return s;
    }
    if(s==='' && optional.has(i))return null;
    ensure(/^\d{1,10}$/.test(s) && Number(s)<=cap[i],'数值异常 · '+columns[i]);
    return Number(s);
  });
  const [type,seed,state,tide,hero,stop]=a;
  const full=type==='随航记录';
  ensure((full||type==='旧档快照') && seed && stop && a[16] && a[15]<=a[16] && a[37]<=a[36] &&
    ['进行中','通关','沉没','放弃'].includes(state) && seas.includes(tide) && heroes.includes(hero),'不是有效的游戏记录');
  ensure((state==='沉没')===(a[15]===0) && (!full||state!=='通关'||stop===30),'结局与进度不一致');
  if(full){
    ensure([7,9,11,18,22,32,33,34].every(i=>a[i]!==null) && a[21]>=a[22],'新航程数据不完整');
    for(let i=0;i<3;++i){
      ensure((a[26+i]!==null)===(stop>i*10),'海域战损与进度不符');
      if(stop>=(i+1)*10 && (state==='通关'||state==='沉没'))ensure(a[29+i]!==null,'缺少首领战损');
      if(a[29+i]!==null)ensure(stop>=(i+1)*10 && a[29+i]<=a[26+i],'首领战损异常');
    }
  }
  const wide=width>=48;
  if(!wide)a.push(...Array(9).fill(null),full?'0.5.5':'旧档');
  const edition=a[47],arts=edition==='0.6.0',convoy=arts||edition==='0.5.9';
  const orders=convoy||edition==='0.5.8',folio=orders||edition==='0.5.7';
  const measured=edition==='0.5.6'||folio;
  const gear=a[35]?a[35].split('|'):[],heirloom=ownerOf.has(a[8]);
  if(heirloom)ensure(full && folio && ownerOf.get(a[8])===hero && a[9]===1 && gear.includes(a[8]),'传承与船长或遗物不符');
  else if(full)ensure(a[8]==='未带补给'||Object.hasOwn(units,a[8]),'无法识别的补给');
  ensure(full?(measured||edition==='0.5.5'):edition==='旧档','航程规则与记录类型不符');
  if(measured){
    const [cells,crabs,anchors,secured,swells,calmed,attack,block,buoy]=a.slice(38);
    const turns=a[19],longest=a[20];
    ensure(a.slice(38,44).every(x=>x!==null) && a.slice(44,47).every(x=>(x!==null)===(turns>0)),
      '连线和防守数据不完整');
    ensure(cells>=Math.min(65535,3*turns) && cells>=longest && cells<=turns*longest && crabs<=turns*2,
      '连线或破蟹数与回合数不符');
    ensure(secured<=anchors && calmed<=swells && anchors+swells<=turns &&
      (!anchors || (tide!=='平潮' && stop>=10 && a[23]>=3)) && (!swells || stop>=20),
      '首领交手次数与进度不符');
    ensure(!turns || block+buoy<=attack,'格挡和浮舱减伤超过来袭');
  }else ensure(a.slice(38,47).every(x=>x===null),'旧版记录不应含有连线或防守明细');
  if(width<56)a.push(...Array(8).fill(null));
  if(width<75)a.push(...Array(19).fill(null));
  if(width<76)a.push(null);
  const skill=a[75];
  if(arts)ensure(skills.includes(skill) && heroes[Math.floor(skills.indexOf(skill)/3)]===hero,'缺少主动技能或与船长不符');
  else ensure(skill===null,'旧航程不应含有主动技能记录');
  const approach=a[54]!==null || a[55]!==null;
  if(approach){
    ensure(folio && a[54]!==null && a[55]!==null && a[55]<=a[54] &&
      a[40]+a[42]+a[54]<=a[19] && (!a[54] || (tide!=='平潮' && stop===30 && a[52]!==null)), '终王夜袭次数异常');
    for(let i=0;i<3;++i) {
      const entry=a[48+2*i],capacity=a[49+2*i];
      if(entry===null && capacity===null)continue;
      ensure(a[29+i]!==null && entry>0 && capacity>=32 && entry<=capacity,'首领入场船体与进度不符');
    }
  }else ensure(a.slice(48,56).every(x=>x===null),'首领入场明细不完整');
  const signed=[];
  if(orders){
    ensure(approach && a.slice(57,60).every(x=>x!==null),'缺少支出或升旗记录');
    ensure(a[56]===null || (heirloom && stop>1 && a[21] && firstPrizes.includes(a[56])),'预领首胜选择异常');
    ensure((!a[57] || gear.includes(insurance)) && (!a[58] || gear.includes(fleet)) &&
      Math.max(a[57],a[58])*4<=a[18],'余额影响与遗物或支出不符');
    let needed=0,flags=0;
    for(let sea=0;sea<3;++sea){
      const place=stop-sea*10,offset=60+sea*5,fields=a.slice(offset,offset+5);
      if(place<=0){ensure(fields.every(x=>x===null),'未到达的海域不能有委托');continue;}
      const [title,n,paid,done,fresh]=fields,id=tasks.findIndex(t=>t[0]===title);
      ensure(id>=0 && fields.every(x=>x!==null),'缺少委托或委托名称错误');
      const goal=+tasks[id][1],ready=id>0 && n===goal;
      ensure((id || !(n||paid||done||fresh)) && n<=goal && n<=place && fresh<=done &&
        (!done || (ready && place>=10)) && (!(place>10 || state==='通关') || !!done===ready) &&
        (!(state==='沉没' && place===10) || !done),'委托进度与结局不符');
      needed+=n+done;flags+=paid;
      if(id)signed.push({id,title,sea,n,goal,paid,done,fresh,ready});
    }
    ensure(needed<=a[21] && flags*priceFlag===a[59],'委托胜场或升旗费用不符');
  }else ensure(a.slice(56,75).every(x=>x===null),'旧版航程不应含有委托或首胜选择');
  const mask=a[12]+2*a[13]+4*a[14];
  return {a,seed,state,tide,hero,stop,mask,full,width,approach,measured,edition,convoy,skill,key:[seed,tide,hero,edition,skill].join('/'),
    final:state!=='进行中',played:state==='通关'||state==='沉没',
    gear,heirloom,orders,signed};
}
function parseCsv(text){
  const lines=text.replace(/^\uFEFF/,'').split(/\r\n|\n|\r/).filter(x=>x!=='');
  const width=lines[0]===header?columns.length:lines[0]===taskHeader?75:lines[0]===folioHeader?56:lines[0]===anchorHeader?48:lines[0]===oldHeader?38:0;
  ensure(lines.length>1 && lines.length<=20001 && width,'请选择雾港猎团导出的原始 CSV 或 .sav 存档');
  return lines.slice(1).map((s,i)=>{
    try{return rowFrom(s,width);}
    catch(e){throw Error('第 '+(i+2)+' 行，'+e.message);}
  });
}
function encode(rows){
  const quote=s=>'"'+s.replaceAll('"','""')+'"';
  const width=rows.reduce((n,r)=>Math.max(n,r.width),38);
  return '\ufeff'+[columns.slice(0,width).join(','),...rows.map(r=>r.a.slice(0,width).map((s,i)=>s===null?'':strings.has(i)?quote(s):s).join(','))].join('\r\n')+'\r\n';
}
let engine;
const profileSize=25,artStart=profileSize+seas.length*heroes.length*3,infoSize=artStart+4;
function readSave(data){
  ensure(data.length===2048,'存档大小应为 2,048 字节');
  if(!engine){
    ensure(typeof WebAssembly==='object','请用支持 WebAssembly 的浏览器读取存档');
    engine=new WebAssembly.Instance(new WebAssembly.Module(bytes('__ENGINE__'))).exports;
    engine.__wasm_call_ctors();
  }
  const ram=engine.memory.buffer,slot=new Uint8Array(ram,engine.input(),2048);
  slot.set(data);
  try{
    const n=engine.readSave(data.length);
    ensure(n>=0,'存档校验未通过，请检查文件或使用兼容版本');
    const info=Array.from(new Uint32Array(ram,engine.info(),infoSize));
    const rows=n?parseCsv(utf8.decode(new Uint8Array(ram,engine.data(),n))):[];
    return {rows,info};
  }finally{
    slot.fill(0);
    new Uint8Array(ram,engine.data(),engine.capacity()).fill(0);
    new Uint32Array(ram,engine.info(),infoSize).fill(0);
  }
}
async function extract(file){
  ensure(file.size && file.size<=8*1024*1024,'文件为空或大于 8 MB');
  const data=new Uint8Array(await file.arrayBuffer());
  if(!/\.csv$/i.test(file.name) && (file.size===2048 || /\.(sav|prev|bin)$/i.test(file.name)))return readSave(data);
  let src;
  try{src=utf8.decode(data);}catch{throw Error('请选择原始 UTF-8 战报或 2,048 字节存档');}
  return {rows:parseCsv(src)};
}
let records=new Map(),conflicts=new Set(),repeated=0,imports=0,career=null,example=false,busy=false;
let focus=[],page=0,selected=0;
const pageSize=8;
function merge(r){
  const a=records.get(r.key);
  if(!a){records.set(r.key,r);return;}
  if(conflicts.has(r.key)){++repeated;return;}
  if(a.final && r.final && a.state!==r.state){conflicts.add(r.key);return;}
  ++repeated;
  // A settled result supersedes a snapshot, irrespective of file order.
  const left=[+a.final,a.stop,a.a[19],a.a[21],+a.full,a.a[36],a.gear.length,+a.approach,a.signed.length,a.a[18]??0];
  const right=[+r.final,r.stop,r.a[19],r.a[21],+r.full,r.a[36],r.gear.length,+r.approach,r.signed.length,r.a[18]??0];
  for(let i=0;i<left.length;++i)if(left[i]!==right[i]){
    if(left[i]<right[i])records.set(r.key,r);
    return;
  }
}
function ingest({rows,info}){
  ++imports;
  for(const r of rows)merge(r);
  const prefer=p=>{
    // Never add accounts or overlapping backups. Prefer a single save,
    // then the most settlements, coverage, and newest format in that order.
    if(!career){career=p;return;}
    const score=a=>[+!!a[0],a[1],sum(a.slice(profileSize,artStart)),a[0]];
    const left=score(career),right=score(p);
    for(let i=0;i<left.length;++i)if(left[i]!==right[i]){
      if(right[i]>left[i])career=p;
      return;
    }
    career=p;
  };
  if(info)prefer(info);
  else for(const r of rows)prefer([0,r.a[36],r.a[37]]);
}
const allRows=()=>Array.from(records.values()).filter(x=>!conflicts.has(x.key));
const settings=['hero','skill','tide','trial','edition','supply','level','mission','prize'];
for(const [name] of tasks.slice(1))$('mission').add(new Option('接过'+name,name));
for(const name of firstPrizes)$('prize').add(new Option(name,name));
function resetFilters(){for(const k of settings)$(k).value='';$('seaIndex').value='0';}
function clear(){
  records.clear();conflicts.clear();repeated=imports=page=selected=0;
  focus=[];career=null;example=false;engine=null;
  resetFilters();
  for(const n of ['profile','source','coverage','lifetimeTable','lifetimeNote','careerStats','badges','careerNote','list','detail','summary','stats','defense','matrix','bySkill','bars','supplies','bosses','orderStats','orderNote','byBalance','byTask','byPrize','nightGroups','dangerPath','routeNote','routeHealth','hint','range','page'])$(n).replaceChildren();
  for(const n of ['toolbar','career','results','lifetime'])show(n,false);
  $('harbor').open=false;$('routes').open=false;$('ordersPanel').open=false;
  $('supply').replaceChildren(new Option('全部',''));
  note('只在本机读取。不会上传、改写存档或保留文件，关闭页面即可清空。');
}
async function addFiles(files){
  if(busy||!files.length)return;
  if(files.length>80){note('每次最多选择 80 个文件，可分批追加。',true);return;}
  busy=true;
  for(const id of ['add','demo','reset','export','exportCareer'])$(id).disabled=true;
  const bad=[];let ok=0;
  try{
    for(const file of files){
      try{
        const data=await extract(file);
        if(example)clear();
        ensure(records.size+data.rows.length<=30000,'记录过多，请分批查看');
        ingest(data);++ok;
      }catch(e){bad.push(file.name.slice(0,60)+' · '+e.message);}
    }
    if(ok){resetFilters();render();}
    const message=bad.length?'跳过 '+bad.length+' 份文件。'+bad.slice(0,2).join(' / '):'文件仅在本机读取。可继续添加，或导出合并表保存本次结果。';
    note((ok?'已读取 '+ok+' 份。':'')+message,!!bad.length);
  }finally{
    busy=false;
    for(const id of ['add','demo','reset'])$(id).disabled=false;
    $('export').disabled=!allRows().length;
    $('exportCareer').disabled=!career?.[0];
  }
}
function kpi(title,value,caption,cls=''){
  const e=el('div',null,'kpi');
  e.append(el('span',title),el('b',value,cls),el('small',caption));return e;
}
function folio(profile,marks){
  const [total,...wins]=marks,unlock=el('div',null,'tags'),[price,reward]=prices;
  const stats=relics.map(([name,who,branch,tier],i)=>{
    const bit=1<<i,owner=+who,n=sum(wins.map(w=>+(!!(w&bit))));
    const bound=!!(total&bit);
    const next=bound?'已解锁':n<2?'差 '+(2-n)+' 印':!career[18]?'需补给站':
      career[15+owner]<+tier?'专精 '+tier+' 级':career[4]<price?'差 '+(price-career[4])+' 灯火':'可解锁';
    return {name,owner,branch,n,bit,bound,next};
  });
  const amount=f=>stats.filter(f).length;
  unlock.append(tag('已解锁 '+amount(r=>r.bound)+'/18','gold'),tag('三印齐备 '+amount(r=>r.n===3)+'/18','good'),
    tag('可解锁 '+amount(r=>r.next==='可解锁')+' 件','sky'));
  profile.append(el('h3','遗物传承'),unlock,
    el('p','带着遗物击败两位不同首领，可在补给站花 '+price+' 灯火解锁预领。预领占用补给位，首领战开局 +3 蓝。集齐三枚印记，首次额外获得 '+reward+' 灯火。'));
  heroes.forEach((name,who)=>{
    const panel=el('details'),body=el('div'),rows=stats.filter(r=>r.owner===who);
    panel.className='relics';
    panel.append(el('summary',name+'　'+sum(rows.map(r=>r.n))+' / 18 印　·　'+rows.filter(r=>r.bound).length+' 件已解锁'),body);
    table(body,['专属遗物','一海','二海','三海','预领'],rows.map(r=>{
      const item=el('td',r.name);item.append(el('small',r.branch));
      const seals=wins.map((w,i)=>{
        const has=!!(w&r.bit),cell=el('td',has?'◆':'—',has?'good':'');
        cell.title=bosses[i]+(has?' · 已点亮':' · 未点亮');cell.setAttribute('aria-label',cell.title);return cell;
      });
      return [item,...seals,el('td',r.next,r.bound?'gold':r.next==='可解锁'?'good':'')];
    }));
    profile.append(panel);
  });
}
function honors(profile,bits){
  const unlocked=el('div',null,'tags'),parts=[];
  let lights=0,flags=0,titles=0;
  for(let who=0;who<heroes.length;++who){
    const panel=el('details'),body=el('div');
    panel.className='honors';
    let score=0;
    const rows=tasks.slice(1).map(([name,,flag,...names],id)=>{
      const marks=(bits>>((who*3+id)*3))&7;
      const stamps=bosses.map((boss,i)=>{
        const earned=marks&(1<<i);
        const cell=el('td',earned?'◆':'—',earned?'good':'');
        if(earned)++score;
        cell.title=boss+(earned?' · 已集印':' · 未集印');cell.setAttribute('aria-label',cell.title);
        return cell;
      });
      if(marks)++flags;
      if(marks===7)++titles;
      const title=el('td',names[who],marks===7?'gold':'');
      title.append(el('small',marks===7?'已获得':'待集齐'));
      const task=el('td',name);task.append(el('small',marks?flag:'未解锁'));
      return [task,...stamps,title];
    });
    table(body,['委托','一海','二海','三海','称号'],rows);
    lights+=score;
    panel.append(el('summary',heroes[who]+'　'+score+' / 9 印'),body);
    parts.push(panel);
  }
  unlocked.append(tag('委托印记 '+lights+'/27','good'),tag('可用战旗 '+flags+'/9','sky'),tag('称号 '+titles+'/9','gold'));
  profile.append(el('h3','灯塔委托'),unlocked,
    el('p',career[19]?'每海首站可免费接取。集一枚印解锁对应战旗，集齐三海印记获得称号。':'灯塔升到 1 级后，新航程可以接取委托。'),...parts);
}
const lifeHeaders=['海况','船长','通关','沉没','放弃','有效局','通关率'];
function lifeRows(info){
  const groups=[];
  for(const sea of seas)for(const hero of heroes){
    const i=profileSize+3*groups.length;
    const [w,s,r]=info.slice(i,i+3),n=w+s;
    groups.push([sea,hero,w,s,r,n,n?pct(w,n):null]);
  }
  return groups;
}
function lifetimePanel(){
  show('lifetime',!!career[0]);
  if(!career[0])return;
  const count=sum(career.slice(profileSize,artStart)),gap=career[1]-count;
  $('coverage').textContent='已有分项 '+count+' 局 · 旧档无明细 '+gap+' 局'+(imports>1?' · 仅取一份存档':'');
  show('lifetimeTable',!!count);
  if(count){
    const rows=lifeRows(career);
    table('lifetimeTable',lifeHeaders,rows.map(([sea,name,w,s,r,n,rate])=>
      [sea,name,w,s,r,n,el('td',visible(rate),n>=5?'gold':'')]));
    $('lifetimeTable').querySelectorAll('tbody tr').forEach((tr,i)=>tr.classList.toggle('group',i>0&&i%3===0));
  }
  $('lifetimeNote').textContent=count?'有效局只计通关和沉没。主动放弃单列，进行中的航程不计入。':
    '还没有可以按船长和海况统计的结算。勋章不能推算通关率。';
}
function encodeCareer(info){
  const known=sum(info.slice(profileSize,artStart));
  const heads=['存档格式','累计结算','累计通关','旧档无明细',...lifeHeaders];
  const rows=lifeRows(info).map(row=>['v'+info[0],info[1],info[2],info[1]-known,
    ...row.slice(0,2),...(known?row.slice(2):[null,null,null,null,null])]);
  return '\ufeff'+[heads,...rows].map(row=>row.join(',')).join('\r\n')+'\r\n';
}
function careerPanel(){
  show('career',!!career);if(!career)return;
  const [format,n,w,best,light,flags,studies,plans]=career;
  const detailed=career.length>3;
  $('source').textContent=(example?'示例 · ':'')+(detailed?'v'+format+' 存档':'战报导出时的累计值');
  const stats=$('careerStats');
  stats.replaceChildren(kpi('累计结算',n,'包括可能的放弃'),kpi('累计通关',w,'占已结算 '+pct(w,n),'good'));
  $('badges').replaceChildren();
  if(detailed){
    stats.append(kpi('最长连线',best+' 格','生涯最佳','gold'),kpi('灯火',light,'港口 '+sum(career.slice(12,20))+' / 16 级','gold'));
    for(let j=0;j<9;++j)if((flags>>j)&1)$('badges').append(tag(seas[Math.floor(j/3)]+' · '+heroes[j%3],'good'));
    const profile=$('profile'),up=el('div',null,'tags'),seals=el('div',null,'tags');
    buildings.forEach((s,i)=>up.append(tag(s+' '+career[12+i]+'/2')));
    const bits=n=>n.toString(2).replace(/0/g,'').length;
    [...trials,'三项齐开'].forEach((s,i)=>seals.append(tag(s+' '+bits(career[8+i])+'/9','sky')));
    profile.replaceChildren(up,el('p','研习 '+studies+'/9 项 · 已改装 '+plans+'/3 种补给'),seals);
    if(format>=10)folio(profile,career.slice(20,24));
    if(format>=11)honors(profile,career[24]);
    if(format>=13) {
      const equipped=el('div',null,'tags');
      heroes.forEach((hero,i)=>equipped.append(tag(hero+' · '+skills[i*3+career[artStart+1+i]],'sky')));
      profile.append(el('h3','主动进阶　'+bits(career[artStart])+' / 6'),el('p','下次出港的技能配置'),equipped);
    }
  }else{
    stats.append(kpi('未通关',n-w,'含可能的主动放弃'),kpi('通关占比',pct(w,n),'按全部结算计算','gold'));
  }
  show('harbor',detailed);
  lifetimePanel();
  $('careerNote').textContent=(imports>1?'多份文件的累计成绩不相加。':'')+
    (detailed?'勋章只表示该船长曾在相应海况通关。':'载入 .sav 可查看灯火、港口和勋章。')+
    (n>allRows().filter(x=>x.final).length?'早期航程或更久的记录没有逐局明细。':'');
}
function table(id,heads,rows){
  const parent=typeof id==='string'?$(id):id;
  if(!rows.length){parent.replaceChildren(el('p','还没有符合条件的实战','empty'));return;}
  const t=el('table'),tr=el('tr'),head=el('thead'),body=el('tbody');
  for(const s of heads){const th=el('th',s);th.scope='col';tr.append(th);}
  head.append(tr);t.append(head,body);
  for(const values of rows){
    const tr=el('tr');
    for(const s of values)tr.append(s instanceof HTMLElement?s:el('td',visible(s)));
    body.append(tr);
  }
  parent.replaceChildren(t);
}
function outcomeCell(rows){
  const n=rows.length,w=count(rows,'通关');
  if(!n)return el('td','—');
  const c=el('td',null,n<5?'':w*2>=n?'good':'bad');
  c.append(el('strong',pct(w,n)),el('small',w+' / '+n));return c;
}
function charts(rows){
  const full=rows.filter(r=>r.full);
  table('matrix',['船长',...seas],heroes.map(who=>[who,...seas.map(t=>outcomeCell(rows.filter(r=>r.tide===t && r.hero===who)))]));
  const abilityRows=[];
  for(const [index,name] of skills.entries()){
    const runs=rows.filter(r=>r.skill===name);
    if(!runs.length)continue;
    const one=el('td');
    one.append(el('strong',name),el('small',heroes[Math.floor(index/3)]+(index%3?' · 进阶':' · 初始')));
    const casts=[32,33,34].map(k=>sum(runs.map(r=>r.a[k])));
    abilityRows.push([one,outcomeCell(runs),...casts]);
  }
  show('skillReport',abilityRows.length>0);
  table('bySkill',['主动技能','通关率','低','中','高'],abilityRows);
  const losses=[26,27,28].map(k=>known(full.map(r=>r.a[k])));
  const amounts=losses.map(a=>a.length?sum(a)/a.length:0),peak=Math.max(1,...amounts);
  const bars=$('bars');bars.replaceChildren();
  const danger=[0,1,2].map(i=>{
    const s=el('div',null,'statline'),bar=el('div',null,'bar'),meter=el('div',null,'track'),ink=el('i');
    const lost=losses[i],at=full.filter(r=>r.a[29+i]!=null);
    bar.append(el('strong','第 '+(i+1)+' 海'),el('span',lost.length?'平均损失 '+mean(lost)+' 船体':'—','bad'));
    ink.className='danger';ink.style.width=(100*amounts[i]/peak)+'%';meter.append(ink);
    const boss=at.map(r=>r.a[29+i]),sink=at.filter(r=>r.state==='沉没' && r.stop===(i+1)*10).length;
    s.append(bar,meter,el('small','到达 '+lost.length+' 局 · 首领战平均损失 '+mean(boss)));
    bars.append(s);
    return [bosses[i],at.length,sink,pct(sink,at.length),mean(boss)];
  });
  table('bosses',['海域末站','遭遇','沉没','沉没率','战损'],danger);
  const packs=new Map();
  for(const r of rows){
    const id=r.a[8];if(!packs.has(id))packs.set(id,[]);packs.get(id).push(r);
  }
  const choices=Array.from(packs,([id,items])=>{
    const v=items.filter(r=>r.full && r.a[9]!==null).map(r=>r.a[9]);
    return [id,items.length,count(items,'通关'),pct(count(items,'通关'),items.length),ownerOf.has(id)?'预领 1 件':v.length&&Object.hasOwn(units,id)?mean(v)+units[id]:'—'];
  }).sort((a,b)=>b[1]-a[1]);
  table('supplies',['补给','实战','通关','通关率','平均收益'],choices);
}
// The game supplies one row per ruleset, tide and number of third-sea wins.
// No attempt to infer a spell, an available reserve or a cause of death.
function nightRules(r){
  if(!r.approach || r.a[52]===null || r.stop!==30)return null;
  const profile=raidTable[[r.edition,r.tide,r.a[25]].join('/')];
  if(!profile)return null;
  const [hit,need,spent,armor]=profile;
  return {hit,need,spent,armor:armor+shellArmor*r.a[12]};
}
function nightStats(rows){
  const groups=new Map();
  for(const r of rows){
    const rules=nightRules(r);
    if(!rules)continue;
    const key=[r.edition,r.tide,rules.need,rules.spent].join('/');
    if(!groups.has(key))groups.set(key,{...rules,tide:r.tide,edition:r.edition,n:0,fought:0,repelled:0,cost:0,lost:0});
    const group=groups.get(key);
    group.n++;group.fought+=r.a[54];group.repelled+=r.a[55];
    group.cost+=r.a[55]*rules.spent;group.lost+=Number(r.state==='沉没');
  }
  show('nightRisk',groups.size>0);
  const tableRows=Array.from(groups.values()).sort((a,b)=>b.edition.localeCompare(a.edition)||
    seas.indexOf(a.tide)-seas.indexOf(b.tide)||a.need-b.need).map(g=>{
      const where=el('td',g.tide);
      where.append(el('small',g.edition));
      const reserve=el('td','留 '+g.need+' 蓝');
      reserve.append(el('small',g.spent?'成功耗 '+g.spent:'不消耗'));
      const results=el('td',g.fought?g.repelled+' / '+g.fought:'—');
      results.append(el('small',g.fought?'共耗 '+g.cost+' 蓝':'未遇夜袭'));
      return [where,reserve,results,g.lost+' / '+g.n];
    });
  table('nightGroups',['海况','要求','击退 / 来袭','沉没 / 到达'],tableRows);
}
function nightDetail(d,r){
  const rules=nightRules(r);
  if(!rules)return;
  const {need,hit,spent,armor}=rules;
  const tags=el('div',null,'tags');
  tags.append(tag('夜袭 +'+hit,'bad'),tag('留 '+need+' 蓝','sky'),tag(spent?'成功耗 '+spent+' 蓝':'成功不耗蓝'));
  if(armor)tags.append(tag('每蟹供甲 '+armor));
  const raids=r.a[54],stops=r.a[55];
  const status=raids?'共击退 '+stops+' 次，未击退 '+(raids-stops)+' 次。'+
    (spent?'击退共耗 '+stops*spent+' 蓝。':''):'尚未遭遇夜袭。';
  d.append(tags,el('p','第三海胜 '+r.a[25]+' 场强敌。'+status+'按出手后余蓝判定，额外攻击还可用护盾抵挡。','note'));
}
function routeRisk(){
  const sea=Number($('seaIndex').value),day=(sea+1)*10;
  const real=focus.filter(r=>r.played&&r.full);
  const arrived=real.filter(r=>r.a[29+sea]!=null);
  const underway=real.filter(r=>r.a[26+sea]!=null);
  const comparisons=new Map();
  for(const r of arrived){
    const n=r.a[23+sea];
    if(!comparisons.has(n))comparisons.set(n,[]);
    comparisons.get(n).push(r);
  }
  nightStats(sea===2?arrived:[]);
  const entry=48+2*sea;
  const observations=arrived.filter(r=>r.a[entry]!=null);
  const known=observations.length;
  const full=observations.filter(r=>r.a[entry]===r.a[entry+1]).length;
  const rows=Array.from(comparisons,([n,group])=>{
    const defeated=group.filter(r=>r.state==='沉没'&&r.stop===day).length;
    const boss=mean(group.map(r=>r.a[29+sea]));
    const other=mean(group.map(r=>r.a[26+sea]-r.a[29+sea]));
    const rows=group.filter(r=>r.a[entry]!==null);
    const ratio=pct(rows.filter(r=>r.a[entry]===r.a[entry+1]).length,rows.length);
    return [n,group.length,other,boss,defeated+' / '+group.length,...(known?[ratio]:[])];
  }).sort((a,b)=>a[0]-b[0]);
  table('dangerPath',['强敌胜','到达','途中战损','首领战损','沉没 / 遭遇',...(known?['满血入场']:[])],rows);
  $('routeHealth').textContent=known?'满血入场 '+full+' / '+known+' 局 · 平均船体 '+mean(observations.map(r=>r.a[entry]))+' / '+mean(observations.map(r=>r.a[entry+1])):'没有记录首领入场船体的航程。';
  $('routeNote').textContent='进入本海 '+underway.length+' 局，途中沉没 '+(underway.length-arrived.length)+' 局。表中只比较到达首领的航程，战损按局取平均。绕路可能和船体、装备有关，不能由此判定哪条路线更易通关。';
}
function spending(rows){
  const logged=focus.filter(r=>r.orders),known=rows.filter(r=>r.orders);
  const signs=logged.flatMap(r=>r.signed);
  show('decisions',!!logged.length);
  if(!logged.length)return;
  const settled=known.flatMap(r=>r.signed);
  const done=sum(signs.map(r=>r.done)),fresh=sum(signs.map(r=>r.fresh));
  const spent=sum(logged.map(r=>r.a[59]));
  $('orderStats').replaceChildren(tag('已接 '+signs.length+' 项'),tag('交付 '+done+' 项','good'),
    tag('新印 '+fresh+' 枚','gold'),tag('升旗支出 '+spent+' 灯火','sky'));
  table('byTask',['委托','接取','升旗','交付','新印'],tasks.slice(1).map(([name],i)=>{
    const jobs=settled.filter(r=>r.id===i+1),completed=sum(jobs.map(j=>j.done));
    return [name,jobs.length,sum(jobs.map(j=>j.paid)),completed,sum(jobs.map(j=>j.fresh))];
  }));
  const prizes=known.filter(r=>r.a[56]);
  const rowsByPrize=[];
  for(const name of firstPrizes){
    const picked=prizes.filter(r=>r.a[56]===name);
    const modes=name==='3 金币'?['']:['下战','首领战'];
    for(const mode of modes){
      const same=picked.filter(r=>!mode || r.convoy===(mode==='首领战'));
      if(!same.length)continue;
      const cell=el('td',name);
      if(mode)cell.append(el('small',mode));
      rowsByPrize.push([cell,pct(same.length,prizes.length),outcomeCell(same),mean(same.map(r=>r.a[17]))]);
    }
  }
  table('byPrize',['首胜奖励','占比','通关率','平均余金'],rowsByPrize);
  const pay=[];
  for(const [title,i] of [[insurance,57],[fleet,58]]){
    const owned=known.filter(r=>r.gear.includes(title));
    if(!owned.length)continue;
    const falls=owned.filter(r=>r.a[i]);
    const n=sum(falls.map(r=>r.a[i]));
    pay.push([title,owned.length,falls.length,falls.some(r=>r.a[i]===7)?n+'+':n,outcomeCell(falls),outcomeCell(owned.filter(r=>!r.a[i]))]);
  }
  show('balanceRows',!!pay.length);
  table('byBalance',['遗物','拥有','受影响','笔数','受影响胜率','其余胜率'],pay);
  $('orderNote').textContent='上方统计含放弃和在途。下表限有胜负的 '+known.length+' 局，已记录预领首胜选择 '+prizes.length+' 局。战旗每海 '+priceFlag+' 灯火，完成委托再胜首领可得 '+taskPay+' 灯火。';
}
function decisionDetail(d,r){
  const a=r.a,line=el('div',null,'tags');
  if(r.heirloom) {
    const gates=r.convoy;
    const buff=a[56]==='火药'?(gates?'每场首领战首段炮伤 +'+gatePowder:'下战首段炮伤 +6'):
      a[56]==='盾板'?(gates?'每场首领战第 2 回合 +'+gateShield+' 盾':'下战首回合 +8 盾'):'';
    line.append(tag(a[56]?'首胜 · '+a[56]+(buff?' · '+buff:''):'尚未领取首胜奖励','gold'));
  }
  if(r.gear.includes(insurance))line.append(tag('海险失效 '+dropLabel(a[57])+' 笔',a[57]?'bad':'good'));
  if(r.gear.includes(fleet))line.append(tag('舰队降档 '+dropLabel(a[58])+' 笔',a[58]?'bad':'good'));
  if(!r.signed.length){line.append(tag('未接委托'));d.append(line);return;}
  line.append(tag('升旗 '+a[59]+' 灯火','sky'),tag('交付 +'+sum(r.signed.map(s=>s.done))*taskPay+' 灯火','gold'));
  const tableWrap=el('div');
  table(tableWrap,['海域','委托','达标胜场','进度'],r.signed.map(s=>{
    const state=s.fresh?'新印':s.done?'已交付':r.final || r.stop>10*(s.sea+1)?'未交付':s.ready?'待胜首领':'在途';
    return [s.sea+1,s.paid?tasks[s.id][2]:s.title,s.n+' / '+s.goal,el('td',state,s.fresh?'gold':s.done?'good':'')];
  }));
  d.append(el('h4','灯塔委托'),line,tableWrap);
}
function showStats(){
  const settled=focus.filter(r=>r.played),real=settled.filter(r=>r.full);
  const wins=count(settled,'通关'),losses=count(settled,'沉没'),n=settled.length;
  const attempts=sum(real.map(r=>r.a[21])),perfect=sum(real.map(r=>r.a[22]));
  $('range').textContent='已筛选 '+focus.length+' / '+allRows().length+' 局';
  $('stats').replaceChildren(
    kpi('实战通关率',pct(wins,n),wins+' 通关 · '+losses+' 沉没','good'),
    kpi('胜负明确',n+' 局',count(focus,'放弃')+' 放弃 · '+count(focus,'进行中')+' 在途'),
    kpi('无伤胜利占比',pct(perfect,attempts),attempts?perfect+' / '+attempts+' 场胜利':'需新航程明细','gold'),
    kpi('平均最长连线',n?mean(settled.map(r=>r.a[20]))+' 格':'—','按每局最高连线'));
  const measured=settled.filter(r=>r.measured);
  const total=i=>sum(measured.map(r=>r.a[i]));
  const turns=total(19),defense=$('defense');
  const tracked=measured.filter(r=>r.approach),arrivals=tracked.filter(r=>r.a[52]!==null);
  const fresh=arrivals.filter(r=>r.a[52]===r.a[53]).length;
  defense.classList.toggle('hasBosses',!!tracked.length);
  const guarded=(label,won,attacks)=>kpi(label,pct(won,attacks),
    attacks?won+' / '+attacks+' 次来袭':'尚未遇到','gold');
  defense.replaceChildren();
  show('defense',!!measured.length);
  if(measured.length)defense.append(
    kpi('平均每回合连线',turns?(total(38)/turns).toFixed(1)+' 格':'—',turns+' 个出手回合','good'),
    kpi('平均每局破蟹',mean(measured.map(r=>r.a[39]))+' 只',measured.length+' 局有明细'),
    guarded('落锚化解率',total(41),total(40)),guarded('涌潮打断率',total(43),total(42)));
  if(tracked.length)defense.append(
    guarded('夜袭击退率',sum(tracked.map(r=>r.a[55])),sum(tracked.map(r=>r.a[54]))),
    kpi('满血迎战终王',pct(fresh,arrivals.length),
        arrivals.length?fresh+' / '+arrivals.length+' 次入场':'未抵达终王','good'));
  const old=focus.filter(r=>!r.full).length;
  $('hint').textContent=!focus.length?'这组条件下没有航程，可重置筛选。':
    (!n?'还没有明确胜负的实战，暂不计算通关率。':n<20?'样本只有 '+n+' 局，百分比容易受单场结果影响。':'同一局只计一次。')+
    (old?'含 '+old+' 份旧档快照，缺失数据留空。':'')+
    (new Set(focus.map(r=>r.edition)).size>1?'当前混合多个版本，可按航程规则筛选。':'')+
    (measured.length?'连线与破蟹从 0.5.6 起记录，先击沉敌人的回合不计入来袭。':'')+
    (tracked.length?'夜袭与入场船体从 0.5.7 起记录。':'');
  spending(settled);
  show('charts',n>0);
  if(n){charts(settled);routeRisk();}
}
function detail(r){
  const d=$('detail');d.replaceChildren();
  if(!r){d.append(el('p','没有可显示的记录','empty'));return;}
  const a=r.a;
  const title=el('div',null,'bar'),tags=el('div',null,'tags');
  title.append(el('h3',r.hero+' · '+r.tide+' · 第 '+r.stop+' 站'),tag(r.state,tone(r)));
  d.append(el('p',a[0]+'　'+r.edition+'　种子 '+r.seed,'kicker'),title);
  if(a[6])tags.append(tag(a[6]));
  tags.append(tag((r.heirloom?'预领 · ':'')+a[8],'gold'),tag(a[10]==='无'?'未带战术':'战术 '+a[10],'sky'));
  if(r.full){
    if(r.skill)tags.append(tag('主动 · '+r.skill,'good'));
    tags.append(tag('开局建设 '+a[7]+'/16'));
    if(!r.mask)tags.append(tag('未开试炼'));
    for(let i=0;i<3;++i)if(a[12+i])tags.append(tag(trials[i],'bad'));
  }
  d.append(tags);
  const facts=el('div',null,'facts');
  const block=(k,v)=>{const f=el('div');f.append(el('span',k),el('b',v));facts.append(f);};
  block('船体',a[15]+' / '+a[16]);block('回合',a[19]);block('最长连线',a[20]+' 格');
  block('战斗胜利',a[21]+' 场');block('强敌胜利',sum(a.slice(23,26))+' 场');block('余金',a[17]);
  if(r.measured){
    block('每回合连线',a[19]?(a[38]/a[19]).toFixed(1)+' 格':'—');
    block('累计连线',a[38]+' 格');block('破蟹',a[39]+' 只');
  }
  d.append(facts);
  if(r.full){
    const t=el('div');
    table(t,['海域','强敌胜','战损','首领战损',...(r.approach?['入场船体']:[])],[0,1,2].map(i=>{
      const entry=a[48+2*i],capacity=a[49+2*i];
      const hp=capacity?el('td',entry+'/'+capacity,entry===capacity?'good':''):null;
      return ['第 '+(i+1)+' 海',r.stop>10*i?a[23+i]:null,a[26+i],a[29+i],...(r.approach?[hp]:[])];
    }));
    d.append(t);
    const gained=r.heirloom?' · 首胜改领战备 · 首领战开局 +3 蓝':Object.hasOwn(units,a[8])?' · 补给 '+a[9]+units[a[8]]:'';
    d.append(el('p','无伤胜利 '+a[22]+' 场 · 支出 '+a[18]+' 金'+gained,'small'),
      el('p','施法　低 '+a[32]+' / 中 '+a[33]+' / 高 '+a[34]+'　战术触发 '+a[11]+' 场','small'));
  }else d.append(el('p','旧版只保留当前进度，无法补记战损、施法次数和补给累计效果。','warning'));
  if(r.orders)decisionDetail(d,r);
  if(r.measured){
    const fraction=i=>a[i]?a[i+1]+' / '+a[i]:'—';
    d.append(el('h4','来袭与应对'),el('p','化解落锚 '+fraction(40)+'　打断涌潮 '+fraction(42)+(r.approach?'　击退夜袭 '+fraction(54):''),'small'));
    nightDetail(d,r);
    if(a[19]){
      const net=a[44]-a[45]-a[46];
      const line=el('div',null,'tags');
      line.append(tag('末笔来袭 '+a[44]),tag('格挡 '+a[45],'sky'));
      if(a[46])line.append(tag('浮舱减伤 '+a[46],'good'));
      line.append(tag('穿透伤害 '+net,net?'bad':'good'));
      d.append(line,el('p','来袭已扣除技能抵消。穿透伤害包含超过剩余船体的部分。','note'));
    }else d.append(el('p','尚未出手，末笔伤害留空。','note'));
  }else if(r.full)d.append(el('p','此版本未记录每回合连格、首领应对和末笔伤害。','note'));
  d.append(el('h4','船员与遗物 · '+r.gear.length+' 件'));
  const cards=el('div',null,'tags');
  for(const item of r.gear)cards.append(tag(item));
  if(!r.gear.length)cards.append(el('small','尚未获得'));
  d.append(cards);
}
function list(){
  const p=$('list'),max=Math.ceil(focus.length/pageSize);
  p.replaceChildren();show('paging',max>1);
  $('prev').disabled=!page;$('next').disabled=page+1>=max;
  $('page').textContent=max>1?'第 '+(page+1)+' / '+max+' 页':focus.length+' 局';
  for(let j=page*pageSize;j<Math.min(focus.length,(page+1)*pageSize);++j){
    const r=focus[j],b=el('button'),top=el('div',null,'bar');
    top.append(el('strong',r.tide+' · '+r.hero),el('span',r.state,tone(r)));
    b.append(top,el('small','第 '+r.stop+' 站 · '+r.a[19]+' 回合 · '+(r.skill||r.a[8])+' · '+r.edition));
    b.setAttribute('aria-pressed',j===selected);
    b.onclick=()=>{
      for(const item of p.children)item.setAttribute('aria-pressed',item===b);
      selected=j;detail(r);
      if(matchMedia('(max-width:800px)').matches)$('detail').scrollIntoView({block:'nearest'});
    };
    p.append(b);
  }
  p.scrollTop=0;detail(focus[selected]);
}
function filter(){
  const mask=$('trial').value,level=$('level').value,supply=$('supply').value;
  const mission=$('mission').value,prize=$('prize').value;
  const accepts=r=>!mission || (r.orders && (mission==='flag'?r.a[59]>0:
    mission==='plain'?r.signed.length && !r.a[59]:mission==='skip'?!r.signed.length:r.signed.some(s=>s.title===mission)));
  focus=allRows().filter(r=>accepts(r) && (!prize || r.a[56]===prize) &&(!$('tide').value||r.tide===$('tide').value) &&
    (!$('hero').value||r.hero===$('hero').value) &&
    (!$('skill').value||r.skill===$('skill').value) &&
    (!$('edition').value||r.edition===$('edition').value) &&
    (!supply||(supply==='*'?r.heirloom:r.a[8]===supply)) &&
    (!level||(r.full && (level==='partial'?r.a[7]>0&&r.a[7]<16:r.a[7]===Number(level)))) &&
    (mask===''||(r.full && (mask==='0'?!r.mask:(r.mask&Number(mask))===Number(mask)))));
  page=selected=0;showStats();list();
}
function render(){
  const n=records.size-conflicts.size;
  show('toolbar',imports);show('results',n>0);
  $('export').disabled=!n;
  const s=$('summary');
  s.replaceChildren(tag(example?'示例数据':imports+' 份文件',example?'gold':'sky'),tag(n+' 局可用','good'));
  if(repeated)s.append(tag('已合并 '+repeated+' 条重复记录'));
  if(conflicts.size)s.append(tag('结局冲突，排除 '+conflicts.size+' 局','bad'));
  const used=new Set(allRows().map(r=>r.skill).filter(Boolean));
  show('skillLabel',!!used.size);
  const spell=$('skill'),last=spell.value;
  spell.replaceChildren(new Option('全部',''));
  for(const name of skills)if(used.has(name))spell.add(new Option(name,name));
  if(used.has(last))spell.value=last;
  show('missionLabel',allRows().some(r=>r.orders));
  show('prizeLabel',allRows().some(r=>r.a[56]));
  const packs=new Set(allRows().map(r=>r.a[8]).filter(Boolean));
  const selector=$('supply');selector.replaceChildren(new Option('全部',''));
  if([...packs].some(n=>ownerOf.has(n)))selector.add(new Option('所有预领','*'));
  for(const name of packs)selector.add(new Option((ownerOf.has(name)?'预领 · ':'')+name,name));
  careerPanel();filter();
}
$('add').onclick=()=>$('files').click();
$('files').onchange=e=>{const files=[...e.target.files];e.target.value='';addFiles(files);};
$('demo').onclick=()=>{
  if(imports && !example){note('请先导出或清空已载入的战报，再打开示例。');return;}
  clear();example=true;ingest({rows:parseCsv(demo)});render();
  note('这是 '+allRows().length+' 条独立模拟航程。选择自己的文件后会自动移除示例。');
};
$('reset').onclick=clear;
function downloadCsv(name,csv){
  const url=URL.createObjectURL(new Blob([csv],{type:'text/csv;charset=utf-8'}));
  const a=el('a');a.href=url;a.download=name;
  document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),6000);
}
$('export').onclick=()=>{
  const rows=allRows();if(!rows.length)return;
  downloadCsv('MistHarbor-'+(example?'sample':'merged')+'-'+rows.length+'.csv',encode(rows));
};
$('exportCareer').onclick=()=>{
  if(career?.[0])downloadCsv('MistHarbor-career-'+career[1]+'.csv',encodeCareer(career));
};
for(const id of settings)$(id).onchange=filter;
$('seaIndex').onchange=routeRisk;
$('all').onclick=()=>{resetFilters();filter();};
for(const [id,n] of [['prev',-1],['next',1]])$(id).onclick=()=>{page+=n;selected=page*pageSize;list();};
let entered=0;
for(const type of ['dragenter','dragover','dragleave','drop'])window.addEventListener(type,e=>{
  e.preventDefault();
  if(type==='dragenter')++entered;
  if(type==='dragleave')entered=Math.max(0,entered-1);
  if(type==='drop'){entered=0;addFiles(Array.from(e.dataTransfer.files));}
  document.body.classList.toggle('over',entered>0);
});
})();
