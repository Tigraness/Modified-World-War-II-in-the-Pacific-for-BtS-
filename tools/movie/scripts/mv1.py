import numpy as np; from PIL import Image
Y0,Y1,X0,X1=130,310,110,630
def L(i): return np.asarray(Image.open('/home/user/mv/frames/f%04d.png'%i).convert('RGB')).astype(np.float32)[Y0:Y1,X0:X1]
B149=np.mean([L(i) for i in (146,147,148,149)],0)
F325=L(325)
txt=(F325.mean(2)>190)&((F325.max(2)-F325.min(2))<40)
# P from black-bg frames
full=np.asarray(Image.open('/home/user/mv/frames/f0325.png').convert('RGB')).astype(np.float32)
fullT=np.zeros(full.shape[:2],bool); fullT[Y0:Y1,X0:X1]=txt
Ps=[]
for i in range(365,373):
    a=L(i); r=a[txt].mean()/F325[txt].mean(); Ps.append(a/r)
P=np.mean(Ps,0)
# alpha from fire frames 195..230 using global gain on a band outside the plate
def Lf(i): return np.asarray(Image.open('/home/user/mv/frames/f%04d.png'%i).convert('RGB')).astype(np.float32)
ref=Lf(149); band=(slice(285,330),slice(150,590))
num=np.zeros(P.shape[:2]); den=np.zeros(P.shape[:2])
for i in range(195,231,3):
    a=Lf(i); k=(ref[band]*a[band]).sum((0,1))/(ref[band]**2).sum((0,1))
    Bt=B149*k; F=L(i)
    num+=((F-P)*Bt).sum(2); den+=(Bt*Bt).sum(2)
one_minus=np.clip(num/np.maximum(den,1),0,1.2)
alphaA=1-one_minus
np.savez('/home/user/mv/work/plate.npz',P=P,alphaA=alphaA,B149=B149,F325=F325,txt=txt)
print('flat alpha', alphaA[270-Y0:278-Y0,200-X0:220-X0].mean().round(3), 'P flat', P[270-Y0:278-Y0,200-X0:220-X0].mean((0,1)).round(1))
Image.fromarray((np.clip(alphaA,0,1)*255).astype(np.uint8)).resize((1040,360)).save('/home/user/mv/work/alphaA.png')
Image.fromarray(np.clip(P,0,255).astype(np.uint8)).resize((1040,360)).save('/home/user/mv/work/P.png')
