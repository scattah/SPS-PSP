#!/usr/bin/env python3
"""The SPS main logo: wide chrome "SPS" in Saira Italic with a crimson-chrome "SCATTAH PORTABLE STUDIO"
tagline spanning the S's. Writes assets/brand/sps-logo.png (with mirror reflection) and
assets/brand/sps-logo-flat.png (no reflection, for small sizes). Run: python3 tools/art/make_logo.py"""
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
import numpy as np, math
import os, sys
ROOT=os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","..")
P=os.path.join(ROOT,"assets","brand","fonts","Saira-Italic.ttf")
S=2
def glyphs(text,size,weight,width,stretch,track=0):
    f=ImageFont.truetype(P,size*S); f.set_variation_by_axes([weight,width])
    m=Image.new('L',(int(size*S*len(text)*1.4)+200,int(size*S*1.6)),0); d=ImageDraw.Draw(m); x=40
    for ch in text: d.text((x,int(size*S*0.15)),ch,font=f,fill=255); x+=d.textlength(ch,font=f)+track*S
    m=m.crop(m.getbbox()); return m.resize((int(m.width*stretch),m.height),Image.LANCZOS)
def chrome(mask,stops):
    h=mask.height; y=np.linspace(0,1,h)[:,None]; cols=np.zeros((h,1,3))
    for (p0,c0),(p1,c1) in zip(stops,stops[1:]):
        sel=(y>=p0)&(y<=p1); t=((y-p0)/max(p1-p0,1e-6)).clip(0,1)
        for k in range(3): cols[...,k]=np.where(sel,c0[k]+(c1[k]-c0[k])*t,cols[...,k])
    return Image.fromarray(np.repeat(cols,mask.width,axis=1).astype(np.uint8),'RGB')

def build(reflect):
    logo=glyphs("SPS",300,230,125,2.0,track=10)
    # span of the S's along the baseline (bottom 12% of the letters)
    a=np.array(logo)>128; band=a[int(logo.height*0.88):,:]; cols=np.where(band.any(0))[0]
    bl,br=cols.min(),cols.max()
    foot=glyphs("SCATTAH PORTABLE STUDIO",62,800,125,1.35,track=6)
    # footer is italic too: fit its own baseline-to-baseline span to the S's span
    fa=np.array(foot)>128; fb=np.where(fa[int(foot.height*0.85):,:].any(0))[0]
    fspan=fb.max()-fb.min(); k=(br-bl)/fspan
    foot=foot.resize((int(foot.width*k),int(foot.height*k)),Image.LANCZOS)
    fa=np.array(foot)>128; fb=np.where(fa[int(foot.height*0.85):,:].any(0))[0]
    W=logo.width+400; H=logo.height+foot.height+700
    lx=200; ly=180; fx=lx+bl-fb.min(); fy=ly+logo.height+int(55*S*0.8)
    canvas=Image.new('RGBA',(W,H),(0,0,0,0))
    gmask=Image.new('L',(W,H),0); gmask.paste(logo,(lx,ly)); gmask.paste(foot,(fx,fy))
    glow=gmask.filter(ImageFilter.GaussianBlur(40*S)).point(lambda v:int(min(255,v*1.3)))
    canvas=Image.composite(Image.new('RGBA',(W,H),(232,32,63,255)),canvas,glow)
    canvas.putalpha(ImageChops.lighter(canvas.getchannel('A'),glow))
    ol=Image.new('L',(W,H),0); ol.paste(logo,(lx,ly)); ol=ol.filter(ImageFilter.MaxFilter(9))
    canvas.paste(Image.new('RGBA',(W,H),(25,8,14,255)),(0,0),ol)
    canvas.paste(chrome(logo,[(0,(255,255,255)),(0.38,(205,214,228)),(0.5,(70,78,98)),(0.56,(150,160,180)),(0.8,(240,244,250)),(1,(170,178,195))]),(lx,ly),logo)
    edge=np.array(ImageChops.subtract(logo,logo.filter(ImageFilter.MinFilter(5)))); edge[logo.height//2:,:]=0
    canvas.paste(Image.new('RGBA',logo.size,(255,255,255,255)),(lx,ly),Image.fromarray(edge))
    fo=Image.new('L',(W,H),0); fo.paste(foot,(fx,fy)); fo=fo.filter(ImageFilter.MaxFilter(5))
    canvas.paste(Image.new('RGBA',(W,H),(30,6,12,255)),(0,0),fo)
    canvas.paste(chrome(foot,[(0,(255,140,155)),(0.45,(232,32,63)),(0.55,(120,8,28)),(1,(255,70,95))]),(fx,fy),foot)
    fl=Image.new('L',(W,H),0); cy=ly+int(logo.height*0.42)
    ImageDraw.Draw(fl).ellipse((lx-60,cy-6,lx+logo.width+60,cy+6),fill=255); fl=fl.filter(ImageFilter.GaussianBlur(5))
    canvas=Image.composite(Image.new('RGBA',(W,H),(255,255,255,255)),canvas,fl.point(lambda v:int(v*0.55)))
    def sparkle(x,y,r):
        sp=Image.new('L',(W,H),0); sd=ImageDraw.Draw(sp)
        for a0 in (0,math.pi/2):
            c,s_=math.cos(a0),math.sin(a0); c2,s2=math.cos(a0+math.pi/2),math.sin(a0+math.pi/2)
            sd.polygon([(x+c*r,y+s_*r),(x+c2*r*.12,y+s2*r*.12),(x-c*r,y-s_*r),(x-c2*r*.12,y-s2*r*.12)],fill=255)
        sd.ellipse((x-r*.25,y-r*.25,x+r*.25,y+r*.25),fill=255); return sp.filter(ImageFilter.GaussianBlur(1.5))
    for x,y,r in [(lx+logo.width*.83,ly+18,70),(lx+logo.width*.12,ly+logo.height-10,48),(lx+logo.width*.5,ly+logo.height*.08,34)]:
        sp=sparkle(int(x),int(y),r); canvas=Image.composite(Image.new('RGBA',(W,H),(255,255,255,255)),canvas,sp)
        canvas.putalpha(ImageChops.lighter(canvas.getchannel('A'),sp))
    if reflect:
        body=canvas.crop((0,ly-20,W,fy+foot.height+20)); ref=body.transpose(Image.FLIP_TOP_BOTTOM)
        grad=Image.linear_gradient('L').resize(ref.size).point(lambda v:int(max(0,140-v)*0.5))
        ref.putalpha(ImageChops.multiply(ref.getchannel('A'),grad)); canvas.alpha_composite(ref,(0,fy+foot.height+40))
    bb=canvas.getbbox(); canvas=canvas.crop((max(0,bb[0]-30),max(0,bb[1]-30),min(W,bb[2]+30),min(H,bb[3]+30)))
    return canvas.resize((canvas.width//S,canvas.height//S),Image.LANCZOS)

if __name__=="__main__":
    b=os.path.join(ROOT,"assets","brand")
    build(True).save(os.path.join(b,"sps-logo.png"))
    build(False).save(os.path.join(b,"sps-logo-flat.png"))
    print("logo done")
