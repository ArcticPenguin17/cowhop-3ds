import struct,sys,json
f=open(sys.argv[1],'rb').read()
ch={};p=8
while p<len(f):
    n=f[p:p+4].decode(); s=struct.unpack('<I',f[p+4:p+8])[0]; ch[n]=(p+8,s); p+=8+s
u32=lambda o:struct.unpack_from('<I',f,o)[0]; i32=lambda o:struct.unpack_from('<i',f,o)[0]
def strp(o): return f[o:o+u32(o-4)].decode()
def plist(name):
    o,_=ch[name]; n=u32(o); return [u32(o+4+4*i) for i in range(n)]
spr=[]
for a in plist('SPRT'):
    spr.append(dict(name=strp(u32(a)),w=u32(a+4),h=u32(a+8),bbl=i32(a+12),bbr=i32(a+16),bbb=i32(a+20),bbt=i32(a+24),ox=i32(a+48),oy=i32(a+52)))
objs=[]
for a in plist('OBJT'):
    objs.append(dict(name=strp(u32(a)),sprite=i32(a+4),visible=u32(a+8),solid=u32(a+12),depth=i32(a+16),persistent=u32(a+20),parent=i32(a+24),mask=i32(a+28)))
json.dump(dict(sprites=spr,objects=objs),open(sys.argv[2],'w'),indent=0)
for i,o in enumerate(objs):
    s=spr[o['sprite']] if o['sprite']>=0 else None
    print(i,o['name'],'spr=',s['name'] if s else None, (s['w'],s['h'],s['ox'],s['oy'],'bb',s['bbl'],s['bbt'],s['bbr'],s['bbb']) if s else '', 'parent=',objs[o['parent']]['name'] if o['parent']>=0 else '-')
