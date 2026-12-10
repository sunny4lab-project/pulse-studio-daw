#pragma once
// Broadcast Control lower dock: Output Manager, Control Room, Processing, Signal flow and Diagnostics.
// Collapsible; the header always shows destination and monitoring status. Message thread only; update() at 15 Hz.
// Nothing here processes audio: every control writes an existing Engine atomic or calls an Engine setter.
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/RepaintGate.h"

namespace bcdock {
inline juce::String db(float gain){return gain<=.00001f?juce::String("-inf"):juce::String(juce::Decibels::gainToDecibels(gain),1);}
inline bool present(float peak){return peak>juce::Decibels::decibelsToGain(-60.f);}
inline void meterPair(juce::Graphics& g,juce::Rectangle<int> r,float l,float rr){
 for(int c=0;c<2;++c){auto bar=r.removeFromTop(r.getHeight()/(2-c)).reduced(0,1);g.setColour(juce::Colour(0xff070b0f));g.fillRect(bar);
  const float v=c?rr:l,n=juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(v,-60.f)+60.f)/60.f);
  g.setColour(v>=.999f?juce::Colour(0xfffb7185):n>37.f/48.f?juce::Colour(0xfff59e0b):PulseTheme::accent);g.fillRect(bar.withWidth((int)std::lround(n*bar.getWidth())));}
}
}

