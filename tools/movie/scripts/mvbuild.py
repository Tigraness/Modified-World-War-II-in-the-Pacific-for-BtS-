import sys,os; sys.path.insert(0,'/home/user/glscripts')
import numpy as np; from PIL import Image
from mvcomp import fix_plate, fade
HOLD=int(os.environ.get('HOLD','325'))
OUT=os.environ.get('OUT','/home/user/mv/out')
ONLY=os.environ.get('ONLY')
os.makedirs(OUT,exist_ok=True)
t=np.load('/home/user/mv/work/title.npz'); tm,tc,ts=t['m'],t['col'],t['sh']
q=np.load('/home/user/mv/work/quote.npz'); qm,qc,qs=q['m'],q['col'].astype(np.float32),q['sh'].astype(np.float32)
NQ=len(qm)
QSTART=236; QSTEP=15; QFADE=22
def qalpha(o,k):
    s=QSTART+QSTEP*k+(18 if k==NQ-1 else 0)
    return float(np.clip((o-s)/QFADE,0,1))
def src_of(o):
    if o<=334: return o
    if o<335+HOLD: return 330
    return o-HOLD
N=460+HOLD
# soft darkening behind the quote, for readability over the fire
yy=np.arange(468)[:,None]*np.ones((1,720)); xx=np.ones((468,1))*np.arange(720)[None,:]
band=np.clip(1-np.abs(yy-382)/95,0,1)**1.2*np.clip(1-np.abs(xx-360)/330,0,1)**0.7*0.38
cache={}
frames=range(1,N+1) if not ONLY else [int(v) for v in ONLY.split(',')]
for o in frames:
    s=src_of(o)
    if s not in cache:
        full=np.asarray(Image.open('/home/user/mv/frames/f%04d.png'%s).convert('RGB')).astype(np.float32)
        g=fix_plate(full,s)
        f=fade(s)
        if f>0:
            g=g*(1-f*ts[...,None]); g=g*(1-f*tm[...,None])+f*tm[...,None]*tc
        cache={s:(g,f)} if s!=330 else {**cache, s:(g,f)}
    g,f=cache[s]
    g=g.copy()
    # quote: appears line by line on the output clock, fades out with the plate
    qa=[qalpha(o,k)*(f if o>=335+HOLD else 1.0) for k in range(NQ)]
    if max(qa)>0:
        ba=max(qa)*band
        g=g*(1-ba[...,None])
        for k in range(NQ):
            if qa[k]<=0: continue
            g=g*(1-qa[k]*qs[k][...,None]); g=g*(1-qa[k]*qm[k][...,None])+qa[k]*qm[k][...,None]*qc[k]
    Image.fromarray(np.clip(g+0.5,0,255).astype(np.uint8)).save('%s/o%04d.png'%(OUT,o-1))
print('frames',N)
