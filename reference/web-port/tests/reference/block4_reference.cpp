// Independent C++ transliteration of game.bb UpdateEnemies / Animate2 / Kill,
// and eager UpdateGlimpses expression. No port/runtime headers are included.
// g++ -std=c++17 -O0 block4_reference.cpp -o block4_reference
#include <cmath>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <algorithm>
struct RNG{int64_t state=42;int calls=0;int rand(int lo,int hi){state=state*48271%2147483647;calls++;return lo+int(float(((state&65535)+.5)/65536.0*(hi-lo+1)));}};
float anim(float current,int start,int quit,float speed){float n=std::fmod(current+speed,305.f);if(n<0)n+=305;if(n>quit)n=start;if(n<start)n=quit;return n;}
int main(){std::cout<<std::setprecision(10);RNG rng;
 float x=.5f,y=-1.3f+.2f,z=-.5f,yaw=0,modelYaw=0,step=0,yspeed=0,frame=0,blur=0,zoom=0;bool lastSeen=false;int lastX=0,lastZ=0;
 std::cout<<"{\"enemies\":[";
 for(int t=0;t<240;t++){
  float px=4.45f+float(t%20)*.01f,py=-1.28f,pz=-.5f+(t<100?0.f:1.f),camx=px,camy=py+.58f,camz=pz;
  float speed=t<80?.035f:t<120?0.f:t<160?.013f:t<200?.15f:-.01f;bool rotate=t%45<30,visible=!(t>=30&&t<60)&&!(t>=130&&t<145),ground=t<60||t>=70,ending=t>=180&&t<190,animation=t<220;
  int kill=t>=230?1:0,oldX=std::lrint(x),oldZ=std::lrint(z),sound=-1;
  step+=speed;if(step>=.7f&&kill==0){step-=.7f;sound=rng.rand(0,3);}
  float mx=x,my=y-.4f,mz=z;modelYaw=yaw;
  y+=1;py+=1;
  if(rotate)yaw=-std::atan2(double(camx-x),double(camz-z))*180/3.141592653589793;
  x=float(double(x)-std::sin(double(yaw)*3.141592653589793/180)*speed);z=float(double(z)+std::cos(double(yaw)*3.141592653589793/180)*speed);
  double distance=std::hypot(std::hypot(double(x)-px,double(y)-py),double(z)-pz);
  if(animation){if(distance>.8){if(speed>0)frame=anim(frame,0,14,10.f*speed);if(speed==0)frame=anim(frame,205,299,.08f);}else frame=anim(frame,32,44,.2f);}
  if(visible&&blur<160&&!ending){blur=std::min(std::max(5.-distance,0.)*80,160.);zoom=std::max(zoom+.1+40./std::max(200.,std::abs(double(zoom))),-400.);}
  if(!visible&&lastSeen){lastX=std::lrint(px);lastZ=std::lrint(pz);lastSeen=false;}else if(visible)lastSeen=true;
  y-=1;py-=1;if(ground)yspeed=0;else{yspeed-=.004f;y+=yspeed;}
  if(t)std::cout<<',';
  std::cout<<'['<<t<<','<<x<<','<<y<<','<<z<<','<<yaw<<','<<mx<<','<<my<<','<<mz<<','<<modelYaw<<','<<frame<<','<<step<<','<<yspeed<<','<<blur<<','<<zoom<<','<<lastSeen<<','<<lastX<<','<<lastZ<<','<<oldX<<','<<oldZ<<','<<sound<<','<<rng.state<<','<<rng.calls<<']';
 }
 std::cout<<"],\"death\":[";int timer=1;float gain=0,eyeY=0,pitch=0,roll=0;
 for(int t=0;t<240;t++){bool sound=timer==1;timer++;int r=255-timer,g=100-timer,b=100-timer;
  if(timer<90){eyeY=-1.28+.85-timer/100.;pitch=-timer;roll=-timer/2.f;gain=1.-(timer+1.)/90.;}
  if(timer>90){r=150-timer;g=b=0;if(timer>150)r=0;}
  if(t)std::cout<<',';std::cout<<'['<<timer<<','<<sound<<','<<r<<','<<g<<','<<b<<','<<eyeY<<','<<pitch<<','<<roll<<','<<gain<<','<<(timer>240)<<']';
 }
 std::cout<<"],\"glimpses\":[";bool comma=false;
 for(int seed: {1,2,42,12345})for(int mode=0;mode<7;mode++){
  RNG r;r.state=seed;bool alive=true;int soundCount=0;float distance=mode==0?3.f:mode==1?2.62f:2.3f;bool visible=mode!=3,inView=mode!=4;int floor=mode==5?11:mode==6?6:8;
  int tick=0;
  for(;tick<100&&alive;tick++){
   if(floor-1>9){alive=false;continue;}
   if(floor+1>=9){int roll=r.rand(0,15);bool disappear=(distance<2.4||(distance<2.65&&roll==1))&&visible;
    if(disappear){int soundRoll=r.rand(0,2);if(visible&&inView&&soundRoll==1)soundCount++;alive=false;}}
  }
  if(comma)std::cout<<',';comma=true;std::cout<<'['<<seed<<','<<mode<<','<<tick<<','<<alive<<','<<soundCount<<','<<r.state<<','<<r.calls<<']';
 }
 std::cout<<"]}\n";
}
