#pragma once
#include "EnterpriseTheme.h"

// Shared visual treatment for mixer and broadcast meters. Callers supply their
// own post-fader left/right peaks; this class never changes audio routing.
namespace PulseMeter {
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
}
