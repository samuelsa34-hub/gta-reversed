function exportLibrary(buildLibrary){
const {categories,palette}=buildLibrary(), files={}, manifest={schema:2,units:"metres",up:"Z",runtimeModelIds:null,sourceOnly:true,materialFile:"world.mtl",categories:{}};
const fmt=x=>String(Math.round(x*100000)/100000);
const esc=s=>s.replace(/&/g,"&amp;").replace(/</g,"&lt;");
const mtl=Object.entries(palette).map(([m,c])=>`newmtl ${m}\nKd ${c.map(fmt).join(" ")}\nKa 0.12 0.12 0.12\nKs 0.2 0.2 0.2\nNs ${m==="metal"||m==="glass"?70:12}\nd ${m==="glass"?0.42:1}\nillum 2\n`).join("\n");
files["world.mtl"]=mtl;
let ids=new Set(),totalTris=0;
for(const [cat,models] of Object.entries(categories)){
 const output=["# Original Living World source meshes; metres, Z-up. Gallery offsets in manifest.","mtllib world.mtl"], row=6, cellW=1+Math.max(...models.map(m=>m.bounds[0][1]-m.bounds[0][0])),cellD=1+Math.max(...models.map(m=>m.bounds[1][1]-m.bounds[1][0]));let vertex=1,tris=0;
 const manifestModels=[];
 const svgW=1000,cols=5,cw=200,ch=175,rows=Math.ceil(models.length/cols),svgH=68+rows*ch+20;
 const svg=[`<svg xmlns="http://www.w3.org/2000/svg" width="${svgW}" height="${svgH}" viewBox="0 0 ${svgW} ${svgH}"><rect width="100%" height="100%" fill="#141b24"/><text x="20" y="33" font-family="sans-serif" font-size="24" fill="#f3f5f7" font-weight="bold">LIVING WORLD / ${cat.toUpperCase()}</text><text x="20" y="54" font-family="sans-serif" font-size="12" fill="#aab8c7">${models.length} source meshes · orthographic geometry previews · not in-game screenshots</text>`];
 for(const [i,m] of models.entries()){
  if(ids.has(m.id))throw Error("duplicate "+m.id);ids.add(m.id);
  const offset=[(i%row)*cellW,Math.floor(i/row)*cellD,0], partNames={},start=vertex;let mtris=0;
  output.push(`o ${m.id}`);
  for(const p of m.parts){
    const count=(partNames[p.name]??0)+1;partNames[p.name]=count;
    output.push(`g ${m.id}__${p.name}_${count}`,`usemtl ${p.mat}`);
    for(const v of p.verts){if(!v.every(Number.isFinite))throw Error("bad vertex");output.push("v "+v.map((q,k)=>fmt(q+offset[k])).join(" "))}
    for(const f of p.faces){if(f.length<3||new Set(f).size!==f.length||f.some(x=>x<0||x>=p.verts.length))throw Error("bad face");for(let j=1;j<f.length-1;j++){const [a,b,c]=[f[0],f[j],f[j+1]].map(k=>p.verts[k]);const u=b.map((x,k)=>x-a[k]),v=c.map((x,k)=>x-a[k]);const n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];if(Math.hypot(...n)<1e-10)throw Error("degenerate "+m.id);output.push(`f ${vertex+f[0]} ${vertex+f[j]} ${vertex+f[j+1]}`);mtris++}}vertex+=p.verts.length;
  }
  tris+=mtris;const {parts,...meta}=m;
  manifestModels.push({...meta,partNames:Object.keys(partNames),partCount:m.parts.length,vertexCount:vertex-start,triangles:mtris,galleryOffset:offset,collision:"bounds only; per-part native collision pending",runtimeModelId:null});
  const X=(i%cols)*cw,Y=68+Math.floor(i/cols)*ch;
  svg.push(`<rect x="${X+6}" y="${Y+4}" width="${cw-12}" height="${ch-8}" rx="7" fill="#202c39" stroke="#394a5d"/>`);
  const proj=v=>[(v[0]+v[1])*.70710678,v[2]*.86-(v[0]-v[1])*.35355339];
  const projected=m.parts.flatMap(p=>p.verts.map(proj)),min=[0,1].map(k=>Math.min(...projected.map(v=>v[k]))),max=[0,1].map(k=>Math.max(...projected.map(v=>v[k])));const s=Math.min(155/Math.max(.001,max[0]-min[0]),117/Math.max(.001,max[1]-min[1]));
  const screen=v=>{const p=proj(v);return [(X+100+(p[0]-(max[0]+min[0])/2)*s).toFixed(1),(Y+67-(p[1]-(max[1]+min[1])/2)*s).toFixed(1)]};
  const faces=[];
  for(const p of m.parts)for(const f of p.faces){const vv=f.map(j=>p.verts[j]),[a,b,c]=vv,u=b.map((x,k)=>x-a[k]),v=c.map((x,k)=>x-a[k]);const n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];const nl=Math.hypot(...n);if(nl<1e-10)continue;const facing=(n[0]-n[1]+.82*n[2])/nl;if(facing<=0&&p.mat!=="glass")continue;const depth=vv.reduce((a,v)=>a+v[0]-v[1]+.82*v[2],0)/vv.length;const light=.58+.42*Math.max(0,(n[0]*.37-n[1]*.50+n[2]*.78)/nl);const color="#"+palette[p.mat].map(x=>Math.max(0,Math.min(255,Math.round(x*255*light))).toString(16).padStart(2,"0")).join("");faces.push({depth,color,opacity:p.mat==="glass"?'.58':"1",points:vv.map(screen).map(x=>x.join(",")).join(" ")})}
  faces.sort((a,b)=>a.depth-b.depth);for(const f of faces)svg.push(`<polygon points="${f.points}" fill="${f.color}" fill-opacity="${f.opacity}" stroke="${f.color}" stroke-width=".28"/>`);
  const words=m.id.replace(/^hh\d+_/,"").split("_");let l1="",l2="";for(const w of words){if((l1+" "+w).trim().length<=25&&!l2)l1=(l1+" "+w).trim();else l2=(l2+" "+w).trim()}
  svg.push(`<text x="${X+100}" y="${Y+139}" text-anchor="middle" fill="#edf1f6" font-family="sans-serif" font-size="11">${esc(l1)}</text><text x="${X+100}" y="${Y+153}" text-anchor="middle" fill="#afbecd" font-family="sans-serif" font-size="10">${esc(l2)}</text><text x="${X+100}" y="${Y+165}" text-anchor="middle" fill="#8ba0b4" font-family="sans-serif" font-size="9">${mtris} tris</text>`);
 }
 svg.push("</svg>");files[cat+".obj"]=output.join("\n")+"\n";files[cat+".svg"]=svg.join("\n");manifest.categories[cat]={count:models.length,triangles:tris,meshFile:cat+".obj",previewFile:cat+".svg",models:manifestModels};totalTris+=tris;
}
manifest.totalModels=ids.size;manifest.totalTriangles=totalTris;files["manifest.json"]=JSON.stringify(manifest,null,2)+"\n";return {files,manifest};
}
module.exports = exportLibrary;
if (require.main === module) {
 const fs = require('node:fs');
 const path = require('node:path');
 const output = process.argv[2];
 if (!output) throw new Error('Usage: node export_world_assets.cjs NEW_DIRECTORY');
 fs.mkdirSync(output, {recursive:false});
 const {files,manifest} = exportLibrary(require('./world_asset_recipes.cjs'));
 for (const [name,body] of Object.entries(files)) fs.writeFileSync(path.join(output,name),body,{flag:'wx'});
 console.log(manifest.totalModels+' models / '+manifest.totalTriangles+' triangles');
}
