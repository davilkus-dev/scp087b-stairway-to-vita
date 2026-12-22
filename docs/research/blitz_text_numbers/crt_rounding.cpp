// 1. What changes if VC6 (/O2 /Oi, no /Op) kept inline x87 results on the stack; 2. the same results in plain double arithmetic.
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <random>
#include <cstring>
static uint32_t B(float x){uint32_t w;memcpy(&w,&x,4);return w;}
static long ul(float a,float b){return labs((long)(int32_t)B(a)-(long)(int32_t)B(b));}
static void Reproduce(){unsigned short cw=0x7f;asm volatile("fldcw %0"::"m"(cw));const float rtod=57.2957795130823208767981548141052f;std::mt19937 g(9);std::uniform_real_distribution<float>u(-10,10),e(-80,80);long a=0,b=0;const int N=10000000;
 for(int i=0;i<N;++i){float y=u(g),x=u(g),k;asm volatile("flds %1;flds %2;fpatan;fmuls %3;fstps %0":"=m"(k):"m"(y),"m"(x),"m"(rtod):"st","st(1)");a+=k!=(float)(std::atan2((double)y,(double)x)*(double)rtod);
  float X=e(g),q;asm volatile("flds %1;fldl2e;fmulp %%st,%%st(1);fld %%st(0);frndint;fsubr %%st,%%st(1);fxch %%st(1);f2xm1;fld1;faddp %%st,%%st(1);fscale;fstp %%st(1);fstps %0":"=m"(q):"m"(X):"st","st(1)","st(2)");
  float p=(float)((double)X*1.4426950408889634074),r=std::nearbyint((double)p),f=(float)((double)p-(double)r);b+=q!=std::ldexp((float)std::exp2((double)f),(int)r);}
 printf("n=%d ATan2 kept, as (float)(atan2(double)*rtod): %ld differ | Exp inline sequence in double: %ld differ\n",N,a,b);}
int main(){ unsigned short cw=0x7f; asm volatile("fldcw %0"::"m"(cw));
  const float rtod=57.2957795130823208767981548141052f,dtor=0.0174532925199432957692369076848861f;
  std::mt19937 g(3); std::uniform_real_distribution<float> u(-10,10),d(-360,360); const int N=5000000; long at=0,sm=0,sf=0,ex=0,lg=0,mx=0,mexp=0; int shown=0;
  for(int i=0;i<N;++i){ float y=u(g),x=u(g),k,r,t;
    asm volatile("flds %1; flds %2; fpatan; fmuls %3; fstps %0":"=m"(k):"m"(y),"m"(x),"m"(rtod):"st","st(1)");        // kept
    asm volatile("flds %1; flds %2; fpatan; fstps %0":"=m"(t):"m"(y),"m"(x):"st","st(1)"); volatile float tt=t; r=tt*rtod; // rounded (ours)
    if(k!=r){++at; mx=std::max(mx,ul(k,r)); if(shown++<3)printf("  ATan2(%.9g,%.9g): kept %.9g rounded %.9g\n",y,x,k,r);}
    float a=d(g),m=u(g),n; volatile float va=a; n=va*dtor;
    asm volatile("flds %1; fsin; fmuls %2; fstps %0":"=m"(k):"m"(n),"m"(m):"st","st(1)");
    asm volatile("flds %1; fsin; fstps %0":"=m"(t):"m"(n):"st"); tt=t; r=tt*m; if(k!=r)++sm;
    asm volatile("flds %1; fsin; fstps %0":"=m"(k):"m"(n):"st"); if(k!=(float)std::sin((double)n))++sf;
    // inline exp under PC_24: x*log2(e) and the subtraction of the integer part are rounded to 24 bits
    float e; float X=x; asm volatile("flds %1; fldl2e; fmulp %%st,%%st(1); fld %%st(0); frndint; fsubr %%st,%%st(1); fxch %%st(1); f2xm1; fld1; faddp %%st,%%st(1); fscale; fstp %%st(1); fstps %0":"=m"(e):"m"(X):"st","st(1)","st(2)");
    float er=(float)std::exp((double)X); if(e!=er){++ex; mexp=std::max(mexp,ul(e,er));}
    float p=std::fabs(x)+1e-3f; asm volatile("fldln2; flds %1; fyl2x; fmuls %2; fstps %0":"=m"(k):"m"(p),"m"(m):"st","st(1)");
    asm volatile("fldln2; flds %1; fyl2x; fstps %0":"=m"(t):"m"(p):"st","st(1)"); tt=t; r=tt*m; if(k!=r)++lg; }
  printf("n=%d  ATan2 (inside: *rtod): %.2f%% differ, max %ld ulp\n  Sin(x)*m: %.2f%%  Log(x)*m: %.2f%%  Sin(x) stored at once: %ld\n  inline-style exp under 24-bit precision [-10,10]: %.2f%% differ, max %ld ulp\n",N,100.0*at/N,mx,100.0*sm/N,100.0*lg/N,sf,100.0*ex/N,mexp);
  // integer degrees and exact special arguments
  long bad=0; for(int i=-36000;i<=36000;++i){ volatile float v=(float)i; float n=v*dtor,s,c; asm volatile("flds %2; fsincos; fstps %1; fstps %0":"=m"(s),"=m"(c):"m"(n):"st","st(1)"); if(s!=(float)std::sin((double)n)||c!=(float)std::cos((double)n))++bad; }
  printf("integer degrees -36000..36000, Sin or Cos differ: %ld\n",bad);
  Reproduce(); }
