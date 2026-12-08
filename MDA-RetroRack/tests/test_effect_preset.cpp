#include "../src/EffectPreset.hpp"
#include <cstdlib>
#include <cstdio>
#include <limits>
using namespace mda_rack;
using namespace effect_preset;
static void check(bool b){if(!b)std::abort();}
int main(){
    unsigned good=0,bad=0;
    auto reject=[&](Fx fx,const std::vector<std::uint8_t>& bytes){
        Values sentinel;sentinel.fill(.123f);auto out=sentinel;
        check(!decode(fx,bytes,out)&&out==sentinel);++bad;
    };
    for(auto& d:effects){
        if(!count(d.type))continue;
        Values v{};for(unsigned k=0;k<v.size();++k)v[k]=float(k+1)/14.f;
        const auto bytes=encode(d.type,v);Values out{};
        check(decode(d.type,bytes,out));
        for(unsigned k=0;k<v.size();++k)check(out[k]==(lane(d.type,k)?v[k]:0.f));
        ++good;
        for(unsigned k=0;k<bytes.size();++k)reject(d.type,{bytes.begin(),bytes.begin()+k});
        auto wrong=bytes;wrong[4]=2;reject(d.type,wrong);
        wrong=bytes;wrong.push_back(0);reject(d.type,wrong);
        wrong=bytes;wrong[5]=255;reject(d.type,wrong);
        wrong=bytes;wrong[8]=0;wrong[9]=0;wrong[10]=0xc0;wrong[11]=0x7f;reject(d.type,wrong);
        for(auto& other:effects)if(other.type!=d.type)reject(other.type,bytes);
    }
    for(auto& p:factory){Values out{};check(valid(p.type,p.values)&&decode(p.type,encode(p.type,p.values),out)&&out==p.values);++good;}
    check(std::size(factory)==18&&good==52);
    std::printf("EFFECT_PRESET valid=%u invalid=%u PASS\n",good,bad);
}
