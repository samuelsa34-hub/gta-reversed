const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const base = require('./world_asset_recipes.cjs');
const extra = require('./world_extra_recipes.cjs');
const exportLibrary = require('./export_world_assets.cjs');
const root = path.resolve(__dirname, '../../assets/living_world');
const bundles = [['world_library', exportLibrary(base)], ['world_library_extra', exportLibrary(() => extra(base))]];
const refs = new Set();
let total = 0, triangles = 0, checked = 0;
for (const [dir, bundle] of bundles) {
  total += bundle.manifest.totalModels;
  triangles += bundle.manifest.totalTriangles;
  for (const [name, content] of Object.entries(bundle.files)) {
    assert.equal(fs.readFileSync(path.join(root,dir,name),'utf8').replace(/\r\n/g,'\n'), content, dir+'/'+name);
    checked++;
  }
  for (const cat of Object.values(bundle.manifest.categories)) {
    for (const model of cat.models) {
      const key = dir+'/'+cat.meshFile+':'+model.id;
      assert(!refs.has(key)); refs.add(key);
    }
  }
}
const bindings = JSON.parse(fs.readFileSync(path.join(root,'world_asset_bindings.json'),'utf8'));
function visit(node) {
  if (node === null || typeof node !== 'object') return;
  if (typeof node.file === 'string' && typeof node.mesh === 'string') {
    assert(refs.has(node.file+':'+node.mesh), 'Missing asset '+node.mesh);
  }
  for (const value of Object.values(node)) visit(value);
}
visit(bindings);
assert.equal(bindings.household.length,78);
assert.deepEqual(bindings.household.map(x=>x.id),Array.from({length:78},(_,i)=>i));
assert.deepEqual(bindings.policeSites.map(x=>x.siteId),Array.from({length:30},(_,i)=>i+1));
assert.equal(Object.keys(bindings.houseStations).length,24);
assert.equal(Object.keys(bindings.homeDevices).length,10);
assert.equal(Object.keys(bindings.policeRooms).length,12);
assert.equal(Object.keys(bindings.stationVehicleActions).length,14);
assert.equal(total,345); assert.equal(triangles,67516);
console.log('OK: '+total+' models, '+triangles+' triangles, '+checked+' exact source/preview files, all binding references valid.');
