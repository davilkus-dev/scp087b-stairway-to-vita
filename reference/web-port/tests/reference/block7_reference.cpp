// Independent C++ source transliteration of Block 7's Basic case bodies.
// Explicit query/player inputs isolate handlers; common physics is Block 4's oracle.
// Compiler semantics: eager integer And, left-associative comparisons, nearest/even fields.
// g++ -std=c++17 -O0 block7_reference.cpp -o block7_reference
#include <iostream>
#include <iomanip>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
using V=std::array<float,3>;
struct Actor{int id,skin=0,fx=0;V p;float speed=0,yaw=0,frame=0;int rotate=1,lx=0,lz=0,seen=0;bool alive=true;};
struct Obj{int name;V p,s;float yaw=0;int mesh=0;};
struct State{
 int id,f,variant,seed,tick=0,t=1,kill=0,cur=0,red=0,serial=0,pf,revision=0;bool anim=true,deep=false,lower=false;V p,emitter={0,0,0};float gain=0,blur=0,playerYaw=-90,cameraX;bool vm=true,vc=true,view=true,held=false;int64_t rng;int calls=0;std::vector<Actor>a;std::vector<Obj>o;std::vector<int>sound;std::vector<float>turns;
 float y(){return 1-2*f;}float z(bool global=false){return f%2?(global?-.25f:-.5f):(global?-6.75f:-6.5f);}float sx(){return f%2?0:8;}float ex(){return f%2?8:0;}
 float next(){rng=rng*48271%2147483647;calls++;return ((rng&65535)+.5)/65536.;}
 int rand(int lo,int hi){return int(float(next()*(hi-lo+1)))+lo;}float rnd(float lo,float hi){return float(float(next()*(hi-lo))+lo);}
 Actor*actor(int h){for(auto &e:a)if(e.alive&&e.id==h)return &e;return nullptr;}
 Actor*create(float x,float yy,float zz,int skin=0,bool named=false){a.push_back({++serial,skin,0,{x,yy+.2f,zz}});if(named)red=serial;else cur=serial;return &a.back();}
 void remove(int h){if(auto e=actor(h))e->alive=false;if(cur==h)cur=0;if(red==h)red=0;}
 float dist(V v){float dx=v[0]-p[0],dy=v[1]-p[1],dz=v[2]-p[2];return std::sqrt(dx*dx+dy*dy+dz*dz);}float d(float x,float yy,float zz){return dist({x,yy,zz});}
 void emit(int s){sound.push_back(s);}void remember(Actor*e){e->lx=std::lrint(p[0]);e->lz=std::lrint(p[2]);}
 void turn(Actor*e,float threshold){e->rotate=0;e->yaw=std::atan2(-(double(e->lx)-e->p[0]),double(e->lz)-e->p[2])*180/3.141592653589793;float dx=e->lx-e->p[0],dz=e->lz-e->p[2];if(std::sqrt(dx*dx+dz*dz)<threshold)remember(e);}
 void lunge(Actor*e,float amount){float yaw=e->yaw*3.141592653589793/180;e->p[0]+=-std::sin(yaw)*amount;e->p[2]+=std::cos(yaw)*amount;}
 Obj*obj(int name){for(auto&b:o)if(b.name==name)return &b;return nullptr;}
 void disturb(){for(auto&v:p)v+=rnd(-.005,.005);for(int i=0;i<3;i++)turns.push_back(rnd(-1,1));}
 void update(){if(t<=0)return;auto e=actor(cur);
  if(id==43){if(t==1&&d(4,y(),-10)<2){anim=false;t++;emit(1);e=create(4.5,y()-.3f,-12);e->rotate=0;e->seen=1;}
   if(t>1&&t<300){t++;float shake=(300-t)/300.f;for(int i=0;i<3;i++)turns.push_back(rnd(-shake,shake));if(e){e->frame=std::fmod(e->frame+.018f,305.f);if(e->frame>94)e->frame=88;if(e->frame<88)e->frame=94;if(!vm)t=300;}}
   if(t==300){if(e){e->speed=.02f;e->rotate=1;}anim=true;t=400;o.push_back({1,{9,y()+.1f,-12.9f},{.1,.1,.1}});}
   if(t==400&&held){t=401;emit(2);emit(3);remove(cur);e=nullptr;}
   if(t>400&&t<460){t++;obj(1)->p[1]-=.003f;gain=(460-t)/60;}
   if(t==460){deep=true;lower=true;revision++;t=0;}
   e=actor(cur);if(t>1&&e){if(dist(e->p)<.7f)kill=1;if(vc)e->rotate=1;else turn(e,.1f);}
  }
  if(id==44||id==50){if(t==1&&pf==f){e=id==44?create(ex(),y()-.5f,z(true)):create(f%2?7.3f:.5f,y()-.5f,f%2?2.7f:-10.f);e->speed=id==44?.013f:0;remember(e);e->rotate=0;t=2;}
   if(t>1){if(id==50)anim=true;if(pf>f){remove(cur);t=0;}e=actor(cur);if(e){if(dist(e->p)<.7f)kill=1;if(vm){e->rotate=1;if(id==50){e->speed=.02f;if(t==2)emit(201+rand(0,2));t=3;}}else turn(e,.2f);}}
  }
  if(pf!=f||t<=0)return;
  e=actor(cur);
  if(id==49){if(t==2){anim=true;if(e&&dist(e->p)<.8f){remove(cur);t=0;emit(201+rand(0,2));}}else{float x=p[0],zz=p[2];bool trigger=f%2?x<2.8f&&x>2.2f&&zz>2.6f&&zz<2.9f:x<5.7f&&x>5&&zz>-10.2f&&zz<-9.6f;if(trigger){e=create(f%2?5.5f:2,y()-.5f,f%2?4.4f:-11.5f,1);e->speed=.05f;e->fx=8;t=2;}}}
  if(id==12||id==48){anim=false;if(t==1){e=id==12?create(sx()+(f%2?4.5f:-4.5f),y()-.5f,z()+(f%2?-3.2f:3.2f),1):create(f%2?3:5,y()-.5f,f%2?3.5f:-10.5f,1);e->fx=8;t=2;}
   else{t++;if(e){bool aligned=std::abs(cameraX-e->p[0])<.05f;int roll=rand(1,300);if(aligned&&roll==1){if(id==12&&t>3000){anim=true;lunge(e,.75f);e->speed=.02f;kill=1;}else if(id==12||t<3000){if(e->speed==0)emit(203);e->frame=0;lunge(e,id==12?1.75f:1.25f);t=3000;}}}if(t%610==5){emitter={sx()+(f%2?4.5f:-4.5f),y()-.5f,z()+(f%2?-3.2f:3.2f)};emit(4);}}
  }
  if(id==18||id==19){if(t==1){float x=sx()+(id==18?(f%2?1.5f:-1.5f):(f%2?-.5f:.5f));if(d(x,y()-.5f,z()+(f%2?5:-5))<.25f){e=create(x,y()-.5f,z()+(f%2?2:-2),1);e->speed=.01f;e->fx=8;t=2;emit(203);}}else if(e&&dist(e->p)<.8f)kill=1;}
  if(id==20){if(t==1){if(d(ex(),y(),z())<6){emitter={4,y()-3,z()};emit(1);t=51;}}else{t++;if(t<370)disturb();else t=0;}}
  if(id==52){if(t==1&&d(5,y(),-13)<1){t=2;e=create(-.5,y()-.5f,-11.5f,2);e->speed=.15f;e->rotate=0;e->yaw=180;e->fx=8;emit(206);}if(t>1){anim=true;t++;if(t>60){t=0;remove(cur);}}}
  if(id==51&&t==1){int offset=f%2?1:-1;if(d(4+offset,y(),z())<1.5f){playerYaw+=180;p[0]+=offset*.2f;p[2]+=2*(z()-p[2]);t=0;}}
  if(id==53){if(t==1&&d(ex(),y(),z())<4.5f){o.push_back({2,{ex(),y()-.95f,z()},{.001,.001,.001},270,1});t=2;emit(5);}if(t==2)obj(2)->p[0]+=.1f;}
  if(id==56){if(t==180){if(rand(0,4)==1)emit(6);else if(rand(0,4)==1){emit(7);t=1000;}else if(rand(0,4)==1)emit(8);else{emit(9);blur=200;}}if(t>=1000){disturb();if(t==1080)t=-1;}else if(t==180)t=-1;t++;}
  if(id==55){anim=true;if(t==90)emit(10);if(t==600)emit(11);if(t==1100)emit(12);auto pair=[&](){create(6.5,y()-.5f,-12.5f,1,true)->speed=.015f;create(7.5,y(),-3.5f)->speed=.015f;};
   if(d(6.4,p[1],-11.5)<2&&t<2000){pair();emit(201);t=4000;}if(t==2000){pair();emit(202);}if(t==2400){remove(cur);remove(red);t=-1;}auto r=actor(red);if(t>=2000&&t<4000&&r&&dist(r->p)<.9f)remove(red);for(int h:{cur,red})if(auto a=actor(h))if(dist(a->p)<.8f)kill=1;t++;
  }
 }
 void input(){pf=f;vm=tick%100<60;vc=tick%120<90;view=true;held=false;p={100,y(),z()};if(tick>=70&&tick<85)pf=f-1;
  if(id==43){p={4,y(),-10};vm=variant==0||tick<12;if(t==400&&tick>305)held=true;if(variant==1&&t==400)held=true;auto a=actor(cur);if(variant==2&&a&&tick>30)p={a->p[0]+.5f,a->p[1],a->p[2]};}
  if(id==44||id==50){auto a=actor(cur);if(a)p={a->p[0]+(variant&&tick>150?.5f:4.f),a->p[1],a->p[2]};else p={3.5f,y(),z()};if(tick>=440)pf=f+1;}
  if(id==49){auto a=actor(cur);if(a)p={a->p[0]+(variant?1.5f:.5f),a->p[1],a->p[2]};else if(tick>5)p=f%2?V{2.5f,y(),2.75f}:V{5.3f,y(),-9.9f};}
  if(id==12||id==48){auto a=actor(cur);cameraX=a?a->p[0]:0;if(variant&&tick<1200)cameraX+=1;}
  if(id==18||id==19){auto a=actor(cur);float x=sx()+(id==18?(f%2?1.5f:-1.5f):(f%2?-.5f:.5f));if(tick>5)p=a?V{a->p[0]+(variant?4.f:.5f),a->p[1],a->p[2]}:V{x,y()-.5f,z()+(f%2?5:-5)};}
  if(id==20&&tick>5)p={ex(),y(),z()};
  if(id==52&&tick>5)p={5,y(),-13};
  if(id==51&&tick>5)p={4+(f%2?1.f:-1.f),y(),z()+.4f};
  if(id==53&&tick>5)p={ex(),y(),z()};
  if(id==55){if(variant&&tick>10)p={6.4f,y(),-11.5f};auto a=actor(cur);if(variant&&tick>150&&a)p={a->p[0]+.5f,a->p[1],a->p[2]};}
 }
};
void actorJSON(Actor*a){if(!a){std::cout<<"null";return;}std::cout<<'['<<a->id<<','<<a->skin<<','<<a->fx;for(auto v:a->p)std::cout<<','<<v;std::cout<<','<<a->speed<<','<<a->yaw<<','<<a->rotate<<','<<a->frame<<','<<a->lx<<','<<a->lz<<','<<a->seen<<']';}
int main(){std::cout<<std::setprecision(10)<<'[';bool comma=false;
 for(int f:{10,11})for(int id:{43,44,50,49,12,48,18,19,20,52,51,53,56,55})for(int v=0;v<(id==43?3:id==56?16:2);v++){
  State s;s.f=f;s.id=id;s.variant=v;s.seed=id==56?v+1:42;s.rng=s.seed;s.a.reserve(100);s.cameraX=100;int count=id==12||id==48?4000:id==55?2600:650;
  if(comma)std::cout<<',';comma=true;std::cout<<"{\"id\":"<<id<<",\"floor\":"<<f<<",\"variant\":"<<v<<",\"seed\":"<<s.seed<<",\"rows\":[";
  for(int tick=0;tick<count;tick++){s.tick=tick;s.input();if(tick)std::cout<<',';std::cout<<"{\"input\":[";for(auto v:s.p)std::cout<<v<<',';std::cout<<s.pf<<','<<s.vm<<','<<s.vc<<','<<s.view<<','<<s.held<<','<<s.cameraX<<"],";s.sound.clear();s.turns.clear();s.update();
   std::cout<<"\"state\":["<<s.t<<','<<s.kill<<','<<s.anim<<','<<s.deep<<','<<s.lower<<','<<s.revision<<','<<s.rng<<','<<s.calls<<','<<s.gain<<','<<s.blur<<','<<s.playerYaw;for(auto v:s.p)std::cout<<','<<v;for(auto v:s.emitter)std::cout<<','<<v;std::cout<<"],\"current\":";actorJSON(s.actor(s.cur));std::cout<<",\"red\":";actorJSON(s.actor(s.red));std::cout<<",\"actors\":[";bool ac=false;for(auto&a:s.a)if(a.alive){if(ac)std::cout<<',';ac=true;actorJSON(&a);}std::cout<<"],\"objects\":[";
   for(size_t i=0;i<s.o.size();i++){if(i)std::cout<<',';auto&o=s.o[i];std::cout<<'['<<o.name;for(auto v:o.p)std::cout<<','<<v;for(auto v:o.s)std::cout<<','<<v;std::cout<<','<<o.yaw<<','<<o.mesh<<']';}std::cout<<"],\"sound\":[";for(size_t i=0;i<s.sound.size();i++){if(i)std::cout<<',';std::cout<<s.sound[i];}std::cout<<"],\"turns\":[";for(size_t i=0;i<s.turns.size();i++){if(i)std::cout<<',';std::cout<<s.turns[i];}std::cout<<"]}";
  }std::cout<<"]}";
 }std::cout<<"]\n";
}
