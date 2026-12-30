"""Draws the flags, logos and emblems of the War of Attrition for src/sign.c, and the banners of its menu for src/banner.c. All of it is our own: made-up beasts, machines and relics, drawn from curves in heraldry.py
and armies.py. Nothing comes from the game's files, and nothing may stand for a real faith, state, party or brand: no sun, moon, single star or eye, cross, wreath, fist, eagle, spoked wheel or crossed tools.
    make_emblems.py --game src/emblems.h     the emblems (on Windows, for the font of the name plates)
    make_emblems.py --menu src/banners.h     the banners of the menu
    make_emblems.py page.png                 everything on one page, to look at"""
import sys, re, random, zlib
from pathlib import Path
from multiprocessing import Pool
from PIL import ImageFont
sys.path.insert(0,str(Path(__file__).resolve().parent))
from armies import *
NAMES=("Teal","Blue","Red","Green","Grey","Purple","Gold","Orange","Black","White"); PALE=(232,234,230); FONTS='C:/Windows/Fonts/'
RULE=(0,2,3,1,1,2,2,0,4,1)    # the form of rule each country starts with, as g_rule in src/duty.c: 0 democracy, 1 federation, 2 monarchy, 3 council state, 4 military rule
VOW=(0,2,1,1,4,3,2,0,3,4)     # the form of rule the zealots want back, as g_vow there
R4=lambda x0,y0,x1,y1:[(x0,y0),(x1,y0),(x1,y1),(x0,y1)]
def font(f,n):
    try: return ImageFont.truetype(FONTS+f,n)
    except OSError: assert '--game' not in sys.argv,'the name plates need the fonts of Windows'; return ImageFont.load_default(n*.8)
def words(name):
    """The lists of names in src/uniform.c: the plates of the signs and the army names must agree."""
    t=(Path(__file__).resolve().parents[2]/'src'/'uniform.c').read_text(); b=t[re.search(r'\b'+name+r'(\[\w+\])+ = ',t).end():]; q=re.findall(r'"([^"]*)"',b[:b.index(';')]); return [q[i:i+10] for i in range(0,len(q),10)]
def dye(i): return LANDS[i][0],LANDS[i][2],LANDS[i][3]
def hide(i): c=LANDS[i][0]; return (mix(c,(255,255,255),.6),mix(c,(0,0,0),.45))
# ---- the armies
def country(i,v=None): return land(i,RULE[i] if v is None else v)
HEM=([(1,.86),(-1,.86)],[(1,1),(0,.72),(-1,1)],[(1,.74),(.5,1),(0,.76),(-.5,1),(-1,.74)],[(1,.82),(.7,1),(-.7,1),(-1,.82)],[(1,.66),(0,1),(-1,.66)])
def hung(im,hem,g,torn=0):
    """A picture as a cloth that hangs from a pole, with a golden edge and a hem of its own."""
    w,h=im.size; H=h//2; a=Art(w,h); m=Image.new('L',(a.w,a.h),0); pad=w*.05; X=w/2-pad; a.at(w/2,h/2,1); q=[(-X,-H+h*.045),(X,-H+h*.045)]+[(x*X,y*(H-3)) for x,y in HEM[hem]]; a.put([q],GOLD,bevel=3,line=2,shadow=0); e=w*.022; q=[(-X+e,-H+h*.045+e),(X-e,-H+h*.045+e)]+[(x*(X-e),y*(H-3)-e*1.3) for x,y in HEM[hem]]
    m=a.mask([q]); f=im.convert('RGBA').resize((a.w,a.h),Image.BICUBIC); f.putalpha(m); a.i.alpha_composite(f); a.put([R4(-w/2+w*.03,-H+h*.012,w/2-w*.03,-H+h*.066)],GOLD,bevel=h*.016,line=2,shadow=5); r=w*.042; [a.gem(s*(w/2-r*1.1),-H+h*.039,r,g,6) for s in (1,-1)]; return a.out()
def zealot(i):
    """The flag of the zealots: a cloth from a pole. Field and hem show the form of rule they want back, the middle shows the relic of their order."""
    c,_,g=dye(i); return hung(flag(VOW[i],mix(c,(20,8,24),.28),RELICS[i],hide(i),g,i+60).crop((194,0,574,512)),VOW[i],g)
