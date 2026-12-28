// Encode the renderer's raw output without changing its pixels.
const fs=require('node:fs');
let sharp;
try {sharp=require('sharp');}
catch {sharp=require('node:module').createRequire(process.execPath)('sharp');}
const dir='build/frames/';
(async()=>{
    for(const f of fs.readdirSync(dir)){
        const match=f.match(/^(.+)\.(\d+)x(\d+)\.rgba$/);
        if(!match)continue;
        const [,name,w,h]=match;
        const raw={width:+w,height:+h,channels:4};
        const image=sharp(fs.readFileSync(dir+f),{raw});
        await image.png().toFile(dir+name+'.png');
        if(name==='icon')await image.clone().resize(48,48).png().toFile(dir+'icon48.png');
    }
})().catch(e=>{console.error(e);process.exitCode=1;});
