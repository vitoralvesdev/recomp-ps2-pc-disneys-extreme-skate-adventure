import sys,zlib
def ck(n):
    c=0xFFFFFFFF
    for ch in n.lower().encode():
        c^=ch
        for _ in range(8): c=(c>>1)^(0xEDB88320 if c&1 else 0)
    return c
def find(d,pat,start=0):
    r=[];i=d.find(pat,start)
    while i>=0: r.append(i); i=d.find(pat,i+1)
    return r
if __name__=="__main__":
    f=sys.argv[1];d=open(f,'rb').read()
    for n in sys.argv[2:]:
        b=ck(n).to_bytes(4,'little')
        print(n,hex(ck(n)),[hex(x) for x in find(d,b)][:10])
