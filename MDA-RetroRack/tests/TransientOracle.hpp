#pragma once
#include "../research/portable-pilot/OriginalReference.hpp"
#include <cmath>
// Independent original coefficient setup and scalar recurrence; keep the
// historical detector and block cleanup selectable for SA18 negatives.
struct TransientOracle : original_reference::Transient {
    using original_reference::Transient::Transient;
    bool magnitude=true, cleanup=false;
    void processReplacing(const float* const* in,float* const* out,int n){
        for(int i=0;i<n;++i){
            const float a=in[0][i],b=in[1][i];
            fbuf1=filo*fbuf1+fili*a;fbuf2=filo*fbuf2+fili*b;
            const float e=fbuf1+filx*a,f=fbuf2+filx*b;
            const float j=magnitude?(a<0?-a:a)+(b<0?-b:b):std::fabs(a+b);
            env1=j>env1?env1+att1*(j-env1):env1*rel12;
            env2=j>env2?env2+att2*(j-env2):env2*rel12;
            env3=j>env3?env3+att34*(j-env3):env3*rel3;
            env4=j>env4?env4+att34*(j-env4):env4*rel4;
            const float g=env1-env2+env3-env4;
            out[0][i]=dry*(a+e*g);out[1][i]=dry*(b+f*g);
        }
        if(cleanup&&n>0&&env1<1.e-10)env1=env2=env3=env4=fbuf1=fbuf2=0.f;
    }
};