def band(i):
    """The badge of a band: a riveted plate with their beast, and the price tag."""
    c,_,g=dye(i); c=(92,94,104) if i==8 else c; a=Art(512,512).at(256,256,250); a.put([gon(0,0,.98,6,math.pi/6)],BRASS,bevel=.06,shadow=0); a.put([gon(0,0,.88,6,math.pi/6)],IRON,bevel=.04,shadow=0); a.put([gon(0,0,.8,6,math.pi/6)],(mix(c,(0,0,0),.5),mix(c,(0,0,0),.82)),bevel=.05,shadow=0)
    clip=a.mask([gon(0,0,.79,6,math.pi/6)]); [a.put([[(x,.8),(x+.16,.8),(x+.56,.0),(x+.4,.0)]],(mix(c,(0,0,0),.35),mix(c,(0,0,0),.7)),flat=True,line=0,shadow=0,clip=clip) for x in [-1.3+k*.34 for k in range(8)]]; rivets(a,[(.93*math.sin(k*math.pi/3+math.pi/6),-.93*math.cos(k*math.pi/3+math.pi/6)) for k in range(6)],.045,STEEL)
    BEASTS[i](a.at(256,226,158),hide(i),g); a.at(256,256,256).put([[(-.4,.6),(.34,.6),(.48,.72),(.34,.84),(-.4,.84)]],BONE,bevel=.03,line=.012); a.put([circle(.34,.72,.03)],(INK,INK),flat=True,line=0,shadow=0); im=a.out()
    ImageDraw.Draw(im).text((244,440),'$'+('900','1200','1500','800','1900','2400','5000','1300','3100','2200')[i],font=font('consolab.ttf',50),fill=(30,24,20),anchor='mm'); return im
def chamfer(k,t=.36): return [(-1*k+t*k,-k),(k-t*k,-k),(k,-k+t*k),(k,k-t*k),(k-t*k,k),(-k+t*k,k),(-k,k-t*k),(-k,-k+t*k)]
def company(i):
    """The mark of a company on lit glass, with its name."""
    c,_,g=dye(i); c=(150,156,170) if i==8 else c; a=Art(512,512).at(256,256,248); a.put([chamfer(.98)],STEEL,bevel=.06,shadow=0); a.put([chamfer(.9)],(mix(c,(255,255,255),.45),mix(c,(0,0,0),.2)),bevel=.03,line=.012,shadow=0); a.put([chamfer(.84)],((26,32,46),(6,8,14)),bevel=.05,line=.012,shadow=0); r=random.Random(i)
    for _ in range(16): x=r.randrange(-7,8)*.105; y=r.randrange(-7,5)*.105; l=r.choice((.1,.2,.32)); q=mix(c,(10,12,18),.55); a.put([limb([(x,y),(x,y+l)],.014,.014),circle(x,y,.02,n=12),circle(x,y+l,.02,n=12)],(q,q),flat=True,line=0,shadow=0)
    MARKS[i](a.at(256,218,150),hide(i),g); im=a.out(); d=ImageDraw.Draw(im); f=font('bahnschrift.ttf',54); t=words('g_firm')[0][i].upper()
    while d.textlength(t,font=f)>318: f=f.font_variant(size=f.size-2)
    d.text((256,430),t,font=f,fill=(246,248,252),anchor='mm'); return im
def guild(i):
    """The seal of a house of the Assassins Guild: the mask, and as many lights as the house has in its number."""
    c,_,g=dye(i); c=(92,94,104) if i==8 else c; r=((214,54,60),(84,8,14)); a=Art(512,512).at(256,256,250); a.put([gon(0,0,.98,8,math.pi/8)],r,bevel=.06,shadow=0); a.put([gon(0,0,.88,8,math.pi/8)],((40,40,50),(8,8,12)),bevel=.05,shadow=0); a.put([circle(0,0,.78)],T2(c),bevel=.04,holes=[circle(0,0,.7)],shadow=0); [a.gem(.74*math.sin(t),-.74*math.cos(t),.07,g,4,t) for t in [(j-i/2)*math.pi/7 for j in range(i+1)]]; mask(a.at(256,262,172),hide(i),g); return a.out()
