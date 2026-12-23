import struct
def lz(src,n):
    N,F=4096,18;ring=bytearray(N);r=N-F;out=bytearray();i=0;fl=0
    while len(out)<n and i<len(src):
        fl>>=1
        if not fl&0x100: fl=src[i]|0xFF00;i+=1
        if fl&1:
            c=src[i];i+=1;out.append(c);ring[r]=c;r=(r+1)&(N-1)
        else:
            a,b=src[i],src[i+1];i+=2;pos=a|((b&0xF0)<<4);ln=(b&15)+3
            for k in range(ln):
                if len(out)>=n:break
                c=ring[(pos+k)&(N-1)];out.append(c);ring[r]=c;r=(r+1)&(N-1)
    return bytes(out)
def hed(path):
    d=open(path,'rb').read();p=0;out={}
    while p+8<=len(d):
        o,s=struct.unpack_from('<II',d,p)
        if o==0xFFFFFFFF:break
        e=d.index(b'\0',p+8);out[d[p+8:e].decode('latin1').lower()]=(o,s);p=(e+1+3)&~3
    return out
def pre_bytes(d):
    cnt=struct.unpack_from('<I',d,8)[0];p=12;R=[]
    for _ in range(cnt):
        dsz,csz,nl=struct.unpack_from('<III',d,p);p+=12
        name=d[p:p+nl].split(b'\0')[0].decode('latin1');p+=nl
        st=csz or dsz;blob=d[p:p+st];p=(p+st+3)&~3
        R.append((name,dsz,lz(blob,dsz) if csz else blob))
    return R
def load(root,name):
    h=hed(root+'/SKATE4.HED');o,s=h[name]
    with open(root+'/SKATE4.WAD','rb') as f:
        f.seek(o);return pre_bytes(f.read(s))
