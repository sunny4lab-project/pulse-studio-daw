#pragma once
// Signal-flow inspector and diagnostics for Broadcast Control. Reads Engine state only; message thread; update() at 15 Hz.
#include "BroadcastDock.h"

// Input -> Broadcast track -> Broadcast bus -> Program Master -> Destinations, for the selected broadcast channel,
// with the actual source and tap point (FOH-follow channels tap after the FOH channel EQ/dynamics, before the FOH fader).
class BroadcastFlowInspector final : public juce::Component {
public:
 std::function<juce::String(int)> channelName,busName;std::function<int()> selected;
 explicit BroadcastFlowInspector(Engine& engine):e(engine){setInterceptsMouseClicks(false,false);}
 struct Stage{juce::String title,line1,line2;bool signal=false,warn=false;};
 std::array<Stage,5> stages()const{
  std::array<Stage,5> s;const int i=selected?selected():-1;const auto ins=e.activeChannelNames(true);
  auto inputName=[&](int k){return k>=0&&k<ins.size()?ins[k]:"Input "+juce::String(k+1);};
  if(i<0||i>=e.broadcastChannelCount()){s[0]={"Input","Select a broadcast channel","",false,false};s[1]={"Broadcast track","",""};}
  else{const auto& b=e.broadcastChannel(i);const int src=b.broadcastSource.load();
   if(src==-2&&i<e.channelCount()){const auto& c=e.ch[i];const int l=c.source.load(),r=c.rightSource.load();
    s[0]={"Input (follows FOH)",(l>=0?inputName(l)+(r>=0?" + "+inputName(r):juce::String()):juce::String("FOH channel has no input")),"Tap: after FOH EQ / dynamics, before FOH fader",bcdock::present(c.peak.load()),l<0};}
   else if(src>=0){const int r=b.broadcastRightSource.load();s[0]={"Input (own patch)",inputName(src)+(r>=0?" + "+inputName(r):juce::String()),r==src?"Same input on left and right":"Raw hardware input, broadcast only",bcdock::present(b.broadcastInputPeak.load()),r==src};}
   else s[0]={"Input","Not patched","Patch an input in Setup",false,true};
   const float fader=b.broadcastGain.load();
   s[1]={"Broadcast track",(channelName?channelName(i):juce::String("Channel ")+juce::String(i+1)),juce::String("Fader ")+bcdock::db(fader)+" dB"+(b.broadcastMute.load()?" | MUTED":"")+(b.broadcastSolo.load()?" | solo":"")+(std::abs(b.aiBroadcastGain.load()-1.f)>.01f?" | AI "+bcdock::db(b.aiBroadcastGain.load()):juce::String()),
         bcdock::present(b.broadcastPeak.load()),b.broadcastMute.load()||fader<=.00001f};
   const int bus=juce::jlimit(0,B-1,b.broadcastBus.load());
   s[2]={"Broadcast bus "+juce::String(bus+1),busName?busName(bus):juce::String(),"Gain "+bcdock::db(e.broadcastBusGain[(size_t)bus].load())+" dB"+(e.broadcastBusMute[(size_t)bus].load()?" | MUTED":"")+(e.broadcastBusInserts[(size_t)bus].active()?" | inserts":""),
         bcdock::present(std::max(e.broadcastBusL[(size_t)bus].load(),e.broadcastBusR[(size_t)bus].load())),e.broadcastBusMute[(size_t)bus].load()};}
  if(s[2].title.isEmpty())s[2]={"Broadcast bus","",""};
  juce::String chain="In "+juce::String(e.broadcastInputGainDb.load(),1)+" dB";
  if(e.broadcastEqEnabled.load())chain<<" > EQ";if(e.broadcastInserts.active(e.broadcastQualityMode.load()))chain<<" > rack";if(e.broadcastDynamicsEnabled.load())chain<<" > comp";
  chain<<" > limiter "<<juce::String(e.broadcastCeilingDb.load(),1)<<" dBTP";
  s[3]={"Program Master",chain,"Out "+bcdock::db(e.broadcastMasterGain.load())+" dB | A/V "+juce::String(e.broadcastDelayMs.load())+" ms",bcdock::present(std::max(e.broadcastProgramPeakL.load(),e.broadcastProgramPeakR.load())),e.broadcastMasterGain.load()<=.00001f};
  juce::String d1,d2;int sending=0;
  for(int d=0;d<Engine::destinationCount;++d){const auto& x=e.destinations[(size_t)d];const bool on=x.active.load()&&!x.mute.load();sending+=on;(d<2?d1:d2)<<(d%2&&d<2?"  ":d==2?"":"")<<x.name<<(on?": on":": off");if(d==0)d1<<"  ";}
  s[4]={"Destinations",d1.trim(),d2,sending>0&&bcdock::present(std::max(e.destinations[0].peakL.load(),e.destinations[0].peakR.load())),sending==0};
  return s;
 }
 void update(){pulse::DisplaySignature sig;for(const auto& st:stages())sig.text(st.title+st.line1+st.line2).flag(st.signal).flag(st.warn);gate.repaintIfChanged(*this,sig);}
 void paint(juce::Graphics& g)override{
  const auto st=stages();auto r=getLocalBounds().reduced(2);const int arrow=14,w=(r.getWidth()-arrow*4)/5;
  for(int k=0;k<5;++k){auto box=r.removeFromLeft(w);g.setColour(PulseTheme::railCard);g.fillRoundedRectangle(box.toFloat(),4);g.setColour(st[k].warn?pulse::look::c(0xfff59e0b):PulseTheme::border);g.drawRoundedRectangle(box.toFloat().reduced(.5f),4,1);
   auto t=box.reduced(6,4);auto head=t.removeFromTop(16);g.setColour(st[k].signal?PulseTheme::accent:pulse::look::c(0xff3a434c));g.fillEllipse(head.removeFromLeft(10).withSizeKeepingCentre(8,8).toFloat());head.removeFromLeft(4);
   g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(10,true));g.drawText(st[k].title.toUpperCase(),head,juce::Justification::centredLeft,true);
   g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(11));g.drawFittedText(st[k].line1,t.removeFromTop(30),juce::Justification::topLeft,2,.9f);
   g.setColour(st[k].warn?pulse::look::c(0xfff59e0b):PulseTheme::muted);g.setFont(PulseTheme::font(10));g.drawFittedText(st[k].line2,t,juce::Justification::topLeft,3,.9f);
   if(k<4){auto a=r.removeFromLeft(arrow);g.setColour(PulseTheme::muted);juce::Path p;p.addTriangle((float)a.getX()+3,(float)a.getCentreY()-5,(float)a.getX()+3,(float)a.getCentreY()+5,(float)a.getRight()-2,(float)a.getCentreY());g.fillPath(p);}}
 }
