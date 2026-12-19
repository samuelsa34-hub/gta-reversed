function validateBundle(pack){
 const chars="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
 function decode(s){if(!/^[A-Za-z0-9+/]+={0,2}$/.test(s)||s.length%4)throw Error("invalid base64");let arr=[];for(let i=0;i<s.length;i+=4){const a=chars.indexOf(s[i]),b=chars.indexOf(s[i+1]),c=chars.indexOf(s[i+2]),d=chars.indexOf(s[i+3]);arr.push(a<<2|b>>4);if(c>=0)arr.push((b&15)<<4|c>>2);if(d>=0)arr.push((c&3)<<6|d)}return new Uint8Array(arr)}
 const names=new Set();let faces=0;
 for(const m of pack.manifest.models){
  if(names.has(m.name)||!/^lw[0-9]{4}$/.test(m.name)||m.modelId!==null)throw Error("duplicate or unsafe ID");
  names.add(m.name);const bytes=decode(pack.files[m.name+".col"]),v=new DataView(bytes.buffer);
  const u16=i=>v.getUint16(i,true),u32=i=>v.getUint32(i,true),f32=i=>v.getFloat32(i,true);
  if(String.fromCharCode(...bytes.slice(0,4))!=="COL3"||u32(4)!==bytes.length-8||bytes.length!==m.bytes||String.fromCharCode(...bytes.slice(8,14))!==m.name||u16(30)!==65535||u32(80)!==2)throw Error("header "+m.name);
  if(u16(72)||u16(74)||u16(78)||u32(84)||u32(88)||u32(92)||u32(104)||u32(108)||u32(112)||u32(116))throw Error("unexpected section");
  const count=u16(76),start=u32(96)+4,end=u32(100)+4;
  if(count!==m.faces||start!==120||end%4||end-start!==((m.vertices*6+3)&~3)||end+count*8!==bytes.length)throw Error("offset "+m.name);
  const xyz=i=>[0,1,2].map(k=>v.getInt16(start+i*6+k*2,true));
  const min=[f32(32),f32(36),f32(40)],max=[f32(44),f32(48),f32(52)],center=[f32(56),f32(60),f32(64)],r=f32(68);
  if(![...min,...max,...center,r].every(Number.isFinite)||r<=0)throw Error("bounds");
  const used=new Set();
  for(let i=0;i<count;i++){
   const off=end+i*8,idx=[u16(off),u16(off+2),u16(off+4)];
   if(new Set(idx).size!==3||idx.some(k=>k>=m.vertices))throw Error("index");
   const [a,b,c]=idx.map(xyz),u=b.map((x,k)=>x-a[k]),w=c.map((x,k)=>x-a[k]);
   if(![u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]].some(Boolean))throw Error("zero area");
   idx.forEach(k=>used.add(k));
  }
  if(used.size!==m.vertices)throw Error("unused vertex");
  for(const i of used){const p=xyz(i).map(x=>x/128);if(p.some((q,k)=>q<min[k]||q>max[k])||Math.hypot(...p.map((x,k)=>x-center[k]))>r+1e-5)throw Error("bounds coverage")}
  faces+=count;
 }
 if(names.size!==Object.keys(pack.files).length||names.size+pack.manifest.deferred.length!==345)throw Error("coverage");
 return {files:names.size,faces,deferred:pack.manifest.deferred.length};
}
module.exports=validateBundle;
if(require.main===module){const fs=require('node:fs');const path=require('node:path');const p=JSON.parse(fs.readFileSync(path.resolve(__dirname,'../../assets/living_world/native_collision/col3_bundle.json'),'utf8'));console.log(validateBundle(p));}
