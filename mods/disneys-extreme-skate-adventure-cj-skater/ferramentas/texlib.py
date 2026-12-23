import struct, numpy as np
def e5(v): return (v<<3)|(v>>2)
def parse_tex(t):
    ver,one,cnt,did=struct.unpack_from('<4I',t,0)
    # records: find by scanning: start at 0x1c, header 8 words (rec0 header 9?)
    recs=[];p=0x1c
    for k in range(cnt):
        ck,lw,lh,psm,cf=struct.unpack_from('<5I',t,p)
        w,h=1<<lw,1<<lh
        pal_n=256 if psm==0x13 else 0
        pbytes=pal_n*(2 if cf==2 else 4)
        data=p+(36 if k==0 else 32)
        pal=np.frombuffer(t,dtype='<u2' if cf==2 else '<u4',count=pal_n,offset=data)
        idx=np.frombuffer(t,dtype=np.uint8,count=w*h,offset=data+pbytes).reshape(h,w)
        recs.append(dict(ck=ck,w=w,h=h,psm=psm,cf=cf,pal=pal,idx=idx,off=p))
        p=data+pbytes+w*h
    return recs
def to_rgba(r):
    pal=r['pal'].astype(np.int64)
    if r['cf']==2:
        R=[e5(int(c)&31) for c in pal];G=[e5((int(c)>>5)&31) for c in pal];B=[e5((int(c)>>10)&31) for c in pal]
        A=[255 if (int(c)>>15)&1 else 0 for c in pal]
    else:
        R=[int(c)&255 for c in pal];G=[(int(c)>>8)&255 for c in pal];B=[(int(c)>>16)&255 for c in pal];A=[min(255,(int(c)>>24)*2) for c in pal]
    lut=np.array(list(zip(R,G,B,A)),dtype=np.uint8)
    return lut[r['idx']]
