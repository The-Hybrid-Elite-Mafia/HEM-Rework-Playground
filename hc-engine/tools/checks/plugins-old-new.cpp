// every plug-in: every control at 4 places from the start; 40 random settings; both mid-play. prints id|name|hash|tailhash
#include "Registry.hpp"
#include <cstdio>
#include <cstring>
#include <random>
using namespace hem::pg;using V=std::vector<float>;const int N=48000*4;
static uint64_t h(const V&a,const V&b,int from){uint64_t x=1469598103934665603ull;for(auto*v:{&a,&b})for(size_t i=from;i<v->size();i++){uint32_t u;float f=(*v)[i];memcpy(&u,&f,4);x=(x^u)*1099511628211ull;}return x;}
int main(){V l(N),r(N);std::mt19937 g(5);std::uniform_real_distribution<float>u(-1,1);for(int i=0;i<N;i++){double t=i/48000.,b=fmod(t,.5);float k=.6*sin(6.2832*55*t)*exp(-b*6);l[i]=k+.2*sin(6.2832*440*t)+.2*u(g)*exp(-fmod(t,.125)*50);r[i]=k+.2*sin(6.2832*660*t)+.2*u(g)*exp(-fmod(t,.125)*50);}
 std::atomic<float> bpm{120};
 for(auto*info:PluginRegistry::all()){auto go=[&](std::string n,std::vector<ParamValue> a,std::vector<ParamValue> b){auto p=PluginRegistry::create(info->id);p->setTempoSource(&bpm);for(auto&v:a)p->setParameter(v.id,v.value);p->prepare(48000,512);V x=l,y=r;for(int s=0;s<N;s+=512){if(s>=48000&&!b.empty()){for(auto&v:b)p->setParameter(v.id,v.value);b.clear();}p->processStereo(&x[s],&y[s],std::min(512,N-s));}printf("%s|%s|%016llx|%016llx\n",info->id,n.c_str(),(unsigned long long)h(x,y,0),(unsigned long long)h(x,y,4096));};
  go("zero",{},{});auto pr=PluginRegistry::create(info->id);std::mt19937 q(9);
  for(auto&p:pr->parameters().all()){if(p->id()=="bypass")continue;for(float f:{0.f,.25f,.75f,1.f}){float v=p->spec().range.valueFrom01(f);if(fabs(v-p->spec().defaultValue)<1e-3*(1+fabs(v)))continue;go(p->id()+"="+std::to_string(v),{{p->id(),v}},{});}}
  for(int k=0;k<24;k++){std::vector<ParamValue>a,b;for(auto&p:pr->parameters().all())if(p->id()!="bypass"){a.push_back({p->id(),p->spec().range.valueFrom01(q()%1001/1000.f)});b.push_back({p->id(),p->spec().range.valueFrom01(q()%1001/1000.f)});}go("random"+std::to_string(k),a,{});go("random-turned"+std::to_string(k),a,b);}
 }}
