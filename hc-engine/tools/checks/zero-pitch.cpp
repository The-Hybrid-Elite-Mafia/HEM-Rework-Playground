#include "Registry.hpp"
#include "hem/pg/Biquad.hpp"
#include <cstdio>
#include <cmath>
#include <fstream>
#include <functional>
#include <string>
#include <vector>
using namespace hem::pg;using V=std::vector<float>;const double fs=48000;struct S{V l,r;};
S sine(double hz,double a,double sec){S s;int n=sec*fs;for(int i=0;i<n;i++){float v=a*sin(2*M_PI*hz*i/fs);s.l.push_back(v);s.r.push_back(v);}return s;}
S file(const char*f,double sec){std::ifstream i(f,std::ios::binary);int n=sec*fs;V v(2*n);i.seekg(8*(int)(3*fs));i.read((char*)v.data(),8*n);S s;float pk=0;for(float x:v)pk=std::max(pk,std::fabs(x));for(int k=0;k<n;k++){s.l.push_back(v[2*k]/pk*.7f);s.r.push_back(v[2*k+1]/pk*.7f);}return s;}
S bass(double sec){S s;int n=sec*fs;double p=0;const double nt[4]={55,65.4,49,73.4};for(int i=0;i<n;i++){double t=i/fs,q=fmod(t,1);p+=nt[(int)t%4]/fs;double v=0;for(int h=1;h<7;h++)v+=sin(2*M_PI*h*p)/h;v*=.25*std::min(1.,q*200)*std::min(1.,(1-q)*200);s.l.push_back(v);s.r.push_back(v);}return s;}
typedef std::function<void(Plugin&,double)> Ctl;
S run(const char*id,const S&in,Ctl c,int bs=256){auto p=PluginRegistry::create(id);p->prepare(fs,bs);S o=in;for(size_t s=0;s<in.l.size();s+=bs){c(*p,s/fs);p->processStereo(&o.l[s],&o.r[s],std::min<size_t>(bs,in.l.size()-s));}return o;}
// 3-band-limited level difference out/in in 20 ms windows, worst dip and bump over [a,b]
void level(const S&in,const S&o,double a,double b,double&dip,double&bump){dip=0;bump=0;int w=.1*fs;for(size_t i=a*fs;i+w<b*fs&&i+w<in.l.size();i+=w/8){double x=0,y=0;for(int k=0;k<w;k++){x+=in.l[i+k]*in.l[i+k];y+=o.l[i+k]*o.l[i+k];}if(x<1e-6*w)continue;double d=10*log10((y+1e-20)/x);dip=std::min(dip,d);bump=std::max(bump,d);}}
// click: energy the residual after a steep high-pass gains over what the same signal has elsewhere
double where=0;double hf(const S&o,double a,double b,double hz){auto c=BiquadCoeffs::highPass(fs,hz,.7071);BiquadState s[4];double m=0;for(size_t i=(size_t)std::max(0.,(a-.3)*fs);i<b*fs&&i<o.l.size();i++){float y=o.l[i];for(auto&q:s)y=q.process(c,y);if(i>=a*fs&&std::fabs(y)>m){m=std::fabs(y);where=i/fs;}}return 20*log10(m+1e-12);}

int main(){for(std::string id:{"elite-multiband"})for(double hz:{30.,40.,60.,100.,150.,250.,500.,1000.,3500.}){auto g=sine(hz,.5,11);const double T=2*M_PI*hz/fs;
 for(int out=0;out<2;out++){auto o=run(id.c_str(),g,[&](Plugin&p,double t){p.setParameter("low_gain",out?(t<1?.1f:0):(t>=1?.1f:0));});
 int w=std::round(fs/hz*std::ceil(hz*.05));double prev=0,mx=0;bool f=true;double tl=0;for(size_t i=.8*fs;i+w<9*fs;i+=w/4){double s=0,c=0;for(int k=0;k<w;k++){s+=o.l[i+k]*sin(T*(i+k));c+=o.l[i+k]*cos(T*(i+k));}double ph=atan2(c,s);if(!f){double d=remainder(ph-prev,2*M_PI);double cents=1200*log2(1+d/(w/4)/T);if(fabs(cents)>fabs(mx))mx=cents;if(fabs(cents)>5)tl+=w/4/fs;}f=false;prev=ph;}
 auto b=run(id.c_str(),g,[&](Plugin&p,double t){p.setParameter("low_gain",t>=1?6.f:0);});double arr=0;for(size_t i=fs;i+w<11*fs;i+=480){double e=0;for(int k=0;k<w;k++)e+=b.l[i+k]*b.l[i+k];double d=10*log10(e/w/.125);if(d<4.5&&hz<130)arr=i/fs-1;}
 printf("%4.0f Hz %s: bends at most %+.0f cents, over 5 cents for %.2f s; LOW GAIN +6 is there after %.2f s\n",hz,out?"out":"in ",mx,tl,arr);}}}
