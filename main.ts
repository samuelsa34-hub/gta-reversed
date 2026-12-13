import {World} from './engine/ts/world/World'
import {Character} from './engine/ts/characters/Character'
import {Car} from './engine/ts/vehicles/Car'
import {Helicopter} from './engine/ts/vehicles/Helicopter'
import {Airplane} from './engine/ts/vehicles/Airplane'
import {BoxCollider} from './engine/ts/physics/colliders/BoxCollider'
import * as T from 'three'
import {GLTFLoader} from 'three/examples/jsm/loaders/GLTFLoader'
import D from './data.json'
const w=new World(); w.camera.fov=65; w.camera.updateProjectionMatrix();
import {FollowTarget} from './engine/ts/characters/character_ai/FollowTarget'
const $=id=>document.getElementById(id),scene=w.graphicsWorld,V=T.Vector3,cam=w.cameraOperator
const panel=$('panel'),spots=[],doors=[],fleet=[],crowd=[],items=Object.keys(D.models),unit=new T.BoxBufferGeometry()
let player,near,toast,preview,pet,mission,stage=0
let s={cash:1250,energy:83,fun:50,fitness:0,hour:15,done:[],fleet:[],guests:false,job:0,props:[],open:[],title:'',business:false}
try{Object.assign(s,JSON.parse(localStorage.capAzur01||'{}'))}catch{}
function say(v){$('msg').textContent=v;clearTimeout(toast);toast=setTimeout(()=>$('msg').textContent='',2900)}
function save(){try{localStorage.capAzur01=JSON.stringify(s)}catch{say('Sauvegarde locale indisponible')}}
const palette={grass:0x639f68,stone:0xb4a292,white:0xe9dfc7,glass:0x328193,dark:0x253642,metal:0x647783,water:0x25c1db,wood:0xb2643c,floor:0xceae8d,fabric:0x347483}
function solid(x,y,z,a,b,c){
 const body=new BoxCollider({position:new V(x,y,z),size:new V(a/2,b/2,c/2)}).body
 w.physicsWorld.addBody(body);return body
}
const batches=new Map()
function box(x,y,z,a,b,c,color,collision=false){
 if(!batches.has(color))batches.set(color,[])
 batches.get(color).push(new T.Matrix4().makeScale(a,b,c).setPosition(x,y,z))
 if(collision)solid(x,y,z,a,b,c)
}
function mat(color){let m=new T.MeshLambertMaterial({color});return m}
function flush(){
 for(let [color,arr] of batches){
 let mesh=new T.InstancedMesh(unit.clone(),mat(color),arr.length)
 arr.forEach((v,i)=>mesh.setMatrixAt(i,v));mesh.frustumCulled=false;mesh.castShadow=mesh.receiveShadow=true;scene.add(mesh)
 }batches.clear()
}
w.isOutOfBounds=p=>p.y < -6||Math.abs(p.x)>480||Math.abs(p.z)>480
scene.fog=new T.FogExp2(0xbde2ea,.0045)
box(0,-.55,0,970,1,970,0x68a773,true)
for(const [n,m,l,r,d,u,lo,hi] of D.boxes){
 let x=(l+r)/2,y=(hi+lo)/2,z=-(u+d)/2
 box(x,y,z,r-l,hi-lo,u-d,palette[m]||0xcab896,!/land_|line_|crown|water|tree_|sun_lounger|bay_|trim/.test(n))
}
function road(x,z,a,c){box(x,.002,z,a,.08,c,0x47535d,true)
 for(let i=-Math.max(a,c)/2+4;i<Math.max(a,c)/2;i+=8)box(x+(a>c?i:0),.049,z+(a<c?i:0),a>c?4:.16,.01,a<c?4:.16,0xffdc89)}
