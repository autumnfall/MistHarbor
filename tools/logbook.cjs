'use strict';
const fs=require('node:fs'),path=require('node:path');
let sharp;
try{sharp=require('sharp');}
catch{sharp=require('node:module').createRequire(process.execPath)('sharp');}
(async()=>{
  const binary=file=>fs.readFileSync(file).toString('base64');
  const read=file=>fs.readFileSync(file,'utf8');
  const version=read('src/app.hpp').match(/Release\[\]="([0-9.]+)"/)[1];
  const art=await sharp('assets/harbor.png').resize({width:1280,withoutEnlargement:true}).webp({quality:90}).toBuffer();
  const [prices,...relics]=read('build/folio.tsv').trim().split(/\r?\n/).map(line=>line.split('\t'));
  if(relics.length!==18 || new Set(relics.map(row=>row[0])).size!==18 ||
     relics.some(([n,c,b,t],i)=>!n||+c!==Math.floor(i/6)||!b||!/^[012]$/.test(t)))throw Error('Invalid relic list');
  const [terms,...missions]=read('build/tasks.tsv').trimEnd().split(/\r?\n/).map(line=>line.split('\t'));
  if(terms.length!==4 || missions.length!==4 || missions.some(row=>row.length!==6))throw Error('Invalid mission list');
  const skills=read('build/arts.tsv').trimEnd().split(/\r?\n/).map(line=>line.split('\t'));
  if(skills.length!==9 || new Set(skills.map(a=>a[2])).size!==9 ||
    skills.some(([h,s,name],i)=>+h!==Math.floor(i/3)||+s!==i%3||!name))throw Error('Invalid skills');
  const [items,...night]=read('build/night.tsv').trimEnd().split(/\r?\n/).map(line=>line.split('\t'));
  if(items.length!==3 || night.length!==48 || new Set(night.map(a=>a.slice(0,3).join('/'))).size!==48 ||
    night.some(a=>a.length!==7 || a.slice(2).some(k=>!/^\d+$/.test(k))))throw Error('Invalid raid table');
  const convoy=Object.fromEntries(night.map(a=>[a.slice(0,3).join('/'),a.slice(3).map(Number)]));
  let source=read('platform/web/records.html');
  for(const [key,value] of Object.entries({
    SCRIPT:read('platform/web/records.js'),VERSION:version,
    RELICS:JSON.stringify(relics),PRICES:JSON.stringify(prices.map(Number)),
    ARTS:JSON.stringify(skills.map(a=>a[2])),
    TERMS:JSON.stringify(terms),MISSIONS:JSON.stringify(missions),
    RAID:JSON.stringify(convoy),CARGO:JSON.stringify(items.map(Number)),
    ICON:binary('platform/web/icon.png'),HARBOR:art.toString('base64'),
    ENGINE:binary('build/records.wasm'),DEMO:binary('build/example.csv')
  })) {
    if(!source.includes('__'+key+'__'))throw Error('Missing '+key);
    source=source.replaceAll('__'+key+'__',()=>value);
  }
  if(/__[A-Z]{3,}__/.test(source))throw Error('Missing resource');
  const out=process.argv[2];
  fs.mkdirSync(path.dirname(out),{recursive:true});fs.writeFileSync(out,source);
  console.log(out+'  '+fs.statSync(out).size+' bytes');
})().catch(e=>{console.error(e);process.exitCode=1;});
