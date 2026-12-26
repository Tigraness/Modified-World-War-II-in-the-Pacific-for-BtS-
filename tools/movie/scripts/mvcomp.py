import numpy as np; from PIL import Image
from scipy import ndimage
Y0,Y1,X0,X1=130,310,110,630
d=np.load('/home/user/mv/work/plate.npz'); P=d['P']; B149=d['B149']
a=np.load('/home/user/mv/work/alpha325.npz')['a']
c=np.load('/home/user/mv/work/clean.npz'); Pc=c['Pc']; Ac=c['Ac']
E=(np.abs(Pc-P).sum(2)>0.5)|(np.abs(Ac-a)>0.005)      # pixels whose plate changes
E=ndimage.binary_dilation(E,iterations=1)
E&=np.ones_like(E)
foot=(np.abs(P-Pc).max(2)>6)|(np.abs(a-Ac)>0.06)
foot=ndimage.binary_dilation(foot,iterations=1)
Kn=(~foot)&(a<0.8)
fs=np.load('/home/user/mv/work/fade.npy')
def fade(i):
    if i<152: return 0.0
    if i<186: return (i-152)/34.0
    if i<360: return 1.0
    return float(fs[i-140])
def nconv1(img,mask,s):
    w=ndimage.gaussian_filter(mask.astype(np.float32),s)
    out=np.stack([ndimage.gaussian_filter(img[...,k]*mask,s) for k in range(3)],-1)
    return out/np.maximum(w,1e-6)[...,None],w
def nconv(img,mask,s):
    out,w=nconv1(img,mask,s)
    for s2 in (s*2.5,s*6,s*15):
        o2,w2=nconv1(img,mask,s2)
        t=np.clip(w/0.15,0,1)[...,None]
        out=out*t+o2*(1-t); w=np.maximum(w,w2)
    return out
B149lp=np.stack([ndimage.gaussian_filter(B149[...,k],3) for k in range(3)],-1); B149hp=B149-B149lp
def fix_plate(full,i):
    f=fade(i)
    if f<=0: return full
    F=full[Y0:Y1,X0:X1].astype(np.float32)
    B=(F-f*P)/np.maximum(1-f*a,0.05)[...,None]
    known=Kn&np.isfinite(B).all(2)&(B.min(2)>-8)&(B.max(2)<263)
    B=np.clip(B,0,255)
    region=ndimage.binary_dilation(E,iterations=12)
    k2=known&region
    lp=nconv(np.where(k2[...,None],B,0),k2,4.0)
    # how much of frame 149's fine texture is still in today's background
    Blp=nconv(np.where(k2[...,None],B,0),k2,3.0)
    hpB=(B-Blp)[k2]; hp0=B149hp[k2]
    cc=float(np.clip((hpB*hp0).sum()/max((hp0*hp0).sum(),1),0,1.2)) if i<290 else 0.0
    Bf=np.clip(np.where(known[...,None],B,lp+cc*B149hp),0,255)
    # outliers among the 'known' pixels (noise amplified by the division): use the smooth value
    bad=known&(np.abs(B-lp).max(2)>70)
    Bf[bad]=np.clip(lp+cc*B149hp,0,255)[bad]
    G=(1-f*Ac[...,None])*Bf+f*Pc
    out=full.astype(np.float32).copy()
    sub=out[Y0:Y1,X0:X1]
    sub[E]=G[E]
    return out
