#pragma once
#include "OutputTargetPicker.h"
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
// Output assignments: Main Master, Broadcast Master, optional AUX monitor mixes and optional Broadcast copies.
// Phase 1 corrective: there is no arming. An output plays as soon as it is assigned and free; No output / Disabled
// leaves the mix processing internally. AUX 1 is an ordinary AUX mix (it no longer carries Broadcast).
class OutputMixPage : public Component {
 Engine& e; std::array<String,B>& names;
 ComboBox bus,masterRoute,broadcastRoute;std::array<ComboBox,pulse::auxMixCount> routes;StringArray lastOutputs;Label title,note,masterHeading,broadcastHeading,broadcastStatus; std::array<Label,pulse::auxMixCount> heading,status;
 std::array<Slider,pulse::auxMixCount> send,level;
 // Optional Broadcast copies: the finished Broadcast Master programme on further outputs (stream encoder, recorder).
 std::array<ComboBox,Engine::broadcastCopyCount> copyRoute;std::array<Slider,Engine::broadcastCopyCount> copyLevel;std::array<Label,Engine::broadcastCopyCount> copyHeading,copyStatus;
 int selectedBus() const {return jlimit(0,B-1,bus.getSelectedId()-1);}
 void updateRoute(ComboBox& box,bool master,int pair,const StringArray& outputs,bool rebuild){if(rebuild)pulse::ioui::fill(box,e,outputs,master?"No output (internal only)":"Disabled");if(!box.isPopupActive())pulse::ioui::select(box,e,pair,outputs);}
 void refuse(const String& why){lastRefusal=why.isNotEmpty()?why:String("Select an available, unused output.");if(!quietRefusals)AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Output route",lastRefusal);}
 void routeChanged(int mix,ComboBox& box){if(pulse::ioui::intercept(box,e,mix,mix==0?e.masterPair.load():e.auxPair[(size_t)mix-1].load()))return;const int id=box.getSelectedId();if(id<=0)return;const int pair=id-2;const auto why=e.outputRouteRefusal(mix,pair);if(!e.setOutputPair(mix,pair))refuse(why);else lastRefusal.clear();refresh();}
 void broadcastRouteChanged(){if(pulse::ioui::intercept(broadcastRoute,e,Engine::broadcastLogical,e.broadcastPair.load()))return;const int id=broadcastRoute.getSelectedId();if(id<=0)return;const int pair=id-2;const auto why=e.outputRouteRefusal(Engine::broadcastLogical,pair);if(!e.setBroadcastPair(pair))refuse(why);else lastRefusal.clear();refresh();}
 String lastRefusal;bool quietRefusals=false;
 void syncSends(){for(int a=0;a<pulse::auxMixCount;++a)send[a].setValue(Decibels::gainToDecibels(e.getAuxSend(selectedBus(),a),-60.f),dontSendNotification);}
public:
 OutputMixPage(Engine& engine,std::array<String,B>& n):e(engine),names(n){
  for(auto* c:std::array<Component*,8>{&title,&note,&bus,&masterRoute,&masterHeading,&broadcastRoute,&broadcastHeading,&broadcastStatus})addAndMakeVisible(c);
  title.setText("OUTPUTS",dontSendNotification);PulseTheme::style(title,14,true);
  note.setText("Main Master and Broadcast Master each have their own output, or No output (still mixed internally). AUX mixes and Broadcast copies are optional. "
               "An assigned output plays as soon as the device runs; nothing needs arming. A pair already used by another destination is refused.",dontSendNotification);PulseTheme::style(note,11,false,PulseTheme::muted);note.setJustificationType(Justification::topLeft);
  for(int b=0;b<B;++b)bus.addItem(names[b].isEmpty()?busName(b):names[b],b+1);bus.setSelectedId(1,dontSendNotification);bus.onChange=[this]{syncSends();};
  masterHeading.setText("Main Master",dontSendNotification);masterRoute.onChange=[this]{routeChanged(0,masterRoute);};
  broadcastHeading.setText("Broadcast Master",dontSendNotification);broadcastRoute.onChange=[this]{broadcastRouteChanged();};PulseTheme::style(broadcastStatus,11,false,PulseTheme::muted);
  for(int a=0;a<pulse::auxMixCount;++a){
   for(auto* c:std::array<Component*,5>{&heading[a],&status[a],&send[a],&level[a],&routes[a]})addAndMakeVisible(c);
   heading[a].setText("AUX "+String(a+1),dontSendNotification);routes[a].onChange=[this,a]{routeChanged(a+1,routes[a]);};PulseTheme::style(heading[a],12,true);
   PulseTheme::style(status[a],11,false,PulseTheme::muted);
   for(auto* s:{&send[a],&level[a]}){s->setSliderStyle(Slider::LinearHorizontal);s->setRange(-60,0,.1);s->setTextBoxStyle(Slider::TextBoxRight,false,57,20);s->setTextValueSuffix(" dB");}
   send[a].setTooltip("Selected bus send level (Main buses)");level[a].setTooltip("Aux master level");
   send[a].onValueChange=[this,a]{e.auxSend[selectedBus()*pulse::auxMixCount+a]=Decibels::decibelsToGain((float)send[a].getValue(),-60.f);};
   level[a].onValueChange=[this,a]{e.auxGain[a]=Decibels::decibelsToGain((float)level[a].getValue(),-60.f);};
  }
 for(int c=0;c<Engine::broadcastCopyCount;++c){
   for(auto* x:std::array<Component*,4>{&copyHeading[c],&copyStatus[c],&copyRoute[c],&copyLevel[c]})addAndMakeVisible(x);
   copyHeading[c].setText("BROADCAST COPY "+String(c+1),dontSendNotification);PulseTheme::style(copyHeading[c],12,true);PulseTheme::style(copyStatus[c],11,false,PulseTheme::muted);
   copyHeading[c].setTooltip("Optional copy of the Broadcast Master programme (after A/V delay and limiter) on another output, e.g. a stream encoder or recorder. Never carries Main.");
   copyRoute[c].onChange=[this,c]{if(pulse::ioui::intercept(copyRoute[c],e,1+pulse::auxMixCount+c,e.broadcastCopyPair[(size_t)c].load()))return;const int pair=copyRoute[c].getSelectedId()-2;const auto why=e.outputRouteRefusal(1+pulse::auxMixCount+c,pair);if(!e.setBroadcastCopyPair(c,pair))refuse(why);refresh();};
   copyLevel[c].setSliderStyle(Slider::LinearHorizontal);copyLevel[c].setRange(-60,0,.1);copyLevel[c].setTextBoxStyle(Slider::TextBoxRight,false,57,20);copyLevel[c].setTextValueSuffix(" dB");copyLevel[c].setTooltip("Copy level");
   copyLevel[c].onValueChange=[this,c]{e.broadcastCopyGain[(size_t)c]=Decibels::decibelsToGain((float)copyLevel[c].getValue(),-60.f);};}
  syncSends();refresh();
 }
 void refresh(){for(int b=0;b<B;++b){auto n=names[b].isEmpty()?busName(b):names[b];if(bus.getItemText(b)!=n)bus.changeItemText(b+1,n);}
  bool live=e.enabled.load()&&!e.deviceFault.load(),locked=!e.canEditRouting();bus.setEnabled(!locked);auto outputs=e.activeChannelNames(false);const auto outputKey=pulse::ioui::key(outputs,e);bool rebuild=outputKey!=lastOutputs||masterRoute.getNumItems()==0;lastOutputs=outputKey;
  updateRoute(masterRoute,true,e.masterPair.load(),outputs,rebuild);masterRoute.setEnabled(!locked);
  updateRoute(broadcastRoute,true,e.broadcastPair.load(),outputs,rebuild);broadcastRoute.setEnabled(!locked);
  {const int p=e.broadcastPair.load();broadcastStatus.setText(!live?"Engine disconnected":p<0?"Processing internally (No output)":!e.broadcastAvailable.load()?"Output unavailable or in use":e.broadcastMasterMute.load()?"Muted":String(Decibels::gainToDecibels(e.broadcastOutputPeak.load(),-100.f),1)+" dBFS sample peak",dontSendNotification);}
  for(int a=0;a<pulse::auxMixCount;++a){const bool configured=e.auxPair[a].load()>=0,available=e.auxAvailable[a].load();updateRoute(routes[a],false,e.auxPair[a].load(),outputs,rebuild);routes[a].setEnabled(!locked);
   if(!send[a].isMouseButtonDown())send[a].setValue(Decibels::gainToDecibels(e.getAuxSend(selectedBus(),a),-60.f),dontSendNotification);
   if(!level[a].isMouseButtonDown())level[a].setValue(Decibels::gainToDecibels(e.auxGain[a].load(),-60.f),dontSendNotification);
   status[a].setText(!configured?"Disabled (optional monitor mix)":!available?"Output unavailable or in use":!live?"Engine disconnected":String(Decibels::gainToDecibels(e.auxPeak[a].load(),-100.f),1)+" dBFS sample peak",dontSendNotification);
  }
  for(int c=0;c<Engine::broadcastCopyCount;++c){const bool available=e.broadcastCopyAvailable[(size_t)c].load(),configured=e.broadcastCopyPair[(size_t)c].load()>=0;
   updateRoute(copyRoute[c],false,e.broadcastCopyPair[(size_t)c].load(),outputs,rebuild);copyRoute[c].setEnabled(!locked);
   if(!copyLevel[c].isMouseButtonDown())copyLevel[c].setValue(Decibels::gainToDecibels(e.broadcastCopyGain[(size_t)c].load(),-60.f),dontSendNotification);
   copyStatus[c].setText(!configured?"Disabled (optional)":!available?"Output unavailable or in use":!live?"Engine disconnected":String(Decibels::gainToDecibels(e.broadcastCopyPeak[(size_t)c].load(),-100.f),1)+" dBFS sample peak",dontSendNotification);}
  repaint();}
 void setQuietForTest(bool q){quietRefusals=q;}
 String lastRefusalForTest()const{return lastRefusal;}
 void resized() override {auto r=getLocalBounds().reduced(8);auto row=r.removeFromTop(26);title.setBounds(row);note.setBounds(r.removeFromTop(38));
  auto m=r.removeFromTop(28);masterHeading.setBounds(m.removeFromLeft(120));masterRoute.setBounds(m.reduced(2));
  auto bm=r.removeFromTop(28);broadcastHeading.setBounds(bm.removeFromLeft(120));broadcastStatus.setBounds(bm.removeFromRight(std::min(260,bm.getWidth()/3)));broadcastRoute.setBounds(bm.reduced(2));
  bus.setBounds(r.removeFromTop(26).reduced(2));for(int a=0;a<pulse::auxMixCount;++a){auto q=r.removeFromTop(82).reduced(2);auto h=q.removeFromTop(24);heading[a].setBounds(h.removeFromLeft(55));routes[a].setBounds(h.reduced(2));auto s=q.removeFromTop(24);send[a].setBounds(s.removeFromLeft(s.getWidth()/2).reduced(2));level[a].setBounds(s.reduced(2));status[a].setBounds(q.removeFromTop(22));}
  for(int c=0;c<Engine::broadcastCopyCount;++c){auto q=r.removeFromTop(52).reduced(2);auto h=q.removeFromTop(24);copyHeading[c].setBounds(h.removeFromLeft(130));copyLevel[c].setBounds(h.removeFromRight(std::min(220,h.getWidth()/2)).reduced(2));copyRoute[c].setBounds(h.reduced(2));copyStatus[c].setBounds(q.removeFromTop(22));}}
 void paint(Graphics& g) override {g.fillAll(PulseTheme::panel);}
};
