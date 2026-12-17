#pragma once
// Phase 4 Routing > "Buses & flow": bus outputs (Main / bus / none), bus direct hardware outputs (stereo or mono) with
// no arming (Phase 1), pre/post-fader sends, signal-flow inspection with activity, sidechain keys, latency report, warnings,
// routing presets, loopback inputs and the routing lock. Every edit goes through the engine's guarded setters.
#include "../MixerStrip.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/WorkspaceCards.h"
#include "../UI/RepaintGate.h"
class SignalFlowPage : public juce::Component {
 Engine& e;juce::OwnedArray<Strip>& strips;std::array<juce::String,B>& names;
 struct BusRow{juce::ComboBox output,direct;juce::TextButton fx{"FX pre"};std::array<juce::TextButton,pulse::auxMixCount> aux;};
 std::array<BusRow,B> rows;
 juce::ComboBox channel,key,insertSlot,insertKey,preset,loopIn,loopOut;juce::TextButton store{"Store"},recall{"Recall"},lock{"Routing lock"},declare{"Declare loopback"};
 juce::Label channelLabel,keyLabel,insertLabel,presetLabel,loopLabel;
 juce::Rectangle<int> busCard,flowCard,detailCard;juce::StringArray inputs,outputs,paths,warnings;Engine::LatencyReport latency;
 bool updating=false;int lastStrips=-1;pulse::RepaintGate gate;
 // Phase 3: the default view shows each bus going to its Master. Direct hardware outputs, nested buses, pre-fader sends,
 // sidechain keys, presets and loopbacks appear with "Advanced routing", or automatically while any of them is in use.
 juce::TextButton advancedToggle{"Advanced routing"};bool shownAdvanced=true;
 bool advancedInUse()const{for(int b=0;b<B;++b){if(e.busOutput[(size_t)b].load()!=pulse::routing::toMain||e.busDirect[(size_t)b].first.load()>=0||e.fxSendPre[(size_t)b].load())return true;
   for(int a=0;a<pulse::auxMixCount;++a)if(e.auxSendPre[(size_t)(b*pulse::auxMixCount+a)].load())return true;}
  for(int c=0;c<e.channelCount();++c)if(e.ch[c].keySource.load()>=0)return true;return !e.loopbacks.empty();}
public:
 bool advancedShown()const{return advancedToggle.getToggleState()||advancedInUse();}
 void setAdvancedForTest(bool on){advancedToggle.setToggleState(on,juce::dontSendNotification);resized();}
 bool directVisibleForTest(int b)const{return rows[(size_t)b].direct.isVisible();}
private:
 juce::String bus(int b)const{return names[(size_t)b].isNotEmpty()?names[(size_t)b]:busName(b);}
 int selectedChannel()const{return channel.getSelectedId()-1;}
 void refuse(const juce::String& title,const juce::String& error){if(error.isNotEmpty())juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,title,error);}
 static void fillInputs(juce::ComboBox& box,const juce::StringArray& list,const juce::String& none){box.clear(juce::dontSendNotification);box.addItem(none,1);for(int i=0;i<list.size();++i)box.addItem(list[i],i+2);}
 void select(juce::ComboBox& box,int id){if(id>0&&box.indexOfItemId(id)<0)box.addItem("Input "+juce::String(id-1)+" (unavailable)",id);box.setSelectedId(id,juce::dontSendNotification);}
 void rebuildDevice(){
  inputs=e.activeChannelNames(true);outputs=e.activeChannelNames(false);
  for(int b=0;b<B;++b){auto& r=rows[(size_t)b];r.output.clear(juce::dontSendNotification);r.output.addItem("Main Master",1);r.output.addItem("No output (direct only)",2);
   for(int t=0;t<B;++t)if(t!=b)r.output.addItem("> "+bus(t),t+3);
   r.direct.clear(juce::dontSendNotification);r.direct.addItem("No direct out",1);
   for(int o=0;o+1<outputs.size();o+=2)r.direct.addItem("Stereo "+juce::String(o+1)+"/"+juce::String(o+2),2+2*o);
   for(int o=0;o<outputs.size();++o)r.direct.addItem("Mono "+outputs[o],3+2*o);}
  fillInputs(key,inputs,"Own signal (internal)");fillInputs(insertKey,inputs,"Silent key");fillInputs(loopIn,inputs,"Select input");
  loopOut.clear(juce::dontSendNotification);loopOut.addItem("Not a loopback",1);for(int o=0;o<outputs.size();++o)loopOut.addItem(outputs[o],o+2);}
 void syncControls(){
  updating=true;const bool editable=e.canEditRouting();
  for(int b=0;b<B;++b){auto& r=rows[(size_t)b];const int t=e.busOutput[(size_t)b].load();r.output.setSelectedId(t==pulse::routing::toMain?1:t==pulse::routing::toNone?2:t+3,juce::dontSendNotification);
   const int f=e.busDirect[(size_t)b].first.load();const bool mono=e.busDirect[(size_t)b].mono.load();const int id=f<0?1:mono?3+2*f:2+2*f;
   if(id>1&&r.direct.indexOfItemId(id)<0)r.direct.addItem((mono?"Mono "+juce::String(f+1):"Stereo "+juce::String(f+1)+"/"+juce::String(f+2))+" (unavailable)",id);r.direct.setSelectedId(id,juce::dontSendNotification);
   r.fx.setToggleState(e.fxSendPre[(size_t)b].load(),juce::dontSendNotification);
   for(int a=0;a<pulse::auxMixCount;++a)r.aux[(size_t)a].setToggleState(e.auxSendPre[(size_t)(b*pulse::auxMixCount+a)].load(),juce::dontSendNotification);
   for(auto* c:std::array<juce::Component*,3>{&r.output,&r.direct,&r.fx})c->setEnabled(editable);for(auto& x:r.aux)x.setEnabled(editable);}
  if(strips.size()!=lastStrips){lastStrips=strips.size();const int keep=selectedChannel();channel.clear(juce::dontSendNotification);for(int i=0;i<strips.size();++i)channel.addItem(strips[i]->name.getText(),i+1);
   channel.setSelectedId(juce::jlimit(0,strips.size(),keep>=0?keep+1:1),juce::dontSendNotification);}
  const int c=selectedChannel();key.setEnabled(editable&&c>=0);insertSlot.setEnabled(editable&&c>=0);insertKey.setEnabled(editable&&c>=0);
  if(c>=0&&c<e.channelCount()){select(key,e.ch[c].keySource.load()+2);
   if(!insertSlot.isPopupActive()){const int keepSlot=insertSlot.getSelectedId();insertSlot.clear(juce::dontSendNotification);
    for(int s=0;s<pulse::insertsPerRack;++s)if(auto& p=e.channelInserts[c].slots[(size_t)s].plugin;p&&pulse::supportsSidechain(*p))insertSlot.addItem("Insert "+juce::String(s+1)+": "+p->getName(),s+1);
    insertSlot.setSelectedId(insertSlot.indexOfItemId(keepSlot)>=0?keepSlot:insertSlot.getItemId(0),juce::dontSendNotification);}
   if(const int s=insertSlot.getSelectedId()-1;s>=0)select(insertKey,e.channelInserts[c].slots[(size_t)s].keySource.load()+2);}
  lock.setToggleState(e.routingLock.load(),juce::dontSendNotification);lock.setEnabled(e.routingLock.load()||e.canEditInserts());
  store.setEnabled(e.canEditInserts());recall.setEnabled(editable);declare.setEnabled(editable);
  {const int keep=preset.getSelectedId();preset.clear(juce::dontSendNotification);for(int i=0;i<pulse::routing::presetCount;++i){const auto& p=e.routingPresets[(size_t)i];preset.addItem(juce::String(i+1)+". "+(p.used?p.name:juce::String("Empty")),i+1);}preset.setSelectedId(keep>0?keep:1,juce::dontSendNotification);}
  updating=false;}
