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
}
