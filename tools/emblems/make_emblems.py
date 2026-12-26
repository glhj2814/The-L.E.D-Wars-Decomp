"""Draws the flags, logos and emblems of the War of Attrition. All shapes are our own; nothing here comes from the game's files.
The world: companies hold the power. Their logos are clean, large and lit; the flags of the countries are faded and patched; the zealots hold on to
the crests of a lost empire; the bands are armed contractors with a price tag; rebels spray their sign over the flag they left."""
import sys, math, random
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops
Z=512; NAMES=("Teal","Blue","Red","Green","Grey","Purple","Gold","Orange","Black","White")
C=dict(Teal=(20,150,145),Blue=(30,80,205),Red=(190,30,26),Green=(46,135,48),Grey=(118,124,132),Purple=(122,44,170),Gold=(214,160,32),Orange=(226,104,20),Black=(34,34,40),White=(222,226,228))
GOLD=(214,166,64); DARK=(16,18,22); PALE=(232,234,230); BONE=(214,204,176); RUST=(110,58,30)
mix=lambda a,b,t:tuple(int(a[i]+(b[i]-a[i])*t) for i in range(3))
class Pen:
    def __init__(s,w=Z,h=Z): s.i=Image.new('RGBA',(w,h),(0,0,0,0)); s.d=ImageDraw.Draw(s.i); s.w,s.h=w,h; s.cx,s.cy,s.k=w/2,h/2,Z/2
    def at(s,x,y,k): s.cx,s.cy,s.k=x,y,k; return s
    def p(s,q): return [(s.cx+x*s.k,s.cy+y*s.k) for x,y in q]
    def poly(s,q,c): s.d.polygon(s.p(q),fill=c)
    def line(s,q,c,w): q=s.p(q); W=int(w*s.k); s.d.line(q,fill=c,width=W,joint='curve'); [s.d.ellipse((x-W/2,y-W/2,x+W/2,y+W/2),fill=c) for x,y in q]
    def disc(s,x,y,r,c,ry=None): ry=ry or r; a,b=s.p([(x-r,y-ry),(x+r,y+ry)]); s.d.ellipse((*a,*b),fill=c)
    def ring(s,x,y,r,c,w,a0=0,a1=360): a,b=s.p([(x-r,y-r),(x+r,y+r)]); s.d.arc((*a,*b),a0,a1,fill=c,width=max(1,int(w*s.k)))
    def box(s,x0,y0,x1,y1,c): s.poly([(x0,y0),(x1,y0),(x1,y1),(x0,y1)],c)
    def star(s,x,y,r,c,n=5,q=.42,t=0): s.poly([(x+(r if i%2==0 else r*q)*math.sin(math.pi*i/n+t),y-(r if i%2==0 else r*q)*math.cos(math.pi*i/n+t)) for i in range(2*n)],c)
    def gon(s,x,y,r,n,c,t=0): s.poly([(x+r*math.sin(2*math.pi*i/n+t),y-r*math.cos(2*math.pi*i/n+t)) for i in range(n)],c)
