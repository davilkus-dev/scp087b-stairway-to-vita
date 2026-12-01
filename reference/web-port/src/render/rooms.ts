import {boundsInClip} from '../core/presentation.ts';
import * as twgl from 'twgl.js';
import type {Assets,Priority} from '../assets/assets';
import type {TextureLoader,TextureHandle} from '../assets/textures.ts';
import { parseGLB,accessor } from '../assets/glb.ts';
import { toRender,localMove,radians } from '../game/math.ts';
import {MentalRig} from '../game/rig.ts';
import {Transform,renderMatrix} from '../game/transform.ts';
import {enemySkins,type Enemy} from '../game/enemies.ts';
import type {ScriptObject} from '../game/resources.ts';
import {SignRing} from './sign-atlas.ts';
const {m4}=twgl;
type Model={doc:any;bin:ArrayBuffer;buffers:Map<any,twgl.BufferInfo>;positions:Map<any,number[]>;indices:Map<any,number[]>};
export type Draw={world:twgl.m4.Mat4;buffers:twgl.BufferInfo;texture:TextureHandle|{color:WebGLTexture|null}|null;tint:number[];lightmap?:TextureHandle|null;alpha?:boolean;bounds?:{min:number[];max:number[]}|null;uvRect?:number[];cull?:boolean;noFog?:boolean;fullBright?:boolean};
/** One generated floor turned into draws and source-space triangles, in the original addRoom order. */
export type RoomInstance={index:number;path:string;draws:Draw[];triangles:number[][][];pick:number[][][];minY:number;maxY:number;textures:TextureHandle[];sign?:{position:number[];text:string}};
const VS=`attribute vec3 position;attribute vec2 texcoord,texcoord1;uniform mat4 world,view,projection;uniform vec4 uvRect;
varying vec2 uv,uv1;varying float depth;
void main(){vec4 p=view*world*vec4(position,1.);depth=-p.z;uv1=texcoord1;uv=uvRect.xy+texcoord*uvRect.zw;gl_Position=projection*p;}`;
const SKIN_VS=`attribute vec3 position;attribute vec2 texcoord;attribute vec4 joints,weights;uniform mat4 world,view,projection,bones[20];uniform vec4 uvRect;
varying vec2 uv,uv1;varying float depth;
void main(){vec4 s=vec4(position,1.),q=weights.x*(bones[int(joints.x)]*s)+weights.y*(bones[int(joints.y)]*s)+weights.z*(bones[int(joints.z)]*s)+weights.w*(bones[int(joints.w)]*s);
vec4 p=view*world*vec4(q.xyz,1.);depth=-p.z;uv1=texcoord;uv=uvRect.xy+texcoord*uvRect.zw;gl_Position=projection*p;}`;
const FS=`precision mediump float;varying vec2 uv,uv1;varying float depth;
uniform sampler2D colorMap,lightMap;uniform vec4 tint;uniform float textured,noFog,fullBright,lightmapped;uniform vec3 ambient,fogColor;uniform vec2 fogRange;
void main(){vec4 c=mix(vec4(1.),texture2D(colorMap,uv),textured)*tint;if(c.a<0.01)discard;
c.rgb*=mix(ambient,vec3(1.),fullBright);c.rgb*=mix(vec3(1.),texture2D(lightMap,uv1).rgb,lightmapped);c.rgb=mix(c.rgb,fogColor,(1.-noFog)*clamp((depth-fogRange.x)/max(.00001,fogRange.y-fogRange.x),0.,1.));gl_FragColor=c;}`;
function nodeMatrix(node:any){
 if(node.matrix)return new Float32Array(node.matrix);
 let local=m4.translation(node.translation??[0,0,0]);
 if(node.rotation){const [x,y,z,w]=node.rotation;local=m4.multiply(local,new Float32Array([1-2*y*y-2*z*z,2*x*y+2*z*w,2*x*z-2*y*w,0,2*x*y-2*z*w,1-2*x*x-2*z*z,2*y*z+2*x*w,0,2*x*z+2*y*w,2*y*z-2*x*w,1-2*x*x-2*y*y,0,0,0,0,1]));}
 return m4.scale(local,node.scale??[1,1,1]);
}
export const instanceMatrix=(index:number)=>index%2?m4.multiply(m4.translation([8,-2*index,7]),m4.rotationY(Math.PI)):m4.translation([0,-2*index,0]);
export class RoomScene {
 private scriptMeshes=new Map<string,Draw[]>();private scriptTriangles=new Map<string,number[][][]>();private pendingModels=new Map<string,Promise<Model>>();
 renderStats={drawn:0,culled:0};
 instances=new Map<number,RoomInstance>();extras:Draw[]=[];extraTriangles:number[][][]=[];models=new Map<string,Model>();
 enemies:Enemy[]=[];objects:ScriptObject[]=[];rig:MentalRig|null=null;cull=true;
 private rigBuffers:twgl.BufferInfo|null=null;private skins=new Map<string,TextureHandle>();private palettes=new Map<number,Float32Array>();
 private locale:'en'|'ru'='en';
 private program:twgl.ProgramInfo;private skinProgram:twgl.ProgramInfo;private lightUVLocation=-1;
 private signCube:twgl.BufferInfo|null=null;private sprite:twgl.BufferInfo|null=null;private sprites:{position:number[],texture:TextureHandle,source:{alive?:boolean}}[]=[];
 readonly signs:SignRing;
 constructor(private gl:WebGLRenderingContext,private assets:Assets,readonly textures:TextureLoader,mobile=false){
  this.program=twgl.createProgramInfo(gl,[VS,FS]);this.skinProgram=twgl.createProgramInfo(gl,[SKIN_VS,FS]);this.lightUVLocation=gl.getAttribLocation(this.program.program,'texcoord1');
  this.signs=new SignRing(gl,assets,mobile?4:8);
 }
 /** Parsed GLB with GPU buffers built on first use; shared by every floor that uses it. */
 model(id:string,priority:Priority=1):Promise<Model>{
  const ready=this.models.get(id);if(ready)return Promise.resolve(ready);
  let task=this.pendingModels.get(id);
  if(!task){task=this.assets.fetch(this.assets.url(this.assets.manifest.models[id].url),priority).then(b=>{const m={...parseGLB(b),buffers:new Map(),positions:new Map(),indices:new Map()};this.models.set(id,m);this.pendingModels.delete(id);return m;},e=>{this.pendingModels.delete(id);throw e;});this.pendingModels.set(id,task);}
  else this.assets.queue.get(this.assets.url(this.assets.manifest.models[id].url),priority).catch(()=>{});
  return task;
 }
 modelId(path:string,locale:'en'|'ru'){return this.assets.resolve(path,locale);}
 /** Local vertical extent of a loaded model (from accessor bounds), for deciding which floors to keep. */
 modelSpan(id:string):[number,number]|null{const m=this.models.get(id);if(!m)return null;let lo=Infinity,hi=-Infinity;
  for(const n of m.doc.nodes??[])if(n.mesh!==undefined)for(const p of m.doc.meshes[n.mesh].primitives){const a=m.doc.accessors[p.attributes.POSITION],t=n.translation?.[1]??n.matrix?.[13]??0,k=n.scale?.[1]??1;if(a?.min){lo=Math.min(lo,a.min[1]*k+t,a.max[1]*k+t);hi=Math.max(hi,a.min[1]*k+t,a.max[1]*k+t);}}
  return lo<=hi?[lo,hi]:[0,0];}
 /** Synchronous: the model must already be loaded. Triangles and their order match the original addRoom. */
 buildInstance(path:string,index:number,locale:'en'|'ru',priority:Priority=1):RoomInstance{
  const id=this.assets.resolve(path,locale),scene=this.models.get(id);if(!scene)throw Error(`Model not loaded: ${path}`);
  const inst:RoomInstance={index,path,draws:[],triangles:[],pick:[],minY:Infinity,maxY:-Infinity,textures:[]};
  const acquire=(tid:string)=>{const h=this.textures.acquire(tid,priority);inst.textures.push(h);return h;};
  const visit=(n:number,parent:twgl.m4.Mat4)=>{
   const node=scene.doc.nodes[n],world=m4.multiply(parent,nodeMatrix(node));
   if(node.mesh!==undefined)for(const p of scene.doc.meshes[node.mesh].primitives){
    if(p.mode!==undefined&&p.mode!==4)throw Error('Non-triangle room primitive');
    let positions=scene.positions.get(p);if(!positions){positions=accessor(scene,p.attributes.POSITION).data;scene.positions.set(p,positions);}
    const count=positions.length/3;let indices=scene.indices.get(p);if(!indices){indices=p.indices===undefined?Array.from({length:count},(_,i)=>i):accessor(scene,p.indices).data;scene.indices.set(p,indices);}
    let buffers=scene.buffers.get(p);
    if(!buffers){const uv=p.attributes.TEXCOORD_0===undefined?new Array(count*2).fill(0):accessor(scene,p.attributes.TEXCOORD_0).data;buffers=twgl.createBufferInfoFromArrays(this.gl,{position:{numComponents:3,data:positions},texcoord:{numComponents:2,data:uv},texcoord1:{numComponents:2,data:p.attributes.TEXCOORD_1===undefined?uv:accessor(scene,p.attributes.TEXCOORD_1).data},indices:new Uint16Array(indices)});scene.buffers.set(p,buffers);}
    const material=scene.doc.materials?.[p.material]??{},pbr=material.pbrMetallicRoughness??{};
    const textureIndex=pbr.baseColorTexture?.index;let texture:TextureHandle|null=null;
    if(textureIndex!==undefined){const t=scene.doc.textures[textureIndex];texture=acquire(scene.doc.images[t.source??t.extensions.KHR_texture_basisu.source].extras.assetId);}
    // Native loader_x.cpp replaces diffuse RGB with white after TextureFilename.
    const factor=pbr.baseColorFactor??[1,1,1,1],tint=textureIndex!==undefined&&path.toLowerCase().endsWith('.x')?[1,1,1,factor[3]]:factor;
    const lm=material.extras?.lightmap;let lightmap:TextureHandle|null=null;if(lm){if(lm.operation!=='multiply'||lm.texCoord!==1||p.attributes.TEXCOORD_1===undefined)throw Error('Unsupported source lightmap');lightmap=acquire(lm.assetId);}
    const points:number[][]=[],min=[Infinity,Infinity,Infinity],max=[-Infinity,-Infinity,-Infinity];
    const v=[0,0,0],t=new Float32Array(3);
    for(let i=0;i<positions.length;i+=3){v[0]=positions[i];v[1]=positions[i+1];v[2]=positions[i+2];m4.transformPoint(world,v,t);const q=[t[0],t[1],-t[2]];points.push(q);for(let a=0;a<3;a++){if(q[a]<min[a])min[a]=q[a];if(q[a]>max[a])max[a]=q[a];}}
    inst.draws.push({world,buffers,texture,tint,lightmap,alpha:material.alphaMode==='BLEND',bounds:{min,max},cull:true});
    inst.minY=Math.min(inst.minY,min[1]);inst.maxY=Math.max(inst.maxY,max[1]);
    for(let i=0;i<indices.length;i+=3){const a=points[indices[i]],b=points[indices[i+1]],c=points[indices[i+2]];inst.triangles.push([a,b,c]);inst.pick.push([a,c,b]);}
   }
   for(const child of node.children??[])visit(child,world);
  };
  for(const node of scene.doc.scenes[scene.doc.scene??0].nodes??[])visit(node,instanceMatrix(index));
  this.instances.set(index,inst);return inst;
 }
 /** Releases a floor that was built but never made resident. */
 discard(inst:RoomInstance){for(const h of inst.textures)this.textures.release(h);inst.textures=[];}
 removeInstance(index:number){const inst=this.instances.get(index);if(!inst)return;for(const h of inst.textures)this.textures.release(h);this.instances.delete(index);this.signs.release(index);}
 addCube(position:number[],scale:number[],textureId:string){
  this.signCube??=twgl.primitives.createCubeBufferInfo(this.gl,2);
  const world=m4.scaling(scale);world[12]=position[0];world[13]=position[1];world[14]=-position[2];
  this.extras.push({buffers:this.signCube,world,texture:this.textures.acquire(textureId,0),tint:[1,1,1,1],bounds:{min:position.map((v,i)=>v-scale[i]),max:position.map((v,i)=>v+scale[i])}});
  const pts=[[-1,-1,-1],[1,-1,-1],[1,1,-1],[-1,1,-1],[-1,-1,1],[1,-1,1],[1,1,1],[-1,1,1]].map(p=>p.map((v,i)=>position[i]+v*scale[i]));
  for(const [a,b,c,d]of [[0,1,2,3],[4,7,6,5],[0,4,5,1],[3,2,6,7],[0,3,7,4],[1,5,6,2]])this.extraTriangles.push([pts[a],pts[b],pts[c]],[pts[a],pts[c],pts[d]]);
 }
 async prepareScriptMesh(path:string,locale:'en'|'ru'){
  if(this.scriptMeshes.has(path))return;
  await this.model(this.assets.resolve(path,locale),0);if(this.scriptMeshes.has(path))return;
  const inst=this.buildInstance(path,0,locale,0);this.instances.delete(0);
  this.scriptTriangles.set(path,inst.triangles);this.scriptMeshes.set(path,inst.draws.map(d=>({...d,cull:false})));
 }
 scriptMeshGeometry(path:string){return this.scriptTriangles.get(path);}
 /** Script-object textures load on first use and stay in the shared LRU cache. */
 texture(id:string,priority:Priority=1){return this.textures.get(id,priority);}
 setSigns(rooms:{index:number;sign:string|null;signPosition?:number[]|null}[]){this.signs.reset(rooms);}
 addGlimpses(glimpses:(import('../game/generation.ts').GlimpseRecord&{alive?:boolean})[],locale:'en'|'ru'){
  this.sprite??=twgl.createBufferInfoFromArrays(this.gl,{position:{numComponents:3,data:[-1,-1,0,1,-1,0,-1,1,0,1,1,0]},texcoord:{numComponents:2,data:[0,1,1,1,0,0,1,0]},indices:new Uint16Array([0,1,2,2,1,3])});
  this.sprites=glimpses.map(glimpse=>({position:glimpse.position,texture:this.textures.get(this.assets.resolve(`GFX/npc/glimpse${glimpse.skin+1}.png`,locale),2),source:glimpse}));
 }
 async prepareEnemies(locale:'en'|'ru',priority:Priority=2){
  this.locale=locale;
  if(!this.rig){
   const model=await this.model(this.assets.resolve('GFX/npc/mental.b3d',locale),priority);if(this.rig)return;
   this.rig=new MentalRig(model);
   this.rigBuffers=twgl.createBufferInfoFromArrays(this.gl,{position:{numComponents:3,data:this.rig.positions},texcoord:{numComponents:2,data:this.rig.uv},joints:{numComponents:4,data:this.rig.joints},weights:{numComponents:4,data:this.rig.weights},indices:new Uint16Array(this.rig.indices)});
  }
  for(const skin of enemySkins)this.skins.set(skin,this.textures.get(this.assets.resolve(`GFX/npc/${skin}.jpg`,locale),priority));
 }
 private extrasActive=true;
 /** Entry-room cubes keep their textures only while the player is near the entry. */
 setExtrasActive(active:boolean){if(active===this.extrasActive)return;this.extrasActive=active;for(const d of this.extras){const h=d.texture as TextureHandle;if(active)h.refs++;else this.textures.release(h);}}
 clearRun(){for(const i of [...this.instances.keys()])this.removeInstance(i);if(this.extrasActive)for(const d of this.extras)this.textures.release(d.texture as TextureHandle);this.extrasActive=true;this.extras=[];this.extraTriangles=[];this.sprites=[];this.palettes.clear();}
 dispose(){
  this.clearRun();this.textures.dispose();this.signs.dispose();
  const buffers=new Set<WebGLBuffer>();const collect=(info:any)=>{if(!info)return;for(const a of Object.values(info.attribs??{})as any[])buffers.add(a.buffer);if(info.indices)buffers.add(info.indices);};
  for(const model of this.models.values())for(const info of model.buffers.values())collect(info);
  collect(this.rigBuffers);collect(this.signCube);collect(this.sprite);
  for(const b of buffers)this.gl.deleteBuffer(b);this.gl.deleteProgram(this.program.program);this.gl.deleteProgram(this.skinProgram.program);
  this.models.clear();this.scriptMeshes.clear();this.scriptTriangles.clear();
 }
 get resourceCounts(){return {actorBuffers:this.rigBuffers?1:0,models:this.models.size,textures:this.textures.handles.size,sprites:this.sprites.length,draws:[...this.instances.values()].reduce((s,i)=>s+i.draws.length,0)+this.extras.length,instances:this.instances.size};}
 /** Original draw list order: floors by index, then the entry-room cubes. */
 get draws(){return [...[...this.instances.values()].sort((a,b)=>a.index-b.index).flatMap(i=>i.draws),...this.extras];}
 render(player:any,atmosphere:{ambient:number;fogNear:number;fogFar:number;ambientRGB?:number[]|null;fogColor?:number[];cameraFar?:number}={ambient:114,fogNear:1,fogFar:6.3}){
  const gl=this.gl;
  gl.viewport(0,0,gl.canvas.width,gl.canvas.height);gl.enable(gl.DEPTH_TEST);gl.frontFace(gl.CCW);gl.cullFace(gl.BACK);
  const fogColor=(atmosphere.fogColor??[0,0,0]).map(v=>Math.max(0,Math.min(255,v))/255),far=atmosphere.cameraFar??10;
  gl.clearColor(0,0,0,1);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
  const eye=toRender(player.eye),dir=localMove(player.viewYaw,0,-Math.sin(radians(player.viewPitch)),Math.cos(radians(player.viewPitch)));
  const target=toRender(player.eye.map((v:number,i:number)=>v+dir[i]));
  const view=m4.inverse(m4.lookAt(eye,target,toRender(localMove(player.viewYaw,Math.sin(radians(player.viewRoll)),Math.cos(radians(player.viewRoll))*Math.cos(radians(player.viewPitch)),Math.cos(radians(player.viewRoll))*Math.sin(radians(player.viewPitch))))));
  // Blitz camera.cpp: width=2*near/zoom (90 degrees across). Portrait screens keep 90 degrees vertically instead;
  // visibility queries still use the wider landscape rule, so nothing scripted moves while on screen.
  const aspect=gl.canvas.width/gl.canvas.height,fovY=aspect<1?2*Math.atan(1/player.feel.zoom):2*Math.atan(1/(aspect*player.feel.zoom)),projection=m4.perspective(fovY,aspect,.001,far);
  this.renderStats={drawn:0,culled:0};
  const clip=m4.multiply(projection,view),ambient=(atmosphere.ambientRGB??[atmosphere.ambient,atmosphere.ambient,atmosphere.ambient]).map(v=>Math.max(0,Math.min(255,v))/255);
  const frame={view,projection,ambient,fogRange:[atmosphere.fogNear,atmosphere.fogFar],fogColor};
  const near=(bounds:any)=>!bounds||bounds.min.reduce((sum:number,v:number,i:number)=>sum+Math.max(v-player.eye[i],0,player.eye[i]-bounds.max[i])**2,0)<=far*far;
  let program:twgl.ProgramInfo|null=null,lastBuffers:twgl.BufferInfo|null=null,blend:boolean|null=null,culling:boolean|null=null;
  const use=(p:twgl.ProgramInfo)=>{if(program===p)return;program=p;lastBuffers=null;gl.useProgram(p.program);twgl.setUniforms(p,frame);};
  const draw=(d:Draw,p=this.program,extra?:Record<string,unknown>)=>{
   this.renderStats.drawn++;use(p);
   const alpha=Boolean(d.alpha);if(blend!==alpha){blend=alpha;gl.depthMask(!alpha);if(alpha){gl.enable(gl.BLEND);gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);}else gl.disable(gl.BLEND);}
   const cull=Boolean(d.cull&&this.cull);if(culling!==cull){culling=cull;if(cull)gl.enable(gl.CULL_FACE);else gl.disable(gl.CULL_FACE);}
   if(lastBuffers!==d.buffers){lastBuffers=d.buffers;if(p===this.program){gl.disableVertexAttribArray(this.lightUVLocation);gl.vertexAttrib2f(this.lightUVLocation,0,0);}twgl.setBuffersAndAttributes(gl,p,d.buffers);}
   const color=d.texture?.color??null;
   twgl.setUniforms(p,{world:d.world,uvRect:d.uvRect??[0,0,1,1],fullBright:d.fullBright?1:0,lightmapped:d.lightmap?1:0,lightMap:d.lightmap?.color??color,tint:d.tint,noFog:d.noFog?1:0,textured:d.texture?1:0,colorMap:color,...extra});
   twgl.drawBufferInfo(gl,d.buffers);
  };
  for(const inst of this.instances.values())for(const d of inst.draws)if(near(d.bounds)&&boundsInClip(d.bounds!,clip))draw(d);else this.renderStats.culled++;
  for(const d of this.extras)if(near(d.bounds))draw(d);
  for(const sign of this.signs.draws(this.signCube??=twgl.primitives.createCubeBufferInfo(gl,2)))if(near(sign.bounds)&&boundsInClip(sign.bounds!,clip))draw(sign);
  for(const obj of this.objects){
   if(!obj.alive||obj.hidden)continue;
   if(obj.meshPath){for(const template of this.scriptMeshes.get(obj.meshPath)??[])draw({...template,world:m4.multiply(new Float32Array(renderMatrix(obj.matrix)),template.world)});continue;}
   draw({world:new Float32Array(renderMatrix(obj.matrix)),buffers:this.signCube!,texture:this.textures.get(this.assets.resolve(obj.texture,this.locale),0),tint:[...obj.tint.slice(0,3),obj.alpha],alpha:obj.alpha<1,uvRect:obj.uvRect});
  }
  if(this.rig&&this.rigBuffers)for(const enemy of this.enemies){
   if(!enemy.alive||Math.hypot(...enemy.modelPosition.map((v,i)=>v-player.eye[i]))>far+2)continue;
   let bones=this.palettes.get(enemy.frame);
   if(!bones){bones=new Float32Array(this.rig.pose(enemy.frame).palette.flat());if(this.palettes.size>64)this.palettes.clear();this.palettes.set(enemy.frame,bones);}
   const transform=new Transform();transform.position=enemy.modelPosition;transform.scale=[.15,.15,.15];transform.yaw=enemy.modelYaw;transform.roll=enemy.modelRoll;
   draw({world:new Float32Array(renderMatrix(transform.matrix)),buffers:this.rigBuffers,texture:this.skins.get(enemy.skin)??null,noFog:Boolean(enemy.fx&8),fullBright:Boolean(enemy.fx&1),
    tint:this.rig.scene.doc.materials?.[this.rig.primitive.material]?.pbrMetallicRoughness?.baseColorFactor??[1,1,1,1]},this.skinProgram,{bones});
  }
  const sprites=this.sprites.filter(s=>s.source.alive!==false&&Math.abs(s.position[1]-player.eye[1])<far&&Math.hypot(...s.position.map((v,i)=>v-player.eye[i]))<far)
   .sort((a,b)=>Math.hypot(...b.position.map((v,i)=>v-player.eye[i]))-Math.hypot(...a.position.map((v,i)=>v-player.eye[i])));
  const orientation=m4.inverse(view);
  for(const sprite of sprites){const world=m4.scale(orientation,[.3,.3,.3]);const position=toRender(sprite.position);world[12]=position[0];world[13]=position[1];world[14]=position[2];draw({world,buffers:this.sprite!,texture:sprite.texture,tint:[1,1,1,1],alpha:true});}
  gl.depthMask(true);gl.disable(gl.CULL_FACE);gl.disable(gl.BLEND);
 }
}
