import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
function makeArtPack() {
const palette={hull:[.19,.25,.30],deck:[.27,.31,.34],edge:[.57,.62,.65],glass:[.14,.36,.48],cream:[.81,.81,.74],blue:[.11,.25,.38],gold:[.92,.70,.19],red:[.7,.18,.12],rubber:[.065,.08,.09],wood:[.48,.29,.17],wall:[.65,.70,.71],floor:[.31,.38,.42],light:[.96,.95,.85],grass:[.27,.40,.29],concrete:[.48,.50,.49],water:[.08,.27,.39],fabric:[.16,.33,.40],steel:[.37,.43,.48],sand:[.62,.52,.36]};
const materials="# Original Living World art palette; visual materials only\n"+Object.entries(palette).map(([k,v])=>`newmtl ${k}\nKa ${v.map(x=>(x*.3).toFixed(3)).join(" ")}\nKd ${v.join(" ")}\nKs 0.12 0.12 0.12\nNs 24\n`).join("\n");
class Mesh{
 constructor(name){this.name=name;this.v=[];this.f=[];this.groups=[]}
 add(group,mat,verts,faces){if(!palette[mat])throw Error("material");const n=this.v.length;this.groups.push({name:`${group}_${this.groups.length}`,mat,first:this.f.length});this.v.push(...verts);this.f.push(...faces.map(f=>f.map(i=>n+i+1)))}
 box(group,mat,x,y,z,w,l,h){const a=w/2,b=l/2,c=h/2;this.add(group,mat,[[x-a,y-b,z-c],[x+a,y-b,z-c],[x+a,y+b,z-c],[x-a,y+b,z-c],[x-a,y-b,z+c],[x+a,y-b,z+c],[x+a,y+b,z+c],[x-a,y+b,z+c]],[[0,2,1],[0,3,2],[4,5,6],[4,6,7],[0,1,5],[0,5,4],[1,2,6],[1,6,5],[2,3,7],[2,7,6],[3,0,4],[3,4,7]])}
 prism(group,mat,p,z0,z1){const n=p.length,v=[...p.map(([x,y])=>[x,y,z0]),...p.map(([x,y])=>[x,y,z1])],f=[];for(let i=1;i<n-1;i++)f.push([0,i+1,i],[n,n+i,n+i+1]);for(let i=0;i<n;i++){let j=(i+1)%n;f.push([i,j,n+j],[i,n+j,n+i])}this.add(group,mat,v,f)}
 cyl(group,mat,x,y,z,r,h,n=12){const p=Array.from({length:n},(_,i)=>[x+r*Math.cos(i*2*Math.PI/n),y+r*Math.sin(i*2*Math.PI/n)]);this.prism(group,mat,p,z-h/2,z+h/2)}
 finish(){const v=this.v.map(p=>p.map(x=>Number(x.toFixed(5))));for(const f of this.f){if(f.length!==3||new Set(f).size!==3||f.some(i=>i<1||i>v.length))throw Error("face index");const [a,b,c]=f.map(i=>v[i-1]);const u=b.map((x,i)=>x-a[i]),w=c.map((x,i)=>x-a[i]);const cross=[u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]];if(cross.every(x=>Math.abs(x)<1e-8))throw Error("degenerate "+this.name)}
 const lines=[`# Living World original fictional game-art scene: ${this.name}`,"# Arbitrary art units. Not a real facility plan or engineering model.","mtllib facility_v2.mtl",...v.map(p=>"v "+p.join(" "))];for(let i=0;i<this.groups.length;i++){const g=this.groups[i];lines.push("g "+g.name,"usemtl "+g.mat);for(let j=g.first;j<(this.groups[i+1]?.first??this.f.length);j++)lines.push("f "+this.f[j].join(" "))}
 const bounds=[0,1,2].map(i=>[Math.min(...v.map(p=>p[i])),Math.max(...v.map(p=>p[i]))]);return {obj:lines.join("\n")+"\n",vertices:v.length,triangles:this.f.length,groups:this.groups.length,bounds}}
}
function planeProp(m,x,y,z,s=1){m.prism("fictional_display_plane","cream",[[x-.12*s,y-.75*s],[x+.12*s,y-.75*s],[x+.2*s,y+.32*s],[x,y+.92*s],[x-.2*s,y+.32*s]],z,z+.15*s);m.prism("display_wings","steel",[[x-.95*s,y-.1*s],[x-.15*s,y-.23*s],[x+.15*s,y-.23*s],[x+.95*s,y-.1*s],[x+.23*s,y+.25*s],[x-.23*s,y+.25*s]],z+.04*s,z+.12*s);m.box("display_canopy","glass",x,y+.34*s,z+.20*s,.24*s,.36*s,.12*s)}
function ship(name,w,l,variant){const m=new Mesh(name);const hull=[[-w*.38,-l*.43],[w*.38,-l*.43],[w*.43,-l*.25],[w*.43,l*.18],[w*.30,l*.38],[0,l*.49],[-w*.30,l*.38],[-w*.43,l*.18],[-w*.43,-l*.25]];
m.prism("lower_hull","red",hull,-1.7,-.85);m.prism("upper_hull","hull",hull,-.85,1.4);
const deck=[[-w*.50,-l*.46],[w*.50,-l*.46],[w*.50,l*.27],[w*.34,l*.43],[0,l*.49],[-w*.36,l*.43],[-w*.50,l*.25]];
m.prism("deck_edge","edge",deck,1.4,1.67);m.prism("deck_surface","deck",deck,1.67,1.76);
const islandX=w*.32,islandY=variant===1?l*.05:-l*.10;const iy=variant===2?l*.19:l*.13;
m.box("island_lower","hull",islandX,islandY,2.4,w*.23,iy,1.28);m.box("island_upper","edge",islandX,islandY,3.35,w*.18,iy*.86,.64);m.box("panoramic_glass","glass",islandX,islandY,3.81,w*.19,iy*.9,.30);m.box("roof","hull",islandX,islandY,4.06,w*.23,iy*.95,.18);
m.cyl("decorative_mast","steel",islandX,islandY,4.75,.10,1.2);m.box("decorative_crossbeam","edge",islandX,islandY,4.99,.9,.13,.12);
for(let i=0;i<8;i++){const y=(-.37+i*.085)*l;for(const x of [-w*.45,w*.45]){m.box("perimeter_light","gold",x,y,1.84,.13,.18,.12);m.box("edge_trim","steel",x,y,1.83,.07,.45,.05)}}
for(let i=0;i<5;i++){const y=(-.32+i*.13)*l;m.box("art_deck_mark","cream",-w*.14,y,1.775,.08,.60,.025)}
for(let i=0;i<3;i++){m.box("colour_deck_panel",variant===2?"blue":"gold",-w*.29,-l*.31+i*l*.14,1.78,w*.14,.12,.028)}
for(let i=0;i<(variant===0?3:2);i++)planeProp(m,-w*.22,l*.06+i*l*.10,1.78,Math.min(w*.16,1.7));
for(let i=0;i<4;i++){const y=islandY-iy*.35+i*iy*.22;m.box("porthole","glass",w*.432,y,.55,.035,.23,.17)}
return m.finish()}
function building(m,x,y,w,l,h,style){m.box("facade","wall",x,y,h/2,w,l,h);m.box("roof","steel",x,y,h+.12,w+.35,l+.35,.24);m.box("entry_panel","blue",x,y-l/2-.03,.85,w*.36,.08,1.65);for(let i=0;i<4;i++)m.box("window","glass",x-w*.36+i*w*.24,y-l/2-.04,h*.69,w*.13,.09,h*.22);m.box("decorative_canopy",style,x,y-l/2-.55,1.92,w*.50,1.0,.12)}
function base(name,variant){const m=new Mesh(name);m.box("terrain",variant===1?"sand":"grass",0,0,-.25,44,36,.5);m.box("plaza","concrete",0,0,.03,38,28,.12);m.box("fictional_apron","deck",-9,0,.11,13,25,.07);for(let i=0;i<6;i++)m.box("art_mark","cream",-9,-10+i*4,.16,.13,1.4,.03);
building(m,8,7,9,7,3.2,variant===2?"blue":"gold");building(m,9,-3,8,6,2.7,"blue");building(m,0,11,6,4,2.3,"gold");
for(let i=0;i<3;i++)planeProp(m,-13+i*3.2,-4+i*3,.20,1.4);
for(let i=0;i<6;i++){m.cyl("light_pole","steel",16,-12+i*4,1.7,.09,3.4);m.box("light","light",16,-12+i*4,3.42,.45,.22,.11)}
for(let i=0;i<5;i++){m.box("landscape_planter","wood",18,-9+i*4,.24,1.1,1.1,.48);m.cyl("decorative_shrub","grass",18,-9+i*4,.73,.47,.65,8)}
if(variant===2){m.box("harbor_water_art","water",-19,0,-.12,5,31,.1);m.box("decorative_quay","edge",-16,0,.24,.8,30,.4)}
return m.finish()}
function chair(m,x,y){m.box("seat","fabric",x,y,.52,.52,.52,.11);m.box("back","fabric",x,y+.24,.84,.52,.12,.61);for(const dx of [-.20,.20])for(const dy of [-.20,.20])m.box("chair_leg","steel",x+dx,y+dy,.25,.05,.05,.50)}
function table(m,x,y,w,l){m.box("table_top","wood",x,y,.78,w,l,.10);for(const dx of [-w*.38,w*.38])for(const dy of [-l*.36,l*.36])m.box("table_leg","steel",x+dx,y+dy,.36,.09,.09,.72)}
function bed(m,x,y){m.box("bed_frame","steel",x,y,.21,.92,1.96,.42);m.box("mattress","cream",x,y,.49,.87,1.88,.18);m.box("blanket","blue",x,y-.35,.60,.85,1.13,.08);m.box("pillow","light",x,y+.66,.63,.66,.36,.14)}
function sofa(m,x,y){m.box("sofa_base","fabric",x,y,.30,2.20,.87,.55);m.box("sofa_back","fabric",x,y+.38,.72,2.2,.18,.77);for(const dx of [-1.03,1.03])m.box("arm","fabric",x+dx,y,.65,.15,.87,.29);for(const dx of [-.52,.52])m.box("cushion","blue",x+dx,y,.61,.92,.60,.15)}
function room(name,type){const m=new Mesh(name);m.box("floor","floor",0,0,-.11,9,7,.22);m.box("back_wall","wall",0,3.5,1.55,9,.15,3.1);m.box("left_wall","wall",-4.5,0,1.55,.15,7,3.1);m.box("right_wall","wall",4.5,0,1.55,.15,7,3.1);m.box("base_trim","steel",0,3.39,.12,8.85,.06,.24);
for(const x of [-2.7,0,2.7]){m.box("ceiling_lamp","light",x,0,2.93,1.55,.24,.08);m.box("wall_panel","blue",x,3.39,2.45,1.6,.045,.30)}
if(type==="lounge"){sofa(m,-2,1.7);sofa(m,1,1.7);table(m,-.5,.1,1.3,.65);m.box("television","rubber",0,3.30,1.5,1.8,.10,1.05);m.box("screen","glass",0,3.22,1.5,1.65,.045,.9)}
if(type==="quarters"){for(const x of [-2.8,-.9,.9,2.8])bed(m,x,1.5);for(const x of [-3.6,3.6])m.box("locker","steel",x,-1.6,.95,.55,.62,1.9)}
if(type==="canteen"){for(const x of [-2.3,1.8])for(const y of [-.9,1.6]){table(m,x,y,1.55,.9);chair(m,x-.45,y-.80);chair(m,x+.45,y-.80)}m.box("serving_counter","steel",0,2.9,.55,6,.65,1.1)}
if(type==="clinic"){for(const x of [-2,1.6])bed(m,x,1.4);m.box("medical_cabinet","cream",3.3,2.5,1.1,.8,.62,2.2);m.box("cabinet_panel","glass",3.3,2.16,1.5,.68,.06,.7);table(m,0,-1.5,1.7,.7);chair(m,0,-2.4)}
if(type==="workshop"){for(const x of [-2.5,2.4]){table(m,x,1.8,2,.75);m.box("pegboard","steel",x,3.35,1.60,1.9,.06,1.15);for(let i=0;i<4;i++)m.box("toolbox","red",x-.7+i*.42,1.8,.91,.32,.28,.18)}m.cyl("generic_spare_wheel","rubber",0,1.2,.37,.45,.22)}
if(type==="hangar"){planeProp(m,-1.8,.7,.1,2);m.box("equipment_cart","gold",2,-.4,.3,1.4,.75,.6);for(let i=0;i<3;i++)m.box("storage_case","steel",3.2,1.5-i*.8,.32,.65,.65,.64)}
if(type==="briefing"){table(m,0,1.9,4.1,.9);m.box("presentation_screen","glass",0,3.36,1.9,4.0,.10,1.2);for(let j=0;j<2;j++)for(let i=0;i<4;i++)chair(m,-2.4+i*1.6,-.5-j*1.4)}
if(type==="simulator"){for(const x of [-2.2,2.2]){m.box("simulator_base","steel",x,.3,.28,2.5,2.4,.56);chair(m,x,-.1);m.box("console","blue",x,1.0,.84,1.4,.5,.55);m.box("display","glass",x,1.3,1.55,1.8,.14,.95)}}
if(type==="recreation"){sofa(m,-2.3,2);table(m,1.5,.8,2.3,1.2);m.box("game_table_surface","grass",1.5,.8,.86,2.1,1.02,.06);m.box("arcade_cabinet","blue",-3,-1.6,.9,.65,.65,1.8);m.box("arcade_screen","glass",-3,-1.96,1.31,.50,.06,.55)}
return m.finish()}
const output={};for(const [key,name,w,l,i] of [["ocean_crown","Ocean Crown",12,38,0],["pacific_horizon","Pacific Horizon",8,28,1],["liberty","Liberty",10,24,2]])output[key]=ship(name,w,l,i);for(const [key,name,i] of [["los_santos_air_station","Los Santos fictional air station",0],["bone_county_airfield","Bone County fictional test airfield",1],["san_fierro_naval_station","San Fierro fictional naval station",2]])output[key]=base(name,i);for(const name of ["lounge","quarters","canteen","clinic","workshop","hangar","briefing","simulator","recreation"])output["room_"+name]=room(name,name);
return {materials,output}}
const target=process.argv[2]??path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../../assets/facilities/visual_v2');
fs.mkdirSync(target,{recursive:true});
const result=makeArtPack();
fs.writeFileSync(path.join(target,'facility_v2.mtl'),result.materials);
for(const [name,mesh] of Object.entries(result.output))fs.writeFileSync(path.join(target,name+'.obj'),mesh.obj);
const inventory=Object.entries(result.output).map(([name,x])=>({name,file:name+'.obj',vertices:x.vertices,triangles:x.triangles,groups:x.groups,bounds:x.bounds,status:'art_source_only'}));
fs.writeFileSync(path.join(target,'manifest.json'),JSON.stringify({schema:1,note:'Fictional art units, not native GTA placement or real-world plans.',scenes:inventory},null,2)+'\n');
