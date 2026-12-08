#pragma once
#include "EnterpriseTheme.h"
#include "RepaintGate.h"

// Shared visual treatment for mixer and broadcast meters. Callers supply their
// own post-fader left/right peaks; this class never changes audio routing.
namespace PulseMeter {
 // What drawStereo() would light for this area and peak; equal results draw identical pixels,
 // so callers repaint the meter only when this value changes.
 inline int litSegments(juce::Rectangle<int> area,float peak){
  if(area.isEmpty())return -1;
  const int segments=juce::jlimit(12,48,std::max(1,area.getHeight()/8));
  const float safe=std::isfinite(peak)?peak:0.f;
  const float normalized=juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(safe,-60.f)+60.f)/60.f);
  return segments*1000+(int)std::ceil(normalized*(float)segments);
 }
 inline void drawStereo(juce::Graphics& g,juce::Rectangle<int> area,float left,float right){
  if(area.isEmpty())return;
  const int gap=2;
  const int width=std::max(1,(area.getWidth()-gap)/2);
  const int segments=juce::jlimit(12,48,std::max(1,area.getHeight()/8));
  for(int channel=0;channel<2;++channel){
   auto column=juce::Rectangle<int>(area.getX()+channel*(width+gap),area.getY(),width,area.getHeight());
   g.setColour(juce::Colour(0xff070b0f));g.fillRect(column);
   const float peak=channel?right:left;
   const float normalized=juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(peak,-60.f)+60.f)/60.f);
   const int active=(int)std::ceil(normalized*(float)segments);
   for(int segment=0;segment<segments;++segment){
    const int bottom=column.getBottom()-segment*column.getHeight()/segments;
    const int top=column.getBottom()-(segment+1)*column.getHeight()/segments;
    auto block=juce::Rectangle<int>(column.getX(),top,column.getWidth(),std::max(1,bottom-top)).reduced(0,1);
    const auto lit=segment>=segments*46/48?juce::Colour(0xfffb7185):segment>=segments*37/48?juce::Colour(0xfff59e0b):PulseTheme::cyan;
    g.setColour(segment<active?lit:juce::Colour(0xff1e2d3f));g.fillRect(block);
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
 inline int holdSegment(juce::Rectangle<int> bars,float peak){return litSegments(bars,peak)%1000;}
 // Everything drawStereoHold() shows; equal values draw identical pixels.
 inline void sign(pulse::DisplaySignature& s,juce::Rectangle<int> area,float left,float right,const Hold& h){
  const auto bars=barsArea(area);
  s.integer(area.getHeight()).integer(litSegments(bars,left)).integer(litSegments(bars,right))
   .integer(holdSegment(bars,h.l)).integer(holdSegment(bars,h.r)).flag(h.clip);
 }
 inline void drawStereoHold(juce::Graphics& g,juce::Rectangle<int> area,float left,float right,const Hold& h){
  if(area.isEmpty())return;
  const auto bars=barsArea(area);
  auto led=area.withHeight(std::min(clipLightHeight,bars.getY()-area.getY()));
  if(!led.isEmpty()){g.setColour(h.clip?juce::Colour(0xfffb7185):juce::Colour(0xff2a1519));g.fillRoundedRectangle(led.toFloat(),1.5f);}
  drawStereo(g,bars,left,right);
  const int segments=juce::jlimit(12,48,std::max(1,bars.getHeight()/8));const int gap=2,width=std::max(1,(bars.getWidth()-gap)/2);
  for(int channel=0;channel<2;++channel){
   const int seg=holdSegment(bars,channel?h.r:h.l);if(seg<=0)continue;
   const int y=bars.getBottom()-seg*bars.getHeight()/segments;
   g.setColour(seg>=segments*46/48?juce::Colour(0xfffb7185):juce::Colour(0xfff1f5f9));
   g.fillRect(bars.getX()+channel*(width+gap),y,width,2);
  }
 }
}
