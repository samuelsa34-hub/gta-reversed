function makeDffLibrary(base,extra,collisionManifest){
 const original=base(), additions=extra(base), palette=original.palette;
 const models=new Map([...Object.values(original.categories),...Object.values(additions.categories)].flat().map(x=>[x.id,x]));
 const stamp=0x1803ffff, enc="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
 const concat=(...a)=>{const out=new Uint8Array(a.reduce((n,x)=>n+x.length,0));let i=0;for(const x of a){out.set(x,i);i+=x.length}return out};
 const words=(values,kind="u32")=>{const width=kind==="u16"?2:4, a=new Uint8Array(values.length*width),v=new DataView(a.buffer);values.forEach((x,i)=>kind==="float"?v.setFloat32(i*width,x,true):kind==="u16"?v.setUint16(i*width,x,true):v.setUint32(i*width,x,true));return a};
 const chunk=(type,...body)=>{const payload=concat(...body);return concat(words([type,payload.length,stamp]),payload)};
 const st=(...parts)=>chunk(1,...parts),ext=(...p)=>chunk(3,...p);
 const str=s=>Uint8Array.from([...s].map(x=>x.charCodeAt(0)).concat([0]));
 function b64(a){let s="";for(let i=0;i<a.length;i+=3){let v=(a[i]<<16)|((a[i+1]??0)<<8)|(a[i+2]??0);s+=enc[v>>18&63]+enc[v>>12&63]+(i+1<a.length?enc[v>>6&63]:"=")+(i+2<a.length?enc[v&63]:"=")}return s}
 function dff(m,name){
  const mats=[...new Set(m.parts.map(p=>p.mat))],groups=mats.map(()=>[]),positions=[],normals=[],triangles=[];
  for(const p of m.parts)for(const f of p.faces)for(let j=1;j<f.length-1;j++){
   const [a,b,c]=[f[0],f[j],f[j+1]].map(i=>p.verts[i]),u=b.map((x,i)=>x-a[i]),v=c.map((x,i)=>x-a[i]);
   let n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]],l=Math.hypot(...n);
   if(l<1e-10)throw Error("degenerate "+m.id);n=n.map(x=>x/l);
   const i=positions.length/3,mat=mats.indexOf(p.mat);
   positions.push(...a,...b,...c);normals.push(...n,...n,...n);
   triangles.push(i+1,i,mat,i+2);groups[mat].push(i,i+1,i+2);
  }
  const count=positions.length/3;if(count>65535||!count)throw Error("vertex limit");
  const center=m.bounds.map(([a,b])=>(a+b)/2);
  let r=0;for(let i=0;i<positions.length;i+=3)r=Math.max(r,Math.hypot(...center.map((x,k)=>positions[i+k]-x)));
  const gStruct=st(words([0x72,triangles.length/4,count,1]),words(triangles,"u16"),words([...center,r+1e-5],"float"),words([1,1]),words(positions,"float"),words(normals,"float"));
  const matChunks=mats.map(mat=>{const color=palette[mat].map(x=>Math.round(x*255));return chunk(7,st(words([0]),Uint8Array.from([...color,mat==="glass"?110:255]),words([0,0]),words([1,0,1],"float")),ext())});
  const materialList=chunk(8,st(words([mats.length,...mats.map(()=>0xffffffff)])),...matChunks);
  const bin=chunk(0x50e,words([0,mats.length,count]),...groups.map((g,i)=>words([g.length,i,...g])));
  const geometry=chunk(0xf,gStruct,materialList,ext(bin));
  const frameList=chunk(0xe,st(words([1]),words([1,0,0,0,1,0,0,0,1,0,0,0],"float"),words([0xffffffff,0])),ext(chunk(0x253f2fe,str(name))));
  const clump=chunk(0x10,st(words([1,0,0])),frameList,chunk(0x1a,st(words([1])),geometry),chunk(0x14,st(words([0,0,5,0])),ext()),ext());
  return {bytes:clump,triangles:triangles.length/4,vertices:count,materials:mats.length};
 }
 const files={},manifest={schema:1,format:"RenderWare 3.6.0.3 DFF",status:"experimental untextured static clumps; not engine-tested",models:[]};
 for(const row of collisionManifest.models){const m=models.get(row.source);if(!m)throw Error(row.source);const {bytes,...stats}=dff(m,row.name);files[row.name+".dff"]=b64(bytes);manifest.models.push({name:row.name,source:row.source,category:row.category,bytes:bytes.length,...stats})}
 return {files,manifest};
}
module.exports=makeDffLibrary;
if(require.main===module){const fs=require('node:fs');const path=require('node:path');const out=process.argv[2];if(!out)throw Error('Usage: node native_dff_staging.cjs NEW_DIRECTORY');const b=require('./world_asset_recipes.cjs'),e=require('./world_extra_recipes.cjs');const col=require('./native_collision_staging.cjs')(b,e);const p=makeDffLibrary(b,e,col.manifest);fs.mkdirSync(out);for(const [name,data] of Object.entries(p.files))fs.writeFileSync(path.join(out,name),Buffer.from(data,'base64'),{flag:'wx'});fs.writeFileSync(path.join(out,'manifest.json'),JSON.stringify(p.manifest,null,2)+'\n',{flag:'wx'});console.log(p.manifest.models.length+' DFF candidates staged');}
