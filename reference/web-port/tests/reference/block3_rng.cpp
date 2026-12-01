// Independent modular formulation; reference bbruntime/bbmath.cpp semantics.
#include <cstdio>
#include <cstdint>
#include <cstring>
int main(){int seeds[]={0,1,42,2147483647};puts("[");bool first=true;for(int seed:seeds){int64_t s=(seed&0x7fffffff)?(seed&0x7fffffff):1;printf("%s{\"seed\":%d,\"values\":[",first?"":",",seed);first=false;for(int i=0;i<64;i++){s=s*48271%2147483647;float unit=(float(s&65535)+.5f)/65536.f,value;int kind=i%3;if(kind==0)value=unit;else if(kind==1)value=int(unit*11)-3;else value=unit*8-5;uint32_t bits;memcpy(&bits,&value,4);printf("%s[%d,%u,%lld]",i?",":"",kind,bits,(long long)s);}printf("]}");}puts("]");}
