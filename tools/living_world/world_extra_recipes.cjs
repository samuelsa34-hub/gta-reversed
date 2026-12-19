function extraLibrary(base){
const original=base(),palette=original.palette,categories={police_sites:[],villa_activities:[],vehicle_states:[],aircraft_states:[]};
const B=(name,x,y,z,w,d,h,mat)=>{const v=[];for(const k of [0,1])for(const j of [-1,1])for(const i of [-1,1])v.push([x+i*w/2,y+j*d/2,z+k*h]);return {name,mat,verts:v,faces:[[0,2,3,1],[4,5,7,6],[0,1,5,4],[1,3,7,5],[3,2,6,7],[2,0,4,6]]}};
const find=(cat,id)=>{const m=original.categories[cat].find(m=>m.id===id);if(!m)throw Error(id);return m};
const clone=(m,transform=v=>v,partTransform=null)=>m.parts.map(p=>({...p,verts:p.verts.map(v=>partTransform?partTransform(v,p.name):transform(v))}));
function add(cat,id,parts,action,meta={}){const v=parts.flatMap(p=>p.verts);categories[cat].push({id,action,parts,bounds:[0,1,2].map(k=>[Math.min(...v.map(q=>q[k])),Math.max(...v.map(q=>q[k]))]),...meta})}
const sites=[
["Los Santos","Pershing Square","hq"],["Los Santos","Ganton","local"],["Los Santos","Idlewood","local"],["Los Santos","Vinewood","municipal"],["Los Santos","Market","municipal"],["Los Santos","Santa Maria","marine"],["Los Santos","Airport","air"],["Los Santos","East Beach","local"],["Los Santos","Commerce","special"],["Los Santos","Verdant Bluffs","local"],["San Fierro","Doherty","hq"],["San Fierro","Garcia","local"],["San Fierro","Chinatown","local"],["San Fierro","Queens","municipal"],["San Fierro","Esplanade","marine"],["San Fierro","Easter Bay","air"],["San Fierro","Ocean Flats","local"],["San Fierro","Financial","municipal"],["Las Venturas","The Strip","hq"],["Las Venturas","Old Venturas","municipal"],["Las Venturas","Redsands","local"],["Las Venturas","Prickle Pine","local"],["Las Venturas","Airport","air"],["Las Venturas","Industrial","special"],["County","Dillimore","local"],["County","Palomino Creek","local"],["County","Angel Pine","local"],["County","Fort Carson","municipal"],["County","Bayside","marine"],["County","El Quebrados","local"]];
const slug=s=>s.toLowerCase().replace(/[^a-z0-9]+/g,"_");
for(let i=0;i<sites.length;i++){
 const [region,district,profile]=sites[i],m=find("police","station_shell_"+profile),sx=.88+(i%7)*.048,sy=.88+(i%5)*.064;
 const parts=clone(m,v=>[v[0]*sx,v[1]*sy,v[2]]),w=(m.bounds[0][1]-m.bounds[0][0])*sx,d=(m.bounds[1][1]-m.bounds[1][0])*sy,h=m.bounds[2][1],accent=["blue","metal","white","concrete","wood"][i%5];
 parts.push(B("entry_canopy",0,-d*.50-.52,2.52,Math.min(w*.38,5.5),1.4,.15,accent));
 for(const x of [-1,1])parts.push(B("porch_column",x*Math.min(w*.16,2.2),-d*.50-.85,0,.24,.24,2.52,accent));
 const wingW=Math.min(5,w*.26),wingD=2.2+(i%3)*.65,wingX=(i%2?-1:1)*(w*.5+wingW*.5-.25);
 parts.push(B("annex_foundation",wingX,d*.12,0,wingW,wingD,.16,"concrete"),B("annex_rear",wingX,d*.12+wingD*.5,.16,wingW,.17,2.65,accent),B("annex_side",wingX+(i%2?-1:1)*(wingW*.5-.10),d*.12,.16,.20,wingD,2.65,accent),B("annex_roof",wingX,d*.12,2.81,wingW+.20,wingD+.20,.13,"metal"));
 for(let j=0;j<2+(i%4);j++){const x=(-.5+(j+.5)/(2+i%4))*w*.8;parts.push(B("facade_fin",x,-d*.50-.08,3.0,.13,.20,Math.max(.35,h-3.25),accent))}
 if(profile==="hq"||profile==="air"){parts.push(B("roof_pad",0,0,h,6,6,.06,"concrete"),B("pad_h_left",-.8,0,h+.06,.20,2,.014,"white"),B("pad_h_right",.8,0,h+.06,.20,2,.014,"white"),B("pad_h_cross",0,0,h+.06,1.6,.2,.014,"white"))}
 if(profile==="marine"){parts.push(B("dock",0,d*.5+2,0,3.2,4.0,.16,"wood"));for(const x of [-1.4,1.4])parts.push(B("dock_post",x,d*.5+3.7,0,.20,.20,1,"metal"))}
 add("police_sites","site_"+String(i+1).padStart(2,"0")+"_"+slug(region)+"_"+slug(district),parts,"facility blockout",{siteId:i+1,region,district,profile,floors:m.floors,placement:"unassigned",derivedFrom:m.id});
}
const a=(id,parts,action)=>add("villa_activities",id,parts,action);
a("villa_sauna_bench",[B("base",0,0,0,1.7,.58,.40,"wood"),...Array.from({length:8},(_,i)=>B("slat",(i-3.5)*.21,0,.40,.19,.61,.07,"wood")),B("upper_bench",0,.43,.70,1.7,.38,.09,"wood")],"sauna");
a("villa_sauna_heater",[B("housing",0,0,0,.43,.42,.68,"metal"),B("control",0,-.23,.47,.30,.045,.12,"black"),...Array.from({length:9},(_,i)=>B("stone",(i%3-1)*.11,(Math.floor(i/3)-1)*.11,.65,.09,.09,.08,"concrete"))],"sauna");
a("villa_spa_jacuzzi",[B("base",0,0,0,2.1,2.1,.22,"wood"),...[-.96,.96].map(x=>B("side",x,0,.22,.16,2.1,.62,"white")),...[-.96,.96].map(y=>B("side",0,y,.22,1.78,.16,.62,"white")),B("water",0,0,.62,1.76,1.76,.04,"water"),B("step",0,-1.23,0,.88,.40,.23,"wood")],"spa");
a("villa_massage_table",[B("base",0,0,0,.43,.70,.58,"metal"),B("cushion",0,0,.58,.72,1.92,.14,"fabric"),B("headrest",0,.99,.58,.45,.25,.13,"fabric")],"spa");
a("villa_game_controller",[B("body",0,0,0,.15,.09,.035,"white"),B("grip",-.064,.035,0,.05,.11,.04,"black"),B("grip",.064,.035,0,.05,.11,.04,"black"),...[-.03,.03].map(x=>B("stick",x,0,.035,.025,.025,.018,"black")),B("dpad",-.052,-.023,.035,.028,.028,.008,"black"),B("buttons",.052,-.023,.035,.028,.028,.008,"blue")],"gaming");
a("villa_dj_console",[B("housing",0,0,0,.72,.37,.11,"black"),B("deck",-.22,0,.11,.23,.23,.018,"metal"),B("deck",.22,0,.11,.23,.23,.018,"metal"),...Array.from({length:6},(_,i)=>B("slider",(i-2.5)*.04,0,.11,.016,.13,.02,"white"))],"music");
a("villa_pool_pump",[B("base",0,0,0,.70,.34,.06,"metal"),B("motor",-.12,0,.06,.42,.28,.31,"blue"),B("housing",.19,0,.06,.26,.30,.32,"black"),B("inlet",.38,0,.15,.20,.10,.10,"white"),B("outlet",.19,0,.38,.10,.10,.18,"white")],"pool utility");
a("villa_pool_ladder",[...[-.24,.24].map(x=>B("rail",x,0,0,.045,.045,1.42,"metal")),...Array.from({length:6},(_,i)=>B("rung",0,0,.12+i*.22,.48,.075,.04,"metal"))],"swim");
a("villa_garden_hose_reel",[B("base",0,0,0,.52,.33,.06,"metal"),B("reel",0,0,.06,.45,.22,.45,"green"),B("handle",.25,0,.25,.16,.05,.05,"metal"),B("hose_end",0,-.16,.11,.10,.16,.05,"black")],"garden");
a("villa_security_console",[B("console",0,0,0,.85,.58,.18,"black"),...[-.24,.24].map(x=>B("screen",x,.16,.18,.38,.10,.25,"screen")),B("keypad",0,-.13,.18,.37,.18,.025,"metal")],"security");
a("villa_tablet",[B("housing",0,0,0,.25,.17,.012,"black"),B("display",0,0,.012,.23,.15,.002,"screen")],"computer");
a("villa_showroom_turntable",[B("platform",0,0,0,4.3,4.3,.13,"metal"),B("top",0,0,.13,4.2,4.2,.035,"black"),...[-1.85,1.85].map(x=>B("mark",x,0,.165,.045,3.7,.008,"yellow"))],"garage showroom");
a("villa_terrace_table",clone(find("villa","hh030_dining_table"),v=>[v[0]*.63,v[1]*.70,v[2]]),"terrace");
a("villa_guest_luggage",clone(find("hotels","hotel_suitcase")),"guest suite");
a("villa_meeting_table",clone(find("villa","hh030_dining_table"),v=>[v[0]*1.65,v[1]*1.15,v[2]]),"executive meeting");
a("villa_office_chair",clone(find("police","station_chair")),"lieutenant office");
a("villa_pet_scratching_post",[B("base",0,0,0,.55,.55,.06,"wood"),B("post",0,0,.06,.11,.11,.85,"fabric"),B("platform",0,0,.91,.38,.38,.06,"fabric")],"pet play");
a("villa_food_tray",[B("tray",0,0,0,.45,.32,.035,"wood"),B("plate",-.1,0,.035,.20,.20,.025,"white"),B("food",-.1,0,.06,.12,.12,.05,"food"),B("cup",.14,.06,.035,.075,.075,.12,"glass")],"dining");
a("villa_cinema_screen",[B("frame",0,0,0,3.6,.10,2,"black"),B("screen",0,-.06,.06,3.48,.02,1.88,"white")],"cinema");
a("villa_gym_bench",[B("foot",0,-.55,0,.65,.12,.10,"metal"),B("foot",0,.55,0,.65,.12,.10,"metal"),B("beam",0,0,.10,.10,1.15,.34,"metal"),B("pad",0,0,.44,.38,1.35,.10,"black")],"fitness");
const rotateZ=(v,x,y,rad)=>[x+(v[0]-x)*Math.cos(rad)-(v[1]-y)*Math.sin(rad),y+(v[0]-x)*Math.sin(rad)+(v[1]-y)*Math.cos(rad),v[2]];
const rotateX=(v,y,z,rad)=>[v[0],y+(v[1]-y)*Math.cos(rad)-(v[2]-z)*Math.sin(rad),z+(v[1]-y)*Math.sin(rad)+(v[2]-z)*Math.cos(rad)];
for(const [id,baseId,pivot,angle] of [["car_door_left_open","car_door_left",[-.475,0],.95],["car_door_right_open","car_door_right",[.475,0],-.95]])add("vehicle_states",id,clone(find("vehicles",baseId),v=>rotateZ(v,...pivot,angle)),"door",{pivot:[...pivot,0],axis:"Z",angleRadians:angle});
for(const [id,baseId,pivot,angle] of [["trunk_lid_open","trunk_lid",[.36,0],-1.10],["bonnet_open","bonnet",[.55,0],-1.05]])add("vehicle_states",id,clone(find("vehicles",baseId),v=>rotateX(v,...pivot,angle)),"hinge",{pivot:[0,...pivot],axis:"X",angleRadians:angle});
add("vehicle_states","car_window_lowered",[B("seal",0,0,0,.94,.06,.045,"black"),B("glass_edge",0,0,-.06,.91,.025,.06,"glass")],"window");
add("vehicle_states","windshield_broken",clone(find("vehicles","windshield")).filter(p=>p.name==="seal").concat([B("fragment_left",-.59,0,0,.18,.025,.22,"glass"),B("fragment_right",.59,0,0,.18,.025,.19,"glass")]),"damage");
add("vehicle_states","fuel_door_closed",[B("panel",0,0,0,.19,.035,.19,"blue")],"refuel");
add("vehicle_states","fuel_door_open",[B("frame",0,0,0,.19,.04,.19,"black"),B("door",-.10,-.09,0,.035,.19,.19,"blue")],"refuel");
add("vehicle_states","wheel_worn",clone(find("vehicles","wheel_normal"),v=>v,(v,n)=>n==="tyre"?[v[0]*.86,v[1]*.94,.33+(v[2]-.33)*.94]:v),"tyre wear");
add("vehicle_states","cargo_case_open",[B("base",0,0,0,.60,.43,.05,"metal"),...[-.28,.28].map(x=>B("side",x,0,.05,.04,.43,.30,"metal")),...[-.20,.20].map(y=>B("wall",0,y,.05,.56,.035,.30,"metal")),B("lid",0,.22,.35,.60,.05,.43,"metal")],"cargo");
for(const [id,baseId,ang] of [["aircraft_flap_deployed","aircraft_flap",-.45],["aircraft_aileron_up","aircraft_aileron",.30],["aircraft_aileron_down","aircraft_aileron",-.30]])add("aircraft_states",id,clone(find("aircraft",baseId),v=>rotateX(v,.15,0,ang)),"flight control",{axis:"X",pivot:[0,.15,0],angleRadians:ang});
add("aircraft_states","aircraft_gear_retracted",clone(find("aircraft","aircraft_landing_gear"),v=>rotateX(v,0,1.39,1.57)),"gear",{axis:"X",pivot:[0,0,1.39],angleRadians:1.57});
add("aircraft_states","aircraft_seat_reclined",clone(find("aircraft","aircraft_economy_seat"),v=>v,(v,n)=>["back","headrest","back_support"].includes(n)?rotateX(v,.24,.50,-.22):v),"seat",{axis:"X",angleRadians:-.22});
return {categories,palette};
}
module.exports = extraLibrary;
