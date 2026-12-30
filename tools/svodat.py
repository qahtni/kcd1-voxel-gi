import struct,sys,collections
d=open(sys.argv[1],'rb').read(); nl,xl=struct.unpack('<HH',d[26:30]); s=d[30+nl+xl:]
nodes=[]
def walk(o,n,depth):
    csz,=struct.unpack_from('<I',s,o)
    p=o+4+csz
    p=o+((p-o+3)&~3)
    kids=[]
    if n-(p-o)>=64: kids=struct.unpack_from('<16I',s,p)
    nodes.append((depth,o,n,csz,p-o,n-(p-o)))
    for i in range(0,len(kids),2):
        if kids[i+1]: walk(kids[i],kids[i+1],depth+1)
walk(0,68,0)
c=collections.Counter((x[0],x[3]>0,x[5]) for x in nodes); print(len(nodes)); print(c.most_common(30))
b=[x for x in nodes if x[3]][:4]
for x in b: print(x, s[x[1]:x[1]+48].hex(' ',4))
import zlib
st=collections.Counter()
for x in nodes:
    if x[3]:
        raw=struct.unpack_from('<I',s,x[1]+4)[0]; r=zlib.decompress(s[x[1]+8:x[1]+4+x[3]]); assert len(r)==raw
        dx,dy,dz,nb,a,bb,cc,layers=r[:8]; w=struct.unpack_from('<I',r,8)[0]
        L=(len(r)-12-4*nb)/(dx*dy*dz*2)/nb if nb else 0
        st[(nb,layers,L)]+=1
print('bricks, layers byte, layers by size:',st)
