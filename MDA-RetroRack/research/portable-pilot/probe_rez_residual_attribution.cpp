#include "../../src/RezFilterDSP.hpp"
#include <array>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
using P=std::array<double,10>;
struct Controls { double env=0,phase=0,center,q,g,cap,sen,att,rel,depth,speed; Controls(P p,double sr):center(1.5*p[0]*p[0]-.15),q(.99*std::pow(p[1],.3)),g(.5*std::pow(10.,2*p[2]-1)),cap(std::min({1.,.99+.3*p[1],1.3*p[9]})),sen(2*(p[3]-.5)*std::abs(p[3]-.5)),att(std::pow(10.,-.01-4*p[4])),rel(1-std::pow(10.,-2-4*p[5])),depth(2*(p[6]-.5)*(p[6]-.5)),speed(6.2832*std::pow(10.,3*p[7]-1.5)/sr){} double cutoff(double v){double a=std::abs(v);env=a>env?env+att*(a-env):env*rel;double i=std::clamp(center+sen*env+depth*std::sin(phase),0.,cap);phase+=speed;if(phase>=6.283185307179586)phase-=6.283185307179586;return i;} };
struct Direct {double b0=0,b1=0;double step(double a,double i,double q,double g){double tmp=q*(2+i+1.1*i*i);b0+=i*(g*a-b0+tmp*(b0-b1));b1+=i*(b0-b1);return b1;}};
struct Hist {float b0=0,b1=0,e=0,ph=0,ff,q,g,fm,fe,att,rel,fl,dph;Hist(float sr,int scene){float p0=.33f,p1=scene?.35f:.70f,p2=.50f,p3=.85f,p4=0,p5=.50f,p6=scene?.5f:.70f,p7=.40f,p9=.75f;ff=1.5f*p0*p0-.15f;q=.99f*float(std::pow(p1,.3f));g=.5f*float(std::pow(10.f,2.f*p2-1.f));fm=std::min(.99f+.3f*p1,1.3f*p9);fe=2.f*(.5f-p3)*(.5f-p3);att=float(std::pow(10.,-.01-4.*p4));rel=1.f-float(std::pow(10.,-2.-4.*p5));fl=2.f*(p6-.5f)*(p6-.5f);dph=6.2832f*float(std::pow(10.f,3.f*p7-1.5f))/sr;}
float step(float a){float i=std::abs(a);e=i>e?e+att*(i-e):e*rel;float bl=fl*float(std::sin(ph));ph+=dph;float f=ff+fe*e+bl;i=std::clamp(f,0.f,fm);float tmp=q+q*(1.f+i*(1.f+1.1f*i));b0+=i*(g*a-b0+tmp*(b0-b1));b1+=i*(b0-b1);return b1;}void end(){if(std::abs(b0)<1.e-10)b0=b1=0;ph=std::fmod(ph,6.2831853f);}};
struct Error{double peak=0,sse=0;void add(double a,double b){double e=std::abs(a-b);peak=std::max(peak,e);sse+=2*e*e;}};
int main(){unsigned matches=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<2;++scene){P p{.33,.70,.50,.85,0.,.50,.70,.40,0.,.75};mda_rack::RezFilterDSP d(sr);if(scene){p[1]=.35f;p[6]=.5f;d.setParameter(1,.35f);d.setParameter(6,.5f);}Controls c(p,sr);Direct direct;Hist hist(sr,scene);Error actual,model,historical;int at=0,b=0;while(at<32768){int n=std::min(std::array{63,128,512,31}[b++%4],32768-at);for(int k=0;k<n;++k){int i=at+k;double t=double(i)/sr;float l=0,r=0;if(i<24576){l=float(.12*std::sin(6.283185307179586*437*t)+.06*std::cos(6.283185307179586*137*t));r=float(.09*std::sin(6.283185307179586*683*t)-.04*std::cos(6.283185307179586*179*t));if(scene&&i%4096==0){l=.6f;r=.4f;}}float x,y;const float* in[]{&l,&r};float* out[]{&x,&y};d.processReplacing(in,out,1);if(x!=y||!d.finite()||!std::isfinite(x))return 1;double a=double(l)+r,i0=c.cutoff(a);float ideal=float(direct.step(a,i0,c.q,c.g)),old=hist.step(l+r);actual.add(x,old);model.add(x,ideal);historical.add(ideal,old);}hist.end();at+=n;}std::printf("%.0f %d actual peak %.12g SSE %.12g topology peak %.12g SSE %.12g old arithmetic peak %.12g SSE %.12g\n",sr,scene,actual.peak,actual.sse,model.peak,model.sse,historical.peak,historical.sse);
// Native W22 diagnostics, ordered by rate then scene. Same stimulus and controls.
const unsigned k=(sr==44100?0:sr==48000?2:sr==88200?4:6)+scene;
constexpr double peaks[]{.00123535097,.00278674066,.00152087212,.00295107812,.000529244542,.00155734271,.000532194972,.00258401036};
constexpr double energies[]{.00034645716,.000339706072,.000320322926,.000387269799,.000142411357,.0000736390857,.00015057337,.000125982691};
if(std::abs(actual.peak/peaks[k]-1)>2e-6||std::abs(actual.sse/energies[k]-1)>5e-5)return 2;
// Under shared double-precision modulation, changing only the state realization
// must account for the dominant measured difference. The remaining residual
// combines original arithmetic, callback cleanup, phase and parameter rounding.
if(historical.sse>=.01*actual.sse||std::abs(model.sse/actual.sse-1)>.02)return 3;
++matches;
}std::printf("RezFilter attribution: %u/8 native residuals reproduced; state-realization difference dominant\n",matches);return matches==8?0:4;}

