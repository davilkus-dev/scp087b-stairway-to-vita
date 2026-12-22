#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <reent.h>
#include <string>
#include "core/blitz_primitives.h"
#define IN ((volatile uint32_t *)0x20000000)
#define OUT ((volatile uint32_t *)0x24000000)
#define STRS ((const char *)0x22000000)
#define OSTR ((char *)0x26000000)
static inline float F(uint32_t w){float x;memcpy(&x,&w,4);return x;}
static inline uint32_t B(float x){uint32_t w;memcpy(&w,&x,4);return w;}
#define X extern "C" __attribute__((used)) void
#define F1(n,e) X n(){uint32_t c=IN[0];for(uint32_t i=0;i<c;++i){float a=F(IN[1+i]);OUT[i]=B(e);}}
#define F2(n,e) X n(){uint32_t c=IN[0];for(uint32_t i=0;i<c;++i){float a=F(IN[1+2*i]),b=F(IN[2+2*i]);OUT[i]=B(e);}}
F1(f_sin,sinf(a)) F1(f_cos,cosf(a)) F1(f_tan,tanf(a)) F1(f_asin,asinf(a)) F1(f_acos,acosf(a)) F1(f_atan,atanf(a))
F1(f_exp,expf(a)) F1(f_log,logf(a)) F1(f_log10,log10f(a)) F1(f_sqrt,sqrtf(a)) F1(f_floor,floorf(a)) F1(f_ceil,ceilf(a))
F1(d_sin,(float)sin((double)a)) F1(d_cos,(float)cos((double)a)) F1(d_tan,(float)tan((double)a))
F1(d_asin,(float)asin((double)a)) F1(d_acos,(float)acos((double)a)) F1(d_atan,(float)atan((double)a))
F1(d_exp,(float)exp((double)a)) F1(d_log,(float)log((double)a)) F1(d_log10,(float)log10((double)a)) F1(d_sqrt,(float)sqrt((double)a))
F2(f_atan2,atan2f(a,b)) F2(f_pow,powf(a,b)) F2(f_fmod,fmodf(a,b))
F2(d_atan2,(float)atan2((double)a,(double)b)) F2(d_pow,(float)pow((double)a,(double)b)) F2(d_fmod,(float)fmod((double)a,(double)b))
X p_toint(){uint32_t c=IN[0];for(uint32_t i=0;i<c;++i)OUT[i]=(uint32_t)core::blitz::ToInt(F(IN[1+i]));}
X p_lrint(){uint32_t c=IN[0];for(uint32_t i=0;i<c;++i)OUT[i]=(uint32_t)lrintf(F(IN[1+i]));}
X p_cast(){uint32_t c=IN[0];for(uint32_t i=0;i<c;++i){volatile float a=F(IN[1+i]);OUT[i]=(uint32_t)(int32_t)a;}}
X p_f2s(){uint32_t c=IN[0];for(uint32_t i=0;i<c;++i){std::string s=core::blitz::FloatToString(F(IN[1+i]));strncpy(OSTR+i*24,s.c_str(),23);OSTR[i*24+23]=0;}}
X p_s2f(){const char*s=STRS;uint32_t c=IN[0];for(uint32_t i=0;i<c;++i){OUT[i]=B(core::blitz::StringToFloat(s));s+=strlen(s)+1;}}
X p_s2i(){const char*s=STRS;uint32_t c=IN[0];for(uint32_t i=0;i<c;++i){OUT[i]=(uint32_t)core::blitz::StringToInt(s);s+=strlen(s)+1;}}
X p_env(){ uint32_t f; __asm__ volatile("vmrs %0, fpscr":"=r"(f)); OUT[0]=f; OUT[1]=sizeof(long); OUT[2]=(char)-1<0; OUT[3]=(uint32_t)(1.0f/3.0f==0);}
extern "C" void _start(){}
extern "C" {
static struct _reent r;
void p_init(){ _REENT_INIT_PTR(&r); }
struct _reent *__getreent(void){return &r;}
static char arena[8<<20];static size_t used;
void *_sbrk(int inc){if(used+inc>sizeof arena)return (void*)-1;void*p=arena+used;used+=inc;return p;}
void *sceClibMemcpy(void *d,const void *s,uint32_t n){unsigned char*a=(unsigned char*)d;const unsigned char*b=(const unsigned char*)s;while(n--)*a++=*b++;return d;}
void *sceClibMemmove(void *d,const void *s,uint32_t n){unsigned char*a=(unsigned char*)d;const unsigned char*b=(const unsigned char*)s;if(a<b)while(n--)*a++=*b++;else{a+=n;b+=n;while(n--)*--a=*--b;}return d;}
void *sceClibMemset(void *d,int c,uint32_t n){unsigned char*a=(unsigned char*)d;while(n--)*a++=(unsigned char)c;return d;}
int sceKernelLockLwMutex(){return 0;} int sceKernelUnlockLwMutex(){return 0;} int sceKernelLockMutex(){return 0;} int sceKernelUnlockMutex(){return 0;}
int sceKernelGetThreadId(){return 1;} int sceKernelGetProcessId(){return 1;}
void *sceKernelGetTLSAddr(){static unsigned char t[16384];return t;} void *sceKernelGetThreadTLSAddr(){static unsigned char t[16384];return t;}
void _free_vita_newlib(){}
}
extern "C" { __attribute__((visibility("hidden"))) void *__dso_handle=0; }
X p_fmt(){uint32_t c=IN[0];for(uint32_t i=0;i<c;++i){char b[40];int n=snprintf(b,32,"%.16e",fabs((double)F(IN[1+i])));OUT[i]=n;memcpy(OSTR+i*40,b,40);}}
