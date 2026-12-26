import numpy as np; from PIL import Image
Y0,Y1,X0,X1=130,310,110,630
d=np.load('/home/user/mv/work/plate.npz'); P=d['P']; F=d['F325']
H,W=P.shape[:2]
# plate support: where P is not ~0
sup=P.max(2)>6
from scipy import ndimage
sup=ndimage.binary_dilation(sup,iterations=3)
B=F.copy()
m=sup[...,None]
for _ in range(3000):
    avg=(np.roll(B,1,0)+np.roll(B,-1,0)+np.roll(B,1,1)+np.roll(B,-1,1))/4
    B=np.where(m,avg,B)
Rch=lambda x:x[...,0]
a=1-(Rch(F)-Rch(P))/np.maximum(Rch(B),1)
a=np.clip(a,0,1)
np.savez('/home/user/mv/work/alpha325.npz',a=a,Bred=B,sup=sup)
reg=(slice(160-Y0,190-Y0),slice(150-X0,280-X0))
p=P[reg].mean(2); aa=a[reg]
wm=p>p.mean()+8; fl=p<p.mean()-3
print('flat',P[reg][fl].mean(0).round(1),np.median(aa[fl]).round(3),' wm',P[reg][wm].mean(0).round(1),np.median(aa[wm]).round(3))
Image.fromarray((a*255).astype(np.uint8)).resize((1040,360)).save('/home/user/mv/work/alpha325.png')
