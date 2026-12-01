/** GPU capabilities shared with the transcoder worker. */
export type Caps={astc:boolean;bptc:boolean;s3tc:boolean;etc:boolean;etc1:boolean;pvrtc:boolean};
export type Level={width:number;height:number;data:Uint8Array|Uint16Array};
export type Transcoded={glFormat:number;glType:number;compressed:boolean;levels:Level[]};
// Basis transcoder_texture_format values and their WebGL upload tokens.
const ETC1=0,ETC2=1,BC1=2,BC3=3,BC7=6,PVRTC_RGB=8,PVRTC_RGBA=9,ASTC=10,RGB565=14,RGBA4444=16;
const GL={[ETC1]:0x9274,[ETC2]:0x9278,[BC1]:0x83f0,[BC3]:0x83f3,[BC7]:0x8e8c,[PVRTC_RGB]:0x8c00,[PVRTC_RGBA]:0x8c02,[ASTC]:0x93b0} as Record<number,number>;
export function chooseFormat(caps:Caps,alpha:boolean,uastc:boolean,width:number,height:number){
  const pvrtc=caps.pvrtc&&width===height&&!(width&(width-1));
  // ETC1S transcodes losslessly to ETC1/ETC2 at half of ASTC's memory; UASTC is exact in ASTC/BC7.
  const order=uastc
    ?[[caps.astc,ASTC],[caps.bptc,BC7],[caps.s3tc,alpha?BC3:BC1],[caps.etc,alpha?ETC2:ETC1],[!alpha&&caps.etc1,ETC1],[pvrtc,alpha?PVRTC_RGBA:PVRTC_RGB]]
    :[[caps.etc,alpha?ETC2:ETC1],[!alpha&&caps.etc1,ETC1],[caps.s3tc,alpha?BC3:BC1],[caps.astc,ASTC],[caps.bptc,BC7],[pvrtc,alpha?PVRTC_RGBA:PVRTC_RGB]];
  for(const [ok,format]of order)if(ok){
    // WEBGL_compressed_texture_etc1 has its own token; ETC1 blocks are also valid ETC2 RGB8.
    const gl=format===ETC1&&!caps.etc?0x8d64:GL[format as number];
    return {basis:format as number,glFormat:gl,glType:0,compressed:true};
  }
  return alpha?{basis:RGBA4444,glFormat:0x1908,glType:0x8033,compressed:false}:{basis:RGB565,glFormat:0x1907,glType:0x8363,compressed:false};
}
export function transcodeKTX2(BASIS:any,bytes:Uint8Array,caps:Caps):Transcoded{
  const file=new BASIS.KTX2File(bytes);
  try{
    if(!file.isValid())throw Error('Invalid KTX2');
    const width=file.getWidth(),height=file.getHeight(),f=chooseFormat(caps,Boolean(file.getHasAlpha()),Boolean(file.isUASTC()),width,height);
    if(!file.startTranscoding())throw Error('KTX2 transcoding failed to start');
    const levels:Level[]=[];
    for(let level=0;level<file.getLevels();level++){
      const info=file.getImageLevelInfo(level,0,0),size=file.getImageTranscodedSizeInBytes(level,0,0,f.basis),out=new Uint8Array(size);
      if(!file.transcodeImage(out,level,0,0,f.basis,0,-1,-1))throw Error('KTX2 level transcoding failed');
      levels.push({width:info.origWidth,height:info.origHeight,data:f.compressed?out:new Uint16Array(out.buffer)});
    }
    return {glFormat:f.glFormat,glType:f.glType,compressed:f.compressed,levels};
  }finally{file.close();file.delete();}
}
export async function loadBasis(wasmUrl:string){
  const {default:BASIS}=await import('../vendor/basis/basis_transcoder.js');
  const module=await (BASIS as any)({locateFile:()=>wasmUrl});module.initializeBasis();return module;
}