road(0,44,350,16);road(-102,-16,16,215);road(102,-16,16,215);road(0,-108,210,16)
box(47,.012,33,12,.06,14,0xb7bdbe,true)
box(163,0,0,30,.08,810,0x404c57,true)
for(let z=-398;z<401;z+=14)box(163,.05,z,.5,.01,7,0xffffff)
for(let i=0;i<42;i++){
 const x=(i%14-7)*21,z=-140-29*Math.floor(i/14),h=10+(i*37%47)
 box(x,h/2,z,16,h,18,[0x658692,0x3e6578,0xecd0a4][i%3],true)
 for(let j=3;j<h;j+=4)box(x,j,z,16.3,1.7,18.3,0x294a60)
}
function model(id,x,y,z,scale=1){
 const [,pts,faces]=D.models[id],g=new T.BufferGeometry(),v=[],colors=[]
 for(let i=0;i<faces.length;i+=4){
 const c=new T.Color(faces[i])
 for(let j=1;j<=3;j++){let q=faces[i+j]*3;v.push(pts[q],pts[q+1],pts[q+2]);colors.push(c.r,c.g,c.b)}
 }
 g.setAttribute('position',new T.Float32BufferAttribute(v,3));g.setAttribute('color',new T.Float32BufferAttribute(colors,3));g.computeVertexNormals()
 let a=new T.Mesh(g,new T.MeshLambertMaterial({vertexColors:T.VertexColors,side:T.DoubleSide}))
 a.position.set(x,y,z);a.scale.setScalar(scale);a.castShadow=true;scene.add(a);return a
}
function spot(x,y,z,name,fn,range=2.55,marker=true){
 spots.push({p:new V(x,y+.65,z),name,fn,range})
 if(marker){let ring=new T.Mesh(new T.TorusBufferGeometry(.48,.044,6,24),new T.MeshBasicMaterial({color:0x59ffcd}))
 ring.rotation.x=Math.PI/2;ring.position.set(x,y+.105,z);scene.add(ring)}
}
for(const [i,d] of D.estate.doors.entries()){
 let [x,z,y]=d.point;z=-z
 let wide=Math.abs(z)==18,a=wide?d.width:.15,b=wide?.15:d.width,h=d.height
 let mesh=new T.Mesh(unit,mat(0x995733));mesh.scale.set(a,h,b);mesh.position.set(x,y+h/2,z);scene.add(mesh)
 const body=solid(x,y+h/2,z,a,h,b)
 function set(open){body.collisionFilterMask=open?0:-1;mesh.visible=!open;s.open[i]=open}
 set(s.open[i]??(d.zone==='garage'))
 doors.push(mesh)
 spot(x,y,z,()=>mesh.visible?'Ouvrir la porte':'Fermer la porte',()=>{set(mesh.visible);save()},wide?3.7:1.75,false)
}
const actions={Cinema:'Projection',Fitness:'Entraînement',Lounge:'Pause au salon',Sauna:'Sauna',Spa:'Spa',VideoGames:'Jeux vidéo',Kitchen:'Cuisiner',DiningRoom:'Dîner',Music:'Soirée musicale',Television:'Télévision',Sofa:'Sieste',Bedroom:'Repos',GuestSuite:'Accueillir les invités',PrivateSuite:'Dormir',ExecutiveMeeting:'Réunion',Computer:'Gérer le domaine',LieutenantOffice:'Bureau',Pool:'Baignade',PoolLoungers:'Bain de soleil',BallGames:'Match',Barbecue:'Barbecue',PetPlay:'Appeler le chien',Terrace:'Terrasse',GarageShowroom:'Atelier'}
function activity(q){
 let t=q.type
 if(t==='GarageShowroom')return workshop()
 if(t==='Computer'||t==='ExecutiveMeeting'||t==='LieutenantOffice')return business()
 if(t==='GuestSuite'||t==='Music')return party()
 if(t==='PetPlay'){pet.position.copy(player.position);pet.position.y=0;pet.position.x+=1}
 const sport=['Fitness','BallGames','Pool'].includes(t),rest=['Bedroom','PrivateSuite','Sofa'].includes(t)
 if(sport&&s.energy<15)return say('Repose-toi avant de reprendre')
 if(sport)s.fitness++
 s.energy=Math.min(100,s.energy+(sport?-15:rest?60:12))
 s.fun=Math.min(100,s.fun+(sport?6:9));tick(rest?6:1)
 if(!s.done.includes(q.id)){s.done.push(q.id);s.cash+=35;say(actions[t]+'  ·  découverte +35 €')}
 else say(actions[t]+'  ·  énergie '+s.energy+' %')
 save()
}
function tick(n){
 s.hour+=n
 if(s.hour>=24){s.hour-=24;s.cash+= (s.business?380:0)-(s.guests?100:25)}
 light()
}
function light(){w.sky.theta=38;w.sky.phi=Math.max(2,62*Math.sin(Math.PI*(s.hour-6)/14));scene.fog.color.set(s.hour>=20||s.hour<6?0x49536a:0xbde2ea)}
for(let q of D.estate.stations){let [x,z,y]=q.local;spot(x,y,-z,()=>actions[q.type],()=>activity(q),3)}
for(let i=0;i<4;i++)spot(4,i*4,-5,()=>'Ascenseur',()=>menu('Ascenseur',['Hall','Suites','Bureaux','Toit'].map((l,j)=>[l,()=>go(4,-5,4*j)])))
pet=model('hh065_dog',36,0,-44);model('hh066_cat',3,0,12)
for(let x of [-9,9,-18,18]){
 model('hh060_plant',x,.04,19,2)
 box(x,1.9,18.4,.22,3.8,.22,0x754430)
}
for(let y of [3.8,7.8,11.8])box(0,y,18.7,61,.32,1.8,0x243b45)
for(let i=0;i<2;i++)for(let j of [-1,1]){
 let x=j*(13+i*11)
 box(x,.34,25,5,.65,4,0xb9ac94,true)
 box(x,.73,25,4.7,.18,3.8,0x5c963f)
 for(let k=-1;k<=1;k++)model('hh060_plant',x+k*1.4,.76,25,2.4)
}
const sites=[['Hôtel',-68,24,'hotel_reception'],['Clinique',-68,-8,'hospital_stretcher'],['Bistrot',-68,-43,'restaurant_bar'],['Aérogare',130,-39,'airport_checkin_desk'],['Commissariat',77,-43,'station_reception']]
for(let [name,x,z,id] of sites){
 box(x,2.4,z-6,18,4.8,.4,0xeccba1,true)
 for(let i of [-9,9])box(x+i,2.4,z,.3,4.8,12,0xfff4e3,true)
 box(x,4.9,z,20,.4,14,0x254557,true);box(x,0,z,18,.1,12,0xd1c4af,true)
 model(id,x,.07,z)
 spot(x,.09,z+2,()=>name,()=>{if(s.job%sites.length===sites.findIndex(a=>a[0]==name)&&stage){stage=0;s.job++;s.cash+=300;tick(2);save();return say('Livraison terminée  ·  +300 €')}
 if(s.cash<20)return say('Solde insuffisant')
 s.cash-=20;s.energy=100;tick(name==='Hôtel'?8:1);save();say(name+'  ·  pause −20 €')})
}
model(items.find(k=>k.startsWith('site_01')),78,0,-76)
model('airport_waiting_seats',135,.06,-40)
model('hotel_lobby_sofa',-73,.06,22)
model('station_desk',82,.06,-46)
for(let i=0;i<16;i++){
 let x=i%2?70:-42,z=32-8*Math.floor(i/2)
 box(x,2.4,z,.42,5,.42,0x80563c,true)
 let crown=new T.Mesh(new T.DodecahedronBufferGeometry(2.6),mat(0x2d8363));crown.position.set(x,5,z);scene.add(crown)
}
// Courtyard, marina and transport exhibition
box(0,.026,31,16,.036,10,0x444a50)
for(const side of [-1,1]){
 box(5.6*side,.06,27,.16,.03,18,0xffdb94)
 for(let y of [0,4,8]){
 for(let x of [12,22])for(let u of [-2.3,0,2.3])box(x*side+u,y+1.85,18.13,.14,2.22,.19,0x162c35)
 for(let j=0;j<13;j++)box(side*(2.25+j*.23),y+1.94,18.28,.135,3.8,.45,0x9d542d)
 }
 box(2.07*side,1.48,18.23,.14,3,.18,0xffca73)
 for(let z of [21,28,34]){
 let x=side*6.8
 box(x,.33,z,2.25,.68,2.25,0x304b51,true)
 box(x,.68,z,2.06,.08,2.06,0x714734)
 let trunk=new T.Mesh(new T.CylinderBufferGeometry(.13,.25,5,8),mat(0x865439));trunk.position.set(x,3,z);scene.add(trunk)
 for(let j=0;j<12;j++){
 let leaf=new T.Mesh(new T.SphereBufferGeometry(1,8,4),mat([0x187052,0x299154,0x4aa359][j%3]))
 leaf.scale.set(1.7,.12,.43);let t=j*2.4
 leaf.position.set(x+Math.cos(t)*1.24,5.25+.3*Math.cos(j),z-Math.sin(t)*1.24)
 leaf.rotation.order='YXZ';leaf.rotation.y=t;leaf.rotation.z=j%2?.28:-.24;scene.add(leaf)
 }
 }
}
box(0,3.42,19.5,10,.4,3.3,0x173844)
for(let i=-6;i<=6;i++)box(0,.057,28+i*1.1,3.7,.025,1,0x998473)
for(let i=0;i<7;i++)model('extra_'+['ambulance','hatchback-sports','sedan','suv','tractor','truck','van'][i],74,.05,30-i*5,1.5)
for(let i=0;i<3;i++)model('extra_'+['sport_motorcycle','quad_atv','jet_ski'][i],38,.08,i*4-5)
box(-195,.01,0,120,.1,245,0x1589b2)
for(let i=0;i<6;i++)model('extra_'+['boat-speed-a','boat-speed-b','boat-sail-a','ocean_crown','pacific_horizon','liberty'][i],-153-i*10,0,88-i*39)
for(let i=0;i<9;i++)model('extra_room_'+['briefing','canteen','clinic','hangar','lounge','quarters','recreation','simulator','workshop'][i],-115,0,-94+19*i)
box(215,0,0,77,.05,240,0x596572,true)
async function exhibition(){
 for(const [i,[name,bytes]] of Object.entries(D.exhibit).entries()){
 const a=await new Promise((ok,fail)=>new GLTFLoader().parse(Uint8Array.from(atob(bytes),v=>v.charCodeAt(0)).buffer,'',ok,fail))
 const obj=a.scene,bounds=new T.Box3().setFromObject(obj),size=bounds.getSize(new V()),center=bounds.getCenter(new V()),horse=name==='Horse',scale=(horse?2:13)/Math.max(size.x,size.y,size.z)
 obj.scale.setScalar(scale);obj.position.set((horse?36:206+23*(i%2))-center.x*scale,.05-bounds.min.y*scale,(horse?-38:96-32*Math.floor(i/2))-center.z*scale);scene.add(obj)
 }
}
exhibition().catch(console.error)

