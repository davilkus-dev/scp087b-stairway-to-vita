# Checks on the Vita's own C library (see run_vita.sh). Usage: vita_check.py text | round | math
import sys, struct, random, math, re, subprocess
from collections import Counter
from fractions import Fraction
import vita
f=lambda x:struct.unpack('<I',struct.pack('<f',x))[0]
g=lambda w:struct.unpack('<f',struct.pack('<I',w))[0]
F=lambda x:g(f(x))

def text():
    def vc_atoi(s):
        i=0
        while i<len(s) and s[i] in b' \t\n\v\f\r': i+=1
        sign=1
        if i<len(s) and s[i] in b'+-': sign=-1 if s[i]==ord('-') else 1; i+=1
        t=0
        while i<len(s) and 48<=s[i]<=57: t=(t*10+s[i]-48)&0xffffffff; i+=1
        t=(sign*t)&0xffffffff
        return t
    NUM=re.compile(rb'[ \t\n\v\f\r]*([+-]?(\d+(\.\d*)?|\.\d+)([eEdD][+-]?\d+)?)')
    def vc_atof(s):
        m=NUM.match(s)
        if not m: return 0.0
        return float(m.group(1).replace(b'd',b'e').replace(b'D',b'e'))
    def tofloat(x):
        try: return f(x)
        except OverflowError: return f(math.copysign(math.inf,x))
    def same(a,b): return a==b or (g(a)!=g(a) and g(b)!=g(b))
    random.seed(5)
    N=100000
    alpha=b'0123456789012345678901234567890123456789..++--eEdDxX \tinfaINF,_%'
    words=[b'inf',b'nan',b'infinity',b'0x',b'e+',b'.',b'-',b'd']
    def rs():
        s=bytearray()
        for _ in range(random.randint(0,12)):
            if random.random()<0.08: s+=random.choice(words)
            else: s.append(random.choice(alpha))
        return bytes(s)
    def wellformed():
        k=random.choice(['int','dec','exp','big'])
        sign=random.choice(['','-','+'])
        if k=='int': return (sign+str(random.randint(0,2**31-1))).encode()
        if k=='dec': return (sign+f"{random.uniform(0,1000):.{random.randint(0,20)}f}").encode()
        if k=='exp': return (sign+f"{random.uniform(1,10):.{random.randint(0,20)}f}e{random.randint(-44,38)}").encode()
        return (sign+str(random.randint(2**31,2**40))).encode()
    for label,gen in (('random junk',rs),('well-formed numbers',wellformed)):
        S=[gen() for _ in range(N)]
        pi=vita.strs('p_s2i',S); pf=vita.strs('p_s2f',S)
        di=[s for s,o in zip(S,pi) if o!=vc_atoi(s)]; df=[s for s,o in zip(S,pf) if not same(o,tofloat(vc_atof(s)))]
        print(f"{label}: n={N} StringToInt differs {len(di)} e.g. {di[:3]} | StringToFloat differs {len(df)} e.g. {df[:4]}")
    # 2
    def ftoa_exact(x):   # ftoa (stdutil.cpp:187-247) with _ecvt/_gcvt rounding half-up on the exact value (model of MSVC)
        if x!=x: return 'NaN'
        if math.isinf(x): return 'Infinity' if x>0 else '-Infinity'
        sign='-' if math.copysign(1,x)<0 else ''
        if x==0: return sign+'0.0'
        q=Fraction(abs(x)); dec=0
        while q>=1: q/=10; dec+=1
        while q<Fraction(1,10): q*=10; dec-=1
        n=int(q*10**6+Fraction(1,2))
        if n==10**6: n=10**5; dec+=1
        t=str(n)
        if dec<=-3 or dec>8:
            t=t.rstrip('0'); t=t[0]+('.'+t[1:] if len(t)>1 else ''); return sign+t+'e%+04d'%(dec-1)
        if dec<=0: t='0.'+'0'*-dec+t; dec=1
        elif dec<6: t=t[:dec]+'.'+t[dec:]
        else: t=t+'0'*(dec-6)+'.0'; dec+=dec-6
        p=len(t)
        p-=1
        while p>dec+1 and t[p]=='0': p-=1
        return sign+t[:p+1]
    bits=[random.getrandbits(32) for _ in range(60000)]+[f(random.uniform(-1000,1000)) for _ in range(60000)]
    for e in range(-46,40):
        for m in ('1','1.5','9.999995','9.999999','1.000005'):
            try: w=f(float(f"{m}e{e}"))
            except OverflowError: continue
            bits+= [w,w+1,w-1 if w else 0]
    bits+=[0,0x80000000,1,0x007fffff,0x00800000,0x7f7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000]
    out=vita.f2s(bits)
    d=[(g(b),o,ftoa_exact(g(b))) for b,o in zip(bits,out) if o!=ftoa_exact(g(b))]
    print(f"FloatToString on the Vita newlib vs exact model: n={len(bits)} differ {len(d)} {d[:5]}")
    rest=[x for x in d if not (9.999994e-5 <= abs(x[0]) < 9.999995e-4)]
    print('mismatches outside [1e-4,1e-3):',len(rest),rest[:5])
    def cat(s):
        l=s.lower().strip(b' \t\n\v\f\r').lstrip(b'+-')
        if l.startswith(b'inf') or l.startswith(b'nan'): return 'inf/nan'
        if l.startswith(b'0x'): return 'hex'
        if NUM.match(s) and re.search(rb'[dD]',NUM.match(s).group(1)): return 'd-exponent'
        return 'other'
    random.seed(5); S=[rs() for _ in range(N)]; pf=vita.strs('p_s2f',S)
    from collections import Counter
    dd=[s for s,o in zip(S,pf) if not same(o,tofloat(vc_atof(s)))]
    print(Counter(map(cat,dd)), [s for s in dd if cat(s)=='other'][:8])
    def near(e):
        w=f(e); 
        while g(w)<e: w+=1
        return w
    print('floats that print in 1e-4 decade (per sign):', near(9.999995e-4)-near(9.999995e-5))

