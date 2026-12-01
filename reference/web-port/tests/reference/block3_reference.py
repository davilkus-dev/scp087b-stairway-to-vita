"""Independent evaluator of the preserved Basic generation source, not the TS port.
Booleans are eager; FOR limit is re-evaluated; untagged locals are integers.
"""
import re,json,struct,math,hashlib
from pathlib import Path
HERE=Path(__file__).resolve().parent
f32=lambda x:struct.unpack('<f',struct.pack('<f',x))[0]
bbi=lambda x:int(round(x))
class Break(Exception):pass
class Return(Exception):pass
class RNG:
 def __init__(self,seed):self.state=(seed&0x7fffffff)or 1;self.trace=[]
 def rand(self,a,b=1):
  a,b=bbi(a),bbi(b);before=self.state
  # Separate modular-multiplication formulation of the runtime transition.
  self.state=(self.state*48271)%2147483647
  lo,hi=sorted((a,b));v=int(f32(((self.state&65535)+.5)/65536*(hi-lo+1)))+lo
  self.trace.append(['rand',a,b,before,self.state,v]);return v
 def snapshot(self):return {'state':self.state,'calls':len(self.trace)}
TOKEN=re.compile(r'"[^"\n]*"|\d+(?:\.\d*)?|\.\d+|[A-Za-z_]\w*[#$%]?|<>|<=|>=|[()+*/=<>,-]')
class Expr:
 def __init__(self,s,env,oracle):self.t=TOKEN.findall(s);self.i=0;self.env=env;self.o=oracle
 def pop(self):v=self.t[self.i];self.i+=1;return v
 def expr(self,minp=0):
  t=self.pop();k=t.lower().rstrip('#$%')
  if t=='(':a=self.expr();assert self.pop()==')'
  elif t in ['-','+']:a=self.expr(50);a=-a if t=='-'else a
  elif t.startswith('"'):a=t[1:-1]
  elif t[0].isdigit()or t[0]=='.':a=float(t)if'.'in t else int(t)
  else:
   if self.i<len(self.t)and self.t[self.i]=='(':
    self.pop();args=[]
    if self.t[self.i]!=')':
     while True:
      args.append(self.expr())
      if self.t[self.i]!=',':break
      self.pop()
    assert self.pop()==')';a=self.o.call(k,args,self.env)
   else:a=self.env.get(k,0)
  prec={'and':10,'or':10,'xor':10,'=':20,'<>':20,'<':20,'>':20,'<=':20,'>=':20,'+':30,'-':30,'*':40,'/':40,'mod':40}
  while self.i<len(self.t):
   op=self.t[self.i].lower();p=prec.get(op,-1)
   if p<minp:break
   self.pop();b=self.expr(p+1)
   if op=='+':a=str(a)+str(b)if isinstance(a,str)or isinstance(b,str)else a+b
   elif op=='-':a=a-b
   elif op=='*':a=a*b
   elif op=='/':a=int(a/b)if isinstance(a,int)and isinstance(b,int)else a/b
   elif op=='mod':a=a%b
   elif op=='and':a=int(a)&int(b)
   elif op=='or':a=int(a)|int(b)
   elif op=='xor':a=int(a)^int(b)
   elif op=='=':a=int(a==b)
   elif op=='<>':a=int(a!=b)
   elif op=='<':a=int(a<b)
   elif op=='>':a=int(a>b)
   elif op=='<=':a=int(a<=b)
   elif op=='>=':a=int(a>=b)
  return a
 def value(self):v=self.expr();assert self.i==len(self.t),(self.t,self.i);return v

def clean(lines):
 out=[]
 for line in lines:
  parts=re.split(r'("[^"\n]*")',line);text=''
  for j,p in enumerate(parts):
   if j%2:text+=p
   elif ';'in p:text+=p.split(';')[0];break
   else:text+=p
  # Split colon commands without touching quoted text.
  parts=re.split(r'("[^"\n]*")',text);chunks=['']
  for j,p in enumerate(parts):
   if j%2:chunks[-1]+=p
   else:
    bits=p.split(':');chunks[-1]+=bits[0]
    for bit in bits[1:]:chunks.append(bit)
  # Colon-separated statements after inline THEN all belong to that branch.
  if len(chunks)>1 and text.lstrip().lower().startswith('if '):
   cond,tail=re.split(r'\bthen\b',chunks[0],maxsplit=1,flags=re.I)
   out.append((cond+'Then').strip());out.extend(x.strip()for x in [tail,*chunks[1:]] if x.strip());out.append('EndIf')
  else:out.extend(x.strip()for x in chunks if x.strip())
 return out
