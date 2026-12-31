#!/usr/bin/env python3
"""The Lambda 8300's keyboard map (2026-12-13), from a photo of the real
computer (scans/Lambda8300.png, 1600x1200): the keyboard panel's four edges
fitted (the photo was turned about half a degree and slightly keystoned),
straightened by one perspective correction at 1.5 times the size, cut to
the keyboard map's 2.265 ratio (the panel, a little of the cream bezel at
the sides, the case above and below); the top band down to the bezel made
one smooth cream; the keys' outlines evened by a small median (all but the
print), a few white specks filled; dust removed (small specks,
lighter and less green than around them; the print, the yellow graphics
and POWER kept, and the light green tabs above the keys left alone);
sharpened a little, the tabs' dark green words more.

    lambda8300.py [SRC [DST]]   (default: scans/Lambda8300.png -> png/lambdakb.png)

Then copy it to port/resources/keyboards.  The installed map was then
retouched by hand (key rims, specks), and on 2026-12-29 again by hand, the
tabs' light green paint and the key faces each made one even colour (their
print, edges and fine grain kept), the LINE NO. tab's dots taken out and
small light specks filled, then retouched by hand once more: running this
again overwrites all that.  The panel edges in straighten()
were fitted on the photo (sub-pixel cream/dark crossings, least squares)."""
import os, sys
import numpy as np
from PIL import Image, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kbtrace as KB
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, 'scans', 'Lambda8300.png')
DST = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'png', 'lambdakb.png')

def straighten(src, S=1.5, PAD=80):
    """the photo straightened: the panel at (PAD*S, PAD*S), w*S wide"""
    # plate edges fitted by edges.py: y = m x + c (top, bottom); x = m y + c (left, right)
    T=(0.009627,439.844); Bo=(0.003935,898.369); L=(-0.008696,167.559); Rt=(-0.012741,1417.521)
    def cross(h,v):   # y=mh x+ch, x=mv y+cv
        y=(h[0]*v[1]+h[1])/(1-h[0]*v[0]); return (v[0]*y+v[1], y)
    tl,tr,bl,br=cross(T,L),cross(T,Rt),cross(Bo,L),cross(Bo,Rt)
    print('corners',tl,tr,bl,br)
    w=(np.hypot(tr[0]-tl[0],tr[1]-tl[1])+np.hypot(br[0]-bl[0],br[1]-bl[1]))/2
    h=(np.hypot(bl[0]-tl[0],bl[1]-tl[1])+np.hypot(br[0]-tr[0],br[1]-tr[1]))/2
    print('plate',w,h,w/h)
    W=int(round((w+2*PAD)*S)); Hh=int(round((h+2*PAD)*S))
    # output (u,v) -> plate coords (u/S-PAD, v/S-PAD) -> source via homography plate rect -> corners
    dst=[(0,0),(w,0),(0,h),(w,h)]; srcp=[tl,tr,bl,br]
    A=[];bv=[]
    for (u,v),(x,y) in zip(dst,srcp):
        A.append([u,v,1,0,0,0,-u*x,-v*x]); bv.append(x)
        A.append([0,0,0,u,v,1,-u*y,-v*y]); bv.append(y)
    hcoef=np.linalg.solve(np.array(A,float),np.array(bv,float))
    # compose with output scaling/offset: plate u = U/S - PAD
    a,b,c,d,e,f,g,hh=hcoef
    M=np.array([[a,b,c],[d,e,f],[g,hh,1.0]])@np.array([[1/S,0,-PAD],[0,1/S,-PAD],[0,0,1]])
    M/=M[2,2]
    out=src.transform((W,Hh),Image.PERSPECTIVE,tuple(M.flatten()[:8]),Image.BICUBIC)
    return out, w*S

def cut(im, platew, S=1.5, PAD=80):
    """the panel with 20 px (photo) of bezel each side, at the map's ratio,
    its bottom on the case's lower edge"""
    x0 = round(PAD*S - 30); x1 = round(PAD*S + platew + 30)
    h = round((x1 - x0) / 2.265); y1 = 860; y0 = y1 - h
    return im.crop((x0, y0, x1, y1))

