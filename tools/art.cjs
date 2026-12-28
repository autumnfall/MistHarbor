// Compile the source atlases to fixed-size RGBA texels for the three native targets.
// Run with Node.js + sharp. Also support Node distributions with bundled modules.
const fs = require('node:fs');
let sharp;
try { sharp = require('sharp'); }
catch { sharp = require('node:module').createRequire(process.execPath)('sharp'); }

const tables = {seas:[], actors:[], faces:[], icons:[], harbors:[], treasures:[]};
const parts = [];
let total = 0;
async function atlas(name, table, columns, rows, width, height, crop) {
    const src = sharp('assets/' + name + '.png');
    const meta = await src.metadata();
    for (let i = 0; i < rows*columns; ++i) {
        const cellW=meta.width/columns, cellH=meta.height/rows;
        const left=cellW*(i%columns), top=cellH*Math.floor(i/columns);
        const [x,y,w,h] = crop?.[i] ?? [left,top,cellW,cellH];
        const texels = await src.clone().extract({left:x,top:y,width:w,height:h})
            .resize(width,height,{fit:'fill'}).ensureAlpha().raw().toBuffer();
        const id = table+tables[table].length;
        parts.push('static const uint32_t '+id+'[]={');
        for(let j=0;j<texels.length;j+=width*4){
            const row=[];
            for(let k=j;k<j+width*4;k+=4){
                const v=texels.readUInt32LE(k);
                row.push((v>>>24)<115 ? '0' : '0xff'+(v&0xffffff).toString(16).padStart(6,'0'));
            }
            parts.push(row.join(',')+',');
        }
        total+=width*height;
        parts.push('};');
        tables[table].push('{'+id+','+width+','+height+'}');
    }
}
async function main(){
    await atlas('harbor','seas',1,1,432,144);
    await atlas('waters','seas',1,3,432,144,[[0,1,1254,415],[0,419,1254,415],[0,837,1254,415]]);
    await atlas('harbor-square','seas',1,1,360,360);
    await atlas('waters-square','seas',3,1,300,300);
    await atlas('eclipse','seas',1,1,380,380);
    // The first bow and the last crown cross the mathematical cell borders.
    await atlas('fleet','actors',4,3,112,104,{
        0:[4,0,375,356],1:[381,0,340,356],
        8:[0,721,362,365],11:[1075,716,373,370]
    });
    // The ship's bowsprit reaches close to the center divider. Keep the
    // source padding on the upper edge while matching the fleet's scale.
    await atlas('rivals','actors',2,2,112,104,[
        [53,13,556,555],[654,14,566,561],[3,646,602,571],[627,630,627,595]
    ]);
    await atlas('captains','faces',3,1,84,84);
    await atlas('tokens','icons',4,3,48,48);
    await atlas('ports','harbors',1,3,450,150,[[0,0,1254,416],[0,419,1254,414],[0,837,1254,417]]);
    await atlas('treasures','treasures',6,3,48,48,Array.from({length:18},(_,i)=>{
        const x=Math.round(i%6*1774/6),y=Math.round(Math.floor(i/6)*887/3);
        return [x,y,Math.min(296,1774-x),Math.min(296,887-y)];
    }));
    for(const [name,items] of Object.entries(tables))
        parts.push('const Art '+name+'[]={'+items.join(',')+'};');
    fs.mkdirSync('build',{recursive:true});
    fs.writeFileSync('build/art.inc',parts.join('\n')+'\n');
    console.log('Packed',total,'RGBA texels');
}
main().catch(e=>{console.error(e);process.exitCode=1;});
