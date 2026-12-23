#pragma once
// Native PBGRA rasterizer sharing the same triangle stream as the D3D backend.
struct Surface{
 HWND win;int w,h;vector<UINT> screen;vector<Vertex> batch;BITMAPINFO bmi{};
 float noiseTable[65536];
 struct Packet {int start,n,mode;Tex* tex;};
 vector<Vertex> stream;vector<Packet> commands;
 struct Lane{Surface* owner;int index;HANDLE thread,start,done;};
 static constexpr int lanes=4;
 Lane work[lanes-1]{};bool finish=false;
 void paintRows(int index){
   size_t budget=0;
   for(auto &r:commands)for(int i=r.start;i<r.start+r.n;i+=3)
      triangle(stream[i],stream[i+1],stream[i+2],r.tex,r.mode,index,budget);
 }
 static DWORD WINAPI worker(LPVOID ctx){
    auto& l=*(Lane*)ctx;
    for(;;){WaitForSingleObject(l.start,INFINITE);if(l.owner->finish)return 0;
      l.owner->paintRows(l.index);SetEvent(l.done);}
 }
 void submit(UINT count,Tex*tex,int mode){
    if(stream.size()+count>65536)dispatch();
    commands.push_back({int(stream.size()),int(count),mode,tex});
    stream.insert(stream.end(),batch.begin(),batch.begin()+count);
 }
 void dispatch(){
    if(commands.empty())return;
    for(auto&l:work)if(l.thread)SetEvent(l.start);
    paintRows(0);
    for(auto&l:work)if(l.thread)WaitForSingleObject(l.done,INFINITE);else paintRows(l.index);
    commands.clear();stream.clear();
 }
 ~Surface(){finish=true;for(auto&l:work){
    if(l.thread){SetEvent(l.start);WaitForSingleObject(l.thread,INFINITE);CloseHandle(l.thread);}
    if(l.start)CloseHandle(l.start);if(l.done)CloseHandle(l.done);
 }}
 Surface(HWND window,int W,int H):win(window),w(W),h(H),screen(w*h),batch(2048){
 UINT seed=631;for(auto&f:noiseTable){seed=seed*1664525u+1013904223;f=float(seed/4294967296.0);}
 auto&b=bmi.bmiHeader;b.biSize=sizeof b;b.biPlanes=1;b.biBitCount=32;b.biWidth=w;b.biHeight=-h;
 stream.reserve(8192);commands.reserve(32);
 int idx=0;for(auto&l:work){l.index=++idx;l.owner=this;
   l.start=CreateEvent(nullptr,FALSE,FALSE,nullptr);l.done=CreateEvent(nullptr,FALSE,FALSE,nullptr);
   if(l.start&&l.done)l.thread=CreateThread(nullptr,0,worker,&l,0,nullptr);
 }
 }
 static inline int sat(float a){return min(255,max(0,int(a)));}
 static inline unsigned mul(unsigned a,unsigned b){return ((((a&0xff00ff)*b)>>8)&0xff00ff)|((((a>>8&0xff00ff)*b))&0xff00ff00);}
 static inline UINT linear(UINT a,UINT b,int v){
 UINT rb=a&0xff00ff,ag=(a>>8)&0xff00ff;
 return ((rb+((((b&0xff00ff)-rb)*v)>>8))&0xff00ff)|(((ag+(((((b>>8)&0xff00ff)-ag)*v)>>8))&0xff00ff)<<8);
 }
 static inline UINT sample(Tex*tex,float u,float v){
 float x=clamp(u*tex->sw-.5f,0.f,tex->sw-1.f),y=clamp(v*tex->sh-.5f,0.f,tex->sh-1.f);
 int X=int(x),Y=int(y),a=int((x-X)*256),b=int((y-Y)*256);
 const UINT*p=tex->pixels.data()+Y*tex->sw+X,*q=p+(Y+1<tex->sh?tex->sw:0);int r=X+1<tex->sw;
 #if defined(__SSE2__)
 if(r && q!=p){
   const auto zero=_mm_setzero_si128();
   auto row=[&](const UINT* ptr){return _mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(ptr)),zero);};
   auto left=_mm_unpacklo_epi64(row(p),row(q)),right=_mm_unpackhi_epi64(row(p),row(q));
   auto both=_mm_srli_epi16(_mm_add_epi16(_mm_slli_epi16(left,8),_mm_mullo_epi16(_mm_sub_epi16(right,left),_mm_set1_epi16(a))),8);
   auto bottom=_mm_srli_si128(both,8);
   auto result=_mm_srli_epi16(_mm_add_epi16(_mm_slli_epi16(both,8),_mm_mullo_epi16(_mm_sub_epi16(bottom,both),_mm_set1_epi16(b))),8);
   return _mm_cvtsi128_si32(_mm_packus_epi16(result,zero));
 }
