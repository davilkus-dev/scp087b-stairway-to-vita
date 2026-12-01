import * as twgl from 'twgl.js';
export class FeedbackRenderer {
 gamma=1;
 private scene!:twgl.FramebufferInfo;private history:twgl.FramebufferInfo[]=[];private width=0;private height=0;private current=0;private valid=false;
 private program:twgl.ProgramInfo;private quad:twgl.BufferInfo;
 constructor(private gl:WebGLRenderingContext){
  this.program=twgl.createProgramInfo(gl,[`attribute vec2 position;varying vec2 uv;void main(){uv=position*.5+.5;gl_Position=vec4(position,0.,1.);}`,`
   precision mediump float;varying vec2 uv;uniform sampler2D scene,history,vignette;uniform float power,aspect;
   void main(){vec2 v=(uv-.5)*(aspect>=1.?vec2(1.,1./(aspect*.8)):vec2(aspect*1.25,1.))+.5;vec3 fog=vec3(1.);
    if(v.x>=0.&&v.x<=1.&&v.y>=0.&&v.y<=1.)fog=texture2D(vignette,v).rgb;
    vec4 fresh=texture2D(scene,uv);fresh.rgb*=fog;gl_FragColor=vec4(mix(fresh.rgb,texture2D(history,uv).rgb,clamp(power,0.,1.)),1.);}`]);
  this.quad=twgl.createBufferInfoFromArrays(gl,{position:{numComponents:2,data:[-1,-1,1,-1,-1,1,1,1]}});
 }
 reset(){this.valid=false;}
 private resize(){
  const gl=this.gl;if(this.width===gl.canvas.width&&this.height===gl.canvas.height)return;
  for(const f of [this.scene,...this.history])if(f){gl.deleteFramebuffer(f.framebuffer);gl.deleteTexture(f.attachments[0] as WebGLTexture);if(f===this.scene)gl.deleteRenderbuffer(f.attachments[1] as WebGLRenderbuffer);}
  this.width=gl.canvas.width;this.height=gl.canvas.height;
  const color={format:gl.RGBA,type:gl.UNSIGNED_BYTE,min:gl.LINEAR,mag:gl.LINEAR,wrap:gl.CLAMP_TO_EDGE};
  this.scene=twgl.createFramebufferInfo(gl,[color,{format:gl.DEPTH_COMPONENT16}],this.width,this.height);
  this.history=[0,1].map(()=>twgl.createFramebufferInfo(gl,[color],this.width,this.height));
  for(const f of [this.scene,...this.history]){twgl.bindFramebufferInfo(gl,f);if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE)throw Error('Feedback framebuffer incomplete');gl.clearColor(0,0,0,1);gl.clear(gl.COLOR_BUFFER_BIT);}
  this.reset();this.current=0;
 }
 begin(){this.resize();twgl.bindFramebufferInfo(this.gl,this.scene);}
 end(vignette:WebGLTexture,power:number){
  const gl=this.gl,read=this.history[this.current],write=this.history[1-this.current];
  gl.disable(gl.DEPTH_TEST);gl.disable(gl.BLEND);twgl.bindFramebufferInfo(gl,write);gl.useProgram(this.program.program);
  twgl.setBuffersAndAttributes(gl,this.program,this.quad);
  twgl.setUniforms(this.program,{scene:this.scene.attachments[0],history:read.attachments[0],vignette,power:this.valid?power:0,aspect:this.width/this.height});
  twgl.drawBufferInfo(gl,this.quad,gl.TRIANGLE_STRIP);
  // Copy the completed composite to the display, without sampling its write target.
  twgl.bindFramebufferInfo(gl,null);gl.viewport(0,0,this.width,this.height);
  const source=write.attachments[0];
  // Same shader with white vignette disabled via aspect? Use a dedicated blit.
  if(!this.blit){this.blit=twgl.createProgramInfo(gl,[`attribute vec2 position;varying vec2 uv;void main(){uv=position*.5+.5;gl_Position=vec4(position,0.,1.);}`,`precision mediump float;varying vec2 uv;uniform sampler2D image;uniform float gamma;void main(){vec4 c=texture2D(image,uv);gl_FragColor=vec4(pow(max(c.rgb,vec3(0.)),vec3(1./gamma)),c.a);}`]);}
  gl.useProgram(this.blit.program);twgl.setBuffersAndAttributes(gl,this.blit,this.quad);twgl.setUniforms(this.blit,{image:source,gamma:this.gamma});twgl.drawBufferInfo(gl,this.quad,gl.TRIANGLE_STRIP);
  this.current=1-this.current;this.valid=true;
 }
 private blit:twgl.ProgramInfo|null=null;
}