private:
 Engine& e;pulse::RepaintGate gate;
};

// Sustained-condition diagnostics. Each check must hold for a few seconds before it is reported, so meter flicker
// never raises an alarm. Message thread, ticked at the page refresh rate (about 15 Hz).
struct BroadcastDiagnostics {
 enum Level{info,warning,fault};
 struct Item{Level level;juce::String text;};
 std::vector<Item> items;
 void tick(Engine& e){
  items.clear();const double dt=1.0/15.0;
  auto held=[&](double& t,bool c,double seconds){t=c?t+dt:0.0;return t>=seconds;};
  auto* dev=e.devices.getCurrentAudioDevice();
  if(!dev||e.deviceFault.load())items.push_back({fault,dev?"Audio device fault on "+dev->getName()+" ("+dev->getTypeName()+")":juce::String("No audio device or driver available")});
  float inputs=0.f;for(int i=0;i<e.channelCount();++i)inputs=std::max(inputs,e.ch[i].peak.load());
  for(int i=0;i<e.broadcastChannelCount();++i)inputs=std::max(inputs,e.broadcastChannel(i).broadcastInputPeak.load());
  const bool inputSignal=bcdock::present(inputs);
  // Phase 6: uncompensated or unavailable Broadcast paths, A/V sync offset, crash-safe fallbacks, hardware inserts.
  {const auto r=e.broadcastLatencyReport();for(const auto& n:r.notes)items.push_back({r.fault||n.contains("later than the video")?fault:warning,n});}
  if(held(tDisarmed,inputSignal&&e.broadcastPair.load()<0,2.0))items.push_back({info,"Signal on the inputs; the Broadcast Master has No output (processing internally)"});
  for(int d=0;d<Engine::destinationCount;++d){const int p=d==0?e.broadcastPair.load():e.broadcastCopyPair[(size_t)d-1].load();const bool avail=d==0?e.broadcastAvailable.load():e.broadcastCopyAvailable[(size_t)d-1].load();
   if(dev&&p>=0&&!avail&&e.enabled.load())items.push_back({fault,e.destinations[(size_t)d].name+": "+e.targetName(p)+" unavailable on "+dev->getName()+" or used by another destination"});
   if(e.destinations[(size_t)d].clip.load())items.push_back({fault,e.destinations[(size_t)d].name+": clipping at the output"});}
  for(int i=0;i<e.broadcastChannelCount();++i){const auto& b=e.broadcastChannel(i);const int src=b.broadcastSource.load();if(src>=0&&b.broadcastRightSource.load()==src)items.push_back({warning,"Broadcast channel "+juce::String(i+1)+": same input on left and right (stereo assignment)"});}
  const bool onAir=e.enabled.load()&&!e.deviceFault.load();   // Phase 1: Broadcast processes whenever the engine runs
  const float pl=e.broadcastProgramPeakL.load(),pr=e.broadcastProgramPeakR.load(),quiet=juce::Decibels::decibelsToGain(-70.f),loud=juce::Decibels::decibelsToGain(-40.f);
  if(held(tOneSide,onAir&&((pl>loud&&pr<quiet)||(pr>loud&&pl<quiet)),2.0))items.push_back({warning,pl>pr?"Programme is left-only":"Programme is right-only"});
  if(held(tLimitHard,onAir&&e.broadcastLimiterCurrentDb.load()>6.f,3.0)||held(tLimitLong,onAir&&e.broadcastLimiterCurrentDb.load()>3.f,10.0))
   items.push_back({warning,"Limiter reducing "+juce::String(e.broadcastLimiterCurrentDb.load(),1)+" dB: lower the input gain or channel levels"});
  if(held(tSilent,onAir&&std::max(pl,pr)<quiet&&inputSignal,10.0))items.push_back({fault,"Programme silent while inputs have signal: check broadcast faders, bus mutes and the program mute"});
  if(onAir&&(e.broadcastMasterMute.load()||e.broadcastMasterGain.load()<=.00001f))items.push_back({warning,"Broadcast Master muted (Main is not affected)"});
  if(e.returnLeft.load()>=0&&e.enabled.load()&&held(tReturn,!bcdock::present(std::max(e.returnPeakL.load(),e.returnPeakR.load())),10.0))items.push_back({warning,"Return input silent: reception of "+e.destinations[(size_t)juce::jlimit(0,Engine::destinationCount-1,e.monitorDestinationIndex.load())].name+" is not confirmed"});
  if(items.empty())items.push_back({info,onAir?"No problems detected":"Audio engine disconnected"});
 }
 int count(Level l)const{int n=0;for(const auto& i:items)n+=i.level==l;return n;}
private:
 double tDisarmed=0,tOneSide=0,tLimitHard=0,tLimitLong=0,tSilent=0,tReturn=0;
};

