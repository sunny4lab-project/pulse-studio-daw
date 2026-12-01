#pragma once
#include "AudioEngine.h"

inline juce::Colour getChannelColour(const BroadcastChannel& channel) {
 auto custom=channel.customColour.load();
 return juce::Colour(channel.automaticColour.load()||!pulse::validChannelColour(custom)
  ?pulse::defaultChannelColour(channel.mixRole.load(),channel.bus.load()):custom);
}

inline void appendTrackColours(juce::PopupMenu& menu,const BroadcastChannel& channel,int base){
 menu.addItem(base,"Automatic by channel role",true,channel.automaticColour.load());
 menu.addSeparator();
 const char* labels[]={"Gold / Speech","Coral / Lead","Purple / BGV","Blue / Keys","Green / Bass","Orange / Guitar","Crimson / Drums","Teal / Instruments","Silver","Yellow","Pink","Sky Blue"};
 for(int i=0;i<pulse::channelPaletteSize;++i){
  juce::Image swatch(juce::Image::ARGB,18,18,true);juce::Graphics g(swatch);g.setColour(juce::Colour(pulse::channelPalette[i]));g.fillRoundedRectangle(1.f,1.f,16.f,16.f,2.f);
  menu.addItem(base+i+1,labels[i],true,!channel.automaticColour.load()&&channel.customColour.load()==pulse::channelPalette[i],swatch);
 }
}
inline bool applyTrackColour(BroadcastChannel& c,int choice,int base){
 if(choice==base){c.automaticColour=true;return true;}
 if(choice>base&&choice<=base+pulse::channelPaletteSize){c.customColour=pulse::channelPalette[choice-base-1];c.automaticColour=false;return true;}
 return false;
}
// Use a safe component reference: removing a channel while a popup is open
// must not leave the asynchronous menu callback with a dangling Channel.
inline void openChannelColourMenu(juce::Component& target,Channel& channel) {
 juce::PopupMenu menu;
 menu.addItem(1,"Automatic by channel role",true,channel.automaticColour.load());
 menu.addSeparator();
 const char* names[]={"Gold / Speech","Coral / Lead","Purple / BGV","Blue / Keys",
  "Green / Bass","Orange / Guitar","Crimson / Drums","Teal / Instruments",
  "Silver","Yellow","Pink","Sky Blue"};
 for(int i=0;i<pulse::channelPaletteSize;++i)
  menu.addItem(i+2,names[i],true,!channel.automaticColour.load()&&channel.customColour.load()==pulse::channelPalette[i]);
 juce::Component::SafePointer<juce::Component> safeTarget(&target);
 menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target),
  [safeTarget,&channel](int choice){if(!safeTarget||choice==0)return;
   if(choice==1)channel.automaticColour=true;
   else if(choice>=2&&choice<2+pulse::channelPaletteSize){channel.customColour=pulse::channelPalette[choice-2];channel.automaticColour=false;}
   safeTarget->repaint();});
}
