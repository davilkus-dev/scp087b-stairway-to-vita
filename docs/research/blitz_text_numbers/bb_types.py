"""Lists every implicit conversion, int `/` and `Mod`, float compare and non-int condition of the solo code of game.bb, by line,
with the type rules of tests/bb_interp.py. Lines 54-358 (launcher) and 1307-1841 (chat, player list, AFK: every block tests
PlayState <> GAME_SOLO or AFKMode) are left out, server.bb is reduced to its declarations. Usage: python3 bb_types.py"""
import sys, re, glob, collections
from pathlib import Path
R=str(Path(__file__).resolve().parents[3])
sys.path.insert(0,R+'/tests')
import bb_interp as bi
S=R+'/reference/original/scp087b-ee-v4.1/source/'
srv=open(S+'server.bb',encoding='cp1252').read()
SERVER_STUB=[]
for l in srv.split('\n'):
    if re.match(r'\s*(Global|Const|Dim)\b',l,re.I) and '[' not in l: SERVER_STUB.append(l)
    if re.match(r'\s*Function\s',l,re.I): SERVER_STUB+= [l,'End Function']
    if re.match(r'\s*(Type\b|Field\b|End Type)',l,re.I) and '[' not in l: SERVER_STUB.append(l)
def load(name):
    out=[]
    for n,l in enumerate(open(S+name,encoding='cp1252').read().split('\n'),1):
        m=re.match(r'\s*include\s+"([^"]+)"',l,re.I)
        if m:
            inc=m.group(1).split(chr(92))[-1]
            if inc.lower()=='server.bb':
                out+=[('server.bb',0,x) for x in SERVER_STUB]; continue
            try: out+=load(inc)
            except FileNotFoundError: print('missing include',inc)
        else: out.append((name,n,l))
    return out
src=load('game.bb')
SKIP=set()
for a,b in ((54,358),(1307,1841)): SKIP|=set(range(a,b+1))
src=[(f,n,re.sub(r'(?<=[A-Za-z0-9_%#$])\[[^\]"]*\]','',l)) for f,n,l in src]
src=[(f,n,'' if f=='game.bb' and n in SKIP else l) for f,n,l in src]
decls={}
for f in glob.glob(R+'/reference/blitz3d/*/*.cpp'):
    for m in re.finditer(r'rtSym\(\s*"([^"]+)"',open(f,encoding='latin-1').read()):
        d=m.group(1)
        if d.startswith('_'): continue
        try:
            name=bi.parse_decl(d)[0]
        except Exception as e: continue
        decls.setdefault(name,d)
log=collections.defaultdict(list)
orig_cast=bi.cast
cur={'line':None}
def logcast(e,ty,line="?"):
    if e.ty is not ty and e.ty in (bi.INT,bi.FLT,bi.STR) and ty in (bi.INT,bi.FLT,bi.STR):
        log[(str(e.ty),str(ty), 'const' if e.const is not bi._NOCONST else 'var')].append(line if line!="?" else cur['line'])
    return orig_cast(e,ty,line)
bi.cast=logcast
ops=collections.defaultdict(list)
class A(bi.Interp):
    def stmt(self,node,sc):
        cur['line']=self.where(node[1]) if isinstance(node[1],int) else cur['line']
        return super().stmt(node,sc)
    def s_if(self,node,sc):
        t=self.expr(node[2],sc).ty
        if t is not bi.INT: ops[('truth','If',str(t))].append(self.where(node[1]))
        return super().s_if(node,sc)
    def s_while(self,node,sc):
        t=self.expr(node[2],sc).ty
        if t is not bi.INT: ops[('truth','While',str(t))].append(self.where(node[1]))
        return super().s_while(node,sc)
    def e_bin(self,node,sc):
        for x in node[3:5]:
            t=self.expr(x,sc).ty
            if t is not bi.INT: ops[('truth',node[2],str(t))].append(self.where(node[1]))
        return super().e_bin(node,sc)
    def s_select(self,node,sc):
        ops[('select',str(self.expr(node[2],sc).ty))].append(self.where(node[1]))
        return super().s_select(node,sc)
    def s_for(self,node,sc):
        t=self.lvalue(node[2],sc).ty
        if t is not bi.INT: ops[('for',str(t))].append(self.where(node[1]))
        return super().s_for(node,sc)
    def e_arith(self,node,sc):
        _k,vi,op,x,y=node
        r=super().e_arith(node,sc)
        l=self.expr(x,sc); rr=self.expr(y,sc)
        if r.ty is bi.INT and op in ('/','mod','*'):
            ops[('int',op,'lconst' if l.const is not bi._NOCONST else 'lvar',rr.const if rr.const is not bi._NOCONST else 'var')].append(self.where(vi))
        if r.ty is bi.FLT and op=='/' and rr.const is bi._NOCONST: ops[('flt','/','var divisor')].append(self.where(vi))
        if r.ty is bi.FLT and op in ('mod','^'):
            ops[('flt',op)].append(self.where(vi))
        return r
    def e_rel(self,node,sc):
        _k,vi,op,x,y=node
        l=self.expr(x,sc); r=self.expr(y,sc)
        if bi.STR in (l.ty,r.ty): ops[('cmp','str',op)].append(self.where(vi))
        elif bi.FLT in (l.ty,r.ty): ops[('cmp','flt',op)].append(self.where(vi))
        if op in('=','<>') and bi.FLT in (l.ty,r.ty): ops[('flt-equality',op)].append(self.where(vi))
        return super().e_rel(node,sc)
extra=[(d,lambda *a:0) for n,d in decls.items()]
class B(A):
    def _install_core(self):
        for d,f in extra:
            self.register(d,f)
    def _install_stubs(self): pass
try:
    B(src,eval_order="ltr")
except Exception as e:
    import traceback; traceback.print_exc()
def short(v): 
    c=collections.OrderedDict()
    for x in v: 
        k=str(x).replace('game.bb:','')
        c[k]=c.get(k,0)+1
    return ' '.join(f'{k}x{n}' if n>1 else k for k,n in c.items())
for k,v in sorted(log.items(),key=str): print('CAST',k,len(v),':',short(v))
for k,v in sorted(ops.items(),key=str): print('OP',k,len(v),':',short(v))
