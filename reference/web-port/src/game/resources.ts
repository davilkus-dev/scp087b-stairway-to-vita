import {Transform,cubeTriangles,identity,point,type Mat} from './transform.ts';
export class ScriptObject extends Transform {
 alive=true;hidden=false;type=0;pickMode=0;obscurer=true;texture='GFX/brickwall.jpg';alpha=1;tint=[1,1,1,1];previous:Mat=identity();
 meshPath='';meshGeometry:number[][][]|null=null;
 uvRect=[0,0,1,1];
 readonly owner:number;readonly name:string;
 constructor(owner:number,name:string){super();this.owner=owner;this.name=name;}
 geometry(matrix:Mat){return this.meshPath?(this.meshGeometry??[]).map(t=>t.map(p=>point(matrix,p))):cubeTriangles(matrix);}
 get triangles(){return this.geometry(this.matrix);}
 get collisionTriangles(){return this.geometry(this.previous);}
 commit(){this.previous=this.matrix;}
 // Source finale carries the player explicitly, not through rigid-body friction.
 placePlayerAbove(player:{position:number[]},offset:number){player.position[1]=this.worldPosition[1]+offset;}
}
export class EventResources {
 meshGeometry:(path:string)=>number[][][]|undefined=()=>undefined;private objectDisposers=new Map<ScriptObject,()=>void>();
 objects:ScriptObject[]=[];private owned=new Map<number,Set<()=>void>>();shared=new Map<string,unknown>();
 own(owner:number,dispose:()=>void){let entries=this.owned.get(owner);if(!entries){entries=new Set();this.owned.set(owner,entries);}entries.add(dispose);return ()=>{if(entries!.delete(dispose))dispose();};}
 cube(owner:number,name:string,position=[0,0,0],scale=[1,1,1]){const obj=new ScriptObject(owner,name);obj.positionAt(position);obj.scale=[...scale];obj.commit();this.objects.push(obj);const dispose=this.own(owner,()=>{this.objectDisposers.delete(obj);obj.alive=false;const i=this.objects.indexOf(obj);if(i>=0)this.objects.splice(i,1);});this.objectDisposers.set(obj,dispose);return obj;}
 mesh(owner:number,name:string,path:string,position:number[],scale:number[]){const obj=this.cube(owner,name,position,scale);obj.meshPath=path;obj.meshGeometry=this.meshGeometry(path)??null;return obj;}
 free(obj:ScriptObject|undefined){if(obj)this.objectDisposers.get(obj)?.();}
 // Writes retain Basic's last-writer precedence. Cleanup never resurrects an older override.
 write<T>(name:string,value:T){this.shared.set(name,value);return value;}
 read<T>(name:string){return this.shared.get(name) as T|undefined;}
 release(owner:number){const entries=this.owned.get(owner);if(!entries)return;this.owned.delete(owner);for(const dispose of entries)dispose();}
 reset(){for(const owner of [...this.owned.keys()])this.release(owner);this.shared.clear();}
 commit(){for(const obj of this.objects)obj.commit();}
 get count(){return [...this.owned.values()].reduce((sum,set)=>sum+set.size,0);}
}