public:
 SignalFlowPage(Engine& eng,juce::OwnedArray<Strip>& s,std::array<juce::String,B>& n):e(eng),strips(s),names(n){
  setOpaque(true);
  addAndMakeVisible(advancedToggle);advancedToggle.setClickingTogglesState(true);advancedToggle.setTooltip("Show direct hardware outputs, nested bus routing, pre-fader sends, sidechain keys, presets and loopbacks. Shown automatically while any of them is in use.");
  advancedToggle.onClick=[this]{resized();repaint();};
  for(int b=0;b<B;++b){auto& r=rows[(size_t)b];
   for(auto* c:std::array<juce::Component*,3>{&r.output,&r.direct,&r.fx})addAndMakeVisible(c);
   r.output.setTooltip("Where "+bus(b)+" goes: the Main mix, another bus (subgroup) or nowhere except its direct output.");
   r.direct.setTooltip("Post-fader copy of the bus on its own hardware output. It plays as soon as an output is assigned.");

   r.fx.setClickingTogglesState(false);r.fx.setTooltip("Reverb and delay sends pre-fader (on) or post-fader (off).");
   for(int a=0;a<pulse::auxMixCount;++a){auto& x=r.aux[(size_t)a];x.setButtonText("A"+juce::String(a+1)+" pre");x.setClickingTogglesState(false);x.setTooltip("AUX "+juce::String(a+1)+" send pre-fader (on) or post-fader (off).");addAndMakeVisible(x);
    x.onClick=[this,b,a]{if(!e.setAuxSendPre(b,a,!e.auxSendPre[(size_t)(b*pulse::auxMixCount+a)].load()))refuse("Sends",Engine::routingLockedMessage());syncControls();};}
   r.output.onChange=[this,b]{if(updating)return;const int id=rows[(size_t)b].output.getSelectedId();refuse("Bus output",e.setBusOutput(b,id==1?pulse::routing::toMain:id==2?pulse::routing::toNone:id-3));refresh();};
   r.direct.onChange=[this,b]{if(updating)return;const int id=rows[(size_t)b].direct.getSelectedId();const int f=id<=1?-1:(id-2)/2;const bool mono=id>1&&(id%2)==1;refuse("Direct output",e.setBusDirect(b,f,mono));refresh();};
   r.fx.onClick=[this,b]{if(!e.setFxSendPre(b,!e.fxSendPre[(size_t)b].load()))refuse("Sends",Engine::routingLockedMessage());syncControls();};}
  for(auto* c:std::array<juce::Component*,16>{&channel,&key,&insertSlot,&insertKey,&preset,&loopIn,&loopOut,&store,&recall,&lock,&declare,&channelLabel,&keyLabel,&insertLabel,&presetLabel,&loopLabel})addAndMakeVisible(c);
  channelLabel.setText("Channel",juce::dontSendNotification);keyLabel.setText("Compressor key",juce::dontSendNotification);insertLabel.setText("Insert sidechain",juce::dontSendNotification);
  presetLabel.setText("Routing preset",juce::dontSendNotification);loopLabel.setText("Loopback input",juce::dontSendNotification);
  for(auto* l:{&channelLabel,&keyLabel,&insertLabel,&presetLabel,&loopLabel})PulseTheme::style(*l,11,false,PulseTheme::muted);
  channel.onChange=[this]{if(!updating){syncControls();refresh();}};
  key.onChange=[this]{if(updating)return;if(!e.setChannelKey(selectedChannel(),key.getSelectedId()-2))refuse("Sidechain",Engine::routingLockedMessage());refresh();};
  insertSlot.onChange=[this]{if(!updating)syncControls();};
  insertKey.onChange=[this]{if(updating)return;const int c=selectedChannel(),s=insertSlot.getSelectedId()-1;if(c>=0&&s>=0)refuse("Sidechain",e.setInsertKey(c,s,insertKey.getSelectedId()-2));refresh();};
  store.onClick=[this]{const int i=preset.getSelectedId()-1;if(!e.canEditInserts()){refuse("Routing preset","Stop playback and recording before storing a preset.");return;}
   auto* w=new juce::AlertWindow("Store routing preset","Name for preset "+juce::String(i+1),juce::AlertWindow::NoIcon);w->addTextEditor("name",e.routingPresets[(size_t)i].used?e.routingPresets[(size_t)i].name:"Routing "+juce::String(i+1));
   w->addButton("Store",1);w->addButton("Cancel",0);w->enterModalState(true,juce::ModalCallbackFunction::create([this,w,i](int r){if(r==1)e.storeRoutingPreset(i,w->getTextEditorContents("name"));refresh();}),true);};
  recall.onClick=[this]{juce::String error;const auto notes=e.recallRoutingPreset(preset.getSelectedId()-1,error);
   if(error.isNotEmpty())refuse("Routing preset",error);else juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon,"Routing preset","Recalled."+(notes.isEmpty()?juce::String():"\n\n"+notes.joinIntoString("\n")));
   for(auto* s:strips){s->input.setSelectedId(s->c.source.load()+2,juce::dontSendNotification);s->rightInput.setSelectedId(s->c.rightSource.load()+2,juce::dontSendNotification);s->group.setSelectedId(s->c.bus.load()+1,juce::dontSendNotification);}refresh();};
  lock.setClickingTogglesState(false);lock.setTooltip("Refuses every routing change until released, even with audio stopped. Recording always locks routing; playback locks bus outputs, inserts and presets (channel input and bus changes stay available).");
  
  lock.onClick=[this]{if(e.routingLock.load())e.routingLock=false;else if(e.canEditInserts())e.routingLock=true;refresh();};
  declare.onClick=[this]{const int in=loopIn.getSelectedId()-2;if(in<0){refuse("Loopback","Select the input that carries the loopback.");return;}refuse("Loopback",e.declareLoopback(in,loopOut.getSelectedId()-2));refresh();};
  rebuildDevice();syncControls();
 }
 void refresh(){if(advancedShown()!=shownAdvanced){resized();repaint();}
  if(e.activeChannelNames(true)!=inputs||e.activeChannelNames(false)!=outputs)rebuildDevice();
  bool popup=false;for(auto* c:getChildren())if(auto* b=dynamic_cast<juce::ComboBox*>(c))popup|=b->isPopupActive();
  if(!popup)syncControls();
  juce::StringArray channelNames;for(auto* x:strips)channelNames.add(x->name.getText());paths=e.signalPaths(selectedChannel(),&names,&channelNames);warnings=e.routingWarnings();latency=e.latencyReport();
  pulse::DisplaySignature s;s.flag(e.routingLock.load()).text(paths.joinIntoString("|")).text(warnings.joinIntoString("|")).integer(latency.total).flag(latency.compensated);
  for(int b=0;b<B;++b)s.integer((int)(e.busPeak[b].load()*40.f)).integer((int)(e.busDirect[(size_t)b].peakL.load()*40.f)).flag(e.busDirect[(size_t)b].active.load());
  if(const int c=selectedChannel();c>=0&&c<e.channelCount()){const int src=e.ch[c].source.load();s.integer((int)(e.ch[c].peak.load()*40.f)).integer(src>=0&&src<pulse::routing::activityInputs?(int)(e.inputActivity[(size_t)src].load()*40.f):0);}
  s.integer((int)(e.masterLeft.load()*40.f));
  gate.repaintIfChanged(*this,s);}
 void paint(juce::Graphics& g)override{
  g.fillAll(PulseTheme::bgPrimary);pulseui::card(g,busCard,shownAdvanced?"Bus outputs, direct outputs and sends":"Bus outputs");pulseui::card(g,flowCard,"Signal flow");pulseui::card(g,detailCard,"Latency, warnings and presets");
  auto head=busCard.reduced(8).withTrimmedTop(30).removeFromTop(18);g.setFont(PulseTheme::font(10));g.setColour(PulseTheme::muted);
  if(shownAdvanced)for(auto [text,share]:std::array<std::pair<const char*,int>,5>{{{"Bus",14},{"Output",22},{"Direct output",24},{"Sends (pre when lit)",30},{"Activity",10}}}){g.drawText(text,head.removeFromLeft(busCard.getWidth()*share/100),juce::Justification::centredLeft);}
  else{for(auto [text,share]:std::array<std::pair<const char*,int>,2>{{{"Bus",14},{"Output",22}}})g.drawText(text,head.removeFromLeft(busCard.getWidth()*share/100),juce::Justification::centredLeft);
   auto act=head.removeFromRight(busCard.getWidth()*10/100);g.drawText("Each bus feeds its Master. Broadcast buses feed the Broadcast Master.",head,juce::Justification::centredLeft);g.drawText("Activity",act,juce::Justification::centredLeft);}
  for(int b=0;b<B;++b){const auto row=rows[(size_t)b].output.getBounds();if(row.isEmpty())continue;g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(11));
   g.drawFittedText(bus(b),busCard.getX()+8,row.getY(),busCard.getWidth()*14/100-4,row.getHeight(),juce::Justification::centredLeft,1);
   auto m=juce::Rectangle<int>(busCard.getRight()-busCard.getWidth()*10/100,row.getY()+3,busCard.getWidth()*10/100-10,row.getHeight()-6);
   if(!shownAdvanced){pulseui::meter(g,m.withSizeKeepingCentre(m.getWidth(),std::max(4,m.getHeight()/2)),e.busPeak[b].load());continue;}pulseui::meter(g,m.removeFromTop(m.getHeight()/2),e.busPeak[b].load());pulseui::meter(g,m,e.busDirect[(size_t)b].active.load()?std::max(e.busDirect[(size_t)b].peakL.load(),e.busDirect[(size_t)b].peakR.load()):0.f);}
  auto f=flowCard.reduced(8).withTrimmedTop(100);g.setFont(PulseTheme::font(11));
  if(const int c=selectedChannel();c>=0&&c<e.channelCount()){const int src=e.ch[c].source.load();
   auto act=f.removeFromTop(20);g.setColour(PulseTheme::muted);g.drawText("Input",act.removeFromLeft(44),juce::Justification::centredLeft);pulseui::meter(g,act.removeFromLeft(act.getWidth()/3-8).reduced(0,5),src>=0&&src<pulse::routing::activityInputs?e.inputActivity[(size_t)src].load():0.f);
   g.drawText("  Channel",act.removeFromLeft(60),juce::Justification::centredLeft);pulseui::meter(g,act.removeFromLeft(act.getWidth()/2-8).reduced(0,5),e.ch[c].postPeak.load());
   g.drawText("  Main",act.removeFromLeft(44),juce::Justification::centredLeft);pulseui::meter(g,act.reduced(0,5),std::max(e.masterLeft.load(),e.masterRight.load()));}
  g.setColour(PulseTheme::text);if(paths.isEmpty())paths.add("Select a channel with an input to inspect its signal flow.");
  for(auto& p:paths){if(f.getHeight()<18)break;g.setColour(p.endsWith("(no output)")?PulseTheme::muted:PulseTheme::cyan);g.drawFittedText(p,f.removeFromTop(19),juce::Justification::centredLeft,1);}
  auto d=detailCard.reduced(8).withTrimmedTop(32);
  pulseui::kv(g,d.removeFromTop(22),"Mode",latency.compensated?"Compensated (plug-in delay compensation on)":"Low latency (latency plug-ins bypassed)");
  pulseui::kv(g,d.removeFromTop(22),"Main path latency",juce::String(latency.total)+" samples ("+juce::String(latency.total*1000.0/std::max(8000.0,e.rate.load()),2)+" ms) + device "+juce::String(latency.inputLatency)+" in / "+juce::String(latency.outputLatency)+" out");
  if(const int c=selectedChannel();c>=0)for(auto& l:latency.channels)if(l.channel==c){pulseui::kv(g,d.removeFromTop(22),"Selected channel","inserts "+juce::String(l.plugin)+" + alignment "+juce::String(l.compensation)+" + buses "+juce::String(l.buses)+" = "+juce::String(l.total)+" samples");break;}
  d.removeFromTop(6);g.setFont(PulseTheme::font(11,true));g.setColour(warnings.isEmpty()?PulseTheme::cyan:pulse::look::c(0xffe0a340));g.drawText(warnings.isEmpty()?"No routing warnings":juce::String(warnings.size())+" routing warning"+(warnings.size()==1?"":"s"),d.removeFromTop(20),juce::Justification::centredLeft);
  g.setFont(PulseTheme::font(11));g.setColour(PulseTheme::text);auto notes=warnings;notes.addArray(latency.notes);
  const int listHeight=std::max(0,d.getHeight()-96);auto list=d.removeFromTop(listHeight);for(auto& w:notes){if(list.getHeight()<17)break;g.drawFittedText(w,list.removeFromTop(17),juce::Justification::centredLeft,1);}}
 void resized()override{
  const bool adv=advancedShown();shownAdvanced=adv;
  for(auto& x:rows){x.direct.setVisible(adv);x.fx.setVisible(adv);for(auto& s:x.aux)s.setVisible(adv);}
  for(auto* c:std::array<juce::Component*,14>{&key,&keyLabel,&insertSlot,&insertKey,&insertLabel,&preset,&presetLabel,&store,&recall,&loopIn,&loopOut,&loopLabel,&declare,&channelLabel})c->setVisible(adv||c==&channelLabel);
  auto a=getLocalBounds().reduced(4);busCard=a.removeFromLeft(a.getWidth()*56/100);a.removeFromLeft(8);flowCard=a.removeFromTop(a.getHeight()*45/100);a.removeFromTop(8);detailCard=a;
  advancedToggle.setBounds(busCard.getRight()-150,busCard.getY()+5,142,22);
  auto r=busCard.reduced(8).withTrimmedTop(50);const int h=std::max(20,std::min(30,r.getHeight()/B));const int w=busCard.getWidth();
  for(int b=0;b<B;++b){auto row=r.removeFromTop(h);auto& x=rows[(size_t)b];row.removeFromLeft(w*14/100);x.output.setBounds(row.removeFromLeft(w*22/100).reduced(2,2));
   auto direct=row.removeFromLeft(w*24/100);x.direct.setBounds(direct.reduced(2,2));
   auto sends=row.removeFromLeft(w*30/100);const int cell=sends.getWidth()/(pulse::auxMixCount+1);for(auto& s:x.aux)s.setBounds(sends.removeFromLeft(cell).reduced(1,2));x.fx.setBounds(sends.reduced(1,2));}
  auto f=flowCard.reduced(8).withTrimmedTop(32);auto line=f.removeFromTop(26);channelLabel.setBounds(line.removeFromLeft(58));channel.setBounds(line.removeFromLeft(line.getWidth()/2).reduced(2,1));keyLabel.setBounds(line.removeFromLeft(96));key.setBounds(line.reduced(2,1));
  line=f.removeFromTop(26);insertLabel.setBounds(line.removeFromLeft(96));insertSlot.setBounds(line.removeFromLeft(line.getWidth()/2).reduced(2,1));insertKey.setBounds(line.reduced(2,1));
  auto d=detailCard.reduced(8);auto bottom=d.removeFromBottom(90);
  line=bottom.removeFromTop(28);presetLabel.setBounds(line.removeFromLeft(96));recall.setBounds(line.removeFromRight(64).reduced(2,1));store.setBounds(line.removeFromRight(64).reduced(2,1));preset.setBounds(line.reduced(2,1));
  line=bottom.removeFromTop(28);loopLabel.setBounds(line.removeFromLeft(96));declare.setBounds(line.removeFromRight(128).reduced(2,1));loopIn.setBounds(line.removeFromLeft(line.getWidth()/2).reduced(2,1));loopOut.setBounds(line.reduced(2,1));
  line=bottom.removeFromTop(28);lock.setBounds(line.removeFromLeft(140).reduced(2,1));}
};
