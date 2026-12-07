#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace vf {
using Macros = std::array<float,7>;
inline constexpr std::array<const char*,7> ids {"clean","tight","smooth","warmth","air","space","width"};
inline constexpr std::array<const char*,7> names {"Clean","Tight","Smooth","Warmth","Air","Space","Width"};
inline constexpr std::array<const char*,7> presetNames {"Clean & Natural","Warm & Intimate","Modern R&B","Airy Lead","Smooth & Dark","Dreamy","Wide Backgrounds"};
inline constexpr std::array<Macros,7> presets {{
 {62,52,45,35,45,20,30}, {45,58,68,76,25,28,22}, {55,72,64,48,67,42,58},
 {50,58,55,38,84,38,52}, {42,62,82,68,18,35,35}, {38,45,72,55,62,76,70}, {45,55,60,42,48,58,92}
}};
inline constexpr float pi=3.14159265358979323846f;
inline float db(float d){return std::pow(10.f,d*.05f);}
struct Settings {
 Macros macros = presets[0];
 float mix=100, output=0;
 bool enabled=true;
 float resonance=0;
};
struct Biquad {
 float b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
 void set(float x0,float x1,float x2,float y0,float y1,float y2){
  b0=x0/y0;b1=x1/y0;b2=x2/y0;a1=y1/y0;a2=y2/y0;
 }
 float tick(float x){const auto y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}
 void band(float f,float q,float sr){const auto w=2*pi*f/sr,c=std::cos(w),a=std::sin(w)/(2*q);
  set(a,0,-a,1+a,-2*c,1-a);}
 void hp(float f,float sr){const auto w=2*pi*f/sr,c=std::cos(w),a=std::sin(w)/(2*.70710678f);
  set((1+c)/2,-(1+c),(1+c)/2,1+a,-2*c,1-a);}
 void peak(float f,float gain,float sr){const auto w=2*pi*f/sr,c=std::cos(w),a=std::sin(w)/(2*.72f),A=db(gain*.5f);
  set(1+a*A,-2*c,1-a*A,1+a/A,-2*c,1-a/A);}
 void shelf(float f,float gain,float sr){const auto w=2*pi*f/sr,c=std::cos(w),A=db(gain*.5f),a=std::sin(w)*std::sqrt(2.f*A);
  set(A*((A+1)+(A-1)*c+a),-2*A*((A-1)+(A+1)*c),A*((A+1)+(A-1)*c-a),
      (A+1)-(A-1)*c+a,2*((A-1)-(A+1)*c),(A+1)-(A-1)*c-a);}
};
// A linked, level-adaptive attenuator. Detects a spectral peak relative to nearby bands
// and subtracts a capped amount of the narrow band from the wet signal.
class ResonanceTamer {
 static constexpr std::array<float,10> centres {740,975,1290,1690,2220,2910,3830,5020,6560,8050};
 struct Detector {
  std::array<Biquad,2> centre,left,right;
  float focus=0,neighbours=0,cut=0,target=0,targetDb=0;
 };
 std::array<Detector,centres.size()> detectors;
 float envelopeAttack=0,envelopeRelease=0,gainAttack=0,gainRelease=0;
 unsigned counter=0;
 bool enabled=false;
 static float rateCoef(float rate,float seconds){return 1.f-std::exp(-1.f/(seconds*rate));}
public:
 void prepare(float rate){
  detectors={};counter=0;enabled=false;
  envelopeAttack=rateCoef(rate,.007f);envelopeRelease=rateCoef(rate,.035f);
  gainAttack=rateCoef(rate,.014f);gainRelease=rateCoef(rate,.085f);
  for(size_t i=0;i<detectors.size();++i){
   const auto f=centres[i];
   if(f*1.18f>=rate*.46f) continue;
   auto& b=detectors[i];
   for(int c=0;c<2;++c){
    b.centre[c].band(f,6.7f,rate);
    b.left[c].band(f*.85f,5.3f,rate);
    b.right[c].band(f*1.18f,5.3f,rate);
   }
  }
 }
 void begin(float amount){
  if(amount<=0 && enabled){
   // Keep coefficients but discard old envelope and filter state before re-enabling.
   for(auto& b:detectors){
    b.focus=b.neighbours=b.cut=b.target=b.targetDb=0;
    for(auto* filters:{&b.centre,&b.left,&b.right})
     for(auto& f:*filters) f.z1=f.z2=0;
   }
   counter=0;
  }
  enabled=amount>0;
 }
 void process(std::array<float,2>& input,int channels,float amount){
  const bool calculate=(counter++ & 15u)==0;
  std::array<float,2> correction{};
  for(auto& b:detectors){
   std::array<float,2> band{};
   float focus=0, neighbours=0;
   for(int c=0;c<channels;++c){
    const auto x=input[c];band[c]=b.centre[c].tick(x);
    const auto l=b.left[c].tick(x),r=b.right[c].tick(x);
    focus+=band[c]*band[c];
    neighbours+=(l*l+r*r)*.5f;
   }
   const auto norm=1.f/float(channels);
   focus*=norm;neighbours*=norm;
   b.focus+=(focus-b.focus)*(focus>b.focus?envelopeAttack:envelopeRelease);
   b.neighbours+=(neighbours-b.neighbours)*(neighbours>b.neighbours?envelopeAttack:envelopeRelease);
   if(calculate){
    const auto excess=b.focus/std::max(b.neighbours,1.0e-6f);
    const auto prominence=std::clamp((excess-2.7f)/3.1f,0.f,1.f);
    const auto audibility=std::clamp((b.focus-3.0e-6f)/4.0e-5f,0.f,1.f);
    b.targetDb=amount*7.f*prominence*audibility;
    b.target=1.f-db(-b.targetDb);
   }
   b.cut+=(b.target-b.cut)*(b.target>b.cut?gainAttack:gainRelease);
   for(int c=0;c<channels;++c)correction[c]+=band[c]*b.cut;
  }
  for(int c=0;c<channels;++c)input[c]-=correction[c];
 }
 float peakDb() const {
  float cut=0;
  for(const auto& b:detectors)cut=std::max(cut,b.cut);
  return cut>0?-20.f*std::log10(std::max(1.f-cut,.1f)):0.f;
 }
};
class DSP {
 struct Chan {
  Biquad low,presence,air;
  std::vector<float> echo,wide;
  float tone=0;
 };
 std::array<Chan,2> ch;
 ResonanceTamer tamer;
 float rate=44100, env=0, limiter=1, wet=0, gain=1, sp=0, wd=0, motion=0;
 Settings last;
 size_t pos=0, size=0;
 bool first=true, configured=false;
 float attack=0,release=0,threshold=1,ratio=1,rounding=0,limRelease=0,toneRate=0;
 float echoTap=0,wideTap=0,echoTarget=0,wideTarget=0,feedback=0;
 float at(const std::vector<float>& v,float delay)const{
  const auto d=static_cast<size_t>(delay);const auto f=delay-float(d);
  const auto i=(pos+size-d)%size;
  return v[i]+(v[(i+size-1)%size]-v[i])*f;
 }
 void configure(const Settings& s){
  const auto [clean,tight,smooth,warm,air,space,width]=s.macros;
  if(!configured || s.macros!=last.macros){
   const auto cutoff=[](float a,float sr){return std::min(a,sr*.44f);};
   for(auto& c:ch){
    c.low.hp(cutoff(35.f+clean*2.f,rate),rate);
    c.presence.peak(cutoff(2900.f,rate),clean*.065f-smooth*.08f,rate);
    c.air.shelf(cutoff(6800.f,rate),air*.14f,rate);
   }
   attack=std::exp(-1.f/(rate*(.003f+smooth*.00043f)));
   release=std::exp(-1.f/(rate*(.045f+smooth*.0026f)));
   threshold=db(-4-tight*.36f);
   ratio=1.1f+tight*.095f;
   rounding=warm*.0028f;  // Parallel soft saturation, not a loudness boost.
   echoTarget=rate*(.09f+space*.003f);
   wideTarget=rate*(.009f+width*.0002f);
   feedback=std::min(.52f,space*.0046f);
   last=s;
   configured=true;
  }
 }
public:
 float peakResonanceReductionDb()const{return tamer.peakDb();}
 void prepare(double sr){
  rate=std::clamp(float(sr),8000.f,384000.f);
  size=static_cast<size_t>(rate*.43f)+4;
  tamer.prepare(rate);
  for(auto& c:ch){c=Chan{};c.echo.assign(size,0);c.wide.assign(size,0);}
  pos=0;env=0;limiter=1;first=true;configured=false;
  motion=1.f-std::exp(-1.f/(rate*.012f));
  limRelease=1.f-std::exp(-1.f/(rate*.08f));
  toneRate=1.f-std::exp(-2*pi*3400/rate);
 }
 void process(float* const* data,int channels,int frames,Settings s){
  if(!size || channels<1 || channels>2) return;
  for(auto& m:s.macros)m=std::clamp(std::isfinite(m)?m:0.f,0.f,100.f);
  configure(s);
  const auto tame=s.enabled && s.mix>0.f && std::isfinite(s.resonance)?std::clamp(s.resonance*.01f,0.f,1.f):0.f;
  tamer.begin(tame);
  const auto targetWet=s.enabled?std::clamp(s.mix*.01f,0.f,1.f):0.f;
  const auto targetGain=s.enabled?db(std::clamp(s.output,-18.f,12.f)):1.f;
  const auto targetSpace=s.macros[5]*.0075f,targetWidth=s.macros[6]*.006f;
  if(first){wet=targetWet;gain=targetGain;sp=targetSpace;wd=targetWidth;echoTap=echoTarget;wideTap=wideTarget;first=false;}
  for(int i=0;i<frames;++i){
   wet+=(targetWet-wet)*motion;gain+=(targetGain-gain)*motion;
   sp+=(targetSpace-sp)*motion;wd+=(targetWidth-wd)*motion;
   echoTap+=(echoTarget-echoTap)*motion;wideTap+=(wideTarget-wideTap)*motion;
   std::array<float,2> in{},processed{};
   float peak=0;
   for(int c=0;c<channels;++c){
    in[c]=std::isfinite(data[c][i])?data[c][i]:0.f;
   }
   // Do not run any new filtering or arithmetic on the existing path when off.
   auto wetInput=in;
   if(tame>0.f)tamer.process(wetInput,channels,tame);
   for(int c=0;c<channels;++c){
    processed[c]=ch[c].low.tick(wetInput[c]);
    peak=std::max(peak,std::abs(processed[c]));
   }
   const auto coef=peak>env?attack:release;
   env=peak+(env-peak)*coef;
   const auto comp=env>threshold?std::pow(env/threshold,1.f/ratio-1):1.f;
   std::array<float,2> wideDelayed{};
   for(int c=0;c<channels;++c){
    auto& cc=ch[c];
    const auto x=std::clamp(cc.air.tick(cc.presence.tick(processed[c]*comp)),-8.f,8.f);
    auto shaped=x;
    if(rounding>0.f){
     cc.tone+=(x-cc.tone)*toneRate;
     const auto bend=cc.tone/(1.f+rounding*2.f*std::abs(cc.tone));
     shaped=x+(bend-cc.tone)*.75f;
    }
    const auto e=at(cc.echo,echoTap);
    cc.echo[pos]=std::clamp(shaped*sp+e*feedback,-4.f,4.f);
    wideDelayed[c]=at(cc.wide,wideTap);
    cc.wide[pos]=shaped;
    processed[c]=shaped+e;
   }
   if(channels==2){
    const auto side=wd*.5f*((ch[0].wide[pos]+ch[1].wide[pos])-(wideDelayed[0]+wideDelayed[1]));
    processed[0]+=side;processed[1]-=side;
   }
   peak=0;
   for(int c=0;c<channels;++c){
    processed[c]*=gain;
    peak=std::max(peak,std::abs(processed[c]));
   }
   const auto cap=.89125094f;
   const auto desired=peak>cap?cap/peak:1.f;
   limiter=desired<limiter?desired:limiter+(desired-limiter)*limRelease;
   for(int c=0;c<channels;++c)data[c][i]=in[c]+wet*(processed[c]*limiter-in[c]);
   if(++pos==size)pos=0;
  }
 }
};
}
