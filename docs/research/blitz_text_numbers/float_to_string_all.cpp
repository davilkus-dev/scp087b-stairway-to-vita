// Every non-negative finite binary32: the port's FloatToString against glibc's exact %.5e (correctly rounded, ties to even).
// Any difference must be an exact decimal tie that the port rounds up. What the original's _ecvt does with a tie is not known.
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>
#include "core/blitz_primitives.h"
int main(){
  std::atomic<uint64_t> diff{0},ties{0},bad{0},ex_fixed{0},ex_exp{0};
  const uint32_t end=0x7f800000u; const unsigned T=std::max(1u,std::thread::hardware_concurrency()); std::vector<std::thread> th;
  for(unsigned t=0;t<T;++t) th.emplace_back([&,t]{ uint64_t ld=0,lt=0,lb=0,le=0;
    for(uint32_t w=t; w<end; w+=T){ float x; memcpy(&x,&w,4);
      const std::string p=core::blitz::FloatToString(x); char g[24],l[32];
      snprintf(g,sizeof g,"%.5e",(double)x); snprintf(l,sizeof l,"%.16e",(double)x);
      if(p.find('e')!=std::string::npos)++le;
      const bool maybeTie = l[7]=='5' && !memcmp(l+8,"0000000000",10);
      bool tie=false; if(maybeTie){ char h[180]; snprintf(h,sizeof h,"%.120e",(double)x); tie=h[7]=='5'; for(const char*q=h+8;*q!='e';++q) tie&=*q=='0'; if(tie)++lt; }
      if(strtod(p.c_str(),nullptr)!=strtod(g,nullptr)){ ++ld; if(!tie)++lb; } }
    diff+=ld; ties+=lt; bad+=lb; ex_exp+=le; });
  for(auto&x:th)x.join();
  printf("floats %u  exact ties at the 7th digit %llu  port != ties-to-even %llu  of which not a tie %llu  e-notation %llu\n",
     end,(unsigned long long)ties,(unsigned long long)diff,(unsigned long long)bad,(unsigned long long)ex_exp);
}
