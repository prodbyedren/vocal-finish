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
float tone(float a,float b){
 return 20.f*std::log10(std::max(a,1.e-8f)/std::max(b,1.e-8f));
}
struct FrequencyLevels {float low=0,high=0,cut=0;};
FrequencyLevels resonanceTest(double rate,int channels,float amount,bool enable=true){
 DSP dsp;dsp.prepare(rate);Settings cfg;cfg.macros.fill(0);cfg.resonance=amount;cfg.enabled=enable;
 std::array<float,n> a{},b{};float* out[]={a.data(),b.data()};
 constexpr float centre=2910.f, fundamental=180.f;
 float lo=0,hi=0,hiSecond=0,cut=0;
 for(int block=0;block<150;++block){
  for(int i=0;i<n;++i){
   const auto t=float(block*n+i)/float(rate);
   a[i]=.27f*std::sin(2*pi*fundamental*t)+.13f*std::sin(2*pi*centre*t);
   b[i]=a[i]*.65f;
  }
  dsp.process(out,channels,n,cfg);
  for(int i=0;i<n;++i){
   const auto t=float(block*n+i)/float(rate);
   check(std::isfinite(a[i])&&std::isfinite(b[i]),"resonance produced nonfinite output");
   if(!enable) check(a[i]==.27f*std::sin(2*pi*fundamental*t)+.13f*std::sin(2*pi*centre*t),"power bypass changed input");
   if(block>=70){
    lo+=a[i]*std::sin(2*pi*fundamental*t);
    hi+=a[i]*std::sin(2*pi*centre*t);
    hiSecond+=b[i]*std::sin(2*pi*centre*t);
   }
  }
  cut=std::max(cut,dsp.peakResonanceReductionDb());
 }
 if(channels==2&&enable) check(std::abs(hiSecond/hi-.65f)<.002f,"uneven left-right correction");
 return {lo,hi,cut};
}
void zeroControlTest(double rate,int channels){
 DSP legacy,explicitZero;legacy.prepare(rate);explicitZero.prepare(rate);
 Settings baseline, off;off.resonance=0;
 std::array<float,n> a{},b{},c{},d{};float* p[]={a.data(),b.data()},*q[]={c.data(),d.data()};
 for(int block=0;block<100;++block){
  for(int i=0;i<n;++i){
   auto t=float(block*n+i)/float(rate);
   a[i]=c[i]=.32f*std::sin(2*pi*211*t)+.19f*std::cos(2*pi*3330*t);
   b[i]=d[i]=a[i]*.4f+.08f*std::sin(2*pi*7031*t);
  }
  legacy.process(p,channels,n,baseline);explicitZero.process(q,channels,n,off);
  check(a==c&&b==d,"zero resonance output does not null");
 }
 check(explicitZero.peakResonanceReductionDb()==0.f,"zero resonance reported reduction");
}
int main(){
 for(const double rate:{44100.,48000.,96000.}){
  for(int channels:{1,2}){
   zeroControlTest(rate,channels);
   const auto off=resonanceTest(rate,channels,0),on=resonanceTest(rate,channels,100);
   const auto disabled=resonanceTest(rate,channels,100,false);
   const auto fundamental=tone(on.low,off.low),ring=tone(on.high,off.high);
   std::cout<<rate<<" Hz, "<<channels<<" channel(s): ring "<<ring<<" dB, fundamental "<<fundamental<<" dB, peak detected cut "<<on.cut<<" dB\n";
   check(ring < -3.f && ring > -10.f,"narrow ringing attenuation outside range");
   check(std::abs(fundamental)<.3f,"resonance altered fundamental excessively");
   check(on.cut>3.f&&on.cut<=7.01f&&off.cut==0.f&&disabled.cut==0.f,"meter range or off incorrect");
  }
  render(rate,1,-1,0);render(rate,2,-1,0);
  auto base=render(rate,2,0,0);
  for(int i=0;i<7;++i)check(std::abs(render(rate,2,i,100)-base)>.0003f,names[i]);
 }
 std::cout<<"Vocal Finish DSP: seven macros produce measurable changes on test signal; finite; mix 0 transparent at 44.1/48/96 kHz mono/stereo.\n";
 return 0;
}
