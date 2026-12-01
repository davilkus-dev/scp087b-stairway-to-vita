// Independent Basic control-flow oracle for both finales and their nested loops.
// Physical movement, view/held queries, rigs and material sampling are separate checks.
// g++ -std=c++17 -O0 block9_reference.cpp -o block9_reference
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <vector>
using namespace std;
int main(){cout<<setprecision(10)<<"{\"first\":[";
 int t=1,cycle=0;float platform=-255.9f,btn1=-255.4f,btn2=-5.9f,btn3=-2.8f,btn4=-5.95f;bool comma=false;
 for(int n=0;n<10000&&t;n++){int before=t,target=0;vector<int>cue;
  if(t==201)target=1;if(t==300)target=2;if(t==400)target=3;if(t==500)target=cycle?5:4;
  if(t<201)t++;
  if(t==201&&target==1){cue.push_back(2);t=202;}
  if(t>201&&t<260){btn1-=.002f;t++;}if(t==260){cue.push_back(204);t=299;}if(t==299)t=300;
  if(t==300&&target==2){cue.push_back(2);cue.push_back(2);t=301;}
  if(t>=301&&t<360){btn2-=.002f;btn3-=.004f;t++;}if(t==360)t=400;
  if(t==400&&target==3){cue.push_back(2);t=401;}if(t>=401&&t<460){btn3+=.002f;t++;}if(t==460){cue.push_back(2);t=500;}
  if(t==500&&target==4){cue.push_back(2);t=501;}if(t>=501&&t<560){btn4-=.002f;t++;}if(t==560){cue.push_back(3);t=600;}
  if(t>=600&&t<1800){platform-=.00174f;t++;}if(t==1800)cue.push_back(3);
  if(t>=1800&&t<3000){platform+=.00174f;t++;}if(t==3000){btn4=-5.9f;t=500;cycle++;}
  if(t<3500&&target==5){cue.push_back(4);t=3500;}if(t>=3500)t++;
  int white=t==3800;if(white)t=4000;
  if(t>=4000){if(t==4000)cue.push_back(5);if(t==4120)cue.push_back(6);if(t==4240)cue.push_back(7);if(t==4980)cue.push_back(8);if(t==5020)t=0;}
  if(comma)cout<<',';comma=true;cout<<'['<<before<<','<<target<<','<<t<<','<<platform<<','<<btn1<<','<<btn2<<','<<btn3<<','<<btn4<<','<<white<<",[";for(size_t i=0;i<cue.size();i++){if(i)cout<<',';cout<<cue[i];}cout<<"]]";
 }
 cout<<"],\"second\":[";t=1;comma=false;float b1=7.9f,b2=7.9f,speed=1,fog=2;int light=0;bool init=true;
 for(int n=0;n<15000&&t<5500;n++){int before=t,target=t==100?1:t==200?2:t==300?3:0;vector<int>cue;
  if(t==1)t=3;if(t>=3&&t<100){if(t==99)cue.push_back(10);t++;}
  if(t==100&&target==1){cue.push_back(2);t=101;}if(t>=101&&t<160){b1+=.002f;t++;}if(t==160)t=200;
  if(t==200&&target==2){cue.push_back(2);t=201;}if(t>=201&&t<260){b2+=.002f;t++;}if(t==260){cue.push_back(11);t=300;}
  if(t==300&&target==3){t=1000;cue.push_back(12);speed=.5f;fog=4.8f;light=0;}
  if(t==2020){cue.push_back(13);}if(t>=2020&&t<2920){if(t%4==0)light=max(0,light-1);fog=.15f;t++;}
  if(t>=2920&&t<5500){if(t<3000)fog+=.13f;t++;}
  if(t>=1000&&t<2020){speed=max(0.f,speed-.001f);fog-=.006f;if(t%3==0)light=min(255,light+1);t++;}
  if(comma)cout<<',';comma=true;cout<<'['<<before<<','<<target<<','<<t<<','<<b1<<','<<b2<<','<<speed<<','<<fog<<','<<light<<",[";for(size_t i=0;i<cue.size();i++){if(i)cout<<',';cout<<cue[i];}cout<<"]]";
 }
 cout<<"],\"credits\":[";int view=0;string text="";float alpha=0;
 for(t=5500;t<=9260;t++){vector<int>cue;if(t==5500)cue.push_back(20);if(t==5620)cue.push_back(21);if(t==5650)cue.push_back(22);if(t==5720)cue.push_back(23);
  if(t<5620)view=0;if(t==5620||t==5640||t==5650||t==8225||t==8247)view=2;if(t==5625||t==5647||t==8220||t==8240||t==8250)view=1;
  if(t>8400&&t<8800){view=3;alpha=(t<8600?t-8400:8800-t)/255.f;}if(t>8800&&t<9200){view=4;alpha=(t<9000?t-8800:9200-t)/255.f;}
  if(t>5500)cout<<',';cout<<'['<<t<<','<<view<<','<<alpha<<",[";for(size_t i=0;i<cue.size();i++){if(i)cout<<',';cout<<cue[i];}cout<<"]]";
 }
 cout<<"]}\n";
}
