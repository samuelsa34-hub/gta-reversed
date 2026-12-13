from pathlib import Path as P
import subprocess as sp,json,base64,os,shutil,re
def run(*a):sp.run(a,check=True)
lw=P(os.getenv('LW_SRC','lw'))
sk=P(os.getenv('SK_SRC','sk'))
def checkout(p,repo,rev):
 if not p.exists():
  run('git','init','-q',p)
  run('git','-C',p,'remote','add','origin','https://github.com/'+repo+'.git')
 if sp.call(['git','-C',p,'cat-file','-e',rev],stderr=sp.DEVNULL):
  run('git','-C',p,'fetch','--depth=1','origin',rev)
def extract(rev,path):
 checkout(lw,'samuelsa34-hub/gta-reversed',rev)
 sp.run(['tar','xf','-'],input=sp.check_output(['git','-C',lw,'archive',rev,path]),check=True)
if not P('assets/transport').exists():
 for d in ['assets/transport','assets/facilities']:extract('adfea8ca5db5a4a5aac619f0e17aa692cd273faa',d)
if not P('cars.json').exists():
 extract('624cac49059e989314fdf86eb44f212f28e60a27','assets/living-world/mansion/generated')
 extract('70c041a766ee6d42e6c5b72a77645d31b97c2221','assets/living_world')
 extract('adfea8ca5db5a4a5aac619f0e17aa692cd273faa','tools/modern_vehicles/expanded_catalogue.json')
 shutil.copy('tools/modern_vehicles/expanded_catalogue.json','cars.json')
rev='62f4b7986fd1ce1e4f91daba89ef032c20a6ce55'
checkout(sk,'swift502/Sketchbook',rev)
if not (sk/'src').exists():run('git','-C',sk,'checkout',rev)
shutil.copytree(sk/'src','engine',dirs_exist_ok=True)
def patch(path,fn):
 p=P('engine/ts/'+path+'.ts');p.write_text(fn(p.read_text()))
def world(s):
 s=s[:s.index('if (worldScenePath !==')] +s[s.index('this.render(this);'):]
 return re.sub('.*fonts.googleapis.*','',s).replace('import * as $','import $').replace('window.devicePixelRatio','Math.min(1.25,window.devicePixelRatio)').replace('FXAA: true','FXAA: false')
patch('world/World',world)
patch('core/FunctionLibrary',lambda s:s.replace('this.',''))
patch('world/Sky',lambda s:s.replace('2048','1024').replace('cascades: 3','cascades: 1').replace('lightIntensity: 2.5','lightIntensity: 1.65').replace('far: 250','far: 95'))
patch('characters/Character',lambda s:s.replace('setRadius(1.6','setRadius(3.9'))
patch('vehicles/Car',lambda s:s.replace('engineForce = 500','engineForce = 500 * (this.power ?? 1)'))
cannon=P('engine/lib/cannon/cannon.js')
cannon.write_text(cannon.read_text().replace('this.interpolatedQuaternion.vmult(localPoint,result);','this.quaternion.vmult(localPoint,result);').replace('result.vadd(this.interpolatedPosition,result);','result.vadd(this.position,result);'))
root=P('assets/living-world/mansion/generated')
estate=json.loads((root/'estate.json').read_text())
boxes=[]
for o in (root/'all.obj').read_text().split('\no ')[1:]:
 vs=[list(map(float,x.split()[1:])) for x in o.splitlines() if x.startswith('v ')]
 boxes.append([o.splitlines()[0],o.split('usemtl ')[1].split()[0],*[round(t,4) for a in zip(*vs) for t in (min(a),max(a))]])
