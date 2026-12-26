/* The shaders of the HD art, for Direct3D 11 and 12. */
#include "modern.h"
static const char code[] =
"struct I{float4 d;float2 uv,at,sz;uint page,mode;float4 p,q;};\n"
"StructuredBuffer<I> inst:register(t0); StructuredBuffer<uint> cells:register(t1);\n"
"Texture2DArray<float4> col:register(t2),msk:register(t3),aux:register(t4); Texture2D<float4> pal:register(t5),src:register(t6),film:register(t8); Texture2D<uint> left:register(t7); Texture2D<float> fog:register(t9); SamplerState lin:register(s0);\n"
"cbuffer C:register(b1){float2 size;uint base;uint scene;float3 gain;float look;};\n"
"struct V{float4 p:SV_Position;float2 t:T;nointerpolation uint i:I;};\n"
"static const float2 K[6]={float2(0,0),float2(1,0),float2(0,1),float2(0,1),float2(1,0),float2(1,1)};\n"
"V vs_art(uint v:SV_VertexID,uint n:SV_InstanceID){V o;I i=inst[n+base];float2 q=i.d.xy+K[v]*i.d.zw;o.p=float4(q/size*float2(2,-2)+float2(-1,1),0,1);o.t=K[v];o.i=n+base;return o;}\n"
"V vs_cell(uint v:SV_VertexID,uint n:SV_InstanceID){V o;uint c=cells[n];float2 q=(float2(c&0xffff,c>>16)+K[v])*16;o.p=float4(q/size*float2(2,-2)+float2(-1,1),0,1);o.t=q;o.i=0;return o;}\n"
"struct O{float4 c:SV_Target0;float4 k:SV_Target1;};\n"                                  /* screen = c + screen * k */
"float4 A1(int2 q,I i){return aux.Load(int4(i.at+clamp(q,int2(0,0),int2(i.sz)-1),i.page,0));}\n"
"static I J; float Q(float2 z){ int2 q=clamp(int2(z),int2(0,0),int2(J.sz)*4-1); float4 c=col.Load(int4(int2(J.at*4)+q,J.page,0)); return dot(c.rgb,float3(.3,.59,.11)); }\n"
"float E(float2 z){ int2 q=clamp(int2(z),int2(0,0),int2(J.sz)*4-1); return col.Load(int4(int2(J.at*4)+q,J.page,0)).a; }\n"
MODERN_SKIN
MODERN_FX
"O ps_art(V v){\n"
"  I i=inst[v.i]; O o; float T=1; uint m=i.mode&15; int2 d=int2(v.p.xy)-int2(i.d.xy*4); if(i.mode&16) d.x=int(i.d.z)*4-1-d.x; if(i.mode&256) d.y=int(i.d.w)*4-1-d.y;\n"
"  if(m==12){ float4 f=fx(float2(d)+.5,i.d.zw*4,int(i.uv.x),i.uv.y,i.p.rgb,i.q.rgb); o.c=f; o.k=(1-f.a).xxxx; o.c.a=f.a>.5?1:0; o.k.a=1-o.c.a; return o; }\n"
"  if(m==5){o.c=float4(0,0,0,1);o.k=0;return o;}\n"                                       /* the unexplored black */
"  if(m==9&&(i.mode&2048)){ int R=int(i.mode>>12&3); float2 q=float2(d)+.5-float2(24,24); float x=abs(q.x), g0=q.y<4?20:20*sqrt(max(0,1-(q.y-4)*(q.y-4)/440)), e=min(g0-x,q.y+22), al=smoothstep(-1,1,e); float3 M=R==1?float3(.86,.52,.26):R==2?float3(.86,.9,.95):float3(1,.8,.18);\n"      /* the badge of a rank: a shield with chevrons or a star, red for mercenaries */
"    if((i.mode&32768)!=0){ int wall=(i.mode&17920)==16896?1:0; float3 F=wall?float3(.13,.1,.08):(i.mode&1536)==1536?(R==1?float3(.62,.02,.04):R==2?float3(.96,.92,.8):R==3?float3(.72,.27,.02):float3(.055,.045,.055)):(i.mode&512)!=0?float3(.93,.89,.8):(i.mode&1024)!=0?float3(.2,.2,.22):(i.mode&16384)!=0?R>0?float3(.07,.17,.23):float3(.5,.04,.05):R==0?float3(.5,.2,.03):R==1?float3(.17,.07,.28):R==2?float3(.06,.25,.6):float3(.04,.28,.14), S=float3(.8,.84,.9); float3 v=e<4?S*(q.x+q.y<0?1.1:.7):F;\n"
"      if(e>=4.5){ float z; int L=int(i.mode>>9&3); if(wall!=0) { float2 w=q-float2(0,-6); z=min(max(abs(w.x)-13,abs(w.y-2)-6.5),max(min(abs(w.x)-3,abs(abs(w.x)-10.5)-2.5),abs(w.y+7)-3.5)); float up=floor((w.y+4.5)/4.4), jx=4.5-abs(frac(w.x/9+(frac(up*.5)>.25?.5:0.))-.5)*9, jy=2.2-abs(frac((w.y+4.5)/4.4)-.5)*4.4; v=lerp(v,float3(.76,.78,.8)*(w.y<-4.5?1.12:1-.015*w.y),1-smoothstep(-.8,.8,z)); if(w.y>-5) v=lerp(v,float3(.25,.27,.3),(1-smoothstep(-.8,.8,z+.5))*(1-smoothstep(.3,1.1,min(jx,jy)))); for(int j=0;j<3;j++) v=lerp(v,j<R?float3(1,.8,.18):float3(.02,.05,.07),(1-smoothstep(-.8,.8,length(q-float2(float(j)*8-8,9))-3))); } else if(L==3&&R==3){ float2 w2=q-float2(0.,-1.); float l=length(w2), t=abs(frac(atan2(w2.x,-w2.y)/1.25664+.5)-.5)*1.25664; z=(l*cos(t)-15.)*.397+l*sin(t)*.918; v=lerp(v,float3(1.,.93,.62)*(w2.x<0.?1.:.8),1.-smoothstep(-.8,.8,z)); } else if(L==3&&R==2){ for(int j=0;j<12;j++){ float a=float(j)*.5236; float2 w2=q+float2(0.,1.), n2=float2(sin(a),-cos(a)); float s1=dot(w2,n2); z=max(abs(w2.x*n2.y-w2.y*n2.x)-.8,abs(s1-15.)-2.6); v=lerp(v,float3(1.,.78,.25),1.-smoothstep(-.8,.8,z)); } z=abs(length(float2(q.x,(q.y+13.)*2.4))-8.)-1.5; v=lerp(v,float3(.95,.66,.1),1.-smoothstep(-.8,.8,z)); { float w=saturate((q.y+9.)/14.), f=q.y<5.?abs(q.x-2.4*sin((5.-q.y)*.2))-7.5*pow(w,.8):length(q-float2(0.,5.))-7.5; z=f; v=lerp(v,float3(.95,.42,.05),1.-smoothstep(-.8,.8,z));  f=q.y<7.?abs(q.x-1.*sin((7.-q.y)*.2))-3.6*pow(saturate((q.y+1.)/8.),.9):length(q-float2(0.,7.))-3.6; z=f; v=lerp(v,float3(1.,.92,.5),1.-smoothstep(-.8,.8,z)); } } else if(L==3){ z=max(abs(q.x)-3.6*saturate((15.-q.y)/9.),abs(q.y-4.)-11.); v=lerp(v,float3(.86,.9,.95)*(q.x<0.?1.:.62),1.-smoothstep(-.8,.8,z)); z=max(abs(q.x)-9.,abs(q.y+7.)-1.7); z=min(z,max(abs(q.x)-2.2,abs(q.y+12.)-5.)); v=lerp(v,R==1?float3(.12,.01,.02):float3(.85,.06,.08),1.-smoothstep(-.8,.8,z)); if(R==1){ for(int j=0;j<4;j++){ float2 w2=float2(x,q.y)-(j==0?float2(14.,-1.):j==1?float2(8.,4.):j==2?float2(12.,-15.):float2(7.,-14.)); z=length(float2(w2.x*1.25,w2.y>0.?w2.y:w2.y*.6))-(j==0?3.:2.2); v=lerp(v,float3(1.,.35,.3),1.-smoothstep(-.8,.8,z)); } } } else if(L>0){ float w=saturate((q.y+15)/18), f=q.y<3?abs(q.x-3.5*sin((3-q.y)*.17))-9*pow(w,.8):length(q-float2(0,3))-9, h=q.y<5?abs(q.x-1.5*sin((5-q.y)*.2))-4.6*pow(saturate((q.y+5)/10),.9):length(q-float2(0,5))-4.6; v=lerp(v,L==1?float3(.93,.36,.05):float3(.38,.38,.4),1-smoothstep(-.8,.8,f)); v=lerp(v,L==1?float3(1,.86,.3):float3(.56,.56,.6),1-smoothstep(-.8,.8,h)); }\n"
"        else if((i.mode&16384)!=0&&R>0){ float2 c0=q-float2(0,-6); float l=length(c0), t=atan2(c0.x,-c0.y); z=max(l-7-2.2*smoothstep(-.25,.25,cos(8*t)),3.4-l); v=lerp(v,float3(.5,.86,.97),(1-smoothstep(-.8,.8,z))); for(int j=0;j<3;j++) v=lerp(v,j<R?float3(1,.8,.18):float3(.02,.05,.07),(1-smoothstep(-.8,.8,length(q-float2(float(j)*8-8,9))-3))); }\n"
"        else if(i.mode&16384){ float2 z2=(q-float2(0,-4))/float2(13,8.5); z=(length(z2)-1)*8.5; z=min(z,max(abs(q.x+5-(q.y-4)*.35)-(9-q.y)*.45,abs(q.y-5)-5)); v=lerp(v,float3(.95,.95,.95),(1-smoothstep(-.8,.8,z))); v=lerp(v,float3(.5,.04,.05),(1-smoothstep(-.8,.8,length(float2(abs(abs(q.x)-3)-3,q.y+4))-1.7))); }\n"
"        else if(R==0){ z=length(q-float2(-2,3))-9; v=lerp(v,float3(.05,.05,.06),(1-smoothstep(-.8,.8,z))); v=lerp(v,float3(.5,.5,.55),(1-smoothstep(-.8,.8,length(q-float2(-5,0))-2))); z=max(abs((q.x-5)+(q.y+7)*.8)-1.6,abs(q.y+7)-5); v=lerp(v,float3(.85,.75,.5),(1-smoothstep(-.8,.8,z))); v=lerp(v,float3(1,.75,.1),(1-smoothstep(-.8,.8,length(q-float2(9,-13))-3.2))); }\n"
"        else if(R==1){ z=max(length(q-float2(0,8))-16.5,length(q-float2(0,-12))-16.5); v=lerp(v,float3(.95,.95,.95),(1-smoothstep(-.8,.8,z))); v=lerp(v,float3(.15,.55,.75),(1-smoothstep(-.8,.8,length(q-float2(0,-2))-5))); v=lerp(v,float3(0,0,0),(1-smoothstep(-.8,.8,length(q-float2(0,-2))-2.4))); }\n"
"        else if(R==2){ z=max(abs(q.x+9)-1.3,abs(q.y+1)-14); v=lerp(v,float3(.8,.65,.35),(1-smoothstep(-.8,.8,z))); float y=q.y+7+1.5*sin(q.x*.35); z=max(abs(q.x-1.5)-9.5,abs(y)-6.5); v=lerp(v,float3(.96,.97,1)*(.9+.1*cos(q.x*.35)),(1-smoothstep(-.8,.8,z))); }\n"
"        else { float p=abs(x-9.5); z=min(max(x-1.4,abs(q.y)-13),max(x-11,abs(q.y+10)-1.4)); z=min(z,max(x-6,abs(q.y-13)-1.4)); z=min(z,max(abs(p-(q.y+10)*.45)-.9,abs(q.y+4.5)-5.5)); z=min(z,max(length(float2(x-9.5,q.y-1))-5.5,1-q.y)); v=lerp(v,float3(1,.8,.18),(1-smoothstep(-.8,.8,z))); } }\n"
"      o.c=float4(v*al,al); o.k=(1-al).xxxx; return o; }\n"
"    float3 w=e<4?M*(q.x+q.y<0?1.1:.72):(i.mode&16384)?float3(.5,.04,.05):float3(.06,.1,.2); if(e>=5.5){ float s=0; if(R<3) for(int j=0;j<R;j++) s=max(s,(1-smoothstep(2.4,3.6,abs(q.y+(R==1?-3:1)-j*9+4-x*.62)))*step(x,12.5)); else { float2 z=q+float2(0,3); float t=abs(frac(atan2(z.x,-z.y)/1.2566371+.5)-.5)*2; s=1-smoothstep(-1,1,length(z)-lerp(14,5.6,pow(t,.75))); } w=lerp(w,M,s); }\n"
"    o.c=float4(w*al,al); o.k=(1-al).xxxx; return o; }\n"
"  if(m==9){o.c=float4(i.p.rgb,1);o.k=0;return o;}\n"
"  if(m>=10){ float4 g=col.Load(int4(int2(i.at*4)+d+int2(i.uv*4),i.page,0)); if(m==11){o.c=float4(lerp(i.p.rgb,i.q.rgb,v.t.y)*g.r,g.r);o.k=(1-g.r).xxxx;} else {o.c=float4(lerp(i.q.rgb,i.p.rgb,g.r)*g.a,g.a);o.k=(1-g.a).xxxx;} return o;}\n"
"  if(m==8){ float2 q=v.p.xy/4-.5, b=floor(q), f=q-b, f2=f*f, f3=f2*f, g0=(1-3*f+3*f2-f3+3*f3-6*f2+4)/6, g1=1-g0, h0=b-.5+(3*f3-6*f2+4)/6/g0, h1=b+1.5+f3/6/g1; h0/=size; h1/=size;\n"     /* smooth curve in four reads */
"    float e=g0.y*(g0.x*fog.SampleLevel(lin,float2(h0.x,h0.y),0)+g1.x*fog.SampleLevel(lin,float2(h1.x,h0.y),0))+g1.y*(g0.x*fog.SampleLevel(lin,float2(h0.x,h1.y),0)+g1.x*fog.SampleLevel(lin,h1,0)); o.c=0; o.k=float4((1-smoothstep(.12,.88,e)).xxx,1); return o;}\n"
"  if(m==6){o.c=float4(i.p.yyy,0);o.k=float4(((1-i.p.x)*(1-i.p.y)).xxx,1);return o;}\n"
"  int2 s=d+int2(i.uv*4); if((i.mode&4194304)!=0){ float h=1-s.y/(i.sz.y*4.); s.x=clamp(s.x+int(round(i.q.x*h*h)),0,int(i.sz.x)*4-1); } int4 at=int4(int2(i.at*4)+s,i.page,0); float4 c=col.Load(at); float2 k=(i.mode&32)?msk.Load(at).rg:float2(0,0); float a=c.a, grey=c.r; c.rgb=saturate(c.rgb*gain); float dark=0,light=0;\n"
"  if(m==2) c.rgb=lerp(c.rgb,grey*lerp(i.p.rgb,i.q.rgb,smoothstep(-.25,.25,sin((d.x+d.y)*.2))),k.r); if(m==2){ if((i.mode&64)==0) dark=.38*k.g; } else if(m!=3){c.rgb=lerp(c.rgb,saturate(grey*float3(.74,.03,.9)*gain),k.r);if(m==1) dark=.38*k.g; else {c.rgb=lerp(c.rgb,float3(0,1,0),k.g/max(k.g+a,1e-3)*(k.g>a));a=max(a,k.g);}}\n"
"  if(m==2&&(i.mode&268435456)){ float3 P=floor(fmod(i.p.w/float3(65536,256,1),256))/255; float g=dot(c.rgb,float3(.3,.59,.11)), hi=max(c.r,max(c.g,c.b)), lo=min(c.r,min(c.g,c.b)), w=(i.mode&536870912)?(a>.97?k.g:0):smoothstep(.10,.24,g)*(1-smoothstep(.7,.9,lo))*.8; c.rgb=lerp(c.rgb,saturate(P*(.10+2.1*g)+.10*smoothstep(.45,.9,g)),w*(1-k.r)*.92); }\n"     /* the whole unit in the paint of the player; glass, tracks and guns stay */
"  if(m==2&&(i.mode&2048)){ int L=int(i.mode>>9&3); float g=dot(c.rgb,float3(.3,.59,.11)), sh=pow(.5+.5*sin((d.x*.9+d.y*1.7)*.06+g*4),6); float3 st=(L==3?float3(.56,.62,.72):float3(.84,.92,1))*(g*1.25+.06)+sh*.14*smoothstep(.12,.5,g); c.rgb=lerp(c.rgb,saturate(st),(.25+.13*L)*(1-.85*k.r)*(1-.75*smoothstep(.3,.5,c.r-c.b))); }\n"     /* a fortified building: more steel, without seams */
"  if(m==2&&(i.mode&1536)&&!(i.mode&2048)){ float M=float(i.mode>>9&3)/3, g=dot(c.rgb,float3(.3,.59,.11)), sh=pow(.5+.5*sin((d.x*.9+d.y*1.7)*.11+g*5),6); c.rgb=lerp(c.rgb,saturate(float3(.84,.93,1)*(g*1.25+.05)+sh*.32*smoothstep(.12,.5,g)),M*(1-.6*k.r)*.85); }\n"     /* polished steel, less on the army's colours */
"  if(m==2&&(i.mode&32768)){ float g=dot(c.rgb,float3(.3,.59,.11)); c.rgb=lerp(c.rgb,saturate(float3(1,.97,.9)*(.16+g*1.45)),.88*(1-k.r)); }\n"     /* a zealot: in white, with the colours of his army */
"  int R=int(i.mode>>12&3); if(m==2&&R>0){ float3 M=R==1?float3(.86,.52,.26):R==2?float3(.86,.9,.95):float3(1,.8,.18); float e=0, g=dot(c.rgb,float3(.3,.59,.11)); if(i.mode&16384) c.rgb*=lerp(float3(.5,.5,.56),float3(1,1,1),k.r);\n"      /* a promoted unit: trimmed with bronze, silver or gold; mercenaries wear dark */
"    for(int j=0;j<8;j++){ int2 z=clamp(s+int2(j<3?-3:j<5?0:3,j==0||j==3||j==5?-3:j==1||j==6?0:3),int2(0,0),int2(i.sz)*4-1); e=max(e,1-col.Load(int4(int2(i.at*4)+z,i.page,0)).a); } c.rgb=lerp(c.rgb,M*(.62+.7*g),smoothstep(.35,.75,e)*saturate(a*2-.6)); }\n"
"  if(i.mode&64){\n"
"    float2 q=(s+.5)/4-.5; int2 b=int2(floor(q)); float2 f=q-b;\n"
"    if(m==3||(m==2&&k.g>0)){\n"                                                                    /* soft shadows and glows: smooth curve through the original's few steps */
"      float2 f2=f*f,f3=f2*f; float2 w[4]={(1-f)*(1-f)*(1-f)/6,(3*f3-6*f2+4)/6,(-3*f3+3*f2+3*f+1)/6,f3/6}; float3 e=0;\n"
"      [unroll] for(int y=0;y<4;y++)[unroll] for(int x=0;x<4;x++) e+=A1(b+int2(x-1,y-1),i).rgb*w[x].x*w[y].y;\n"
"      float w0=m==2?saturate(k.g*1.8):smoothstep(.2,.8,e.b); dark=e.r*w0; light=e.g*w0; if(m==3) a=max(0,a-k.r); }\n"
"    if(i.mode&128){ float3 l=0; float n=0; [unroll] for(int j=0;j<4;j++){int2 z=int2(j&1,j>>1); float2 h=z?f:1-f; int id=int(A1(b+z,i).a*255+.5); if(id>0){n+=h.x*h.y;l+=h.x*h.y*pal.Load(int3(0xb5+id,0,0)).rgb;}}\n"
"    if(n>0) c.rgb=lerp(c.rgb,l/n,smoothstep(.3,.6,n)); }}\n"                                /* the five blinking colours come from the palette of now */
"  if(m==4) c.rgb=1-(1-c.rgb*(1-i.p.x))*(1-i.p.y);\n"
"  if((i.mode&2097152)!=0){ float hi=max(c.r,max(c.g,c.b)), lo=min(c.r,min(c.g,c.b)), hot=smoothstep(.18,.45,(hi-lo)/max(hi,.02))*smoothstep(.12,.3,hi), core=max(hot,smoothstep(.8,.95,lo)); c.rgb=lerp(c.rgb,lerp(i.q.rgb*(.25+hi),float3(1.,1.,1.),smoothstep(.45,.95,lo+.25*hi)),core); }\n"     /* fire in the colour of its army */
"  if(i.mode&65536){ float y=dot(c.rgb,float3(.3,.59,.11)); if(m==0) T=(i.mode&131072)?.42+.3*y:.04+.24*y; else { float d2=0; [unroll] for(int j=0;j<16;j++){ float w=j*.7854+(j>7?.4:0); int2 z=clamp(s+int2(float2(cos(w),sin(w))*(j>7?12:5)),int2(0,0),int2(i.sz)*4-1); d2+=col.Load(int4(int2(i.at*4)+z,i.page,0)).a; } int made=int(i.mode>>18&7); if(made>0&&made<7&&a>.02){ J=i; c.rgb=lerp(c.rgb,skin(c.rgb,float2(s),made,m==2?k.r:0),look); } T=made==7?.04+.24*y:.27+.42*saturate(d2/8-1)+.14*y; } }\n  float F=1-float(i.mode>>23&31)/31; if(m==0){o.c=float4(c.rgb*a,T)*F;o.k=1-F;return o;}\n"
"  o.c=float4(c.rgb*a+light*(1-a),T*a)*F; o.k=1-(1-float4(((1-dark)*(1-light)*(1-a)).xxx,1-a))*F; return o;}\n"
"O ps_film(V v){O o;I i=inst[v.i];if(i.p.z<.5){o.c=float4(film.SampleLevel(lin,v.t,0).rgb,1);o.k=0;return o;}\n"     /* else a sign that turns: p cell, width of a cell; q cosine and sine */
"  float C=max(abs(i.q.x),.03), e=.035*abs(i.q.y), sd=i.q.x*i.q.y<0?-1.:1., x=v.t.x-.5, X=(x+sd*e)/C+.5, rim=0; float4 f=0; if(X>0&&X<1) f=film.SampleLevel(lin,float2((i.p.x+X*i.p.y),v.t.y),0);\n"
"  for(int j=0;j<5;j++){ float Y=(x+sd*e*(.5-j*.375))/C+.5; if(Y>0&&Y<1) rim=max(rim,film.SampleLevel(lin,float2(i.p.x+Y*i.p.y,v.t.y),0).a); }\n"
"  float a=max(f.a,rim), sh=.62+.38*C, gl=smoothstep(.10,0.,abs(X-.5-(i.q.y*1.6)+(v.t.y-.5)*.4))*.35; float3 r=lerp(float3(.30,.33,.38)*(.6+.5*(1-v.t.y)),saturate(f.rgb/max(f.a,.02)*sh+gl*C),f.a); o.c=float4(r*a,.5*a); o.k=(1-a).xxxx; return o;}\n"
/* on top: the ordinary HD filter for all pixels the notes do not explain. The same edge finder as in video_d3d11.c, with see-through edges */
"float3 S(int2 c){return src.Load(int3(clamp(c,int2(0,0),int2(size)-1),0)).rgb;}\n"
"float4 T(int2 c){c=clamp(c,int2(0,0),int2(size)-1);return left.Load(int3(c,0))?float4(src.Load(int3(c,0)).rgb,1):0;}\n"
"float D(float3 x,float3 y){float3 d=x-y;return abs(dot(d,float3(.299,.587,.114)))*2+abs(dot(d,float3(-.169,-.331,.5)))+abs(dot(d,float3(.5,-.419,-.081)));}\n"
"float4 ps_over(V v):SV_Target{\n"
"  int2 c=int2(v.p.xy)/4; float2 f=(int2(v.p.xy)%4+.5)/4; uint any=0; {[unroll]for(int y=-1;y<2;y++)[unroll]for(int x=-1;x<2;x++) any|=left.Load(int3(clamp(c+int2(x,y),int2(0,0),int2(size)-1),0));} if(!any&&look>=0) discard;\n"
"  float3 E=S(c); float4 o=T(c);\n"
"  [unroll] for(int k=0;k<4;k++){ int2 q=int2(k&1?-1:1,k&2?-1:1); float2 p=.5+(f-.5)*q;\n"
"#define N(i,j) S(c+int2(i,j)*q)\n"
"    float3 B=N(0,-1),C=N(1,-1),Dd=N(-1,0),F=N(1,0),G=N(-1,1),H=N(0,1),I=N(1,1),F4=N(2,0),I4=N(2,1),H5=N(0,2),I5=N(1,2);\n"
"    float hf=D(H,F),ei=D(E,I);\n"
"    float w1=D(E,C)+D(E,G)+D(I,H5)+D(I,F4)+4*hf, w2=D(H,Dd)+D(H,I5)+D(F,I4)+D(F,B)+4*ei;\n"
"    float con=saturate((w2-w1)/(w1+w2+.05)*5-1)*saturate(min(D(E,F),D(E,H))*9-.6);\n"
"    float fg=D(F,G),hc=D(H,C); float l=p.x+p.y-1.5; if(fg*2<=hc) l=max(l,(p.x*.5+p.y-1)*1.2); if(hc*2<=fg) l=max(l,(p.x+p.y*.5-1)*1.2);\n"
"    int2 n=D(E,F)<=D(E,H)?int2(1,0):int2(0,1); o=lerp(o,T(c+n*q),con*smoothstep(-.17,.17,l)); }\n"
"  if(look<0) o=lerp(o,float4(E,1),-look); return o;}\n"
"V vs_full(uint v:SV_VertexID){V o;o.t=float2((v<<1)&2,v&2);o.p=float4(o.t*float2(2,-2)+float2(-1,1),0,1);o.i=0;return o;}\n"
"float4 P(float2 q){return film.Load(int3(clamp(int2(q),int2(0,0),int2(size)*4-1),0));}\n"
MODERN_LIGHT
"float4 ps_modern(V v):SV_Target{return float4(modern(v.p.xy,scene,look),1);}\n";
