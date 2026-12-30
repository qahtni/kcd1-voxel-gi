"""vox.py FILE X Y Z R: voxels of an exported area around a world position: colour, normal, opacity per height; needs numpy"""
import sys,os,zlib,struct,numpy as np
f=sys.argv[1]; px,py,pz,R=map(float,sys.argv[2:6]); b=os.path.basename(f); ox=int(b[:4])-128; oy=int(b[5:9])-128
d=open(f,'rb').read(); N=512; col=np.zeros((N,N,N,3),np.uint8) if 0 else {}
def w(o,n,p):
    c,=struct.unpack_from('<I',d,o); q=(4+c+3)&~3
    if c and len(p)==5: col[p]=zlib.decompress(d[o+8:o+4+c])
    if n-q>=64:
        t=struct.unpack_from('<16I',d,o+q)
        for i in range(0,16,2):
            if t[i+1]: w(t[i],t[i+1],p+(i//2,))
w(0,68,())
out={}
for p,x in col.items():
    bx=by=bz=0; s=256
    for c in p: s/=2; bx+=s*(c>>2&1); by+=s*(c>>1&1); bz+=s*(c&1)
    if abs(ox+bx+4-px)>R+4 or abs(oy+by+4-py)>R+4 or abs(bz+4-pz)>R+4: continue
    X,Y,Z,nb,cx,cy,cz,L=x[:8]; n=X*Y*Z*2
    for k in range(nb):
        o=12+k*(4+L*n)+4; A=[np.frombuffer(x,np.uint8,n,o+j*n).reshape(Z,Y,X,2) for j in range(3)]
        for z,y,xx in zip(*np.nonzero(A[0].any(-1))):
            wx,wy,wz=ox+bx+(cx+xx)/2,oy+by+(cy+y)/2,bz+(cz+z)/2
            if abs(wx-px)<=R and abs(wy-py)<=R and abs(wz-pz)<=R: a=A[1][z,y,xx]; o0=A[0][z,y,xx]; nn=A[2][z,y,xx]; out.setdefault((wx,wy,wz),[]).append(((a[0]&15,a[0]>>4,a[1]&15,a[1]>>4),(o0[0]&15,o0[0]>>4,o0[1]&15),(nn[0]&15,nn[0]>>4,nn[1]&15)))
lv={}
for (x,y,z),v in out.items(): lv.setdefault(z,[]).extend(v)
for z in sorted(lv):
    v=lv[z]; c=np.array([a[0] for a in v],float); lin=(c/15)**2; print('z %.1f'%z,'voxels',len(v),'albedo r %.3f g %.3f b %.3f (4th %.1f)'%(*lin.mean(0)[:3],c[:,3].mean()),'opacity zyx',np.mean([a[1] for a in v],0).round(1),'normal zyx',np.mean([a[2] for a in v],0).round(1))
