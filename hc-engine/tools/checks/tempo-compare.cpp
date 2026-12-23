#include "tempo-beats.hpp"
#include <cstdio>
namespace hem::pg::oldlib{library::AudioFacts measure(const AudioBuffer&,double,const std::atomic<bool>*);}
namespace hem::pg::firstlib{library::AudioFacts measure(const AudioBuffer&,double,const std::atomic<bool>*);}
int main(int c,char**v){unsigned base=atoi(v[1]);double step=atof(v[2]);each(base,step,atoi(v[3]),4,[&](const std::string&st,double b,const AudioBuffer&a){auto m=firstlib::measure(a,SR,nullptr),o=oldlib::measure(a,SR,nullptr),n=library::measure(a,SR);printf("%s|%.0f|%.1f|%.1f|%.1f%s\n",st.c_str(),b,m.bpm,o.bpm,n.bpm,(m.keyRoot!=n.keyRoot||m.minor!=n.minor||m.lufs!=n.lufs||m.peakDb!=n.peakDb)?"|KEYDIFF":"");fflush(stdout);});}
