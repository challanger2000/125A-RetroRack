#include "ParameterDomain.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
int main(){
    const std::array<ParameterDomain,3> domains{{{2,ParameterKind::continuous,-12,12,0,.1f,0},{4,ParameterKind::choice,0,7,2,1,8},{7,ParameterKind::trigger,0,1,0,0,0}}};
    ParameterSchema schema(domains);check(schema.valid(),"schema");
    check(domains[0].fromNormalized(0)==-12 && domains[0].fromNormalized(.5)==0 && domains[0].fromNormalized(1)==12,"continuous endpoints");
    check(domains[0].fromNormalized(.125)==-9&&domains[0].toNormalized(-9)==.125,"continuous mapping");
    for(int i=0;i<8;++i){auto n=domains[1].toNormalized(static_cast<float>(i));check(n&&domains[1].fromNormalized(*n)==static_cast<float>(i),"all choice indices");}
    check(domains[1].fromNormalized(.5)==4&&domains[1].fromNormalized(.25)==2&&!domains[1].accepts(1.5f),"choice mapping and rejection");
    check(!domains[2].fromNormalized(1)&&!domains[2].accepts(0),"trigger not persistent");
    check(!domains[0].fromNormalized(-1)&&!domains[0].fromNormalized(2)&&!domains[0].fromNormalized(std::numeric_limits<double>::quiet_NaN()),"normalized invalid");
    const std::array<ParameterState,1> sparse{{{2,1.234567f}}};std::vector<ParameterState> resolved;
    check(schema.resolvePreset(sparse,resolved)&&schema.acceptsState(resolved)&&resolved.size()==2&&resolved[0].value==1.234567f&&resolved[1].value==2,"exact sparse values and defaults");
    const auto before=resolved;const std::array<ParameterState,1> trigger{{{7,1}}};
    check(!schema.resolvePreset(trigger,resolved)&&resolved==before,"trigger rollback");
    const std::array<ParameterState,2> duplicate{{{2,1},{2,2}}};check(!schema.resolvePreset(duplicate,resolved)&&resolved==before,"duplicate rollback");
    const std::array<ParameterState,1> invalid{{{4,8}}};check(!schema.resolvePreset(invalid,resolved)&&resolved==before,"invalid enum rollback");
    check(!schema.acceptsState(sparse),"complete state required");
    auto badDomains=domains;badDomains[1].key=2;check(!ParameterSchema(badDomains).valid(),"duplicate schema key");
    std::puts("parameter domains, exact sparse presets, normalized mapping, trigger exclusion and rollback PASS");
}