// One Broadcast destination: name, device/backend, real channel names, mono/stereo, trim, mute, arming, meters, status.
class BroadcastDestinationRow final : public juce::Component {
public:
 BroadcastDestinationRow(Engine& engine,int destination):e(engine),d(destination){
  for(auto* c:std::array<juce::Component*,8>{&name,&device,&route,&mono,&trim,&mute,&arm,&status})addAndMakeVisible(c);
  name.setEditable(false,true);name.setText(e.destinations[(size_t)d].name,juce::dontSendNotification);PulseTheme::style(name,12,true);
  name.setTooltip("Destination name (double-click to rename)");name.onTextChange=[this]{auto t=name.getText().trim().substring(0,40);if(t.isEmpty())t="Broadcast "+juce::String(d+1);e.destinations[(size_t)d].name=t;name.setText(t,juce::dontSendNotification);};
  PulseTheme::style(device,10,false,PulseTheme::muted);PulseTheme::style(status,10,false,PulseTheme::muted);
  route.setTooltip(d==0?"Broadcast 1 output pair (AUX 1). Change with audio stopped.":"Output pair for this copy of the finished programme. Change with audio stopped.");
  route.onChange=[this]{const int pair=route.getSelectedId()-2;const bool ok=d==0?e.setOutputPair(1,pair<0?e.auxPair[0].load():pair):e.setBroadcastCopyPair(d-1,pair);
   if(!ok)status.setText(e.canEditInserts()?"That pair is used by another output or not on this device":"Stop audio to change routing",juce::dontSendNotification);refresh();};
  mono.setClickingTogglesState(true);mono.setTooltip("Fold the programme to mono on both channels of this destination");mono.onClick=[this]{e.destinations[(size_t)d].mono=mono.getToggleState();refresh();};
  trim.setSliderStyle(juce::Slider::LinearHorizontal);trim.setRange(-60,0,.1);trim.setTextBoxStyle(juce::Slider::TextBoxRight,false,50,18);trim.setTextValueSuffix(" dB");trim.setDoubleClickReturnValue(true,0);
  trim.setTooltip("Destination trim. Attenuates only, so true-peak protection holds.");
  trim.onValueChange=[this]{const float g=juce::Decibels::decibelsToGain((float)trim.getValue(),-60.f);if(d==0)e.destinations[0].trim=g;else e.broadcastCopyGain[(size_t)d-1]=g;};
  mute.setClickingTogglesState(true);mute.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff8a2430));mute.setTooltip("Mute this destination only");
  mute.onClick=[this]{e.destinations[(size_t)d].mute=mute.getToggleState();refresh();};
  arm.setClickingTogglesState(false);arm.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff17665b));
  arm.setTooltip("Arm this destination. Arming needs LIVE off; disarming works any time.");
  arm.onClick=[this]{auto& a=armedFlag();if(a.load())a=false;else if(!e.enabled.load()&&available())a=true;refresh();};
  refresh();
 }
 bool available()const{return d==0?e.auxAvailable[0].load():e.broadcastCopyAvailable[(size_t)d-1].load();}
 std::atomic<bool>& armedFlag(){return d==0?e.auxArmed[0]:e.broadcastCopyArmed[(size_t)d-1];}
 int pair()const{return d==0?e.auxPair[0].load():e.broadcastCopyPair[(size_t)d-1].load();}
 juce::String statusText(bool returnPresent)const{
  const auto& x=e.destinations[(size_t)d];const int p=pair();
  if(p<0)return "Not routed";
  if(e.deviceFault.load()||e.devices.getCurrentAudioDevice()==nullptr)return "Audio device unavailable";
  if(!available())return "Output pair unavailable on this device";
  if(!const_cast<BroadcastDestinationRow*>(this)->armedFlag().load())return "Disarmed";
  if(!e.enabled.load())return "Armed - LIVE off";
  if(x.mute.load())return "Muted";
  juce::String s=bcdock::present(std::max(x.peakL.load(),x.peakR.load()))?"Sending signal":"Sending - silent";
  if(e.monitorDestinationIndex.load()==d&&e.returnLeft.load()>=0)s<<(returnPresent?" | return: signal present":" | return: silent");
  else s<<" | reception not confirmed";
  return s;
 }
 void refresh(bool returnPresent=false){
  auto& x=e.destinations[(size_t)d];
  if(!name.isBeingEdited()&&name.getText()!=x.name)name.setText(x.name,juce::dontSendNotification);
  auto* dev=e.devices.getCurrentAudioDevice();const auto outs=e.activeChannelNames(false);const int p=pair();
  juce::String where=dev?dev->getTypeName()+" | "+dev->getName():juce::String("No audio device");
  if(p>=0)where<<" | "<<(2*p+1<outs.size()?outs[2*p]+" / "+outs[2*p+1]:"Out "+juce::String(2*p+1)+" / "+juce::String(2*p+2)+" (not on device)");
  device.setText(where,juce::dontSendNotification);
  if(outs!=lastOutputs||route.getNumItems()==0){lastOutputs=outs;route.clear(juce::dontSendNotification);if(d>0)route.addItem("Not routed",1);
   for(int i=0;i+1<outs.size();i+=2)route.addItem(outs[i]+" / "+outs[i+1],i/2+2);}
  const int id=p+2;if(p>=0&&route.indexOfItemId(id)<0)route.addItem("Out "+juce::String(2*p+1)+" / "+juce::String(2*p+2)+" (unavailable)",id);
  route.setSelectedId(p<0?1:id,juce::dontSendNotification);route.setEnabled(e.canEditInserts());
  mono.setToggleState(x.mono.load(),juce::dontSendNotification);mono.setButtonText(x.mono.load()?"Mono":"Stereo");
  mute.setToggleState(x.mute.load(),juce::dontSendNotification);
  const float g=d==0?x.trim.load():e.broadcastCopyGain[(size_t)d-1].load();if(!trim.isMouseButtonDown())trim.setValue(juce::Decibels::gainToDecibels(g,-60.f),juce::dontSendNotification);
  const bool armed=armedFlag().load();arm.setToggleState(armed,juce::dontSendNotification);arm.setButtonText(armed?"Armed":available()?"Arm":"Unavailable");arm.setEnabled(armed||(!e.enabled.load()&&available()));
  const auto st=statusText(returnPresent);status.setText(st+(x.clip.load()?" | CLIPPED (reset on the master)":""),juce::dontSendNotification);
  status.setColour(juce::Label::textColourId,x.clip.load()||st.startsWith("Audio device")||st.startsWith("Output pair")?juce::Colour(0xfffb7185):st.startsWith("Sending signal")?PulseTheme::accent:PulseTheme::muted);
  pulse::DisplaySignature s;s.integer((int)std::lround(juce::Decibels::gainToDecibels(x.peakL.load(),-60.f))).integer((int)std::lround(juce::Decibels::gainToDecibels(x.peakR.load(),-60.f))).flag(x.clip.load());gate.repaintIfChanged(*this,s);
 }
 void paint(juce::Graphics& g)override{g.setColour(PulseTheme::railCard);g.fillRoundedRectangle(getLocalBounds().toFloat(),4);bcdock::meterPair(g,meter,e.destinations[(size_t)d].peakL.load(),e.destinations[(size_t)d].peakR.load());}
 // One column per destination: name and arming, route, device and channels, status, mono / mute / trim, meters.
 void resized()override{
  auto r=getLocalBounds().reduced(8,5);
  auto top=r.removeFromTop(22);arm.setBounds(top.removeFromRight(92).reduced(1));name.setBounds(top);
  route.setBounds(r.removeFromTop(24).reduced(0,1));
  device.setBounds(r.removeFromTop(16));status.setBounds(r.removeFromTop(16));
  auto controls=r.removeFromTop(24);mono.setBounds(controls.removeFromLeft(60).reduced(1));mute.setBounds(controls.removeFromLeft(54).reduced(1));trim.setBounds(controls.reduced(1));
  meter=r.removeFromTop(12).reduced(0,2);
 }
 void armForTest(){arm.onClick();}
 void setTrimForTest(float dbValue){trim.setValue(dbValue,juce::sendNotificationSync);}
 void setMonoForTest(bool on){mono.setToggleState(on,juce::dontSendNotification);mono.onClick();}
 void setMuteForTest(bool on){mute.setToggleState(on,juce::dontSendNotification);mute.onClick();}
 void setNameForTest(const juce::String& t){name.setText(t,juce::sendNotificationSync);}
 juce::String statusForTest()const{return status.getText();}
 juce::String deviceForTest()const{return device.getText();}
