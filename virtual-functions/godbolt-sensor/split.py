import os
import json,subprocess
s=open('sensor.cpp').read()
types=s[s.index('#include <stddef.h>'):s.index('namespace with_virtual_functions {')]
def ns(n):
    a='namespace '+n+' {\n\n'; return s[s.index(a)+len(a):s.index('\n}  // namespace '+n)]
h1='''// Version 1: virtual functions
//
// A sensor driver that requires an I2C driver. It accepts every I2C driver, so
// both sensors use the same code, which takes 940 bytes. Each I2C driver also
// has a vtable of 12 bytes.
//
// The functions of the I2C drivers are only declared, so the output shows only
// the code of the sensor driver.

'''
h2='''// Version 2: template class
//
// The same sensor driver as a template class. It's instantiated for each type
// of I2C driver, and each instance takes 894 bytes, so both of them take 1,788
// bytes.
//
// The functions of the I2C drivers are only declared, so the output shows only
// the code of the sensor driver.

'''
v=[h1+types+ns('with_virtual_functions'),h2+types+ns('with_template_class')]
opts='-mcpu=cortex-m3 -mthumb -Os -std=c++23 -fno-exceptions -fno-rtti'
T=os.environ["LLVM_ROOT"] + "/bin/"
sess=[]
for i,src in enumerate(v,1):
    open(f'v{i}.cpp','w').write(src)
    f={'binary':False,'binaryObject':True,'commentOnly':True,'demangle':True,'directives':True,'execute':False,'intel':False,'labels':True,'libraryCode':True,'trim':False,'debugCalls':False}
    open('req.json','w').write(json.dumps({'source':src,'options':{'userArguments':opts,'filters':f},'lang':'c++'}))
    r=json.loads(subprocess.run(['curl','-s','-m','60','-H','Content-Type: application/json','-H','Accept: application/json','--data-binary','@req.json','https://godbolt.org/api/compiler/armv7-clang2310/compile'],capture_output=True,text=True).stdout)
    # bytes from the opcodes of each instruction
    n=0;fn=None;per={}
    for x in r['asm']:
        if x.get('opcodes'): per[fn]=per.get(fn,0)+sum(len(o)//2 for o in x['opcodes'])
        elif x['text'].endswith(':'): fn=x['text']
    print(i,r['code'],[e['text'][:90] for e in r['stderr']]); 
    for k,b in per.items(): print('  ',b,k)
    print('   my_sensor total',sum(b for k,b in per.items() if k and 'application' not in k))
    f=dict(f,binaryObject=False)
    sess.append({'id':i,'language':'c++','source':src,'compilers':[{'id':'armv7-clang2310','options':opts,'filters':f,'libs':[]}]})
open('state.json','w').write(json.dumps({'sessions':sess}))
