#include "../src/RackSplitterDSP.hpp"
#include <algorithm>
#include <cstdint>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <source_location>
using D=rack_splitter_dsp::Splitter;
static void check(bool b,std::source_location loc=std::source_location::current()){if(!b){std::fprintf(stderr,"SPLITTER_MODE_FAIL line=%u\n",loc.line());std::abort();}}
int main(){
    constexpr std::array<float,3> values{.15f,.5f,.85f};
    // Rows: frequency mode; columns: level mode. Derived independently
    // from the original full resume mapping (including low/below inversion).
    constexpr float polarity[3][3]={{-1,1,1},{1,-1,-1},{1,-1,-1}};
    constexpr float offset[3][3]={{1,0,0},{-1,0,0},{-1,0,0}};
    unsigned cases=0,fail=0;uint64_t frames=0;double worst=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(unsigned from=0;from<9;++from)for(unsigned to=0;to<9;++to)for(bool reverse:{false,true}){
        D d(rate),ref(rate);
        auto configure=[&](D& x,unsigned mode,bool rev){x.setParameter(rev?4:2,values[rev?mode%3:mode/3]);x.setParameter(rev?2:4,values[rev?mode/3:mode%3]);};
        configure(d,from,reverse);configure(ref,from,reverse);ref.resume();
        std::array<float,512> l{},r{},a{},b{},x{},y{};
        for(unsigned i=0;i<l.size();++i){l[i]=float(int(i%17)-8)/16.f;r[i]=float(int(i%23)-11)/32.f;}
        const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()},* expected[]{x.data(),y.data()};
        d.processReplacing(in,out,int(l.size()));ref.processReplacing(in,expected,int(l.size()));
        bool pass=a==x&&b==y;
        configure(d,to,!reverse);configure(ref,to,!reverse);ref.resume();
        pass&=d.pp==polarity[to/3][to%3]&&d.ll==offset[to/3][to%3];
        for(unsigned q=0;q<8;++q){
            // Vary threshold and frequency after the mode transition too.
            if(q==2||q==5){const float v=q==2?.25f:.75f;d.setParameter(1,v);ref.setParameter(1,v);ref.resume();d.setParameter(3,1-v);ref.setParameter(3,1-v);ref.resume();}
            d.processReplacing(in,out,int(l.size()));ref.processReplacing(in,expected,int(l.size()));
            for(unsigned i=0;i<l.size();++i){check(std::isfinite(a[i])&&std::isfinite(b[i]));worst=std::max({worst,std::abs(double(a[i])-x[i]),std::abs(double(b[i])-y[i])});pass&=a[i]==x[i]&&b[i]==y[i];++frames;}
        }
        ++cases;fail+=!pass;
    }
    std::printf("SPLITTER_MODES cases=%u stereo_frames=%llu fail=%u max_error=%.9g\n",cases,(unsigned long long)frames,fail,worst);return fail?1:0;
}
