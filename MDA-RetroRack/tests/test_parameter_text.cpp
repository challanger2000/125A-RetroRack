#include "../src/ParameterText.hpp"
#include <cstdio>
#include <cstdlib>
#include <array>
using mda_rack::parameter_text::percent;
static void check(bool b){if(!b)std::abort();}
int main(){
    for(auto invalid:{"",".","..","12..3","45%%","12abc","junk","101%","-1","1e2","NaN","Inf","%","1% x","0.1.2","100.0001","12% %"})
        check(!percent(invalid));
    for(auto [s,v]:std::array<std::pair<std::string_view,double>,8>{{{"0",0.},{"0%",0.},{"100%",100.},{" 25 % ",25.},{".5",.5},{"1.",1.},{"66.67%",66.67},{"6.25",6.25}}}){
        auto x=percent(s);check(x&&*x==v);
    }
    std::puts("Parameter percentage parser 17 invalid and 8 valid cases PASS");
}
