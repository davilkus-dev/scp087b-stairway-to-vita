# Runs functions of probe.elf (port code + the VitaSDK newlib/libstdc++) on an emulated Cortex-A9.
import struct, subprocess, os
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_ARM
from unicorn.arm_const import *
HERE=os.environ['VITA_PROBE_DIR']
data=open(HERE+'/probe.elf','rb').read()
phoff=struct.unpack_from('<I',data,28)[0]; phnum=struct.unpack_from('<H',data,44)[0]
SYM={}
for l in subprocess.run([os.path.expanduser('~/vitasdk/bin/arm-vita-eabi-nm'),HERE+'/probe.elf'],capture_output=True,text=True).stdout.split('\n'):
    p=l.split()
    if len(p)==3: SYM[p[2]]=int(p[0],16)
mu=Uc(UC_ARCH_ARM,UC_MODE_THUMB); mu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_A9)
mu.mem_map(0,16<<20)
for i in range(phnum):
    t,off,va,pa,fs,ms,fl,al=struct.unpack_from('<8I',data,phoff+32*i)
    if t==1: mu.mem_write(va,data[off:off+fs])
mu.mem_map(0x20000000,0x8000000); mu.mem_map(0x30000000,0x1000); mu.mem_map(0x40000000,1<<20)
mu.reg_write(UC_ARM_REG_C1_C0_2,0xF00000); mu.reg_write(UC_ARM_REG_FPEXC,0x40000000); mu.reg_write(UC_ARM_REG_FPSCR,0)
def run(name):
    mu.reg_write(UC_ARM_REG_SP,0x400ff000); mu.reg_write(UC_ARM_REG_LR,0x30000001)
    mu.emu_start(SYM[name]|1,0x30000000)
mu.mem_map(0x50000000,64<<20)
for _n,_v in (('_newlib_heap_base',0x50000000),('_newlib_heap_cur',0x50000000),('_newlib_heap_end',0x54000000)):
    mu.mem_write(SYM[_n],struct.pack('<I',_v))
run('p_init')
def words(name,w,nout):
    mu.mem_write(0x20000000,struct.pack('<%dI'%len(w),*w)); run(name)
    return struct.unpack('<%dI'%nout,bytes(mu.mem_read(0x24000000,4*nout)))
def floats1(name,bits,chunk=50000):
    out=[]
    for i in range(0,len(bits),chunk):
        c=bits[i:i+chunk]; out+=words(name,[len(c)]+list(c),len(c))
    return out
def floats2(name,pairs,chunk=50000):
    out=[]
    for i in range(0,len(pairs),chunk):
        c=pairs[i:i+chunk]; out+=words(name,[len(c)]+[v for p in c for v in p],len(c))
    return out
def f2s(bits,chunk=20000):
    out=[]
    for i in range(0,len(bits),chunk):
        c=bits[i:i+chunk]; mu.mem_write(0x20000000,struct.pack('<%dI'%(len(c)+1),len(c),*c)); run('p_f2s')
        raw=bytes(mu.mem_read(0x26000000,24*len(c)))
        out+=[raw[24*k:24*k+24].split(b'\0')[0].decode() for k in range(len(c))]
    return out
def strs(name,ss,chunk=20000):
    out=[]
    for i in range(0,len(ss),chunk):
        c=ss[i:i+chunk]; mu.mem_write(0x22000000,b''.join(s+b'\0' for s in c)); out+=words(name,[len(c)],len(c))
    return out
