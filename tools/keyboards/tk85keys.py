#!/usr/bin/env python3
"""The TK85's keyboard map (2026-12-13), rebuilt from a photo of the real
keyboard (scans/TK85_kbd.png, 1082x402): every key a rounded rectangle on its
place in the photo, with its dark outline, one even key grey on an even
plate; the print taken from the photo's own letters (white, yellow, blue,
one colour per letter or sign), enlarged twice and sharpened; the ZX81
graphics on the keys drawn exactly (a frame, each quarter solid, empty or
chequered, as printed); specks and a chip beside J left out; the plate
extended to the keyboard map's 2.265 ratio.

    tk85keys.py [SRC [DST]]     (default: scans/TK85_kbd.png -> png/tk85kb.png)

Then copy it to port/resources/keyboards."""
import os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kbtrace as KB
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, 'scans', 'TK85_kbd.png')
dst = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'png', 'tk85kb.png')

def find_keys(a):
    """the 40 keys' outlines (left, top, right, bottom) in the photo: the rows from
    their dark top and bottom lines, the keys from the pitch, each side on the
    darkest line nearby (the left sides of the right-hand keys are faint)"""
    # rows: top/bottom outline lines; per row the first key's left edge, the pitch, the key count
    rows=[(23,76,13,10),(123,176,64,10),(223,276,88,9),(324,377,None,None)]
    P=100.65; W0=78
    def darkest(profile, centre, span=7):
        # the darkest point (a gap between keys) within span of centre
        lo=max(int(round(centre))-span,0); hi=int(round(centre))+span+1
        seg=profile[lo:hi]; return lo+int(np.argmin(seg))
    keys=[]
    for (t,b,x0,n) in rows:
        band=a[t+8:b-7]          # the key's straight sides
        colprof=band.mean(0)
        if n is None: continue
        for i in range(n):
            l=darkest(colprof, x0+i*P); r=darkest(colprof, x0+i*P+W0-1)
            keys.append([l,t,r,b])
    # row 3's NEW LINE, row 4: from the strong lines (SHIFT, Z..M, '.', SPACE)
    band=a[223+8:276-7].mean(0)
    keys.append([darkest(band, 88+9*P), 223, darkest(band, 1064), 276])
    band=a[324+8:377-7].mean(0)
    keys.append([darkest(band,13),324,darkest(band,116),377])          # SHIFT
    for i in range(7):                                                  # Z X C V B N M
        l=darkest(band,139+i*100.7); keys.append([l,324,darkest(band,139+i*100.7+77),377])
    keys.append([darkest(band,844),324,darkest(band,915),377])          # .
    keys.append([darkest(band,945),324,darkest(band,1065),377])         # SPACE
    return keys

a=np.asarray(Image.open(src).convert('RGB')).astype(float)
H,W,_=a.shape
keys=find_keys(np.asarray(Image.open(src).convert('L')).astype(float))
S=2; RAD=6.0; RIM=1.4            # scale, corner radius and rim half-width (source pixels)
inkey=np.zeros((H,W),bool)
for l,t,r,b in keys: inkey[t+3:b-2,l+3:r-2]=True
lum=a.mean(2)
quiet=lum<70
BODY=np.median(a[inkey&quiet],0)
out_of_keys=~inkey
for l,t,r,b in keys: out_of_keys[t-3:b+4,l-3:r+4]=False
PLATE=np.median(a[out_of_keys&quiet],0)
RIMC=np.array([10.,11,12])
PLATE=np.array([29.,31,32]); BODY=np.array([43.,46,46])     # neutral, keys a little lighter than the plate
print('body',BODY,'plate',PLATE)
# local background (lighting varies): per key its own median; plate by 40-px blocks
bg=np.zeros_like(a)
bg[:]=PLATE
by=40
for y in range(0,H,by):
    for x in range(0,W,by):
        blk=a[y:y+by,x:x+by]; q=(out_of_keys&quiet)[y:y+by,x:x+by]
        if q.sum()>50: bg[y:y+by,x:x+by]=np.median(blk[q],0)
for l,t,r,b in keys:
    blk=a[t+3:b-2,l+3:r-2]; q=quiet[t+3:b-2,l+3:r-2]
    bg[t:b+1,l:r+1]=np.median(blk[q],0)
COL={'white':np.array([246.,250,250]),'yellow':np.array([222.,186,52]),'blue':np.array([66.,160,226])}
d=a-bg
alphas={}
for name,C in COL.items():
    v=C-bg; al=(d*v).sum(2)/(v*v).sum(2)
    alphas[name]=np.clip(al*1.25,0,1)          # thin strokes never reach full strength
