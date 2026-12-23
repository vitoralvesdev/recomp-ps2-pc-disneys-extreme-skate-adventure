import sys,numpy as np
sys.path.insert(0,'.')
from skinlib import *
from texlib import *
from PIL import Image
def load(name):
    d=open('skin/models_%s_%s.skin.ps2'%(name,name),'rb').read();P=parse_skin(d)
    T={r['ck']:to_rgba(r) for r in parse_tex(open('skin/models_%s_%s.tex.ps2'%(name,name),'rb').read())}
    mat={w[0]:w[2] for p,w in P['mats']}
    return P,T,mat
def tris(m):
    out=[];v=m.verts
    for i in range(2,m.n):
        if v[i]['fl']&0x8000: continue
        a,b,c=(i-2,i-1,i) if i%2==0 else (i-1,i-2,i)
        out.append((a,b,c))
    return out
def render(P,T,mat,flipv,W=500,H=500,axes=(0,1),view=1,scale=None,out='r.png'):
    img=np.zeros((H,W,3),np.uint8)+40;zb=np.full((H,W),-1e9)
    allp=np.array([v['pos'] for m in P['meshes'] for v in m.verts])
    mn=allp.min(0);mx=allp.max(0)
    s=scale or min(W/(mx[axes[0]]-mn[axes[0]]),H/(mx[axes[1]]-mn[axes[1]]))*0.95
    for m in P['meshes']:
        tex=T.get(mat.get(m.hdr[9]))
        if tex is None: continue
        th,tw=tex.shape[:2]
        for a,b,c in tris(m):
            vs=[m.verts[k] for k in (a,b,c)]
            pts=[(((v['pos'][axes[0]]-mn[axes[0]])*s)+10, H-10-(v['pos'][axes[1]]-mn[axes[1]])*s, view*v['pos'][3-axes[0]-axes[1]]) for v in vs]
            xs=[p[0] for p in pts];ys=[p[1] for p in pts]
            x0,x1=int(max(0,min(xs))),int(min(W-1,max(xs)));y0,y1=int(max(0,min(ys))),int(min(H-1,max(ys)))
            (ax,ay,az),(bx,by,bz),(cx,cy,cz)=pts
            den=(by-cy)*(ax-cx)+(cx-bx)*(ay-cy)
            if abs(den)<1e-9: continue
            for y in range(y0,y1+1):
                for x in range(x0,x1+1):
                    l1=((by-cy)*(x-cx)+(cx-bx)*(y-cy))/den;l2=((cy-ay)*(x-cx)+(ax-cx)*(y-cy))/den;l3=1-l1-l2
                    if l1<-0.001 or l2<-0.001 or l3<-0.001: continue
                    z=l1*az+l2*bz+l3*cz
                    if z<=zb[y,x]: continue
                    u=l1*vs[0]['uv'][0]+l2*vs[1]['uv'][0]+l3*vs[2]['uv'][0];vv=l1*vs[0]['uv'][1]+l2*vs[1]['uv'][1]+l3*vs[2]['uv'][1]
                    tx=int((u%1)*tw)%tw; ty=int((vv%1)*th)%th
                    if flipv: ty=th-1-ty
                    px=tex[ty,tx]
                    if px[3]<64: continue
                    zb[y,x]=z;img[y,x]=px[:3]
    Image.fromarray(img).save(out)
if __name__=='__main__':
    P,T,mat=load('woody')
    for fv in (0,1): render(P,T,mat,fv,out='render_woody_flip%d.png'%fv)
