#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>
#include <cstdlib>
// Independent mono reconstruction of the fixed-control MDA recurrence;
// only difference between models is the historical callback-end silence reset.
struct Model {
 float rate, pole, hp, trim, mix1, mix2, f1=0,f2=0,f3=0,f4=0,f5=0;
 int pos=0,d1,d2;std::array<float,1000> history{};
 float filter(float hz){float r=.999f,j=r*r-1,k=float(2.f-2.f*r*r*std::cos(.647f*hz/rate));return float((std::sqrt(k*k-4.f*j*j)-k)/(2.f*j));}
 Model(float sr,int scene):rate(sr){hp=filter(25);if(scene){pole=filter(1685);trim=1.10f;mix1=-1.70f;mix2=.82f;d1=int(sr/6546.f);d2=int(sr/4315.f);}else{pole=0;trim=.5f;mix1=mix2=0;d1=d2=0;}float i=1-pole;trim=trim*i*i*i*i;}
 float step(float l,float r){float a=l+r,b=a>3.7f?3.7f:a;b=a< -3.7f?-3.7f:b;history[pos]=b;b+=(mix1*history[(pos+d1)%1000])+(mix2*history[(pos+d2)%1000]);f1=pole*f1+trim*b;f2=pole*f2+f1;f3=pole*f3+f2;f4=pole*f4+f3;f5=hp*(f5-f4)+f4;pos=(pos+999)%1000;return f4-f5;}
 void cleanup(){if(std::abs(f1)<1e-10)f1=f2=f3=f4=f5=0;}
};
int main(){unsigned matches=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<2;++scene){Model continuous(sr,scene),historical(sr,scene);int at=0,b=0,first=-1,unequal=0;double peak=0,sum=0;while(at<32768){const int n=std::min(std::array{63,128,512,31}[b++%4],32768-at);for(int k=0;k<n;++k){const int i=at+k;double t=double(i)/sr;float l=0,r=0;if(i<24576){l=float(.12*std::sin(6.283185307179586*437*t)+.06*std::cos(6.283185307179586*137*t));r=float(.09*std::sin(6.283185307179586*683*t)-.04*std::cos(6.283185307179586*179*t));if(scene&&i%4096==0){l=.6f;r=.4f;}}const float x=continuous.step(l,r),y=historical.step(l,r);double e=std::abs(double(x)-y);if(e>0){if(first<0)first=i;++unequal;}peak=std::max(peak,e);sum+=2*e*e;}historical.cleanup();at+=n;}std::printf("rate=%.0f scene=%d first=%d unequal_words=%d peak=%.12g SSE=%.12g\n",sr,scene,first,2*unequal,peak,sum);
    // Native W22 public-host diagnostic values (same fixture). The four
    // nontrivial differences must match peak and integrated stereo error.
    if(sr<=48000){const unsigned k=(sr==44100?0:2)+scene;
        constexpr double expectedPeak[]{.00142673135,.000344735949,.00120277843,.000272785197};
        constexpr double expectedSse[]{.000265637727,.0000155088039,.000188789023,.00000971061262};
        if(first!=24925||2*unequal!=15686||std::abs(peak/expectedPeak[k]-1)>2e-6||std::abs(sum/expectedSse[k]-1)>2e-6)return 1;
        ++matches;
    }else if(peak>1e-30)return 2;
}std::printf("Combo tail attribution: %u/4 native nontrivial residuals reproduced\n",matches);return matches==4?0:3;}

