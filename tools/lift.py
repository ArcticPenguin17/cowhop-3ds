import re,sys,os,glob
src,out=sys.argv[1],sys.argv[2]; os.makedirs(out,exist_ok=True)
pat=re.compile(r'\s*(\d+)\s+(\w+)\.?([a-z?])?\.?([a-z?])?\s?(.*)$')
INSTN={'self':'','other':'other.','global':'global.','builtin':'','local':'','arg':'','static':'static.'}
def fmt_var(s,stack,t1,popping=False):
    m=re.match(r'(\S+?)\.(\S+?)(\[\])?( vt=(\w+))?$',s.replace('<','[').split('<')[0])
    inst,name=s.split('.',1)
    name=name.split(' ')[0]
    vt=None
    mm=re.search(r'vt=(\w+)',s)
    if mm: vt=int(mm.group(1),16)
    arr=name.endswith('[]') or vt==0 or ('[90]' in s) or ('<90>' in s)
    name=name.replace('[]','').split('[')[0].split('<')[0]
    if arr:
        idx=stack.pop() if stack else '?'; ins=stack.pop() if stack else '?'
        pre='' if ins in ('-1','-7','-6') else ('global.' if ins=='-5' else f'{ins}.')
        return f'{pre}{name}[{idx}]'
    if inst=='stacktop' or vt==0x80:
        ins=stack.pop() if stack else '?'
        pre='' if ins=='-1' else ('global.' if ins=='-5' else ('other.' if ins=='-2' else f'({ins}).'))
        return pre+name
    if inst.startswith('obj'): return f'{inst}.{name}'
    return INSTN.get(inst,inst+'.')+name
BIN={'add':'+','sub':'-','mul':'*','div':'/','rem':'div','mod':'%','and':'&','or':'|','xor':'^','shl':'<<','shr':'>>'}
def lift(lines):
    instr=[]
    for l in lines:
        if l.startswith('//'): continue
        m=pat.match(l)
        if m: instr.append((int(m.group(1)),m.group(2),m.group(3),m.group(4),m.group(5).strip()))
    targets=set()
    for a,op,t1,t2,arg in instr:
        if op in('b','bt','bf') and arg.startswith('->'): targets.add(int(arg[3:]))
    st=[];res=[];ind=0
    for a,op,t1,t2,arg in instr:
        if a in targets: res.append(f'L{a}:')
        I='    '*ind
        try:
            if op in('push','pushloc','pushglb','pushbltn','pushi'):
                st.append(fmt_var(arg,st,t1) if t1=='v' else arg)
            elif op in BIN: b=st.pop();x=st.pop();st.append(f'({x} {BIN[op]} {b})')
            elif op=='cmp': b=st.pop();x=st.pop();st.append(f'({x} {arg} {b})')
            elif op=='neg': st.append(f'-{st.pop()}')
            elif op=='not': st.append(f'!{st.pop()}')
            elif op=='conv': pass
            elif op=='dup':
                k=int(arg.split()[0]); n=k+1
                if t1=='v' or t1=='?': pass
                st.extend(st[-n:])
            elif op=='pop':
                if arg=='swap': 
                    continue
                if t1=='i' and 'vt=0' in arg and 'vt=0' == arg[-4:]:
                    val=st.pop(); tgt=fmt_var(arg,st,t1)
                else:
                    # array dest: index/instance on top, value below
                    if re.search(r'vt=0$',arg):
                        idx=st.pop();ins=st.pop();val=st.pop();st.extend([ins,idx]);tgt=fmt_var(arg,st,t1)
                    elif arg.startswith('stacktop') or re.search(r'vt=80$',arg):
                        ins=st.pop();val=st.pop();st.append(ins);tgt=fmt_var(arg,st,t1)
                    else: val=st.pop();tgt=fmt_var(arg,st,t1)
                res.append(f'{I}{tgt} = {val}')
            elif op=='popz': res.append(f'{I}{st.pop() if st else ""}')
            elif op=='call':
                fn,n=re.match(r'(.+)\((\d+)\)',arg).groups(); n=int(n)
                args=[st.pop() for _ in range(n)]
                st.append(f'{fn.replace("gml_Script_","")}({", ".join(args)})')
            elif op=='callv':
                n=int(arg) if arg else 0; fn=st.pop(); slf=st.pop(); args=[st.pop() for _ in range(n)]
                st.append(f'{fn}({", ".join(args)})')
            elif op=='b': res.append(f'{I}goto L{arg[3:]}')
            elif op=='bt': res.append(f'{I}if {st.pop()} goto L{arg[3:]}')
            elif op=='bf': res.append(f'{I}if !{st.pop()} goto L{arg[3:]}')
            elif op=='pushenv': res.append(f'{I}with ({st.pop()}) {{'); ind+=1
            elif op=='popenv': ind=max(0,ind-1); res.append('    '*ind+'}'+(' // break-with' if 'exit' in arg else ''))
            elif op=='ret': res.append(f'{I}return {st.pop() if st else ""}')
            elif op=='exit': res.append(f'{I}exit')
            elif op=='break':
                v=int(arg); v=v-65536 if v>32767 else v
                if v==-5: st.pop()
                elif v==-2: i=st.pop();ar=st.pop();st.append(f'{ar}[{i}]')
                elif v==-3: i=st.pop();ar=st.pop();val=st.pop();res.append(f'{I}{ar}[{i}] = {val}')
                elif v==-4: i=st.pop();ar=st.pop();st.append(f'{ar}[{i}]')
                elif v==-6: st.append('isstaticok')
                elif v==-11: st.append('ref')
                elif v==-10: st.append(st[-1] if st else '?')
            else: res.append(f'{I}/* {op} {arg} */')
        except Exception as e:
            res.append(f'{I}/* ?? {op} {arg} ({e}) */')
    return res
for p in glob.glob(src+'/*.asm'):
    L=open(p).read().splitlines()
    hdr=[l for l in L if l.startswith('//')]
    open(os.path.join(out,os.path.basename(p)[:-4]+'.gml'),'w').write('\n'.join(hdr+lift(L))+'\n')
