// Retain the exact palette and timing. Consecutive identical frames may
// share an animation page, so verify total duration rather than page count.
const fs=require('node:fs');
const assert=require('node:assert/strict');
let sharp;
try{sharp=require('sharp');}
catch{sharp=require('node:module').createRequire(process.execPath)('sharp');}
const source=process.argv[2],output=process.argv[3];
const pixels=fs.readFileSync(source);
const width=400,pageHeight=480,channels=4,count=pixels.length/(width*pageHeight*channels);
assert(Number.isInteger(count) && count>200 && count<400);
(async()=>{
  const raw={width,height:pageHeight*count,channels,pageHeight};
  await sharp(pixels,{raw}).webp({lossless:true,effort:2,loop:0,delay:Array(count).fill(50)}).toFile(output);
  const {width:w,pageHeight:h,delay}=await sharp(output,{animated:true}).metadata();
  assert.equal(w,width);assert.equal(h,pageHeight);
  assert.equal(delay.reduce((a,b)=>a+b,0),50*count);
  const decoded=await sharp(output,{animated:true}).ensureAlpha().raw().toBuffer();
  const stride=width*pageHeight*channels;
  let offset=0;
  delay.forEach((ms,i)=>{
    assert.equal(ms%50,0);
    const frame=decoded.subarray(i*stride,(i+1)*stride);
    for(let j=0;j<ms;j+=50){
      assert(frame.equals(pixels.subarray(offset,offset+stride)),'frame '+offset/stride);
      offset+=stride;
    }
  });
  assert.equal(offset,pixels.length);
  console.log('PASS silent drill',output,w,h,50*count,'ms',fs.statSync(output).size,'bytes');
})().catch(e=>{console.error(e);process.exitCode=1;});