def rounding():
    b=[random.getrandbits(32) for _ in range(300000)]+[f(random.uniform(-1000,1000)) for _ in range(300000)]+[f(k+0.5) for k in range(-50000,50000)]
    b+=[f(x) for x in (0.0,-0.0,2147483648.0,-2147483648.0,2147483520.0,4e9,-4e9,float('inf'),float('-inf'),float('nan'))]
    open(vita.HERE+'/fistp.cpp','w').write('''#include <cstdio>
    #include <cstdint>
    int main(){unsigned short cw=0x7f;asm volatile("fldcw %0"::"m"(cw));float v;while(fread(&v,4,1,stdin)==1){int32_t r;asm volatile("flds %1; fistpl %0":"=m"(r):"m"(v):"st");fwrite(&r,4,1,stdout);}}''')
    subprocess.run(['g++','-O2',vita.HERE+'/fistp.cpp','-o',vita.HERE+'/fistp'],check=True)
    r=struct.unpack('<%dI'%len(b),subprocess.run([vita.HERE+'/fistp'],input=struct.pack('<%dI'%len(b),*b),capture_output=True).stdout)
    g=lambda w:struct.unpack('<f',struct.pack('<I',w))[0]
    for n in ('p_toint','p_lrint','p_cast'):
        o=vita.floats1(n,b); d=[(g(x),a-(1<<32) if a>>31 else a,c-(1<<32) if c>>31 else c) for x,a,c in zip(b,o,r) if a!=c]
        inr=[x for x in d if abs(x[0])<2147483648]
        print(n,'n',len(b),'differ',len(d),'in range',len(inr),d[:2],inr[:2])

def maths():
    N=200000
    dtor=F(0.0174532925199432957692369076848861)
    def ulp(a,b):
        if a==b: return 0
        na,nb=g(a),g(b)
        if na!=na and nb!=nb: return 0
        s=lambda w:w if w<0x80000000 else -(w&0x7fffffff)
        return abs(s(a)-s(b))
    cases=[('sin','deg ±360',lambda:(F(U(-360,360)*dtor),)),('cos','deg ±360',lambda:(F(U(-360,360)*dtor),)),
     ('sin','deg ±1e7',lambda:(F(U(-1e7,1e7)*dtor),)),('tan','deg ±360',lambda:(F(U(-360,360)*dtor),)),
     ('asin','[-1,1]',lambda:(U(-1,1),)),('acos','[-1,1]',lambda:(U(-1,1),)),('atan','±100',lambda:(U(-100,100),)),
     ('atan2','[-10,10]^2',lambda:(U(-10,10),U(-10,10))),('exp','±20',lambda:(U(-20,20),)),('log','(0,1000]',lambda:(U(1e-6,1000),)),
     ('log10','(0,1000]',lambda:(U(1e-6,1000),)),('pow','x (0,100] y ±4',lambda:(U(0.001,100),U(-4,4))),
     ('fmod','±1000',lambda:(U(-1000,1000),U(-1000,1000))),('sqrt','[0,1000]',lambda:(U(0,1000),))]
    for fn,dom,gen in cases:
        args=[gen() for _ in range(N)]
        bits=[f(v) for a in args for v in a]
        r=subprocess.run([vita.HERE+'/ref',fn],input=struct.pack('<%dI'%len(bits),*bits),capture_output=True).stdout
        o=struct.unpack('<%dI'%(2*N),r); exact=o[0::2]; x87=o[1::2]
        two=len(args[0])==2
        def vit(name):
            return vita.floats2(name,[(f(a),f(b)) for a,b in args]) if two else vita.floats1(name,[f(a[0]) for a in args])
        res={}
        for label,name in (('float','f_'+fn),('double','d_'+fn)):
            v=vit(name); d=[ulp(a,b) for a,b in zip(v,exact)]; res[label]=(sum(1 for q in d if q),max(d))
        xd=sum(1 for a,b in zip(x87,exact) if ulp(a,b))
        print(f"{fn:6s} {dom:16s} n={N}: Vita {fn}f differs {res['float'][0]:7d} ({100*res['float'][0]/N:.3f}%, max {res['float'][1]} ulp) | "
              f"(float){fn}(double) differs {res['double'][0]} (max {res['double'][1]}) | x87 instruction differs from exact: {xd if fn not in ('asin','acos','exp','pow') else 'not one instruction'}",flush=True)

random.seed(2024)
U=lambda lo,hi:F(random.uniform(lo,hi))
{'text':text,'round':rounding,'math':maths}[sys.argv[1]]()
