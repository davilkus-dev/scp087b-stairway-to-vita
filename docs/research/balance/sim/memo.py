import glob,os,struct,sys
# folds assets/memo/new.*.bin into all.bin
d=sys.argv[1]+'/memo/'; seen={}; SZ=8+4*8+4*8
def rd(p):
    b=open(p,'rb').read(); i=0
    while i+4<=len(b):
        n=struct.unpack_from('<i',b,i)[0]; j=i+4+n+SZ
        if j>len(b): break
        seen.setdefault(b[i+4:i+4+n],b[i+4+n:j]); i=j
new=glob.glob(d+'new.*.bin')
for p in ([d+'all.bin'] if os.path.exists(d+'all.bin') else [])+new: rd(p)
with open(d+'tmp','wb') as f:
    for k,v in seen.items(): f.write(struct.pack('<i',len(k))+k+v)
os.replace(d+'tmp',d+'all.bin')
for p in new: os.remove(p)
print(len(seen),'cells',os.path.getsize(d+'all.bin')//1024,'KB')
