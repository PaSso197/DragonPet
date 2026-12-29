const sharp=require('sharp'),fs=require('fs');(async()=>{
if(fs.readdirSync('layers').filter(f=>f.endsWith('.png')).length!==39)throw Error('Expected 39 layers');let data=[],meta=['#pragma once\nnamespace dragon { struct Sprite{int x,y,w,h,pw,ph,offset;}; inline constexpr Sprite art[]={{},'];let offset=0
for(let f of fs.readdirSync('layers').filter(f=>f.endsWith('.png')).sort()){
let {data:buf,info}=await sharp('layers/'+f).trim({threshold:2}).png().toBuffer({resolveWithObject:true})
let {width:w,height:h,trimOffsetLeft:x,trimOffsetTop:y}=info
let pw=Math.max(3,Math.round(w*.32)),ph=Math.max(3,Math.round(h*.32))
let raw=await sharp(buf).resize(pw,ph,{fit:'fill'}).raw().toBuffer()
for(let i=0;i<raw.length;i+=4){let a=raw[i+3]/255,r=raw[i];raw[i]=Math.round(raw[i+2]*a);raw[i+1]=Math.round(raw[i+1]*a);raw[i+2]=Math.round(r*a)}
meta.push('{'+[-x,-y,w,h,pw,ph,offset].join(',')+'}, // '+f)
data.push(raw);offset+=raw.length}
fs.writeFileSync('atlas.bin',Buffer.concat(data));fs.writeFileSync('Atlas.h',meta.join('\n')+'\n}; inline constexpr int bytes='+offset+'; }')
})()