# Re-centre each independent gallery mesh. Preserve indexed triangles and colours.
models={}
for folder in P('assets/living_world').glob('world_library*'):
 manifest=json.loads((folder/'manifest.json').read_text())
 colors={}
 for l in (folder/manifest['materialFile']).read_text().splitlines():
  if l.startswith('newmtl '): key=l.split()[1]
  if l.startswith('Kd '):colors[key]=sum(round(float(v)*255)<<s for v,s in zip(l.split()[1:],(16,8,0)))
 for cat,desc in manifest['categories'].items():
  offset=0
  for obj in (folder/desc['meshFile']).read_text().split('\no ')[1:]:
   v=[];f=[]
   for line in obj.splitlines():
    a=line.split()
    if not a:continue
    if a[0]=='v':v.append(list(map(float,a[1:])))
    if a[0]=='usemtl':c=colors[a[1]]
    if a[0]=='f':f.extend([c,*[int(i.split('/')[0])-offset-1 for i in a[1:]]])
   offset+=len(v)
   x,y,z=[(min(a)+max(a))/2 for a in zip(*v)];z=min(p[2] for p in v)
   pts=[round(i,4) for a,b,h in v for i in (a-x,h-z,y-b)]
   models[obj.splitlines()[0]]=[cat,pts,f]
cars=json.load(open('cars.json'))
assert len(models)==345 and len(cars['vehicles'])==1780
data=dict(estate=estate,boxes=boxes,models=models,cars=[[x['label'],x['kind']] for x in cars['vehicles']],source=cars['source'],glb={k:base64.b64encode((sk/f'build/assets/{k}.glb').read_bytes()).decode() for k in ['boxman','car','heli','airplane']})
for folder in [P('assets/facilities/visual_v2'),P('assets/transport/source')]:
 for file in sorted(folder.rglob('*.obj')):
  v=[];f=[];c=0x789bac;colors={}
  for l in file.read_text().splitlines():
   a=l.split()
   if not a:continue
   if a[0]=='mtllib':
    for row in (file.parent/a[1]).read_text().splitlines():
     if row.startswith('newmtl '):key=row.split()[1]
     if row.startswith('Kd '):colors[key]=sum(round(float(t)*255)<<sh for t,sh in zip(row.split()[1:4],(16,8,0)))
   if a[0]=='v':
    x,y,z=map(float,a[1:4]);v.append((x,y,z) if 'kenney' in file.parts else (x,z,-y))
   if a[0]=='usemtl':c=colors.get(a[1],0x769199)
   if a[0]=='g' and 'kenney' in file.parts:c=0x203142 if any(w in l.lower() for w in ['tire','wheel','window']) else 0xc85937
   if a[0]=='f':
    poly=[int(p.split('/')[0])-1 for p in a[1:]]
    for i in range(1,len(poly)-1):f.extend([c,poly[0],poly[i],poly[i+1]])
  x,y,z=[(min(a)+max(a))/2 for a in zip(*v)];y=min(p[1] for p in v)
  models['extra_'+file.stem]=['extra',[round(t,4) for a,b,h in v for t in (a-x,b-y,h-z)],f]
data['exhibit']={p.stem:base64.b64encode(p.read_bytes()).decode() for p in P('assets/transport').rglob('*.glb')}
for name,(_,v,f) in models.items():
 assert len(f)%4==0 and all(0<=q<len(v)//3 for i,q in enumerate(f) if i%4),name
print(len(models),len(data['exhibit']))
P('data.json').write_text(json.dumps(data,separators=(',',':')))
run('node_modules/.bin/esbuild','main.ts','--bundle','--main-fields=module,main','--alias:cannon=./engine/lib/cannon/cannon.js','--target=es2020','--minify','--outfile=app.js')
legal='Kenney, Quaternius, Zuujis CC0. VehiclesDB https://vehiclesdb.com CC BY 4.0 https://creativecommons.org/licenses/by/4.0/ adapted nameplate list. '+(sk/'LICENSE').read_text()
for dep in ('three','three-csm','jquery','lodash','sweetalert2'):
 for file in (P('node_modules')/dep).glob('LICENSE*'): legal+='\n'+dep+'\n'+file.read_text()
P('LivingWorld.html').write_text(P('page.html').read_text()+'<script>'+P('app.js').read_text().replace('</script','<\\/script')+'</script><!--'+legal.replace('--','—')+'-->')
