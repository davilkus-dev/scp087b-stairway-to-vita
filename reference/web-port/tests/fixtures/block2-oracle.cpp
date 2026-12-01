#include <cstdio>
#include <algorithm>
#include <cmath>
int main(){float stamina=230,overload=0,timer=0,blur=0;int crouch=0;
 for(int i=0;i<1800;i++){bool shift=i<500||(i>=1000&&i<1350);float speed=1;bool move=true;
 if(shift&&move){if(timer==0){speed*=1.7f;stamina-=1;crouch=0;}}
 if(stamina<=0&&timer==0){overload+=1;blur+=2;if(!shift||overload>=140)timer+=1;}
 if(timer>0){float state=std::min(timer*.01f,1.0f),load=overload*.005f;speed=speed-.2f*state-load;timer+=1;
 if(timer>=370+overload){timer=0;overload=std::max(overload-50,0.f);}if(timer==0&&overload>0)timer=1;
 if(speed<.5){speed=0;blur+=.5;crouch=std::min(30,crouch+1);}else if(crouch>0)crouch--;}
 stamina=std::min(stamina+.35f,230.f);overload=std::max(0.f,overload-.15f);
 printf("%d,%.9g,%.9g,%.9g,%.9g,%d\n",i,stamina,overload,timer,speed,crouch);
 }
}
