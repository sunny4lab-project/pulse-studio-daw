#pragma once
#include "EnterpriseTheme.h"
#include "RepaintGate.h"

// Shared visual treatment for mixer and broadcast meters. Callers supply their
// own post-fader left/right peaks; this class never changes audio routing.
namespace PulseMeter {
 // What drawStereo() would light for this area and peak; equal results draw identical pixels,
 // so callers repaint the meter only when this value changes.
 // pitch: segment height in px (8 classic, 20 the approved strip meter).
 inline int segmentCount(juce::Rectangle<int> area,int pitch){return pitch>8?juce::jlimit(6,40,std::max(1,area.getHeight()/pitch)):juce::jlimit(12,48,std::max(1,area.getHeight()/8));}
 inline int litSegments(juce::Rectangle<int> area,float peak,int pitch=8){
  if(area.isEmpty())return -1;
  const int segments=segmentCount(area,pitch);
  const float safe=std::isfinite(peak)?peak:0.f;
  const float normalized=juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(safe,-60.f)+60.f)/60.f);
  return segments*1000+(int)std::ceil(normalized*(float)segments);
 }
 inline void drawStereo(juce::Graphics& g,juce::Rectangle<int> area,float left,float right,int pitch=8){
  if(area.isEmpty())return;
  const int gap=pitch>8?3:2;
  const int width=std::max(1,(area.getWidth()-gap)/2);
  const int segments=segmentCount(area,pitch);const bool approved=pitch>8;
  for(int channel=0;channel<2;++channel){
   auto column=juce::Rectangle<int>(area.getX()+channel*(width+gap),area.getY(),width,area.getHeight());
   if(!approved){g.setColour(pulse::look::c(0xff070b0f));g.fillRect(column);}
   const float peak=channel?right:left;
   const float normalized=juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(peak,-60.f)+60.f)/60.f);
   const int active=(int)std::ceil(normalized*(float)segments);
   for(int segment=0;segment<segments;++segment){
    const int bottom=column.getBottom()-segment*column.getHeight()/segments;
    const int top=column.getBottom()-(segment+1)*column.getHeight()/segments;
    auto block=juce::Rectangle<int>(column.getX(),top,column.getWidth(),std::max(1,bottom-top)).reduced(0,1);
    // Green / yellow / red level semantics are fixed (approved UI); the custom meter palette may retint them.
    if(approved||!pulse::look::state().legacy){const float at=(float)(segment+1)/(float)segments;g.setColour(segment<active?pulse::look::meterColour(at,false):PulseTheme::bgPrimary.darker(.28f));g.fillRect(block);continue;}
    const auto lit=segment>=segments*46/48?pulse::look::c(0xfffb7185):segment>=segments*37/48?pulse::look::c(0xfff59e0b):PulseTheme::cyan;
    g.setColour(segment<active?lit:pulse::look::c(0xff1e2d3f));g.fillRect(block);
   }
  }
 }
 // Peak hold and clip latch shared by every strip meter. Holds each side's highest peak for 1.5 s;
 // the clip light latches at 0 dBFS until the operator clicks the meter. Message thread only.
 struct Hold {
  float l=0.f,r=0.f;juce::uint32 tl=0,tr=0;bool clip=false;
  void update(float left,float right){
   const auto now=juce::Time::getMillisecondCounter();
   auto one=[now](float v,float& h,juce::uint32& t){v=std::isfinite(v)?v:0.f;if(v>=h||now-t>1500u){h=v;t=now;}};
   one(left,l,tl);one(right,r,tr);if(std::max(left,right)>=.999f)clip=true;
  }
 };
 inline constexpr int clipLightHeight=6;
 inline juce::Rectangle<int> barsArea(juce::Rectangle<int> area){return area.withTrimmedTop(std::min(area.getHeight()/4,clipLightHeight+2));}
 inline int holdSegment(juce::Rectangle<int> bars,float peak,int pitch=8){return litSegments(bars,peak,pitch)%1000;}
 // Everything drawStereoHold() shows; equal values draw identical pixels.
 inline void sign(pulse::DisplaySignature& s,juce::Rectangle<int> area,float left,float right,const Hold& h,int pitch=8){
  const auto bars=barsArea(area);
  s.integer(area.getHeight()).integer(litSegments(bars,left,pitch)).integer(litSegments(bars,right,pitch))
   .integer(holdSegment(bars,h.l,pitch)).integer(holdSegment(bars,h.r,pitch)).flag(h.clip);
 }
 inline void drawStereoHold(juce::Graphics& g,juce::Rectangle<int> area,float left,float right,const Hold& h,int pitch=8){
  if(area.isEmpty())return;
  const auto bars=barsArea(area);
  auto led=area.withHeight(std::min(clipLightHeight,bars.getY()-area.getY()));
  // Approved meter: the clip light is only drawn once latched (click the meter to clear it).
  if(!led.isEmpty()&&(pitch<=8||h.clip)){g.setColour(h.clip?pulse::look::c(0xfffb7185):pulse::look::c(0xff2a1519));g.fillRoundedRectangle(led.toFloat(),1.5f);}
  drawStereo(g,bars,left,right,pitch);
  const int segments=segmentCount(bars,pitch);const int gap=pitch>8?3:2,width=std::max(1,(bars.getWidth()-gap)/2);
  for(int channel=0;channel<2;++channel){
   const int seg=holdSegment(bars,channel?h.r:h.l,pitch);if(seg<=0)continue;if(pitch>8)continue;   // approved: segments themselves show the level
   const int y=bars.getBottom()-seg*bars.getHeight()/segments;
   g.setColour(seg>=segments*46/48?pulse::look::c(0xfffb7185):pulse::look::c(0xfff1f5f9));
   g.fillRect(bars.getX()+channel*(width+gap),y,width,2);
  }
 }
}