flush()
function load(k){return new Promise((ok,fail)=>new GLTFLoader().parse(Uint8Array.from(atob(D.glb[k]),v=>v.charCodeAt(0)).buffer,'',ok,fail))}
async function npc(x,z){
 let a=new Character(await load('boxman'));a.setPosition(x,1,z);a.materials[0].color.set(player?[0xf8a647,0x26a68a,0x884a99,0x398dc6][crowd.length%4]:0xe75829);w.add(a);return a
}
let guests=[]
async function populate(){
 const a=await npc(0,32)
 player=a;a.setOrientation(new V(0,0,-1),true);a.takeControl();cam.phi=9
 for(let [i,[k,x,z,ctor]] of [['car',-3,29,Car],['car',47,10,Car],['car',53,-5,Car],['heli',127,20,Helicopter],['airplane',163,-60,Airplane]].entries()){
 let v=new ctor(await load(k));v.spawnPoint=new T.Object3D();v.spawnPoint.position.set(x,0,z);v.setPosition(x,1,z);v.collision.interpolatedPosition.copy(v.collision.position);w.add(v)
 v.materials.forEach(m=>{if(m.name==="Car")m.color.set([0x087289,0xc53720,0xff9d19][i]);if(m.name==="Wheel")m.color.set(0x263344)})
 let meta=s.fleet[i]??={fuel:100,tyres:100,box:false,name:['Azur GT','Saphir','Corail','Hélicoptère','Avion'][i]}
 fleet.push({v,meta,x,z})
 }
 for(let [x,z] of [[-5,21],[41,14],[14,-21],...sites.map(a=>[a[1]+3,a[2]+2])]){
 let c=await npc(x,z),target=new T.Object3D();target.position.set(x,0.6,z+3);c.setBehaviour(new FollowTarget(target,.9));crowd.push({c,target,x,z})
 }
 if(s.guests)fillParty()
 for(let p of s.props)placed.push(model(...p))
 light();say('Bienvenue à Cap Azur  ·  M pour explorer')
 Object.assign(window,{world:w,player,fleet,spots,doors})
}
populate().catch(e=>{console.error(e);say('Chargement interrompu · '+e.message)})
const placed=[]
function close(){panel.hidden=true;panel.replaceChildren();if(player)player.resetControls()}
function button(label,fn,root=panel){let b=document.createElement('button');b.textContent=label;b.onclick=()=>{close();fn()};root.append(b)}
function menu(title,buttons,info=''){
 document.exitPointerLock?.();player.resetControls()
 panel.hidden=false;panel.innerHTML='<button id="exit">Fermer ×</button><small>Cap Azur　/　Living World</small><h2></h2><p></p>'
 $('exit').onclick=close;panel.querySelector('h2').textContent=title;panel.querySelector('p').textContent=info
 for(let [label,fn] of buttons)button(label,fn)
}
function go(x,z,y=0){
 if(player.controlledObject||!player.physicsEnabled)return say('Descends du véhicule pour voyager')
 player.resetVelocity();player.characterCapsule.body.velocity.setZero();player.setPosition(x,y+1,z);player.takeControl();cam.theta=0;cam.phi=9
}
const destinations=[['Villa',0,32],['Marina',-134,32],['Exposition aérienne',197,99],['Parc auto',74,34],['Hall',1,12],['Suites',4,-5,4],['Bureaux',4,-5,8],['Toit',4,-5,12],['Piscine',-3,-31],['Garage',45,10],['Hélicoptère',125,20],['Avion',161,-60],...sites.map(([l,x,z])=>[l,x,z+3])]
function map(){
 menu('Le domaine',[
 ['Voyage rapide',()=>menu('Destinations',destinations.map(([l,...p])=>[l,()=>go(...p)]))],
 ['Activités',()=>menu('Activités',D.estate.stations.map(q=>[(s.done.includes(q.id)?'✓ ':'')+actions[q.type]+' · '+q.id,()=>go(q.local[0],-q.local[1]+.65,q.local[2])]),'Rejoins une activité et appuie sur E.')],
 ['Contrat',contract],['Garage',workshop],['Invités',party],['Gestion',business],['Mobilier 3D',()=>catalog(false)],['Véhicules',()=>catalog(true)],['Aide',help]
 ],'Énergie '+s.energy+' %   ·   Forme '+s.fitness+'   ·   Loisirs '+s.fun+' %   ·   '+s.done.length+' découvertes   ·   '+s.job+' livraisons')
}
function help(){menu('Commandes',[['Le domaine',map]],'Clique dans la scène puis bouge la souris pour regarder autour de toi. Échap libère la souris. ZQSD ou WASD pour marcher, Maj pour courir et Espace pour sauter. E active les cercles verts et les portes. F pour monter ou descendre, V pour la vue embarquée. En vol, Maj accélère ou fait monter, Espace ralentit ou fait descendre. M ouvre le menu, R ramène à la villa à pied. Sauvegarde locale de la progression. Les activités modifient les statistiques sans animation dédiée.')}
function business(){menu('Gestion du domaine',[[s.business?'Revendre le commerce · 500 €':'Acheter le commerce · 900 €',()=>{
 if(!s.business&&s.cash<900)return say('Solde insuffisant')
 s.cash+=s.business?500:-900;s.business=!s.business;save();say('Contrat enregistré')
 }],['Passer 6 heures',()=>{tick(6);save()}]],'Par jour, entretien de 25 € ou 100 € avec invités. Le commerce rapporte 380 € par jour.')}
