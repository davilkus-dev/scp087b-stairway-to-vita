// Independent imperative translation of selected game.bb UpdateFloors cases.
// g++ -std=c++17 -O0 block5_reference.cpp -o block5_reference
#include <cmath>
#include <iostream>
#include <iomanip>
#include <vector>
#include <algorithm>
#include <cstdint>
struct RNG{int64_t state;int calls=0;double next(){state=state*48271%2147483647;calls++;return ((state&65535)+.5)/65536.;}int rand(int hi){return int(float(next()*hi))+1;}float rnd(float a,float b){return float(float(next()*(b-a))+a);}};
struct C{int id,floor,initial,lethal;};
int main(){std::cout<<std::setprecision(10)<<'[';bool caseComma=false;
 std::vector<C> cases;for(int floor:{10,11}){for(int id:{8,15,16,17,13,1,7,26,2,3})cases.push_back({id,floor,1,0});cases.push_back({3,floor,2,0});cases.push_back({3,floor,3,0});cases.push_back({2,floor,1,1});cases.push_back({1,floor,2999,0});cases.push_back({7,floor,2999,0});}
 cases.push_back({8,1,1,0});cases.push_back({8,2,1,1});
 for(auto cfg:cases){if(caseComma)std::cout<<',';caseComma=true;RNG r{42};int t=cfg.initial,slot1=cfg.floor==1?t:(cfg.id==8&&cfg.lethal?1:0),kill=0,blur=0,objects=0,actor=0,serial=0,live=0;float gain=0,ambient=114,fogNear=1,fogFar=6.3,doorY=0,emitterX=0,emitterY=0,emitterZ=0,ex=0,ey=0,ez=0,speed=0;bool started=false,animation=true;
  std::cout<<"{\"id\":"<<cfg.id<<",\"floor\":"<<cfg.floor<<",\"initial\":"<<cfg.initial<<",\"variant\":"<<cfg.lethal<<",\"rows\":[";
  int count=cfg.id==13?1100:cfg.id==2?540:cfg.id==26?380:cfg.id==1||cfg.id==7?1000:260;
  for(int tick=0;tick<count;tick++){
   int current=tick>=15&&tick<36?cfg.floor+1:cfg.floor;bool near=tick>=5;std::vector<int>sounds;std::vector<float>turn;int replace=0;float cy=1-2*cfg.floor,globalZ=cfg.floor%2?-.25f:-6.75f,z=cfg.floor%2?-.5f:-6.5f,start=cfg.floor%2?0:8,end=cfg.floor%2?8:0;
   auto create=[&](float x,float zz){actor=++serial;live++;ex=x;ey=cy-.5f+.2f;ez=zz;speed=0;};
   // Global pass, before current-floor trigger. Explicit adjacent IF statements.
   if(t>0&&cfg.id==26){if(t==1&&near)t=2;if(t>1){t++;if(t==100){ambient=0;blur=200;sounds.push_back(102);}if(t==290)sounds.push_back(101);if(t==340){ambient=80;t=0;}}}
   if(t>1&&cfg.id==2){animation=true;t++;gain=.5f;if(t>100&&cfg.lethal&&tick>=117&&actor)kill=std::max(kill,1);if(t==100){create(end,globalZ);speed=.013f;}if(t==210)sounds.push_back(101);if(t==250)ambient=80;if(t==320)sounds.push_back(203);if(t==500){gain=1;actor=0;live--;t=0;}}
   if(t>0&&current==cfg.floor){
    switch(cfg.id){
     case 8:if(cfg.floor==1)slot1=t;if(slot1>0){slot1++;gain=float(std::max(slot1-50,0)/100.);}if(slot1==200){sounds.push_back(1);slot1=0;}if(cfg.floor==1)t=slot1;break;
     case 15:case 16:case 17:if(t==150){sounds.push_back(cfg.id-13);t=0;}else if(t>0)t++;break;
     case 13:
      if(t==1){doorY=cy;objects++;t=2;}
      if(t==2&&near){objects++;started=true;blur=200;sounds.push_back(103);gain=0;replace=1;gain=1;t=3;}
      if(t>2&&t<250){if(t<101)gain=float(t/100.);doorY+=.007f;if(t==180)sounds.push_back(302);if(t==340)sounds.push_back(317);float range=t<150?1:.5;for(int n=0;n<3;n++)turn.push_back(r.rnd(-range,range));int rr=std::lrint(t/10.);ambient=std::max(10,104-rr);fogNear=1;fogFar=float(2.8+(std::min(4.,250./t)-1));t++;}
      if(t>=250){if(t==410)sounds.push_back(319);if(t==510)sounds.push_back(318);if(t==610)sounds.push_back(303);if(t==720)sounds.push_back(319);if(t==800||t==840||t==880)sounds.push_back(104);t++;if(t==1000)t=0;}break;
     case 1:case 7:if(t==1)t=2;else if(t<3000&&near){emitterX=float(4+(4-end)*1.1);emitterY=cy;emitterZ=z;t++;if(cfg.id==1){if(t%150<r.rand(50)){sounds.push_back(104);t=51;}}else if(t%600<10){sounds.push_back(105);t=11;}}break;
     case 2:if(t==1&&near){sounds.push_back(202);sounds.push_back(102);t=2;ambient=20;}break;
     case 3:animation=false;if(t>=1&&t<=3){if(near){create(t==1?end:t==2?4:start,z);sounds.push_back(200+r.rand(3));t=5;}}else{t++;if(t>40){actor=0;live--;t=0;}}break;
    }
   }
   if(tick)std::cout<<',';
   std::cout<<'['<<tick<<','<<current<<','<<t<<','<<slot1<<','<<gain<<','<<ambient<<','<<fogNear<<','<<fogFar<<','<<blur<<','<<kill<<','<<animation<<','<<actor<<','<<live<<','<<objects<<','<<doorY<<','<<r.state<<','<<r.calls<<','<<started<<','<<emitterX<<','<<emitterY<<','<<emitterZ<<','<<replace<<",[";
   for(size_t i=0;i<sounds.size();i++){if(i)std::cout<<',';std::cout<<sounds[i];}std::cout<<"],[";for(size_t i=0;i<turn.size();i++){if(i)std::cout<<',';std::cout<<turn[i];}std::cout<<"],["<<ex<<','<<ey<<','<<ez<<','<<speed<<"]]";
  }std::cout<<"]}";
 }std::cout<<"]\n";
}
