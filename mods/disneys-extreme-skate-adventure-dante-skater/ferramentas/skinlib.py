import struct
class Mesh: pass
def parse_skin(d):
    ver=struct.unpack_from('<3I',d,0); nmat=struct.unpack_from('<I',d,12)[0]
    mats=[]
    p=16
    for i in range(nmat):
        w=struct.unpack_from('<21I',d,p); mats.append((p,w)); p+=0x54
    hdr=struct.unpack_from('<4I',d,p)   # 1, nmat, tex?, nmat
    M=p+16; meshes=[]
    for _k in range(hdr[1]):
        m=Mesh(); m.off=M; m.hdr=struct.unpack_from('<22I',d,M); n=m.hdr[21]; m.n=n
        vs=M+0x58; m.verts=[]
        for i in range(n):
            f=struct.unpack_from('<16f',d,vs+64*i); u=struct.unpack_from('<16I',d,vs+64*i)
            m.verts.append(dict(uv=f[0:2],col=u[2],nrm=f[3:6],w=f[6:9],b=u[9:12],pos=f[12:15],fl=u[15]))
        meshes.append(m); M=vs+64*n
    return dict(ver=ver,mats=mats,hdr=hdr,meshes=meshes,tail=d[M:],end=M)
