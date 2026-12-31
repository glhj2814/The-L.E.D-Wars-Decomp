/* OpenGL 4.3 output, the same picture as video_d3d11.c and hdart_d3d11.c. Canvases keep their first line at the top, as in Direct3D: only the
   last step, into the window, turns the picture over. */
#include "video.h"
#include "hdart.h"
#include <GL/gl.h>
#include <stddef.h>
#pragma comment(lib, "opengl32")
#define HD 3                                         /* HD picture is this many times the original */

/* ---- the parts of OpenGL that Windows' own header lacks ---- */
typedef char GLchar;
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE_MAX_LEVEL 0x813D
#define GL_TEXTURE0 0x84C0
#define GL_R8 0x8229
#define GL_R8UI 0x8232
#define GL_RED_INTEGER 0x8D94
#define GL_SRC1_COLOR 0x88F9
#define GL_SRC1_ALPHA_ 0x8589
#define GL_STREAM_DRAW 0x88E0
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_TEXTURE_2D_ARRAY 0x8C1A
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_SHADER_STORAGE_BUFFER 0x90D2
#define GL_DXT5 0x83F3
#define GL_RGTC2 0x8DBD
#define GLFUNCS \
    X(GLuint, CreateShader, (GLenum)) X(void, ShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *)) X(void, CompileShader, (GLuint)) X(void, GetShaderiv, (GLuint, GLenum, GLint *)) \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) X(void, DeleteShader, (GLuint)) X(GLuint, CreateProgram, (void)) X(void, AttachShader, (GLuint, GLuint)) X(void, LinkProgram, (GLuint)) \
    X(void, GetProgramiv, (GLuint, GLenum, GLint *)) X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) X(void, UseProgram, (GLuint)) X(void, Uniform1ui, (GLint, GLuint)) \
    X(void, Uniform1f, (GLint, GLfloat)) X(void, Uniform1i, (GLint, GLint)) X(void, Uniform2f, (GLint, GLfloat, GLfloat)) X(void, Uniform4fv, (GLint, GLsizei, const GLfloat *)) X(void, ActiveTexture, (GLenum)) \
    X(void, GenVertexArrays, (GLsizei, GLuint *)) X(void, BindVertexArray, (GLuint)) X(void, GenBuffers, (GLsizei, GLuint *)) X(void, BindBuffer, (GLenum, GLuint)) X(void, BindBufferBase, (GLenum, GLuint, GLuint)) \
    X(void, BufferData, (GLenum, ptrdiff_t, const void *, GLenum)) X(void, GenFramebuffers, (GLsizei, GLuint *)) X(void, DeleteFramebuffers, (GLsizei, const GLuint *)) X(void, BindFramebuffer, (GLenum, GLuint)) \
    X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) X(GLenum, CheckFramebufferStatus, (GLenum)) X(void, TexStorage2D, (GLenum, GLsizei, GLenum, GLsizei, GLsizei)) \
    X(void, TexStorage3D, (GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)) X(void, TexSubImage3D, (GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(void, CompressedTexSubImage3D, (GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLsizei, const void *)) \
    X(void, CopyImageSubData, (GLuint, GLenum, GLint, GLint, GLint, GLint, GLuint, GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei)) \
    X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) X(void, DrawArraysInstanced, (GLenum, GLint, GLsizei, GLsizei)) X(const GLubyte *, GetStringi, (GLenum, GLuint)) \
    X(void *, FenceSync, (GLenum, GLbitfield)) X(GLenum, ClientWaitSync, (void *, GLbitfield, unsigned long long)) X(void, DeleteSync, (void *))
#define X(r, n, a) static r (APIENTRY *gl##n) a;
GLFUNCS
#undef X
static BOOL (WINAPI *swap_interval)(int);

/* ---- shaders ---- */
#include "modern.h"
static const char head[] = "#version 430 core\n#define saturate(x) clamp(x,0.,1.)\n";
static const char vs_full[] =
"layout(location=3) uniform float flip; out vec2 t; void main(){t=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(t.x*2.-1.,(t.y*2.-1.)*flip,0,1);}\n";
static const char ps_pal[] =
"layout(binding=0) uniform usampler2D img; layout(binding=1) uniform sampler2D pal; out vec4 o;\n"
"void main(){o=vec4(texelFetch(pal,ivec2(int(texelFetch(img,ivec2(gl_FragCoord.xy),0).r),0),0).rgb,1);}\n";
#define EDGE "float D(vec3 x,vec3 y){vec3 d=x-y;return abs(dot(d,vec3(.299,.587,.114)))*2.+abs(dot(d,vec3(-.169,-.331,.5)))+abs(dot(d,vec3(.5,-.419,-.081)));}\n"
#define EDGES /* the edge finder of video_d3d11.c: con is how sure it is, l how far the point lies beyond the slanted line */ \
"    vec3 B=N(0,-1),C=N(1,-1),Dd=N(-1,0),F=N(1,0),G=N(-1,1),H=N(0,1),I=N(1,1),F4=N(2,0),I4=N(2,1),H5=N(0,2),I5=N(1,2);\n" \
"    float hf=D(H,F),ei=D(E,I);\n" \
"    float w1=D(E,C)+D(E,G)+D(I,H5)+D(I,F4)+4.*hf, w2=D(H,Dd)+D(H,I5)+D(F,I4)+D(F,B)+4.*ei;\n" \
"    float con=saturate((w2-w1)/(w1+w2+.05)*5.-1.)*saturate(min(D(E,F),D(E,H))*9.-.6);\n" \
"    float fg=D(F,G),hc=D(H,C); float l=p.x+p.y-1.5; if(fg*2.<=hc) l=max(l,(p.x*.5+p.y-1.)*1.2); if(hc*2.<=fg) l=max(l,(p.x+p.y*.5-1.)*1.2);\n"
#define SRC "layout(location=0) uniform vec4 a; layout(location=1) uniform vec4 m; layout(binding=2) uniform sampler2D src; in vec2 t; out vec4 o_;\n" \
"vec3 S(ivec2 c,ivec2 z){return texelFetch(src,clamp(c,ivec2(0),z-1),0).rgb;}\n"
static const char ps_hd[] = SRC EDGE
"#define N(i,j) S(c+ivec2(i,j)*q,z)\n"
"void main(){ ivec2 z=ivec2(m.yz); vec2 u=t*m.yz; ivec2 c=ivec2(floor(u)); vec2 f=u-vec2(c); vec3 E=S(c,z),o=E;\n"
"  for(int k=0;k<4;k++){ ivec2 q=ivec2((k&1)!=0?-1:1,(k&2)!=0?-1:1); vec2 p=.5+(f-.5)*vec2(q);\n" EDGES
"    o=mix(o,D(E,F)<=D(E,H)?F:H,con*smoothstep(-.17,.17,l)); }\n"
"  o_=vec4(o,1);}\n";
static const char ps_out[] = SRC "layout(location=4) uniform float sharp;\n"
"vec3 cubic(vec2 t,ivec2 z){ vec2 b=floor(t-.5),f=t-.5-b,f2=f*f,f3=f2*f; const float B=.28,Cc=.36;\n"
"  vec2 w0=(-B/6.-Cc)*f3+(B/2.+2.*Cc)*f2+(-B/2.-Cc)*f+B/6., w1=(2.-1.5*B-Cc)*f3+(-3.+2.*B+Cc)*f2+1.-B/3., w3=(B/6.+Cc)*f3-Cc*f2, w2=1.-w0-w1-w3;\n"
"  vec2 w[4]=vec2[4](w0,w1,w2,w3); vec3 o=vec3(0); for(int y=0;y<4;y++) for(int x=0;x<4;x++) o+=S(ivec2(b)+ivec2(x-1,y-1),z)*w[x].x*w[y].y; return saturate(o);}\n"
"vec3 canvas(vec2 u,ivec2 z){vec2 w=abs(fwidth(u)); int n=clamp(int(ceil(max(w.x,w.y)-.02)),1,6); if(n==1) return cubic(u,z); vec3 o=vec3(0);\n"
"  for(int y=0;y<n;y++) for(int x=0;x<n;x++) o+=textureLod(src,(u+((vec2(x,y)+.5)/float(n)-.5)*w*.9)/vec2(z),0.).rgb; return o/float(n*n);}\n"
"void main(){ vec2 s=m.yz,r=t*s; vec3 o;\n"
"  if(m.x==4.) o=canvas(t*s*m.w,ivec2(s)*int(m.w)); else if(m.x==3.) o=cubic(t*s*3.,ivec2(s)*3); else {\n"
"    vec2 w=max(fwidth(r),vec2(1e-5)),b=floor(r-.5),g=r-.5-b,f=saturate((g-.5)/min(w,vec2(1))+.5); if(m.x==1.)f=g; if(m.x==2.)f=step(vec2(.5),g); ivec2 c=ivec2(b),z=ivec2(s);\n"
"    o=mix(mix(S(c,z),S(c+ivec2(1,0),z),f.x),mix(S(c+ivec2(0,1),z),S(c+ivec2(1,1),z),f.x),f.y); }\n"
"  vec2 e=abs(fwidth(t)); if(sharp>0.){ vec3 n=textureLod(src,t-vec2(0,e.y),0.).rgb,q=textureLod(src,t+vec2(0,e.y),0.).rgb,l=textureLod(src,t-vec2(e.x,0),0.).rgb,u=textureLod(src,t+vec2(e.x,0),0.).rgb;\n"     /* as in hlsl_frame.h */
"    vec3 lo=min(o,min(min(n,q),min(l,u))),hi=max(o,max(max(n,q),max(l,u))),w=-.2*sharp*sqrt(saturate(min(lo,1.-hi)/max(hi,vec3(1e-4)))); o=saturate((o+(n+q+l+u)*w)/(1.+4.*w)); }\n"
"  o=mix(vec3(dot(o,vec3(.299,.587,.114))),o,a.z); o=(o-.5)*a.y+.5; o*=a.x; o*=1.-a.w*(.5+.5*cos(6.2831853*r.y));\n"
"  o_=vec4(saturate(o),1);}\n";
#define ART "layout(location=0) uniform vec2 size; layout(location=1) uniform uint base; layout(location=2) uniform vec4 gain; layout(location=4) uniform uint scene; layout(location=5) uniform int Zi;\n#define Z float(Zi)\n#define R4 (4./float(Zi))\n" \
"struct Inst{vec4 d;vec2 uv,at,sz;uint page,mode;vec4 p,q;}; layout(std430,binding=0) readonly buffer B0{Inst inst[];}; layout(std430,binding=1) readonly buffer B1{uint cells[];};\n"
#define CORNERS "const vec2 K[6]=vec2[6](vec2(0,0),vec2(1,0),vec2(0,1),vec2(0,1),vec2(1,0),vec2(1,1));\n"
static const char vs_art[] = ART CORNERS
"out vec2 t; flat out uint n; void main(){n=uint(gl_InstanceID)+base; vec2 q=inst[n].d.xy+K[gl_VertexID]*inst[n].d.zw; gl_Position=vec4(q/size*2.-1.,0,1); t=K[gl_VertexID];}\n";
static const char vs_cell[] = ART CORNERS
"void main(){uint c=cells[gl_InstanceID]; vec2 q=(vec2(c&0xffffu,c>>16)+K[gl_VertexID])*16.; gl_Position=vec4(q/size*2.-1.,0,1);}\n";
#define DUAL "layout(location=0,index=0) out vec4 oc; layout(location=0,index=1) out vec4 ok; in vec2 t; flat in uint n;\n"        /* screen = oc + screen * ok */
static const char ps_art[] = ART DUAL
"layout(binding=2) uniform sampler2DArray col; layout(binding=3) uniform sampler2DArray msk; layout(binding=4) uniform sampler2DArray aux; layout(binding=5) uniform sampler2D pal; layout(binding=9) uniform sampler2D fog;\n"
"Inst i;\n"
"vec4 A1(ivec2 q){return texelFetch(aux,ivec3(ivec2(i.at)+clamp(q,ivec2(0),ivec2(i.sz)-1),int(i.page)),0);}\n"
"#define float2 vec2\n#define float3 vec3\n#define float4 vec4\n#define lerp mix\n#define frac fract\n"
"float Q(vec2 z){ivec2 q=clamp(ivec2(z*Z*.25+.01),ivec2(0),ivec2(i.sz)*Zi-1); return dot(texelFetch(col,ivec3(ivec2(i.at*Z)+q,int(i.page)),0).rgb,vec3(.3,.59,.11));}\n"
"float E(vec2 z){ivec2 q=clamp(ivec2(z*Z*.25+.01),ivec2(0),ivec2(i.sz)*Zi-1); return texelFetch(col,ivec3(ivec2(i.at*Z)+q,int(i.page)),0).a;}\n"
MODERN_SKIN
MODERN_FX
"void main(){ i=inst[n]; float T=1.; vec2 vp=gl_FragCoord.xy; int md=int(i.mode),m=md&15; ivec2 d=ivec2(vp)-ivec2(i.d.xy*Z); if((md&16)!=0) d.x=int(i.d.z)*Zi-1-d.x; if((md&256)!=0) d.y=int(i.d.w)*Zi-1-d.y; vec2 dc=(vec2(d)+.5)*R4, dd=dc-.5;\n"
"  if(m==12){ vec4 f=fx(dc,i.d.zw*4.,int(i.uv.x),i.uv.y,i.p.rgb,i.q.rgb); oc=f; ok=vec4(1.-f.a); oc.a=f.a>.5?1.:0.; ok.a=1.-oc.a; return; }\n"
"  if(m==5){oc=vec4(0,0,0,1);ok=vec4(0);return;}\n"
"  if(m==9&&(i.mode&2048u)!=0u){ int R=int((i.mode>>12)&3u); vec2 q=dc-vec2(24.,24.); float x=abs(q.x), g0=q.y<4.?20.:20.*sqrt(max(0.,1.-(q.y-4.)*(q.y-4.)/440.)), e=(i.mode&33280u)==512u?21.-max(x*.866+abs(q.y)*.5,abs(q.y)):min(g0-x,q.y+22.), al=smoothstep(-1.,1.,e); vec3 M=R==1?vec3(.86,.52,.26):R==2?vec3(.86,.9,.95):vec3(1.,.8,.18);\n"
"    if((i.mode&32768u)!=0u){ int wall=(i.mode&17920u)==16896u?1:0; vec3 F=wall!=0?vec3(.13,.1,.08):(i.mode&1536u)==1536u?(R==1?vec3(.62,.02,.04):R==2?vec3(.96,.92,.8):R==3?vec3(.72,.27,.02):vec3(.055,.045,.055)):(i.mode&512u)!=0u?vec3(.93,.89,.8):(i.mode&1024u)!=0u?vec3(.2,.2,.22):(i.mode&16384u)!=0u?R>0?vec3(.07,.17,.23):vec3(.5,.04,.05):R==0?vec3(.5,.2,.03):R==1?vec3(.17,.07,.28):R==2?vec3(.06,.25,.6):vec3(.04,.28,.14), S=vec3(.8,.84,.9); vec3 v=e<4.?S*(q.x+q.y<0.?1.1:.7):F;\n"
"      if(e>=4.5){ float z; int L=int((i.mode>>9)&3u); if(wall!=0) { vec2 w=q-vec2(0.,-6.); z=min(max(abs(w.x)-13.,abs(w.y-2.)-6.5),max(min(abs(w.x)-3.,abs(abs(w.x)-10.5)-2.5),abs(w.y+7.)-3.5)); float up=floor((w.y+4.5)/4.4), jx=4.5-abs(fract(w.x/9.+(fract(up*.5)>.25?.5:0.))-.5)*9., jy=2.2-abs(fract((w.y+4.5)/4.4)-.5)*4.4; v=mix(v,vec3(.76,.78,.8)*(w.y<-4.5?1.12:1.-.015*w.y),1.-smoothstep(-.8,.8,z)); if(w.y>-5.) v=mix(v,vec3(.25,.27,.3),(1.-smoothstep(-.8,.8,z+.5))*(1.-smoothstep(.3,1.1,min(jx,jy)))); for(int j=0;j<3;j++) v=mix(v,j<R?vec3(1.,.8,.18):vec3(.02,.05,.07),(1.-smoothstep(-.8,.8,length(q-vec2(float(j)*8.-8.,9.))-3.))); } else if(L==3&&R==3){ vec2 w2=q-vec2(0.,-1.); float l=length(w2), t=abs(fract(atan(w2.x,-w2.y)/1.25664+.5)-.5)*1.25664; z=(l*cos(t)-15.)*.397+l*sin(t)*.918; v=mix(v,vec3(1.,.93,.62)*(w2.x<0.?1.:.8),1.-smoothstep(-.8,.8,z)); } else if(L==3&&R==2){ for(int j=0;j<12;j++){ float a=float(j)*.5236; vec2 w2=q+vec2(0.,1.), n2=vec2(sin(a),-cos(a)); float s1=dot(w2,n2); z=max(abs(w2.x*n2.y-w2.y*n2.x)-.8,abs(s1-15.)-2.6); v=mix(v,vec3(1.,.78,.25),1.-smoothstep(-.8,.8,z)); } z=abs(length(vec2(q.x,(q.y+13.)*2.4))-8.)-1.5; v=mix(v,vec3(.95,.66,.1),1.-smoothstep(-.8,.8,z)); { float w=clamp((q.y+9.)/14.,0.,1.), f=q.y<5.?abs(q.x-2.4*sin((5.-q.y)*.2))-7.5*pow(w,.8):length(q-vec2(0.,5.))-7.5; z=f; v=mix(v,vec3(.95,.42,.05),1.-smoothstep(-.8,.8,z));  f=q.y<7.?abs(q.x-1.*sin((7.-q.y)*.2))-3.6*pow(clamp((q.y+1.)/8.,0.,1.),.9):length(q-vec2(0.,7.))-3.6; z=f; v=mix(v,vec3(1.,.92,.5),1.-smoothstep(-.8,.8,z)); } } else if(L==3){ z=max(abs(q.x)-3.6*clamp((15.-q.y)/9.,0.,1.),abs(q.y-4.)-11.); v=mix(v,vec3(.86,.9,.95)*(q.x<0.?1.:.62),1.-smoothstep(-.8,.8,z)); z=max(abs(q.x)-9.,abs(q.y+7.)-1.7); z=min(z,max(abs(q.x)-2.2,abs(q.y+12.)-5.)); v=mix(v,R==1?vec3(.12,.01,.02):vec3(.85,.06,.08),1.-smoothstep(-.8,.8,z)); if(R==1){ for(int j=0;j<4;j++){ vec2 w2=vec2(x,q.y)-(j==0?vec2(14.,-1.):j==1?vec2(8.,4.):j==2?vec2(12.,-15.):vec2(7.,-14.)); z=length(vec2(w2.x*1.25,w2.y>0.?w2.y:w2.y*.6))-(j==0?3.:2.2); v=mix(v,vec3(1.,.35,.3),1.-smoothstep(-.8,.8,z)); } } } else if(L>0){ float w=clamp((q.y+15.)/18.,0.,1.), f=q.y<3.?abs(q.x-3.5*sin((3.-q.y)*.17))-9.*pow(w,.8):length(q-vec2(0.,3.))-9., h=q.y<5.?abs(q.x-1.5*sin((5.-q.y)*.2))-4.6*pow(clamp((q.y+5.)/10.,0.,1.),.9):length(q-vec2(0.,5.))-4.6; v=mix(v,L==1?vec3(.93,.36,.05):vec3(.38,.38,.4),1.-smoothstep(-.8,.8,f)); v=mix(v,L==1?vec3(1.,.86,.3):vec3(.56,.56,.6),1.-smoothstep(-.8,.8,h)); }\n"
"        else if((i.mode&16384u)!=0u&&R>0){ vec2 c0=q-vec2(0.,-6.); float l=length(c0), t=atan(c0.x,-c0.y); z=max(l-7.-2.2*smoothstep(-.25,.25,cos(8.*t)),3.4-l); v=mix(v,vec3(.5,.86,.97),(1.-smoothstep(-.8,.8,z))); for(int j=0;j<3;j++) v=mix(v,j<R?vec3(1.,.8,.18):vec3(.02,.05,.07),(1.-smoothstep(-.8,.8,length(q-vec2(float(j)*8.-8.,9.))-3.))); }\n"
"        else if((i.mode&16384u)!=0u){ vec2 z2=(q-vec2(0.,-4.))/vec2(13.,8.5); z=(length(z2)-1.)*8.5; z=min(z,max(abs(q.x+5.-(q.y-4.)*.35)-(9.-q.y)*.45,abs(q.y-5.)-5.)); v=mix(v,vec3(.95,.95,.95),(1.-smoothstep(-.8,.8,z))); v=mix(v,vec3(.5,.04,.05),(1.-smoothstep(-.8,.8,length(vec2(abs(abs(q.x)-3.)-3.,q.y+4.))-1.7))); }\n"
"        else if(R==0){ z=length(q-vec2(-2.,3.))-9.; v=mix(v,vec3(.05,.05,.06),(1.-smoothstep(-.8,.8,z))); v=mix(v,vec3(.5,.5,.55),(1.-smoothstep(-.8,.8,length(q-vec2(-5.,0.))-2.))); z=max(abs((q.x-5.)+(q.y+7.)*.8)-1.6,abs(q.y+7.)-5.); v=mix(v,vec3(.85,.75,.5),(1.-smoothstep(-.8,.8,z))); v=mix(v,vec3(1.,.75,.1),(1.-smoothstep(-.8,.8,length(q-vec2(9.,-13.))-3.2))); }\n"
"        else if(R==1){ z=max(length(q-vec2(0.,8.))-16.5,length(q-vec2(0.,-12.))-16.5); v=mix(v,vec3(.95,.95,.95),(1.-smoothstep(-.8,.8,z))); v=mix(v,vec3(.15,.55,.75),(1.-smoothstep(-.8,.8,length(q-vec2(0.,-2.))-5.))); v=mix(v,vec3(0.,0.,0.),(1.-smoothstep(-.8,.8,length(q-vec2(0.,-2.))-2.4))); }\n"
"        else if(R==2){ z=max(abs(q.x+9.)-1.3,abs(q.y+1.)-14.); v=mix(v,vec3(.8,.65,.35),(1.-smoothstep(-.8,.8,z))); float y=q.y+7.+1.5*sin(q.x*.35); z=max(abs(q.x-1.5)-9.5,abs(y)-6.5); v=mix(v,vec3(.96,.97,1.)*(.9+.1*cos(q.x*.35)),(1.-smoothstep(-.8,.8,z))); }\n"
"        else { float p=abs(x-9.5); z=min(max(x-1.4,abs(q.y)-13.),max(x-11.,abs(q.y+10.)-1.4)); z=min(z,max(x-6.,abs(q.y-13.)-1.4)); z=min(z,max(abs(p-(q.y+10.)*.45)-.9,abs(q.y+4.5)-5.5)); z=min(z,max(length(vec2(x-9.5,q.y-1.))-5.5,1.-q.y)); v=mix(v,vec3(1.,.8,.18),(1.-smoothstep(-.8,.8,z))); } }\n"
"      oc=vec4(v*al,al); ok=vec4(1.-al); return; }\n"
"    vec3 w=e<4.?M*(q.x+q.y<0.?1.1:.72):(i.mode&16384u)!=0u?vec3(.5,.04,.05):vec3(.06,.1,.2); if(e>=5.5){ float s=0.; if(R<3&&(i.mode&512u)!=0u) for(int j=0;j<R;j++) s=max(s,(1.-smoothstep(1.8,3.,abs(q.y-(float(j)*2.-float(R)+1.)*5.)))*step(x,11.)); else if(R<3) for(int j=0;j<R;j++) s=max(s,(1.-smoothstep(2.4,3.6,abs(q.y+(R==1?-3.:1.)-float(j)*9.+4.-x*.62)))*step(x,12.5)); else { vec2 z=q+vec2(0.,3.); float t=abs(fract(atan(z.x,-z.y)/1.2566371+.5)-.5)*2.; s=1.-smoothstep(-1.,1.,length(z)-mix(14.,5.6,pow(t,.75))); } w=mix(w,M,s); }\n"
"    oc=vec4(w*al,al); ok=vec4(1.-al); return; }\n"
"  if(m==9){oc=vec4(i.p.rgb,1);ok=vec4(0);return;}\n"
"  if(m>=10){ vec4 g=texelFetch(col,ivec3(ivec2(i.at*Z)+d+ivec2(i.uv*Z),int(i.page)),0); if(m==11){oc=vec4(mix(i.p.rgb,i.q.rgb,t.y)*g.r,g.r);ok=vec4(1.-g.r);} else {oc=vec4(mix(i.q.rgb,i.p.rgb,g.r)*g.a,g.a);ok=vec4(1.-g.a);} return;}\n"
"  if(m==8){ vec2 q=vp/Z-.5,b=floor(q),f=q-b,f2=f*f,f3=f2*f,g0=(1.-3.*f+3.*f2-f3+3.*f3-6.*f2+4.)/6.,g1=1.-g0,h0=b-.5+(3.*f3-6.*f2+4.)/6./g0,h1=b+1.5+f3/6./g1; h0/=size; h1/=size;\n"
"    float e=g0.y*(g0.x*textureLod(fog,vec2(h0.x,h0.y),0.).r+g1.x*textureLod(fog,vec2(h1.x,h0.y),0.).r)+g1.y*(g0.x*textureLod(fog,vec2(h0.x,h1.y),0.).r+g1.x*textureLod(fog,h1,0.).r); oc=vec4(0); ok=vec4(vec3(1.-smoothstep(.12,.88,e)),1.); return;}\n"
"  if(m==6){oc=vec4(i.p.yyy,0);ok=vec4(vec3((1.-i.p.x)*(1.-i.p.y)),1);return;}\n"
"  ivec2 s=d+ivec2(i.uv*Z); if((md&4194304)!=0){ float h=1.-float(s.y)/(float(i.sz.y)*Z); s.x=clamp(s.x+int(round(i.q.x*h*h*Z*.25)),0,int(i.sz.x)*Zi-1); } ivec3 at=ivec3(ivec2(i.at*Z)+s,int(i.page)); vec4 c=texelFetch(col,at,0); vec2 k=(md&32)!=0?texelFetch(msk,at,0).rg:vec2(0); float a=c.a,grey=c.r; c.rgb=saturate(c.rgb*gain.rgb); float dark=0.,light=0.;\n"
"  if(m==2) c.rgb=mix(c.rgb,grey*mix(i.p.rgb,i.q.rgb,smoothstep(-.25,.25,sin((dd.x+dd.y)*.2))),k.r); if(m==2){ if((md&64)==0) dark=.38*k.g; } else if(m!=3){c.rgb=mix(c.rgb,saturate(grey*vec3(.74,.03,.9)*gain.rgb),k.r);if(m==1) dark=.38*k.g; else {c.rgb=mix(c.rgb,vec3(0,1,0),k.g/max(k.g+a,1e-3)*(k.g>a?1.:0.));a=max(a,k.g);}}\n"
"  if(m==2&&(i.mode&268435456u)!=0u){ vec3 P=floor(mod(i.p.w/vec3(65536.,256.,1.),256.))/255.; float g=dot(c.rgb,vec3(.3,.59,.11)), hi=max(c.r,max(c.g,c.b)), lo=min(c.r,min(c.g,c.b)), w=(i.mode&536870912u)!=0u?(a>.97?k.g:0.):smoothstep(.10,.24,g)*(1.-smoothstep(.7,.9,lo))*.8; c.rgb=mix(c.rgb,clamp(P*(.10+2.1*g)+.10*smoothstep(.45,.9,g),0.,1.),w*(1.-k.r)*.92); }\n"
"  if(m==2&&(i.mode&2048u)!=0u){ int L=int((i.mode>>9)&3u); vec2 u=fract(dd/32.)*32.; float g=dot(c.rgb,vec3(.3,.59,.11)), seam=min(u.x,u.y), sh=pow(.5+.5*sin((dd.x*.9+dd.y*1.7)*.06+g*4.),6.); vec3 st=(L==3?vec3(.56,.62,.72):vec3(.84,.92,1.))*(g*1.25+.06)+sh*.14*smoothstep(.12,.5,g); st*=seam<2.?.5:seam<3.5?1.3:1.; if(length(u-8.)<3.) st=st*1.6+.08; c.rgb=mix(c.rgb,saturate(st),(.4+.14*float(L))*(1.-.85*k.r)*(1.-.75*smoothstep(.3,.5,c.r-c.b))); }\n"
"  if(m==2&&(i.mode&1536u)!=0u&&(i.mode&2048u)==0u){ float M=float((i.mode>>9)&3u)/3., g=dot(c.rgb,vec3(.3,.59,.11)), sh=pow(.5+.5*sin((dd.x*.9+dd.y*1.7)*.11+g*5.),6.); c.rgb=mix(c.rgb,clamp(vec3(.84,.93,1.)*(g*1.25+.05)+sh*.32*smoothstep(.12,.5,g),0.,1.),M*(1.-.6*k.r)*.85); }\n"
"  if(m==2&&(i.mode&32768u)!=0u){ float g=dot(c.rgb,vec3(.3,.59,.11)); c.rgb=mix(c.rgb,clamp(vec3(1.,.97,.9)*(.16+g*1.45),0.,1.),.88*(1.-k.r)); }\n"     /* a zealot: in white, with the colours of his army */
"  int R=int((i.mode>>12)&3u); if(m==2&&R>0){ vec3 M=R==1?vec3(.86,.52,.26):R==2?vec3(.86,.9,.95):vec3(1.,.8,.18); float e=0., g=dot(c.rgb,vec3(.3,.59,.11)); if((i.mode&16384u)!=0u) c.rgb*=mix(vec3(.5,.5,.56),vec3(1.,1.,1.),k.r);\n"
"    int far=int(round(Z*.75)); for(int j=0;j<8;j++){ ivec2 z=clamp(s+ivec2(j<3?-1:j<5?0:1,j==0||j==3||j==5?-1:j==1||j==6?0:1)*far,ivec2(0,0),ivec2(i.sz)*Zi-1); e=max(e,1.-texelFetch(col,ivec3(ivec2(i.at*Z)+z,int(i.page)),0).a); } c.rgb=mix(c.rgb,M*(.62+.7*g),smoothstep(.35,.75,e)*saturate(a*2.-.6)); }\n"
"  if(m==0&&(i.mode&1536u)!=0u){ int L=int((i.mode>>9)&3u); vec2 P=i.p.xy*128.+dd, e2=min(P,i.p.z*128.-1.-P); float e=min(e2.x,e2.y), n=max(e2.x,e2.y), g=dot(c.rgb,vec3(.3,.59,.11));\n"
"    vec2 u=fract(P/32.)*32.; float seam=min(u.x,u.y), green=smoothstep(.02,.12,c.g-max(c.r,c.b)); vec3 st=(L==3?vec3(.62,.68,.78):vec3(.84,.92,1.))*(g*1.3+.05); st*=seam<2.?.55:seam<3.5?1.25:1.; if(length(u-7.)<2.6) st=st*1.5+.06; c.rgb=mix(c.rgb,saturate(st),(.25+.2*float(L))*(1.-green));\n"
"    float W=L==1?15.:L==2?18.:24., lim=L==1?46.:1e5, T=L==2?32.:40., N=.93+.14*fract(sin(dot(P,vec2(12.99,78.23)))*43758.5); if(e<W+6.&&n<lim+6.) c.rgb*=.5;\n"
"    if(e<W&&n<lim){ float h=e/W, j=fract((e2.x<e2.y?P.y:P.x)/48.)*48.; vec3 w=vec3(.4,.44,.49)*(h<.15?1.5:h>.85?.5:1.1-.35*h); if(j<2.5) w*=.5; if(length(vec2(j-10.,e-W*.5))<3.) w*=1.7; if(L==3&&h>.3&&h<.72&&n<150.) w=fract((P.x+P.y)/22.)<.5?vec3(.9,.58,.08):vec3(.08,.08,.09); c.rgb=w*N; }\n"
"    if(L>1&&n<T+5.) c.rgb*=.5; if(L>1&&n<T){ float r=length(e2-T*.5)/T; vec3 w=vec3(.5,.55,.6)*(e<3.?1.4:n>T-4.?.5:.95); if(r<.32) w=r>.25?vec3(.14,.15,.17):L==3?vec3(.95,.3,.1)*(1.3-2.*r):vec3(.72,.8,.88)*(1.2-2.*r); c.rgb=w*N; } }\n"
"  if((md&64)!=0){\n"
"    vec2 q=(vec2(s)+.5)/Z-.5; ivec2 b=ivec2(floor(q)); vec2 f=q-vec2(b);\n"
"    if(m==3||(m==2&&k.g>0.)){\n"
"      vec2 f2=f*f,f3=f2*f; vec2 w[4]=vec2[4]((1.-f)*(1.-f)*(1.-f)/6.,(3.*f3-6.*f2+4.)/6.,(-3.*f3+3.*f2+3.*f+1.)/6.,f3/6.); vec3 e=vec3(0);\n"
"      for(int y=0;y<4;y++) for(int x=0;x<4;x++) e+=A1(b+ivec2(x-1,y-1)).rgb*w[x].x*w[y].y;\n"
"      float w0=m==2?saturate(k.g*1.8):smoothstep(.2,.8,e.b); dark=e.r*w0; light=e.g*w0; if(m==3) a=max(0.,a-k.r); }\n"
"    if((md&128)!=0){ vec3 l=vec3(0); float nn=0.; for(int j=0;j<4;j++){ivec2 z=ivec2(j&1,j>>1); vec2 h=vec2(z.x!=0?f.x:1.-f.x,z.y!=0?f.y:1.-f.y); int id=int(A1(b+z).a*255.+.5); if(id>0){nn+=h.x*h.y;l+=h.x*h.y*texelFetch(pal,ivec2(0xb5+id,0),0).rgb;}}\n"
"    if(nn>0.) c.rgb=mix(c.rgb,l/nn,smoothstep(.3,.6,nn)); }}\n"
"  if(m==4) c.rgb=1.-(1.-c.rgb*(1.-i.p.x))*(1.-i.p.y);\n"
"  if((i.mode&2097152u)!=0u){ float hi=max(c.r,max(c.g,c.b)), lo=min(c.r,min(c.g,c.b)), hot=smoothstep(.18,.45,(hi-lo)/max(hi,.02))*smoothstep(.12,.3,hi), core=max(hot,smoothstep(.8,.95,lo)); c.rgb=mix(c.rgb,mix(i.q.rgb*(.25+hi),vec3(1.,1.,1.),smoothstep(.45,.95,lo+.25*hi)),core); }\n"     /* fire in the colour of its army */
"  if((md&65536)!=0){ float y=dot(c.rgb,vec3(.3,.59,.11)); if(m==0) T=(md&131072)!=0?.42+.3*y:.04+.24*y; else { float d2=0.; for(int j=0;j<16;j++){ float w=float(j)*.7854+(j>7?.4:0.); ivec2 z=clamp(s+ivec2(vec2(cos(w),sin(w))*(j>7?12.:5.)*Z*.25),ivec2(0),ivec2(i.sz)*Zi-1); d2+=texelFetch(col,ivec3(ivec2(i.at*Z)+z,int(i.page)),0).a; } int made=(md>>18)&7; if(made>0&&made<7&&a>.02) c.rgb=mix(c.rgb,skin(c.rgb,vec2(s)*R4,made,m==2?k.r:0.),gain.w); T=made==7?.04+.24*y:.27+.42*saturate(d2/8.-1.)+.14*y; } }\n  float F=1.-float((md>>23)&31)/31.; if(m==0){oc=vec4(c.rgb*a,T)*F;ok=vec4(1.-F);return;}\n"
"  oc=vec4(c.rgb*a+light*(1.-a),T*a)*F; ok=1.-(1.-vec4(vec3((1.-dark)*(1.-light)*(1.-a)),1.-a))*F;}\n";
static const char ps_film[] = ART DUAL "layout(binding=8) uniform sampler2D film; void main(){vec4 p=inst[n].p,q=inst[n].q; if(p.z<.5){oc=vec4(textureLod(film,t,0.).rgb,1);ok=vec4(0);return;}\n"
"  float C=max(abs(q.x),.03), e=.035*abs(q.y), sd=q.x*q.y<0.?-1.:1., x=t.x-.5, X=(x+sd*e)/C+.5, rim=0.; vec4 f=vec4(0); if(X>0.&&X<1.) f=textureLod(film,vec2(p.x+X*p.y,t.y*p.z),0.);\n"
"  for(int j=0;j<5;j++){ float Y=(x+sd*e*(.5-float(j)*.375))/C+.5; if(Y>0.&&Y<1.) rim=max(rim,textureLod(film,vec2(p.x+Y*p.y,t.y*p.z),0.).a); }\n"
"  float a=max(f.a,rim), sh=.62+.38*C, gl=smoothstep(.10,0.,abs(X-.5-(q.y*1.6)+(t.y-.5)*.4))*.35; vec3 r=mix(vec3(.30,.33,.38)*(.6+.5*(1.-t.y)),clamp(f.rgb/max(f.a,.02)*sh+gl*C,0.,1.),f.a); oc=vec4(r*a,.5*a); ok=vec4(1.-a);}\n";
static const char ps_over[] =
"layout(location=0) uniform vec2 size; layout(location=2) uniform vec4 gain; layout(location=5) uniform int Zi; layout(binding=6) uniform sampler2D src; layout(binding=7) uniform usampler2D left; out vec4 o_;\n"
"ivec2 L(ivec2 c){return clamp(c,ivec2(0),ivec2(size)-1);}\n"
"vec3 S(ivec2 c){return texelFetch(src,L(c),0).rgb;}\n"
"vec4 T(ivec2 c){c=L(c);return texelFetch(left,c,0).r!=0u?vec4(texelFetch(src,c,0).rgb,1):vec4(0);}\n" EDGE
"#define N(i,j) S(c+ivec2(i,j)*q)\n"
"void main(){ ivec2 vp=ivec2(gl_FragCoord.xy),c=vp/Zi; vec2 f=(vec2(vp%Zi)+.5)/float(Zi); uint any_=0u; for(int y=-1;y<2;y++) for(int x=-1;x<2;x++) any_|=texelFetch(left,L(c+ivec2(x,y)),0).r; if(any_==0u&&gain.w>=0.) discard;\n"
"  vec3 E=S(c); vec4 o=T(c);\n"
"  for(int k=0;k<4;k++){ ivec2 q=ivec2((k&1)!=0?-1:1,(k&2)!=0?-1:1); vec2 p=.5+(f-.5)*vec2(q);\n" EDGES
"    ivec2 e=D(E,F)<=D(E,H)?ivec2(1,0):ivec2(0,1); o=mix(o,T(c+e*q),con*smoothstep(-.17,.17,l)); }\n"
"  if(gain.w<0.) o=mix(o,vec4(E,1),-gain.w); o_=o;}\n";
static const char ps_modern[] = ART "#define float2 vec2\n#define float3 vec3\n#define float4 vec4\n#define lerp mix\n#define frac fract\n"
"layout(binding=8) uniform sampler2D film; out vec4 o_;\n"
"float4 P(float2 q){return texelFetch(film,clamp(ivec2(q*Z*.25),ivec2(0),ivec2(size)*Zi-1),0);}\n"
MODERN_NOISE MODERN_LIGHT
"void main(){o_=vec4(modern(gl_FragCoord.xy*R4,scene,gain.w).rgb,1);}\n";

/* ---- the window and its context ---- */
static HWND win; static HDC dc; static char g_now[80] = "-"; static int g_ready, g_width;
static GLuint p_pal, p_hd, p_out, p_art, p_film, p_over, p_mod, t_img, t_pal, t_src, t_hd, f_src, f_hd;
static int bad(const char *what) { LOG("video: OpenGL: %s", what); return 0; }
static GLuint shader(GLenum kind, const char *code) {
    const GLchar *c[2] = {head, code}; GLint ok; char l[600]; GLuint s = glCreateShader(kind); glShaderSource(s, 2, c, NULL); glCompileShader(s); glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { glGetShaderInfoLog(s, sizeof l, NULL, l); bad(l); } return s;
}
static GLuint program(const char *vs, const char *ps) {
    GLint ok; char l[600]; GLuint p = glCreateProgram(), a = shader(GL_VERTEX_SHADER, vs), b = shader(GL_FRAGMENT_SHADER, ps); glAttachShader(p, a); glAttachShader(p, b); glLinkProgram(p); glDeleteShader(a); glDeleteShader(b);
    glGetProgramiv(p, GL_LINK_STATUS, &ok); if (!ok) { glGetProgramInfoLog(p, sizeof l, NULL, l); bad(l); return 0; } return p;
}
static void use(int unit, GLenum kind, GLuint t) { glActiveTexture(GL_TEXTURE0 + unit); glBindTexture(kind, t); }
static void quality(GLenum kind, int f) { glTexParameteri(kind, GL_TEXTURE_MIN_FILTER, f); glTexParameteri(kind, GL_TEXTURE_MAG_FILTER, f); glTexParameteri(kind, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(kind, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); glTexParameteri(kind, GL_TEXTURE_MAX_LEVEL, 0); }
static GLuint texture(int w, int h, GLenum f) { GLuint t; glGenTextures(1, &t); use(0, GL_TEXTURE_2D, t); glTexStorage2D(GL_TEXTURE_2D, 1, f, w, h); quality(GL_TEXTURE_2D, f == GL_R8UI ? GL_NEAREST : GL_LINEAR); return t; }
static void fill(GLuint t, int w, int h, GLenum f, const void *px) { use(0, GL_TEXTURE_2D, t); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, f, GL_UNSIGNED_BYTE, px); }
static int canvas(int w, int h, GLuint *t, GLuint *f) {
    *t = texture(w, h, GL_RGBA8); glGenFramebuffers(1, f); glBindFramebuffer(GL_FRAMEBUFFER, *f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *t, 0); return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}
static void drop(GLuint *t, GLuint *f) { if (*t) glDeleteTextures(1, t); *t = 0; if (f) { if (*f) glDeleteFramebuffers(1, f); *f = 0; } }
static int sized(void) {                             /* everything that depends on the width of the picture */
    if (g_width == g_w) return 1; g_width = 0; drop(&t_img, NULL); drop(&t_src, &f_src); drop(&t_hd, &f_hd);
    t_img = texture(g_w, GH, GL_R8UI); if (!canvas(g_w, GH, &t_src, &f_src) || !canvas(g_w * HD, GH * HD, &t_hd, &f_hd)) return bad("no canvas"); g_width = g_w; return 1;
}
static const char *start(void) {                     /* NULL, or why not */
    static const int want[] = {0x2091, 4, 0x2092, 3, 0x9126, 1, 0};      /* version 4.3, core */
    PIXELFORMATDESCRIPTOR p = {sizeof p, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32}; HGLRC old, rc; HGLRC (WINAPI *create)(HDC, HGLRC, const int *); GLuint vao; GLint i, n = 0, s3tc = 0; char *q; int f;
    dc = GetDC(win); f = ChoosePixelFormat(dc, &p); if (!f || !SetPixelFormat(dc, f, &p) || !(old = wglCreateContext(dc))) return "no OpenGL for this window"; wglMakeCurrent(dc, old);
    create = (void *)wglGetProcAddress("wglCreateContextAttribsARB"); rc = create ? create(dc, NULL, want) : NULL; if (!rc) { wglMakeCurrent(NULL, NULL); wglDeleteContext(old); return "the graphics driver has no OpenGL 4.3"; }
    wglMakeCurrent(dc, rc); wglDeleteContext(old);
#define X(r, n, a) if (!(gl##n = (void *)wglGetProcAddress("gl" #n))) return "the graphics driver lacks gl" #n;
    GLFUNCS
#undef X
    swap_interval = (void *)wglGetProcAddress("wglSwapIntervalEXT");
    glGetIntegerv(0x821D /* GL_NUM_EXTENSIONS */, &n); for (i = 0; i < n; i++) if (!strcmp((const char *)glGetStringi(GL_EXTENSIONS, i), "GL_EXT_texture_compression_s3tc")) s3tc = 1; if (!s3tc) return "the graphics driver cannot read the HD pictures (S3TC)";
    strncpy(g_now, (const char *)glGetString(GL_RENDERER), sizeof g_now - 1); if ((q = strchr(g_now, '/'))) *q = 0;
    glGenVertexArrays(1, &vao); glBindVertexArray(vao); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glDisable(GL_DITHER); glDisable(GL_DEPTH_TEST); t_pal = texture(256, 1, GL_RGBA8);
    if (!(p_pal = program(vs_full, ps_pal)) || !(p_hd = program(vs_full, ps_hd)) || !(p_out = program(vs_full, ps_out))) return "a shader failed, see ledwars.log"; return NULL;
}
static int init(HWND w) {
    const char *why; win = w; if (!(why = start())) { g_ready = 1; LOG("video: OpenGL %s ready on %s", (const char *)glGetString(GL_VERSION), g_now); return 1; } bad(why);
    if (!g_test) { char s[400]; sprintf(s, "This copy of the game draws with OpenGL, and that does not work on this PC: %s.\n\nUpdate the graphics driver, or open the launcher and build the game with Direct3D 11.", why); MessageBoxA(w, s, "L.E.D. Wars", MB_ICONERROR); } return 0;
}

/* ---- HD art ---- */
static GLuint a_page[3], a_canvas, a_fbo, a_lit, a_lfbo, a_mask, a_fog, a_film[HD_FILMS + 1], b_inst, b_cell; static int g_pages, g_failed, g_artw, g_full, g_filmw[HD_FILMS + 1], g_filmh[HD_FILMS + 1];
static int pages(int n) {                             /* colour, mask, and the 1x layer, all with the same places */
    static const GLenum f[3] = {GL_DXT5, GL_RGTC2, GL_RGBA8}; GLuint t[3]; int i, k, z; while (glGetError()); glGenTextures(3, t);
    for (i = 0; i < 3; i++) { z = i == 2 ? HD_PAGE : HD_PAGE * HX; use(0, GL_TEXTURE_2D_ARRAY, t[i]); glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, f[i], z, z, n); quality(GL_TEXTURE_2D_ARRAY, GL_NEAREST); }
    if ((k = glGetError())) { LOG("hd art: no memory for %d pages (%x)", n, k); glDeleteTextures(3, t); return 0; }
    for (i = 0; i < 3; i++) { z = i == 2 ? HD_PAGE : HD_PAGE * HX; if (g_pages) glCopyImageSubData(a_page[i], GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, t[i], GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, z, z, g_pages); if (a_page[i]) glDeleteTextures(1, &a_page[i]); a_page[i] = t[i]; }
    g_pages = n; return 1;
}
static int load(int i) {
    HdImg *g = &hd_img[i]; HdEnt *e = &hd_ent[i]; int w = HD_BC(e->w), h = HD_BC(e->h); if (g->page >= 0) return 1; if (!hd_place(g, e->w, e->h, g_pages, pages)) { g->page = -1; return 0; }
    use(0, GL_TEXTURE_2D_ARRAY, a_page[0]); glCompressedTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, g->x * HX, g->y * HX, g->page, w, h, 1, GL_DXT5, w * h, hd_file + e->col);
    if (e->mask) { use(0, GL_TEXTURE_2D_ARRAY, a_page[1]); glCompressedTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, g->x * HX, g->y * HX, g->page, w, h, 1, GL_RGTC2, w * h, hd_file + e->mask); }
    if (g->has) { use(0, GL_TEXTURE_2D_ARRAY, a_page[2]); glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, g->x, g->y, g->page, e->w, e->h, 1, GL_RGBA, GL_UNSIGNED_BYTE, g->aux); } return 1;
}
static void film_load(int i) {
    HdFilm *f = &hd_film[i]; if (!f->used || (!f->upload && a_film[i])) return; if (f->fw != g_filmw[i] || f->fh != g_filmh[i]) drop(&a_film[i], NULL);
    if (!a_film[i]) { a_film[i] = texture(f->fw, f->fh, GL_RGBA8); g_filmw[i] = f->fw; g_filmh[i] = f->fh; } fill(a_film[i], f->fw, f->fh, GL_RGBA, f->rgba); f->upload = 0;
}
static int art_ready(void) {
    double t = now_ms(); if (g_failed) return 0;
    if (!p_art) { if (!(p_art = program(vs_art, ps_art)) || !(p_film = program(vs_art, ps_film)) || !(p_over = program(vs_cell, ps_over)) || !(p_mod = program(vs_full, ps_modern))) { g_failed = 1; return 0; } glGenBuffers(1, &b_inst); glGenBuffers(1, &b_cell); LOG("hd art: graphics ready in %.0f ms", now_ms() - t); }
    if (g_artw != g_w) { g_artw = 0; drop(&a_canvas, &a_fbo); drop(&a_lit, &a_lfbo); drop(&a_mask, NULL); drop(&a_fog, NULL); a_mask = texture(g_w, GH, GL_R8UI); a_fog = texture(g_w, GH, GL_R8); if (!canvas(g_w * HX, GH * HX, &a_canvas, &a_fbo) || !canvas(g_w * HX, GH * HX, &a_lit, &a_lfbo)) { g_failed = 1; return bad("no canvas for the HD art"); } g_artw = g_w; g_full = 1; }
    return 1;
}
static void art_program(GLuint p, int base) { glUseProgram(p); glUniform2f(0, (float)g_w, GH); { float k[4] = {hd_gain[0], hd_gain[1], hd_gain[2], HD_LOOK}; glUniform4fv(2, 1, k); } glUniform1i(5, HX); if (p == p_art || p == p_film) glUniform1ui(1, base); if (p == p_mod) glUniform1ui(4, hd_n); }
static GLuint art(void) {
    static HdInst inst[HD_MAXOP + 1 + HD_LIGHTS]; static u32 cells[GWMAX * GH / HD_CELL / HD_CELL]; int i, a, n = 0, all; if (!art_ready() || !hd_load_all(load)) return 0; if (!g_pages && !pages(1)) { g_failed = 1; return 0; } for (i = 0; i <= HD_FILMS; i++) film_load(i);
    all = hd_instances(inst); glBindBuffer(GL_SHADER_STORAGE_BUFFER, b_inst); glBufferData(GL_SHADER_STORAGE_BUFFER, all * sizeof *inst, inst, GL_STREAM_DRAW); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, b_inst);
    if (hd_left || g_full) fill(a_mask, g_w, GH, GL_RED_INTEGER, hd_mask); g_full = hd_left > 0; for (i = 0; i < hd_n && hd_op[i].mode != O_FOG; i++); if (i < hd_n) fill(a_fog, g_w, GH, GL_RED, hd_fog);
    if ((hd_left || HD_LOOK < 0) && (n = hd_cells(cells))) { glBindBuffer(GL_SHADER_STORAGE_BUFFER, b_cell); glBufferData(GL_SHADER_STORAGE_BUFFER, n * 4, cells, GL_STREAM_DRAW); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, b_cell); }
    for (i = 0; i < 3; i++) use(2 + i, GL_TEXTURE_2D_ARRAY, a_page[i]); use(5, GL_TEXTURE_2D, t_pal); use(6, GL_TEXTURE_2D, t_src); use(7, GL_TEXTURE_2D, a_mask); use(9, GL_TEXTURE_2D, a_fog);
    glBindFramebuffer(GL_FRAMEBUFFER, a_fbo); glViewport(0, 0, g_w * HX, GH * HX); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); glEnable(GL_BLEND); glBlendFuncSeparate(GL_ONE, GL_SRC1_COLOR, GL_ONE, GL_SRC1_ALPHA_);
    for (a = 0; a < hd_n; a = i) { int f = (hd_op[a].mode & 15) == O_FILM; for (i = a + 1; i < hd_n && !f && (hd_op[i].mode & 15) != O_FILM; i++); if (f && !a_film[hd_op[a].img]) continue; if (f) use(8, GL_TEXTURE_2D, a_film[hd_op[a].img]); art_program(f ? p_film : p_art, a); glDrawArraysInstanced(GL_TRIANGLES, 0, 6, i - a); }
    if (n) { glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); art_program(p_over, 0); glDrawArraysInstanced(GL_TRIANGLES, 0, 6, n); }
    glDisable(GL_BLEND); if (HD_LOOK <= 0 || !playing()) return a_canvas;
    glBindFramebuffer(GL_FRAMEBUFFER, a_lfbo); use(8, GL_TEXTURE_2D, a_canvas); art_program(p_mod, 0); glUniform1f(3, 1); glDrawArrays(GL_TRIANGLES, 0, 3); return a_lit;
}

