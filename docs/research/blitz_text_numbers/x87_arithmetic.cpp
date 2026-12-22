// Real x87 (this host's FPU) against IEEE single arithmetic (SSE, the same results as the Vita's VFP without flush-to-zero).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <random>
static void setcw(uint16_t cw){asm volatile("fldcw %0"::"m"(cw));}
static uint32_t B(float x){uint32_t w;memcpy(&w,&x,4);return w;}
static float F(uint32_t w){float x;memcpy(&x,&w,4);return x;}
static bool same(float a,float b){return B(a)==B(b)||(std::isnan(a)&&std::isnan(b));}
#define OP2(name,ins) static float name(float a,float b){float r;asm volatile("flds %1; flds %2; " ins "; fstps %0":"=m"(r):"m"(a),"m"(b):"st","st(1)");return r;}
OP2(xadd,"faddp %%st,%%st(1)") OP2(xsub,"fsubrp %%st,%%st(1)") OP2(xmul,"fmulp %%st,%%st(1)") OP2(xdiv,"fdivrp %%st,%%st(1)")
// gas AT&T swaps fsubp/fsubrp; checked by the self test below
static float xsqrt(float a){float r;asm volatile("flds %1; fsqrt; fstps %0":"=m"(r):"m"(a):"st");return r;}
// Blitz's float compare: fucompp; fnstsw ax; sahf; set<cc> (codegen_x86.cpp munchFPRelop). st0/st1 as the tiles leave them.
static void relop(float st0,float st1,int&z,int&b,int&a,int&be,int&ae,int&nz){unsigned char cz,cb,ca,cbe,cae,cnz;
  asm volatile("flds %7; flds %6; fucompp; fnstsw %%ax; sahf; setz %0; setb %1; seta %2; setbe %3; setae %4; setnz %5"
  :"=q"(cz),"=q"(cb),"=q"(ca),"=m"(cbe),"=m"(cae),"=m"(cnz):"m"(st0),"m"(st1):"ax","cc","st","st(1)");
  z=cz;b=cb;a=ca;be=cbe;ae=cae;nz=cnz;}