function contract(){menu('Livraison à '+sites[s.job%sites.length][0],[[stage?'Annuler':'Accepter',()=>{stage=1-stage;say(stage?'Suis la distance puis appuie sur E à pied':'Contrat annulé')}]],'Rejoins le cercle de la réception pour gagner 300 € à la livraison.')}
async function fillParty(){
 if(guests.length)return
 for(let i=0;i<12&&s.guests;i++){
 let a=await npc(5+i%6*2,-25-4*Math.floor(i/6));if(!s.guests){w.remove(a);return}
 let t=new T.Object3D();t.position.set(a.characterCapsule.body.position.x,.6,-22-i%3)
 a.setBehaviour(new FollowTarget(t,1.3));guests.push(a)
 }
}
function party(){s.guests=!s.guests;if(s.guests){fillParty();say('12 invités attendus près du barbecue')}else{guests.splice(0).forEach(a=>w.remove(a));say('Fin de la réception')}save()}
function workshop(){
 menu('Parc automobile',fleet.map(({v,meta:m,x,z},i)=>[m.name+'  ·  '+Math.ceil(m.fuel)+' %',()=>menu(m.name,[
 ['Rejoindre',()=>go(v.position.x-2,v.position.z,v.position.y)],
 ['Rapatrier',()=>{if(v.controllingCharacter||player.controlledObject)return say('Véhicule occupé');v.collision.velocity.setZero();v.collision.angularVelocity.setZero();v.collision.quaternion.set(0,0,0,1);v.setPosition(x,1,z);v.collision.interpolatedPosition.copy(v.collision.position);v.collision.wakeUp()}],
 [m.box?'Retirer la valise':'Ranger une valise',()=>{m.box=!m.box;save();say(m.box?'Valise dans le coffre':'Coffre vide')}],
 ['Plein et entretien · 45 €',()=>{if(s.cash<45)return say('Solde insuffisant');s.cash-=45;m.fuel=m.tyres=100;save();say('Entretien terminé')}]
 ],'Carburant '+Math.ceil(m.fuel)+' % · Pneus '+Math.ceil(m.tyres)+' % · Coffre '+(m.box?'occupé':'vide'))]))
}
function catalog(cars){
 menu(cars?'1 780 références':'377 objets 3D',cars?[]:[['Retirer le dernier',()=>{if(placed.length){scene.remove(placed.pop());s.props.pop();save()}}]],cars?'Fiches de collection. Choisis un nom pour la première voiture. Le modèle 3D reste identique.':'Place un décor devant toi. Les objets ajoutés sont sans collision.')
 let input=document.createElement('input'),list=document.createElement('div')
 input.placeholder='Rechercher…';list.id='list';panel.append(input,list)
 const data=cars?D.cars.map(([l,k])=>l+' · '+k):items
 function render(){list.replaceChildren();data.forEach((v,i)=>{
 if(v.toLowerCase().includes(input.value.toLowerCase()))button(v,()=>{
 if(cars){s.fleet[0].name=D.cars[i][0];say('Nom enregistré')}
 else{let p=player.position.clone().addScaledVector(w.camera.getWorldDirection(new V()).setY(0).normalize(),2.5)
 let entry=[v,p.x,Math.max(0,player.position.y-.57),p.z,v.startsWith('site_')?.08:1]
 placed.push(model(...entry));s.props.push(entry)}save()
 },list)})}
 input.oninput=render;render();input.focus()
 if(cars){let a=document.createElement('a');a.href=D.source.url;a.target='_blank';a.textContent='VehiclesDB · CC BY 4.0 · sélection adaptée';panel.append(a)}
}
document.addEventListener('keydown',e=>{
 if(!player)return
 if(!panel.hidden){e.stopImmediatePropagation();if(e.code==='Escape'||(e.code==='KeyM'&&e.target.tagName!=='INPUT'))close();return}
 if(e.repeat)return
 if(e.code==='KeyM')map()
 if(e.code==='KeyH')help()
 if(e.code==='KeyR'&&!e.shiftKey)go(1,28)
 if(e.code==='KeyE'&&!player.controlledObject&&near)near.fn()
},true)
let counter=0
w.registerUpdatable({updateOrder:9,update(dt){
 if(!player)return
 let car=player.controlledObject,p=car?car.position:player.position,dist=Infinity
 near=null
 for(let a of spots){let d=p.distanceTo(a.p);if(d<a.range&&d<dist){near=a;dist=d}}
 for(let {c,target,x,z} of crowd)if(c.position.distanceTo(target.position)<1.1)target.position.z=target.position.z>z?z-1.6:z+3
 for(let {v,meta:m} of fleet){
 let k=v.collision.velocity.norm()*dt
 if(v instanceof Car){m.fuel=Math.max(0,m.fuel-k*.007);m.tyres=Math.max(0,m.tyres-k*.002);v.power=m.fuel>0?.6+.004*m.tyres:0}
 }
 if(!car)cam.targetRadius=Math.abs(p.x)<31&&Math.abs(p.z)<19?1.55:3.45
 let current=fleet.find(q=>q.v===car),job=sites[s.job%sites.length]
 $('area').textContent=stage?job[0]+' · '+Math.round(Math.hypot(p.x-job[1],p.z-job[2]-2))+' m':current?current.meta.name:p.x>112?'Aérodrome':p.x>31&&p.x<63&&Math.abs(p.z)<19?'Garage':p.z< -19?'Jardins':p.z<19&&Math.abs(p.x)<31?['Hall','Suites','Bureaux','Toit'][Math.min(3,Math.max(0,Math.floor(p.y/4)))]:'Villa Azur'
 $('status').textContent=String(s.hour).padStart(2,'0')+' h　 /　'+s.cash+' €　 /　'+(current?Math.round(car.collision.velocity.norm()*3.6)+' km/h':'Énergie '+s.energy+' %')
 $('prompt').textContent=car?'F　Descendre　 ·　 V　Caméra':near?'E　'+near.name():fleet.some(q=>q.v.position.distanceTo(p)<4)?'F　Monter':''
 $('hint').textContent=car?car instanceof Car?'ZQSD　Conduire　 ·　Espace　Freiner':'Maj　Poussée　 ·　Espace　Réduire　 ·　ZQSD　Inclinaison':'ZQSD　Marcher　 ·　Maj　Courir　 ·　F　Monter　 ·　E　Action'
 if((counter+=dt)>5){save();counter=0}
}})
window.addEventListener('pagehide',save)
// Soft ground contacts for low shadow resolution
const disc=new T.CircleBufferGeometry(1,32);disc.rotateX(-Math.PI/2)
const shadows=new Map()
w.registerUpdatable({updateOrder:10,update(){
 for(const a of [...w.characters,...w.vehicles]){
 let obj=shadows.get(a)
 if(!obj){
 obj=new T.Mesh(disc,new T.MeshBasicMaterial({color:0x101c25,transparent:true,opacity:.26,depthWrite:false}))
 if(a instanceof Character)obj.scale.set(.32,1,.29);else obj.scale.set(.74,1,1.24)
 shadows.set(a,obj);scene.add(obj)
 }
 const {x,y,z}=a.position
 obj.visible=y<1.3&&!a.controlledObject
 obj.position.set(x,Math.abs(x)<8&&z>18&&z<36?.091:.065,z)
 obj.rotation.y=new T.Euler().setFromQuaternion(a.quaternion,'YXZ').y
 }
 for(let [a,m] of shadows)if(!w.characters.includes(a)&&!w.vehicles.includes(a)){scene.remove(m);shadows.delete(a)}
}})
