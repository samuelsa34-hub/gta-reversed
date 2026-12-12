// SPDX-License-Identifier: CC0-1.0
// Original procedural geometry, no third-party assets. Node.js >=18.
import { mkdirSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { join } from 'node:path';
function buildEstate(){
 const materials={stone:[.76,.73,.65],white:[.91,.91,.86],dark:[.13,.16,.19],wood:[.42,.23,.12],glass:[.28,.6,.71],floor:[.68,.64,.56],fabric:[.24,.32,.38],metal:[.33,.36,.39],grass:[.24,.43,.20],water:[.10,.58,.75],tile:[.84,.85,.82],road:[.22,.24,.25],paint:[.93,.89,.73],screen:[.06,.08,.10],plant:[.17,.35,.19],soil:[.35,.27,.19],red:[.56,.14,.12]};
 const levels=[
 {z:0,left:[["cinema",["Cinema","Cinema"]],["gym",["Fitness","Fitness"]],["gaming",["VideoGames","Computer"]],["lounge",["Lounge","Television","Sofa"]],["wellness",["Sauna","Spa"]]],right:[["garage_lobby",[]],["kitchen",["Kitchen","Kitchen"]],["dining",["DiningRoom","DiningRoom"]],["music",["Music","Music"]],["living",["Lounge","Sofa"]]]},
 {z:4,left:[["cj_suite",["Bedroom","PrivateSuite"]],["guest_1",["GuestSuite"]],["guest_2",["GuestSuite"]],["guest_3",["GuestSuite"]],["staff_rest",["Bedroom"]]],right:[["guest_4",["GuestSuite"]],["guest_5",["GuestSuite"]],["guest_6",["GuestSuite"]],["library",["Computer"]],["private_suite",["PrivateSuite"]]]},
 {z:8,left:[["lieutenant_1",["LieutenantOffice"]],["lieutenant_2",["LieutenantOffice"]],["lieutenant_3",["LieutenantOffice"]],["lieutenant_4",["LieutenantOffice"]],["meeting",["ExecutiveMeeting","ExecutiveMeeting"]]],right:[["lieutenant_5",["LieutenantOffice"]],["lieutenant_6",["LieutenantOffice"]],["lieutenant_7",["LieutenantOffice"]],["cj_office",["Computer"]],["security",["Computer"]]]}
 ];
 const zones=["site","ground","first","second","roof","garage"], geometry=[],rooms=[],markers=[],doors=[],parking=[],supports=[];
 const round=n=>Math.round(n*1000)/1000;
 function box(zone,name,mat,x1,y1,z1,x2,y2,z2,solid=true,walk=false){
  const lo=[x1,y1,z1].map(round),hi=[x2,y2,z2].map(round);
  if(!zones.includes(zone)||!materials[mat]||lo.some((n,i)=>!Number.isFinite(n)||n>=hi[i]))throw Error("bad box "+name);
  geometry.push({zone,name,mat,lo,hi,solid});if(walk)supports.push({lo,hi}); 
 }
 function b(zone,name,mat,cx,cy,z,w,d,h,solid=true){box(zone,name,mat,cx-w/2,cy-d/2,z,cx+w/2,cy+d/2,z+h,solid);}
 function slab(zone,name,x1,y1,x2,y2,z,mat="floor"){box(zone,name,mat,x1,y1,z-.25,x2,y2,z,true,true);}
 function wall(zone,name,axis,pos,a,beg,z,height,openings=[]){
  let cursor=a;
  for(const o of [...openings].sort((a,b)=>a.a-b.a)){
   if(o.a<cursor||o.b>beg||o.a>=o.b||o.low<0||o.high>height||o.low>=o.high)throw Error("bad opening "+name);
   segment(cursor,o.a,z,z+height,"white");
   if(o.low>0)segment(o.a,o.b,z,z+o.low,"white");
   if(o.high<height)segment(o.a,o.b,z+o.high,z+height,"white");
   if(o.glass)segment(o.a,o.b,z+o.low,z+o.high,"glass",.08);
   cursor=o.b;
  }
  segment(cursor,beg,z,z+height,"white");
  function segment(a,b,z1,z2,mat,t=.22){if(b-a<.001||z2-z1<.001)return;
   if(axis==="x")box(zone,name,mat,pos-t/2,a,z1,pos+t/2,b,z2);
   else box(zone,name,mat,a,pos-t/2,z1,b,pos+t/2,z2);
  }
 }
 const door=(center,width=2.2)=>({a:center-width/2,b:center+width/2,low:0,high:2.7});
 function addDoor(zone,name,x,y,z,width=2.2){doors.push({zone,name,point:[round(x),round(y),z],width,height:2.7});}
 function floorWithHole(zone,z){
  slab(zone,"floor_west",-30,-18,-2.8,18,z);slab(zone,"floor_east",2.8,-18,30,18,z);
  slab(zone,"floor_south",-2.8,-18,2.8,-4.2,z);slab(zone,"floor_north",-2.8,1.3,2.8,18,z);
 }
 function stairs(zone,z){
  // Two parallel switchback flights, 10 risers each; landing links the flights.
  for(let i=0;i<10;i++){
   const y=-4.1+i*.36,top=z+(i+1)*.2;
   box(zone,"stair_up_"+i,"stone",-2.7,y,top-.2,-.12,y+.36,top,true,true);
   const yy=-.5-(i+1)*.36,tt=z+2+(i+1)*.2;
   box(zone,"stair_return_"+i,"stone",.12,yy,tt-.2,2.7,yy+.36,tt,true,true);
  }
  slab(zone,"mid_landing",-2.7,-.5,2.7,1.2,z+2,"stone");
  // A low central guard separates the flights; outer guards are visual placeholders.
  b(zone,"landing_rail","metal",0,1.12,z+2,5.5,.1,1.05);
  b(zone,"stair_side_rail_w","metal",-2.78,-1.7,z+.25,.12,4.6,1.0,false);
  b(zone,"stair_side_rail_e","metal",2.78,-1.7,z+2.25,.12,4.6,1.0,false);
 }
 function furnish(zone,name,side,cy,z){
  const x=side==="L"?-1:1;
  const prop=(n,mat,xx,yy,w,d,h,zz=z,solid=true)=>b(zone,name+"_"+n,mat,x*xx,cy+yy,zz,w,d,h,solid);
  const sofa=(xx,yy)=>{prop("sofa_base","fabric",xx,yy,3.8,1.05,.48);prop("sofa_back","fabric",xx,yy+.43,3.8,.22,.85);};
  const desk=(xx,yy)=>{prop("desk","wood",xx,yy,2.5,1.1,.78);prop("chair","fabric",xx,yy-1.1,.65,.65,.9);prop("monitor","screen",xx,yy+.3,.7,.15,.45,z+.78,false);};
  if(name==="cinema"){
   prop("screen","screen",26,0,.2,5.7,2.6,z+.6);
   for(let i=0;i<3;i++)for(let j=0;j<4;j++)prop("seat_"+i+"_"+j,"red",16+i*2,-2.1+j*1.4,1.05,1.0,.95);
  }else if(name==="gym"){for(let i=0;i<4;i++){prop("bench_"+i,"metal",16+i*3,-1.8,1.9,.85,.55);prop("rack_"+i,"metal",16+i*3,2.0,1.6,.7,1.5);}}
  else if(name==="gaming"){for(let i=0;i<3;i++)desk(16+i*3.5,1.8);sofa(23,-2);}
  else if(name==="lounge"||name==="living"||name==="garage_lobby"){sofa(20,1.8);sofa(25,-1.8);prop("table","wood",22,0,2.2,1.1,.45);prop("tv","screen",27,1.6,.2,2.7,1.6,z+.6,false);}
  else if(name==="wellness"){prop("sauna_bench","wood",22,2.1,8,1.2,.65);prop("spa_tub","tile",23,-1.2,4.6,2.3,.65);}
  else if(name==="kitchen"){prop("counter","wood",24,2.55,9,1.1,.95);prop("island","tile",20,-.5,4.3,1.6,.95);prop("fridge","metal",28,-2.1,1.1,1.1,2.2);}
  else if(name==="dining"||name==="meeting"){prop("table","wood",22,0,7.2,2.0,.8);for(let i=0;i<6;i++)for(const yy of [-1.6,1.6])prop("chair_"+i+"_"+yy,"fabric",19+i*1.2,yy,.65,.65,.85);}
  else if(name==="music"){prop("stage","wood",25,0,6,5,.25);prop("speaker1","dark",27,-2,.75,.75,1.6);prop("speaker2","dark",27,2,.75,.75,1.6);prop("bar","wood",19,2.5,6,1.1,1.1);}
  else if(name.startsWith("guest")||name==="cj_suite"||name==="private_suite"||name==="staff_rest"){
   prop("bed","fabric",24,0,2.3,3.0,.65);prop("headboard","wood",24,1.45,2.4,.15,1.15);prop("closet","wood",28,2.1,1.5,2,2.6);desk(18,2);
   if(name==="cj_suite")sofa(17,-2);
  }else if(name==="library"){desk(21,1);prop("bookshelf","wood",26,2.4,6,.65,2.6);}
  else {desk(22,0);prop("cabinet","wood",27,2.4,3.5,.7,2);sofa(18,-2);}
 }
 function marker(zone,name,type,x,y,z,room){
  const p=[round(x),round(y),round(z+.05)];
  if(markers.some(m=>(m.local[0]-p[0])**2+(m.local[1]-p[1])**2<1))throw Error("marker XY conflict "+name);
  markers.push({id:markers.length+1,zone,name,type,local:p,room});
 }
 // Site grade at 0; leave pool basin open instead of burying it in a slab.
 // Avoid coplanar terrain under the villa, garage or pool.
 const xs=[-55,-30,-25,-5,30,32,62,65],ys0=[-35,-18,18,27,39,65];
 for(let i=0;i<xs.length-1;i++)for(let j=0;j<ys0.length-1;j++){
  const x=(xs[i]+xs[i+1])/2,y=(ys0[j]+ys0[j+1])/2;
  if((x>-30&&x<30&&y>-18&&y<18)||(x>32&&x<62&&y>-18&&y<18)||(x>-25&&x<-5&&y>27&&y<39))continue;
  slab("site","land_"+i+"_"+j,xs[i],ys0[j],xs[i+1],ys0[j+1],0,"grass");
 }
 slab("site","front_court",-35,-30,32,-18,.03,"stone");
 slab("site","garage_drive",39,-35,55,-18,.03,"road");
 slab("site","link_walk",30,-16,32,-12,.03,"stone");
 slab("site","garden_patio",-30,18,30,26,.03,"stone");
 slab("site","pool_deck_s",-29,26,-1,27,.03,"tile");
 slab("site","pool_deck_n",-29,39,-1,43,.03,"tile");
 slab("site","pool_deck_w",-29,27,-25,39,.03,"tile");slab("site","pool_deck_e",-5,27,-1,39,.03,"tile");
 slab("site","pool_bottom",-25,27,-5,39,-1.6,"tile");
 box("site","pool_wall_w","tile",-25.2,27,-1.6,-25,39,0);
 box("site","pool_wall_e","tile",-5,27,-1.6,-4.8,39,0);
 box("site","pool_wall_s","tile",-25,26.8,-1.6,-5,27,0);
 box("site","pool_wall_n","tile",-25,39,-1.6,-5,39.2,0);
 box("site","water_surface","water",-25,27,-.23,-5,39,-.20,false);
 for(let i=0;i<6;i++)b("site","sun_lounger_"+i,"fabric",-27,28.5+i*1.8,.03,1.45,.75,.4);
 b("site","barbecue","metal",14,23,.03,2,1,.95);
 for(let i=0;i<3;i++)b("site","outdoor_table_"+i,"wood",6+i*5,25,.03,2,1.4,.8);
 slab("site","ball_court",6,32,28,49,.03,"tile");
 for(const y of [32.15,48.85])b("site","court_line","paint",17,y,.031,21.5,.08,.01,false);
 for(const x of [6.15,27.85])b("site","court_line","paint",x,40.5,.031,.08,16.5,.01,false);
 b("site","court_line","paint",17,40.5,.031,21.5,.08,.01,false);
 b("site","dog_shelter","wood",39,44,0,2.2,1.8,1.25);
 for(const x of [-43,45,57])for(const y of [24,36,52,60]){b("site","tree_trunk","wood",x,y,0,.5,.5,2.6);b("site","tree_crown","plant",x,y,2.4,3,3,2.1,false);}
 for(const x of [-29,29])for(const y of [-20,20])b("site","facade_column","stone",x,y,0,.8,.8,4.2);
 for(let l=0;l<levels.length;l++){
  const level=levels[l],zone=zones[l+1],z=level.z,ys=[-18,-10.8,-3.6,3.6,10.8,18];
  if(l===0)slab(zone,"ground_floor",-30,-18,30,18,z);else floorWithHole(zone,z);
  for(const side of ["L","R"]){
   const list=side==="L"?level.left:level.right,sgn=side==="L"?-1:1,inner=sgn*6,outer=sgn*30;
   const opens=[];
   for(let i=0;i<5;i++){
    const y1=ys[i],y2=ys[i+1],cy=(y1+y2)/2,[name,types]=list[i];
    opens.push(door(cy));addDoor(zone,name,inner,cy,z);
    rooms.push({zone,name,bounds:[Math.min(inner,outer),y1,Math.max(inner,outer),y2],z,door:[inner,round(cy),z]});
    if(i>0)wall(zone,"partition_"+side+"_"+i,"y",y1,Math.min(inner,outer),Math.max(inner,outer),z,3.75);
    furnish(zone,name,side,cy,z);
    // Keep distinct XY coordinates across all floors for the current HouseActivityPolicy.
    for(let j=0;j<types.length;j++)marker(zone,name+"_"+j,types[j],sgn*(9+l*3+j*1.3),cy-1.7+j*1.65,z,name);
   }
   wall(zone,"corridor_wall_"+side,"x",inner,-18,18,z,3.75,opens);
   const windows=ys.slice(0,-1).map((a,i)=>({a:a+1.6,b:a+5.6,low:.85,high:2.8,glass:true}));
   if(l===0&&side==="R"){windows[0]=door(-14.4,2.6);addDoor(zone,"garage_link",30,-14.4,z,2.6);}
   wall(zone,"outer_wall_"+side,"x",outer,-18,18,z,3.75,windows);
  }
  for(const y of [-18,18]){
   const openings=[-22,-12,12,22].map(x=>({a:x-2.2,b:x+2.2,low:.85,high:2.8,glass:true}));
   if(l===0)openings.push(door(0,4));
   wall(zone,"facade_"+y,"y",y,-30,30,z,3.75,openings);
   b(zone,"facade_trim","stone",0,y,z+3.75,60.4,.4,.18,false);
   if(l===0)addDoor(zone,y<0?"main_entrance":"garden_exit",0,y,z,4);
  }
  // Low side barriers on the stair opening, leaving access at the southern end.
  if(l>0){b(zone,"void_guard_w","metal",-2.9,-1.45,z,.1,5.5,1.0);b(zone,"void_guard_e","metal",2.9,-1.45,z,.1,5.5,1.0);b(zone,"void_guard_n","metal",0,1.4,z,5.8,.1,1.0);}
  stairs(zone,z);
 }
 floorWithHole("roof",12);
 for(const x of [-30,30])b("roof","parapet","stone",x,0,12,.25,36,1.1);
 for(const y of [-18,18])b("roof","parapet","stone",0,y,12,60,.25,1.1);
 b("roof","void_guard_w","metal",-2.9,-1.45,12,.1,5.5,1);b("roof","void_guard_e","metal",2.9,-1.45,12,.1,5.5,1);b("roof","void_guard_n","metal",0,1.4,12,5.8,.1,1);
 for(let i=0;i<4;i++)b("roof","terrace_sofa","fabric",-19+i*8,11,12,3,1,.85);
 for(const x of [-23,-8,8,23])b("roof","planter","plant",x,-13,12,3,1.2,.8);
 // Garage: 12 bays, central 8m aisle, exterior road opening and side entrance.
 slab("garage","garage_floor",32,-18,62,18,0,"road");
 wall("garage","west_wall","x",32,-18,18,0,3.6,[door(-14.4,2.6)]);
 wall("garage","east_wall","x",62,-18,18,0,3.6);
 wall("garage","south_wall","y",-18,32,62,0,3.6,[{a:43,b:51,low:0,high:3.3}]);
 wall("garage","north_wall","y",18,32,62,0,3.6);
 slab("garage","garage_roof",32,-18,62,18,3.85,"stone");
 addDoor("garage","villa_link",32,-14.4,0,2.6);
 doors.push({zone:"garage",name:"vehicle_entry",point:[47,-18,0],width:8,height:3.3});
 for(const x of [38,56])for(let i=0;i<6;i++){
  const y=-10+i*5;
  parking.push({id:parking.length+1,center:[x,y,.05],heading:x<47?90:270,dimensions:[5.5,3.2]});
  for(const dy of [-1.6,1.6])b("garage","bay_line","paint",x,y+dy,.001,5.5,.08,.015,false);
  b("garage","bay_end","paint",x+(x<47?-2.75:2.75),y,.001,.08,3.2,.015,false);
 }
 for(const x of [42.8,51.2])b("garage","aisle_line","paint",x,0,.001,.08,34,.015,false);
 marker("site","pool_edge","Pool",-3,32,.03,"pool_deck");
 marker("site","lounger_area","PoolLoungers",-28.2,32,.03,"pool_deck");
 marker("site","ball_court","BallGames",17,40,.03,"ball_court");
 marker("site","barbecue_area","Barbecue",12,22,.03,"garden_patio");
 marker("site","pet_area","PetPlay",36,44,0,"garden");
 marker("roof","roof_terrace","Terrace",0,10,12,"roof");
 marker("garage","showroom","GarageShowroom",34.5,-13,0,"garage");
 if(markers.length!==48||rooms.length!==30||parking.length!==12)throw Error("incorrect program counts "+JSON.stringify([markers.length,rooms.length,parking.length]));
 const types=new Set(markers.map(m=>m.type));if(types.size!==24)throw Error("missing station types "+types.size);
 for(const m of markers){
  const [x,y,z]=m.local;
  if(Math.hypot(x,y)>120||Math.abs(z)>25)throw Error("outside policy "+m.name);
  if(!supports.some(({lo,hi})=>x>lo[0]+.15&&x<hi[0]-.15&&y>lo[1]+.15&&y<hi[1]-.15&&Math.abs(z-hi[2]-.05)<.015))throw Error("unsupported marker "+m.name);
  if(geometry.some(g=>g.solid&&x>g.lo[0]-.38&&x<g.hi[0]+.38&&y>g.lo[1]-.38&&y<g.hi[1]+.38&&g.hi[2]>z+.06&&g.lo[2]<z+1.75))throw Error("blocked marker "+m.name);
 }
 const blocked=(x,y,z,r=.32,h=1.9)=>geometry.some(g=>g.solid&&x+r>g.lo[0]&&x-r<g.hi[0]&&y+r>g.lo[1]&&y-r<g.hi[1]&&g.hi[2]>z+.15&&g.lo[2]<z+h);
 for(const d of doors){const [x,y,z]=d.point;
  const normalX=d.name!=="vehicle_entry"&&d.name!=="main_entrance"&&d.name!=="garden_exit";
  for(const off of [-d.width/2+.38,0,d.width/2-.38])
   if(blocked(x+(normalX?0:off),y+(normalX?off:0),z))throw Error("blocked doorway "+d.name);
 }
 for(const p of parking){
  const [x,y,z]=p.center;
  for(const dx of [-2.4,0,2.4])for(const dy of [-1.25,0,1.25])
   if(blocked(x+dx,y+dy,z,.2,1.9))throw Error("blocked parking "+p.id);
 }
 for(let y=-17;y<=17;y+=.5)for(const x of [44,47,50])
  if(blocked(x,y,0,.4,2.2))throw Error("blocked drive aisle");
 for(const z of [0,4,8]) {
  const flights=geometry.filter(g=>g.zone===zones[z/4+1]&&g.name.startsWith("stair_")&&!g.name.includes("rail"));
  if(flights.length!==20)throw Error("missing stair treads");
  for(let i=0;i<20;i++)if(Math.abs(flights[i].hi[2]-(z+(Math.floor(i/2)+1)*.2+(i%2?2:0)))>.001)throw Error("bad stair rise");
 }
 const mesh=(zone,collision=false)=>{
  const lines=["# Living World original procedural blockout; metres, Z-up","mtllib estate.mtl"];
  let idx=1,boxes=0;
  const faces=[[0,3,2,1],[4,5,6,7],[0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7]];
  for(const g of geometry.filter(g=>(zone==="all"||g.zone===zone)&&(!collision||g.solid))){
   const [x,y,z]=g.lo,[X,Y,Z]=g.hi;
   lines.push("o "+g.zone+"_"+g.name+"_"+boxes++,"usemtl "+(collision?"stone":g.mat));
   const vs=[[x,y,z],[X,y,z],[X,Y,z],[x,Y,z],[x,y,Z],[X,y,Z],[X,Y,Z],[x,Y,Z]];
   for(const v of vs)lines.push("v "+v.join(" "));
   for(const f of faces){lines.push("f "+[f[0],f[1],f[2]].map(n=>n+idx).join(" "),"f "+[f[0],f[2],f[3]].map(n=>n+idx).join(" "));}
   idx+=8;
  }
  return lines.join("\n")+"\n";
 };
 const mtl=Object.entries(materials).map(([name,c])=>`newmtl ${name}\nKd ${c.join(" ")}\nKa 0.1 0.1 0.1\nKs 0.05 0.05 0.05\nNs 20\n${name==="water"?"d 0.7\n":""}`).join("\n");
 const manifest={schema:1,units:"metres",axes:"X east, Y north, Z up; local unplaced origin",site:[-55,-35,65,65],villa:[-30,-18,30,18],garage:[32,-18,62,18],floorElevations:[0,4,8,12],rooms,doors,parking,stations:markers,stats:{rooms:rooms.length,stations:markers.length,types:types.size,parking:parking.length,boxes:geometry.length,triangles:geometry.length*12,collisionBoxes:geometry.filter(g=>g.solid).length,zones:zones.length}};
 return {manifest,geometry,materials,mtl,meshes:Object.fromEntries([...zones,"all"].flatMap(z=>[[z+".obj",mesh(z)],[z+".collision.obj",mesh(z,true)]]))};
}
function glb(result){
 const {geometry,materials}=result,chunks=[],views=[],accessors=[],meshes=[],nodes=[],mats=Object.keys(materials),faceIndices=[[0,3,2,1],[4,5,6,7],[0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7]],normals=[[0,0,-1],[0,0,1],[0,-1,0],[1,0,0],[0,1,0],[-1,0,0]];
 let offset=0;
 const rotate=([x,y,z])=>[x,z,-y];
 function append(data,component,type,count,target,min,max){
  const width=component===5126?4:2,raw=new Uint8Array(Math.ceil(data.length*width/4)*4),v=new DataView(raw.buffer);
  for(let i=0;i<data.length;i++)component===5126?v.setFloat32(i*4,data[i],true):v.setUint16(i*2,data[i],true);
  const bufferView=views.length;views.push({buffer:0,byteOffset:offset,byteLength:data.length*width,target});offset+=raw.length;chunks.push(raw);
  const index=accessors.length;accessors.push({bufferView,componentType:component,count,type,...(min?{min,max}:{})});return index;
 }
 for(const zone of [...new Set(geometry.map(g=>g.zone))]){
  const primitives=[];
  for(const mat of mats){
   const boxes=geometry.filter(g=>g.zone===zone&&g.mat===mat);if(!boxes.length)continue;
   const pos=[],norm=[],ix=[],min=[Infinity,Infinity,Infinity],max=[-Infinity,-Infinity,-Infinity];
   for(const g of boxes){
    const [x,y,z]=g.lo,[X,Y,Z]=g.hi;
    const vs=[[x,y,z],[X,y,z],[X,Y,z],[x,Y,z],[x,y,Z],[X,y,Z],[X,Y,Z],[x,Y,Z]];
    for(let i=0;i<6;i++){
     const start=pos.length/3,n=rotate(normals[i]);
     for(const j of faceIndices[i]){const p=rotate(vs[j]);for(let k=0;k<3;k++){min[k]=Math.min(min[k],p[k]);max[k]=Math.max(max[k],p[k]);}pos.push(...p);norm.push(...n);}
     ix.push(start,start+1,start+2,start,start+2,start+3);
    }
   }
   if(pos.length/3>65535||ix.some(i=>i>=pos.length/3))throw Error("index overflow");
   primitives.push({attributes:{POSITION:append(pos,5126,"VEC3",pos.length/3,34962,min,max),NORMAL:append(norm,5126,"VEC3",norm.length/3,34962)},indices:append(ix,5123,"SCALAR",ix.length,34963),material:mats.indexOf(mat),mode:4});
  }
  nodes.push({name:zone,mesh:meshes.length});meshes.push({name:zone,primitives});
 }
 const doc={asset:{version:"2.0",generator:"Living World mansion procedural blockout",copyright:"CC0-1.0"},scene:0,scenes:[{nodes:nodes.map((_,i)=>i)}],nodes,meshes,materials:mats.map(name=>({name,pbrMetallicRoughness:{baseColorFactor:[...materials[name],name==="water"?.7:name==="glass"?.48:1],metallicFactor:name==="metal"?.4:0,roughnessFactor:.8},...(["water","glass"].includes(name)?{alphaMode:"BLEND",doubleSided:true}:{})})),buffers:[{byteLength:offset}],bufferViews:views,accessors};
 const json=JSON.stringify(doc),jsonSize=Math.ceil(json.length/4)*4,total=12+8+jsonSize+8+offset,output=new Uint8Array(total),view=new DataView(output.buffer);
 view.setUint32(0,0x46546c67,true);view.setUint32(4,2,true);view.setUint32(8,total,true);view.setUint32(12,jsonSize,true);view.setUint32(16,0x4e4f534a,true);
 output.fill(32,20,20+jsonSize);for(let i=0;i<json.length;i++){if(json.charCodeAt(i)>127)throw Error("non-ASCII GLB JSON");output[20+i]=json.charCodeAt(i);}
 const bin=20+jsonSize;view.setUint32(bin,offset,true);view.setUint32(bin+4,0x004e4942,true);let cursor=bin+8;for(const c of chunks){output.set(c,cursor);cursor+=c.length;}
 if(cursor!==total||doc.meshes.reduce((s,m)=>s+m.primitives.reduce((t,p)=>t+accessors[p.indices].count/3,0),0)!==result.manifest.stats.triangles)throw Error("GLB count mismatch");
 return output;
}
const result=buildEstate();
const out=process.argv[2]||fileURLToPath(new URL('./generated/',import.meta.url));
mkdirSync(out,{recursive:true});
writeFileSync(join(out,'estate.mtl'),result.mtl);
writeFileSync(join(out,'estate.json'),JSON.stringify(result.manifest,null,2)+'\n');
for(const [name,content] of Object.entries(result.meshes))writeFileSync(join(out,name),content);
writeFileSync(join(out,'estate.glb'),glb(result));
console.log(JSON.stringify(result.manifest.stats,null,2));
