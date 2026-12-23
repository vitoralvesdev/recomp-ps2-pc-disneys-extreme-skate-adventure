import sys; sys.path.insert(0,'.')
import numpy as np
from PIL import Image, ImageDraw
from skinlib import parse_skin
PAL=[(230,25,75),(60,180,75),(255,225,25),(0,130,200),(245,130,48),(145,30,180),(70,240,240),(240,50,230),(210,245,60),(250,190,212),(0,128,128),(220,190,255),(170,110,40),(255,250,200),(128,0,0),(170,255,195),(128,128,0),(255,215,180),(0,0,128),(128,128,128)]
def tris(m):
    v=m.verts
    for i in range(2,m.n):
        if v[i]['fl']&0x8000: continue
        yield (i-2,i-1,i) if i%2==0 else (i-1,i-2,i)
def render(path,out,axes=(0,1),W=520,H=620,bounds=None,only_bones=None):
    P=parse_skin(open(path,'rb').read())
    allp=np.array([v['pos'] for m in P['meshes'] for v in m.verts])
    if bounds is None: bounds=(allp.min(0),allp.max(0))
    mn,mx=bounds
    s=min((W-20)/(mx[axes[0]]-mn[axes[0]]),(H-20)/(mx[axes[1]]-mn[axes[1]]))
    im=Image.new('RGB',(W,H),(30,30,30)); d=ImageDraw.Draw(im)
    for m in P['meshes']:
        for a,b,c in tris(m):
            vs=[m.verts[k] for k in (a,b,c)]
            bb=vs[0]['b'][int(np.argmax(vs[0]['w']))]
            pts=[(10+(v['pos'][axes[0]]-mn[axes[0]])*s, H-10-(v['pos'][axes[1]]-mn[axes[1]])*s) for v in vs]
            d.polygon(pts,fill=PAL[bb%20],outline=(0,0,0))
    im.save(out); return bounds
if __name__=='__main__':
    b=render('skin/models_boy_boy.skin.ps2','v_boy.png')
    render('cjout/cj.skin.ps2','v_cj.png',bounds=b)
    A=Image.open('v_boy.png');B=Image.open('v_cj.png');c=Image.new('RGB',(A.width*2,A.height));c.paste(A,(0,0));c.paste(B,(A.width,0));c.save('cmp_front.png')
