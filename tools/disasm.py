import struct,sys,os
src,out=sys.argv[1],sys.argv[2]
f=open(src,'rb').read()
ch={};p=8
while p<len(f):
    n=f[p:p+4].decode(); s=struct.unpack('<I',f[p+4:p+8])[0]; ch[n]=(p+8,s); p+=8+s
u32=lambda o:struct.unpack_from('<I',f,o)[0]
i32=lambda o:struct.unpack_from('<i',f,o)[0]
def strp(o):
    if o==0: return None
    return f[o:o+u32(o-4)].decode('utf8','replace')
def plist(name):
    o,_=ch[name]; n=u32(o); return [u32(o+4+4*i) for i in range(n)]
strings=[strp(a+4) for a in plist('STRG')]
# variable refs
ref={}
o,s=ch['VARI']; q=o+12; nv=u32(o)
for _ in range(nv):
    name=strp(u32(q)); inst=i32(q+4); vid=i32(q+8); n=u32(q+12); addr=u32(q+16); q+=20
    for k in range(n):
        ref[addr]=('v',name,inst)
        if k<n-1: addr+=u32(addr+4)&0x07FFFFFF
o,s=ch['FUNC']; nf=u32(o); q=o+4
for _ in range(nf):
    name=strp(u32(q)); n=u32(q+4); addr=u32(q+8); q+=12
    for k in range(n):
        ref[addr-4]=('f',name,0)
        if k<n-1: addr+=u32(addr)&0x07FFFFFF
T='d f i l b v s ? ? ? ? ? ? ? ? e'.split()
OPS={0x07:'conv',0x08:'mul',0x09:'div',0x0A:'rem',0x0B:'mod',0x0C:'add',0x0D:'sub',0x0E:'and',0x0F:'or',0x10:'xor',0x11:'neg',0x12:'not',0x13:'shl',0x14:'shr',0x15:'cmp',0x45:'pop',0x86:'dup',0x9C:'ret',0x9D:'exit',0x9E:'popz',0xB6:'b',0xB7:'bt',0xB8:'bf',0xBA:'pushenv',0xBB:'popenv',0xC0:'push',0xC1:'pushloc',0xC2:'pushglb',0xC3:'pushbltn',0x84:'pushi',0xD9:'call',0x99:'callv',0xFF:'break'}
CMP={1:'<',2:'<=',3:'==',4:'!=',5:'>=',6:'>'}
INST={-1:'self',-2:'other',-3:'all',-4:'noone',-5:'global',-6:'builtin',-7:'local',-9:'stacktop',-15:'arg',-16:'static'}
DSZ={0:8,1:4,2:4,3:8,4:4,5:4,6:4}
def inst_name(v):
    v=v-0x10000 if v>=0x8000 else v
    return INST.get(v,f'obj{v}')
def dis(start,length):
    lines=[]; a=start; end=start+length
    while a<end:
        w=u32(a); op=w>>24; t1=(w>>16)&0xF; t2=(w>>20)&0xF; lo=w&0xFFFF
        name=OPS.get(op,f'op{op:02x}'); rel=(a-start)//4; txt=''
        n=4
        if op in (0xB6,0xB7,0xB8,0xBA,0xBB):
            off=w&0x7FFFFF
            if off&0x400000: off-=0x800000
            txt=f'-> {rel+off}'
            if op==0xBB and (w&0x7FFFFF)==0x100000: txt='(exit)'
        elif op in (0xC0,0xC1,0xC2,0xC3,0x84):
            if t1==0xF: v=lo-0x10000 if lo>=0x8000 else lo; txt=str(v)
            else:
                n+=DSZ[t1]
                if t1==0: txt=str(struct.unpack_from('<d',f,a+4)[0])
                elif t1==1: txt=str(struct.unpack_from('<f',f,a+4)[0])
                elif t1==2: txt=str(i32(a+4))
                elif t1==3: txt=str(struct.unpack_from('<q',f,a+4)[0])
                elif t1==4: txt=str(bool(u32(a+4)))
                elif t1==6: txt=repr(strings[u32(a+4)])
                elif t1==5:
                    r=ref.get(a); vt=u32(a+4)>>24
                    txt=f'{inst_name(lo)}.{r[1] if r else "?"}'+('[]' if vt==0 else '' if vt==0xA0 else f'<{vt:x}>')
                    if vt==0x80 or vt==0: txt=txt
        elif op==0x45:
            if t1==5 and t2==0 and lo==0 and False: pass
            n+=4; r=ref.get(a); vt=u32(a+4)>>24
            txt=f'{inst_name(lo)}.{r[1] if r else "?"} vt={vt:x}'
            if lo==0 and t1==0xF: n=4; txt='swap'
        elif op==0xD9:
            n+=4; r=ref.get(a); txt=f'{r[1] if r else "?"}({lo})'
        elif op==0x15: txt=CMP.get((w>>8)&0xFF,'?')
        elif op==0x86: txt=f'{lo&0xFF}'+(f' swap{(lo>>8)}' if lo>>8 else '')
        elif op==0xFF: txt=f'{lo}'
        lines.append(f'{rel:5d}  {name}.{T[t1]}{"."+T[t2] if op in (0x07,0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0x10,0x15,0x45) else ""} {txt}')
        a+=n
    return lines
os.makedirs(out,exist_ok=True)
blobs={}
for e in plist('CODE'):
    name=strp(u32(e)); ln=u32(e+4); nl=struct.unpack_from('<H',f,e+8)[0]; na=struct.unpack_from('<H',f,e+10)[0]&0x7FFF
    bc=e+12+i32(e+12); off=u32(e+16)
    blobs.setdefault(bc,[]).append((off,name,ln,na))
cnt=0
for bc,lst in blobs.items():
    lst.sort(); parent=[x for x in lst if x[0]==0][0]
    L=dis(bc,parent[2])
    hdr='\n'.join(f'// entry {nm} at {o//4} args={na}' for o,nm,_,na in lst)
    open(f'{out}/{parent[1]}.asm','w').write(hdr+'\n'+'\n'.join(L)+'\n'); cnt+=1
print('files',cnt)