T2=lambda k:(mix(k,(255,255,255),.4),mix(k,(0,0,0),.4))
def spray(im,x,y,k,c,seed):
    """The rat of the rebels, sprayed on whatever the picture shows."""
    w,h=im.size; q,o,p=rat(); m=Image.new('L',(w*2,h*2),0); d=ImageDraw.Draw(m); P=lambda s,z=1:[((x+u*k*z)*2,(y+v*k*z)*2) for u,v in s]; [d.polygon(P(s),fill=v) for l,v in ((q,255),(o,0),(p,255)) for s in l]; r=random.Random(seed); n=np.random.default_rng(seed)
    for u,v,l in ((-.3,.36,.5),(.22,.5,.36),(.03,.84,.3),(-.52,-.0,.7),(.46,.06,.42)): l*=r.uniform(.7,1.2); X,Y=(x+u*k)*2,(y+v*k)*2; d.line((X,Y,X,Y+l*k*2),fill=255,width=max(2,int(k*.05))); d.ellipse((X-k*.045,Y+l*k*2-k*.05,X+k*.045,Y+l*k*2+k*.05),fill=255)
    soft=np.asarray(m.filter(ImageFilter.GaussianBlur(k*.16)),np.float32)/255; hard=np.asarray(m.filter(ImageFilter.GaussianBlur(1.6)),np.float32)/255; dots=(n.random(soft.shape)<soft*.10)*.7; z=np.maximum(np.maximum(hard*(.9+.1*n.random(soft.shape)),soft*.28),dots); z=Image.fromarray((np.clip(z,0,1)*255).astype(np.uint8)).resize((w,h),Image.LANCZOS)
    s=Image.new('RGBA',(w,h),tuple(c)+(255,)); s.putalpha(ImageChops.multiply(z,im.getchannel('A'))); r=im.copy(); r.alpha_composite(s); return r
