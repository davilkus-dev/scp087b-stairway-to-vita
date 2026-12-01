import {toRender,localMove,radians} from '../game/math.ts';
export function distanceGain(distance:number,refDistance=1){return refDistance/Math.max(refDistance,distance);}
export function listenerPose(position:number[],yaw:number,pitch:number){
 const a=radians(pitch);return {position:toRender(position),forward:toRender(localMove(yaw,0,-Math.sin(a),Math.cos(a))),up:toRender(localMove(yaw,0,Math.cos(a),Math.sin(a)))};
}