// The collapsible dock: section tabs, a status summary that stays visible when collapsed, and the sections.
// The page lays its existing EQ / compressor controls into processingArea().
class BroadcastDock final : public juce::Component {
public:
 enum Section{outputs,controlRoom,processing,flow,diagnostics};
 std::function<void()> onLayoutChange,onRack;std::function<juce::String()> processingReadout;
 BroadcastDock(Engine& engine):e(engine),room(engine),inspector(engine){
  for(int d=0;d<Engine::destinationCount;++d)addChildComponent(rows.add(new BroadcastDestinationRow(engine,d)));
  addChildComponent(room);addChildComponent(inspector);addChildComponent(diagnosticsText);addChildComponent(quality);addChildComponent(rack);addChildComponent(processingText);addChildComponent(avAuto);addChildComponent(videoMs);addChildComponent(resync);
  const char* names[]={"Outputs","Control Room","Processing","Signal flow","Diagnostics"};
  for(int i=0;i<5;++i){auto* t=tabs.add(new juce::TextButton(names[i]));addAndMakeVisible(t);t->setClickingTogglesState(true);t->setRadioGroupId(7302);
   t->setColour(juce::TextButton::buttonOnColourId,PulseTheme::active);t->onClick=[this,i]{userChose=true;if(section==i&&expanded){expanded=false;}else{section=(Section)i;expanded=true;}layout();if(onLayoutChange)onLayoutChange();};}
  addAndMakeVisible(collapse);collapse.onClick=[this]{userChose=true;expanded=!expanded;layout();if(onLayoutChange)onLayoutChange();};collapse.setTooltip("Show or hide the dock");
  addAndMakeVisible(summary);PulseTheme::style(summary,10,false,PulseTheme::muted);summary.setJustificationType(juce::Justification::centredRight);
  PulseTheme::style(diagnosticsText,11,false,PulseTheme::text);diagnosticsText.setJustificationType(juce::Justification::topLeft);
  PulseTheme::style(processingText,10,false,PulseTheme::muted);processingText.setJustificationType(juce::Justification::topLeft);
  quality.setClickingTogglesState(true);quality.setTooltip("Broadcast Low latency (default): latency plug-ins in every Broadcast rack are bypassed and listed. "
   "Broadcast Compensated: they run, and Broadcast tracks, buses and sends are aligned sample-accurately; the added delay is shown below and never reaches Main. Change with audio stopped.");
  quality.onClick=[this]{if(!e.setBroadcastCompensated(quality.getToggleState()))quality.setToggleState(e.broadcastQualityMode.load(),juce::dontSendNotification);refresh();};
  rack.onClick=[this]{if(onRack)onRack();};rack.setTooltip("Open the Program Master plug-in rack");
  // Phase 6 A/V sync: Manual keeps the A/V delay slider; Auto computes it from the video path delay entered here.
  avAuto.setClickingTogglesState(true);avAuto.setTooltip("A/V Auto: the A/V delay becomes video delay minus the audio path (device latency and Broadcast processing). Change with audio stopped.");
  avAuto.onClick=[this]{if(!e.setBroadcastAvSync(avAuto.getToggleState(),(int)videoMs.getValue()))avAuto.setToggleState(e.broadcastAvAuto.load(),juce::dontSendNotification);refresh();};
  videoMs.setSliderStyle(juce::Slider::IncDecButtons);videoMs.setTextBoxStyle(juce::Slider::TextBoxLeft,false,64,22);videoMs.setRange(0,Engine::maxVideoDelayMs,1);videoMs.setTextValueSuffix(" ms video");
  videoMs.setTooltip("Video path delay (camera to programme output), used by A/V Auto");videoMs.setValue(e.broadcastVideoDelayMs.load(),juce::dontSendNotification);
  videoMs.onValueChange=[this]{if(!e.setBroadcastAvSync(e.broadcastAvAuto.load(),(int)videoMs.getValue()))videoMs.setValue(e.broadcastVideoDelayMs.load(),juce::dontSendNotification);};
  resync.setTooltip("Apply the computed A/V delay now. While the Broadcast Master is on a physical output it is silent for the new delay length.");resync.onClick=[this]{e.requestAvResync();refresh();};
  layout();
 }
 int preferredHeight(bool compact)const{return expanded?(compact?186:214):32;}
 bool isExpanded()const{return expanded;}
 Section current()const{return section;}
 void show(Section s){section=s;expanded=true;userChose=true;layout();if(onLayoutChange)onLayoutChange();}
  // PH12 unified mixer: the dock starts collapsed at every size so the channel bank gets the height; its status line stays visible.
 void adaptTo(bool){if(!userChose&&expanded){expanded=false;layout();}}
 // In the parent's coordinates, for controls the page owns and lays out on top of the dock.
 juce::Rectangle<int> processingArea()const{return expanded&&section==processing?processingBounds+getPosition():juce::Rectangle<int>();}
 juce::Rectangle<int> logArea()const{return expanded&&section==diagnostics?logBounds+getPosition():juce::Rectangle<int>();}
 void refresh(){
  diag.tick(e);
  const bool ret=room.returnPresent();for(auto* r:rows)r->refresh(ret);room.refresh();inspector.update();
  juce::String d;for(const auto& it:diag.items)d<<(it.level==BroadcastDiagnostics::fault?"FAULT  ":it.level==BroadcastDiagnostics::warning?"Check  ":"OK  ")<<it.text<<"\n";diagnosticsText.setText(d.trim(),juce::dontSendNotification);
  quality.setToggleState(e.broadcastQualityMode.load(),juce::dontSendNotification);quality.setButtonText(e.broadcastQualityMode.load()?"Broadcast: Compensated":"Broadcast: Low latency");quality.setEnabled(e.canEditInserts());
  avAuto.setToggleState(e.broadcastAvAuto.load(),juce::dontSendNotification);avAuto.setButtonText(e.broadcastAvAuto.load()?"A/V: Auto":"A/V: Manual");avAuto.setEnabled(e.canEditInserts());videoMs.setEnabled(e.canEditInserts()&&e.broadcastAvAuto.load());
  if(!videoMs.isMouseButtonDown())videoMs.setValue(e.broadcastVideoDelayMs.load(),juce::dontSendNotification);resync.setEnabled(e.broadcastAvAuto.load());
  {const auto r=e.broadcastLatencyReport();
   juce::String t=(processingReadout?processingReadout()+"\n":juce::String())+"Latency: limiter "+juce::String(r.ms(r.limiter),2)+" ms, look-ahead "+juce::String(r.ms(r.dynamics),2)+" ms"
    +(r.compensated?", rack "+juce::String(r.ms(r.master),2)+" ms, alignment "+juce::String(r.channelAlign+r.busAlign)+" smp ("+juce::String(r.ms(r.channelAlign+r.busAlign),2)+" ms)":", rack 0 ms (low latency)")
    +", A/V delay "+juce::String(r.ms(r.avDelay),1)+" ms"+(r.avAuto?" (auto, offset "+juce::String(r.ms(r.residual),2)+" ms)":juce::String());
   if(!r.notes.isEmpty())t<<"\n"<<(r.notes.size()>1?juce::String(r.notes.size())+" latency notes. First: ":juce::String())<<r.notes[0];
   processingText.setText(t,juce::dontSendNotification);processingText.setColour(juce::Label::textColourId,r.fault||r.avClamped?pulse::look::c(0xfff59e0b):PulseTheme::muted);}
  const int faults=diag.count(BroadcastDiagnostics::fault),warns=diag.count(BroadcastDiagnostics::warning);
  juce::String s;for(int i=0;i<Engine::destinationCount;++i){const auto& x=e.destinations[(size_t)i];s<<x.name<<(x.active.load()?(x.mute.load()?" muted":" on"):" off")<<"   ";}
  s<<"|   Monitor "<<(e.monitorPair.load()<0&&e.headphonePair.load()<0?"off":e.monitorAvailable.load()||e.headphoneAvailable.load()?"on":"unavailable")<<"   |   "<<(faults?juce::String(faults)+" fault"+(faults>1?"s":"")+"  ":juce::String())<<(warns?juce::String(warns)+" check"+(warns>1?"s":""):faults?juce::String():juce::String("no problems"));
  summary.setText(s,juce::dontSendNotification);summary.setColour(juce::Label::textColourId,faults?pulse::look::c(0xfffb7185):warns?pulse::look::c(0xfff59e0b):PulseTheme::muted);
  tabs[diagnostics]->setButtonText(faults+warns?"Diagnostics ("+juce::String(faults+warns)+")":"Diagnostics");
 }
 void paint(juce::Graphics& g)override{g.setColour(PulseTheme::panel);g.fillRoundedRectangle(getLocalBounds().toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),5,1);}
 void resized()override{layout();}
 BroadcastDestinationRow& destinationRow(int d){return *rows[d];}
 BroadcastControlRoom& monitorPanel(){return room;}
 BroadcastFlowInspector& flowInspector(){return inspector;}
 const BroadcastDiagnostics& diagnosticsState()const{return diag;}
 void setQualityForTest(bool on){quality.setToggleState(on,juce::dontSendNotification);quality.onClick();}
