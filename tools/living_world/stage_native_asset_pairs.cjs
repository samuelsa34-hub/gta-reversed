// Generate matching experimental DFF/COL files in a NEW staging directory.
// Never edits a game installation or assigns runtime model IDs.
const fs=require('node:fs');
const path=require('node:path');
const crypto=require('node:crypto');
const base=require('./world_asset_recipes.cjs');
const extra=require('./world_extra_recipes.cjs');
const collision=require('./native_collision_staging.cjs');
const geometry=require('./native_dff_staging.cjs');
const checkCol=require('./validate_native_collision.cjs');
const checkDff=require('./validate_native_dff.cjs');
const out=process.argv[2];
if(!out||process.argv.length!==3)throw Error('Usage: node stage_native_asset_pairs.cjs NEW_DIRECTORY');
const col=collision(base,extra), dff=geometry(base,extra,col.manifest);
checkCol(col);checkDff(dff);
const geometryIndex=new Map(dff.manifest.models.map(m=>[m.name,m]));
const records=col.manifest.models.map(m=>{
 const g=geometryIndex.get(m.name);
 if(!g||g.source!==m.source)throw Error('DFF/COL identity mismatch');
 return {name:m.name,source:m.source,category:m.category,modelId:null,verifiedInGame:false,
   files:[m.name+'.dff',m.name+'.col'].map(name=>{
     const bytes=Buffer.from((name.endsWith('.dff')?dff:col).files[name],'base64');
     return {name,bytes:bytes.length,sha256:crypto.createHash('sha256').update(bytes).digest('hex')};
   })};
});
fs.mkdirSync(out,{recursive:false});
try{
 for(const pack of [dff,col])for(const [name,data] of Object.entries(pack.files)){
  if(!/^lw[0-9]{4}\.(dff|col)$/.test(name))throw Error('Invalid output name');
  fs.writeFileSync(path.join(out,name),Buffer.from(data,'base64'),{flag:'wx'});
 }
 fs.writeFileSync(path.join(out,'manifest.json'),JSON.stringify({
  schema:1,status:'experimental static models; engine acceptance pending',records,deferred:col.manifest.deferred,
  txd:null,placement:null
 },null,2)+'\n',{flag:'wx'});
}catch(err){
 // Only removes the newly created staging folder. No existing path overwritten.
 fs.rmSync(out,{recursive:true,force:true});throw err;
}
console.log(records.length+' DFF/COL pairs staged. No game files changed.');
