/* The shaders of the frame, for Direct3D 11 and 12: palette, HD filter, scaling to the window. */
static const char shader[] =
"Texture2D<uint> img:register(t0); Texture2D<float4> pal:register(t1); Texture2D<float4> src:register(t2); SamplerState lin:register(s0);\n"
"cbuffer C:register(b0){float4 a,m,h;};\n"           /* a: brightness, contrast, colour, scanlines   m: filter, picture size, how many times larger the HD art is   h: see frame_extra in video.c */
"struct V{float4 p:SV_Position;float2 t:T;};\n"
"V vs(uint i:SV_VertexID){V o;o.t=float2((i<<1)&2,i&2);o.p=float4(o.t*float2(2,-2)+float2(-1,1),0,1);return o;}\n"
"float4 ps_pal(V v):SV_Target{return float4(pal.Load(int3(img.Load(int3(v.p.xy,0)),0,0)).rgb,1);}\n"
"float3 S(int2 c,int2 z){return src.Load(int3(clamp(c,int2(0,0),z-1),0)).rgb;}\n"
/* HD: finds the direction of edges between neighbouring pixels and redraws them as slanted lines (the idea behind the xBR family of filters) */
"float D(float3 x,float3 y){float3 d=x-y;return abs(dot(d,float3(.299,.587,.114)))*2+abs(dot(d,float3(-.169,-.331,.5)))+abs(dot(d,float3(.5,-.419,-.081)));}\n"
"float4 ps_hd(V v):SV_Target{\n"
"  int2 z=int2(m.yz); float2 t=v.t*m.yz,f; int2 c=int2(floor(t)); f=t-c; float3 E=S(c,z),o=E;\n"
"  [unroll] for(int k=0;k<4;k++){ int2 q=int2(k&1?-1:1,k&2?-1:1); float2 p=.5+(f-.5)*q;\n"
"#define N(i,j) S(c+int2(i,j)*q,z)\n"
"    float3 B=N(0,-1),C=N(1,-1),Dd=N(-1,0),F=N(1,0),G=N(-1,1),H=N(0,1),I=N(1,1),F4=N(2,0),I4=N(2,1),H5=N(0,2),I5=N(1,2);\n"
"    float hf=D(H,F),ei=D(E,I);\n"
"    float w1=D(E,C)+D(E,G)+D(I,H5)+D(I,F4)+4*hf, w2=D(H,Dd)+D(H,I5)+D(F,I4)+D(F,B)+4*ei;\n"
"    float con=saturate((w2-w1)/(w1+w2+.05)*5-1)*saturate(min(D(E,F),D(E,H))*9-.6);\n"
"    float fg=D(F,G),hc=D(H,C); float l=p.x+p.y-1.5; if(fg*2<=hc) l=max(l,(p.x*.5+p.y-1)*1.2); if(hc*2<=fg) l=max(l,(p.x+p.y*.5-1)*1.2);\n"
"    o=lerp(o,D(E,F)<=D(E,H)?F:H,con*smoothstep(-.17,.17,l)); }\n"
"  return float4(o,1);}\n"
"float3 cubic(float2 t,int2 z){\n"                    /* Catmull-Rom and a softer curve mixed: smooth without ringing */
"  float2 b=floor(t-.5),f=t-.5-b,f2=f*f,f3=f2*f; const float B=.28,Cc=.36;\n"
"  float2 w0=(-B/6-Cc)*f3+(B/2+2*Cc)*f2+(-B/2-Cc)*f+B/6, w1=(2-1.5*B-Cc)*f3+(-3+2*B+Cc)*f2+1-B/3, w3=(B/6+Cc)*f3-Cc*f2, w2=1-w0-w1-w3;\n"
"  float2 w[4]={w0,w1,w2,w3}; float3 o=0; [unroll] for(int y=0;y<4;y++)[unroll] for(int x=0;x<4;x++) o+=S(int2(b)+int2(x-1,y-1),z)*w[x].x*w[y].y; return saturate(o);}\n"
/* 4x canvas to the window: a mean over the covered pixels when smaller, the smooth curve when larger */
"float3 canvas(float2 u,int2 z){float2 w=abs(fwidth(u)); int n=clamp(int(ceil(max(w.x,w.y)-.02)),1,6); if(n==1) return cubic(u,z); float3 o=0; [loop] for(int y=0;y<n;y++)[loop] for(int x=0;x<n;x++) o+=src.SampleLevel(lin,(u+((float2(x,y)+.5)/n-.5)*w*.9)/z,0).rgb; return o/(n*n);}\n"
"float4 ps_out(V v):SV_Target{\n"
"  float2 s=m.yz,t=v.t*s; float3 o;\n"
"  if(m.x==4) o=canvas(v.t*s*m.w,int2(s)*int(m.w)); else if(m.x==3) o=cubic(v.t*s*3,int2(s)*3); else {\n"     /* sharp scaling: only pixel edges are blended */
"    float2 w=max(fwidth(t),1e-5),b=floor(t-.5),g=t-.5-b,f=saturate((g-.5)/min(w,1)+.5); if(m.x==1)f=g; if(m.x==2)f=step(.5,g); int2 c=int2(b),z=int2(s);\n"
"    o=lerp(lerp(S(c,z),S(c+int2(1,0),z),f.x),lerp(S(c+int2(0,1),z),S(c+int2(1,1),z),f.x),f.y); }\n"
"  float2 e=abs(fwidth(v.t)); if(h.x>0){ float3 n=src.SampleLevel(lin,v.t-float2(0,e.y),0).rgb,q=src.SampleLevel(lin,v.t+float2(0,e.y),0).rgb,l=src.SampleLevel(lin,v.t-float2(e.x,0),0).rgb,r=src.SampleLevel(lin,v.t+float2(e.x,0),0).rgb;\n"     /* sharper, but no more than the neighbours leave room for: the idea behind AMD's CAS */
"    float3 lo=min(o,min(min(n,q),min(l,r))),hi=max(o,max(max(n,q),max(l,r))),w=-.2*h.x*sqrt(saturate(min(lo,1-hi)/max(hi,1e-4))); o=saturate((o+(n+q+l+r)*w)/(1+4*w)); }\n"
"  o=lerp(dot(o,float3(.299,.587,.114)).xxx,o,a.z); o=(o-.5)*a.y+.5; o*=a.x; o*=1-a.w*(.5+.5*cos(6.2831853*t.y));\n"
"  o=saturate(o); if(h.y>0){\n"                      /* HDR10: the normal picture at the chosen white, what shines up to the chosen peak */
"    float g=h.w>0?1-src.SampleLevel(lin,v.t,0).a:0; o=(o<=.04045?o/12.92:pow(abs(o+.055)/1.055,2.4))*lerp(h.y,max(h.y,h.z),g)/10000;\n"
"    o=float3(dot(o,float3(.6274,.3293,.0433)),dot(o,float3(.0691,.9195,.0114)),dot(o,float3(.0164,.0880,.8956))); o=pow(max(o,0),.1593017578); o=pow((.8359375+18.8515625*o)/(1+18.6875*o),78.84375); }\n"
"  return float4(o,1);}\n";
