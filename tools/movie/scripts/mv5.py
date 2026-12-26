import numpy as np; from PIL import Image
Y0,Y1,X0,X1=130,310,110,630
P=np.load('/home/user/mv/work/plate.npz')['P']; a=np.load('/home/user/mv/work/alpha325.npz')['a']
YT,YB=221,271; XA,XB=158,572
# watermark strokes: (edge type, x at y=219, x at y=272, width)
def lin(x219,x272):
    k=(x272-x219)/53.0
    return lambda y: x219+k*(y-219)
strokes=[]
for dx in (0,164):
    f=lin(167,181); strokes.append((lambda y,f=f,dx=dx:f(y)+dx, 12))       # left edge, width
    f=lin(212,199); strokes.append((lambda y,f=f,dx=dx:f(y)-10+dx, 10))
    f=lin(230,243); strokes.append((lambda y,f=f,dx=dx:f(y)+dx, 11))
    f=lin(275,261); strokes.append((lambda y,f=f,dx=dx:f(y)-11+dx, 11))
strokes.append((lambda y:493.0,12)); strokes.append((lambda y:558.0,12))
def coverage(y):
    xs=np.arange(X1-X0)+X0
    cov=np.zeros(len(xs))
    for f,w in strokes:
        l=f(y)+0.5; r=l+w   # pixel x covers [x, x+1)
        c=np.clip(np.minimum(xs+1,r)-np.maximum(xs,l),0,1)
        cov=np.maximum(cov,c)
    return cov
# reference colours: flat and watermark, at a top row and a bottom row
def refs(y):
    cov=coverage(y); row=P[y-Y0]; ar=a[y-Y0]
    sel=(np.arange(X1-X0)+X0>=XA)&(np.arange(X1-X0)+X0<=XB)
    fl=sel&(cov==0); wm=sel&(cov==1)
    return np.median(row[fl],0),np.median(row[wm],0),np.median(ar[fl]),np.median(ar[wm])
top=refs(219-0); bot=refs(276)
print('top',[np.round(v,2) for v in top]); print('bot',[np.round(v,2) for v in bot])
Pc=P.copy(); Ac=a.copy()
for y in range(YT,YB+1):
    t=(y-219)/(276-219)
    Pf=(1-t)*top[0]+t*bot[0]; Pw=(1-t)*top[1]+t*bot[1]; af=(1-t)*top[2]+t*bot[2]; aw=(1-t)*top[3]+t*bot[3]
    cov=coverage(y)
    for x in range(XA,XB+1):
        c=cov[x-X0]
        px=P[y-Y0,x-X0]; L=px.mean(); 
        if px[0]-px[2]>90 and L>100: continue          # logo gold: keep
        if (x<160 or x>584) and (a[y-Y0,x-X0]>0.62 or (L>80 and (px.max()-px.min())<50)): continue   # side stars: keep
        if y<=223 and L>100: continue                   # logo letters above the title: keep
        Pc[y-Y0,x-X0]=Pf*(1-c)+Pw*c; Ac[y-Y0,x-X0]=af*(1-c)+aw*c
for y in range(YT,YB+1):
    for x in range(0):
        px=P[y-Y0,x-X0]; L=px.mean()
        if a[y-Y0,x-X0]>0.62 or (L>40 and (px.max()-px.min())<50): continue
        Pc[y-Y0,x-X0]=0; Ac[y-Y0,x-X0]=0
np.savez('/home/user/mv/work/clean.npz',Pc=Pc,Ac=Ac)
b=Pc[215-Y0:280-Y0,150-X0:600-X0]; o=P[215-Y0:280-Y0,150-X0:600-X0]
Image.fromarray(np.clip(np.vstack([o,b])*1.6,0,255).astype(np.uint8)).resize((1350,390),Image.NEAREST).save('/home/user/mv/work/bandcmp.png')