# each pixel to one class: by hue
R,G,B=a[...,0],a[...,1],a[...,2]
cls=np.where(B-R>45,'blue',np.where((R-B>50),'yellow','white'))
# letters and signs: one colour each (the majority of their strong pixels); graphics keep theirs
anyp=np.maximum.reduce([np.clip((d*(C-bg)).sum(2)/((C-bg)**2).sum(2),0,1) for C in COL.values()])>0.2
for comp in KB.components(anyp):
    y0,y1,x0,x1=comp['y0'],comp['y1'],comp['x0'],comp['x1']
    box=(slice(y0,y1+1),slice(x0,x1+1))
    m=anyp[box]; c=cls[box][m]; strong=(lum[box][m]>100)
    nb=(c=='blue').sum(); ny=((c=='yellow')&strong).sum(); nw=((c=='white')&strong).sum()
    if nb>0.2*m.sum(): continue
    sub=cls[box]; sub[m]='yellow' if ny>nw else 'white'; cls[box]=sub
for name in COL: alphas[name]=np.where(cls==name,alphas[name],0)
# specks: tiny isolated print
tot=sum(alphas.values()); pr=tot>0.35
for comp in KB.components(pr):
    if comp['n']<14:
        y0,y1,x0,x1=comp['y0'],comp['y1'],comp['x0'],comp['x1']
        box=pr[max(y0-6,0):y1+7,max(x0-6,0):x1+7]
        if box.sum()<=comp['n']:
            for n in COL: alphas[n][max(y0-1,0):y1+2,max(x0-1,0):x1+2]=0
# marks in the photo that are not print (y0, y1, x0, x1, inclusive)
for y0,y1,x0,x1 in [(259,270,766,776)]:          # a white chip right of the J key
    for n in COL: alphas[n][y0:y1+1,x0:x1+1]=0
# the graphics squares (blue, at least 9 x 9): their pixels as they are, enlarged as squares
graph=np.zeros((H,W),bool)
for comp in KB.components(alphas['blue']>0.3):
    if comp['y1']-comp['y0']>=8 and comp['x1']-comp['x0']>=8:
        graph[comp['y0']-1:comp['y1']+2,comp['x0']-1:comp['x1']+2]=True