/* ---- the frame ---- */
static void pass(GLuint to, GLuint prog, GLuint from, int x, int y, int w, int h, const float *k, float flip) {
    glBindFramebuffer(GL_FRAMEBUFFER, to); glViewport(x, y, w, h); glUseProgram(prog); glUniform1f(3, flip); if (prog != p_pal) { glUniform4fv(0, 1, k); glUniform4fv(1, 1, k + 4); use(2, GL_TEXTURE_2D, from); if (prog == p_out) glUniform1f(4, g_set[S_FILTER] >= 3 ? g_set[S_SHARP] / 100.f : 0); } glDrawArrays(GL_TRIANGLES, 0, 3);
}
static GLuint g_art;                                 /* the HD art picture in the window, if the last one was */
static GLuint picture(const u8 *px, const u32 *pal, int again, float *k) {     /* the finished frame in full colour, enlarged when HD is on */
    int f = g_set[S_FILTER]; float q[8] = {g_set[S_BRIGHTNESS] / 100.f, g_set[S_CONTRAST] / 100.f, g_set[S_COLOUR] / 100.f, g_set[S_SCANLINES] / 100.f * .7f, (float)f, (float)g_w, GH, (float)HX}; GLuint a; memcpy(k, q, sizeof q);
    if (again && f == 4 && g_art) return g_art; fill(t_img, g_w, GH, GL_RED_INTEGER, px); fill(t_pal, 256, 1, GL_RGBA, pal); use(1, GL_TEXTURE_2D, t_pal); use(0, GL_TEXTURE_2D, t_img);
    pass(f_src, p_pal, 0, 0, 0, g_w, GH, k, 1);
    if (f == 4) { if (hd_compose(px, pal) && (a = art())) return a; k[4] = 3; }     /* HD art, or the filter where there is none */
    if (f < 3) return t_src; pass(f_hd, p_hd, t_src, 0, 0, g_w * HD, GH * HD, k, 1); return t_hd;
}
static void draw(const u8 *px, const u32 *pal) {
    static void *ahead[2]; static int turn; static int sync = -1; float k[8]; int x0 = 0, y0 = 0, x1 = g_w, y1 = GH, v = vsync_on(); RECT r; GLuint p; if (!g_ready || !sized()) return;
    p = picture(px, pal, 0, k); g_art = p != t_src && p != t_hd ? p : 0; GetClientRect(win, &r); to_client(&x0, &y0); to_client(&x1, &y1);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, r.right, r.bottom); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); pass(0, p_out, p, x0, r.bottom - y1, x1 - x0, y1 - y0, k, -1);
    if (v != sync && swap_interval) swap_interval(sync = v); glFlush(); frame_wait(); SwapBuffers(dc); frame_shown();
    ahead[turn] = glFenceSync(0x9117 /* GL_SYNC_GPU_COMMANDS_COMPLETE */, 0); turn ^= 1;       /* the card is never more than two pictures behind: without this the driver lets them pile up and then stops for several */
    if (ahead[turn]) { glClientWaitSync(ahead[turn], 1, 100000000ull); glDeleteSync(ahead[turn]); ahead[turn] = NULL; }
}
static void shot(const char *path, const u8 *px, const u32 *pal, int w, int h) {
    float k[8]; GLuint t, f, p; u8 *b; if (!g_ready || !sized()) return; p = picture(px, pal, 1, k); if (!canvas(w, h, &t, &f) || !(b = malloc((size_t)w * h * 4))) { drop(&t, &f); return; }
    pass(f, p_out, p, 0, 0, w, h, k, 1); glPixelStorei(0x0D05 /* GL_PACK_ALIGNMENT */, 1); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, b); shot_write(path, b, w * 4, w, h); free(b); drop(&t, &f);
    if (g_set[S_FILTER] == 4) LOG("hd art: %s: %d calls, %.1f%% of the picture from the pack, %.2f ms processor, %d pages", path, hd_n, hd_n ? 100 - 100. * hd_left / (g_w * GH) : 0, hd_cpu, g_pages);
}
static int adapters(void) { return -1; }             /* Windows gives OpenGL the card that drives the monitor */
static const char *card(int i) { (void)i; return "-"; }
static const char *current(void) { return g_now; }
const Video video_opengl = {"opengl", init, draw, shot, adapters, card, current};
