Texture2D pic:register(t0);
SamplerState samp:register(s0);
struct V {float4 pos:SV_POSITION; float4 uv:TEXCOORD0; float4 col:COLOR0; float4 fx:TEXCOORD1;};
V vs(float2 p:POSITION,float4 u:TEXCOORD0,float4 c:COLOR0,float4 f:TEXCOORD1){
 V o;o.pos=float4(p,0,1);o.uv=u;o.col=c;o.fx=f;return o;
}
float hash(float2 p){float3 s=frac(float3(p.xyx)*float3(.1031,.103,.0973));s+=dot(s,s.yzx+33.33);return frac((s.x+s.y)*s.z);}
float noise(float2 p){
 float2 a=floor(p),u=frac(p);u=u*u*(3-2*u);
 return lerp(lerp(hash(a),hash(a+float2(1,0)),u.x),lerp(hash(a+float2(0,1)),hash(a+1),u.x),u.y);
}
float4 ps(V i):SV_TARGET{
 float2 q=i.uv.zw; float4 f=i.fx;float4 c=i.col;
 float d=length(q*2-1);
 if(f.x==8){
   float2 uv=(q-.5)*(f.w>0?float2(f.w,1):float2(1,-f.w))+.5;
   float2 p=clamp(uv*f.yz,.5,f.yz-.5);
   float y=pic.Sample(samp,p/float2(f.y,f.z*1.5)).r;
   int2 off=int2(int(p.x/2)*2,int(f.z)+int(p.y/2));
   float u=pic.Load(int3(off,0)).r-128./255.;
   float v=pic.Load(int3(off+int2(1,0),0)).r-128./255.;
   return float4(saturate(1.16438*(y-16./255.)+float3(1.596*v,-.392*u-.813*v,2.017*u)),1);
 }
 if(f.x==1){float4 tex=pic.Sample(samp,i.uv.xy);
 if(f.w!=0)tex*=saturate(.5+(length(q-f.yz)-abs(f.w))*sign(f.w)*80);
 return tex*c.a;}
 if(f.x==7){float a=pic.Sample(samp,i.uv.xy).a;return float4((float3(1,.38,.06)*smoothstep(.59,.98,q.x)*f.y*.42+float3(.08,.51,1)*saturate(.25-q.x)*.36)*a,0);}
 if(f.x==2)c.a*=saturate((1-d)/max(.001,fwidth(d))+.5);
 if(f.x==3)c.a*=pow(saturate(1-d),1.68);
 if(f.x==4){float2 v=abs(q-.5)*f.yz-.5*f.yz+f.w;float l=length(max(v,0))+min(max(v.x,v.y),0)-f.w;c.a*=saturate(.5-l/max(.001,fwidth(l)));}
 if(f.x==5)c.rgb=lerp(c.rgb,f.yzw,saturate(d));
 if(f.x==6){
 float t=f.y,x=q.x*180,y=q.y*111,h=1-q.y;
 float u=x+h*(7*sin(6*h-4.3*t)+6*sin(7*h+3.1*t))+22*(noise(float2(x*.036,y*.025+t*2.9))-.5);
 float n=.48*noise(float2(u*.081,y*.023+t*3.1))+.33*noise(float2(u*.132,y*.046+t*5.3))+.19*noise(float2(u*.248,y*.078+t*7.2));
 float a=(n+.015-h*.68-pow(abs((x-89)/87),2)*.35+.064*sin(t*5.1+u*.19))*5;
 c.rgb=saturate(float3(1,min(246.,46+a*103)/255,(a*83-86)/255));
 c.a*=max(0,min(.925,a*1.086))*saturate(min(min(y*y/430,h*18),min(x,180-x)/9));
 }
 c.a=saturate(c.a);return float4(c.rgb*c.a,c.a);
}
