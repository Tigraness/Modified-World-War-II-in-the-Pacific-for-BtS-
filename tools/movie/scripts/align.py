import numpy as np, json, sys
sp=np.load('/home/user/mv/voice/sp.npy')
MINSIL=float(sys.argv[1]) if len(sys.argv)>1 else 0.25
# speech segments separated by silences >= MINSIL
segs=[]; i=0; n=len(sp)
while i<n:
    if sp[i]:
        j=i
        while j<n and sp[j]: j+=1
        segs.append([i*0.01,j*0.01]); i=j
    else: i+=1
m=[segs[0]]
for a,b in segs[1:]:
    if a-m[-1][1]<MINSIL: m[-1][1]=b
    else: m.append([a,b])
segs=[s for s in m if s[1]-s[0]>0.12]
ph=json.load(open('/home/user/mv/voice/phrases.json'))
mor=[]; 
for k,(c,p) in enumerate(ph):
    nxt=ph[k+1][0] if k+1<len(ph) else 1195
    mor.append(nxt-c)
S=len(segs); P=len(ph)
dur=np.array([b-a for a,b in segs])
rate=dur.sum()/1195.0
INF=1e18
D=np.full((P+1,S+1),INF); D[0,0]=0; B={}
for i in range(1,P+1):
  for j in range(1,S+1):
    best=INF;arg=None
    for a in range(1,4):   # phrases merged into one group
      if i-a<0: break
      mm=sum(mor[i-a:i])
      for b in range(1,6): # segments in group
        if j-b<0: break
        d=dur[j-b:j].sum(); 
        c=D[i-a,j-b]+((d-rate*mm)/(0.25+0.35*np.sqrt(rate*mm)))**2+0.8*(a-1)+0.3*(b-1)
        if c<best: best=c;arg=(a,b)
    D[i,j]=best;B[(i,j)]=arg
i,j=P,S; groups=[]
while i>0:
    a,b=B[(i,j)]; groups.append((i-a,i,j-b,j)); i-=a; j-=b
groups.reverse()
print('rate %.3f s/mora, %d segs, cost %.1f'%(rate,S,D[P,S]))
for p0,p1,s0,s1 in groups:
    t0=segs[s0][0]; t1=segs[s1-1][1]
    if 40<t0<150: print('%7.2f-%7.2f  %s'%(t0,t1,' | '.join(ph[k][1] for k in range(p0,p1))))
