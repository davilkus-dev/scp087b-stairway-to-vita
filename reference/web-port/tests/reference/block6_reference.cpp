// Standalone source transliteration: game.bb Block 6 UpdateFloors handlers.
// Engine queries and player routes are recorded explicit inputs; common enemy
// physics/animation has its separate Block 4 native oracle and GPU regressions.
// g++ -std=c++17 -O0 block6_reference.cpp -o block6_reference
#include <iostream>
#include <iomanip>
#include <cmath>
#include <vector>
#include <array>
#include <algorithm>
#include <cstdint>
using V=std::array<float,3>;
struct Actor{int id,skin=0,fx=0;V p;float speed=0,yaw=0,frame=0;int rotate=1,lx=0,lz=0;bool alive=true;};
struct Obj{int name;V p,s;};
struct State{
 int id,f,variant,tick=0,t=1,foreign=0,kill=0,cur=0,red=0,serial=0,playing[2]={-1,-1};bool anim=true;float ambient=114,fog=6.3,gain=0,blur=0;V p;bool vis=true,view=true,held=false;int pf;std::vector<Actor>a;std::vector<Obj>o;std::vector<int>sound;std::vector<std::array<float,3>>channels;int64_t rng=42;int calls=0;
 float y(){return 1-2*f;}float gz(){return f%2?-.25f:-6.75f;}float cz(){return f%2?-.5f:-6.5f;}float sx(){return f%2?0:8;}float ex(){return f%2?8:0;}
 Actor*actor(int h){for(auto &v:a)if(v.id==h&&v.alive)return &v;return nullptr;}
 Actor*create(float x,float yy,float z,int skin=0,bool named=false){a.push_back({++serial,skin,0,{x,yy+.2f,z}});if(named)red=serial;else cur=serial;return &a.back();}
 void remove(int h){if(auto e=actor(h))e->alive=false;if(cur==h)cur=0;if(red==h)red=0;}
 Obj*obj(int n){for(auto &v:o)if(v.name==n)return &v;return nullptr;}
 float dist(Actor*e){auto v=e->p;float dx=v[0]-p[0],dy=v[1]-p[1],dz=v[2]-p[2];return std::sqrt(dx*dx+dy*dy+dz*dz);}
 float d(float x,float yy,float z){float dx=x-p[0],dy=yy-p[1],dz=z-p[2];return std::sqrt(dx*dx+dy*dy+dz*dz);}
 void emit(int code){sound.push_back(code);}void volume(float v){gain=v;}
 int rand3(){rng=rng*48271%2147483647;calls++;return int(float(((rng&65535)+.5)/65536.*3));}
 void audio(Actor*e){float dd=dist(e);if(dd<13&&pf<f+1){for(int k=0;k<2;k++)if(playing[k]<=tick){sound.push_back(500+k);playing[k]=tick+45;channels.push_back({float(k),-1,1});}channels.push_back({0,0,std::max(0.f,25/(dd*dd))});channels.push_back({1,0,std::max(.2f,.01f*dd*dd)});if(dd>8)channels.push_back({1,0,std::max(0.f,.01f*dd*dd-(dd/8-1))});}}
 void chaseLight(){if(t==130||t==260||t==380){fog=15;ambient=80;}else if(t==170||t==300){fog=2.8;ambient=30;}else if(t==450){fog=2.8;ambient=80;}}
 void global(){auto e=actor(cur);
  if(id>=34&&id<=37&&t>1){anim=true;t++;if(id==34)volume(.5);
   if(t>100&&e){if(id==34||id==37){if(dist(e)<1.4f)e->rotate=1;if(dist(e)<.8f){t=451;kill=1;e->speed=0;}}else if(dist(e)<.8f){t=451;kill=1;t--;}}
   if(e){if((id==34&&t==314)||(id==37&&t==254)||(id==35&&t==380)||(id==36&&t==300))e->rotate=1;
    if(id==35&&t==240)e->yaw=f%2?-90:90;if(id==35&&t==330)e->yaw=f%2?-180:0;if(id==36&&t==190)e->yaw=f%2?90:-90;if(id==36&&t==260)e->yaw=f%2?-180:0;}
   if(t==130)emit(201);
   if(t==100){if(id==34)e=create(ex(),y()-.5f,gz());if(id==35)e=create(sx()+(f%2?.2f:-.2f),y()-.5f,gz());if(id==36)e=create(sx()+(f%2?3.2f:-3.2f),y()-.8f,gz()+(f%2?2:-2));if(id==37)e=create(sx()+(f%2?.3f:-.3f),y()+1.2f,gz()+(f%2?-6:6));e->speed=.035f;e->rotate=0;e->yaw=id==34?(f%2?90:-90):id==35?(f%2?0:178):(f%2?0:180);if(dist(e)<2)e->rotate=1;}
   else{chaseLight();if(t==450){if(id==34)volume(1);remove(cur);t=0;}}
  }
  if((id==11||id==30)&&t>1){anim=true;if(id==11)t++;e=actor(red);if(e){
   if(vis&&(id==30||t>150)){if(view){e->speed=0;if(id==30){float n=std::fmod(e->frame+.05f,305.f);if(n>250)n=206;if(n<206)n=250;e->frame=n;}if((id==11&&t<10000)||(id==30&&t==2)){emit(203);t=id==11?10001:3;}}else e->speed=.05f;
    if(dist(e)<.8f){kill=1;t=0;}if(dist(e)<(id==11?2.3f:1.9f))e->speed=.1f;
   }else e->speed=0;audio(e);if(pf>f){remove(red);t=0;}
  }}
  if(id==22){e=actor(cur);if(t>1&&e){if(dist(e)<.7f)kill=1;if(vis)e->rotate=1;else{e->rotate=0;e->yaw=std::atan2(-(double(e->lx)-e->p[0]),double(e->lz)-e->p[2])*180/3.141592653589793;float dx=e->lx-e->p[0],dz=e->lz-e->p[2];if(std::sqrt(dx*dx+dz*dz)<.1f){e->lx=std::lrint(p[0]);e->lz=std::lrint(p[2]);}}}
   if(t>0&&pf>f){remove(cur);t=0;}e=actor(cur);if(t==2&&e&&dist(e)<2){if(pf==f)t++;else foreign++;}if(t==3){emit(204);emit(600);}if(t>2&&t<399){if(pf==f)t++;else foreign++;}
  }
  if(id==54&&t>0&&pf==f){t++;if(t==180){e=create(f%2?.5f:7.5f,y()-1,f%2?3.5f:-10.5f);e->speed=.013f;emit(202);if(dist(e)>3)e->speed=.02f;}if(t==350){remove(cur);t=0;}}
 }
 void current(){if(t<=0||pf!=f)return;Actor*e=actor(cur);
  if(id==34||id==37){if(t==1&&d(3,y(),cz())<1){emit(202);emit(102);t=2;ambient=30;}}
  if(id==35||id==36){if(t==1&&(d(sx(),y(),cz()-5)<1||d(sx(),y(),cz()+5)<1)){emit(202);emit(102);t=2;ambient=30;}}
  if(id==11&&t==1){e=create(sx()+(f%2?1.8f:-1.8f),y()-.5f,cz()+(f%2?6:-6),1,true);e->fx=8;t=2;}
  if(id==30){if(t==1){e=create(f%2?5.5f:2.5f,y()-.5f,f%2?5.55f:-12.5f,1,true);e->fx=8;o.push_back({1,{f%2?8.f:0.f,y(),f%2?2.f:-9.f},{1,1,1}});o.push_back({2,{f%2?5.2f:2.5f,y()+.3f,f%2?7.9f:-14.9f},{.1,.1,.1}});t=2;}
   if(t==3&&held){emit(600);t=4;}if(t>3&&t<62){obj(2)->p[2]+=f%2?.002f:-.002f;t++;}if(t==62){emit(302);emit(310);t=100;}if(t>=100&&t<=200){obj(1)->p[1]+=.016f;t++;}
  }
  if(id==22){anim=true;if(t>2&&t<70&&obj(3))obj(3)->p[1]-=.015f;
   if(t==1){float x=sx()+(f%2?.5f:-.5f);o.push_back({3,{x,y()-.5f,cz()+(f%2?1.6f:-1.6f)},{.5,.5,.1}});create(x,y()-.5f,cz()+(f%2?2:-2));t=2;}else if(t==70&&e)e->speed=.022f;
  }
  if(id==23){anim=true;if(t==1&&(d(sx()-6,y()-.5f,cz()-2)<2||d(sx()+6,y()-.5f,cz()+2)<2)){e=create(sx()+(f%2?2.5f:-2.5f),y()-.5f,cz()+(f%2?3:-3),1);e->fx=8;emit(601);t=50;}if(t>1){t++;blur=std::min(220,t);if(e){if(dist(e)<.8f)kill=1;if(view&&vis)e->speed=.3f;}}if(t==600){remove(cur);t=0;}}
  if(id==24){anim=true;if(t==1&&d(4,y(),cz())<2){e=create(ex(),y()-.5f,cz(),1);e->speed=.1f;e->fx=8;emit(201+rand3());t=2;}if(t==2&&e&&dist(e)<.8f){remove(cur);t=0;}}
 }
 void input(){pf=f;vis=tick%140<100;view=tick%100<50;held=id==30&&tick>=20;p={100,y(),cz()};if(tick<5)return;
  if(tick>=60&&tick<81)pf=f-1;
  if(id>=34&&id<=37){if(t==1)p=id==34||id==37?V{3,y(),cz()}:V{sx(),y(),cz()-5};auto e=actor(cur);if(e&&((variant==1&&tick>=150)||(variant==2&&t==99)))p={e->p[0]+.5f,e->p[1],e->p[2]};if(variant==2&&t==99)p={ex(),y()-.3f,gz()};}
  if(id==11||id==30){auto e=actor(red);float dd=tick%160<80?4.f:9.f;if(variant==1&&tick>=200){dd=.5;vis=true;view=true;}if(e)p={e->p[0]+dd,e->p[1],e->p[2]};else p={4,y(),cz()};if(variant!=1&&tick>=440)pf=f+1;}
  if(id==22){auto e=actor(cur);if(e)p={e->p[0]+(variant==1&&tick>=150?.5f:1.5f),e->p[1],e->p[2]};else p={4,y(),cz()};if(tick>=200&&tick<211)pf=f-1;if(tick>=440)pf=f+1;}
  if(id==23){auto e=actor(cur);p=e?V{e->p[0]+(variant==1&&tick>=150?.5f:4.f),e->p[1],e->p[2]}:V{sx()-6,y()-.5f,cz()-2};}
  if(id==24){auto e=actor(cur);p=e?V{e->p[0]+(variant==1&&tick>=150?.5f:4.f),e->p[1],e->p[2]}:V{4,y(),cz()};}
  if(id==54){if(variant==1)p={f%2?.5f:7.5f,y()-.8f,f%2?3.5f:-10.5f};}
 }
};
void actorJSON(Actor*a){if(!a){std::cout<<"null";return;}std::cout<<'['<<a->id<<','<<a->skin<<','<<a->fx<<','<<a->p[0]<<','<<a->p[1]<<','<<a->p[2]<<','<<a->speed<<','<<a->yaw<<','<<a->rotate<<','<<a->frame<<','<<a->lx<<','<<a->lz<<']';}
int main(){std::cout<<std::setprecision(10)<<'[';bool comma=false;
 for(int floor:{10,11})for(int id:{34,35,36,37,11,30,22,23,24,54})for(int v=0;v<(id>=34&&id<=37?3:2);v++){
  State s;s.id=id;s.f=floor;s.variant=v;int count=id==23?660:560;if(comma)std::cout<<',';comma=true;std::cout<<"{\"id\":"<<id<<",\"floor\":"<<floor<<",\"variant\":"<<v<<",\"rows\":[";
  for(int tick=0;tick<count;tick++){s.tick=tick;s.input();if(tick)std::cout<<',';std::cout<<"{\"input\":["<<s.p[0]<<','<<s.p[1]<<','<<s.p[2]<<','<<s.pf<<','<<s.vis<<','<<s.view<<','<<s.held<<','<<(s.playing[0]>tick)<<','<<(s.playing[1]>tick)<<"],";
   s.sound.clear();s.channels.clear();if(s.t>0)s.global();s.current();std::cout<<"\"state\":["<<s.t<<','<<s.foreign<<','<<s.kill<<','<<s.ambient<<','<<s.fog<<','<<s.gain<<','<<s.anim<<','<<s.rng<<','<<s.calls<<"],\"current\":";actorJSON(s.actor(s.cur));std::cout<<",\"red\":";actorJSON(s.actor(s.red));std::cout<<",\"actors\":[";bool ac=false;for(auto&a:s.a)if(a.alive){if(ac)std::cout<<',';ac=true;actorJSON(&a);}std::cout<<"],\"objects\":[";for(size_t i=0;i<s.o.size();i++){if(i)std::cout<<',';auto&o=s.o[i];std::cout<<'['<<o.name<<','<<o.p[0]<<','<<o.p[1]<<','<<o.p[2]<<','<<o.s[0]<<','<<o.s[1]<<','<<o.s[2]<<']';}std::cout<<"],\"sound\":[";for(size_t i=0;i<s.sound.size();i++){if(i)std::cout<<',';std::cout<<s.sound[i];}std::cout<<"],\"channels\":[";for(size_t i=0;i<s.channels.size();i++){if(i)std::cout<<',';auto a=s.channels[i];std::cout<<'['<<a[0]<<','<<a[1]<<','<<a[2]<<']';}std::cout<<"],\"blur\":"<<s.blur<<'}';
  }std::cout<<"]}";
 }std::cout<<"]\n";
}
