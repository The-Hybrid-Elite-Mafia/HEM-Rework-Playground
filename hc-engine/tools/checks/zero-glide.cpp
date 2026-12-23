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
int main(int c,char**v){struct Sig{std::string n;S s;double hz;};std::vector<Sig> sg;for(double hz:{40.,60.,100.,180.,300.,1000.,3500.,4550.,8000.})sg.push_back({"sine "+std::to_string((int)hz),sine(hz,.5,11),hz});sg.push_back({"bass",bass(11),0});if(c>1)sg.push_back({"song",file(v[1],11),0});
 for(std::string id:{"elite-multiband","elite-de-ess"}){bool mb=id=="elite-multiband";const char*k=mb?"mid_gain":"range";printf("== %s\n",id.c_str());
  for(auto&g:sg){auto z=run(id.c_str(),g.s,[](Plugin&,double){});bool same=z.l==g.s.l&&z.r==g.s.r;
   // knob moves by the smallest step at 1 s, returns to zero at 4 s
   const char*kn=mb?"low_gain":"range";float tiny=.1f;auto o=run(id.c_str(),g.s,[&](Plugin&p,double t){p.setParameter(kn,t>=1&&t<4?tiny:0);});
   double d1,b1,d2,b2;level(g.s,o,.9,3.5,d1,b1);level(g.s,o,6.8,9.8,d2,b2);size_t back=0;for(size_t i=0;i<o.l.size();i++)if(o.l[i]!=g.s.l[i])back=i;size_t first=0;while(first<o.l.size()&&o.l[first]==g.s.l[first])first++;
   double wo=0,wi=0,c1=0,cl=0,base=0;{double h=g.n=="song"?17000:std::max(2500.,g.hz*2.5);if(h<20000){base=std::max(hf(g.s,.95,3.5,h),hf(g.s,6.8,9.8,h));cl=hf(o,6.8,9.8,h);wo=where;c1=hf(o,.95,3.5,h);wi=where;}}
   // plain 30 ms fade between dry and the plug-in's own split, for comparison
   auto w=run(id.c_str(),g.s,[&](Plugin&p,double){p.setParameter(kn,tiny);});S f=g.s;for(size_t i=0;i<f.l.size();i++){double m=std::min(1.,std::max(0.,(i/fs-1)/.03));f.l[i]+=m*(w.l[i]-f.l[i]);}double d3,b3;level(g.s,f,.9,1.3,d3,b3);
   printf("%-10s zero bit-exact %s | in %.2f/%+.2f dB | out %.2f/%+.2f dB | click in %.0f @%.3f out %.0f @%.3f (alone %.0f) | changed from %.3f s to %.2f s | plain fade would dip %.1f dB\n",g.n.c_str(),same?"yes":"NO",d1,b1,d2,b2,c1,wi,cl,wo,base,first/fs,back/fs,d3);}
 }}
