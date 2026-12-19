function nativeStaging(base,extra) {
 const b=base(), e=extra(base), files={},manifest={schema:1,format:"COL3",status:"review-only; no engine load verified",models:[],deferred:[]};
 const models=[...Object.entries(b.categories),...Object.entries(e.categories)].flatMap(([category,arr])=>arr.map(m=>({...m,category})));
 const enc="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
 function b64(a){let s="";for(let i=0;i<a.length;i+=3){let v=(a[i]<<16)|((a[i+1]??0)<<8)|(a[i+2]??0);s+=enc[v>>18&63]+enc[v>>12&63]+(i+1<a.length?enc[v>>6&63]:"=")+(i+2<a.length?enc[v&63]:"=")}return s}
 function collision(m,name){
  const vertices=[],faces=[],seen=new Map();let dropped=0, excluded=0;
  function index(v){const q=v.map(x=>Math.round(x*128));if(q.some(x=>x<-32768||x>32767))throw Error("COL fixed point limit");const k=q.join(",");if(!seen.has(k)){seen.set(k,vertices.length);vertices.push(q)}return seen.get(k)}
  for(const p of m.parts){
    if(["water","light","screen"].includes(p.mat)||/^(water|jet|contents)$/.test(p.name)){excluded++;continue}
    for(const f of p.faces)for(let j=1;j<f.length-1;j++){
      const inds=[f[0],f[j],f[j+1]].map(k=>index(p.verts[k]));
      const [a,b,c]=inds.map(i=>vertices[i]),u=b.map((x,k)=>x-a[k]),v=c.map((x,k)=>x-a[k]);
      const n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];
      if(new Set(inds).size!==3||!n.some(Boolean)){dropped++;continue}
      faces.push(inds);
    }
  }
  if(!faces.length)return null;
  // Remove vertices not referenced after quantization, remap.
  const used=[...new Set(faces.flat())].sort((a,b)=>a-b), remap=new Map(used.map((x,i)=>[x,i])), verts=used.map(i=>vertices[i]), tris=faces.map(f=>f.map(i=>remap.get(i)));
  if(verts.length>65535||tris.length>65535)throw Error("COL count");
  const min=[0,1,2].map(k=>Math.min(...verts.map(v=>v[k]))/128),max=[0,1,2].map(k=>Math.max(...verts.map(v=>v[k]))/128),center=min.map((x,k)=>(x+max[k])/2),radius=Math.max(...verts.map(v=>Math.hypot(...v.map((q,k)=>q/128-center[k]))));
  const start=120, faceStart=(start+verts.length*6+3)&~3, bytes=new Uint8Array(faceStart+tris.length*8),view=new DataView(bytes.buffer);
  bytes.set([67,79,76,51]);view.setUint32(4,bytes.length-8,true);for(let i=0;i<name.length;i++)bytes[8+i]=name.charCodeAt(i);view.setUint16(30,0xffff,true);
  [...min,...max,...center,radius+0.00001].forEach((x,i)=>view.setFloat32(32+4*i,x,true));
  view.setUint16(76,tris.length,true);view.setUint32(80,2,true);view.setUint32(96,start-4,true);view.setUint32(100,faceStart-4,true);
  verts.forEach((v,i)=>v.forEach((q,k)=>view.setInt16(start+i*6+k*2,q,true)));
  tris.forEach((f,i)=>{f.forEach((q,k)=>view.setUint16(faceStart+i*8+k*2,q,true));view.setUint8(faceStart+i*8+6,0);view.setUint8(faceStart+i*8+7,0xff)});
  if(bytes.length-32>32768)throw Error("engine loose COL buffer limit");
  return {bytes,vertices:verts.length,faces:tris.length,dropped,excluded,bounds:[min,max]};
 }
 // Assign short deterministic source names. No runtime model ID assigned.
 for(let i=0;i<models.length;i++){
  const m=models[i],name="lw"+String(i+1).padStart(4,"0");
  if(["vehicles","vehicle_states","aircraft","aircraft_states"].includes(m.category)||m.catalogName==="Dog"||m.catalogName==="Cat"){manifest.deferred.push({source:m.id,category:m.category,name,reason:"vehicle component or animal requires dedicated native model/rig"});continue}
  const out=collision(m,name);if(!out){manifest.deferred.push({source:m.id,category:m.category,name,reason:"no usable solid collision triangles"});continue}
  files[name+".col"]=b64(out.bytes);
  const {bytes,...stats}=out;
  manifest.models.push({source:m.id,category:m.category,name,modelId:null,bytes:bytes.length,...stats});
 }
 return {manifest,files};
}
module.exports=nativeStaging;
if(require.main===module){const fs=require('node:fs');const path=require('node:path');const out=process.argv[2];if(!out)throw Error('Usage: node native_collision_staging.cjs NEW_DIRECTORY');const pack=nativeStaging(require('./world_asset_recipes.cjs'),require('./world_extra_recipes.cjs'));fs.mkdirSync(out);for(const [name,data] of Object.entries(pack.files))fs.writeFileSync(path.join(out,name),Buffer.from(data,'base64'),{flag:'wx'});fs.writeFileSync(path.join(out,'manifest.json'),JSON.stringify(pack.manifest,null,2)+'\n',{flag:'wx'});console.log(pack.manifest.models.length+' COL3 files staged');}
