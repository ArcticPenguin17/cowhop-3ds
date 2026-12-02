import struct,sys,json
f=open(sys.argv[1],'rb').read()
ch={};p=8
while p<len(f):
    n=f[p:p+4].decode(); s=struct.unpack('<I',f[p+4:p+8])[0]; ch[n]=(p+8,s); p+=8+s
u32=lambda o:struct.unpack_from('<I',f,o)[0]
i32=lambda o:struct.unpack_from('<i',f,o)[0]
def strp(o):
    if o==0: return None
    l=u32(o-4); return f[o:o+l].decode('utf8','replace')
def plist(name):
    o,_=ch[name]; n=u32(o); return [u32(o+4+4*i) for i in range(n)]
g=ch['GEN8'][0]
print('bytecode ver',f[g+1],'name',strp(u32(g+0x28)) if False else '')
# GEN8 layout
fname=strp(u32(g+4)); conf=strp(u32(g+8))
print('filename',fname,'config',conf)
gname=strp(u32(g+0x28)); print('game name',gname)
maj,mi,rel,bld=[u32(g+0x2C+4*i) for i in range(4)]
print('ide ver',maj,mi,rel,bld)
w,h=u32(g+0x3C),u32(g+0x40); print('default window',w,h)
print('ROOMS:')
for a in plist('ROOM'):
    print(' ',strp(u32(a)),u32(a+8),u32(a+12))
print('OBJECTS:',[strp(u32(a)) for a in plist('OBJT')])
print('SPRITES:',len(plist('SPRT')),[strp(u32(a)) for a in plist('SPRT')])
print('SOUNDS:',[strp(u32(a)) for a in plist('SOND')])
print('SCRIPTS:',[strp(u32(a)) for a in plist('SCPT')])
print('FONTS:',[strp(u32(a+4)) or strp(u32(a)) for a in plist('FONT')])
print('TEXTURES:',len(plist('TXTR')))
print('CODE entries:',len(plist('CODE')))
print('GLOBALS/EXTN:', [strp(u32(a)) for a in plist('EXTN')])