private:
 Engine& e;const int d;juce::Label name,device,status;juce::ComboBox route;juce::TextButton mono{"Stereo"},mute{"Mute"},arm{"Arm"};juce::Slider trim;
 juce::StringArray lastOutputs;juce::Rectangle<int> meter;pulse::RepaintGate gate;
};

// Control Room: independent monitoring of the programme. Writes only its own output pair; never a transmitted or FOH sample.
class BroadcastControlRoom final : public juce::Component {
public:
 std::function<juce::String(int)> channelName,busName;
 explicit BroadcastControlRoom(Engine& engine):e(engine){
  for(auto* c:std::array<juce::Component*,14>{&outputCaption,&output,&sourceCaption,&source,&destination,&returnCaption,&returns,&cueCaption,&cue,&pfl,&afl,&level,&status,&isolation})addAndMakeVisible(c);
  for(auto* c:{&dim,&mono,&mute})addAndMakeVisible(c);
  for(auto [l,t]:std::array<std::pair<juce::Label*,const char*>,4>{{{&outputCaption,"Monitor out"},{&sourceCaption,"Listen to"},{&returnCaption,"Return in"},{&cueCaption,"Cue"}}}){l->setText(t,juce::dontSendNotification);PulseTheme::style(*l,10,false,PulseTheme::muted);}
  PulseTheme::style(status,10,false,PulseTheme::text);PulseTheme::style(isolation,10,false,PulseTheme::muted);
  isolation.setText("Monitoring only: never changes a transmitted or FOH signal.",juce::dontSendNotification);
  source.addItem("Programme before mastering",1);source.addItem("Programme after mastering",2);source.addItem("Destination output",3);source.addItem("External return",4);
  source.setTooltip("What the Control Room plays when no cue is active");source.onChange=[this]{e.monitorSource=source.getSelectedId()-1;refresh();};
  for(int d=0;d<Engine::destinationCount;++d)destination.addItem("B"+juce::String(d+1),d+1);
  destination.setTooltip("Destination to hear (Destination output) and whose return input is set below");destination.onChange=[this]{e.monitorDestinationIndex=destination.getSelectedId()-1;refresh();};
  output.setTooltip("Headphone or control-room speaker pair. Any pair not used by FOH, an AUX or a Broadcast destination.");
  output.onChange=[this]{const int pair=output.getSelectedId()-2;if(!e.setMonitorPair(pair))note="That pair is in use or not on this device";else note.clear();refresh();};
  returns.setTooltip("Input carrying the destination's audio back (e.g. from the encoder or stream). Monitored only, never mixed.");
  returns.onChange=[this]{const int id=returns.getSelectedId();const int left=id<=1?-1:(id-2)*2;const auto err=e.setReturnInputs(left,left<0?-1:left+1);note=err;refresh();};
  cue.setTooltip("PFL / AFL a broadcast channel or bus in the Control Room");cue.onChange=[this]{const int id=cue.getSelectedId();e.cueTarget=id<=1?-1:id-2;refresh();};
  pfl.setClickingTogglesState(true);afl.setClickingTogglesState(true);pfl.setRadioGroupId(7301);afl.setRadioGroupId(7301);
  pfl.setTooltip("Pre-fader listen: the cued signal before its broadcast fader");afl.setTooltip("After-fader listen: after the broadcast fader and pan");
  pfl.onClick=[this]{e.cueAfl=false;};afl.onClick=[this]{e.cueAfl=true;};
  level.setSliderStyle(juce::Slider::LinearHorizontal);level.setRange(-60,0,.1);level.setTextBoxStyle(juce::Slider::TextBoxRight,false,50,18);level.setTextValueSuffix(" dB");
  level.setTooltip("Monitor level");level.onValueChange=[this]{e.monitorLevel=juce::Decibels::decibelsToGain((float)level.getValue(),-60.f);};
  for(auto [b,t]:std::array<std::pair<juce::TextButton*,const char*>,3>{{{&dim,"Monitor dim (-20 dB)"},{&mono,"Mono check: (L+R)/2 in both ears"},{&mute,"Monitor mute"}}}){b->setClickingTogglesState(true);b->setTooltip(t);}
  mute.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff8a2430));
  dim.onClick=[this]{e.monitorDim=dim.getToggleState();};mono.onClick=[this]{e.monitorMono=mono.getToggleState();};mute.onClick=[this]{e.monitorMute=mute.getToggleState();};
  refresh();
 }
 bool returnPresent()const{return bcdock::present(std::max(e.returnPeakL.load(),e.returnPeakR.load()));}
 void refresh(){
  const auto outs=e.activeChannelNames(false),ins=e.activeChannelNames(true);
  if(outs!=lastOutputs||output.getNumItems()==0){lastOutputs=outs;output.clear(juce::dontSendNotification);output.addItem("Off",1);for(int i=0;i+1<outs.size();i+=2)output.addItem(outs[i]+" / "+outs[i+1],i/2+2);}
  const int p=e.monitorPair.load();if(p>=0&&output.indexOfItemId(p+2)<0)output.addItem("Out "+juce::String(2*p+1)+" / "+juce::String(2*p+2)+" (unavailable)",p+2);output.setSelectedId(p+2,juce::dontSendNotification);
  if(ins!=lastInputs||returns.getNumItems()==0){lastInputs=ins;returns.clear(juce::dontSendNotification);returns.addItem("Off",1);for(int i=0;i+1<ins.size();i+=2)returns.addItem(ins[i]+" / "+ins[i+1],i/2+2);}
  const int rl=e.returnLeft.load();returns.setSelectedId(rl<0?1:rl/2+2,juce::dontSendNotification);
  source.setSelectedId(e.monitorSource.load()+1,juce::dontSendNotification);destination.setSelectedId(e.monitorDestinationIndex.load()+1,juce::dontSendNotification);
  {juce::StringArray items;items.add("Off");for(int i=0;i<e.broadcastChannelCount();++i)items.add(channelName?channelName(i):"Channel "+juce::String(i+1));for(int b=0;b<B;++b)items.add(busName?busName(b):"Bus "+juce::String(b+1));
   if(items!=lastCue){lastCue=items;cue.clear(juce::dontSendNotification);cue.addItem("Off",1);for(int i=0;i<e.broadcastChannelCount();++i)cue.addItem(items[i+1],i+2);for(int b=0;b<B;++b)cue.addItem("Bus: "+items[e.broadcastChannelCount()+1+b],Engine::cueBusBase+b+2);}}
  const int c=e.cueTarget.load();cue.setSelectedId(c<0?1:c+2,juce::dontSendNotification);
  pfl.setToggleState(!e.cueAfl.load(),juce::dontSendNotification);afl.setToggleState(e.cueAfl.load(),juce::dontSendNotification);
  if(!level.isMouseButtonDown())level.setValue(juce::Decibels::gainToDecibels(e.monitorLevel.load(),-60.f),juce::dontSendNotification);
  dim.setToggleState(e.monitorDim.load(),juce::dontSendNotification);mono.setToggleState(e.monitorMono.load(),juce::dontSendNotification);mute.setToggleState(e.monitorMute.load(),juce::dontSendNotification);
  juce::String s;
  if(p<0)s="Choose a monitor output pair.";else if(!e.monitorAvailable.load())s="Monitor pair unavailable on this device.";
  else{s=c>=0?(e.cueAfl.load()?"AFL ":"PFL ")+cue.getText():source.getText()+(e.monitorSource.load()>=Engine::monitorDestination?" ("+destination.getText()+")":juce::String());
   s<<"  |  "<<(e.monitorMute.load()?"muted":e.monitorDim.load()?"dimmed":"level "+juce::String(level.getValue(),1)+" dB")<<(e.monitorMono.load()?", mono":"");}
  if(rl>=0)s<<"\nReturn "<<returns.getText()<<": "<<(returnPresent()?"signal present":"silent");
  if(note.isNotEmpty())s<<"\n"<<note;
  status.setText(s,juce::dontSendNotification);
  pulse::DisplaySignature sig;sig.integer((int)std::lround(juce::Decibels::gainToDecibels(e.monitorPeakL.load(),-60.f))).integer((int)std::lround(juce::Decibels::gainToDecibels(e.monitorPeakR.load(),-60.f)))
   .integer((int)std::lround(juce::Decibels::gainToDecibels(e.returnPeakL.load(),-60.f))).integer((int)std::lround(juce::Decibels::gainToDecibels(e.returnPeakR.load(),-60.f)));gate.repaintIfChanged(*this,sig);
 }
 void paint(juce::Graphics& g)override{
  g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(10));g.drawText("MON",monitorMeter.withWidth(28).translated(-30,0),juce::Justification::centredRight);bcdock::meterPair(g,monitorMeter,e.monitorPeakL.load(),e.monitorPeakR.load());
  g.drawText("RET",returnMeter.withWidth(28).translated(-30,0),juce::Justification::centredRight);bcdock::meterPair(g,returnMeter,e.returnPeakL.load(),e.returnPeakR.load());}
 void resized()override{
  auto r=getLocalBounds().reduced(4,2);auto left=r.removeFromLeft(r.getWidth()*11/20);
  auto row=[&](juce::Label& cap,std::initializer_list<juce::Component*> parts){auto a=left.removeFromTop(25);cap.setBounds(a.removeFromLeft(76));const int w=a.getWidth()/(int)parts.size();for(auto* p:parts)p->setBounds(a.removeFromLeft(w).reduced(1));};
  row(outputCaption,{&output});
  {auto a=left.removeFromTop(25);sourceCaption.setBounds(a.removeFromLeft(76));destination.setBounds(a.removeFromRight(62).reduced(1));source.setBounds(a.reduced(1));}
  row(returnCaption,{&returns});
  {auto a=left.removeFromTop(25);cueCaption.setBounds(a.removeFromLeft(76));afl.setBounds(a.removeFromRight(44).reduced(1));pfl.setBounds(a.removeFromRight(44).reduced(1));cue.setBounds(a.reduced(1));}
  r.removeFromLeft(8);
  {auto a=r.removeFromTop(25);mute.setBounds(a.removeFromRight(52).reduced(1));mono.setBounds(a.removeFromRight(52).reduced(1));dim.setBounds(a.removeFromRight(46).reduced(1));level.setBounds(a.reduced(1));}
  monitorMeter=r.removeFromTop(14).withTrimmedLeft(32).reduced(0,1);returnMeter=r.removeFromTop(14).withTrimmedLeft(32).reduced(0,1);
  isolation.setBounds(r.removeFromBottom(16));status.setBounds(r);
 }
 void setOutputForTest(int pair){output.setSelectedId(pair+2,juce::sendNotificationSync);}
 void setSourceForTest(int s){source.setSelectedId(s+1,juce::sendNotificationSync);}
 void setReturnForTest(int pairIndex){returns.setSelectedId(pairIndex<0?1:pairIndex+2,juce::sendNotificationSync);}
 void setCueForTest(int target,bool after){cue.setSelectedId(target<0?1:target+2,juce::sendNotificationSync);(after?afl:pfl).setToggleState(true,juce::dontSendNotification);(after?afl:pfl).onClick();}
 void setLevelForTest(float dbValue){level.setValue(dbValue,juce::sendNotificationSync);}
 void setDimMonoMuteForTest(bool d,bool m,bool mu){dim.setToggleState(d,juce::dontSendNotification);dim.onClick();mono.setToggleState(m,juce::dontSendNotification);mono.onClick();mute.setToggleState(mu,juce::dontSendNotification);mute.onClick();}
 juce::String statusForTest()const{return status.getText();}
private:
 Engine& e;juce::Label outputCaption,sourceCaption,returnCaption,cueCaption,status,isolation;juce::ComboBox output,source,destination,returns,cue;
 juce::TextButton pfl{"PFL"},afl{"AFL"},dim{"Dim"},mono{"Mono"},mute{"Mute"};juce::Slider level;juce::String note;
 juce::StringArray lastOutputs,lastInputs,lastCue;juce::Rectangle<int> monitorMeter,returnMeter;pulse::RepaintGate gate;
};
