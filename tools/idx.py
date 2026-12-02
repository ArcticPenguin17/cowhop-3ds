import struct,sys
f=open(sys.argv[1],'rb').read()
ch={};p=8
while p<len(f):
    n=f[p:p+4].decode(); s=struct.unpack('<I',f[p+4:p+8])[0]; ch[n]=(p+8,s); p+=8+s
u32=lambda o:struct.unpack_from('<I',f,o)[0]
def strp(o): return f[o:o+u32(o-4)].decode()
def plist(name):
    o,_=ch[name]; n=u32(o); return [u32(o+4+4*i) for i in range(n)]
for k in ['OBJT','SPRT','SOND','ROOM','SCPT','FONT']:
    print('##',k)
    for i,a in enumerate(plist(k)): print(i,strp(u32(a)))
