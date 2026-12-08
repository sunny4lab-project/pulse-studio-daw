#pragma once
#include "../InsertRack.h"
#include "EnterpriseTheme.h"
// Display actual loaded effects, not illustrative preset names. Message thread only.
inline void pulseRefreshInsertButton(juce::TextButton& button,const pulse::InsertRack& rack,int slot){
 const auto& effect=rack.slots[(size_t)slot];
 const juce::String label=effect.plugin?effect.plugin->getName():juce::String("+ Insert");
 if(button.getButtonText()!=label){button.setButtonText(label);button.setTooltip(label+" — open insert rack");}
 const bool active=effect.plugin&&!effect.bypass.load();
 button.setToggleState(active,juce::dontSendNotification);
 // 0 = empty, 1 = loaded and active, 2 = loaded but bypassed. ConsoleLook draws each state differently.
 const int state=effect.plugin?(active?1:effect.fault.load()!=pulse::faultNone?3:2):0; // 3 = bypassed automatically by the plugin guard
 if((int)button.getProperties().getWithDefault("insertState",-1)!=state){button.getProperties().set("insertState",state);
  if(state==2)button.setTooltip(label+" (bypassed) — open insert rack");
  if(state==3)button.setTooltip(label+" was bypassed automatically (invalid output or CPU overload) — open insert rack");button.repaint();}
}
