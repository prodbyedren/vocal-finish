#include "VocalDSP.h"
#include <iostream>
#include <cstdlib>
using namespace vf;
void check(bool ok,const char* label){if(!ok){std::cerr<<label<<"\n";std::exit(1);}}
constexpr int n=512;
float render(double rate,int channels,int macro,float setting){
 DSP dsp;dsp.prepare(rate);
 Settings s; s.macros.fill(0); if(macro>=0)s.macros[macro]=setting; else s.mix=0;
 std::array<float,n> a{},b{}; float* p[]={a.data(),b.data()}; float signature=0;
 for(int block=0;block<192;++block){
  for(int i=0;i<n;++i){float t=float(block*n+i)/float(rate);
   a[i]=.34f*std::sin(t*180*2*pi)+.19f*std::sin(t*2900*2*pi)+.12f*std::sin(t*8500*2*pi);
   b[i]=a[i];
  }
  auto copy=a; dsp.process(p,channels,n,s);
  for(int i=0;i<n;++i){check(std::isfinite(a[i])&&std::isfinite(b[i]),"nonfinite");
   if(macro<0)check(a[i]==copy[i],"mix zero is not dry");
   if(macro>=0)check(std::abs(a[i])<=.89126f&&std::abs(b[i])<=.89126f,"limiter exceeded");
   if(channels==1)check(b[i]==copy[i],"modified inactive channel");
   signature+=std::abs(a[i])/(192.f*n);
  }
 }
 return signature;
}
int main(){
 for(const double rate:{44100.,48000.,96000.}){
  render(rate,1,-1,0);render(rate,2,-1,0);
  auto base=render(rate,2,0,0);
  for(int i=0;i<7;++i)check(std::abs(render(rate,2,i,100)-base)>.0003f,names[i]);
 }
 std::cout<<"Vocal Finish DSP: seven macros audible on test signal; finite; mix 0 transparent at 44.1/48/96 kHz mono/stereo.\n";
}
