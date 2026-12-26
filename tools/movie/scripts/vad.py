import numpy as np, wave
w=wave.open('/home/user/mv/voice/full16.wav'); x=np.frombuffer(w.readframes(w.getnframes()),np.int16).astype(np.float32)/32768
hop=160; n=len(x)//hop
e=np.array([np.sqrt(np.mean(x[i*hop:(i+1)*hop]**2))+1e-9 for i in range(n)])
db=20*np.log10(e); ref=np.percentile(db,95)
sp=db>ref-30
# smooth: fill gaps <0.15s
import scipy.ndimage as nd
sp=nd.binary_closing(sp,np.ones(15))
idx=np.where(sp)[0]; t0,t1=idx[0]*0.01,idx[-1]*0.01
print('speech from %.2f to %.2f'%(t0,t1),'ref',ref)
cs=np.cumsum(sp)*0.01; tot=cs[-1]
for f in (0.3364,0.4469):
    k=np.searchsorted(cs,f*tot); print(f,'-> %.2f s'%(k*0.01))
np.save('/home/user/mv/voice/sp.npy',sp)
