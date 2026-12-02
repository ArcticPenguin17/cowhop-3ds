import struct,sys,json,io
from PIL import Image
f=open(sys.argv[1],'rb').read(); out=sys.argv[2]
ch={};p=8
while p<len(f):
    n=f[p:p+4].decode(); s=struct.unpack('<I',f[p+4:p+8])[0]; ch[n]=(p+8,s); p+=8+s
u32=lambda o:struct.unpack_from('<I',f,o)[0]; u16=lambda o:struct.unpack_from('<H',f,o)[0]; i16=lambda o:struct.unpack_from('<h',f,o)[0]
def strp(o): return f[o:o+u32(o-4)].decode()
def pl(o): n=u32(o); return [u32(o+4+4*i) for i in range(n)]
page=Image.open(out+'/textures/page0.png')
res={}
for a in pl(ch['FONT'][0]):
    name=strp(u32(a)); tp=u32(a+28)
    t=[u16(tp+2*i) for i in range(11)]
    sheet=page.crop((t[0],t[1],t[0]+t[2],t[1]+t[3]))
    gl=[]
    for g in pl(a+44):
        c,x,y,w,h,sh,off=u16(g),u16(g+2),u16(g+4),u16(g+6),u16(g+8),i16(g+10),i16(g+12)
        gl.append(dict(c=c,x=x,y=y,w=w,h=h,shift=sh,offset=off))
    sheet.save(f'{out}/font_{name}.png')
    res[name]=dict(tex=[t[2],t[3]],glyphs=gl)
json.dump(res,open(out+'/fonts.json','w'))
for k,v in res.items():
    hs=sorted({g['h'] for g in v['glyphs']}); print(k,len(v['glyphs']),'heights',hs[:6],'sheet',v['tex'], [ (chr(g['c']),g['w'],g['shift'],g['offset']) for g in v['glyphs'][33:37]])