def sym(q): return q+[(-x,y) for x,y in reversed(q)]
def wave(y,a,n,x0=-1,x1=1): return [(x0+(x1-x0)*i/60,y+a*math.sin(i/60*n*2*math.pi)) for i in range(61)]
# ---- signs: each draws in -1..1 with colours a (main) and b (ground)
def gear(p,a,b,r=.78): [p.poly([(r*1.18*math.cos(t+o),r*1.18*math.sin(t+o)) if abs(o)<.12 else (r*.9*math.cos(t+o),r*.9*math.sin(t+o)) for o in (-.2,-.11,.11,.2)],a) for t in [i*math.pi/5 for i in range(10)]]; p.disc(0,0,r*.95,a); p.disc(0,0,r*.55,b)
def drop(p,a,x=0,y=0,k=1): p.disc(x,y+.22*k,.42*k,a); p.poly([(x,y-.75*k),(x+.36*k,y+.02*k),(x-.36*k,y+.02*k)],a)
def leaf(p,a,x,y,l,t): c,s=math.cos(t),math.sin(t); q=[(u*l,.32*l*math.sin(u*math.pi)**.8) for u in [i/14 for i in range(15)]]; q+= [(u,-v) for u,v in reversed(q)]; p.poly([(x+u*c-v*s,y+u*s+v*c) for u,v in q],a)
def laurel(p,a,r=.82): [leaf(p,a,s*r*math.sin(t),r*math.cos(t),.3,(math.pi/2-t-.5) if s>0 else (math.pi/2+t+.5)) for s in (1,-1) for t in [.25+i*.33 for i in range(7)]]
def crown(p,a,y=0,k=1): p.poly([(x*k,y+v*k) for x,v in [(-.6,.35),(-.72,-.3),(-.34,.02),(0,-.45),(.34,.02),(.72,-.3),(.6,.35)]],a); [p.disc(x*k,y+v*k,.08*k,a) for x,v in ((-.72,-.34),(0,-.5),(.72,-.34))]
def sword(p,a,x0=0,t=0,l=.85): c,s=math.cos(t),math.sin(t); R=lambda q:[(x0+x*c-y*s,x*s+y*c) for x,y in q]; p.poly(R([(-.07,.45),(-.07,-l+.12),(0,-l),(.07,-l+.12),(.07,.45)]),a); p.poly(R([(-.3,.38),(.3,.38),(.3,.48),(-.3,.48)]),a); p.poly(R([(-.045,.48),(.045,.48),(.045,.8),(-.045,.8)]),a); p.disc(*R([(0,.82)])[0],.08,a)
def rays(p,a,n=16,r0=.45,r1=1,x=0,y=0): [p.poly([(x+r0*math.cos(t-.09),y+r0*math.sin(t-.09)),(x+(r1 if i%2==0 else r1*.8)*math.cos(t),y+(r1 if i%2==0 else r1*.8)*math.sin(t)),(x+r0*math.cos(t+.09),y+r0*math.sin(t+.09))],a) for i,t in ((i,2*math.pi*i/n-math.pi/2) for i in range(n))]
def head(p,a,b,ear,snout,jaw,eye): p.poly(sym([(0,-.32),(.2,-.5),*ear,(.62,-.1),(.52,.25),(snout,.45),(snout*.8,jaw),(0,jaw+.06)]),a); [p.poly([(s*.14,.04),(s*.44,-.12),(s*.36,.08)],eye) for s in (1,-1)]; p.poly(sym([(0,jaw-.22),(snout*.55,jaw-.22),(0,jaw-.06)]),b); [p.line([(s*.2,-.3),(s*.1,.1)],b,.03) for s in (1,-1)]
def skull(p,a,b): p.disc(0,-.18,.58,a); p.box(-.33,.2,.33,.62,a); [p.disc(s*.24,-.12,.17,b) for s in (1,-1)]; p.poly([(0,.08),(.09,.28),(-.09,.28)],b); [p.box(x-.02,.42,x+.02,.62,b) for x in (-.16,0,.16)]
def fist(p,a,b): p.box(-.28,.2,.28,.85,a); p.poly([(-.45,-.35),(.42,-.35),(.45,.12),(.28,.32),(-.3,.32),(-.45,.1)],a); [p.box(x,-.55,x+.19,-.05,a) for x in (-.45,-.235,-.02,.195)]; [p.line([(x,-.5),(x,-.08)],b,.025) for x in (-.245,-.03,.185)]; p.poly([(-.5,-.02),(.2,-.1),(.24,.1),(-.44,.18)],a); p.line([(-.42,-.05),(.2,-.12)],b,.025)
def eye(p,a,b): q=[(x/20,-.42*math.cos(x/20*math.pi/2)) for x in range(-20,21)]; p.poly(q+[(x,-y) for x,y in reversed(q)],a); p.disc(0,0,.34,b); p.disc(0,0,.15,a)
def anchor(p,a): p.ring(0,-.62,.16,a,.08); p.box(-.055,-.5,.055,.7,a); p.box(-.35,-.32,.35,-.22,a); p.ring(0,.12,.62,a,.12,20,160); [p.poly([(s*.68,.1),(s*.38,.42),(s*.72,.5)],a) for s in (1,-1)]
def scales(p,a): p.box(-.04,-.75,.04,.7,a); p.box(-.35,.68,.35,.8,a); p.box(-.75,-.6,.75,-.52,a); [(p.line([(s*.7,-.55),(s*.7-.26,.12)],a,.03),p.line([(s*.7,-.55),(s*.7+.26,.12)],a,.03),p.poly([(s*.7-.32,.1),(s*.7+.32,.1),(s*.7+.18,.32),(s*.7-.18,.32)],a)) for s in (1,-1)]
def flame(p,a,b,y=0,k=1): f=lambda q,c:p.poly([(x*k,y+v*k) for x,v in q],c); f([(0,-.95),(.2,-.55),(.42,-.35),(.55,.1),(.4,.5),(0,.68),(-.42,.5),(-.55,.12),(-.38,-.2),(-.25,-.05),(-.18,-.5)],a); f([(.02,-.3),(.2,.0),(.28,.28),(.12,.52),(-.12,.52),(-.27,.28),(-.1,.1)],b)
def helmet(p,a,b): p.poly([(math.cos(t)*.72,-.05-math.sin(t)*.68) for t in [i*math.pi/20 for i in range(21)]],a); p.box(-.88,-.08,.88,.1,a); p.box(-.88,.0,.88,.04,b); p.poly(sym([(0,.1),(.5,.1),(.36,.62),(0,.72)]),mix(a,b,.5)); 
def rocket(p,a,b): p.poly([(0,-.95),(.2,-.55),(.2,.4),(-.2,.4),(-.2,-.55)],a); [p.poly([(s*.2,.1),(s*.5,.55),(s*.2,.42)],a) for s in (1,-1)]; p.box(-.2,-.42,.2,-.3,b); p.poly([(-.14,.44),(.14,.44),(0,.95)],b)
def fly(p,a): [p.poly([(0,-.1),(s*.35,-.45),(s*.95,-.6),(s*.82,-.3),(s*.9,-.1),(s*.66,.02),(s*.68,.2),(s*.42,.2),(s*.2,.45)],a) for s in (1,-1)]; p.poly([(0,-.72),(.13,-.52),(.1,.5),(.22,.85),(-.22,.85),(-.1,.5),(-.13,-.52)],a)
# ---- frames
def finish(im,wear=0,lit=0,seed=1):
    r=random.Random(seed); a=im.getchannel('A'); w,h=im.size
    if wear:                                          # faded cloth: folds, stains, threadbare edge
        s=Image.new('L',(w,h),128); d=ImageDraw.Draw(s)
        for i in range(w): d.line((i,0,i,h),fill=int(128+22*math.sin(i/w*13+math.sin(i/w*5)*1.4)))
        n=Image.effect_noise((w//8,h//8),90).resize((w,h),Image.BICUBIC); s=Image.blend(s,n,.26); L=Image.merge('RGB',(s,)*3); c=ImageChops.overlay(im.convert('RGB'),L) if hasattr(ImageChops,'overlay') else im.convert('RGB'); c=Image.blend(c,Image.new('RGB',(w,h),(104,92,74)),.20*wear); m=ImageDraw.Draw(a)
        for _ in range(int(16*wear)): y=r.randrange(h); l=r.randrange(8,46); m.polygon([(w,y-r.randrange(4,16)),(w-l,y),(w,y+r.randrange(4,16))],fill=0)
        for _ in range(int(3*wear)): x,y,q=r.randrange(w),r.randrange(h),r.randrange(4,11); m.ellipse((x-q,y-q,x+q,y+q),fill=0)
        c.putalpha(a); return c
    if lit: g=im.filter(ImageFilter.GaussianBlur(16)); b=Image.new('RGBA',im.size); b.alpha_composite(g); b.alpha_composite(im); return b
    return im
def country(n):
    p=Pen(768,512); i=NAMES.index(n); c=C[n]; q=mix(c,(0,0,0),.45); w=PALE; p.d.rectangle((0,0,768,512),fill=c); F=lambda x0,y0,x1,y1,k:p.d.rectangle((x0,y0,x1,y1),fill=k)
    if i==0: [p.at(384,430+k*44,384).poly(wave(0,.045,3)+[(1,.055),(-1,.055)],w) for k in range(2)]; p.at(384,205,170); gear(p,w,c,.92); p.at(384,208,120); anchor(p,w)
    if i==1: F(300,0,372,512,w); F(0,220,768,292,w); F(318,0,354,512,q); F(0,238,768,274,q); p.at(336,256,150); p.disc(0,0,.95,c); crown(p,GOLD,.05,1)
    if i==2: p.d.polygon([(0,512),(768,512),(384,190)],fill=q); p.at(384,240,175); [(p.line([(s*.7,.8),(-s*.45,-.6)],w,.11),p.line([(-s*.05,-.92),(-s*.5,-.62),(-s*.86,-.1)],w,.13)) for s in (1,-1)]
    if i==3: F(0,0,768,110,q); F(0,402,768,512,q); p.at(384,256,120); laurel(p,GOLD,.9); p.star(0,-.02,.42,w); [p.at(384,256,1).star(230*math.cos(t),130*math.sin(t),26,w) for t in [k*math.pi/4 for k in range(8)]]
    if i==4: p.d.polygon([(0,0),(768,0),(0,512)],fill=q); p.at(384,256,150); p.ring(-.38,0,.62,w,.15); p.ring(.38,0,.62,w,.15); p.ring(-.38,0,.62,w,.15,300,360)
    if i==5: F(0,0,200,512,q); p.at(450,256,185); rays(p,GOLD,18,.5,1.15); eye(p,w,q)
    if i==6: F(0,330,768,512,(120,78,30)); p.at(384,330,150); rays(p,w,16,.62,1.6); p.disc(0,0,.62,w); F(0,332,768,512,(120,78,30)); p.d.polygon([(0,430),(250,340),(520,440),(768,350),(768,512),(0,512)],fill=(156,106,44))
    if i==7: F(0,0,768,170,w); F(0,342,768,512,q); p.at(384,256,150); p.ring(0,0,.36,DARK,.1); [p.ring(.76*math.cos(t),.76*math.sin(t),.34,DARK,.1) for t in [k*math.pi/4 for k in range(8)]]
    if i==8: p.d.polygon([(0,0),(330,256),(0,512)],fill=(120,16,18)); p.at(470,256,170); crown(p,(150,150,158),-.3,.75); p.poly(sym([(0,-.05),(.42,.02),(.5,.75),(0,.95)]),(70,70,78)); p.disc(0,.35,.1,DARK); p.poly([(-.06,.35),(.06,.35),(.1,.68),(-.1,.68)],DARK)
    if i==9: F(0,360,768,512,(90,130,170)); p.at(384,360,200); p.poly([(-1.3,0),(-.55,-1),(-.2,-.5),(.25,-1.3),(1.3,0)],(120,132,146)); p.poly([(-.55,-1),(-.72,-.72),(-.55,-.8),(-.42,-.66),(-.35,-.72)],w); p.poly([(.25,-1.3),(.02,-.9),(.2,-1),(.35,-.84),(.52,-.95)],w); p.at(150,110,60).star(0,0,1,(180,40,40))
    return finish(p.i,1,seed=i+3)
def company(n):
    p=Pen(); i=NAMES.index(n); c=mix(C[n],(255,255,255),.18) if n not in('Black',) else (176,182,192); b=(12,14,20); w=(244,247,250)
    p.poly([(-.62,-.97),(.62,-.97),(.97,-.62),(.97,.62),(.62,.97),(-.62,.97),(-.97,.62),(-.97,-.62)],c); p.poly([(x*.95,y*.95) for x,y in [(-.62,-.97),(.62,-.97),(.97,-.62),(.97,.62),(.62,.97),(-.62,.97),(-.97,.62),(-.97,-.62)]],b); p.at(256,236,175)
    if i==0: gear(p,c,b,.8); p.poly([(-.18,-.5),(.5,0),(-.18,.5)],w)
    if i==1: p.d.pieslice((256-150,236-150,256+150,236+150),180,360,fill=c); [p.box(-.98+k*.1,.1+k*.2,.98-k*.1,.2+k*.2,w if k==0 else c) for k in range(4)]
    if i==2: p.gon(0,0,1,6,c); p.gon(0,0,.82,6,b); drop(p,w,0,-.02,.95)
    if i==3: leaf(p,c,0,.45,1.05,-math.pi/2-.62); leaf(p,w,0,.45,1.05,-math.pi/2+.62); p.box(-.05,.4,.05,.9,c); p.ring(0,.05,.98,c,.05,120,60)
    if i==4: p.poly([(-.95,.62),(-.5,-.55),(.1,-.9),(.7,-.35),(.95,.62)],c); p.poly([(-.5,-.55),(-.15,.62),(-.95,.62)],mix(c,b,.45)); p.poly([(.1,-.9),(.2,.62),(-.15,.62),(-.5,-.55)],mix(c,w,.35)); p.box(-.95,.7,.95,.8,w)
    if i==5: p.box(-.55,-.55,.55,.55,c); p.box(-.4,-.4,.4,.4,b); [(p.box(k-.05,-.85,k+.05,-.55,c),p.box(k-.05,.55,k+.05,.85,c),p.box(-.85,k-.05,-.55,k+.05,c),p.box(.55,k-.05,.85,k+.05,c)) for k in (-.36,0,.36)]; p.at(256,236,62); eye(p,w,c)
    if i==6: p.disc(0,0,.95,c); p.disc(0,0,.8,b); [p.box(x,-.32,x+.17,.38,c) for x in (-.48,-.085,.31)]; p.poly([(-.62,-.38),(0,-.68),(.62,-.38)],w); p.box(-.62,.42,.62,.54,w)
    if i==7: p.poly([(-.95,-.42),(.2,-.42),(.2,-.85),(.98,0),(.2,.85),(.2,.42),(-.95,.42)],c); p.poly([(-.7,-.17),(.35,-.17),(.35,-.36),(.68,0),(.35,.36),(.35,.17),(-.7,.17)],b); p.box(-.95,-.05,-.1,.05,w)
    if i==8: [p.box(x,-.6 if abs(x)>.6 else -.85,x+.2,.7,c) for x in (-.9,-.55,.35,.7)]; p.box(-.95,.7,.95,.84,c); p.poly([(-.17,.7),(-.17,-.2),(0,-.62),(.17,-.2),(.17,.7)],w); p.box(-.17,.42,.17,.5,b)
    if i==9: p.poly([(-.2,-.9),(.2,-.9),(.2,-.25),(.75,.8),(-.75,.8),(-.2,-.25)],c); p.poly([(-.12,-.82),(.12,-.82),(.12,-.2),(.6,.72),(-.6,.72),(-.12,-.2)],b); p.poly(wave(.22,.05,1.5,-.35,.35)+[(.6,.72),(-.6,.72)],(70,190,230)); p.star(.02,.48,.17,w,4,.3)
    f=ImageFont.truetype('C:/Windows/Fonts/bahnschrift.ttf',52); t=words('g_firm')[0][i].upper()
    while p.d.textlength(t,font=f)>350: f=f.font_variant(size=f.size-2)
    p.d.text((256,452),t,font=f,fill=w,anchor='mm'); return finish(p.i,lit=1)
def band(n):
    p=Pen(); i=NAMES.index(n); c=C[n] if n!='Black' else (92,94,104); b=(22,22,24); m=(96,98,100); p.gon(0,0,.99,6,GOLD,math.pi/6); p.gon(0,0,.93,6,b,math.pi/6); [p.disc(.84*math.sin(k*math.pi/3+math.pi/6),-.84*math.cos(k*math.pi/3+math.pi/6),.045,GOLD) for k in range(6)]
    [p.box(-.62,-.03+k,-.42,.03+k,(210,170,20)) for k in ()]; p.at(256,232,172)
    if i==0: [(p.line([(-s*.62,.8),(s*.55,-.62)],m,.08),p.poly([(s*.78,-.92),(s*.38,-.66),(s*.64,-.42)],c)) for s in (1,-1)]; p.star(0,.02,.34,GOLD,4,.35)
    if i==1: head(p,c,b,[(.42,-1),(.66,-.95)],.2,.95,GOLD)
    if i==2: head(p,c,b,[(.5,-.6),(.92,-.42),(.86,.05)],.34,.85,GOLD)
    if i==3: p.poly(sym([(0,-.85),(.36,-.72),(.72,-.25),(.6,.15),(.24,.42),(.16,.8),(0,.86)]),c); [p.poly([(s*.12,-.12),(s*.5,-.3),(s*.4,.0)],GOLD) for s in (1,-1)]; [p.poly([(s*.14,.36),(s*.24,.34),(s*.17,.78)],PALE) for s in (1,-1)]; p.line([(0,.62),(0,.95)],(200,30,30),.05)
    if i==4: head(p,c,b,[(.46,-.86),(.62,-.62)],.28,.9,GOLD)
    if i==5: p.at(256,240,195); skull(p,c,b); [p.disc(s*.24,-.12,.06,GOLD) for s in (1,-1)]
    if i==6: [p.disc(0,.55-k*.22,.62,mix(c,b,.45),.2) or p.disc(0,.5-k*.22,.62,c,.2) for k in range(4)]; sword(p,PALE,0,.75,.95); sword(p,PALE,0,-.75,.95)
    if i==7: p.at(256,250,180); skull(p,c,b); [p.poly([(s*.28,-.66),(s*.86,-1.08),(s*.62,-.32)],PALE) for s in (1,-1)]
    if i==8: p.poly(sym([(0,-.88),(.7,-.66),(.66,.2),(0,.92)]),c); p.poly(sym([(0,-.74),(.56,-.56),(.53,.14),(0,.74)]),b); sword(p,GOLD,0,0,.62)
    if i==9: fly(p,c)
    p.at(256,256,256); p.poly([(-.34,.62),(.3,.62),(.42,.72),(.3,.82),(-.34,.82)],BONE); p.disc(.3,.72,.03,b); f=ImageFont.truetype('C:/Windows/Fonts/consolab.ttf',46); p.d.text((248,440),'$'+('900','1200','1500','800','1900','2400','5000','1300','3100','2200')[i],font=f,fill=b,anchor='mm'); return p.i     # the price tag
def zealot(n):
    p=Pen(); i=NAMES.index(n); c=C[n]; q=mix(c,(0,0,0),.5); g=GOLD; p.poly([(-.72,-.98),(.72,-.98),(.72,.72),(.36,.98),(0,.74),(-.36,.98),(-.72,.72)],g); p.poly([(-.66,-.92),(.66,-.92),(.66,.69),(.36,.9),(0,.67),(-.36,.9),(-.66,.69)],q); p.box(-.86,-.99,.86,-.93,g); [p.disc(s*.88,-.96,.07,g) for s in (1,-1)]
    p.at(256,240,150); rays(p,mix(g,q,.25),24,.75,1.2); p.disc(0,0,.86,g); p.disc(0,0,.76,c if n not in('White','Gold') else q); p.at(256,240,112); b=c if n not in('White','Gold') else q; w=PALE
    if i==0: p.poly([(-.2,.85),(-.3,.1),(-.3,-.35),(.3,-.35),(.42,-.02),(.3,.3),(.2,.85)],w); [p.box(x,-.85,x+.12,-.3,w) for x in (-.3,-.14,.02,.18)]; eye(p.at(256,254,40),b,w)
    if i==1: flame(p,w,b)
    if i==2: p.poly(sym([(0,-.72),(.6,-.3),(.5,-.3),(.5,.6),(0,.6)]),w); p.star(0,.12,.3,b); p.box(-.75,.62,.75,.74,w)
    if i==3: laurel(p,w,.78); leaf(p,w,0,.4,.85,-math.pi/2)
    if i==4: sword(p,w,0,math.pi,.8); [p.ring(0,-.1,.62,w,.1,a,a+100) for a in (-50,130)]
    if i==5: p.box(-.06,-.85,.06,.85,w); p.poly([(.06,-.75),(.8,-.75),(.55,-.42),(.8,-.1),(.06,-.1)],w); p.poly([(-.06,-.75),(-.8,-.75),(-.55,-.42),(-.8,-.1),(-.06,-.1)],w)
    if i==6: p.d.pieslice((256-70,240-50,256+70,240+90),180,360,fill=w); rays(p,w,14,.75,1.02,0,.18); p.box(-.95,.2,.95,.34,w); p.box(-.7,.44,.7,.54,w)
    if i==7: flame(p,w,b,-.28,.62); p.poly([(-.26,.18),(.26,.18),(.1,.92),(-.1,.92)],w)
    if i==8: eye(p,w,b); [p.line([(0,.0),(0,-.0)],w,.02)]; p.box(-.05,.45,.05,.85,w); p.box(-.05,-.85,.05,-.45,w)
    if i==9: sword(p,w,0,0,.9); laurel(p,w,.72)
    p.at(256,120,70); crown(p,g,-.62,.62); return p.i
def rebel(n,of=None):
    of=of or country; f=of(n); r=random.Random(NAMES.index(n)+40); W=f.size[0]; f=Image.blend(f,Image.merge('RGBA',(*[Image.new('L',f.size,v) for v in (52,46,42)],f.getchannel('A'))),.42); a=f.getchannel('A'); d=ImageDraw.Draw(a); m=W//2
    if of is country: q=[(0,512)]+[(x,430+r.randrange(-46,40)) for x in range(0,800,38)]+[(768,512)]; d.polygon(q,fill=0)
    d.polygon([(m+176,0),(m+216,0),(m+246,170),(m+222,240),(m+202,150)],fill=0); f.putalpha(a)
    p=Pen(W,512); s=(236,232,220) if n!='White' else (190,24,22); p.at(m,230,190); p.ring(0,0,1.02,s,.09); fist(p.at(m,226,165),s,(60,40,36)); [p.d.line((x,y,x,y+r.randrange(30,110)),fill=s,width=r.randrange(4,9)) for x,y in ((m-134,350),(m+86,380),(m+16,400))]; f.alpha_composite(p.i); return f
def state(n):
    """A state that is a company: the flag on the left and the mark on the right, sewn together with gold."""
    a,b=[q.crop(q.getbbox()).resize((512,512),1) for q in (country(n),company(n))]; m=Image.new('L',(512,512),0); d=ImageDraw.Draw(m); d.polygon([(0,0),(300,0),(212,512),(0,512)],fill=255); f=Image.composite(a,b,m); l=Image.new('RGBA',(512,512),(0,0,0,0)); d=ImageDraw.Draw(l); d.line((300,0,212,512),fill=GOLD+(255,),width=16); [d.ellipse((x-13,y-13,x+13,y+13),fill=(40,36,30,255)) for x,y in ((283,100),(256,256),(229,412))]; l.putalpha(Image.composite(l.getchannel('A'),Image.new('L',(512,512),0),f.getchannel('A').point(lambda v:255 if v>90 else 0))); f.alpha_composite(l); return f
def words(name):
    """The lists of names in src/uniform.c: the plates of the signs and the army names must agree."""
    import re; from pathlib import Path; t=(Path(__file__).resolve().parents[2]/'src'/'uniform.c').read_text(); b=t[re.search(r'\b'+name+r'(\[\w+\])+ = ',t).end():]; q=re.findall(r'"([^"]*)"',b[:b.index(';')]); return [q[i:i+10] for i in range(0,len(q),10)]
def export(out):
    """src/emblems.h for src/sign.c: nine sheets of ten emblems with their name plates and the post, 128 x 128, each with its own 256 colours, deflated."""
    import zlib; kinds=(country,company,band,zealot); text=[words(n)[0] for n in ('g_land_','g_firm','g_bands','g_devout')]+words('g_rebels')+[words('g_state')[0]]; raw=b''; cells=[]
    for k in range(9):
        for i,n in enumerate(NAMES):
            f=state(n) if k==8 else kinds[k](n) if k<4 else rebel(n,kinds[k-4]); f=f.crop(f.getbbox()); r=min(112/f.size[0],94/f.size[1]); f=f.resize((round(f.size[0]*r),round(f.size[1]*r)),1); c=Image.new('RGBA',(128,128),(0,0,0,0)); d=ImageDraw.Draw(c); c.alpha_composite(f,((128-f.size[0])//2,(97-f.size[1])//2))
            col=mix(C[n],(255,255,255),.15) if n!='Black' else (120,124,134); d.rectangle((1,98,126,125),fill=(150,156,164)); d.rectangle((3,100,124,123),fill=(14,15,18)); d.rectangle((3,121,124,123),fill=col); t=text[k][i].upper(); F=ImageFont.truetype('C:/Windows/Fonts/bahnschrift.ttf',21)
            while d.textlength(t,font=F)>116: F=F.font_variant(size=F.size-1)
            d.text((64,111),t,font=F,fill=(250,214,150) if k!=1 else (244,247,250),anchor='mm'); cells.append(c)
    c=Image.new('RGBA',(128,128),(0,0,0,0)); d=ImageDraw.Draw(c); [d.line((x,30,x,127),fill=mix((40,46,70),(150,160,190),1-abs(x-60)/9)) for x in range(56,73)]; cells.append(c)
    for c in cells:
        q=c.quantize(64,method=2,dither=0) if c is not cells[-1] else c.quantize(32,method=2,dither=0); a=q.convert('RGBA'); pal={}; ix=bytearray()
        for px in a.getdata(): px=px if px[3] else (0,0,0,0); ix.append(pal.setdefault(px,len(pal)))
        raw+=b''.join(bytes((v[0]*v[3]//255,v[1]*v[3]//255,v[2]*v[3]//255,v[3])) for v in pal).ljust(1024,b'\0')+bytes(ix)
    z=zlib.compressobj(9,8,-15); z=z.compress(raw)+z.flush(); open(out,'w',newline='\n').write('/* Written by tools/emblems/make_emblems.py: the emblems of the armies, our own drawings. See sign.c. */\nstatic const unsigned char g_emblems[] = {\n'+'\n'.join(','.join(str(b) for b in z[i:i+60])+',' for i in range(0,len(z),60))+'\n};\n'); print(len(z),'bytes')
    S=Image.new('RGB',(10*132,9*132),(70,90,70)); [S.paste(c,(i%10*132,i//10*132),c) for i,c in enumerate(cells[:90])]; return S
SUB=('Conscript','Rocket trooper','Saboteur','Mercenary','Zealot','Loyal guard','Assassin','Spy','Diplomat','Lawyer','Negotiator','R&D department','Rebel','Upgraded vehicle')
def subclass(k):
    p=Pen(); dark=(24,26,30); rim={3:GOLD,4:GOLD,5:GOLD,6:(170,24,26),7:(80,150,170),8:(90,130,200),9:(176,182,192),10:(190,150,70),11:(60,190,210),12:(200,60,40),13:(150,170,190)}.get(k,(112,120,96)); p.poly(sym([(0,-.98),(.84,-.72),(.8,.3),(0,.98)]),rim); p.poly(sym([(0,-.89),(.75,-.65),(.71,.25),(0,.86)]),dark); p.at(256,234,150); w=PALE
    [lambda:helmet(p,(120,140,90),dark),lambda:rocket(p,w,(230,110,30)),lambda:(p.disc(-.08,.2,.58,w),p.box(-.2,-.5,.04,-.3,w),p.line([(-.08,-.5),(.12,-.74),(.42,-.7)],w,.07),p.star(.56,-.7,.28,(240,150,30),7,.45),p.box(-.34,.14,.18,.24,dark)),
     lambda:(p.disc(0,-.05,.62,GOLD),p.disc(0,-.05,.5,dark),sword(p,GOLD,0,.0,.9),[p.poly([(x-.06,.9),(x-.06,.62),(x,.48),(x+.06,.62),(x+.06,.9)],w) for x in (-.55,-.36,.36,.55)]),lambda:(rays(p,GOLD,16,.4,1.05),p.disc(0,0,.52,dark),flame(p.at(256,234,80),w,(230,120,30))),lambda:(p.star(0,-.05,.82,GOLD),laurel(p,w,.95)),
     lambda:(p.poly([(0,.95),(.16,.55),(.13,-.25),(-.13,-.25),(-.16,.55)],w),p.box(-.42,-.35,.42,-.22,(170,24,26)),p.box(-.07,-.85,.07,-.3,(170,24,26)),drop(p,(200,24,26),.5,.55,.42)),lambda:(p.poly([(-.42,-.12),(-.32,-.72),(0,-.62),(.32,-.72),(.42,-.12)],w),p.disc(0,-.1,.85,w,.15),eye(p.at(256,284,95),(80,190,210),dark)),
     lambda:(leaf(p,w,-.1,.25,.95,-2.5),leaf(p,w,-.1,.25,.85,-.95),p.poly([(-.55,.2),(.35,.05),(.62,.2),(.3,.4),(-.1,.52)],w),p.disc(.52,.16,.15,w),[leaf(p,(90,160,70),.62+o*.14,.28+o*.16,.24,1.2+s) for o in range(3) for s in (0,-1.4)]),lambda:scales(p,w),
     lambda:([p.poly([(s*.95,-.3),(s*.55,-.45),(s*.02,-.05),(s*.1,.25),(s*.5,.35),(s*.95,.2)],w if s>0 else GOLD) for s in (1,-1)],[p.line([(x,.0),(x+.1,.3)],dark,.05) for x in (-.16,.0,.16)],p.disc(0,-.62,.17,GOLD),p.disc(0,-.62,.09,dark)),lambda:(gear(p,(60,190,210),dark,.78),p.poly([(-.1,-.42),(.1,-.42),(.1,-.12),(.36,.42),(-.36,.42),(-.1,-.12)],w)),
     lambda:fist(p,(220,70,50),dark),lambda:(p.poly([(-.85,.45),(-.7,.0),(-.35,-.05),(-.25,-.32),(.35,-.32),(.45,-.05),(.75,.0),(.85,.45)],w),p.box(.3,-.25,1.0,-.15,w),[p.disc(x,.42,.12,dark) for x in (-.55,-.18,.18,.55)],[p.poly([(-.35,y),(0,y-.24),(.35,y),(.35,y+.12),(0,y-.12),(-.35,y+.12)],GOLD) for y in (-.62,-.42)])][k]()
    return p.i
def sheet(out):
    F=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',24); f=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',15); W=1900; S=Image.new('RGB',(W,1560),(38,41,46)); D=ImageDraw.Draw(S)
    L={'Countries: faded flags of states that lost their power':(country,words('g_land_')[0]),'Corporations: splinters of LED U.S., the real powers':(company,words('g_firm')[0]),'Mercenary bands: armed contractors with a price':(band,words('g_bands')[0]),
       'Zealots: crests of the lost empire':(zealot,words('g_devout')[0]),'Rebels: the flag they left, under their own sign':(rebel,words('g_rebels')[0])}
    y=8
    for t,(fn,names) in L.items():
        D.text((16,y),t,font=F,fill='white')
        for i,n in enumerate(names): q=fn(NAMES[i]); q.thumbnail((172,176),1); S.paste(q,(i*188+12+(172-q.size[0])//2,y+38+(176-q.size[1])//2),q); D.text((i*188+98,y+226),n,font=f,fill=(225,225,225),anchor='mm')
        y+=250
    D.text((16,y+22),'Subclasses',font=F,fill='white')
    for i,n in enumerate(SUB): q=subclass(i); q.thumbnail((124,124),1); S.paste(q,(i*134+14,y+58),q); D.text((i*134+76,y+194),n,font=f,fill=(225,225,225),anchor='mm')
    S.crop((0,0,W,y+215)).save(out)
if __name__=='__main__': export(sys.argv[2]) if sys.argv[1]=='--game' else sheet(sys.argv[1])
