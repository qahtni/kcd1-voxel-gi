"""mk.py: compile refl_upscale.hlsl (MS d3dcompiler_47 under wine), find the placeholders, write ../plugin/refl_ps.h"""
import os,struct,subprocess,sys
H=os.path.dirname(os.path.abspath(__file__)); T=os.environ['KCD_SHADER_TOOLS']; out=H+'/refl_upscale.dxbc'
env=dict(os.environ,WINEPREFIX=T+'/wineprefix',WINEDEBUG='-all',FXC_OUT='Z:'+out)
if os.path.exists(out): os.replace(out,out+'.prev')
r=subprocess.run(['wine',T+'/bin/fxc_lite.exe','Z:'+T+'/d3dc/d3dcompiler_47.dll','Z:'+H+'/refl_upscale.hlsl','main','ps_5_0','8000'],env=env,capture_output=True,text=True,timeout=90); print(r.stdout.strip()[-900:])
b=open(out,'rb').read(); K=[('SPEED',40.1015625),('MIN',.7001953125),('CUT_A',3.0009765625),('CUT_B',-.7509765625),('ROUGH',1.0029296875),('DELTA',.0048828125),('EDGE',.0068359375)]; L=[]
for n,v in K:
    p=struct.pack('<f',v); at=[i for i in range(0,len(b)-3,4) if b[i:i+4]==p]; print(n,at)
    if len(at)!=1: sys.exit('%s: %d places, need exactly 1'%(n,len(at)))
    L.append('#define RP_%s %d'%(n,at[0]))
open(H+'/../plugin/refl_ps.h','w').write('/* made by shader/mk.py from shader/refl_upscale.hlsl: do not edit */\n'+'\n'.join(L)+'\nstatic const BYTE refl_ps[%d] = {\n'%len(b)+'\n'.join(','.join('%d'%x for x in b[i:i+40])+',' for i in range(0,len(b),40))+'\n};\n'); print(len(b),'bytes')
