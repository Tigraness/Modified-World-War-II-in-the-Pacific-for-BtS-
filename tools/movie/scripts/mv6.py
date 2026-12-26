# plate fade f_t for each source frame
import numpy as np; from PIL import Image
Y0,Y1,X0,X1=130,310,110,630
d=np.load('/home/user/mv/work/plate.npz'); P=d['P']; txt=d['txt']; B149=d['B149']
def L(i): return np.asarray(Image.open('/home/user/mv/frames/f%04d.png'%i).convert('RGB')).astype(np.float32)[Y0:Y1,X0:X1]
f={}
Pt=P[txt]; Bt=B149[txt]
for i in range(140,461):
    F=L(i)[txt]
    if i<240:
        v=((F-Bt)*(Pt-Bt)).sum()/((Pt-Bt)**2).sum()
    else:
        v=(F*Pt).sum()/(Pt*Pt).sum()
    f[i]=float(np.clip(v,0,1))
fs=np.array([f[i] for i in range(140,461)])
np.save('/home/user/mv/work/fade.npy',fs)
print(' '.join('%d:%.2f'%(i,f[i]) for i in range(140,461,5)))