bl=a[...,2]-a[...,0]
GLYPHS=[]
for comp in KB.components(graph):
    y0,y1,x0,x1=comp['y0']+1,comp['y1']-1,comp['x0']+1,comp['x1']-1      # undo the 1-px margin
    Y0,X0=max(y0-4,0),max(x0-4,0)
    sub=bl[Y0:y1+5,X0:x1+5]>45                    # the frame too (fainter)
    ys,xs=np.where(sub); t,b,l,r=Y0+ys.min(),Y0+ys.max()+1,X0+xs.min(),X0+xs.max()+1   # pixel-edge box
    side=max(b-t,r-l); cy=(t+b)/2; cx=(l+r)/2; t,b,l,r=cy-side/2,cy+side/2,cx-side/2,cx+side/2
    quads=[]
    for qy in (0,1):
        for qx in (0,1):
            Y0=int(round(t+qy*side/2+1.5)); Y1=int(round(t+(qy+1)*side/2-1.5)); X0=int(round(l+qx*side/2+1.5)); X1=int(round(l+(qx+1)*side/2-1.5))
            f=(bl[Y0:Y1,X0:X1]>70).mean()
            kind='solid' if f>0.7 else ('empty' if f<0.2 else 'check')
            ph=0
            if kind=='check':
                c=side/4; sc=[0,0]
                for yy in range(Y0,Y1):
                    for xx in range(X0,X1):
                        i=int((yy+0.5-t)//c); j=int((xx+0.5-l)//c); v=1 if bl[yy,xx]>70 else -1
                        sc[(i+j)%2]+=v
                ph=0 if sc[0]>sc[1] else 1
            quads.append((kind,ph))
    # the ZX81's graphics, as printed (read from the photo by eye): quarters TL TR BL BR
    KNOWN={(1,0):'seee',(2,0):'esee',(3,0):'eees',(4,0):'eese',(5,0):'sese',(6,0):'eess',(7,0):'ssee',(8,0):'eses',
           (1,1):'esss',(2,1):'sess',(3,1):'ssse',(4,1):'sses',(5,1):'esse',(6,1):'sees',
           (1,2):'0000',(2,2):'00ee',(3,2):'ee00',(4,2):'11ss',(5,2):'ss11',(6,2):'1111'}
    row=int(round((cy-60)/100)); col=int(round((cx-(60 if row==0 else 110 if row==1 else 136)+100)/100.6))
    code=KNOWN[(col,row)]
    quads=[('solid',0) if ch=='s' else ('empty',0) if ch=='e' else ('check',int(ch)) for ch in code]
    print('  key', (col,row), code, 'side', side)
    GLYPHS.append((l,t,side,quads))
    for n in COL: alphas[n][comp['y0']:comp['y1']+1,comp['x0']:comp['x1']+1]=0
print(len(GLYPHS),'graphics')
for g in GLYPHS: print(' ', round(g[0]),round(g[1]),round(g[2],1),[q[0][0]+str(q[1]) for q in g[3]])
# the canvas: margins to the 2.265 ratio
MX=20
W2=(W+2*MX)*S; H2=int(round(W2/2.265)); MY=(H2-H*S)/2/S
print('canvas',W2,H2,'margin y',MY)
yy,xx=np.mgrid[0:H2,0:W2]
px=(xx+0.5)/S-MX; py=(yy+0.5)/S-MY          # source coordinates
img=np.zeros((H2,W2,3)); img[:]=PLATE
rng=np.random.default_rng(85)
img+=rng.normal(0,1.2,(H2,W2,1))
def sdf(l,t,r,b):
    # signed distance of every pixel to a rounded key (corner radius RAD):
    # negative inside
    cx=(l+r)/2; cy=(t+b)/2; hw=(r-l)/2; hh=(b-t)/2
    qx=np.abs(px-cx)-(hw-RAD); qy=np.abs(py-cy)-(hh-RAD)
    return np.sqrt(np.maximum(qx,0)**2+np.maximum(qy,0)**2)+np.minimum(np.maximum(qx,qy),0)-RAD
for l,t,r,b in keys:
    X0=int((l-4+MX)*S); X1=int((r+5+MX)*S); Y0=int((t-4+MY)*S); Y1=int((b+5+MY)*S)
    sub=(slice(Y0,Y1),slice(X0,X1))
    cx=(l+r)/2; cy=(t+b)/2; hw=(r-l)/2; hh=(b-t)/2
    qx=np.abs(px[sub]-cx)-(hw-RAD); qy=np.abs(py[sub]-cy)-(hh-RAD)
    dist=np.sqrt(np.maximum(qx,0)**2+np.maximum(qy,0)**2)+np.minimum(np.maximum(qx,qy),0)-RAD
    body=np.clip(0.5-(dist+RIM)*S,0,1)[...,None]          # inside the rim
    rim=np.clip(0.5-(np.abs(dist)-RIM)*S,0,1)[...,None]    # the dark outline
    region=img[sub]
    region=region*(1-body)+(BODY+rng.normal(0,0.8,region.shape[:2])[...,None])*body
    region=region*(1-rim)+RIMC*rim
    img[sub]=region
# print, enlarged and sharpened, laid on in the order blue, yellow, white
def up(al):
    im=Image.fromarray(al.astype(np.float32),'F').resize((W*S,H*S),Image.BICUBIC)
    u=np.asarray(im)
    u=np.clip((u-0.45)*2.2+0.5,0,1)

    full=np.zeros((H2,W2)); oy=int(round(MY*S)); ox=MX*S
    full[oy:oy+H*S,ox:ox+W*S]=u
    return full
for name in ('blue','yellow','white'):
    al=up(alphas[name])[...,None]
    img=img*(1-al)+COL[name]*al
# the graphics, drawn: frame, then each quarter solid, empty or chequered (4 x 4 cells)
FW=1.2; SS=4
for (l,t,side,quads) in GLYPHS:
    X0=int((l-1+MX)*S); X1=int((l+side+1+MX)*S)+1; Y0=int((t-1+MY)*S); Y1=int((t+side+1+MY)*S)+1
    yy,xx=np.mgrid[Y0*SS:Y1*SS,X0*SS:X1*SS]
    qx=(xx+0.5)/(S*SS)-MX-l; qy=(yy+0.5)/(S*SS)-MY-t          # glyph coordinates (source px)
    inside=(qx>=0)&(qx<side)&(qy>=0)&(qy<side)
    cov=inside&((qx<FW)|(qx>side-FW)|(qy<FW)|(qy>side-FW))
    c=side/4
    for k,(kind,ph) in enumerate(quads):
        oy,ox=divmod(k,2)
        inq=inside&(qy>=oy*side/2)&(qy<(oy+1)*side/2)&(qx>=ox*side/2)&(qx<(ox+1)*side/2)
        if kind=='solid': cov|=inq
        elif kind=='check': cov|=inq&(((np.floor(qy/c)+np.floor(qx/c)).astype(int)%2)==ph)
    al=cov.reshape(Y1-Y0,SS,X1-X0,SS).mean(axis=(1,3))[...,None]
    img[Y0:Y1,X0:X1]=img[Y0:Y1,X0:X1]*(1-al)+COL['blue']*al
Image.fromarray(np.clip(img,0,255).round().astype(np.uint8)).save(dst,optimize=True)
print('wrote',dst)
