function validateDff(pack){
 const chars="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
 function decode(s){if(typeof s!=="string"||!s.length||s.length%4||!/^[A-Za-z0-9+/]+={0,2}$/.test(s))throw Error("base64");let a=[];for(let i=0;i<s.length;i+=4){let x=chars.indexOf(s[i]),y=chars.indexOf(s[i+1]),z=chars.indexOf(s[i+2]),w=chars.indexOf(s[i+3]);a.push(x<<2|y>>4);if(z>=0)a.push((y&15)<<4|z>>2);if(w>=0)a.push((z&3)<<6|w)}return new Uint8Array(a)}
 const seen=new Set();let total=0;
 for(const m of pack.manifest.models){
  if(seen.has(m.name)||!/^lw[0-9]{4}$/.test(m.name))throw Error("name");seen.add(m.name);
  const bytes=decode(pack.files[m.name+".dff"]),v=new DataView(bytes.buffer);
  const u32=i=>v.getUint32(i,true),u16=i=>v.getUint16(i,true),f32=i=>v.getFloat32(i,true);
  function children(start,end){const arr=[];for(let p=start;p<end;){if(end-p<12||u32(p+8)!==0x1803ffff)throw Error("chunk");const stop=p+12+u32(p+4);if(stop>end)throw Error("chunk overrun");arr.push({id:u32(p),start:p+12,end:stop});p=stop}return arr}
  const expect=(arr,ids)=>{if(arr.map(x=>x.id).join()!==ids.join())throw Error("chunk tree")};
  if(bytes.length!==m.bytes)throw Error("length");const root=children(0,bytes.length);expect(root,[16]);
  const c=children(root[0].start,root[0].end);expect(c,[1,14,26,20,3]);if(u32(c[0].start)!==1)throw Error("atomic count");
  const frames=children(c[1].start,c[1].end);expect(frames,[1,3]);if(u32(frames[0].start)!==1||u32(frames[0].start+52)!==0xffffffff)throw Error("frame");
  const frameExt=children(frames[1].start,frames[1].end);expect(frameExt,[0x253f2fe]);if(String.fromCharCode(...bytes.slice(frameExt[0].start,frameExt[0].end-1))!==m.name)throw Error("frame name");
  const atom=children(c[3].start,c[3].end);expect(atom,[1,3]);if(u32(atom[0].start)||u32(atom[0].start+4)||u32(atom[0].start+8)!==5)throw Error("atomic index");
  const gl=children(c[2].start,c[2].end);expect(gl,[1,15]);if(u32(gl[0].start)!==1)throw Error("geometry count");
  const g=children(gl[1].start,gl[1].end);expect(g,[1,8,3]);const off=g[0].start;
  const nt=u32(off+4),nv=u32(off+8);if(u32(off)!==0x72||nt!==m.triangles||nv!==m.vertices||nv!==nt*3||u32(off+12)!==1||g[0].end-off!==40+nt*8+nv*24)throw Error("geometry size");
  const mat=children(g[1].start,g[1].end);if(mat.length!==m.materials+1||mat[0].id!==1||u32(mat[0].start)!==m.materials||mat.slice(1).some(x=>x.id!==7))throw Error("materials");
  for(let i=1;i<mat.length;i++){const mparts=children(mat[i].start,mat[i].end);expect(mparts,[1,3]);if(mparts[0].end-mparts[0].start!==28||u32(mparts[0].start+12)!==0)throw Error("material structure")}
  const groups=Array.from({length:m.materials},()=>[]);
  for(let t=0;t<nt;t++){const p=off+16+t*8,a=u16(p+2),b=u16(p),c=u16(p+6),mt=u16(p+4);if(Math.max(a,b,c)>=nv||mt>=m.materials||new Set([a,b,c]).size!==3)throw Error("index");groups[mt].push(a,b,c)}
  const morph=off+16+nt*8,center=[f32(morph),f32(morph+4),f32(morph+8)],radius=f32(morph+12);
  if(u32(morph+16)!==1||u32(morph+20)!==1||!Number.isFinite(radius)||radius<=0)throw Error("morph");
  for(let i=0;i<nv;i++){const p=morph+24+i*12,q=morph+24+nv*12+i*12,xyz=[f32(p),f32(p+4),f32(p+8)],n=[f32(q),f32(q+4),f32(q+8)];if(![...xyz,...n].every(Number.isFinite)||Math.abs(Math.hypot(...n)-1)>1e-5||Math.hypot(...xyz.map((x,k)=>x-center[k]))>radius+1e-5)throw Error("vertex/normal")}
  const ex=children(g[2].start,g[2].end);expect(ex,[0x50e]);let p=ex[0].start;if(u32(p)!==0||u32(p+4)!==m.materials||u32(p+8)!==nv)throw Error("binmesh");p+=12;
  for(let i=0;i<groups.length;i++){if(u32(p)!==groups[i].length||u32(p+4)!==i)throw Error("split");p+=8;for(const idx of groups[i]){if(u32(p)!==idx)throw Error("split index");p+=4}}
  if(p!==ex[0].end)throw Error("split tail");total+=nt;
 }
 if(seen.size!==Object.keys(pack.files).length)throw Error("file count");
 return {files:seen.size,triangles:total};
}
module.exports=validateDff;
if(require.main===module){const fs=require('node:fs');const path=require('node:path');const b=require('./world_asset_recipes.cjs'),e=require('./world_extra_recipes.cjs');const p=require('./native_dff_staging.cjs')(b,e,require('./native_collision_staging.cjs')(b,e).manifest);console.log(validateDff(p));const sample=JSON.parse(fs.readFileSync(path.resolve(__dirname,'../../assets/living_world/native_collision/dff_sample_bundle.json'),'utf8'));console.log(validateDff(sample));for(const [n,s] of Object.entries(sample.files))if(s!==p.files[n])throw Error('sample mismatch');}
