import numpy as np; from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage
W,H=720,468
LINES=["\u201c... Moreover, the enemy has begun to employ a new and most cruel",
       "bomb, the power of which to do damage is indeed incalculable,",
       "taking the toll of many innocent lives. Should we continue to fight,",
       "it would not only result in an ultimate collapse and obliteration",
       "of the Japanese nation, but also it would lead to the total",
       "extinction of human civilization.\u201d"]
ATTR="Emperor Hirohito, surrender broadcast, 15 August 1945"
def render(top=309, size=15, lead=20, ss=4):
    f=ImageFont.truetype('/home/user/fonts/TenorSans.ttf',size*ss)
    fa=ImageFont.truetype('/home/user/fonts/CormorantItalic.ttf',int(size*1.05)*ss)
    masks=[]; boxes=[]
    for k,t in enumerate(LINES+[ATTR]):
        c=Image.new('L',(W*ss,H*ss),0); d=ImageDraw.Draw(c)
        font=fa if k==len(LINES) else f
        y=(top+lead*k+(6 if k==len(LINES) else 0))*ss
        w=d.textlength(t,font=font)
        d.text((W*ss/2-w/2,y),t,font=font,fill=255,stroke_width=1 if k<len(LINES) else 0,stroke_fill=255)
        m=np.asarray(c.resize((W,H),Image.LANCZOS)).astype(np.float32)/255
        masks.append(m)
    return masks
def colorize(m,k,nl):
    ys,xs=np.where(m>0.05)
    y0,y1=ys.min(),ys.max()
    yy=np.arange(H)[:,None]*np.ones((1,W))
    t=np.clip((yy-y0)/max(y1-y0,1),0,1)
    # silver: bright upper half, slightly darker lower, like the title
    v=np.interp(t,[0,0.15,0.55,0.8,1],[196,226,236,206,180])
    col=np.stack([v*1.0,v*0.955,v*0.94],-1)
    if k==nl: col=np.stack([v*0.93,v*0.86,v*0.78],-1)   # attribution a little warmer, like the gold in the logo but muted
    sh=ndimage.shift(ndimage.gaussian_filter(ndimage.binary_dilation(m>0.25,iterations=1).astype(np.float32),1.8),(1.2,1.2))
    sh=np.clip(sh*1.0,0,0.85)
    return col,sh
if __name__=='__main__':
    ms=render(top=306, size=13, lead=16.5); out=[]   # build 34: smaller, so Civ4's 16:9 crop (about 31 px off top and bottom) keeps every line
    for k,m in enumerate(ms):
        col,sh=colorize(m,k,len(ms)-1); out.append((m,col,sh))
    np.savez_compressed('/home/user/mv/work/quote.npz',m=np.stack([o[0] for o in out]),col=np.stack([o[1] for o in out]).astype(np.float16),sh=np.stack([o[2] for o in out]).astype(np.float16))
    allm=np.max(np.stack([o[0] for o in out]),0); ys,xs=np.where(allm>0.3); print('quote bbox',xs.min(),xs.max(),ys.min(),ys.max())
