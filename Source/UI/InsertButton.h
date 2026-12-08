#pragma once
#include "../InsertRack.h"
#include "../PluginSandbox.h"
#include "EnterpriseTheme.h"
// Display actual loaded effects, not illustrative preset names. Message thread only.
inline void pulseRefreshInsertButton(juce::TextButton& button,const pulse::InsertRack& rack,int slot){
 const auto& effect=rack.slots[(size_t)slot];
 const juce::String label=effect.plugin?effect.plugin->getName():juce::String("+ Insert");
 if(button.getButtonText()!=label){button.setButtonText(label);button.setTooltip(label+" — open insert rack");}
 const bool active=effect.plugin&&!effect.bypass.load();
 button.setToggleState(active,juce::dontSendNotification);
 // 0 = empty, 1 = loaded and active, 2 = loaded but bypassed. ConsoleLook draws each state differently.
 auto* remote=dynamic_cast<const pulse::sandbox::SandboxedPlugin*>(effect.plugin.get());
  const bool stopped=remote&&remote->stopped();                                 // separate process crashed: slot passes audio through
 const int state=effect.plugin?(stopped?3:active?1:effect.fault.load()!=pulse::faultNone?3:2):0; // 3 = stopped or bypassed automatically
 if((int)button.getProperties().getWithDefault("insertState",-1)!=state){button.getProperties().set("insertState",state);
  if(state==2)button.setTooltip(label+" (bypassed) — open insert rack");
  if(state==3)button.setTooltip(label+(stopped?" crashed in its separate process and is passing audio through — open insert rack to restart it":" was bypassed automatically (invalid output or CPU overload) — open insert rack"));button.repaint();}
}
