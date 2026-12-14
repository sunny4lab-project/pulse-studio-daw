#pragma once
#include "../EnterprisePanels.h"
#include "OutputMixPage.h"
#include "InputPatchPage.h"
#include "SignalFlowPage.h"
#include "MonitorMixPage.h"
class RoutingPage:public Component{
 Engine& e;InputPatchPage patch;RoutingMatrix matrix;OutputMixPage outputs;SignalFlowPage flow;MonitorMixPage monitors;TextButton overview{"Matrix"},inputTab{"Input patch"},outputTab{"Output patch"},flowTab{"Buses & flow"},monitorTab{"Monitor mixes"};ComboBox mode;juce::Rectangle<int> alignment,summary;int page=0;pulse::RepaintGate gate;
 void select(int i){page=i;gate.invalidate();resized();refresh();}
public:
 void setOpenAudio(std::function<void()> f){matrix.onOpenAudio=std::move(f);}
 void showTab(int i){select(std::clamp(i,0,4));}
 int currentTab()const{return page;}
 InputPatchPage& inputPatchForCapture(){return patch;}
 SignalFlowPage& flowForCapture(){return flow;}
 MonitorMixPage& monitorMixesForTest(){return monitors;}
private:
public:
 RoutingPage(Engine& eng,OwnedArray<Strip>& s,std::array<String,B>& n):e(eng),patch(eng,s,n),matrix(eng,s,n),outputs(eng,n),flow(eng,s,n),monitors(eng,s){setOpaque(true);for(auto* c:std::array<Component*,11>{&patch,&matrix,&outputs,&flow,&monitors,&overview,&inputTab,&outputTab,&flowTab,&monitorTab,&mode})addAndMakeVisible(c);flowTab.onClick=[this]{select(3);};monitorTab.onClick=[this]{select(4);};overview.onClick=[this]{select(0);};inputTab.onClick=[this]{select(1);};outputTab.onClick=[this]{select(2);};mode.addItem("Low latency",1);mode.addItem("Compensated",2);mode.onChange=[this]{e.setCompensated(mode.getSelectedId()==2);refresh();};select(0);}
 void refresh(){if(page==1)patch.refresh();if(page==2)outputs.refresh();if(page==3)flow.refresh();if(page==4)monitors.refresh();if(page==0){mode.setEnabled(e.canEditInserts());if(!mode.isPopupActive())mode.setSelectedId(e.compensated.load()?2:1,dontSendNotification);matrix.refreshDisplay();
  // Lean UI: repaint the summary and alignment cards only when their values change.
  auto* d=e.devices.getCurrentAudioDevice();pulse::DisplaySignature s;s.integer(e.masterPair.load()).text(d?d->getName():String()).integer(e.alignmentSamples.load());
  s.integer(e.broadcastPair.load()).flag(e.broadcastAvailable.load());for(int j=0;j<pulse::auxMixCount;++j)s.integer(e.auxPair[j].load()).flag(e.auxAvailable[j].load());s.integer(e.monitorMixCount()).integer(e.measuredRoundTrip.samples).flag(e.measuredRoundTrip.valid);
  gate.repaintIfChanged(*this,s);}}
 void paint(Graphics& g)override{g.fillAll(PulseTheme::bgPrimary);if(page!=0)return;pulseui::card(g,summary,"Output patch");pulseui::card(g,alignment,"Alignment");auto a=summary.reduced(8).withTrimmedTop(32);auto pair=[](int n){return n<0?String("Disabled"):String(2*n+1)+" / "+String(2*n+2);};auto master=[](int n){return n<0?String("No output (internal)"):String(2*n+1)+" / "+String(2*n+2);};pulseui::kv(g,a.removeFromTop(25),"Main Master",master(e.masterPair.load()));pulseui::kv(g,a.removeFromTop(25),"Broadcast Master",master(e.broadcastPair.load()));for(int j=0;j<pulse::auxMixCount;++j)if(e.auxPair[j].load()>=0)pulseui::kv(g,a.removeFromTop(25),"AUX "+String(j+1),pair(e.auxPair[j].load())+" | "+(e.auxAvailable[j].load()?"On output":"Unavailable"));a=alignment.reduced(8).withTrimmedTop(65);auto* d=e.devices.getCurrentAudioDevice();pulseui::kv(g,a.removeFromTop(25),"Device",d?d->getName():"Not connected");pulseui::kv(g,a.removeFromTop(25),"Plugin delay",String(e.alignmentSamples.load())+" samples");{const auto b=e.latencyBreakdown();pulseui::kv(g,a.removeFromTop(25),"Measured round trip",b.measured?String(b.measuredSamples)+" samples ("+String(b.ms(b.measuredSamples),2)+" ms)":e.measuredRoundTrip.valid?String("Measure again (device changed)"):String("Not measured (Audio interface > Measure round trip)"));}if(const int k=e.monitorMixCount();k>0)pulseui::kv(g,a.removeFromTop(25),"Monitor mixes",String(k)+" | 0 samples added");}
 void resized()override{auto a=getLocalBounds().reduced(4);auto top=a.removeFromTop(27);for(auto* b:{&overview,&inputTab,&outputTab,&flowTab,&monitorTab})b->setBounds(top.removeFromLeft(std::min(b==&flowTab||b==&monitorTab?110:100,top.getWidth())).reduced(1));monitorTab.setToggleState(page==4,dontSendNotification);monitors.setVisible(page==4);overview.setToggleState(page==0,dontSendNotification);inputTab.setToggleState(page==1,dontSendNotification);outputTab.setToggleState(page==2,dontSendNotification);flowTab.setToggleState(page==3,dontSendNotification);flow.setVisible(page==3);matrix.setVisible(page==0);mode.setVisible(page==0);patch.setVisible(page==1);outputs.setVisible(page==2);if(page==1)patch.setBounds(a);else if(page==4)monitors.setBounds(a);else if(page==2)outputs.setBounds(a);else if(page==3)flow.setBounds(a);else{auto low=a.removeFromBottom(std::min(180,a.getHeight()/2));summary=low.removeFromLeft((low.getWidth()-8)/2);low.removeFromLeft(8);alignment=low;mode.setBounds(alignment.reduced(8).withTrimmedTop(33).removeFromTop(26));a.removeFromBottom(6);matrix.setBounds(a);}}
};
