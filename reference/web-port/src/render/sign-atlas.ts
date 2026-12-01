import * as twgl from 'twgl.js';
import type {Assets} from '../assets/assets';
const CELL=512;
type Sign={index:number;text:string;position:number[]};
/** Floor-number signs at the original 512 px per sign, kept only for the nearest floors.
 * Each sign is drawn exactly like game.bb: sign.jpg, then the number in black pretext 128 px. */
export class SignRing {
 private texture:WebGLTexture;private slots:(number|null)[];private signs=new Map<number,Sign>();private canvas=document.createElement('canvas');private ctx:CanvasRenderingContext2D;
 private background:HTMLImageElement|null=null;private loading:Promise<void>|null=null;private dirty=false;readonly columns=2;readonly rows:number;locale:'en'|'ru'='en';
 constructor(private gl:WebGLRenderingContext,private assets:Assets,count:number){
  this.slots=Array(count).fill(null);this.rows=Math.ceil(count/this.columns);
  this.canvas.width=this.canvas.height=CELL;this.ctx=this.canvas.getContext('2d')!;
  this.texture=twgl.createTexture(gl,{width:this.columns*CELL,height:this.rows*CELL,min:gl.LINEAR_MIPMAP_LINEAR,mag:gl.LINEAR,wrap:gl.CLAMP_TO_EDGE,auto:false,src:new Uint8Array(this.columns*CELL*this.rows*CELL*4)});
  gl.bindTexture(gl.TEXTURE_2D,this.texture);gl.generateMipmap(gl.TEXTURE_2D);
 }
 get size(){return this.columns*CELL;}
 reset(rooms:{index:number;sign:string|null;signPosition?:number[]|null}[]){
  this.signs.clear();this.slots.fill(null);
  for(const r of rooms)if(r.sign!==null&&r.signPosition)this.signs.set(r.index,{index:r.index,text:r.sign,position:r.signPosition});
 }
 release(index:number){const i=this.slots.indexOf(index);if(i>=0)this.slots[i]=null;}
 private prepare(){
  return this.loading??=(async()=>{
   const face=new FontFace('SCPPretext',`url(${this.assets.url(this.assets.manifest.fonts.pretext.url)})`);await face.load();document.fonts.add(face);
   const bg=new Image();bg.src=this.assets.image('GFX/sign.jpg',this.locale);await bg.decode();this.background=bg;
  })();
 }
 /** Assign the nearest signs to slots; draws at most one new sign per call so a frame never stalls. */
 update(eyeY:number,resident:(index:number)=>boolean){
  if(!this.background){void this.prepare().catch(e=>console.warn('Sign art unavailable',e));return;}
  const wanted=[...this.signs.values()].filter(s=>resident(s.index)).sort((a,b)=>Math.abs(a.position[1]-eyeY)-Math.abs(b.position[1]-eyeY)).slice(0,this.slots.length).map(s=>s.index);
  for(let i=0;i<this.slots.length;i++)if(this.slots[i]!==null&&!wanted.includes(this.slots[i]!))this.slots[i]=null;
  const missing=wanted.find(index=>!this.slots.includes(index));
  if(missing!==undefined){const slot=this.slots.indexOf(null);this.slots[slot]=missing;this.paint(slot,this.signs.get(missing)!.text);}
  if(this.dirty){const gl=this.gl;gl.bindTexture(gl.TEXTURE_2D,this.texture);gl.generateMipmap(gl.TEXTURE_2D);this.dirty=false;}
 }
 private paint(slot:number,text:string){
  const c=this.ctx;c.clearRect(0,0,CELL,CELL);c.drawImage(this.background!,0,0,CELL,CELL);c.fillStyle='#000';c.font='128px SCPPretext';c.textAlign='center';c.textBaseline='middle';c.fillText(text,CELL/2,CELL/2);
  const gl=this.gl;gl.bindTexture(gl.TEXTURE_2D,this.texture);gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL,false);
  gl.texSubImage2D(gl.TEXTURE_2D,0,(slot%this.columns)*CELL,Math.floor(slot/this.columns)*CELL,gl.RGBA,gl.UNSIGNED_BYTE,this.canvas);this.dirty=true;
 }
 draws(cube:twgl.BufferInfo){
  const w=this.columns*CELL,h=this.rows*CELL,out=[];
  for(let slot=0;slot<this.slots.length;slot++){
   const index=this.slots[slot];if(index===null)continue;const s=this.signs.get(index)!,world=twgl.m4.scaling([.25,.25,.25]);world[12]=s.position[0];world[13]=s.position[1];world[14]=-s.position[2];
   const x=(slot%this.columns)*CELL,y=Math.floor(slot/this.columns)*CELL;
   out.push({buffers:cube,world,texture:{color:this.texture},tint:[1,1,1,1],uvRect:[(x+2)/w,(y+2)/h,(CELL-4)/w,(CELL-4)/h],bounds:{min:s.position.map(v=>v-.25),max:s.position.map(v=>v+.25)}});
  }
  return out;
 }
 dispose(){this.gl.deleteTexture(this.texture);}
}