def finish(im):
    """The cropped photograph cleaned up into the map: the steps below."""
    a=np.asarray(im).astype(float); H,W,_=a.shape
    # 1. the top band, down to the bezel's shadow: one smooth cream.  The
    # case's sloping top (rows 0-62) and the front (63-109, with dust and a
    # seam between them) become the front's colour: per column its median
    # over rows 70-105, smoothed widely across (the light falls off a little
    # to the left), the same in every row but for a faint rise downwards,
    # with fresh fine grain; rows 104-111 blend into the photo.
    B0,B1,END=70,106,112
    col=np.median(a[B0:B1],axis=0)                     # W x 3
    k=np.ones(301)/301
    for c in range(3): col[:,c]=np.convolve(np.pad(col[:,c],150,mode='edge'),k,'valid')
    rng=np.random.default_rng(8300)
    for y in range(END):
        rise=(y-88)*0.06                               # a faint gradient, as on the front
        row=col+rise+rng.normal(0,1.1,(W,1))
        wgt=1.0 if y<104 else (END-y)/8.0
        a[y]=a[y]*(1-wgt)+row*wgt
    TOP=63
    # 2. dust: small light specks on the panel and keys, lighter than their surroundings
    lum=a.mean(2)
    med=np.asarray(Image.fromarray(np.clip(a,0,255).astype(np.uint8)).filter(ImageFilter.MedianFilter(11))).astype(float)
    mlum=med.mean(2)
    sat=a.max(2)-a.min(2)
    excess=lum-mlum
    GR=a[...,1]-a[...,0]; mGR=med[...,1]-med[...,0]
    # dust is grey: lighter than around it and less green (the dark green words
    # above the keys, and the light green between their letters, stay green)
    cand=(excess>8)&((mGR-GR)>9)&(lum<200)
    # on the dark panel (no print there but POWER) any light speck
    cand|=(mlum<60)&(excess>9)&(lum<200)
    cand&=(np.arange(H)[:,None]>TOP+60)
    # the light green tabs above the keys (their dark green words: DELETE,
    # BREAK, GRAPHICS, the arrows...) are left alone: between the letters
    # the median is darker, and patches there blurred the words
    m21=np.asarray(Image.fromarray(np.clip(a,0,255).astype(np.uint8)).filter(ImageFilter.MedianFilter(21))).astype(float)
    tab=(m21.mean(2)>76)&((m21[...,1]-m21[...,0])>38)&(m21[...,0]<130)
    tab=np.asarray(Image.fromarray((tab*255).astype(np.uint8)).filter(ImageFilter.MaxFilter(13)))>0
    cand&=~tab
    cand[165:265,1725:1855]=False         # POWER and its LED
    removed=0
    mask=np.zeros((H,W),bool)
    for comp in KB.components(cand):
        if comp['n']<=60 and (comp['y1']-comp['y0'])<14 and (comp['x1']-comp['x0'])<14:
            mask[comp['y0']-1:comp['y1']+2,comp['x0']-1:comp['x1']+2]|=True
            removed+=1
    # keep print: never touch near bright white or yellow print
    prt=(lum>185)|(((a[...,0]-a[...,2])>40)&(lum>85))     # white print, and the yellow graphics and LED
    protect=np.asarray(Image.fromarray((prt*255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5)))>0
    mask&=~protect
    a[mask]=med[mask]
    out=Image.fromarray(np.clip(a,0,255).round().astype(np.uint8))
    # 3. outlines: a small median (5 x 5) over all but the print evens out
    # the keys' ragged edges and dotted rims and takes off the white dots
    # (too bright for the dust rule); the print (white or yellow, in pieces
    # of more than 40 pixels) and the tabs' words keep the photo
    o=np.asarray(out).astype(float)
    ol=o.mean(2)
    big=(ol>150)|(((o[...,0]-o[...,2])>40)&(ol>85))
    keep=np.zeros((H,W),bool)
    for comp in KB.components(big):
        if comp['n']>40:
            keep[comp['y0']:comp['y1']+1,comp['x0']:comp['x1']+1]|=big[comp['y0']:comp['y1']+1,comp['x0']:comp['x1']+1]
    keep=np.asarray(Image.fromarray((keep*255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5)))>0
    keep|=tab
    keep[:TOP+50]=True                               # the case above the panel
    m5=np.asarray(out.filter(ImageFilter.MedianFilter(5))).astype(float)
    o[~keep]=m5[~keep]
    # white specks left, too bright for the dust rule, in three areas (rows
    # y0-y1, columns x0-x1 of the map): the left SHIFT, the LINE NO. tab, the
    # right SHIFT.  Only the specks' own pixels (much lighter than around
    # them, in pieces of up to 30 pixels: not the letters) are filled.
    AREAS=[(600,722,115,315),(604,642,476,600),(600,722,1622,1805)]
    ol=o.mean(2)
    m11=np.asarray(Image.fromarray(o.round().astype(np.uint8)).filter(ImageFilter.MedianFilter(11))).astype(float)
    for y0,y1,x0,x1 in AREAS:
        sub=(ol-m11.mean(2))[y0:y1+1,x0:x1+1]>35
        fill=np.zeros_like(sub)
        for comp in KB.components(sub):
            if comp['n']<=30:
                fill[comp['y0']:comp['y1']+1,comp['x0']:comp['x1']+1]|=sub[comp['y0']:comp['y1']+1,comp['x0']:comp['x1']+1]
        fill=np.asarray(Image.fromarray((fill*255).astype(np.uint8)).filter(ImageFilter.MaxFilter(3)))>0
        blk=o[y0:y1+1,x0:x1+1]; blk[fill]=m11[y0:y1+1,x0:x1+1][fill]
    out=Image.fromarray(o.round().astype(np.uint8))
    soft=out.filter(ImageFilter.UnsharpMask(radius=1.6,percent=60,threshold=2))
    crisp=out.filter(ImageFilter.UnsharpMask(radius=1.4,percent=170,threshold=1))   # the tabs' words
    w=np.asarray(Image.fromarray((tab*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(3))).astype(float)[...,None]/255
    out=Image.fromarray(np.clip(np.asarray(soft)*(1-w)+np.asarray(crisp)*w,0,255).round().astype(np.uint8))
    return out

src = Image.open(SRC).convert('RGB')
im, platew = straighten(src)
out = finish(cut(im, platew))
Image.frombytes('RGB', out.size, out.tobytes()).save(DST, optimize=True)
print('wrote', DST, out.size)