int main(){
  setcw(0x007f); // _RC_NEAR | _PC_24 | all masked (bbruntime_dll.cpp:103)
  if(xsub(5,3)!=2||xdiv(6,3)!=2){puts("self test failed");return 1;}
  // 1. NaN and compares. need(right) > need(left): right evaluated first -> st0 = left. else st0 = right, mirrored condition.
  float n=NAN;
  for(int shape=0;shape<2;++shape){ float l=n,r=1.0f; int z,b,a,be,ae,nz;
    if(shape==0) relop(r,l,z,b,a,be,ae,nz); else relop(l,r,z,b,a,be,ae,nz);
    if(shape==0) printf("NaN vs 1, simple right operand: =%d <>%d <%d >%d <=%d >=%d\n",z,nz,a,b,ae,be);
    else        printf("NaN vs 1, complex right operand: =%d <>%d <%d >%d <=%d >=%d\n",z,nz,b,a,be,ae); }
  // the same six predicates for ordinary values: both shapes must give the ordinary answer
  std::mt19937 g(1); long bad=0;
  for(int i=0;i<1000000;++i){ float l=F(g()),r=(i&7)?F(g()):l; if(std::isnan(l)||std::isnan(r))continue; int z,b,a,be,ae,nz;
    relop(r,l,z,b,a,be,ae,nz); bad+= z!=(l==r)||nz!=(l!=r)||a!=(l<r)||b!=(l>r)||ae!=(l<=r)||be!=(l>=r);
    relop(l,r,z,b,a,be,ae,nz); bad+= z!=(l==r)||nz!=(l!=r)||b!=(l<r)||a!=(l>r)||be!=(l<=r)||ae!=(l>=r); }
  printf("ordinary values, both shapes: %ld wrong of 2000000\n",bad);
  // 2. single operations, x87 PC_24 result stored to a float vs IEEE single
  const char*on[5]={"add","sub","mul","div","sqrt"};
  for(int set=0;set<3;++set){ long diff[5]={0},tot=20000000; long denorm[5]={0};
    std::mt19937 rg(12345+set); std::uniform_real_distribution<float> u(-1000,1000);
    for(long i=0;i<tot;++i){ float a,b;
      if(set==0){a=F(rg());b=F(rg());} else if(set==1){a=u(rg);b=u(rg);} else {a=F((rg()&0x807fffff)|((rg()%48)<<23));b=F((rg()&0x807fffff)|((100+rg()%55)<<23));}
      float x[5]={xadd(a,b),xsub(a,b),xmul(a,b),xdiv(a,b),xsqrt(a)};
      volatile float va=a,vb=b; float s[5]={va+vb,va-vb,va*vb,va/vb,std::sqrt((float)va)};
      for(int k=0;k<5;++k) if(!same(x[k],s[k])){diff[k]++; if(std::fabs(s[k])<=1.17549435e-38f) denorm[k]++;} }
    printf("%s, %ld pairs:",set==0?"random bit patterns":set==1?"uniform [-1000,1000]":"tiny-result bias",tot);
    for(int k=0;k<5;++k) printf(" %s %ld (denormal/zero results %ld)",on[k],diff[k],denorm[k]); puts(""); }
  // 3. intermediates keep the x87 exponent range: (a*b)/c and a+b-c without a store in between
  { float a=1e30f,b=1e10f,c=1e20f; float r; asm volatile("flds %1; flds %2; fmulp %%st,%%st(1); flds %3; fdivrp %%st,%%st(1); fstps %0":"=m"(r):"m"(a),"m"(b),"m"(c):"st","st(1)");
    volatile float va=a,vb=b,vc=c; volatile float t=va*vb; printf("(1e30*1e10)/1e20: x87 %g  IEEE %g\n",r,t/vc); }
  // 4. int -> float: FILD is exact, so (float)int op float rounds once; C++ rounds the int first
  { long d=0,tot=0; std::mt19937 rg(7); std::uniform_int_distribution<int> iv(1<<24,2000000000); std::uniform_real_distribution<float> u(0.001f,3.0f);
    for(int i=0;i<10000000;++i){ int n=iv(rg); float f=u(rg),r; asm volatile("fildl %1; flds %2; fmulp %%st,%%st(1); fstps %0":"=m"(r):"m"(n),"m"(f):"st","st(1)");
      volatile float a=(float)n,b=f; if(!same(r,a*b))++d; ++tot; }
    printf("int(>2^24) * float: %ld of %ld differ\n",d,tot);
    long d2=0; for(int i=-(1<<24);i<=(1<<24);i+=1){ float f=0.1f,r; asm volatile("fildl %1; flds %2; fmulp %%st,%%st(1); fstps %0":"=m"(r):"m"(i),"m"(f):"st","st(1)"); volatile float a=(float)i; if(!same(r,a*f))++d2; }
    printf("int(|n|<=2^24) * 0.1f: %ld differ (all %d values)\n",d2,(1<<25)+1); }
  // 5. Rand: int(rnd()*(to-from+1)) with the width loaded by FILD (bbmath.cpp:39-42) vs the port's static_cast<float>(width)
  for(int lim : {1<<24, 2000000000}){ std::mt19937 rg(99); long d=0,tot=10000000;
    for(long i=0;i<tot;++i){ int width=(lim==(1<<24))?1+(int)(rg()%(1u<<24)):(1<<24)+1+(int)(rg()%(2000000000u-(1<<24)));
      float unit=((rg()&65535)+0.5f)/65536.0f,r; asm volatile("flds %1; fimull %2; fstps %0":"=m"(r):"m"(unit),"m"(width):"st");
      volatile float a=unit,b=(float)width; if((int)r!=(int)(a*b))++d; }
    printf("Rand width %s: %ld of %ld draws differ\n",lim==(1<<24)?"<= 2^24":"> 2^24",d,tot); }
}
