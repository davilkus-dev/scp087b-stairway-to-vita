// Independent transliteration of game.bb's ten Block 8 case bodies.
// Common actor physics/query results are explicit inputs (Block 4 has its own oracle).
// g++ -std=c++17 -O0 block8_reference.cpp -o block8_reference
#include <iostream>
#include <iomanip>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
using V=std::array<float,3>;
struct Actor{int id,skin,fx=0;V p,model;float speed=0,yaw=0;int rotate=1;bool alive=true;};
struct Obj{int name;V p,s;float yaw=0;int type=1,mesh=0;bool alive=true;};
struct State{
 int id,f,route,tick=0,t=1,pf,kill=0,serial=0,cur=0,ambientTimer=100;bool anim=true,musicOn=true,view=false,held=false,playing=false,overrideActor=false;V p,overridePos;float ambient=114,gain=0,blur=0;int64_t rng=42;int calls=0;std::vector<Actor>a;std::vector<Obj>o;std::vector<std::vector<float>>audio;std::vector<float>turns;
 float y(){return 1-2*f;}float z(bool global=false){return f%2?(global?-.25f:-.5f):(global?-6.75f:-6.5f);}float sx(){return f%2?0:8;}float ex(){return f%2?8:0;}
 float next(){rng=rng*48271%2147483647;calls++;return ((rng&65535)+.5)/65536.;}int rand3(){return int(float(next()*3));}float rnd(float lo,float hi){return float(float(next()*(hi-lo))+lo);}
 Actor*actor(){for(auto&e:a)if(e.id==cur&&e.alive)return &e;return nullptr;}
 Actor*create(float x,float yy,float zz,int skin=0){V p={x,yy+.2f,zz};a.push_back({++serial,skin,0,p,{x,p[1]-.05f,zz}});cur=serial;return &a.back();}
 void remove(){if(auto e=actor())e->alive=false;cur=0;}
 Obj*obj(int name){for(auto it=o.rbegin();it!=o.rend();++it)if(it->name==name&&it->alive)return &*it;return nullptr;}
 void cube(int name,V p,V scale={1,1,1},int mesh=0){o.push_back({name,p,scale,0,1,mesh});}
 float d(V v){float dx=p[0]-v[0],dy=p[1]-v[1],dz=p[2]-v[2];return std::sqrt(dx*dx+dy*dy+dz*dz);}
 void sound(int code,bool channel=false,V*position=nullptr){std::vector<float>v={1.f,float(code),float(channel)};if(position)for(auto n:*position)v.push_back(n);audio.push_back(v);}
 void volume(float v){gain=v;audio.push_back({3,v});}
 void global(){auto e=actor();
  if(id==29&&t>1&&(pf==f||pf+1==f)&&e&&view){t++;if(t==10){remove();t=3;}}
  if(id==31){if(t==1){anim=true;cube(2,{f%2?8.f:0.f,y()+(f%2?0:1),f%2?2.f:-19.f});cube(3,{f%2?5.2f:-1.95f,y()+(f%2?.3f:1),f%2?7.9f:-11.8f},{.1,.1,.1});t=2;}if(t==2&&held&&d(obj(3)->p)<1){t=3;sound(2,false,&obj(3)->p);obj(2)->p[1]+=1.6f;create(4,y()+1,-11)->speed=.013f;sound(204);}if(t>2&&t<60)obj(3)->p[0]-=.001f;if(t>2){anim=true;e=actor();if(e&&d(e->p)<.8f)kill=1;t++;}if(t==500){remove();t=0;}}
  if(id==45){auto doors=[&](float yy){cube(4,{6.3f,yy,-7.2f},{.5,1,.1});cube(2,{4.3f,yy,-7.2f},{.5,1,.1});};if(pf==f&&t==1){t=2;doors(y());}if(t==2&&pf==f&&d({5.4f,p[1],-8.5f})<.4f){t=3;sound(2);musicOn=false;}
   if(t>2&&t<30){obj(4)->p[0]-=.0185f;obj(2)->p[0]+=.0185f;volume((30-t)/30.f);t++;ambient=80*std::min(1.f,(35-t)/25.f);}
   if(t>=30){float shake=0;ambientTimer=1000;if(t==31){audio.push_back({4});sound(5);}if(t>90&&t<180)shake=.4f;if(t>179&&t<210)shake=1.2f;if(t>209&&t<620)shake=.8f;if(t>619&&t<1800)shake=.4f;
    if(t==1900){p[1]=-250.8f;p[1]-=.5f;doors(-250.9f);obj(4)->p[0]-=.4995f;obj(2)->p[0]+=.4995f;gain=1;audio.push_back({5,1});}
    if(t>1900){if(t==1901)sound(2);if(t<1960){obj(4)->p[0]+=.009f;obj(2)->p[0]-=.009f;}ambient=80*std::min(1.f,(t-1860.f)/100);if(t==2000)t=0;}
    for(int n=0;n<3;n++)turns.push_back(rnd(-shake,shake));t++;
   }
  }
  if(id==9&&t>2){anim=true;t++;if(e&&d(e->p)<.8f)kill=1;if(t==60){if(auto b=obj(5))b->alive=false;sound(2);}else if(t==1000){remove();t=0;}}
 }
 void current(){if(pf!=f||t<=0)return;auto e=actor();
  if(id==29){if(t==1){cube(1,{0,0,0},{1,1,1},1);auto b=obj(1);sound(3,true,&b->p);b->p={-1.15f,y()-.5f,-18.8f};b->yaw=60;t=2;}if(t>1){anim=false;float dd=d(obj(1)->p);audio.push_back({2,std::max(0.f,1-dd/8)});if(dd<1.5f&&t==2){e=create(3,y()+.8f,-18.5f,1);e->fx=8;t=3;}}}
  if(id==32){anim=true;V start={f%2?-2.5f:10.5f,y()-.5f,f%2?11.5f:-17.5f};if(t==1){e=create(start[0],start[1],start[2]);e->speed=.02f;t=2;}if(t==2&&e&&view&&d(e->p)<3){sound(201+rand3());t=3;}if(d(start)<1){t=0;remove();}e=actor();if(e&&d(e->p)<.8f)kill=1;}
  if(id==28){if(t==1){anim=true;e=create(1.55f,y()+.8f,-15.45f,2);e->fx=8;t=2;}if(t==2&&e&&d(e->p)<5)blur=270;if(e&&!playing)sound(4,true,&e->p);}
  if(id==27){if(t==1){anim=true;cube(6,{f%2?4.5f:3.5f,y(),f%2?.5f:-7.5f},{.5,1,.5});t=2;}if(t==2&&d({f%2?sx()+3.5f:4.5f,y(),f%2?2.f:-9.f})<1&&!view){obj(6)->p={f%2?3.7f:4.3f,y(),f%2?.5f:-7.5f};sound(2);t=3;}if(t>=3&&t<=80){ambient=std::max(80-t,30);t++;}if(t>80){t++;if(t==100)sound(6);if(t==200){e=create(sx(),y()-.5f,z());e->speed=.05f;}if(t==300){anim=false;if(e)e->speed=0;}if(t==400){anim=true;ambient=255;if(e){e->p={f%2?sx()+3.5f:4.5f,y()-.5f,f%2?1.f:-7.5f};e->model=e->p;e->speed=.01f;}obj(6)->p={0,10,0};sound(201);}if(t==470){t=0;ambient=80;remove();}e=actor();if(e&&d(e->p)<.8f)kill=1;}}
  if(id==9){if(t==1){cube(5,{ex()+(f%2?-.5f:.5f),y(),z()},{.5,1,.5});t=2;}else if(t==2&&d({4,y(),z()})<1){create(sx(),y()-.5f,z())->speed=.01f;sound(201+rand3());t=3;}}
  if(id==21){if(t==1){if(d({4,y(),z()})<1){cube(6,{sx()+(f%2?.5f:-.5f),y(),z()},{.5,1,.5});cube(6,{ex()+(f%2?-.5f:.5f),y(),z()},{.5,1,.5});sound(2,false,&obj(6)->p);t=2;}}else if(t<600){t++;ambient=std::max(80-t/600.f*80,10.f);if(t==600){create(4,y()-.5f,z())->speed=.01f;sound(201+rand3());t=601;}}else if(e&&d(e->p)<.7f)kill=1;}
 }
 void input(){pf=f;held=false;view=tick%60<35;playing=tick%90<60;overrideActor=false;p={100,y(),z()};if(tick>=40&&tick<60)pf=f-1;
  if(id==29){if(tick>5)p={-.15f,y()-.5f,-18.8f};if(route==1&&tick>10)pf=f-1;if(route==2&&tick>10)pf=f+2;}
  if(id==31){if(tick>5&&route!=2){p={f%2?5.2f:-1.95f,y()+(f%2?.3f:1),f%2?7.9f:-11.8f};held=true;}auto e=actor();if(e)p={e->p[0]+(route==1&&tick>100?.5f:10.f),e->p[1],e->p[2]};}
  if(id==32){auto e=actor();if(e){if(route==1&&tick==100){e->p[0]+=4;overridePos=e->p;overrideActor=true;}if(tick>5)p={e->p[0]+(route==1&&tick>100?.5f:2.f),e->p[1],e->p[2]};if(route!=1&&tick>200)p={f%2?-2.5f:10.5f,y()-.5f,f%2?11.5f:-17.5f};}}
  if(id==28){auto e=actor();if(e)p={e->p[0]+(route==1?6.f:4.f),e->p[1],e->p[2]};}
  if(id==27){if(tick>5)p={f%2?sx()+3.5f:4.5f,y(),f%2?2.f:-9.f};view=route==2;auto e=actor();if(e)p={e->p[0]+(route==1&&tick>250?.5f:6.f),e->p[1],e->p[2]};}
  if(id==45){if(tick>5)p={5.4f,y(),-8.5f};if(t>30&&route!=2)pf=f-1;if(tick>1950&&route!=2)pf=126;}
  if(id==9){if(tick>5)p={4,y(),z()};auto e=actor();if(e)p={e->p[0]+(route==1&&tick>100?.5f:5.f),e->p[1],e->p[2]};}
  if(id==21){if(tick>5)p={4,y(),z()};auto e=actor();if(e)p={e->p[0]+(route==1?.5f:5.f),e->p[1],e->p[2]};}
 }
};
void actorJSON(Actor*e){if(!e){std::cout<<"null";return;}std::cout<<'['<<e->id<<','<<e->skin<<','<<e->fx;for(auto v:e->p)std::cout<<','<<v;for(auto v:e->model)std::cout<<','<<v;std::cout<<','<<e->speed<<','<<e->yaw<<','<<e->rotate<<']';}
int main(){std::cout<<std::setprecision(10)<<'[';bool comma=false;
 for(int parity:{0,1})for(int id:{29,31,32,28,27,45,9,21})for(int route=0;route<3;route++){
  State s;s.id=id;s.f=(id==45?92:10)+parity;s.route=route;s.a.reserve(50);int count=id==45?(route==2?4100:2200):id==9?1100:800;
  if(comma)std::cout<<',';comma=true;std::cout<<"{\"id\":"<<id<<",\"floor\":"<<s.f<<",\"route\":"<<route<<",\"rows\":[";
  for(int tick=0;tick<count;tick++){s.tick=tick;s.input();if(tick)std::cout<<',';std::cout<<"{\"input\":[";for(auto v:s.p)std::cout<<v<<',';std::cout<<s.pf<<','<<s.view<<','<<s.held<<','<<s.playing<<',';if(s.overrideActor)std::cout<<'['<<s.overridePos[0]<<','<<s.overridePos[1]<<','<<s.overridePos[2]<<']';else std::cout<<"null";std::cout<<"],";s.audio.clear();s.turns.clear();if(s.t>0){s.global();s.current();}
   std::cout<<"\"state\":["<<s.t<<','<<s.kill<<','<<s.anim<<','<<s.ambient<<','<<s.gain<<','<<s.blur<<','<<s.musicOn<<','<<s.ambientTimer<<','<<s.rng<<','<<s.calls;for(auto v:s.p)std::cout<<','<<v;std::cout<<"],\"actors\":[";bool ac=false;for(auto&e:s.a)if(e.alive){if(ac)std::cout<<',';ac=true;actorJSON(&e);}std::cout<<"],\"current\":";actorJSON(s.actor());std::cout<<",\"objects\":[";bool oc=false;for(auto&o:s.o)if(o.alive){if(oc)std::cout<<',';oc=true;std::cout<<'['<<o.name;for(auto v:o.p)std::cout<<','<<v;for(auto v:o.s)std::cout<<','<<v;std::cout<<','<<o.yaw<<','<<o.type<<','<<o.mesh<<']';}std::cout<<"],\"audio\":[";for(size_t i=0;i<s.audio.size();i++){if(i)std::cout<<',';std::cout<<'[';for(size_t k=0;k<s.audio[i].size();k++){if(k)std::cout<<',';std::cout<<s.audio[i][k];}std::cout<<']';}std::cout<<"],\"turns\":[";for(size_t i=0;i<s.turns.size();i++){if(i)std::cout<<',';std::cout<<s.turns[i];}std::cout<<"]}";
  }std::cout<<"]}";
 }std::cout<<"]\n";
}
