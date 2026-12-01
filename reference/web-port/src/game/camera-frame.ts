import type {Player} from './player.ts';
import {multiply,rotation} from './transform.ts';
export type CameraPose={eye:number[];yaw:number;pitch:number;roll:number};
export function completeCameraPose(player:Player):CameraPose{return {eye:[...player.eye],yaw:player.viewYaw,pitch:player.viewPitch,roll:player.viewRoll};}
// Basic renders before MouseLook/final camera positioning. Current-tick roll
// and forced exhaustion positioning apply to last tick's camera transform.
export function drawCameraPose(previous:CameraPose,player:Player){return {eye:player.loweredCameraEye??previous.eye,viewYaw:previous.yaw,viewPitch:previous.pitch,viewRoll:previous.roll+player.feel.shakeZ,feel:{zoom:player.feel.zoom}};}
export function turnCameraPose(pose:CameraPose,turns:number[][]):CameraPose{
 let m=rotation(pose.pitch,pose.yaw,pose.roll);for(const [p,y,r]of turns)m=multiply(m,rotation(p,y,r));const d=180/Math.PI;
 return {eye:pose.eye,pitch:Math.asin(Math.max(-1,Math.min(1,-m[9])))*d,yaw:Math.atan2(-m[8],m[10])*d,roll:Math.atan2(m[1],m[5])*d};
}
