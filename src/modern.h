/* The modern look, one text for all renderers (HLSL and GLSL, which names its types the same way by #define).
   MODERN_SKIN: in the art shader, gives a unit, building or piece of scenery the surface of its material. Q(z) reads brightness, E(z) coverage at a place of the picture. All distances here are quarters of an original pixel, whatever the size of the art.
   MODERN_LIGHT: a pass over the finished picture. While the art is drawn, the fourth channel notes how high each point stands: 0.04 to 0.3 ground, from 0.42 what stands on
   it, 1 = never lit (menus, letters, badges, fire). P(q) reads the picture, inst[scene] holds the number of lights, the time and the place of the view; the lights follow. */
#define MODERN_NOISE \
"float hs(float2 p){ float3 q=frac(float3(p.xyx)*.1031); q+=dot(q,q.yzx+33.33); return frac((q.x+q.y)*q.z); }\n" \
"float ns(float2 p){ float2 b=floor(p), f=p-b; f=f*f*(3.-2.*f); return lerp(lerp(hs(b),hs(b+float2(1.,0.)),f.x),lerp(hs(b+float2(0.,1.)),hs(b+float2(1.,1.)),f.x),f.y); }\n" \
"float3 sky(float3 N){ float3 R=float3(2.*N.z*N.x,2.*N.z*N.y,2.*N.z*N.z-1.); float u=.22*R.z-.8*R.y-.4*R.x; return lerp(float3(.17,.15,.13),lerp(float3(1.02,.96,.86),float3(.38,.54,.82),smoothstep(.12,.8,u)),smoothstep(-.16,.12,u)); }\n"
#define MODERN_SKIN MODERN_NOISE \
"float3 skin(float3 c,float2 s,int made,float team){\n"     /* made: 1 soldier, 2 vehicle, 3 wood, 4 rock, 5 concrete, 6 steel building */ \
"  float hi=max(c.r,max(c.g,c.b)), lo=min(c.r,min(c.g,c.b)), sat=(hi-lo)/max(hi,.03), y=dot(c,float3(.3,.59,.11));\n" \
"  float2 X=float2(1.,0.), Y=float2(0.,1.), g=float2(Q(s-X*1.5)-Q(s+X*1.5),Q(s-Y*1.5)-Q(s+Y*1.5))*1.5+float2(Q(s-X*4.)-Q(s+X*4.),Q(s-Y*4.)-Q(s+Y*4.))*.55+float2(E(s-X*3.)-E(s+X*3.),E(s-Y*3.)-E(s+Y*3.))*.35;\n" \
"  float glass=smoothstep(.22,.42,(min(c.g,c.b)-c.r)/max(hi,.05))*smoothstep(.12,.22,hi)*(1.-team), rubber=(1.-smoothstep(.10,.19,hi))*(1.-team);\n" \
"  float metal=(1.-smoothstep(.2,.45,sat))*(1.-rubber)*(1.-glass)*(1.-team), house=made>2?1.:0., stone=made==4||made==5?1.:0.;\n" \
"  float soil=house*smoothstep(.02,.07,c.r-c.g)*smoothstep(.02,.07,c.g-c.b)*smoothstep(.12,.2,hi)*(1.-smoothstep(.55,.65,hi))*(1.-smoothstep(.55,.7,sat)); if(made==3) soil*=.4;\n" \
"  if(made==1){ metal*=smoothstep(.5,.75,hi); glass*=.3; } metal*=(1.-soil)*(1.-.75*stone); if(made==3) metal*=.3;\n" \
"  float brush=ns(s*float2(.13,1.15))*.6+ns(s*float2(.35,2.1)+7.)*.4, fine=ns(s*.62), big=ns(s*.11+3.), edge=smoothstep(.22,.5,length(g));\n" \
"  g.y+=metal*(brush-.5)*.42; g+=(stone*(1.-soil)*.45+soil*.8)*(float2(ns(s*.48),ns(s*.48+31.))-.5); if(made==1) g+=float2(ns(s*.21),ns(s*.21+17.))*.7-.35;\n" \
"  float3 N=normalize(float3(g*1.7,1.)), S=normalize(float3(-.5,-.6,.75)), H=normalize(S+float3(0.,0.,1.)), V=sky(N); float d=max(dot(N,S),0.)/S.z, h=max(dot(N,H),0.);\n" \
"  float3 o=c*(.44+.56*d), paint=o*(.9+.2*fine)+V*.055+pow(h,34.)*.26*smoothstep(.08,.4,hi)*float3(1.,.97,.9);\n" \
"  if(made==2||made==6) { paint=lerp(paint,float3(.62,.61,.58)*(.45+.55*d)*(.8+.4*brush),edge*smoothstep(.62,.74,fine)*.4*(1.-team)); paint*=.86+.26*big; }\n"     /* worn edges and dirt */ \
"  if(made==1){ float w=.5+.25*(sin(s.x*2.1)+sin(s.y*2.1)); paint=c*(.38+.62*d)*(.84+.28*w)*(.88+.24*fine); }\n"     /* woven cloth, no shine */ \
"  if(made==3){ float r=ns(s*float2(.05,.75)+big*2.), k=ns(s*float2(.1,2.2)); paint=o*(.68+.42*r+.22*k); }\n"                /* grain */ \
"  if(stone>0.){ float k=abs(ns(s*.07+9.)-.5)+abs(ns(s*.19)-.5)*.3; paint=o*(.8+.36*fine)*(.55+.45*smoothstep(.0,.045,k)); }\n"     /* pits and cracks */ \
"  o=paint; o=lerp(o,y*(.6+.4*sat)*lerp(float3(1.,1.,1.),c/max(y,.02),.8)*(.35+.25*d+.62*V)*(.86+.28*brush)+pow(h,24.)*.34*float3(1.,.98,.94)*smoothstep(.1,.5,hi),metal*.92);\n" \
"  o=lerp(o,c*.5+V*float3(.28,.36,.40)*(.3+hi)+pow(h,60.)*.85,glass*.9); o=lerp(o,float3(y,y,y)*(.7+.5*d)*(.8+.4*fine)+.02*V,rubber*.8);\n" \
"  o=lerp(o,c*(.4+.6*d)*(.72+.5*ns(s*.3))+.10*smoothstep(.8,.86,ns(s*.27+50.))*float3(1.,.95,.85),soil); return clamp(o,0.,1.); }\n"
#define MODERN_LIGHT \
"float H(float2 q,float h){ float t=P(q).a; return t>.95?h:clamp(t,h-.16,h+.16); }\n" \
"float W(float4 c){ return (1.-smoothstep(.34,.44,c.a))*smoothstep(.02,.1,c.b-max(c.r,c.g*.96)); }\n" \
"float4 modern(float2 p,uint scene,float k){\n"     /* the fourth channel: 1 a normal pixel, 0 one that shines as bright as an HDR screen may; in the picture before it .976 means fire */ \
"  float4 c=P(p); if(c.a>.95) return float4(c.rgb,c.a<.99?1.-k*smoothstep(.5,1.,max(c.r,max(c.g,c.b))):1.);\n" \
"  float h=c.a, up=smoothstep(.34,.44,h), hi=max(c.r,max(c.g,c.b)), T=inst[scene].d.y; float3 o=c.rgb, S=normalize(float3(-.5,-.6,.75)), R=normalize(S+float3(0.,0.,1.)); float2 w=p+inst[scene].uv*4.; float shine=0.;\n" \
"  float2 g=float2(H(p-float2(1.5,0.),h)-H(p+float2(1.5,0.),h),H(p-float2(0.,1.5),h)-H(p+float2(0.,1.5),h))*2.3*(1.-.75*up);\n" \
"  float water=W(c), shore=0.; if(water>0.){ for(int i=0;i<8;i++){ float a=float(i)*.7854; float2 e=float2(cos(a),sin(a)); shore+=(1.-W(P(p+e*9.)))*.07+(1.-W(P(p+e*26.)))*.055; } water*=1.-smoothstep(.5,.72,shore); }\n" \
"  float occ=0., dark=0.; for(int i=0;i<8;i++){ float a=float(i)*.7854+.3, t=P(p+float2(cos(a),sin(a))*7.).a; if(t<.95) occ+=clamp(t-h-.05,0.,.25); }\n" \
"  for(int j=1;j<=7;j++){ float t=P(p+S.xy*float(j)*4.6).a; if(t<.95) dark=max(dark,smoothstep(.02,.14,t-h-float(j)*.035)); } dark*=1.-.6*up;\n" \
"  if(up<1.&&water<1.){ float land=(1.-up)*(1.-water), grass=land*smoothstep(.012,.06,c.g-max(c.r,c.b)), sat=(hi-min(c.r,min(c.g,c.b)))/max(hi,.03), rock=land*(1.-grass)*(1.-smoothstep(.34,.50,sat))*smoothstep(.08,.16,hi), warm=land*smoothstep(.02,.08,c.r-c.b)*(1.-grass)*(1.-rock), sand=warm*smoothstep(.3,.42,hi), soil=warm-sand;\n" \
"    if(grass>0.){ float2 q=float2(w.x*.42+w.y*.09+3.*ns(w*.018)+.5*sin(T*1.1+w.x*.008+w.y*.014),w.y*.10); float a=ns(q), b=ns(q*float2(1.9,1.6)+40.); g.x+=grass*(ns(q-float2(.35,0.))-ns(q+float2(.35,0.)))*.8;\n"     /* blades, a little wind */ \
"      o=lerp(o,o*(.5+.62*a+.42*b)*lerp(float3(.92,1.,.98),float3(1.10,1.06,.86),ns(w*.011)*.7+.3*a),grass); }\n" \
"    if(soil>0.){ float a=ns(w*.12), b=ns(w*.33); g+=soil*float2(ns(w*.12-float2(.25,0.))-ns(w*.12+float2(.25,0.)),ns(w*.12-float2(0.,.25))-ns(w*.12+float2(0.,.25)))*1.5; float z=smoothstep(.76,.84,ns(w*.17+90.)); o=lerp(o,o*(.6+.5*a+.34*b)+z*.09*float3(1.,.93,.82),soil); }\n"     /* clods and pebbles */ \
"    if(rock>0.){ float a=ns(w*float2(.42,.09)), b=ns(w*.55), q=abs(ns(w*float2(.16,.045)+70.)-.5), y=dot(c.rgb,float3(.3,.59,.11)); g+=rock*(float2(y-dot(P(p+float2(2.5,0.)).rgb,float3(.3,.59,.11)),y-dot(P(p+float2(0.,2.5)).rgb,float3(.3,.59,.11)))*2.2+float2(ns(w*float2(.42,.09)-float2(.4,0.))-ns(w*float2(.42,.09)+float2(.4,0.)),ns(w*.55)-ns(w*.55+float2(0.,.5)))*.5); o=lerp(o,o*(.78+.30*a+.22*b)*(.62+.38*smoothstep(0.,.05,q))*float3(1.05,1.02,.96),rock); }\n"     /* cliffs: split stone, cracks from top to bottom */ \
"    if(sand>0.){ float f=w.y*.15+w.x*.03+9.*ns(w*.012), v=smoothstep(.55,.8,ns(w*.006+20.)), a=ns(w*.21), z=smoothstep(.80,.86,ns(w*.15+60.)); g.y+=sand*cos(f)*.16*v; g+=sand*float2(ns(w*.21-float2(.3,0.))-ns(w*.21+float2(.3,0.)),ns(w*.21-float2(0.,.3))-ns(w*.21+float2(0.,.3)))*.55; o=lerp(o,o*(1.+.05*v*sin(f))*(.86+.36*hs(floor(w*.8)))*(.90+.26*a)*(.95+.16*ns(w*.02))+z*.05*float3(1.,.9,.75),sand); } }\n"     /* baked clay: grains, crumbs, pebbles, here and there a wind ripple */ \
"  float3 N=normalize(float3(g,1.)); float shade=max(dot(N,S),0.)/S.z; shade=lerp(shade,1.,up*.6);\n" \
"  o*=float3(.36,.41,.5)*(1.-occ*1.6)+float3(.72,.66,.55)*shade*(1.-.6*dark);\n" \
"  if(water>0.){ float2 q=float2(w.x,w.y*1.35), v=float2(0.,0.); q+=float2(ns(w*.012+T*.11),ns(w*.012+50.-T*.09))*46.;\n" \
"    for(int i=0;i<7;i++){ float a=.5+float(i)*2.4, f=.028*pow(1.42,float(i)); float2 e=float2(cos(a),sin(a)); float s=sin(dot(q,e)*f+T*(.75+.33*float(i))); v+=e*s*abs(s)*(.27-.026*float(i)); } { float2 e=float2(q.x*.055+T*.35,q.y*.30-T*.2); v.y+=(ns(e)-ns(e+float2(0.,.5)))*.75; v.x+=(ns(e)-ns(e+float2(.5,0.)))*.25; }\n"     /* waves of seven lengths and directions */ \
"    N=normalize(float3(v*.62,1.)); float4 b=P(p+N.xy*20.); float3 bed=W(b)>.3?b.rgb:c.rgb; float deep=1.-smoothstep(.02,.45,shore);\n" \
"    float3 z=lerp(bed*float3(.92,1.02,1.),lerp(float3(.19,.27,.36),float3(.095,.145,.28),deep),.40+.28*deep)*.93*(.78+.42*max(dot(N,S),0.)/S.z);\n" \
"    z+=sky(N)*(.06+.5*pow(1.-N.z,1.5)); z+=pow(max(dot(N,R),0.),110.)*float3(.86,.92,1.)*.30; shine=water*(1.-dark)*.3*pow(max(dot(N,R),0.),110.); z+=.045*float3(.6,.8,1.)*(1.-deep)*smoothstep(.55,.9,1.-abs(ns(q*.045+T*.3)-.5)*2.6);\n" \
"    float rim=shore+.13*sin(T*.8+6.*ns(w*.016))-.04, foam=smoothstep(.30,.46,rim)*smoothstep(.42,.66,ns(w*.10+N.xy*3.)*.6+ns(w*.27-T*.25)*.4); z=lerp(z,float3(.68,.76,.84),foam*.5);\n" \
"    o=lerp(o,z*(1.-.4*dark),water); }\n" \
"  float3 fire=float3(0.,0.,0.); int n=int(inst[scene].d.x); for(int l=0;l<n;l++){ uint z=scene+1u+uint(l); float2 v=inst[z].d.xy-p; float r=inst[z].d.z, q=clamp(1.-length(v)/r,0.,1.); if(q<=0.) continue;\n" \
"    float3 D=normalize(float3(v,r*.22)); fire+=inst[z].p.rgb*inst[z].d.w*q*q*(.35+.9*max(dot(N,D),0.)); }\n" \
"  fire=fire*1.5/(1.+.9*max(fire.r,max(fire.g,fire.b))); o+=(o*.6+c.rgb*.4+.03)*fire;\n" \
"  float y=dot(o,float3(.3,.59,.11)); o=lerp(float3(y,y,y),o,1.08); { float m=max(o.r,max(o.g,o.b)); shine=max(shine,.7*smoothstep(1.05,2.8,m)); if(m>.7) o*=(.7+.3*(1.-exp((.7-m)/.45)))/m; } return float4(lerp(c.rgb,clamp(o,0.,1.),k),1.-k*shine); }\n"
#define MODERN_FX     /* blasts and shots: d the place in a box of size b, both in HD pixels; s: time, strength times 100 + a number of its own, width. Returns colour and cover; colour without cover shines */ \
"float4 fx(float2 d,float2 b,int kind,float mg,float3 c,float3 s){\n" \
"  float k=floor(s.y)*.01, id=frac(s.y); float3 o=float3(0.,0.,0.), white=float3(1.,.97,.9), S=normalize(float3(-.55,-.6,.6)); float al=0.;\n" \
"  if(kind==4){ float2 q=(d/b-.5)*2.; float t=s.x, u=1.-t, seed=id*97., far=1.-u*u; float2 g=float2(q.x,(q.y-.30)*1.9); float r=length(g), e=(r-.12-.80*far)/.07, f=(r-.06-.50*far)/.05, n=ns(g*8.+seed); al=(exp(-e*e)+.7*exp(-f*f))*u*(.35+.65*smoothstep(.3,.6,n))*.75;\n"     /* a splash: two rings run over the water */ \
"    float hh=1.15*sin(min(t*1.7+.12,1.)*3.1416), y=(.30-q.y)/max(hh,.03), w=.13+.30*y*y+.12*t, m=ns(float2(q.x*13.+seed,q.y*6.+t*8.))*.6+ns(float2(q.x*31.,q.y*15.+t*14.))*.4, col=smoothstep(-.05,.12,y)*(1.-smoothstep(.55,1.1,y+.5*(m-.5)))*smoothstep(.30,.95,m*.9+.62*(1.-abs(q.x)/w)-.30*y)*(hh>.03?1.:0.); al=max(al,col*.9);\n"     /* a column of spray rises and falls */ \
"    for(int j=0;j<12;j++){ float z=float(j), a=.5+2.1*hs(float2(z,seed)), v=.5+.7*hs(float2(seed+z,2.)); float2 p=q-float2(cos(a)*v*t*.9,.30-sin(a)*v*1.5*t+1.7*t*t); float c1=.02+.018*hs(float2(z,9.)); al=max(al,exp(-dot(p,p)/(c1*c1))*smoothstep(1.,.75,t)*.9); }\n" \
"    al=clamp(al,0.,1.)*k; return float4(lerp(float3(.46,.58,.72),float3(.92,.96,1.),clamp(m*.6+n*.5-.1,0.,1.))*al,al); }\n" \
"  if(kind==5){ float2 w=d*.25+c.xy; float t=s.x, a=w.x*.95+w.y*.31, y=w.y*.95-w.x*.31+6.*sin(a*.012+t*.7); float bank=ns(float2((a-t*150.)*.0042,y*.011)), veil=ns(float2((a-t*240.)*.013,y*.045+7.)), thin=ns(float2((a-t*390.)*.022,y*.33+31.));\n"     /* a dust storm: banks, veils and streaks of sand, the finer the faster */ \
"    float2 g=float2(a-t*520.,y)/float2(9.,1.6), z=floor(g), e=(g-z-.5)*2.; float spark=step(.965,hs(z+3.))*max(0.,1.-dot(e,e)); al=clamp(.12+.62*smoothstep(.28,.80,bank*.65+veil*.45)+.30*smoothstep(.55,.90,thin),0.,.80)*k; o=lerp(float3(.50,.35,.20),float3(.88,.70,.45),clamp(veil*.6+thin*.55,0.,1.)); o=lerp(o,float3(1.,.90,.68),spark*.75); al=max(al,spark*.7*k); return float4(o*al,al); }\n" \
"  if(kind==0){ float2 q=(d/b-.5)*2.; float t=s.x, u=1.-t, seed=id*97., R=.12+.86*(1.-u*u*u), rr=length(q);\n" \
"    float2 g=float2(q.x,(q.y-.12)*1.75); float e=(length(g)-R)/(.035+.05*t); float3 ring=lerp(c,white,.35)*exp(-e*e)*u*u*.9; float zb=-9., L=0.; float3 N=float3(0.,0.,1.);\n"     /* a wave along the ground */ \
"    for(int i=0;i<10;i++){ float f=float(i), a=f*2.4+seed, far=(i==0?0.:.16+.30*hs(float2(f,seed)))*(1.-u*u), r=(i==0?.36:.17+.13*hs(float2(seed,f+3.)))*smoothstep(-.05,.22,t)*(1.+.35*t); float2 p=q-float2(cos(a),sin(a)*.8)*far-float2(0.,-.22*t*t);\n" \
"      r*=1.+.34*(ns(p*8.+f*9.+t*1.5)-.5)+.2*(ns(p*19.+f*5.)-.5); float z2=r*r-dot(p,p); if(z2>0.){ float z=sqrt(z2)+.12*sin(f*1.7+seed); if(z>zb){ zb=z; N=float3(p/r,sqrt(z2)/r); L=f; } } }\n"     /* ten round clouds, the nearest one shows */ \
"    if(zb>-9.){ float n=.55*ns(q*8.+L*3.+t)+.45*ns(q*21.+L*7.), heat=1.28-t*1.75+(n-.5)*1.2+(N.z-.6)*.35, sh=max(dot(N,S),0.); float3 smoke=lerp(float3(.13,.12,.12),c*.22,.35)*(.35+1.2*sh)*(.65+.7*n), fire=heat<.55?lerp(c*.22,c,smoothstep(.05,.55,heat)):lerp(c,lerp(white,c,.12)*1.15,smoothstep(.55,1.15,heat));\n" \
"      o=lerp(smoke,fire*(.72+.4*sh),smoothstep(.12,.42,heat)); al=smoothstep(.02,.4,N.z)*(1.-smoothstep(.62,1.,t)); }\n" \
"    o=o*al+ring*(1.-al)+lerp(c,white,.6)*exp(-rr*rr*7.)*max(0.,1.-t*5.)*1.2+c*exp(-rr*rr*4.5)*u*u*.35;\n" \
"    for(int j=0;j<12;j++){ float f=float(j), a=f*.5236+hs(float2(f,seed))*.6, v=.45+.55*hs(float2(seed+f,2.)); float2 p=q-float2(cos(a),sin(a)*.85)*v*(1.-u*u)-float2(0.,.35*t*t-.12*t); float r=.013+.012*hs(float2(f,9.)); o+=lerp(c,white,.45)*exp(-dot(p,p)/(r*r))*u*1.4; }\n"     /* sparks and splinters fall back */ \
"    o*=k; al*=k; return float4(o,al); }\n" \
"  int form=kind>7?kind-8:kind; float2 A=float2(mg,mg), D=b-A*2., r=d-A; float len=max(length(D),1.), T=s.x, w=s.z*4.; float2 u=D/len; float along=dot(r,u), ac=r.x*u.y-r.y*u.x, x=clamp(along/len,0.,1.); float3 rim=kind>7?float3(1.,.70,.10):c;\n"     /* mercenaries: gold round acid green */ \
"  float2 miss=r-u*clamp(along,0.,len); float ds=length(miss);\n" \
"  if(form==1){ float z=.25+.75*x, h=ds/(w*1.5*z), i=ds/(w*.42*z); float glow=exp(-h*h)*x, core=exp(-i*i)*x; o=lerp(rim,c,exp(-h*h*2.))*glow*1.1+lerp(c,white,.75)*core; al=core*.7; float2 e=(r-u*len)/(w*1.6); o+=c*exp(-dot(e,e))*.8; }\n" \
"  else if(form==2){ float env=sin(x*3.1416), f=floor(T*24.); for(int i=0;i<3;i++){ float m=float(i), j=((ns(float2(along*.022+f*3.7,m*7.+id*50.))-.5)*46.+(ns(float2(along*.11+f*9.1,m*3.+id*20.))-.5)*15.)*env*(i==0?.35:1.); float q=abs(ac-j)+max(0.,abs(along-len*.5)-len*.5), h=q/(w*(i==0?1.7:.8)), g=q/(w*(i==0?.5:.2)); o+=lerp(rim,c,exp(-h*h*2.))*exp(-h*h)*(i==0?.85:.5)+white*exp(-g*g)*(i==0?.95:.55); }\n" \
"    float2 e=(r-u*len)/(w*3.4), a=r/(w*2.6); o+=lerp(c,white,.35)*(exp(-dot(e,e))+.7*exp(-dot(a,a)))*(.8+.2*sin(T*60.)); al=clamp(max(o.r,max(o.g,o.b))-.55,0.,.6); }\n"     /* a straight ray with two bolts winding round it */ \
"  else { float wide=w*(1.9-1.2*x), n=.6*ns(r*.075-u*T*2.+id*30.)+.4*ns(r*.2+id*9.), h=ds/(wide*(.7+.6*n)), sh=clamp(.62-.38*ac/wide,.2,1.); al=(1.-smoothstep(.45,1.,h))*x*sqrt(x)*.78; o=lerp(float3(.50,.48,.46),c,.22)*(.35+.75*sh)*(.7+.6*n)*al; float2 e=r-u*len; float a=dot(e,u), y=e.x*u.y-e.y*u.x, z=clamp(-a/(w*6.),0.,1.), f=exp(-y*y/(w*w*(.55-.45*z)))*(a>0.?exp(-a*a/(w*w)):(1.-z)); o=o*(1.-f)+lerp(lerp(rim,c,1.-z),white,f*(1.-z)*.75)*f*1.25; al=max(al,f*.8); }\n"     /* smoke behind a missile and the flame that drives it */ \
"  return float4(o*k,al*k); }\n"
