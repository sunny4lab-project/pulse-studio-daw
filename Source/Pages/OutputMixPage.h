#pragma once
#include "OutputTargetPicker.h"
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
class OutputMixPage : public Component {
 Engine& e; std::array<String,B>& names;
 ComboBox bus,masterRoute;std::array<ComboBox,pulse::auxMixCount> routes;StringArray lastOutputs;Label title,note,masterHeading; std::array<Label,pulse::auxMixCount> heading,status;
 std::array<Slider,pulse::auxMixCount> send,level;
 std::array<TextButton,pulse::auxMixCount> arm;
 TextButton disarm{"Disarm all"};
 // Additional broadcast destinations: copies of the AUX 1 broadcast output on further pairs.
 std::array<ComboBox,Engine::broadcastCopyCount> copyRoute;std::array<Slider,Engine::broadcastCopyCount> copyLevel;std::array<TextButton,Engine::broadcastCopyCount> copyArm;std::array<Label,Engine::broadcastCopyCount> copyHeading,copyStatus;
 int selectedBus() const {return jlimit(0,B-1,bus.getSelectedId()-1);}
 void updateRoute(ComboBox& box,int mix,int pair,const StringArray& outputs,bool rebuild){if(rebuild)pulse::ioui::fill(box,e,outputs,mix==0?"No output (internal only)":"Disabled");if(!box.isPopupActive())pulse::ioui::select(box,e,pair,outputs);}
 void routeChanged(int mix,ComboBox& box){if(pulse::ioui::intercept(box,e,mix,mix==0?e.masterPair.load():e.auxPair[(size_t)mix-1].load()))return;const int id=box.getSelectedId();if(id<=0)return;const int pair=id-2;const auto why=e.outputRouteRefusal(mix,pair);if(!e.setOutputPair(mix,pair)){lastRefusal=why.isNotEmpty()?why:String("Select an available, unused pair while audio is stopped.");if(!quietRefusals)AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Output route",lastRefusal);}else lastRefusal.clear();refresh();}
 String lastRefusal;bool quietRefusals=false;
 void syncSends(){for(int a=0;a<pulse::auxMixCount;++a)send[a].setValue(Decibels::gainToDecibels(e.getAuxSend(selectedBus(),a),-60.f),dontSendNotification);}
public:
 OutputMixPage(Engine& engine,std::array<String,B>& n):e(engine),names(n){
  for(auto* c:std::array<Component*,6>{&title,&note,&bus,&disarm,&masterRoute,&masterHeading})addAndMakeVisible(c);
  title.setText("AUXILIARY OUTPUT MIXES",dontSendNotification);PulseTheme::style(title,14,true);
  note.setText("Select distinct hardware pairs. Aux 2/3 use post-bus sends; Aux 1 uses them only when the independent Broadcast feed is disabled. Route changes disarm auxiliaries.",dontSendNotification);PulseTheme::style(note,11,false,PulseTheme::muted);note.setJustificationType(Justification::topLeft);
  for(int b=0;b<B;++b)bus.addItem(names[b].isEmpty()?busName(b):names[b],b+1);bus.setSelectedId(1,dontSendNotification);bus.onChange=[this]{syncSends();};
  disarm.onClick=[this]{e.disarmAux();refresh();};masterHeading.setText("Master output",dontSendNotification);masterRoute.onChange=[this]{routeChanged(0,masterRoute);};
  for(int a=0;a<pulse::auxMixCount;++a){
   for(auto* c:std::array<Component*,6>{&heading[a],&status[a],&send[a],&level[a],&arm[a],&routes[a]})addAndMakeVisible(c);
   heading[a].setText("AUX "+String(a+1),dontSendNotification);routes[a].onChange=[this,a]{routeChanged(a+1,routes[a]);};PulseTheme::style(heading[a],12,true);
   PulseTheme::style(status[a],11,false,PulseTheme::muted);
   for(auto* s:{&send[a],&level[a]}){s->setSliderStyle(Slider::LinearHorizontal);s->setRange(-60,0,.1);s->setTextBoxStyle(Slider::TextBoxRight,false,57,20);s->setTextValueSuffix(" dB");}
   send[a].setTooltip("Selected bus send level");level[a].setTooltip("Aux master level");
   send[a].onValueChange=[this,a]{e.auxSend[selectedBus()*pulse::auxMixCount+a]=Decibels::decibelsToGain((float)send[a].getValue(),-60.f);};
   level[a].onValueChange=[this,a]{e.auxGain[a]=Decibels::decibelsToGain((float)level[a].getValue(),-60.f);};
   arm[a].setColour(TextButton::buttonOnColourId,Colour(0xff17665b));arm[a].onClick=[this,a]{if(e.auxArmed[a].load()){e.auxArmed[a]=false;}else if(e.enabled.load()&&!e.deviceFault.load()&&e.auxAvailable[a].load()){e.auxArmed[a]=true;}refresh();};
  }
 for(int c=0;c<Engine::broadcastCopyCount;++c){
   for(auto* x:std::array<Component*,5>{&copyHeading[c],&copyStatus[c],&copyRoute[c],&copyLevel[c],&copyArm[c]})addAndMakeVisible(x);
   copyHeading[c].setText("BROADCAST "+String(c+2),dontSendNotification);PulseTheme::style(copyHeading[c],12,true);PulseTheme::style(copyStatus[c],11,false,PulseTheme::muted);
   copyHeading[c].setTooltip("Copy of the broadcast output (AUX 1, after A/V delay and limiter) on another pair, e.g. a stream encoder or recorder. Never carries FOH.");
   copyRoute[c].onChange=[this,c]{if(pulse::ioui::intercept(copyRoute[c],e,1+pulse::auxMixCount+c,e.broadcastCopyPair[(size_t)c].load()))return;if(!e.setBroadcastCopyPair(c,copyRoute[c].getSelectedId()-2))AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Output route","Select an available, unused pair while audio is stopped.");refresh();};
   copyLevel[c].setSliderStyle(Slider::LinearHorizontal);copyLevel[c].setRange(-60,0,.1);copyLevel[c].setTextBoxStyle(Slider::TextBoxRight,false,57,20);copyLevel[c].setTextValueSuffix(" dB");copyLevel[c].setTooltip("Destination level");
   copyLevel[c].onValueChange=[this,c]{e.broadcastCopyGain[(size_t)c]=Decibels::decibelsToGain((float)copyLevel[c].getValue(),-60.f);};
   copyArm[c].setColour(TextButton::buttonOnColourId,Colour(0xff17665b));
   copyArm[c].onClick=[this,c]{auto& armed=e.broadcastCopyArmed[(size_t)c];if(armed.load())armed=false;else if(e.enabled.load()&&!e.deviceFault.load()&&e.broadcastCopyAvailable[(size_t)c].load())armed=true;refresh();};}
  syncSends();refresh();
 }
 void refresh(){for(int b=0;b<B;++b){auto n=names[b].isEmpty()?busName(b):names[b];if(bus.getItemText(b)!=n)bus.changeItemText(b+1,n);}
  bool live=e.enabled.load()&&!e.deviceFault.load(),locked=!e.canEditRouting();bus.setEnabled(!locked);auto outputs=e.activeChannelNames(false);const auto outputKey=pulse::ioui::key(outputs,e);bool rebuild=outputKey!=lastOutputs||masterRoute.getNumItems()==0;lastOutputs=outputKey;updateRoute(masterRoute,0,e.masterPair.load(),outputs,rebuild);masterRoute.setEnabled(!locked);
  for(int a=0;a<pulse::auxMixCount;++a){bool armed=e.auxArmed[a].load(),available=e.auxAvailable[a].load();updateRoute(routes[a],a+1,e.auxPair[a].load(),outputs,rebuild);routes[a].setEnabled(!locked);
   arm[a].setButtonText(armed?"Disarm":available?"Arm":"Unavailable");arm[a].setToggleState(armed,dontSendNotification);arm[a].setEnabled(armed||(live&&available));
   send[a].setEnabled(!armed);level[a].setEnabled(!armed);
   if(!send[a].isMouseButtonDown())send[a].setValue(Decibels::gainToDecibels(e.getAuxSend(selectedBus(),a),-60.f),dontSendNotification);
   if(!level[a].isMouseButtonDown())level[a].setValue(Decibels::gainToDecibels(e.auxGain[a].load(),-60.f),dontSendNotification);
   status[a].setText(!available?"No callback pair":!armed?"Disarmed":!live?"Armed / engine disconnected":String(Decibels::gainToDecibels(e.auxPeak[a].load(),-100.f),1)+" dBFS sample peak",dontSendNotification);
  }
  for(int c=0;c<Engine::broadcastCopyCount;++c){const bool armed=e.broadcastCopyArmed[(size_t)c].load(),available=e.broadcastCopyAvailable[(size_t)c].load(),configured=e.broadcastCopyPair[(size_t)c].load()>=0;
   updateRoute(copyRoute[c],1,e.broadcastCopyPair[(size_t)c].load(),outputs,rebuild);copyRoute[c].setEnabled(!locked);
   copyArm[c].setButtonText(armed?"Disarm":available?"Arm":"Unavailable");copyArm[c].setToggleState(armed,dontSendNotification);copyArm[c].setEnabled(armed||(live&&available));
   if(!copyLevel[c].isMouseButtonDown())copyLevel[c].setValue(Decibels::gainToDecibels(e.broadcastCopyGain[(size_t)c].load(),-60.f),dontSendNotification);
   copyStatus[c].setText(!configured?"Disabled":!available?"No callback pair":!armed?"Disarmed":!live?"Armed / engine disconnected":!e.auxArmed[0].load()?"Waiting for AUX 1 (broadcast)":String(Decibels::gainToDecibels(e.broadcastCopyPeak[(size_t)c].load(),-100.f),1)+" dBFS sample peak",dontSendNotification);}
  repaint();}
 void resized() override {auto r=getLocalBounds().reduced(8);auto row=r.removeFromTop(26);disarm.setBounds(row.removeFromRight(100).reduced(2));title.setBounds(row);note.setBounds(r.removeFromTop(38));auto m=r.removeFromTop(28);masterHeading.setBounds(m.removeFromLeft(120));masterRoute.setBounds(m.reduced(2));bus.setBounds(r.removeFromTop(26).reduced(2));for(int a=0;a<pulse::auxMixCount;++a){auto q=r.removeFromTop(106).reduced(2);auto h=q.removeFromTop(24);arm[a].setBounds(h.removeFromRight(96));heading[a].setBounds(h.removeFromLeft(55));routes[a].setBounds(h.reduced(2));auto s=q.removeFromTop(24);send[a].setBounds(s.removeFromLeft(s.getWidth()/2).reduced(2));level[a].setBounds(s.reduced(2));status[a].setBounds(q.removeFromTop(22));}
  for(int c=0;c<Engine::broadcastCopyCount;++c){auto q=r.removeFromTop(52).reduced(2);auto h=q.removeFromTop(24);copyArm[c].setBounds(h.removeFromRight(96));copyHeading[c].setBounds(h.removeFromLeft(110));copyLevel[c].setBounds(h.removeFromRight(std::min(220,h.getWidth()/2)).reduced(2));copyRoute[c].setBounds(h.reduced(2));copyStatus[c].setBounds(q.removeFromTop(22));}}
 void paint(Graphics& g) override {g.fillAll(PulseTheme::panel);}
};
