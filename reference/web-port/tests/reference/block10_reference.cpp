#include <iostream>
#include <algorithm>
// Focused independent transcription of game.bb 747–798, 870–884, 924–933.
// Nominal Delay sums; executable rendering/OS/codec overhead is not an oracle.
int main(){
 std::cout<<"{\"intro\":[[0,\"ready-delay\",0],";
 int time=30;std::cout<<"["<<time<<",\"black-before\",0],";time+=1500;
 for(int i=0;i<=4;i++){std::cout<<"["<<time<<",\"reverse\","<<5-i<<"],";time+=70;}
 std::cout<<"["<<time<<",\"voice1\",1],";
 // Deterministic ChannelPlaying stub true for 36,001 ms; source Delay 30 polling.
 int end=time+36001;while(time<end)time+=30;
 for(int i=0;i<=4;i++){std::cout<<"["<<time<<",\"forward\","<<i+1<<"],";time+=80;}
 std::cout<<"["<<time<<",\"black-after\",0],";time+=200;
 std::cout<<"["<<time<<",\"voice2\",0],";end=time+23001;while(time<end)time+=30;
 std::cout<<"["<<time<<",\"play\",0]],\"ramp\":[";
 for(int intro=150;intro>0;intro--){float light=0,near=.1f,far=.1f;if(intro<=80){float t=(81.f-intro)/80.f;light=t*80+std::max(0.f,t*24);near=t;far=t*6;}if(intro<150)std::cout<<",";std::cout<<"["<<intro<<","<<light<<","<<near<<","<<far<<","<<(intro==100?1:0)<<"]";}
 std::cout<<"],\"pause\":[";int timer=100;bool down=false;
 for(int i=0;i<500;i++){if(i)std::cout<<",";std::cout<<timer;if(timer>200)down=true;else if(timer<100)down=false;timer+=down?-1:1;}
 std::cout<<"]}";
}