class Parser:
 def __init__(self,lines):self.lines=clean(lines);self.i=0
 def block(self,stops=()):
  nodes=[]
  while self.i<len(self.lines):
   s=self.lines[self.i];low=s.lower()
   if any(low==x or low.startswith(x+' ')for x in stops):break
   self.i+=1
   if low.startswith('if '):
    cond,tail=re.split(r'\bthen\b',s[3:],maxsplit=1,flags=re.I);branches=[]
    if tail.strip():
     arms=re.split(r'\belse\b',tail,maxsplit=1,flags=re.I);body=Parser([arms[0]]).block();other=Parser([arms[1]]).block()if len(arms)>1 else[];nodes.append(('if',[(cond,body)],other));continue
    branches.append((cond,self.block(('elseif','else','endif'))))
    while self.i<len(self.lines)and self.lines[self.i].lower().startswith('elseif '):
     cond=re.split(r'\bthen\b',self.lines[self.i][7:],flags=re.I)[0];self.i+=1;branches.append((cond,self.block(('elseif','else','endif'))))
    other=[]
    if self.lines[self.i].lower()=='else':self.i+=1;other=self.block(('endif',))
    assert self.lines[self.i].lower()=='endif';self.i+=1;nodes.append(('if',branches,other))
   elif low.startswith('for '):
    m=re.match(r'for\s+(\w+)\s*=\s*(.*?)\s+to\s+(.*)',s,re.I);body=self.block(('next',));self.i+=1;nodes.append(('for',m[1].lower(),m[2],m[3],body))
   elif low.startswith('while '):body=self.block(('wend',));self.i+=1;nodes.append(('while',s[6:],body))
   elif low.startswith('select '):
    expr=s[7:];cases=[]
    while self.i<len(self.lines)and self.lines[self.i].lower()!='end select':
     case=self.lines[self.i];self.i+=1;assert case.lower().startswith('case ')or case.lower()=='default',case
     values=None if case.lower()=='default'else case[5:].split(',');cases.append((values,self.block(('case','default','end select'))))
    self.i+=1;nodes.append(('select',expr,cases))
   else:nodes.append(('line',s))
  return nodes
