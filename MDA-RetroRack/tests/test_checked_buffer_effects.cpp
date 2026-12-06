#include "../src/RackCheckedBuffers.hpp"
#include "LeslieScalarOracle.hpp"
#include "ComboStereoOracle.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
#include <algorithm>
#include <type_traits>
#include <string_view>
namespace checked=rack_checked_buffer_dsp;
static void check(bool b,std::source_location l=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: failed\n",l.line());std::abort();}
}
static bool exact(float a,float b){return std::bit_cast<std::uint32_t>(a)==std::bit_cast<std::uint32_t>(b);}
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){
    const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);
}
template<class A,class B> unsigned compare(const char* name,int params,int automatedLane,float center){
    unsigned blocks=0;
    for(float rate:{44100.f,48000.f,96000.f})for(int n:{1,63,128,512})for(int scene=0;scene<3;++scene){
        A ref(rate);B tested(rate);
        std::array<float,512> l{},r{},a{},b{},x{},y{};
        // Selected safe parameter configurations include both Combo
        // channel modes and all three Leslie motor modes. Avoid falsely
        // treating an original invalid address as a required result.
        if constexpr(std::is_same_v<A,ComboStereoOracle>){
            ref.setParameter(0,float(scene)/6.9f+.01f);tested.setParameter(0,float(scene)/6.9f+.01f);
            ref.setParameter(4,scene==1?.8f:.4f);tested.setParameter(4,scene==1?.8f:.4f);
        }
        if constexpr(std::is_base_of_v<batch7_dsp::Leslie,A>){
            ref.setParameter(0,scene==0?0.f:scene==1?.33f:.66f);tested.setParameter(0,scene==0?0.f:scene==1?.33f:.66f);
        }
        if constexpr(std::is_same_v<A,batch8_dsp::TalkBox>){
            ref.setParameter(3,scene==0?.1f:scene==1?.5f:1.f);tested.setParameter(3,scene==0?.1f:scene==1?.5f:1.f);
        }
        check(automatedLane<params);
        bool stateDifference=false;
        auto inspectLeslie=[&](const char* phase,int block){
            if constexpr(std::is_base_of_v<batch7_dsp::Leslie,A>){
                if(stateDifference)return;
                auto diff=[&](const char* field,float u,float v){
                    if(!exact(u,v)){std::fprintf(stderr,"Leslie STATE %s rate=%g n=%d scene=%d block=%d %s ref=%a candidate=%a bits=%08x/%08x\n",phase,rate,n,scene,block,field,double(u),double(v),unsigned(std::bit_cast<std::uint32_t>(u)),unsigned(std::bit_cast<std::uint32_t>(v)));stateDifference=true;}
                };
                diff("hpos",float(ref.hpos),float(tested.hpos));
                diff("fbuf1",ref.fbuf1,tested.fbuf1);
                diff("fbuf2",ref.fbuf2,tested.fbuf2);
                diff("hspd",ref.hspd,tested.hspd);
                diff("lspd",ref.lspd,tested.lspd);
                diff("hphi",ref.hphi,tested.hphi);
                diff("lphi",ref.lphi,tested.lphi);
                diff("chp",ref.chp,tested.chp);
                diff("dchp",ref.dchp,tested.dchp);
                diff("clp",ref.clp,tested.clp);
                diff("dclp",ref.dclp,tested.dclp);
                diff("shp",ref.shp,tested.shp);
                diff("dshp",ref.dshp,tested.dshp);
                diff("slp",ref.slp,tested.slp);
                diff("dslp",ref.dslp,tested.dslp);
                diff("gain",ref.gain,tested.gain);
                diff("filo",ref.filo,tested.filo);
                diff("hlev",ref.hlev,tested.hlev);
                diff("hmom",ref.hmom,tested.hmom);
                diff("hwid",ref.hwid,tested.hwid);
                diff("hdep",ref.hdep,tested.hdep);
                diff("llev",ref.llev,tested.llev);
                diff("lmom",ref.lmom,tested.lmom);
                diff("lwid",ref.lwid,tested.lwid);
                diff("hset",ref.hset,tested.hset);
                diff("lset",ref.lset,tested.lset);
                for(int j=0;j<256;++j)if(!exact(ref.hbuf[j],tested.hbuf[j])){std::fprintf(stderr,"Leslie buffer index=%d\n",j);diff("hbuf",ref.hbuf[j],tested.hbuf[j]);break;}
            }
        };
        for(int block=0;block<400;++block){
            const auto v=center+.02f*std::sin(float(block)*.07f);
            ref.setParameter(automatedLane,v);tested.setParameter(automatedLane,v);
            inspectLeslie("before",block);
            for(int i=0;i<n;++i){
                const float j=float(block*n+i);
                l[i]=block%53<40?.1f*std::sin(j*.0123f):0.f;
                r[i]=block%53<40?.08f*std::cos(j*.0432f):0.f;
            }
            // Leslie's former scalar oracle restarted rotor timing at
            // every callback (F02). Compare corrected state across different
            // partitions under identical sample-time parameter edits.
            // Independent uninterrupted original fidelity remains tested in
            // test_leslie_scalar_reference and the public engagement suite.
            if constexpr(std::is_same_v<A,checked::Leslie>){
                for(int at=0;at<n;){
                    const auto count=std::min(17,n-at);
                    run(ref,l.data()+at,r.data()+at,a.data()+at,b.data()+at,count);
                    at+=count;
                }
            }else run(ref,l.data(),r.data(),a.data(),b.data(),n);
            run(tested,l.data(),r.data(),x.data(),y.data(),n);
            inspectLeslie("after",block);
            if constexpr(std::is_same_v<A,checked::Leslie>){
                check(ref.finite()&&ref.rotorRemaining==tested.rotorRemaining&&
                      ref.rotorInitialized==tested.rotorInitialized&&!stateDifference);
            }
            if(!tested.finite()){std::fprintf(stderr,"%s rate=%g n=%d scene=%d block=%d fault\n",name,rate,n,scene,block);std::abort();}
            for(int i=0;i<n;++i) {
                if(!(std::isfinite(a[i])&&std::isfinite(b[i])&&exact(a[i],x[i])&&exact(b[i],y[i]))) {
                    std::fprintf(stderr,"%s rate=%g n=%d scene=%d block=%d sample=%d ref=%a/%a candidate=%a/%a bits=%08x/%08x vs %08x/%08x\n",
                        name,rate,n,scene,block,i,double(a[i]),double(b[i]),double(x[i]),double(y[i]),
                        unsigned(std::bit_cast<std::uint32_t>(a[i])),unsigned(std::bit_cast<std::uint32_t>(b[i])),
                        unsigned(std::bit_cast<std::uint32_t>(x[i])),unsigned(std::bit_cast<std::uint32_t>(y[i])));
                    std::abort();
                }
            }
            ++blocks;
        }
        if constexpr(std::is_same_v<A,ComboStereoOracle>){
            for(int i=0;i<1024;++i)check(exact(ref.buffer[i],tested.buffer[i])&&exact(ref.buffe2[i],tested.buffe2[i]));
        }else if constexpr(std::is_base_of_v<batch7_dsp::Leslie,A>){
            for(int i=0;i<256;++i)check(exact(ref.hbuf[i],tested.hbuf[i]));
        }else{
            for(int i=0;i<1600;++i)check(exact(ref.car0[i],tested.car0[i])&&exact(ref.car1[i],tested.car1[i])&&exact(ref.buf0[i],tested.buf0[i])&&exact(ref.buf1[i],tested.buf1[i]));
        }
    }
    std::printf("%s: %u exact reference blocks and final buffer comparison PASS\n",name,blocks);
    std::fflush(stdout);
    return blocks;
}
int main(int argc,char** argv){
    if(argc>2)return 2;
    const std::string_view mode=argc==2?argv[1]:"all";
    if(mode!="all"&&mode!="combo"&&mode!="leslie"&&mode!="leslie-original"&&mode!="talkbox"&&mode!="faults")return 2;
    unsigned blocks=0;
    if(mode=="all"||mode=="combo")blocks+=compare<ComboStereoOracle,checked::Combo>("Combo",7,3,.5f);
    if(mode=="all"||mode=="leslie")blocks+=compare<checked::Leslie,checked::Leslie>("Leslie continuous clock with automation",9,5,.7f);
    if(mode=="leslie-original")blocks+=compare<batch7_dsp::Leslie,checked::Leslie>("Leslie unmodified direct exact diagnostic",9,5,.7f);
    if(mode=="all"||mode=="talkbox")blocks+=compare<batch8_dsp::TalkBox,checked::TalkBox>("TalkBox",4,0,.5f);
    if(mode!="all"&&mode!="faults")return 0;
    const auto nan=std::numeric_limits<float>::quiet_NaN(),inf=std::numeric_limits<float>::infinity();
    // Directly exercise invalid write and post-LPC frame fault, not only
    // the outer output finite oracle. A failing write retains its word.
    checked::CheckedWrites writes;float word=.25f;
    check(!writes.store(word,nan)&&word==.25f&&writes.fault);
    checked::CheckedWrites frame;const float invalidFrame[]{0.f,inf,0.f};
    check(!frame.checkFrame(invalidFrame,3)&&frame.fault);
    float l[]{nan},r[]{.1f},a[]{7.f},b[]{-7.f};
    checked::Combo combo(48000.f);run(combo,l,r,a,b,1);check(!combo.finite()&&combo.fault&&combo.buffer[0]==0.f);
    checked::Leslie leslie(48000.f);run(leslie,l,r,a,b,1);check(!leslie.finite()&&leslie.fault&&leslie.hbuf[200]==0.f);
    checked::TalkBox talk(48000.f);talk.K=1;r[0]=nan;run(talk,l,r,a,b,1);check(!talk.finite()&&talk.fault&&talk.car0[0]==0.f);
    // Preflight invalid delay address before float-to-int conversion or read.
    checked::Leslie address(96000.f);address.hdep=10000.f;l[0]=r[0]=.1f;
    run(address,l,r,a,b,1);check(address.fault&&!address.finite());
    checked::Combo cursor(48000.f);cursor.del1=-1;run(cursor,l,r,a,b,1);check(cursor.fault);
    checked::TalkBox order(48000.f);order.O=50;run(order,l,r,a,b,1);check(order.fault);
    std::printf("%u reference blocks; nonfinite writes, LPC frame and bounds checks PASS\n",blocks);
}
