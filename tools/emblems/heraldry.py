"""Invented heraldry for the armies of the War of Attrition: made-up creatures and machines in relief. All drawn here from curves; nothing comes from the game's files or from real flags, faiths, parties or brands."""
import math, random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageChops
SS=2
mix=lambda a,b,t:tuple(int(a[i]+(b[i]-a[i])*t) for i in range(3))
STEEL=((236,242,248),(92,104,122)); GOLD=((255,226,128),(150,92,22)); IRON=((120,130,146),(34,38,48)); BONE=((252,244,220),(168,142,100)); INK=(10,10,16); BRASS=((240,190,96),(112,66,24))
def spline(q,closed=True,n=10):
    """A smooth curve through the points (Catmull-Rom)."""
    m=len(q); out=[]; g=(lambda i:q[i%m]) if closed else (lambda i:q[max(0,min(m-1,i))])
    for i in range(m if closed else m-1):
        a,b,c,d=g(i-1),g(i),g(i+1),g(i+2)
        for k in range(n):
            t=k/n; out.append(tuple(.5*(2*b[j]+(c[j]-a[j])*t+(2*a[j]-5*b[j]+4*c[j]-d[j])*t*t+(3*b[j]-a[j]-3*c[j]+d[j])*t**3) for j in (0,1)))
    return out if closed else out+[q[-1]]
def limb(q,w0,w1,n=12,bulge=0):
    """A tapering tube along a curve: tentacles, horns, legs."""
    c=spline(q,False,n); L=[];R=[]
    for i,(x,y) in enumerate(c):
        a=c[max(0,i-1)]; b=c[min(len(c)-1,i+1)]; dx,dy=b[0]-a[0],b[1]-a[1]; l=math.hypot(dx,dy) or 1; t=i/(len(c)-1); w=(w0+(w1-w0)*t+bulge*math.sin(t*math.pi))/2; L.append((x-dy/l*w,y+dx/l*w)); R.append((x+dy/l*w,y-dx/l*w))
    return L+R[::-1]
