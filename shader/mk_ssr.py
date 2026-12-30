"""mk_ssr.py: compile the screen space reflection shaders (MS d3dcompiler_47 under wine) and write ../plugin/ssr_shaders.h"""
import os,subprocess,sys
from concurrent.futures import ThreadPoolExecutor
H=os.path.dirname(os.path.abspath(__file__)); T=os.environ['KCD_SHADER_TOOLS']
def one(a):
    src,entry,prof,name=a; out='%s/%s.dxbc'%(H,name)
    if os.path.exists(out): os.replace(out,out+'.prev')
    r=subprocess.run(['wine',T+'/bin/fxc_lite.exe','Z:'+T+'/d3dc/d3dcompiler_47.dll','Z:%s/%s'%(H,src),entry,prof,'8000'],env=dict(os.environ,WINEPREFIX=T+'/wineprefix',WINEDEBUG='-all',FXC_OUT='Z:'+out),capture_output=True,text=True,timeout=90)
    return name,out,(r.stdout+r.stderr).strip()
L=[]
with ThreadPoolExecutor(4) as ex:
    for name,out,msg in ex.map(one,[('ssr_depth.hlsl','copy_cs','cs_5_0','ssr_copy'),('ssr_depth.hlsl','half_cs','cs_5_0','ssr_half'),('ssr_trace.hlsl','main','ps_5_0','ssr_trace'),('ssr_comp.hlsl','main','ps_5_0','ssr_comp')]):
        print(name,msg[-900:])
        if not os.path.exists(out): sys.exit('%s: not compiled'%name)
        b=open(out,'rb').read(); print(name,len(b),'bytes'); L.append('static const BYTE %s[%d] = {\n'%(name,len(b))+'\n'.join(','.join('%d'%x for x in b[i:i+40])+',' for i in range(0,len(b),40))+'\n};\n')
open(H+'/../plugin/ssr_shaders.h','w').write('/* made by shader/mk_ssr.py: do not edit. Ray march from AMD FidelityFX SSSR (MIT), see THIRD_PARTY.md */\n'+''.join(L))
