"""mkpak.py OUT_PREFIX DIR [LIMIT_MB]: put exported areas (*.dat) into paks for Mods/<Mod>/Data/Levels/rataje/ or Data/Levels/rataje/; checks every block. Stored, not compressed; a pak over 2 GB is refused by the game."""
import sys,os,glob,zipfile,struct,zlib
pre,src=sys.argv[1:3]; lim=int(float(sys.argv[3])*1e6) if len(sys.argv)>3 else 1900*10**6
def check(d,f):
    big=nb=0
    def w(o,n,p):
        nonlocal big,nb
        if n<4 or o+n>len(d): raise SystemExit(f'{f}: node {p} outside the file')
        c,=struct.unpack_from('<I',d,o); q=(4+c+3)&~3
        if c:
            u,=struct.unpack_from('<I',d,o+4); x=zlib.decompress(d[o+8:o+4+c]); X,Y,Z,b,_,_,_,L=x[:8]; nb+=1; big=max(big,c)
            if len(x)!=u or L!=3 or len(x)!=12+b*(4+L*X*Y*Z*2): raise SystemExit(f'{f}: block {p}: {len(x)} bytes, header {tuple(x[:8])}')
        if n-q>=64:
            t=struct.unpack_from('<16I',d,o+q)
            for i in range(0,16,2):
                if t[i+1]: w(t[i],t[i+1],p+(i//2,))
    w(0,68,()); return nb,big
z=None; k=0; tot=blocks=0; most=(0,''); n=0; over=0
for f in sorted(glob.glob(src+'/*_0256.dat')):
    d=open(f,'rb').read(); b,g=check(d,os.path.basename(f)); blocks+=b; most=max(most,(g,os.path.basename(f))); over+=g>0x8000; n+=1; tot+=len(d)
    if z is None or z.fp.tell()+len(d)>lim:
        if z: z.close()
        z=zipfile.ZipFile(f'{pre}{k}.pak','w',zipfile.ZIP_STORED,allowZip64=False); k+=1
    z.writestr(zipfile.ZipInfo('terrain/svo/'+os.path.basename(f),(2026,12,27,12,0,0)),d)
if z: z.close()
print(n,'areas',blocks,'blocks',round(tot/1e6),'MB in',k,'paks | largest packed block',most,'| areas with a block over 32 KB',over)
