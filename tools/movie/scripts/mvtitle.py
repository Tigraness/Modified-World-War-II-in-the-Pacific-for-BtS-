import numpy as np; from PIL import Image, ImageDraw, ImageFont, ImageFilter
from scipy import ndimage
FONT='/home/user/fonts/TenorSans.ttf'
W,H=720,468
# per-row colour of the original title (absolute rows 227..262), measured from frame 325
ROWS={227:(149,119,109),228:(142,127,125),229:(143,127,125),230:(144,135,134),231:(145,135,134),232:(150,140,138),233:(155,146,144),234:(165,154,151),235:(171,157,153),236:(186,168,163),237:(203,184,179),238:(186,174,173),239:(195,183,182),240:(207,196,194),241:(207,196,195),242:(214,203,201),243:(219,206,205),244:(219,207,205),245:(219,207,205),246:(198,187,185),247:(218,207,204),248:(222,212,211),249:(217,207,206),250:(193,183,181),251:(208,199,199),252:(205,196,194),253:(202,192,191),254:(199,188,188),255:(181,170,169),256:(188,178,178),257:(183,173,173),258:(174,161,159),259:(178,164,162),260:(178,161,156),261:(160,143,139),262:(131,111,108)}
def rowcolor(y):
    ys=np.array(sorted(ROWS)); c=np.array([ROWS[k] for k in ys],float)
    return np.stack([np.interp(y,ys,c[:,k]) for k in range(3)],-1)
def title_mask(text_parts, cap_top=227, base=262, center_x=364, stroke=3, ss=4, xscale=1.13):
    """text_parts: list of (string, 'big'|'small'); returns antialiased mask (H,W) float"""
    big_h=(base-cap_top)*ss; sm_h=(base-236)*ss
    fb=ImageFont.truetype(FONT,10); 
    # find font sizes whose cap height matches
    def size_for(h):
        for s in range(10,400):
            f=ImageFont.truetype(FONT,s); bb=f.getbbox('H')
            if bb[3]-bb[1]>=h: return f
    Fb=size_for(big_h); Fs=size_for(sm_h)
    canvas=Image.new('L',(W*ss,H*ss),0); d=ImageDraw.Draw(canvas)
    # measure
    track=int(1.0*ss)
    items=[]; x=0
    for s,kind in text_parts:
        f=Fb if kind=='big' else Fs
        if kind=='plus': f=Fs
        for ch in s:
            if ch==' ': x+=int(Fb.getlength(' ')*0.9); continue
            bb=f.getbbox(ch); items.append((x,ch,f)); x+=f.getlength(ch)+track
    total=x-track
    x0=center_x*ss-total/2
    for xx,ch,f in items:
        bb=f.getbbox('H'); top=bb[1]
        d.text((x0+xx, base*ss-bb[3]),ch,font=f,fill=255,stroke_width=stroke,stroke_fill=255)
    # widen the letters around the centre (the original lettering is wider than Tenor Sans)
    cw=int(W*ss*xscale); wide=canvas.resize((cw,H*ss),Image.LANCZOS)
    left=(cw-W*ss)//2 + int((center_x*ss)*(xscale-1)) - int((W*ss/2)*(xscale-1))
    canvas=wide.crop((int(center_x*ss*xscale-center_x*ss),0,int(center_x*ss*xscale-center_x*ss)+W*ss,H*ss))
    m=canvas.resize((W,H),Image.LANCZOS)
    return np.asarray(m).astype(np.float32)/255.0
def render_title(mask):
    yy=np.arange(H)[:,None]*np.ones((1,W))
    col=rowcolor(yy)
    # bevel: light from top-left
    sm=ndimage.gaussian_filter(mask,1.0)
    gy=np.gradient(sm,axis=0); gx=np.gradient(sm,axis=1)
    shade=(-gx-gy)   # >0 on top-left facing edges? gradient points inward at edges
    col=col*(1+0.0*shade[...,None])
    col=np.clip(col+ (shade*120)[...,None],0,255)
    col=np.clip((col-170)*1.25+182,0,255)
    # dark outline + soft drop shadow (the original has a dark halo about 4 px wide, offset down-right)
    sh=ndimage.shift(ndimage.gaussian_filter(ndimage.binary_dilation(mask>0.3,iterations=1).astype(np.float32),2.2),(1.6,1.6))
    sh=np.clip(sh*0.95,0,0.8)
    return col,sh
if __name__=='__main__':
    m=title_mask([('P','big'),('ACIFIC','small'),(' ',None),('W','big'),('AR','small'),('+','plus')])
    col,sh=render_title(m)
    np.savez('/home/user/mv/work/title.npz',m=m,col=col,sh=sh)
    ys,xs=np.where(m>0.5); print('title bbox',xs.min(),xs.max(),ys.min(),ys.max())