class Oracle:
 def __init__(self,source,seed,chapter):
  self.rng=RNG(seed);self.chapter=chapter;self.actions=[0]*211;self.timers=[0]*211;self.rooms=[];self.glimpses=[];self.mapstring=''
  self.constants={n.lower():int(v)for n,v in re.findall(r'\b(ACT_\w+)\s*=\s*(\d+)',source)}
  self.models={n.lower():p.replace('\\','/')for n,p in re.findall(r'(\w+)\s*=\s*LoadMesh\("([^"]+)"\)',source,re.I)}
  def function(name):return re.search(r'Function '+name+r'\b[^\n]*\n(.*?)End Function',source,re.S|re.I)[1].splitlines()
  whole=function('CreateMap');start=next(i for i,l in enumerate(whole)if 'FloorActions(1)'in l);self.map=Parser(whole[start:]).block()
  floor=function('CreateFloor');a=next(i for i,l in enumerate(floor)if 'If floornum = 0'in l);b=next(i for i,l in enumerate(floor)if 'FloorNumberTexture(floornum)=CreateTexture'in l);self.sign=Parser(floor[a:b]).block();self.glimpse=Parser(function('CreateGlimpses')).block()
 def env(self):return {**self.constants,**self.models,'floors':210,'flooramount':210,'playstate':1,'game_solo':1,'area':'The Second'if self.chapter=='second'else'The First','sector':'Lower'if self.chapter=='lower'else'Upper','true':1,'false':0,'mapstring':self.mapstring}
 def val(self,s,e):return Expr(s,e,self).value()
 def call(self,k,args,e):
  if k=='rand':return self.rng.rand(*args)
  if k=='even':return args[0]if args[0]%2==0 else args[0]+1
  if k=='floor':return math.floor(args[0])
  if k=='ceil':return math.ceil(args[0])
  if k=='chr':return chr(bbi(args[0]))
  if k=='flooractions':return self.actions[bbi(args[0])]
  if k=='floortimer':return self.timers[bbi(args[0])]
  if k=='glimpsetextures':return args[0]
  if k=='createfloor':
   name,index=args;local=self.env();local['floornum']=index;local['number']=''
   try:self.run(self.sign,local)
   except Return:pass
   self.rooms.append({'index':index,'path':name,'sign':None if index in(0,140)else local['number']});return 0
  if k=='createglimpse':self.glimpses.append({'floor':e['i'],'position':args[:3],'skin':args[3]});return 0
  raise Exception(('function',k,args))
 def run(self,nodes,e):
  for node in nodes:
   kind=node[0]
   if kind=='if':
    for cond,body in node[1]:
     if self.val(cond,e):self.run(body,e);break
    else:self.run(node[2],e)
   elif kind=='while':
    count=0
    while self.val(node[1],e):
     count+=1;assert count<10000
     try:self.run(node[2],e)
     except Break:break
   elif kind=='for':
    _,var,start,end,body=node;e[var]=bbi(self.val(start,e));count=0
    while e[var]<=bbi(self.val(end,e)):
     count+=1;assert count<10000
     try:self.run(body,e)
     except Break:break
     e[var]+=1
   elif kind=='select':
    value=self.val(node[1],e)
    for choices,body in node[2]:
     if choices is None or value in[self.val(c,e)for c in choices]:self.run(body,e);break
   else:
    s=node[1];low=s.lower()
    if low.startswith('local '):continue
    if low=='return':raise Return()
    if low=='exit':raise Break()
    m=re.match(r'(\w+)[#$%]?(?:\((.*?)\))?\s*=\s*(.*)',s)
    if m:
     name,index,value=m[1].lower(),m[2],self.val(m[3],e)
     if index is not None:
      array=self.actions if name=='flooractions'else self.timers if name=='floortimer'else None
      if array is None:continue
      array[bbi(self.val(index,e))]=bbi(value)
     else:
      if name in('number','mapstring','area','sector'):e[name]=str(value)
      elif name in('floorx','floory','floorz'):e[name]=f32(value)
      else:e[name]=bbi(value)
    elif low.startswith(('setfont ','setbuffer ','freeentity ')):continue
    elif re.match(r'Create(Floor|Glimpse)\(',s,re.I):self.val(s,e)
    else:raise Exception(('statement',s))
 def execute(self):
  ambient=self.rng.rand(500,2000);initial=self.rng.snapshot();env=self.env();self.run(self.map,env);afterrooms=self.rng.snapshot()
  if self.chapter!='second':
   try:self.run(self.glimpse,self.env())
   except Return:pass
  aftergen=self.rng.snapshot();match=self.rng.rand(15600,30000)
  digest=hashlib.sha256(json.dumps(self.rng.trace,separators=(',',':')).encode()).hexdigest()
  return {'seed':self.seed,'chapter':self.chapter,'actions':self.actions,'timers':self.timers,'rooms':self.rooms,'glimpses':self.glimpses,'mapString':env.get('mapstring',''),'initial':initial,'afterRooms':afterrooms,'afterGeneration':aftergen,'afterStartup':self.rng.snapshot(),'ambientTimer':ambient,'matchTimer':match,'traceHash':digest}
if __name__=='__main__':
 source=(HERE/'generation-original.bb').read_text();cases=[]
 for seed in [0,1,2,7,42,12345,2147483646,2147483647]:
  for chapter in ['upper','lower','second']:
   oracle=Oracle(source,seed,chapter);oracle.seed=seed;cases.append(oracle.execute())
 output=HERE.parent/'fixtures/block3-golden.json';output.write_text(json.dumps(cases,separators=(',',':'))+'\n');print(f'{len(cases)} source-interpreted fixtures: {output}')
