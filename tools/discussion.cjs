// Bundle the local illustration sheets for offline design reviews on a phone.
const fs=require('node:fs');
let sharp;
try {sharp=require('sharp');}
catch {sharp=require('node:module').createRequire(process.execPath)('sharp');}

(async()=>{
  let html=fs.readFileSync('docs/captains.html','utf8');
  const release=/<small>MIST HARBOR\s*\/\s*([\d.]+)<\/small>/.exec(html)?.[1];
  const base='../exports/'+release+'/';
  for(const name of ['MistHarbor.html','MistHarbor-Logbook.html']){
    const link='href="'+base+name+'"';
    if(!release||!html.includes(link))throw Error('Outdated source link for '+name);
    html=html.replaceAll(link,'href="'+name+'"');
  }
  if(html.includes('../exports/'))throw Error('Unbundled source export link');
  for(const [name,width] of Object.entries({harbor:1280,waters:960,captains:576,tokens:320,rivals:480})){
    const file='assets/'+name+'.png';
    const data=await sharp(file).resize({width,withoutEnlargement:true}).webp({quality:93}).toBuffer();
    html=html.replaceAll('../'+file,'data:image/webp;base64,'+data.toString('base64'));
  }
  if(html.includes('../assets'))throw Error('Unbundled image in discussion page');
  const dest=process.argv[2]||'exports/MistHarbor-Design.html';
  fs.mkdirSync(require('node:path').dirname(dest),{recursive:true});
  fs.writeFileSync(dest,html);
  console.log(dest+'  '+fs.statSync(dest).size+' bytes');
})().catch(e=>{console.error(e);process.exitCode=1;});
