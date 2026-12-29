import json,urllib.request,re
H={'Accept':'application/json','Content-Type':'application/json','User-Agent':'curl/8'}
def get(u,d=None):
    return json.load(urllib.request.urlopen(urllib.request.Request(u,data=json.dumps(d).encode() if d else None,headers=H),timeout=25))
cs=get('https://godbolt.org/api/compilers/c++?fields=id,name,instructionSet')
arm=[c for c in cs if c['name'].lower().startswith('arm gcc') and 'none' in c['name'].lower() or c['id'].startswith('armg') ]
arm=[c for c in cs if 'arm' in c['name'].lower() and 'gcc' in c['name'].lower() and '64' not in c['name'] and 'trunk' not in c['name'].lower()]
def ver(c):
    m=re.search(r'(\d+)\.(\d+)',c['name']); return (int(m[1]),int(m[2])) if m else (0,0)
arm.sort(key=ver); gcc=[c for c in arm if 'unknown-eabi' in c['name'] or 'none' in c['name']] or arm
gcc=gcc[-1]; print('GCC:',gcc['name'],gcc['id'])
src=open('pin.hpp').read().replace('#pragma once','')+open('pinimpl.cpp').read().replace('#include "pin.hpp"','')+open('pinmain.cpp').read().replace('#include "pin.hpp"','')
for cid,label in ((gcc['id'],'gcc'),('armv7-clang2310','clang')):
  for name,fl in (('plain',''),('public always_inline','-DPUB_AI'),('both always_inline','-DPUB_AI -DVIRT_AI'),('redeclare','-DREDECLARE')):
    r=get(f'https://godbolt.org/api/compiler/{cid}/compile',{'source':src,'options':{'userArguments':'-mcpu=cortex-m3 -mthumb -Os -std=c++23 -fno-rtti -fno-exceptions -fno-threadsafe-statics -w '+fl,'filters':{'labels':True,'directives':True,'commentOnly':True,'demangle':True,'intel':False},'compilerOptions':{'skipAsm':False}}})
    asm='\n'.join(a['text'] for a in r['asm'])
    out=[]
    for fn in ('interface','concrete','template','local'):
        m=re.search(r'^probe_'+fn+r'\(.*?\):\n(.*?)(?=^\S|\Z)',asm,re.S|re.M); b=m[1] if m else ''
        out.append(fn+'='+('missing' if not b else 'VTABLE' if re.search(r'\b(blx|bx)\s+(r\d+|ip)',b) else 'direct' if re.search(r'\bb(l|\.w)?\s+.*driver_level',b) else 'inlined'))
        if label=='gcc' and name=='plain' and fn=='concrete': keep=b
    print(f'{label:6}{name:24}',*out, '' if r['code']==0 else r['stderr'][:2])
print(keep)
