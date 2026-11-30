#pragma once
#include "ToneDSP.h"
#include <array>
#include <cmath>

namespace pulse {
// Fixed-frequency, broadcast-master-only peaking EQ. Configures coefficients
// outside the per-sample loop and never allocates in the audio callback.
struct BroadcastEq {
 static constexpr int bands=3;
 static constexpr std::array<float,bands> frequency{120.f,1000.f,6500.f};
 static constexpr std::array<float,bands> q{.8f,1.f,.8f};

 std::array<PeakFilter,bands> left,right;
 std::array<float,bands> lastGain{};
 double lastRate=0;
 bool active=false;

 void reset()noexcept{
  for(auto& filter:left)filter.reset();
  for(auto& filter:right)filter.reset();
  lastRate=0;
  active=false;
 }
 void process(float* l,float* r,int samples,double rate,const std::array<float,bands>& db,bool enabled){
  if(l==nullptr||r==nullptr||samples<=0)return;
  std::array<float,bands> gain{};
  bool nonflat=false;
  for(int i=0;i<bands;++i){
   gain[i]=std::isfinite(db[i])?std::clamp(db[i],-12.f,12.f):0.f;
   nonflat|=std::abs(gain[i])>.001f;
  }
  if(!enabled||!nonflat){if(active)reset();return;}
  rate=std::isfinite(rate)?std::max(8000.0,rate):48000.0;
  if(!active||lastRate!=rate||lastGain!=gain){
   for(int i=0;i<bands;++i){
    left[i].reset();right[i].reset();
    left[i].configure(frequency[i],gain[i],q[i],rate);
    right[i].configure(frequency[i],gain[i],q[i],rate);
   }
   lastGain=gain;lastRate=rate;active=true;
  }
  for(int i=0;i<samples;++i){
   float a=l[i],b=r[i];
   for(int band=0;band<bands;++band){a=left[band].process(a);b=right[band].process(b);}
   l[i]=a;r[i]=b;
  }
 }
};
}
