import sys,os,re
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import nif, numpy as np
from PIL import Image
def ci(base,rel):
    real=base
    for part in rel.replace('\\','/').split('/'):
        if part in ('','.'): continue
        m=[e for e in os.listdir(real) if e.lower()==part.lower()] if os.path.isdir(real) else []
        if not m: return None
        real=real+'/'+m[0]
    return real
def load(p,texover=None,A=None):
    b,e,n=nif.parse(p); out=[]
    for q in nif.shapes(b):
        if q['hidden'] or q['tris'] is None: continue
        if 'death' in q['chain'].lower() or 'dam' in q['chain'].lower() and 'body' not in q['chain'].lower(): pass
        t=[t for t in q['tex'] if t[0]=='base' and t[1]] or [t for t in q['tex'] if t[0]=='detail' and t[1]]
        img=None
        if t and q['uv'] is not None:
            tp=ci(os.path.dirname(p),os.path.basename(t[0][1])) or (A and ci(A,t[0][1]))
            if texover and tp and os.path.basename(tp).lower() in texover: tp=texover[os.path.basename(tp).lower()]
            if tp:
                try: img=np.asarray(Image.open(tp).convert('RGBA')).astype(np.float32)/255
                except Exception as ex: print('tex fail',tp,ex)
        out.append(dict(w=q['w'],tris=q['tris'][(q['tris']<len(q['w'])).all(1)],uv=q['uv'],img=img,name=q['chain']))
    return out
def rot(yaw,pitch):
    cy,sy=np.cos(np.radians(yaw)),np.sin(np.radians(yaw)); cp,sp=np.cos(np.radians(pitch)),np.sin(np.radians(pitch))
    Rz=np.array([[cy,-sy,0],[sy,cy,0],[0,0,1]]); Rx=np.array([[1,0,0],[0,cp,-sp],[0,sp,cp]])
    return Rx@Rz
def render(parts,yaw=35,pitch=-65,ppu=4,W=None,H=None,offset=None,scale=1.0,light=(0.4,-0.5,0.75)):
    R=rot(yaw,pitch); L=np.array(light);L=L/np.linalg.norm(L)
    allv=np.vstack([p['w'] for p in parts])*scale@R.T
    mn=allv.min(0); mx=allv.max(0)
    if W is None: W=int((mx[0]-mn[0])*ppu)+8; H=int((mx[2]-mn[2])*ppu)+8
    if offset is None: offset=(-mn[0]*ppu+4, mx[2]*ppu+4)
    col=np.zeros((H,W,4),np.float32); zb=np.full((H,W),-1e9,np.float32)
    for p in parts:
        tr=p['tris']
        if len(tr)==0: continue
        P=p['w']*scale@R.T; X=P[:,0]*ppu+offset[0]; Y=-P[:,2]*ppu+offset[1]; Z=-P[:,1]
        uv=p['uv']; img=p['img']
        for a,b_,c in tr:
            xs=np.array([X[a],X[b_],X[c]]); ys=np.array([Y[a],Y[b_],Y[c]])
            x0=max(int(np.floor(xs.min())),0); x1=min(int(np.ceil(xs.max())),W-1)
            y0=max(int(np.floor(ys.min())),0); y1=min(int(np.ceil(ys.max())),H-1)
            if x1<x0 or y1<y0: continue
            den=(ys[1]-ys[2])*(xs[0]-xs[2])+(xs[2]-xs[1])*(ys[0]-ys[2])
            if abs(den)<1e-9: continue
            gx,gy=np.meshgrid(np.arange(x0,x1+1)+0.5,np.arange(y0,y1+1)+0.5)
            l0=((ys[1]-ys[2])*(gx-xs[2])+(xs[2]-xs[1])*(gy-ys[2]))/den
            l1=((ys[2]-ys[0])*(gx-xs[2])+(xs[0]-xs[2])*(gy-ys[2]))/den
            l2=1-l0-l1
            m=(l0>=-1e-3)&(l1>=-1e-3)&(l2>=-1e-3)
            if not m.any(): continue
            z=l0*Z[a]+l1*Z[b_]+l2*Z[c]
            sub=zb[y0:y1+1,x0:x1+1]; m&=z>sub
            if not m.any(): continue
            nrm=np.cross(P[b_]-P[a],P[c]-P[a]); nn=np.linalg.norm(nrm)
            shade=0.45+0.6*abs(np.dot(nrm/nn,L)) if nn>0 else 0.8
            if img is not None and uv is not None:
                u=l0*uv[a,0]+l1*uv[b_,0]+l2*uv[c,0]; v=l0*uv[a,1]+l1*uv[b_,1]+l2*uv[c,1]
                th,tw=img.shape[:2]
                ti=img[(np.mod(v,1)*th).astype(int)%th,(np.mod(u,1)*tw).astype(int)%tw]
                m&=ti[...,3]>0.25
                rgb=ti[...,:3]*shade
            else:
                rgb=np.zeros(m.shape+(3,))+np.array([0.5,0.5,0.5])*shade
            reg=col[y0:y1+1,x0:x1+1]
            reg[m,:3]=rgb[m]; reg[m,3]=1; sub[m]=z[m]
    return Image.fromarray((np.clip(col,0,1)*255).astype(np.uint8),'RGBA')
