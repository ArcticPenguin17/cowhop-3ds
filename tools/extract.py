import struct,sys,os,io,json
from PIL import Image
src,out=sys.argv[1],sys.argv[2]
f=open(src,'rb').read()
ch={};p=8
while p<len(f):
    n=f[p:p+4].decode(); s=struct.unpack('<I',f[p+4:p+8])[0]; ch[n]=(p+8,s); p+=8+s
u32=lambda o:struct.unpack_from('<I',f,o)[0]
i32=lambda o:struct.unpack_from('<i',f,o)[0]
u16=lambda o:struct.unpack_from('<H',f,o)[0]
f32=lambda o:struct.unpack_from('<f',f,o)[0]
def strp(o):
    if o==0: return None
    return f[o:o+u32(o-4)].decode('utf8','replace')
def plist(name):
    o,_=ch[name]; n=u32(o); return [u32(o+4+4*i) for i in range(n)]
os.makedirs(out+'/textures',exist_ok=True)
# textures: find PNGs in TXTR
o,s=ch['TXTR']; data=f[o:o+s]; pages=[]
i=0
while True:
    j=data.find(b'\x89PNG\r\n\x1a\n',i)
    if j<0: break
    k=data.find(b'IEND',j)+8
    im=Image.open(io.BytesIO(data[j:k])).convert('RGBA'); pages.append(im)
    im.save(f'{out}/textures/page{len(pages)-1}.png'); i=k
print('pages',[p.size for p in pages])
def tpag(a):
    v=[u16(a+2*i) for i in range(11)]
    return dict(sx=v[0],sy=v[1],sw=v[2],sh=v[3],tx=v[4],ty=v[5],tw=v[6],th=v[7],bw=v[8],bh=v[9],tex=v[10])
def cut(t):
    pg=pages[t['tex']]
    im=pg.crop((t['sx'],t['sy'],t['sx']+t['sw'],t['sy']+t['sh']))
    if (t['sw'],t['sh'])!=(t['tw'],t['th']): im=im.resize((t['tw'],t['th']))
    c=Image.new('RGBA',(t['bw'],t['bh'])); c.paste(im,(t['tx'],t['ty'])); return c
os.makedirs(out+'/sprites',exist_ok=True)
meta={}
for a in plist('SPRT'):
    name=strp(u32(a)); w,h=u32(a+4),u32(a+8)
    ox,oy=i32(a+48),i32(a+52)
    q=a+56
    if i32(q)==-1:
        ver=u32(q+4); typ=u32(q+8); spd=f32(q+12); spdt=u32(q+16); q+=20
        if ver>=2: q+=4
        if ver>=3: q+=4
    else: spd=None;spdt=None
    n=u32(q); frames=[u32(q+4+4*i) for i in range(n)]
    meta[name]=dict(w=w,h=h,ox=ox,oy=oy,frames=n,speed=spd,speedtype=spdt)
    for fi,tp in enumerate(frames):
        cut(tpag(tp)).save(f'{out}/sprites/{name}_{fi}.png')
json.dump(meta,open(out+'/sprites.json','w'),indent=1)
print('sprites',len(meta),'frames',sum(m['frames'] for m in meta.values()))
# sounds
os.makedirs(out+'/audio',exist_ok=True)
auds=plist('AUDO'); smeta={}
for a in plist('SOND'):
    name=strp(u32(a)); flags=u32(a+4); typ=strp(u32(a+8)); fil=strp(u32(a+12))
    vol=f32(a+20); aid=i32(a+32)
    smeta[name]=dict(type=typ,file=fil,vol=vol,embedded=aid>=0)
    if aid>=0:
        b=auds[aid]; l=u32(b); d=f[b+4:b+4+l]
        ext='.ogg' if d[:4]==b'OggS' else '.wav'
        open(f'{out}/audio/{name}{ext}','wb').write(d)
json.dump(smeta,open(out+'/sounds.json','w'),indent=1)
print(json.dumps(smeta)[:1500])
# fonts
for a in plist('FONT'):
    print('font',strp(u32(a)),strp(u32(a+4)),'size',f32(a+8) if False else u32(a+8))