#endif
 return linear(linear(p[0],p[r],a),linear(q[0],q[r],a),b);
 }
 inline float noise(float x,float y){
 float xx=floorf(x),yy=floorf(y);x-=xx;y-=yy;x=x*x*(3-2*x);y=y*y*(3-2*y);
 unsigned i=(int(xx)+256*int(yy))&65535;float a=noiseTable[i],b=noiseTable[(i+256)&65535];
 return (a+x*(noiseTable[(i+1)&65535]-a))*(1-y)+(b+x*(noiseTable[(i+257)&65535]-b))*y;
 }
 inline UINT flame(float a,float b,float t){
 float h=1-b,x=a*180,y=b*111;
 float u=x+h*(7*sinf(6*h-4.3f*t)+6*sinf(7*h+3.1f*t))+22*(noise(x*.036f,y*.025f+t*2.9f)-.5f);
 float n=.48f*noise(u*.081f,y*.023f+t*3.1f)+.33f*noise(u*.132f,y*.046f+t*5.3f)+.19f*noise(u*.248f,y*.078f+t*7.2f);
 float d=(x-89)/87,heat=(n+.015f-h*.68f-d*d*.35f+.064f*sinf(t*5.1f+u*.19f))*5;
 int opacity=sat(min(236.f,heat*277)*min({1.f,y*y/430,x/9,(180-x)/9,(111-y)/6}));
 return mul(0xffff0000u|(sat(min(246.f,46+heat*103))<<8)|sat(heat*83-86),opacity+1);
 }
 inline static UINT pack(C c){return 0xff000000u|(sat(c.r*255)<<16)|(sat(c.g*255)<<8)|sat(c.b*255);}
 // Each edge uses a half-open interval at pixel centers to avoid seams between triangles.
 void triangle(Vertex a,Vertex b,Vertex c,Tex*t,int mode,int lane,size_t &budget){
 for(auto*v:{&a,&b,&c}){v->p.x=(v->p.x+1)*(.5f*w);v->p.y=(1-v->p.y)*(.5f*h);
 if(!isfinite(v->p.x)||!isfinite(v->p.y)||abs(v->p.x)>1e6||abs(v->p.y)>1e6)return;}
 Pt A=a.p,B=b.p,D=c.p;
 float x1=B.x-A.x,x2=D.x-A.x,y1=B.y-A.y,y2=D.y-A.y,area=x1*y2-x2*y1;
 if(abs(area)<1e-6f)return;
 float dx=y2/area,dy=-y1/area;
 C f=a.fx;int k=int(f.r);if((k==1||k==7)&&!t)return;
 int top=max(0,int(ceilf(min({A.y,B.y,D.y})-.5f))),bottom=min(h,int(ceilf(max({A.y,B.y,D.y})-.5f)));
 auto base=pack(a.col);int op=sat(a.col.a*255);bool grad=k==0&&(a.col.r!=c.col.r||a.col.g!=c.col.g||a.col.b!=c.col.b||a.col.r!=b.col.r||a.col.g!=b.col.g||a.col.b!=b.col.b);
 auto advance=[&](float a,float b,float c){return dx*(b-a)+dy*(c-a);};
 float du=advance(a.uv.x,b.uv.x,c.uv.x),dv=advance(a.uv.y,b.uv.y,c.uv.y),dr=advance(a.q.x,b.q.x,c.q.x),ds=advance(a.q.y,b.q.y,c.q.y);
 for(int j=top+((lane-top)&(lanes-1));j<bottom;j+=lanes){
 float y=j+.5f,l=float(w),r=0;
 auto edge=[&](Pt u,Pt v){if((u.y<=y)!=(v.y<=y)){float x=u.x+(y-u.y)*(v.x-u.x)/(v.y-u.y);l=min(l,x);r=max(r,x);}};
 edge(A,B);edge(B,D);edge(D,A);
 int start=max(0,int(ceilf(l-.5f))),stop=min(w,int(ceilf(r-.5f)));
 if(stop<=start)continue;
 if((budget+=stop-start)>size_t(w)*h*12/lanes)return;
 float px=start+.5f-A.x,py=y-A.y,p=(px*y2-x2*py)/area,q=(x1*py-px*y1)/area;
 auto at=[&](float a,float b,float c){return a+p*(b-a)+q*(c-a);};
 float u=at(a.uv.x,b.uv.x,c.uv.x),v=at(a.uv.y,b.uv.y,c.uv.y),s=at(a.q.x,b.q.x,c.q.x),z=at(a.q.y,b.q.y,c.q.y);
 if(k==1&&f.a==0&&op==255&&!mode){
 UINT* row=screen.data()+j*w;
 for(int i=start;i<stop;i++,u+=du,v+=dv){
   UINT color=sample(t,u,v);
   if(color)row[i]=(color>>24)==255?color:color+mul(row[i],256-(color>>24));
 }
 continue;
 }
 for(int i=start;i<stop;i++,u+=du,v+=dv,s+=dr,z+=ds,p+=dx,q+=dy){
 UINT src=base;int alpha=op;
 if(k==1||k==7){
 if(f.a!=0&&(((s-f.g)*(s-f.g)+(z-f.b)*(z-f.b)<f.a*f.a)==(f.a>0)))continue;
 src=sample(t,u,v);if(!src)continue;
 if(k==7){float m=max(0.f,s-.59f)*f.g,n=max(0.f,.25f-s)*.36f;alpha=src>>24;src=pack({m+.08f*n,m*.38f+.51f*n,m*.06f+n});}
 }else if(k==6)src=flame(s,z,f.g);
 else if(k==4){float X=abs(s-.5f)*f.g-.5f*f.g+f.a,Y=abs(z-.5f)*f.b-.5f*f.b+f.a;if(X>0&&Y>0&&X*X+Y*Y>f.a*f.a)continue;}
 else if(k==2||k==3||k==5){
 float X=2*s-1,Y=2*z-1,d=X*X+Y*Y;if(k!=5&&d>=1)continue;
 if(k==3){float v=1-sqrtf(d);alpha=int(op*v*(.24f+.76f*v));}
 if(k==5){float a1=min(1.f,sqrtf(d)),b1=1-a1;src=pack({a.col.r*b1+f.g*a1,a.col.g*b1+f.b*a1,a.col.b*b1+f.a*a1});}
 }else if(grad)src=pack({at(a.col.r,b.col.r,c.col.r),at(a.col.g,b.col.g,c.col.g),at(a.col.b,b.col.b,c.col.b)});
 if(alpha<=0)continue;
 if(alpha<255)src=mul(src,alpha+1);
 UINT& dst=screen[j*w+i];
 if(mode){UINT x=dst&0xff00ff,y=dst&0xff00;
 dst=0xff000000u|(x+(((255-(x&255))*(src&255))>>8)+((((255-(x>>16))*(src>>16&255))>>8)<<16))|(y+(((255-(y>>8))*(src>>8&255))&0xff00));}
 else dst=src+mul(dst,256-(src>>24));
 }
 }}
 HWND mirror=nullptr;
 void present(){
 dispatch();
 blit(win);
 if(mirror)blit(mirror);
 }
 void blit(HWND win){
 if(!win)return; // Offline thumbnail renderer.
 HDC dc=GetDC(win);if(!dc)throw runtime_error("Не удалось получить DC");
 RECT bounds{};GetClientRect(win,&bounds);
 int rc=(bounds.right==w&&bounds.bottom==h)?
   SetDIBitsToDevice(dc,0,0,w,h,0,0,0,h,screen.data(),&bmi,DIB_RGB_COLORS):
   StretchDIBits(dc,0,0,bounds.right,bounds.bottom,0,0,w,h,screen.data(),&bmi,DIB_RGB_COLORS,SRCCOPY);
 RECT clip{};
 bool failed=(rc==0||rc==int(GDI_ERROR)) && GetClipBox(dc,&clip)!=NULLREGION;
 ReleaseDC(win,dc);
 if(!IsWindow(win))throw runtime_error("Рабочий стол пересоздан");
 if(failed)throw runtime_error("Windows не приняла кадр обоев (GDI)");
 }
};


