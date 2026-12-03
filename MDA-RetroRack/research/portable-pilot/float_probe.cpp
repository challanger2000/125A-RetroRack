// Research only: original RezFilter parameter mapping and recurrence.
// Copyright (c) 2008 Paul Kellett, MIT; see LICENSE-mda.txt.
#include <cmath>
#include <iostream>
#include <iomanip>
#include <limits>
#include <algorithm>
struct Result {float peak; int firstNonfinite; float end;};
Result run(float pa,float pb,bool alternate,int n){
    const float q=.99f*(float)std::pow(1.f,.3f),g=.5f;
    float b0=0,b1=0,peak=0;
    for(int k=0;k<n;++k){
        float p=alternate&&(k&1)?pb:pa;
        float i=1.5f*p*p-.15f;
        i=std::clamp(i,0.f,.99f+.3f);
        float a=k==0?.001f:0.f;
        float t=q+q*(1.0f+i*(1.0f+1.1f*i));
        b0+=i*(g*a-b0+t*(b0-b1));
        b1+=i*(b0-b1);
        if(!std::isfinite(b0)||!std::isfinite(b1))return {peak,k+1,b1};
        peak=std::max(peak,std::abs(b1));
    }
    return {peak,0,b1};
}
int main(){
    auto p=[](float i){return std::sqrt((i+.15f)/1.5f);};
    std::cout<<std::setprecision(9)<<"normalized controls "<<p(.5f)<<", "<<p(1.f)<<", "<<p(1.287f)<<'\n';
    for(auto r:{run(p(.5f),0,false,4000),run(p(1.f),0,false,4000),run(p(.5f),p(1.f),true,4000),run(p(1.287f),0,false,4000)})
        std::cout<<"peak="<<r.peak<<" first_nonfinite="<<r.firstNonfinite<<" end="<<r.end<<'\n';
    auto a=run(p(.5f),0,false,4000),b=run(p(1.f),0,false,4000),c=run(p(.5f),p(1.f),true,4000),d=run(p(1.287f),0,false,4000);
    if(a.firstNonfinite||b.firstNonfinite||a.peak>.01f||b.peak>.01f||c.firstNonfinite||c.peak<1.f||!d.firstNonfinite)return 1;
    std::cout<<"PASS: mapped original float recurrence reproduces static and switching instability\n";
}
