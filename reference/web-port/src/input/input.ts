import {TVRemote} from './tv-remote.ts';
export type InputMode = 'keyboard' | 'touch' | 'gamepad';
export class InputSystem {
  readonly remote=new TVRemote();onDisconnect=()=>{};
  mode: InputMode;
  lookJoystick=false;private lookStick={x:0,y:0};
  deadzone=.18;haptics=true;
  keys = new Set<string>();
  mouseButtons = new Set<number>();
  move = { x: 0, y: 0 };
  look = { x: 0, y: 0 };
  action = false;
  sprint=false;private touchSprint=false;private pauseRequested=false;
  lookRate = {x:0,y:0};
  private touchMove = { x: 0, y: 0 };
  private touchAction = false;
  private ignorePointerDelta=false;
  private touchPointer = -1;
  private lastPadButtons = new Map<number, boolean[]>();
  private lastPadActive = new Map<number, boolean>();
  private activePad = -1;
  private controllerWake = false;
  private lastRumble=-Infinity;
  paused = false;
  private resetLookTouch = () => {};
  constructor(private canvas: HTMLCanvasElement, private mobile: boolean,readonly tv=false) {
    this.mode = mobile ? 'touch' : 'keyboard';
    const controls = document.querySelector<HTMLElement>('#touch-controls')!;
    const setMode = (mode: InputMode) => {
      if (mode !== this.mode) this.clear();
      this.mode = mode; controls.hidden = !mobile || mode !== 'touch';
    };
    this.setMode = setMode; setMode(this.mode);
    window.addEventListener('keydown', e => {
      if(tv&&['Enter','ArrowUp','ArrowDown','ArrowLeft','ArrowRight'].includes(e.code)&&!this.paused){e.preventDefault();setMode('keyboard');this.remote.key(e.code,true,performance.now(),e.repeat);return;}
      if(e.code==='Tab'){e.preventDefault();if(!e.repeat&&!this.paused)this.pauseRequested=true;return;}
      if(e.code==='Escape'){if(!e.repeat)this.pauseRequested=true;return;}
      if (this.paused) return;
      setMode('keyboard'); this.keys.add(e.code);
      if (['Space','ArrowUp','ArrowDown','ArrowLeft','ArrowRight'].includes(e.code)) e.preventDefault();
    });
    window.addEventListener('keyup', e => {this.keys.delete(e.code);if(tv)this.remote.key(e.code,false,performance.now());});
    window.addEventListener('resize',()=>this.clear());
    window.addEventListener('orientationchange',()=>this.clear());
    canvas.addEventListener('pointerdown', e => {
      if (this.paused) return;
      canvas.focus();
      if (e.pointerType === 'touch') { setMode('touch'); return; }
      setMode('keyboard'); this.mouseButtons.add(e.button);
      if (document.pointerLockElement !== canvas) {this.ignorePointerDelta=true;void Promise.resolve(canvas.requestPointerLock?.()).catch(()=>{});}
    });
    window.addEventListener('pointerup', e => this.mouseButtons.delete(e.button));
    window.addEventListener('mousemove', e => {
      if (!this.paused && document.pointerLockElement === canvas) {
        if(this.ignorePointerDelta){this.ignorePointerDelta=false;return;}
        this.look.x += e.movementX; this.look.y += e.movementY;
      }
    });
    window.addEventListener('blur', () => this.clear());
    window.addEventListener('gamepaddisconnected', e => {
      this.lastPadButtons.delete(e.gamepad.index); this.lastPadActive.delete(e.gamepad.index);
      if (this.activePad === e.gamepad.index) {
        this.clear(); this.activePad = -1;this.onDisconnect();
        setMode(mobile ? 'touch' : 'keyboard');
      }
    });
    const stick = document.querySelector<HTMLElement>('#stick')!;
    const knob = stick.querySelector<HTMLElement>('span')!;
    const updateStick = (e: PointerEvent) => {
      const b = stick.getBoundingClientRect();
      let x = (e.clientX - b.left - b.width / 2) / (b.width / 2);
      let y = (e.clientY - b.top - b.height / 2) / (b.height / 2);
      const len = Math.max(1, Math.hypot(x,y)); x /= len; y /= len;
      this.touchMove = {x,y}; knob.style.transform = `translate(${x*38}px,${y*38}px)`;
    };
    stick.addEventListener('pointerdown', e => {
      if (this.paused || this.touchPointer !== -1) return;
      setMode('touch'); this.touchPointer = e.pointerId; stick.setPointerCapture(e.pointerId); updateStick(e);
    });
    stick.addEventListener('pointermove', e => { if (e.pointerId === this.touchPointer) updateStick(e); });
    const release = (e: PointerEvent) => {
      if (e.pointerId !== this.touchPointer) return;
      this.touchPointer = -1; this.touchMove = {x:0,y:0}; knob.style.transform = '';
    };
    for (const event of ['pointerup','pointercancel','lostpointercapture']) stick.addEventListener(event, release as EventListener);
    const look = document.querySelector<HTMLElement>('#look')!;
    let lookPointer = -1, lx = 0, ly = 0;
    this.resetLookTouch = () => { lookPointer = -1;this.lookStick={x:0,y:0};actionPointer=-1;sprintPointer=-1; }; 
    look.addEventListener('pointerdown', e => {
      if (this.paused || lookPointer !== -1) return;
      setMode('touch'); lookPointer = e.pointerId; lx = e.clientX; ly = e.clientY; look.setPointerCapture(e.pointerId);
    });
    look.addEventListener('pointermove', e => {
      if (e.pointerId !== lookPointer || this.paused) return;
      if(this.lookJoystick){const x=(e.clientX-lx)/70,y=(e.clientY-ly)/70,len=Math.max(1,Math.hypot(x,y));this.lookStick={x:x/len,y:y/len};return;}
      this.look.x += e.clientX-lx; this.look.y += e.clientY-ly; lx=e.clientX; ly=e.clientY;
    });
    for (const event of ['pointerup','pointercancel','lostpointercapture']) look.addEventListener(event, ((e:PointerEvent) => {if(e.pointerId===lookPointer){lookPointer = -1;this.lookStick={x:0,y:0};}})as EventListener);
    let actionPointer=-1,sprintPointer=-1;
    const action = document.querySelector<HTMLElement>('#action')!;
    action.addEventListener('pointerdown', e => {
      if (this.paused||actionPointer!==-1) return;
      actionPointer=e.pointerId;setMode('touch'); this.touchAction=true; action.setPointerCapture(e.pointerId);
    });
    for (const event of ['pointerup','pointercancel','lostpointercapture']) action.addEventListener(event, ((e:PointerEvent) => {if(e.pointerId===actionPointer){actionPointer=-1;this.touchAction=false;}})as EventListener);
    const sprint=document.querySelector<HTMLElement>('#sprint')!;
    sprint.addEventListener('pointerdown',e=>{if(this.paused||sprintPointer!==-1)return;sprintPointer=e.pointerId;setMode('touch');this.touchSprint=true;sprint.setPointerCapture(e.pointerId);});
    for(const event of ['pointerup','pointercancel','lostpointercapture'])sprint.addEventListener(event,((e:PointerEvent)=>{if(e.pointerId===sprintPointer){sprintPointer=-1;this.touchSprint=false;}})as EventListener);
    document.querySelector('#pause')!.addEventListener('pointerdown',()=>{this.pauseRequested=true;});
    canvas.addEventListener('contextmenu', e => e.preventDefault());
  }
  private setMode: (mode: InputMode) => void;
  clear() {
    this.remote.clear();this.cancelHaptics();this.resetLookTouch();
    this.keys.clear(); this.mouseButtons.clear(); this.touchMove={x:0,y:0};
    this.move={x:0,y:0}; this.look={x:0,y:0}; this.action=false; this.touchAction=false;this.sprint=false;this.touchSprint=false;this.lookRate={x:0,y:0};
    this.touchPointer=-1;
    document.querySelector<HTMLElement>('#stick span')!.style.transform='';
  }
  setPaused(value: boolean) { this.paused=value; if (value) this.clear(); }
  poll() {
    let pads: (Gamepad|null)[]=[];
    try {pads=Array.from(navigator.getGamepads?.()??[]);}catch{}
    this.lookRate={x:0,y:0};
    let selected: Gamepad | null = null;
    for (const pad of pads) {
      if (!pad || pad.mapping !== 'standard') continue;
      const buttons = pad.buttons.map(b => b.pressed);
      const previous = this.lastPadButtons.get(pad.index) ?? [];
      const known=this.lastPadButtons.has(pad.index);
      if(known&&buttons[9]&&!previous[9])this.pauseRequested=true;
      const active = pad.axes.some(a => Math.abs(a)>this.deadzone);
      const fresh = buttons.some((b,i)=>b && !previous[i]) || (active && !this.lastPadActive.get(pad.index));
      if (known&&fresh) { this.setMode('gamepad'); this.activePad=pad.index; this.controllerWake=true; }
      this.lastPadButtons.set(pad.index,buttons); this.lastPadActive.set(pad.index,active);
      if (pad.index===this.activePad) selected=pad;
    }
    if(this.activePad>=0&&!selected){this.clear();this.activePad=-1;this.onDisconnect();}
    if(this.paused)return;
    if (this.mode==='gamepad' && selected) {
      const dead=(v:number)=>Math.abs(v)<this.deadzone?0:Math.sign(v)*(Math.abs(v)-this.deadzone)/(1-this.deadzone);
      this.move={x:dead(selected.axes[0]??0),y:dead(selected.axes[1]??0)};
      this.lookRate={x:dead(selected.axes[2]??0),y:dead(selected.axes[3]??0)};
      this.action=Boolean(selected.buttons[0]?.pressed||selected.buttons[7]?.pressed);this.sprint=selected.buttons[4]?.pressed??false;
    } else if(this.tv&&this.mode==='keyboard'){const c=this.remote.sample(performance.now());this.move={x:0,y:-c.forward};this.lookRate={x:c.x,y:c.y};this.action=c.action;this.sprint=c.sprint;
    } else if (this.mode==='touch') { this.move={...this.touchMove};if(this.lookJoystick)this.lookRate={...this.lookStick}; this.action=this.touchAction;this.sprint=this.touchSprint; }
    else { this.move={x:Number(this.keys.has('KeyD')||this.keys.has('ArrowRight'))-Number(this.keys.has('KeyA')||this.keys.has('ArrowLeft')),y:Number(this.keys.has('KeyS')||this.keys.has('ArrowDown'))-Number(this.keys.has('KeyW')||this.keys.has('ArrowUp'))}; this.action=this.mouseButtons.has(0);this.sprint=this.keys.has('ShiftLeft'); }
  }
  consumePause(){const value=this.pauseRequested;this.pauseRequested=false;return value;}
  consumeControllerWake() { const value=this.controllerWake; this.controllerWake=false; return value; }
  cancelHaptics(){try{navigator.vibrate?.(0);const pad=navigator.getGamepads?.()[this.activePad];void (pad as any)?.vibrationActuator?.reset?.()?.catch?.(()=>{});}catch{}}
  rumble(duration=100,strength=.4){if(!this.haptics||this.paused)return;const now=performance.now();if(now-this.lastRumble<2000)return;this.lastRumble=now;
    try{if(this.mode==='gamepad'){const pad=navigator.getGamepads?.()[this.activePad],actuator=(pad as any)?.vibrationActuator;if(actuator?.playEffect)void actuator.playEffect('dual-rumble',{duration,startDelay:0,weakMagnitude:strength,strongMagnitude:strength}).catch(()=>{});}
      else if(this.mode==='touch')navigator.vibrate?.(duration);}catch{}
  }
  endFrame() { this.look={x:0,y:0}; }
}