def torn(im,seed,low=1):
    """Dirt over the picture, a ragged lower edge and a long tear."""
    w,h=im.size; r=random.Random(seed); A=im.getchannel('A'); im=Image.blend(im,Image.merge('RGBA',(*[Image.new('L',im.size,v) for v in (40,36,34)],A)),.5); d=ImageDraw.Draw(A)
    if low: d.polygon([(0,h)]+[(x,h*.9+r.randrange(-int(h*.08),int(h*.08))) for x in range(0,w+40,max(8,w//22))]+[(w,h)],fill=0)
    x=w*.74; d.polygon([(x,0),(x+w*.06,0),(x+w*.085,h*.3),(x+w*.055,h*.45),(x+w*.03,h*.28)],fill=0); im.putalpha(A); return im
def rebel(of,i): im=of(i); w,h=im.size; return spray(torn(im,i+40,of is country),w/2,h*.47,h*.36,(240,236,224) if i!=9 else (255,120,60),i+7)
def sewn(a,b,w,h):
    """Two pictures as one, sewn together with gold."""
    a,b=a.resize((w,h),1),b.resize((w,h),1); m=Image.new('L',(w,h),0); x0,x1=w*.59,w*.41; ImageDraw.Draw(m).polygon([(0,0),(x0,0),(x1,h),(0,h)],fill=255); f=Image.composite(a,b,m); s=Art(w,h).at(0,0,1); s.put([[(x0-w*.02,0),(x0+w*.02,0),(x1+w*.02,h),(x1-w*.02,h)]],GOLD,bevel=w*.012,line=2,shadow=5); n=9
    for k in range(n): t=(k+.5)/n; x=x0+(x1-x0)*t; y=h*t; s.put([limb([(x-w*.045,y+w*.012),(x+w*.045,y-w*.012)],w*.016,w*.016)],BONE,bevel=2,line=1.5,shadow=2)
    q=s.out(); q.putalpha(ImageChops.multiply(q.getchannel('A'),f.getchannel('A'))); f.alpha_composite(q); return f
def state(i): q=company(i); return sewn(country(i).crop((128,0,640,512)),q.crop(q.getbbox()),512,512)
def badge(k):
    """The small seal that src/sign.c sets on a flag or logo, as src/duty.c has its form of rule: 0 to 4 as in RULE, 5 to 7 growth, monopoly and dividend of a company."""
    a=Art(128,128).at(64,64,62); a.put([circle(0,0,.98)],GOLD,bevel=.1,line=0,shadow=0); a.put([circle(0,0,.82)],((40,48,66),(10,12,20)),bevel=.08,shadow=0); w=STEEL; o=dict(line=.03,shadow=0)
    if k==0: [a.put([R4(x-.17,y-.17,x+.17,y+.17)],GOLD if (n+m)%2 else w,bevel=.06,**o) for n,x in enumerate((-.38,0,.38)) for m,y in enumerate((-.38,0,.38))]
    if k==1: [a.put([gon(x,y,.36,6)],t,bevel=.1,**o) for x,y,t in ((-.33,-.22,w),(.33,-.22,w),(0,.34,GOLD))]
    if k==2: a.put([[(-.52,.44),(-.66,-.3),(-.28,.0),(0,-.6),(.28,.0),(.66,-.3),(.52,.44)]],GOLD,bevel=.1,**o); a.gem(0,.16,.17,(90,220,255),4)
    if k==3: [a.put([circle(.55*math.sin(t),.55*math.cos(t),.16)],w,bevel=.06,**o) for t in [(j+.5)*math.pi/4 for j in range(8)]]; a.put([circle(0,0,.32)],GOLD,bevel=.1,**o)
    if k==4: [a.put([[(-.52,y),(0,y-.32),(.52,y),(.52,y+.2),(0,y-.12),(-.52,y+.2)]],t,bevel=.06,**o) for y,t in ((-.16,GOLD),(.12,w),(.4,GOLD))]
    if k==5: a.put([[(0,-.64),(.52,-.08),(.2,-.08),(.2,.58),(-.2,.58),(-.2,-.08),(-.52,-.08)]],w,bevel=.1,**o)
    if k==6: a.put([gon(0,0,.6,6)],GOLD,bevel=.1,**o); a.gem(0,0,.32,(90,220,255),6)
    if k==7: [a.put([circle(0,y,.52,.2)],w if j%2 else GOLD,bevel=.06,**o) for j,y in enumerate((.36,.14,-.08,-.3))]
    return a.out()
# ---- for the game
def cell(t):
    """One picture of 128 x 128. t: ('sheet',k,i,name), ('rule',v,i,name), ('post',), ('badge',k)"""
    c=Image.new('RGBA',(128,128),(0,0,0,0)); d=ImageDraw.Draw(c)
    if t[0]=='post': [d.line((x,30,x,127),fill=mix((40,46,70),(150,160,190),1-abs(x-60)/9)) for x in range(56,73)]; return c
    if t[0]=='badge': c.alpha_composite(badge(t[1]).resize((28,28),1),(0,0)); return c
    k,i=t[1:3]; kinds=(country,company,band,zealot); f=country(i,(RULE[i]+k)%5) if t[0]=='rule' else guild(i) if k==9 else state(i) if k==8 else kinds[k](i) if k<4 else rebel(kinds[k-4],i); f=f.crop(f.getbbox()); r=min(112/f.size[0],94/f.size[1]); f=f.resize((round(f.size[0]*r),round(f.size[1]*r)),1); c.alpha_composite(f,((128-f.size[0])//2,(97-f.size[1])//2))
    col=mix(LANDS[i][0],(255,255,255),.15) if i!=8 else (120,124,134); d.rectangle((1,98,126,125),fill=(150,156,164)); d.rectangle((3,100,124,123),fill=(14,15,18)); d.rectangle((3,121,124,123),fill=col); s=t[3].upper(); F=font('bahnschrift.ttf',21)
    while d.textlength(s,font=F)>116: F=F.font_variant(size=F.size-1)
    d.text((64,111),s,font=F,fill=(250,214,150) if t[0]=='rule' or k!=1 else (244,247,250),anchor='mm'); return c
def packed(im,n):
    """1024 bytes of palette (red, green, blue times alpha, alpha), then a byte for each pixel."""
    a=np.asarray(im.convert('RGBA')).copy(); al=a[...,3]; al[al<12]=0; al[al>243]=255; a[al==0]=0; soft=(al>0)&(al<255); al[soft]=(al[soft]//43)*43+21; op=al==255; q=Image.fromarray(a[...,:3]); keep=n if not soft.any() else n-24
    A=np.zeros(al.shape,np.uint8); pal=[(0,0,0,0)]; one=lambda sel,cnt:Image.fromarray(a[sel][None,:,:3]).quantize(cnt,method=0,kmeans=2,dither=0)
    if op.any(): z=one(op,keep-1); P=z.getpalette()[:3*(keep-1)]; ix=np.asarray(z)[0]; A[op]=ix+1; pal+=[tuple(P[3*j:3*j+3])+(255,) for j in range(ix.max()+1)]
    for v in np.unique(al[soft]): s=al==v; z=one(s,4); P=z.getpalette(); ix=np.asarray(z)[0]; A[s]=ix+len(pal); pal+=[tuple(P[3*j:3*j+3])+(int(v),) for j in range(ix.max()+1)]
    assert len(pal)<=256; return b''.join(bytes((r*o//255,g*o//255,b*o//255,o)) for r,g,b,o in pal).ljust(1024,b'\0')+A.tobytes()
def header(out,name,what,raw):
    z=zlib.compressobj(9,8,-15); z=z.compress(raw)+z.flush(); open(out,'w',newline='\n').write(f'/* Written by tools/emblems/make_emblems.py: {what}, our own drawings. */\nstatic const unsigned char {name}[] = {{\n'+'\n'.join(','.join(str(b) for b in z[i:i+60])+',' for i in range(0,len(z),60))+'\n};\n'); print(out,len(z),'bytes')
def cells():
    """Ten sheets of ten, the post, eight seals, and the countries again under their four other forms of rule: place 109 + 10 * (v - 1) + i has the rule (RULE[i] + v) % 5."""
    text=[words(n)[0] for n in ('g_land_','g_firm','g_bands','g_devout')]+words('g_rebels')+[words('g_state')[0],words('g_guild')[0]]; T=[('sheet',k,i,text[k][i]) for k in range(10) for i in range(10)]+[('post',)]+[('badge',k) for k in range(8)]+[('rule',v,i,text[0][i]) for v in range(1,5) for i in range(10)]
    with Pool(4) as p: return p.map(cell,T,2)
def export(out): header(out,'g_emblems','the emblems of the armies',b''.join(packed(c,96) for c in cells()))
BW,BH=450,660                 # three pixels for each unit of src/banner.h
def menu(k):
    """The banners of the menu: a country under each form of rule, a company, a band, zealots, a state that is a company, rebels."""
    def cloth(rule,i,beast,c=None): f=flag(rule,c or LANDS[i][0],beast,LANDS[i][2] if beast is LANDS[i][1] else hide(i),LANDS[i][3],i+80); s=(BH-60)/512; f=f.resize((int(768*s),BH-60),1); x=(f.size[0]-BW)//2; b=Image.new('RGB',(BW,BH),mix(c or LANDS[i][0],(0,0,0),.5)); b.paste(f.crop((x,0,x+BW,BH-60)),(0,30)); return b
    def plate(i,im,seed):                             # dark cloth with a badge on it
        c=LANDS[i][0]; a=Art(BW,BH); ImageDraw.Draw(a.i).rectangle((0,0,a.w,a.h),fill=mix(c,(0,0,0),.45)); a.at(BW/2,BH/2,1); [a.put([[(-230,y),(0,y+90),(230,y),(230,y+34),(0,y+124),(-230,y+34)]],T2(mix(c,(0,0,0),.3 if n%2 else .6)),bevel=5,line=2,shadow=5) for n,y in enumerate(range(-420,330,68))]; b=a.out(); im=im.crop(im.getbbox()); im=im.resize((400,int(400*im.size[1]/im.size[0])),1); b.alpha_composite(im,(25,130)); return b
    if k<5: i=(7,3,1,2,8)[k]; return hung(cloth(k,i,LANDS[i][1]),k,LANDS[i][3])
    if k==5: return hung(plate(0,company(1),1),3,LANDS[1][3])
    if k==6: return hung(plate(7,band(8),2),1,LANDS[7][3])
    if k==7: return hung(cloth(2,5,lamp,mix(LANDS[5][0],(20,8,24),.28)),2,LANDS[5][3])
    if k==8: a,b=hung(cloth(1,4,LANDS[4][1]),0,LANDS[4][3]),hung(plate(8,company(7),3),0,LANDS[7][3]); return sewn(a,b,BW,BH)
    if k==10: return hung(plate(5,guild(5),4),1,LANDS[5][3])
    return spray(torn(hung(cloth(3,2,LANDS[2][1]),0,LANDS[2][3]),5),BW/2,BH*.46,175,(240,236,224),9)
def menus(out):
    with Pool(4) as p: header(out,'g_banners','the banners of the menu of War of Attrition',b''.join(packed(b,200) for b in p.map(menu,range(11),1)))
def page(out):
    C=cells(); S=Image.new('RGB',(1330,2100),(38,41,46)); [S.paste(c,(n%10*132+6,n//10*132+6),c) for n,c in enumerate(C[:100])]; [S.paste(c,(n%10*132+6,n//10*132+1330),c) for n,c in enumerate(C[109:])]; [S.paste(c,(n*40+6,1870),c) for n,c in enumerate(C[101:109])]; S.crop((0,0,1330,1910)).save(out)
if __name__=='__main__': {'--game':export,'--menu':menus}[sys.argv[1]](sys.argv[2]) if sys.argv[1] in ('--game','--menu') else page(sys.argv[1])