flip=lambda q:[(-x,y) for x,y in q]
circle=lambda x,y,r,ry=None,n=48:[(x+r*math.cos(i*2*math.pi/n),y+(ry or r)*math.sin(i*2*math.pi/n)) for i in range(n)]
gon=lambda x,y,r,n,t=0:[(x+r*math.sin(2*math.pi*i/n+t),y-r*math.cos(2*math.pi*i/n+t)) for i in range(n)]
class Art:
    def __init__(s,w=768,h=512): s.w,s.h=w*SS,h*SS; s.i=Image.new('RGBA',(s.w,s.h),(0,0,0,0)); s.o=(s.w/2,s.h/2,h*SS/2)
    def at(s,x,y,k): s.o=(x*SS,y*SS,k*SS); return s
    def px(s,q): X,Y,k=s.o; return [(X+x*k,Y+y*k) for x,y in q]
    def mask(s,shapes,holes=()):
        m=Image.new('L',(s.w,s.h),0); d=ImageDraw.Draw(m); [d.polygon(s.px(q),fill=255) for q in shapes]; [d.polygon(s.px(q),fill=0) for q in holes]; return m
    def put(s,shapes,tone,bevel=.09,line=.028,shadow=.05,shine=1.,holes=(),glow=None,flat=False,clip=None):
        """Shapes given at once are one body. tone: light and dark end; bevel: how round it looks, line: the dark edge; both in units of the drawing."""
        k=s.o[2]; m=s.mask(shapes,holes); m=ImageChops.multiply(m,clip) if clip else m; bb=m.getbbox()
        if not bb: return s
        pad=int(max(line*2,shadow*3,.25 if glow else 0)*k)+4; bb=(max(0,bb[0]-pad),max(0,bb[1]-pad),min(s.w,bb[2]+pad),min(s.h,bb[3]+pad)); m=m.crop(bb); B=lambda im,r:im.filter(ImageFilter.GaussianBlur(max(r,.1)))
        def lay(mask,c,a=1.): im=Image.new('RGBA',m.size,tuple(c)+(255,)); im.putalpha(mask.point(lambda v:int(v*a))); s.i.alpha_composite(im,bb[:2])
        if glow: lay(B(m,.11*k),glow,.9)
        if shadow: z=B(m,shadow*k*.6); e=Image.new('L',m.size,0); e.paste(z,(int(shadow*k*.5),int(shadow*k*.8))); lay(e,(0,0,0),.6)
        if line: lay(B(m,line*k*.6).point(lambda v:min(255,int(max(0,v-18)*3.2))),INK)
        a=np.asarray(m,np.float32)/255; h,w=a.shape; ys=np.linspace(0,1,h)[:,None]*np.ones((1,w)); top,low=np.array(tone[0],np.float32),np.array(tone[1],np.float32)
        if flat: c=top+(low-top)*ys[...,None]
        else:
            H=sum(np.asarray(B(m,bevel*k*f),np.float32)/255*g for f,g in ((.25,.35),(.6,.5),(1.2,.6))); gy,gx=np.gradient(H); q=bevel*k*1.5; n=np.sqrt((gx*q)**2+(gy*q)**2+1); L=((gx*q)*.55+(gy*q)*.75+.62)/n; t=np.clip(.92-L*.62-.0+ys*.22,0,1)[...,None]; c=top+(low-top)*t; spec=np.clip(L-.98,0,1)[...,None]*shine*520; c=c+spec
        im=Image.fromarray(np.dstack([np.clip(c,0,255),a*255]).astype(np.uint8),'RGBA'); s.i.alpha_composite(im,bb[:2]); return s
    def both(s,q,*a,**k): return s.put([q,flip(q)],*a,**k)
    def gem(s,x,y,r,c,n=6,t=0,ry=None):
        """A cut crystal that glows, the LED of the game's world."""
        o=[(X,y+(Y-y)*(ry or r)/r) for X,Y in gon(x,y,r,n,t)]; s.put([o],(mix(c,(255,255,255),.75),mix(c,(0,0,0),.35)),bevel=r*.3,line=min(.03,r*.18),shadow=0,glow=c,shine=1.2); i=[((X-x)*.5+x,(Y-y)*.5+y) for X,Y in o]; s.put([i],(mix(c,(255,255,255),.95),mix(c,(255,255,255),.25)),flat=True,line=0,shadow=0); return s
    def out(s): return s.i.resize((s.w//SS,s.h//SS),Image.LANCZOS)
# ---- the creatures, each about -1..1. m: metal or hide, g: colour of the crystals
def mole(a,m,g):
    """Karsk: a mole that digs with a drill for a nose, with a lamp on its helmet."""
    for o in (1,-1): a.put([[(x*o,y) for x,y in spline([(-.3,.3),(-.62,.16),(-.92,.3),(-.9,.62),(-.6,.74),(-.32,.64)])]],m,bevel=.12); [a.put([[(x*o,y) for x,y in limb([(X,.44),(X-.1,.72),(X-.03,1.02)],.17,.02)]],STEEL,bevel=.06) for X in (-.88,-.7,-.52)]
    a.put([spline([(0,-.72),(.4,-.6),(.62,-.2),(.56,.24),(.3,.52),(0,.6),(-.3,.52),(-.56,.24),(-.62,-.2),(-.4,-.6)])],m,bevel=.24)
    a.put([spline([(-.6,-.24),(-.5,-.66),(0,-.88),(.5,-.66),(.6,-.24),(.3,-.36),(0,-.4),(-.3,-.36)],True,8)],BRASS,bevel=.13); a.both(limb([(-.36,-.4),(-.34,-.62),(-.22,-.8)],.05,.04),IRON,bevel=.02,line=.014,shadow=.02)
    a.put([circle(0,-.6,.2)],IRON,bevel=.07); a.gem(0,-.6,.14,g,8); a.both(spline([(-.42,-.12),(-.24,-.1),(-.2,.0),(-.34,.04)]),((255,244,190),g),bevel=.02,line=.022,shadow=0)
    a.put([circle(0,.2,.3,.22)],IRON,bevel=.09)
    for k in range(6): w=.27*(1-k/7); y=.2+k*.125; a.put([[(-w,y-.03),(w,y+.03),(w*.82,y+.14),(-w*.82,y+.09)]],GOLD if k%2 else STEEL,bevel=.04,line=.018,shadow=.03)
    a.put([[(-.05,.93),(.05,.95),(0,1.12)]],STEEL,bevel=.03,line=.015); [a.both(limb([(-.3,y),(-.52,y-.03),(-.74,y+.03+o)],.025,.01),BONE,line=.01,shadow=0,flat=True) for y,o in ((.16,-.1),(.26,.0))]
def diver(a,m,g):
    """Nine Harbours: a kraken that lives in a diver's helmet; nine arms, one for each harbour."""
    for q in ([(-.18,.3),(-.62,.3),(-.98,-.02),(-.8,-.3),(-.64,-.14)],[(-.2,.36),(-.66,.56),(-1.04,.4),(-1.08,.2)],[(-.16,.42),(-.44,.86),(-.86,.84),(-.84,.6),(-.68,.64)],[(-.08,.42),(-.12,.86),(-.36,1.04),(-.5,.94)]):
        a.both(limb(q,.24,.035),m,bevel=.08); c=spline(q,False,6); [a.put([circle(o*x,y+.02,.034*(1-i/len(c)*.6))],BONE,bevel=.02,line=.008,shadow=0) for o in (1,-1) for i,(x,y) in enumerate(c[5:-4:3])]
    a.put([limb([(0,.4),(.05,.72),(-.04,1.0),(.08,1.1)],.22,.04)],m,bevel=.08)
    a.put([circle(0,-.22,.52,.54)],BRASS,bevel=.2); a.put([spline([(-.46,.2),(0,.12),(.46,.2),(.54,.42),(0,.52),(-.54,.42)])],GOLD,bevel=.09); [a.put([circle(x,.33+abs(x)*-.05,.04)],IRON,bevel=.02,line=.01,shadow=0) for x in (-.4,-.2,0,.2,.4)]
    a.both(circle(-.5,-.2,.13,.2),BRASS,bevel=.07); a.put([circle(0,-.24,.36)],GOLD,bevel=.07); a.put([circle(0,-.24,.27)],((26,60,84),(4,10,22)),bevel=.12,shadow=0)
    [a.gem(o*.115,-.23,.068,g) for o in (1,-1)]; [a.put([limb([(x,-.5),(x,-.24),(x,.02)],.035,.035)],GOLD,bevel=.02,line=.012,shadow=.02) for x in (-.0,)]; a.put([limb([(-.2,-.42),(-.08,-.46),(.02,-.44)],.03,.01)],((255,255,255),(200,230,240)),flat=True,line=0,shadow=0)
    a.put([[(-.09,-.74),(.09,-.74),(.13,-.9),(-.13,-.9)]],IRON,bevel=.04)
def hart(a,m,g):
    """Aldermoor: a hart with crystals growing in its antlers."""
    w=((214,190,150),(92,62,34))
    for q in ([(-.2,-.3),(-.5,-.52),(-.86,-.56),(-.98,-.98)],[(-.42,-.48),(-.5,-.78),(-.42,-1.02)],[(-.7,-.56),(-.74,-.84),(-.68,-1.0)],[(-.3,-.4),(-.62,-.3),(-.84,-.36)]): a.both(limb(q,.12,.03),w,bevel=.05)
    [a.gem(o*x,y,r,g,4,ry=r*1.6) for o in (1,-1) for x,y,r in ((-.99,-1.0,.075),(-.42,-1.06,.065),(-.68,-1.03,.06),(-.88,-.37,.06))]
    a.both(spline([(-.24,-.2),(-.56,-.3),(-.72,-.12),(-.5,-.02),(-.26,-.02)]),m,bevel=.06); a.put([spline([(0,-.44),(.28,-.34),(.32,-.02),(.2,.34),(.19,.66),(0,.82),(-.19,.66),(-.2,.34),(-.32,-.02),(-.28,-.34)])],m,bevel=.17)
    a.put([[(0,-.4),(.13,-.12),(.07,.42),(-.07,.42),(-.13,-.12)]],STEEL,bevel=.05,line=.018,shadow=.02); a.gem(0,-.12,.085,g,4,ry=.13); a.both([(-.27,.0),(-.13,.08),(-.24,.14)],((255,240,190),g),bevel=.02,line=.016,shadow=0); a.put([spline([(-.1,.6),(.1,.6),(.05,.72),(-.05,.72)])],(INK,INK),flat=True,line=0,shadow=0)
    for y,s in ((.72,1),(.6,.8)): a.both(limb([(-.2*s,y-.1),(-.32*s,y+.1),(-.18*s,y+.32)],.13,.02),m,bevel=.05)
def moth(a,m,g):
    """Vesper: a clockwork moth with panes of crystal in its wings."""
    up=spline([(-.08,-.18),(-.34,-.62),(-.82,-.84),(-1.06,-.62),(-.94,-.2),(-.6,.08),(-.14,.08)]); lo=spline([(-.1,.06),(-.52,.12),(-.8,.4),(-.66,.78),(-.42,.7),(-.3,.96),(-.14,.62)])
    a.both(lo,(mix(m[0],(0,0,0),.15),mix(m[1],(0,0,0),.3)),bevel=.1); a.both(up,m,bevel=.11); [a.both(limb(q,.05,.025),GOLD,bevel=.02,line=.012,shadow=.015) for q in ([(-.1,-.1),(-.5,-.3),(-1.0,-.6)],[(-.1,-.04),(-.5,-.08),(-.9,-.24)],[(-.12,-.16),(-.4,-.52),(-.78,-.8)],[(-.1,.12),(-.4,.36),(-.64,.74)],[(-.1,.16),(-.24,.5),(-.38,.7)])]
    [a.gem(o*x,y,r,g,6,.3*o,ry=r*1.25) for o in (1,-1) for x,y,r in ((-.76,-.52,.12),(-.52,.36,.1),(-.44,-.4,.06),(-.7,-.12,.06))]
    a.both(limb([(-.05,-.42),(-.18,-.78),(-.4,-.98)],.045,.02),GOLD,bevel=.02,line=.014); a.both(circle(-.41,-1.0,.05),GOLD,bevel=.03,line=.014)
    a.put([spline([(0,-.5),(.15,-.38),(.16,-.1),(.13,.3),(0,.76),(-.13,.3),(-.16,-.1),(-.15,-.38)])],BRASS,bevel=.1); [a.put([limb([(-.13+.02*k,.06+.13*k),(0,.1+.13*k),(.13-.02*k,.06+.13*k)],.03,.03)],(INK,INK),flat=True,line=0,shadow=0) for k in range(4)]; [a.gem(o*.075,-.37,.05,g) for o in (1,-1)]; a.gem(0,-.12,.075,g,4,ry=.12)
def ram(a,m,g):
    """Hochfirn: a mountain ram with horns of ice."""
    ice=((250,254,255),(70,130,190)); q=[(-.16,-.42),(-.5,-.72),(-.94,-.5),(-1.02,.04),(-.74,.38),(-.46,.2),(-.56,-.04)]; a.both(limb(q,.34,.05,bulge=.05),ice,bevel=.12); c=spline(q,False,12); [a.both(limb([(x-.0,y-.0),(x*.93+.0,y*.9)],.03,.02),((90,150,200),(40,90,150)),flat=True,line=0,shadow=0) for x,y in c[8:-14:5]]
    [a.both(gon(x,y,r,4),ice,bevel=.04,line=.016) for x,y,r in ((-.52,-.82,.12),(-.86,-.72,.1),(-1.06,-.32,.09))]
    [a.both(circle(x,y,r),(mix(m[0],(255,255,255),.3),m[1]),bevel=.09) for x,y,r in ((-.46,.42,.17),(-.36,.62,.18),(-.16,.76,.2),(-.3,.36,.2))]
    a.both(spline([(-.28,-.18),(-.6,-.12),(-.66,.02),(-.44,.08),(-.26,.02)]),m,bevel=.05); a.put([spline([(0,-.52),(.27,-.42),(.32,-.06),(.22,.34),(.17,.58),(0,.68),(-.17,.58),(-.22,.34),(-.32,-.06),(-.27,-.42)])],m,bevel=.17)
    a.put([[(-.22,-.36),(.22,-.36),(.12,-.02),(.08,.3),(-.08,.3),(-.12,-.02)]],STEEL,bevel=.05,line=.018,shadow=.02); a.gem(0,-.2,.09,g,4,ry=.12); a.both([(-.27,-.04),(-.13,.04),(-.25,.09)],((240,255,255),g),bevel=.02,line=.016,shadow=0); a.both(limb([(-.1,.5),(-.05,.55),(-.02,.6)],.035,.03),(INK,INK),flat=True,line=0,shadow=0)
def angler(a,m,g):
    """Tidewall: a deep-sea angler built like a boat, with a crystal for a lure."""
    a.put([spline([(-.62,-.1),(-1.0,-.5),(-.94,-.02),(-1.02,.46),(-.62,.14)])],m,bevel=.08); [a.put([limb([(-.68,y*.2+.02),(-.93,y)],.035,.02)],IRON,bevel=.02,line=.01,shadow=0) for y in (-.3,-.06,.2)]
    a.put([spline([(-.4,-.42),(-.3,-.78),(-.08,-.7),(.02,-.86),(.2,-.6),(.3,-.5)])],m,bevel=.07); a.put([spline([(-.3,.4),(-.42,.84),(-.12,.72),(.0,.44)])],m,bevel=.07)
    a.put([limb([(.12,-.5),(.3,-.98),(.72,-1.02),(.9,-.74)],.07,.035)],BRASS,bevel=.03); a.gem(.92,-.62,.13,g,6,ry=.17)
    a.put([spline([(-.7,0),(-.45,-.4),(.05,-.56),(.52,-.42),(.86,-.1),(.5,-.02),(.42,.1),(.9,.34),(.6,.58),(.1,.62),(-.42,.42)])],m,bevel=.24)
    a.put([spline([(.9,-.1),(.5,-.02),(.42,.12),(.9,.33),(.8,.12)])],((60,14,20),(14,4,8)),flat=True,line=.01,shadow=0)
    [a.put([[(x,y),(x+.1,y+.012),(x+.055,y+.17)]],BONE,bevel=.02,line=.012,shadow=.01) for x,y in ((.76,-.1),(.63,-.07),(.5,-.04))]; [a.put([[(x,y),(x+.1,y+.03),(x+.06,y-.15)]],BONE,bevel=.02,line=.012,shadow=.01) for x,y in ((.72,.29),(.59,.23),(.47,.17))]
    a.put([circle(.3,-.2,.17)],BRASS,bevel=.06); a.put([circle(.3,-.2,.115)],((30,60,70),(4,10,16)),bevel=.05,shadow=0); a.gem(.32,-.2,.06,g,6)
    a.put([spline([(-.1,.12),(-.34,.06),(-.52,.3),(-.3,.34),(-.08,.3)])],m,bevel=.07); [a.put([circle(x,y,.032)],BRASS,bevel=.02,line=.01,shadow=0) for x,y in ((-.42,-.18),(-.22,-.29),(0,-.36),(.02,.42),(.24,.42),(-.18,.42))]
def golem(a,m,g):
    """Fallow: a golem of roots that guards the fields, with seeds of crystal."""
    leaf=lambda x,y,l,t,w=.3:[(x+u*l*math.cos(t)-v*math.sin(t),y+u*l*math.sin(t)+v*math.cos(t)) for u,v in [(i/12,w*l*math.sin(i/12*math.pi)**.8) for i in range(13)]+[(i/12,-w*l*math.sin(i/12*math.pi)**.8) for i in range(12,-1,-1)]]; gr=((176,236,110),(30,92,34))
    for t,l in ((-2.75,.62),(-.39,.62),(-2.3,.74),(-.84,.74),(-1.9,.8),(-1.24,.8),(-1.571,.84)): a.put([leaf(0,-.34,l,t)],gr,bevel=.07); a.put([limb([(.12*l*math.cos(t),-.34+.12*l*math.sin(t)),(.85*l*math.cos(t),-.34+.85*l*math.sin(t))],.025,.01)],((60,130,50),(40,90,40)),flat=True,line=0,shadow=0)
    for q,w in (([(-.36,.1),(-.72,.02),(-.94,.3),(-.8,.6)],.2),([(-.8,.3),(-.98,.52),(-.98,.74)],.1),([(-.24,.5),(-.42,.8),(-.7,1.0)],.18),([(-.1,.6),(-.14,.86),(-.3,1.08)],.13)): a.both(limb(q,w,.03),m,bevel=.07)
    a.put([spline([(0,-.46),(.44,-.36),(.6,.04),(.44,.44),(.18,.66),(0,.98),(-.18,.66),(-.44,.44),(-.6,.04),(-.44,-.36)])],m,bevel=.24)
    [a.put([limb([(-x,y),(0,y+.05),(x,y)],.03,.03)],((110,72,30),(70,44,20)),flat=True,line=0,shadow=0) for x,y in ((.2,-.3),(.14,.6),(.09,.72))]; a.both(spline([(-.4,-.12),(-.18,-.04),(-.14,.1),(-.34,.1)]),((30,20,10),(14,8,4)),flat=True,line=.012,shadow=0); a.both(circle(-.26,.02,.055),((255,255,220),g),bevel=.02,line=0,shadow=0,glow=g)
    a.put([[(-.26,.26),(-.16,.32),(-.08,.25),(0,.33),(.08,.25),(.16,.32),(.26,.26),(.18,.44),(0,.5),(-.18,.44)]],((40,24,10),(16,8,4)),flat=True,line=.012,shadow=0); a.gem(0,-.24,.1,g,6,ry=.13)
def tortoise(a,m,g):
    """Twin Border: a tortoise with a head at either end, and its shell a fortress of plates."""
    for x in (-.5,-.2): a.both(spline([(x-.12,.3),(x+.12,.3),(x+.13,.66),(x+.16,.8),(x-.16,.8),(x-.13,.66)],True,5),m,bevel=.08)
    a.both(limb([(-.56,.26),(-.84,.18),(-.92,-.1)],.26,.18),m,bevel=.09); a.both(spline([(-.8,-.12),(-.78,-.36),(-.96,-.44),(-1.14,-.28),(-1.16,-.1),(-.96,-.02)]),m,bevel=.09); a.both(circle(-.98,-.25,.045),((255,255,230),g),bevel=.02,line=.014,shadow=0,glow=g); a.both(limb([(-1.15,-.13),(-1.04,-.11)],.025,.02),(INK,INK),flat=True,line=0,shadow=0)
    dome=spline([(-.8,.34),(-.74,-.08),(-.44,-.5),(0,-.66),(.44,-.5),(.74,-.08),(.8,.34)],True,8); a.put([dome],IRON,bevel=.2); a.put([spline([(-.86,.26),(0,.36),(.86,.26),(.84,.44),(0,.54),(-.84,.44)])],BRASS,bevel=.07)
    for x,y,r in ((0,-.3,.24),(-.42,-.12,.21),(.42,-.12,.21),(-.21,.1,.17),(.21,.1,.17),(-.6,.14,.12),(.6,.14,.12)): a.put([gon(x,y,r,6,math.pi/6)],STEEL,bevel=.06,line=.02,shadow=.02)
    a.gem(0,-.3,.15,g,6,math.pi/6); [a.gem(s*.42,-.12,.11,g,6,math.pi/6) for s in (1,-1)]; [a.put([circle(x,.4,.03)],IRON,bevel=.02,line=.01,shadow=0) for x in (-.6,-.3,0,.3,.6)]
def scorpion(a,m,g):
    """Sahrun: a scorpion like a walking crane, with a crystal in its sting."""
    for y,x2,y2 in ((.02,-.8,.18),(.2,-.86,.52),(.36,-.72,.86)): a.both(limb([(-.2,y),((x2-.2)/2-.1,(y+y2)/2-.2),(x2,y2),(x2-.05,y2+.12)],.1,.03),IRON,bevel=.04)
    t=spline([(0,.62),(.44,.84),(.76,.5),(.72,-.1),(.5,-.6),(.12,-.86)],False,4)
    for i in range(0,len(t),2): x,y=t[i]; r=.17*(1-i/len(t)*.42); a.put([circle(x,y,r,r*.86)],m,bevel=.07,line=.022)
    a.put([spline([(.1,-1.0),(.02,-.8),(-.14,-.72),(-.2,-.92),(-.06,-1.06)])],BRASS,bevel=.06); a.gem(-.2,-.72,.09,g,4,.5,ry=.15)
    a.both(limb([(-.18,-.1),(-.52,-.2),(-.66,-.46)],.13,.1),m,bevel=.05)
    for o in (1,-1): f=lambda q:[(x*o,y) for x,y in q]; a.put([f(spline([(-.56,-.44),(-.84,-.42),(-1.0,-.7),(-.9,-1.02),(-.8,-.76),(-.7,-.7)]))],m,bevel=.09); a.put([f(spline([(-.6,-.46),(-.66,-.7),(-.62,-1.0),(-.46,-.76),(-.48,-.5)]))],m,bevel=.07)
    for k in range(5): y=.62-k*.14; w=.2+.035*k; a.put([spline([(-w,y),(0,y+.09),(w,y),(w*.92,y-.15),(0,y-.17),(-w*.92,y-.15)])],m,bevel=.07,line=.022,shadow=.03)
    a.put([spline([(-.32,.08),(0,.18),(.32,.08),(.26,-.24),(0,-.32),(-.26,-.24)])],BRASS,bevel=.1); [a.gem(s*.12,-.14,.06,g) for s in (1,-1)]; a.gem(0,.02,.055,g,4)
def cat(a,m,g):
    """Nocturne: a clockwork cat that keeps a lock on its forehead."""
    for x,y,r in ((-.62,.2,.32),(.62,.2,.32)): a.put([[(x+(r*1.16 if k%4 in (0,1) else r*.92)*math.cos(k*math.pi/16),y+(r*1.16 if k%4 in (0,1) else r*.92)*math.sin(k*math.pi/16)) for k in range(32)]],BRASS,bevel=.05); a.put([circle(x,y,r*.55)],IRON,bevel=.04,shadow=0)
    a.both(spline([(-.6,-.3),(-.66,-.98),(-.5,-.9),(-.12,-.52)],True,6),m,bevel=.09); a.both([(-.52,-.44),(-.56,-.78),(-.26,-.52)],BRASS,bevel=.04,line=.016,shadow=0)
    a.put([spline([(0,-.5),(.44,-.46),(.68,-.08),(.6,.3),(.3,.62),(0,.74),(-.3,.62),(-.6,.3),(-.68,-.08),(-.44,-.46)])],m,bevel=.22)
    a.both(spline([(-.54,-.02),(-.32,-.16),(-.12,.06),(-.32,.14)]),((255,255,220),g),bevel=.03,line=.026,shadow=0,glow=g); a.both(spline([(-.33,-.13),(-.29,0),(-.33,.12),(-.37,0)]),(INK,INK),flat=True,line=0,shadow=0)
    a.put([spline([(0,-.5),(.17,-.38),(.13,-.12),(0,-.02),(-.13,-.12),(-.17,-.38)])],BRASS,bevel=.06); a.put([circle(0,-.3,.055),[(-.026,-.28),(.026,-.28),(.05,-.12),(-.05,-.12)]],(INK,INK),flat=True,line=0,shadow=0)
    a.put([spline([(-.1,.22),(.1,.22),(0,.34)])],BRASS,bevel=.03,line=.016); a.both(limb([(0,.34),(-.08,.44),(-.22,.4)],.035,.02),(INK,INK),flat=True,line=0,shadow=0); [a.both(limb([(-.26,.3+y),(-.62,.26+y*2)],.022,.01),STEEL,flat=True,line=.008,shadow=0) for y in (0,.07,.14)]
    a.put([spline([(-.3,.66),(0,.78),(.3,.66),(.34,.8),(0,.95),(-.34,.8)])],BRASS,bevel=.05); a.gem(0,.88,.1,g,4,ry=.13)
# ---- who carries what: field, creature, its hide, its crystals. The order is that of NAMES in make_emblems.py
LANDS=(((12,122,120),angler,((150,236,220),(10,84,92)),(255,226,120)),((34,78,186),hart,((222,230,246),(82,98,150)),(120,240,255)),((168,28,28),mole,((220,150,130),(92,34,36)),(255,214,90)),((42,118,44),golem,((222,176,112),(98,58,24)),(255,240,110)),((104,110,120),tortoise,((186,196,170),(70,84,74)),(120,255,200)),
    ((104,42,152),moth,((214,170,250),(86,34,130)),(255,150,240)),((196,144,28),scorpion,((255,214,120),(150,78,16)),(80,230,220)),((214,92,16),diver,((255,170,96),(150,40,14)),(90,235,255)),((44,44,56),cat,((120,122,150),(28,28,44)),(190,120,255)),((176,188,204),ram,((255,255,255),(140,152,174)),(90,200,255)))
def land(i,rule): c,f,m,g=LANDS[i]; return flag(rule,c,f,m,g,i*7+rule+2)
def shade(im,seed,s=.10):
    """Woven cloth: folds, threads and a dark edge."""
    w,h=im.size; r=np.random.RandomState(seed); x=np.arange(w)[None,:]; y=np.arange(h)[:,None]; f=1+s*np.sin(x/w*13+np.sin(x/w*5)*1.4+y/h*.6)+.03*np.sin(x*1.6)*np.sin(y*1.6)+r.normal(0,.025,(h,w)); e=np.clip(np.minimum(np.minimum(x,w-x)/w,np.minimum(y,h-y)/h)*9,0,1)*.38+.62
    a=np.asarray(im.convert('RGB'),np.float32)*(f*e)[...,None]; return Image.fromarray(np.clip(a,0,255).astype(np.uint8)).convert('RGBA')
def flag(rule,c,creature,m,g,seed=1):
    a=Art(); d=ImageDraw.Draw(a.i); W,H=a.w,a.h; dark=mix(c,(0,0,0),.62); deep=mix(c,(0,0,0),.8); lite=mix(c,(255,255,255),.22); r=random.Random(seed); R=lambda x0,y0,x1,y1:[(x0,y0),(x1,y0),(x1,y1),(x0,y1)]; T=lambda k:(mix(k,(255,255,255),.35),mix(k,(0,0,0),.45)); d.rectangle((0,0,W,H),fill=c)
    if rule==0:                                       # democracy: a mosaic, every stone the same size, and a ring of equal lights
        a.i=shade(a.i,seed); a.at(0,0,1)
        for y in (0,64,384,448): [a.at(x*64+32,y+32,32).put([R(-.93,-.93,.93,.93)],T(r.choice((c,dark,lite,mix(c,g,.35))) if (x+y//64)%2 else mix(dark,c,r.random()*.3)),bevel=.32,line=.0,shadow=0) for x in range(12)]
        a.at(384,256,1); a.put([R(-384,-131,384,-119),R(-384,119,384,131)],GOLD,bevel=5,line=2,shadow=5); a.at(384,256,236).put([gon(0,0,1,16)],GOLD,bevel=.05); a.put([gon(0,0,.93,16)],(mix(dark,c,.3),deep),bevel=.03,shadow=0,line=.01)
        for k in range(16): t=2*math.pi*(k+.5)/16; a.gem(.835*math.sin(t),.835*math.cos(t),.062,g,4)
        a.put([circle(0,0,.755)],GOLD,bevel=.03,line=.01,holes=[circle(0,0,.72)]); creature(a.at(384,262,150),m,g)
    if rule==1:                                       # federation: many lands of many shades, leaded together like a window
        P=[(r.randrange(-60,828),r.randrange(-60,572)) for _ in range(46)]; X,Y=np.meshgrid(np.arange(0,W,1)/SS,np.arange(0,H,1)/SS); D=np.stack([np.hypot(X-x,Y-y) for x,y in P]); o=np.argsort(D,0)[:2]; d1=np.take_along_axis(D,o[:1],0)[0]; d2=np.take_along_axis(D,o[1:2],0)[0]
        K=np.array([mix(mix(dark,lite,r.random()),g if r.random()<.2 else c,.35) for _ in P],np.float32)[o[0]]; K*=(1.12-.4*np.clip(d1/90,0,1))[...,None]; b=np.clip((d2-d1-3)/3,0,1)[...,None]; K=K*b+np.array([20,20,26])*(1-b); a.i=shade(Image.fromarray(np.clip(K,0,255).astype(np.uint8)),seed,.07)
        a.at(384,256,240)
        for k in range(6): t=k*math.pi/3; q=lambda u,v:((u)*math.cos(t)-(v)*math.sin(t),(u)*math.sin(t)+(v)*math.cos(t)); a.put([[q(-.47,-.96),q(.47,-.96),q(.56,-.8),q(.42,-.68),q(-.42,-.68),q(-.56,-.8)]],STEEL if k%2 else GOLD,bevel=.05); a.gem(*q(0,-.82),.07,g,6,t)
        a.put([gon(0,0,.8,6)],(mix(dark,c,.35),deep),bevel=.04); [a.put([circle(.93*math.sin(t),.93*math.cos(t),.075)],IRON,bevel=.04) for t in [(k+.5)*math.pi/3 for k in range(6)]]; creature(a.at(384,262,152),m,g)
    if rule==2:                                       # monarchy: damask, a golden frame and a crown grown from crystal
        for y in range(-1,7):
            for x in range(-1,10): a.at(x*96+(y%2)*48,y*86+20,40).put([spline([(0,-.9),(.24,-.3),(.7,0),(.24,.3),(0,.9),(-.24,.3),(-.7,0),(-.24,-.3)])],(mix(c,lite,.6),mix(c,dark,.25)),flat=True,line=0,shadow=0)
        a.i=shade(a.i,seed,.13); a.at(384,256,1); a.put([R(-384,-256,384,256)],GOLD,bevel=6,line=3,shadow=8,holes=[R(-358,-230,358,230)]); a.put([R(-350,-222,350,222)],GOLD,bevel=2,line=1,shadow=3,holes=[R(-345,-217,345,217)])
        for sx in (1,-1):
            for sy in (1,-1): a.at(384+sx*300,256+sy*172,56); f=lambda q:[(x*sx,y*sy) for x,y in q]; a.put([f(limb([(.7,.7),(.1,.72),(-.5,.5),(-.4,.1),(-.1,.24)],.2,.06)),f(limb([(.7,.7),(.72,.1),(.5,-.5),(.1,-.4),(.24,-.1)],.2,.06))],GOLD,bevel=.09); a.gem(.62*sx,.62*sy,.2,g,4)
        s=[(0,-.72),(.36,-.76),(.86,-.66),(.86,.12),(.62,.62),(0,1.02)]; s=spline(s+[(-x,y) for x,y in s[-2:0:-1]],True,4); a.at(384,278,206).put([s],GOLD,bevel=.06); a.put([[(x*.89,y*.89+.015) for x,y in s]],(mix(dark,c,.4),deep),bevel=.05,shadow=0); creature(a.at(384,290,136),m,g)
        a.at(384,86,92).put([spline([(-.78,.5),(0,.62),(.78,.5),(.8,.74),(0,.88),(-.8,.74)])],GOLD,bevel=.08); [a.gem(x,y,w,g,4,ry=h) for x,y,w,h in ((-.72,.16,.13,.4),(.72,.16,.13,.4),(-.38,.02,.16,.56),(.38,.02,.16,.56),(0,-.1,.2,.72))]; [a.put([circle(x,.7+.09*(1-abs(x)*1.4),.055)],STEEL,bevel=.03,line=.01,shadow=0) for x in (-.56,-.28,0,.28,.56)]
    if rule==3:                                       # council state: a round table with eight thrones, on a plan of ruled lines
        for y in range(16,512,32): d.line((0,y*SS,W,y*SS),fill=mix(c,dark,.55),width=5)
        for k in range(26): x=r.randrange(24)*32+16; y=r.randrange(16)*32+16; l=r.choice((32,64,96)); d.line((x*SS,y*SS,x*SS,(y+l)*SS),fill=mix(c,g,.45),width=5); [d.ellipse(((x-7)*SS,(v-7)*SS,(x+7)*SS,(v+7)*SS),fill=mix(c,g,.6)) for v in (y,y+l)]
        a.i=shade(a.i,seed); a.at(384,256,240)
        for k in range(8):
            t=(k+.5)*math.pi/4; f=lambda q:[(x*math.cos(t)-y*math.sin(t),x*math.sin(t)+y*math.cos(t)) for x,y in q]; a.put([f(spline([(-.17,-.72),(-.2,-.96),(-.11,-1.06),(0,-1.12),(.11,-1.06),(.2,-.96),(.17,-.72)],True,6))],IRON,bevel=.05); a.put([f([(-.11,-.76),(-.12,-.94),(.12,-.94),(.11,-.76)])],GOLD,bevel=.03,line=.012,shadow=0); a.gem(*f([(0,-.86)])[0],.055,g,4,t)
        a.put([circle(0,0,.77)],GOLD,bevel=.06); a.put([circle(0,0,.69)],(mix(dark,c,.4),deep),bevel=.04,shadow=0); creature(a.at(384,262,148),m,g)
    if rule==4:                                       # military rule: riveted plates in the stripes of a rank, and a spiked shield
        a.i=shade(a.i,seed); a.at(384,256,1)
        for y,k in ((-60,IRON),(40,T(c)),(140,IRON),(240,T(c)),(340,IRON)):
            for s in (1,-1): a.put([[(0,y-60),(s*392,y+110),(s*392,y+176),(0,y+6)]],k,bevel=7,line=3,shadow=7); [a.put([circle(s*x,y-27+x*.434,7)],STEEL,bevel=4,line=2,shadow=2) for x in range(40,384,58)]
        a.at(384,256,222); sp=[]
        for k in range(8): t=k*math.pi/4; f=lambda q:[(x*math.cos(t)-y*math.sin(t),x*math.sin(t)+y*math.cos(t)) for x,y in q]; sp.append(f([(-.13,-.8),(.13,-.8),(0,-1.14)]))
        a.put(sp,STEEL,bevel=.05); a.put([gon(0,0,.96,8,math.pi/8)],IRON,bevel=.08); a.put([gon(0,0,.79,8,math.pi/8)],(mix(dark,c,.4),deep),bevel=.05,shadow=0); [a.put([circle(.87*math.sin(t),.87*math.cos(t),.045)],GOLD,bevel=.03,line=.012,shadow=0) for t in [(k+.5)*math.pi/4 for k in range(8)]]; creature(a.at(384,262,150),m,g)
    return a.out()