private:
 void layout(){
  auto r=getLocalBounds().reduced(6,4);auto head=r.removeFromTop(24);
  collapse.setButtonText(expanded?"Hide":"Show");collapse.setBounds(head.removeFromRight(52).reduced(1));
  const int tabW=std::min(112,head.getWidth()/8);for(int i=0;i<tabs.size();++i){tabs[i]->setBounds(head.removeFromLeft(i==1||i==4?tabW+12:tabW).reduced(1));tabs[i]->setToggleState(expanded&&section==i,juce::dontSendNotification);}
  summary.setBounds(head.reduced(4,0));
  for(auto* c:rows)c->setVisible(false);for(auto* c:std::array<juce::Component*,9>{&room,&inspector,&diagnosticsText,&quality,&rack,&processingText,&avAuto,&videoMs,&resync})c->setVisible(false);
  processingBounds={};logBounds={};
  if(!expanded)return;
  r.removeFromTop(4);
  switch(section){
   case outputs:{const int w=r.getWidth()/Engine::destinationCount;for(auto* c:rows){c->setVisible(true);c->setBounds(r.removeFromLeft(w).reduced(2,0));}break;}
   case controlRoom:room.setVisible(true);room.setBounds(r);break;
   case processing:{auto side=r.removeFromRight(std::min(340,r.getWidth()/3));quality.setVisible(true);rack.setVisible(true);processingText.setVisible(true);
    auto top=side.removeFromTop(26);quality.setBounds(top.removeFromLeft(top.getWidth()/2).reduced(1));rack.setBounds(top.reduced(1));
    avAuto.setVisible(true);videoMs.setVisible(true);resync.setVisible(true);
    auto av=side.removeFromTop(26);avAuto.setBounds(av.removeFromLeft(av.getWidth()*3/10).reduced(1));resync.setBounds(av.removeFromRight(av.getWidth()*3/10).reduced(1));videoMs.setBounds(av.reduced(1));
    processingText.setBounds(side.reduced(2));processingBounds=r;break;}
   case flow:inspector.setVisible(true);inspector.setBounds(r);break;
   case diagnostics:logBounds=r.removeFromRight(std::min(420,r.getWidth()*2/5));diagnosticsText.setVisible(true);diagnosticsText.setBounds(r);break;}
 }
 Engine& e;juce::OwnedArray<BroadcastDestinationRow> rows;BroadcastControlRoom room;BroadcastFlowInspector inspector;BroadcastDiagnostics diag;
 juce::OwnedArray<juce::TextButton> tabs;juce::TextButton collapse{"Hide"},quality{"Mode: Live"},rack{"Program rack"},avAuto{"A/V: Manual"},resync{"Re-sync"};juce::Slider videoMs;juce::Label summary,diagnosticsText,processingText;
 Section section=outputs;bool expanded=true,userChose=false,adapted=false;juce::Rectangle<int> processingBounds,logBounds;
};
