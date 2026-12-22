// Reads float bit patterns, prints references: "exact" = long double libm rounded to float; "x87" = the FPU instruction.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
static uint32_t B(float x){uint32_t w;memcpy(&w,&x,4);return w;}
int main(int argc,char**argv){
  std::string fn=argv[1]; bool two=fn=="atan2"||fn=="pow"||fn=="fmod";
  std::vector<float> in; float v; while(fread(&v,4,1,stdin)==1) in.push_back(v);
  size_t n=two?in.size()/2:in.size();
  for(size_t i=0;i<n;++i){ float a=two?in[2*i]:in[i], b=two?in[2*i+1]:0; long double A=a,Bb=b,e=0; float x=0,d; double A2=a;
    if(fn=="sin"){e=sinl(A); asm volatile("flds %1; fsin; fstps %0":"=m"(x):"m"(a):"st");}
    else if(fn=="cos"){e=cosl(A); asm volatile("flds %1; fcos; fstps %0":"=m"(x):"m"(a):"st");}
    else if(fn=="tan"){e=tanl(A); asm volatile("flds %1; fptan; fstp %%st(0); fstps %0":"=m"(x):"m"(a):"st","st(1)");}
    else if(fn=="atan"){e=atanl(A); asm volatile("flds %1; fld1; fpatan; fstps %0":"=m"(x):"m"(a):"st","st(1)");}
    else if(fn=="atan2"){e=atan2l(A,Bb); asm volatile("flds %1; flds %2; fpatan; fstps %0":"=m"(x):"m"(a),"m"(b):"st","st(1)");}
    else if(fn=="asin"){e=asinl(A);} else if(fn=="acos"){e=acosl(A);}
    else if(fn=="exp"){e=expl(A);}
    else if(fn=="log"){e=logl(A); asm volatile("fldln2; flds %1; fyl2x; fstps %0":"=m"(x):"m"(a):"st","st(1)");}
    else if(fn=="log10"){e=log10l(A); asm volatile("fldlg2; flds %1; fyl2x; fstps %0":"=m"(x):"m"(a):"st","st(1)");}
    else if(fn=="pow"){e=powl(A,Bb);}
    else if(fn=="fmod"){e=fmodl(A,Bb); asm volatile("flds %2; flds %1; 1: fprem; fnstsw %%ax; testw $0x400,%%ax; jnz 1b; fstps %0; fstp %%st(0)":"=m"(x):"m"(a),"m"(b):"ax","st","st(1)");}
    else if(fn=="sqrt"){e=sqrtl(A); asm volatile("flds %1; fsqrt; fstps %0":"=m"(x):"m"(a):"st");}
    d=(float)e; bool hasx = !(fn=="asin"||fn=="acos"||fn=="exp"||fn=="pow"); if(!hasx)x=d;
    uint32_t o[2]={B(d),B(x)}; fwrite(o,4,2,stdout); }
}
