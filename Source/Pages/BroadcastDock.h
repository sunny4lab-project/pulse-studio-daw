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
  route.onChange=[this]{const int id=route.getSelectedId();if(id<=0)return;const int pair=id-2;const auto why=e.outputRouteRefusal(d==0?1:1+pulse::auxMixCount+d-1,pair);const bool ok=d==0?e.setOutputPair(1,pair):e.setBroadcastCopyPair(d-1,pair);
   refresh();if(!ok)status.setText(why.isNotEmpty()?why:juce::String("That output cannot be used"),juce::dontSendNotification);};
  mono.setClickingTogglesState(true);mono.setTooltip("Fold the programme to mono on both channels of this destination");mono.onClick=[this]{e.destinations[(size_t)d].mono=mono.getToggleState();refresh();};
  trim.setSliderStyle(juce::Slider::LinearHorizontal);trim.setRange(-60,0,.1);trim.setTextBoxStyle(juce::Slider::TextBoxRight,false,50,18);trim.setTextValueSuffix(" dB");trim.setDoubleClickReturnValue(true,0);
  trim.setTooltip("Destination trim. Attenuates only, so true-peak protection holds.");
  trim.onValueChange=[this]{const float g=juce::Decibels::decibelsToGain((float)trim.getValue(),-60.f);if(d==0)e.destinations[0].trim=g;else e.broadcastCopyGain[(size_t)d-1]=g;};
  mute.setClickingTogglesState(true);mute.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff8a2430));mute.setTooltip("Mute this destination only");
  mute.onClick=[this]{e.destinations[(size_t)d].mute=mute.getToggleState();refresh();};
  arm.setClickingTogglesState(false);arm.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff17665b));
  arm.setTooltip("Arm this destination. Arming puts this destination on air while the audio engine is connected; disarming works any time.");
  arm.onClick=[this]{auto& a=armedFlag();if(a.load())a=false;else if(e.enabled.load()&&!e.deviceFault.load()&&available())a=true;refresh();};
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
  if(!e.enabled.load())return "Armed - engine disconnected";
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
  if(outs!=lastOutputs||route.getNumItems()==0){lastOutputs=outs;route.clear(juce::dontSendNotification);route.addItem("Not routed",1);
   const auto labels=Engine::pairLabels(outs);for(int i=0;i<labels.size();++i)route.addItem(labels[i],i+2);}
  const int id=p+2;if(p>=0&&route.indexOfItemId(id)<0)route.addItem("Out "+juce::String(2*p+1)+" / "+juce::String(2*p+2)+" (unavailable)",id);
  route.setSelectedId(p<0?1:id,juce::dontSendNotification);route.setEnabled(e.canEditInserts());
  mono.setToggleState(x.mono.load(),juce::dontSendNotification);mono.setButtonText(x.mono.load()?"Mono":"Stereo");
  mute.setToggleState(x.mute.load(),juce::dontSendNotification);
  const float g=d==0?x.trim.load():e.broadcastCopyGain[(size_t)d-1].load();if(!trim.isMouseButtonDown())trim.setValue(juce::Decibels::gainToDecibels(g,-60.f),juce::dontSendNotification);
  const bool armed=armedFlag().load();arm.setToggleState(armed,juce::dontSendNotification);arm.setButtonText(armed?"Armed":available()?"Arm":"Unavailable");arm.setEnabled(armed||(e.enabled.load()&&!e.deviceFault.load()&&available()));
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

// Control Room: independent monitoring (Phase 3). Speakers A/B/C and a dedicated headphone pair, Main Stereo and
// Broadcast sources before / after mastering, destinations 1-3, external return, PFL / AFL of broadcast and Main channels
// and buses, Solo Clear, dim / mono / mute, reference level, presets, correlation and route status. Writes only Control
// Room state through the Engine; never a transmitted, FOH, recorded or rendered sample, arming or LIVE.
class BroadcastControlRoom final : public juce::Component {
public:
 std::function<juce::String(int)> channelName,busName;
 explicit BroadcastControlRoom(Engine& engine):e(engine){
  for(int s=0;s<pulse::cr::slotCount;++s){addAndMakeVisible(outCaption[s]);addAndMakeVisible(outBox[s]);addAndMakeVisible(routeLabel[s]);PulseTheme::style(routeLabel[s],9,false,PulseTheme::muted);
   outCaption[s].setText(s==pulse::cr::headphones?"Phones":juce::String("Speaker ")+juce::String::charToString((juce::juce_wchar)('A'+s)),juce::dontSendNotification);PulseTheme::style(outCaption[s],10,false,PulseTheme::muted);
   outBox[s].setTooltip(s==pulse::cr::headphones?"Dedicated headphone pair: own level and mute; always carries the cue.":"Control-room speaker pair. Any pair not used by FOH, an AUX, a Broadcast destination or another Control Room output.");
   outBox[s].onChange=[this,s]{const int pair=outBox[s].getSelectedId()-2;if(!e.setControlRoomPair(s,pair))note="That pair is in use or not on this device";else note.clear();refresh();};}
  for(int s=0;s<=pulse::cr::speakerCount;++s){auto* b=speakerButtons.add(new juce::TextButton(s<pulse::cr::speakerCount?juce::String::charToString((juce::juce_wchar)('A'+s)):juce::String("Off")));addAndMakeVisible(b);
   b->setClickingTogglesState(true);b->setRadioGroupId(7303);b->setTooltip(s<pulse::cr::speakerCount?"Play speaker set "+b->getButtonText():"Speakers off (headphones stay on)");
   b->onClick=[this,s]{e.selectSpeaker(s<pulse::cr::speakerCount?s:-1);refresh();};}
  for(auto* c:std::array<juce::Component*,24>{&sourceCaption,&source,&destination,&returnCaption,&returns,&cueCaption,&cue,&pfl,&afl,&clearCue,&cueSpeakers,&presetCaption,&presets,&store,&recall,
                                              &level,&dim,&mono,&mute,&phonesLevel,&phonesMute,&ref,&setRef,&dimDepth})addAndMakeVisible(c);
  addAndMakeVisible(status);addAndMakeVisible(isolation);addAndMakeVisible(speakerCaption);addAndMakeVisible(levelCaption);addAndMakeVisible(phonesCaption);
  for(auto [l,t]:std::array<std::pair<juce::Label*,const char*>,7>{{{&sourceCaption,"Listen to"},{&returnCaption,"Return in"},{&cueCaption,"Cue"},{&presetCaption,"Preset"},{&speakerCaption,"Speakers"},{&levelCaption,"Spk"},{&phonesCaption,"Phones"}}}){l->setText(t,juce::dontSendNotification);PulseTheme::style(*l,10,false,PulseTheme::muted);}
  PulseTheme::style(status,10,false,PulseTheme::text);status.setJustificationType(juce::Justification::topLeft);PulseTheme::style(isolation,9,false,PulseTheme::muted);
  isolation.setText("Monitoring only: never changes a transmitted or FOH signal.",juce::dontSendNotification);
  for(auto [id,t]:std::array<std::pair<int,const char*>,6>{{{Engine::monitorPreMaster,"Broadcast before mastering"},{Engine::monitorProgram,"Broadcast after mastering"},{Engine::monitorDestination,"Destination output"},
                                                         {Engine::monitorReturn,"External return"},{Engine::monitorMainPre,"Main before master"},{Engine::monitorMain,"Main Stereo output"}}})source.addItem(t,id+1);
  source.setTooltip("What the Control Room plays when no cue is active");source.onChange=[this]{e.monitorSource=source.getSelectedId()-1;refresh();};
  for(int d=0;d<Engine::destinationCount;++d)destination.addItem("B"+juce::String(d+1),d+1);
  destination.setTooltip("Destination to hear (Destination output) and whose return input is set below");destination.onChange=[this]{e.monitorDestinationIndex=destination.getSelectedId()-1;refresh();};
  returns.setTooltip("Input carrying the destination's audio back (e.g. from the encoder or stream). Monitored only, never mixed.");
  returns.onChange=[this]{const int id=returns.getSelectedId();const int left=id<=1?-1:(id-2)*2;const auto err=e.setReturnInputs(left,left<0?-1:left+1);note=err;refresh();};
  cue.setTooltip("PFL / AFL a broadcast or Main channel or bus in the Control Room");cue.onChange=[this]{const int id=cue.getSelectedId();e.cueTarget=id<=1?-1:id-2;refresh();};
  pfl.setClickingTogglesState(true);afl.setClickingTogglesState(true);pfl.setRadioGroupId(7301);afl.setRadioGroupId(7301);
  pfl.setTooltip("Pre-fader listen: the cued signal before its fader");afl.setTooltip("After-fader listen: after the fader and pan");
  pfl.onClick=[this]{e.cueAfl=false;};afl.onClick=[this]{e.cueAfl=true;};
  clearCue.setTooltip("Solo Clear: end every PFL / AFL. Mix solos and outputs are not changed.");clearCue.onClick=[this]{e.clearCue();refresh();};
  cueSpeakers.setClickingTogglesState(true);cueSpeakers.setTooltip("On: the cue replaces the programme on the speakers too. Off: cue on headphones only.");cueSpeakers.onClick=[this]{e.cueToSpeakers=cueSpeakers.getToggleState();refresh();};
  presets.setTooltip("Monitoring presets: listening state only (source, speakers, levels, dim, mono, cue routing). Never routing, arming or programme.");
  store.setTooltip("Store the current listening state in the selected preset");recall.setTooltip("Recall the selected preset");
  store.onClick=[this]{const int i=presets.getSelectedId()-1;if(i>=0){e.storeMonitorPreset(i,describe());note="Stored preset "+juce::String(i+1);}lastPresetNames.clear();refresh();};
  recall.onClick=[this]{const int i=presets.getSelectedId()-1;note=e.recallMonitorPreset(i)?"Recalled preset "+juce::String(i+1):juce::String("That preset is empty");refresh();};
  for(auto* s:{&level,&phonesLevel}){s->setSliderStyle(juce::Slider::LinearHorizontal);s->setRange(-60,0,.1);s->setTextBoxStyle(juce::Slider::TextBoxRight,false,46,18);s->setTextValueSuffix(" dB");}
  level.setTooltip("Speaker level");level.onValueChange=[this]{e.monitorLevel=juce::Decibels::decibelsToGain((float)level.getValue(),-60.f);};
  phonesLevel.setTooltip("Headphone level (independent of the speakers)");phonesLevel.onValueChange=[this]{e.headphoneLevel=juce::Decibels::decibelsToGain((float)phonesLevel.getValue(),-60.f);};
  for(auto [b,t]:std::array<std::pair<juce::TextButton*,const char*>,4>{{{&dim,"Speaker dim (depth set beside REF)"},{&mono,"Mono check: (L+R)/2 in both ears"},{&mute,"Speaker mute"},{&phonesMute,"Headphone mute"}}}){b->setClickingTogglesState(true);b->setTooltip(t);}
  for(auto* b:{&mute,&phonesMute})b->setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff8a2430));
  dim.onClick=[this]{e.monitorDim=dim.getToggleState();};mono.onClick=[this]{e.monitorMono=mono.getToggleState();};mute.onClick=[this]{e.monitorMute=mute.getToggleState();};
  phonesMute.onClick=[this]{e.headphoneMute=phonesMute.getToggleState();};
  ref.setTooltip("Recall the calibrated reference listening level on the speakers");ref.onClick=[this]{e.recallReference();refresh();};
  setRef.setTooltip("Make the current speaker level the reference listening level");setRef.onClick=[this]{e.setReferenceFromCurrent();refresh();};
  for(int d:{-6,-10,-15,-20,-30,-40})dimDepth.addItem("Dim "+juce::String(d),-d);dimDepth.setTooltip("Dim depth");dimDepth.onChange=[this]{e.monitorDimDb=-(float)dimDepth.getSelectedId();};
  refresh();
 }
 bool returnPresent()const{return bcdock::present(std::max(e.returnPeakL.load(),e.returnPeakR.load()));}
 void refresh(){
  const auto outs=e.activeChannelNames(false),ins=e.activeChannelNames(true);
  if(outs!=lastOutputs||outBox[0].getNumItems()==0){lastOutputs=outs;for(auto& b:outBox){b.clear(juce::dontSendNotification);b.addItem("Off",1);for(int i=0;i+1<outs.size();i+=2)b.addItem(outs[i]+" / "+outs[i+1],i/2+2);}}
  for(int s=0;s<pulse::cr::slotCount;++s){const int p=e.controlRoomPair(s);auto& b=outBox[s];
   if(p>=0&&b.indexOfItemId(p+2)<0)b.addItem("Out "+juce::String(2*p+1)+" / "+juce::String(2*p+2)+" (unavailable)",p+2);b.setSelectedId(p+2,juce::dontSendNotification);
   const auto rt=e.controlRoomRoute(s);routeLabel[s].setText(rt==pulse::cr::Route::ready?"Ready":rt==pulse::cr::Route::off?"-":rt==pulse::cr::Route::conflict?"In use":rt==pulse::cr::Route::noDevice?"No device":"Missing",juce::dontSendNotification);
   routeLabel[s].setTooltip(pulse::cr::routeText(rt));
   routeLabel[s].setColour(juce::Label::textColourId,rt==pulse::cr::Route::ready?juce::Colour(0xff4ade80):rt==pulse::cr::Route::off?PulseTheme::muted:juce::Colour(0xfff59e0b));}
  for(int s=0;s<=pulse::cr::speakerCount;++s)speakerButtons[s]->setToggleState((s<pulse::cr::speakerCount?s:-1)==e.activeSpeaker.load(),juce::dontSendNotification);
  if(ins!=lastInputs||returns.getNumItems()==0){lastInputs=ins;returns.clear(juce::dontSendNotification);returns.addItem("Off",1);for(int i=0;i+1<ins.size();i+=2)returns.addItem(ins[i]+" / "+ins[i+1],i/2+2);}
  const int rl=e.returnLeft.load();returns.setSelectedId(rl<0?1:rl/2+2,juce::dontSendNotification);
  source.setSelectedId(e.monitorSource.load()+1,juce::dontSendNotification);destination.setSelectedId(e.monitorDestinationIndex.load()+1,juce::dontSendNotification);
  {juce::StringArray items;items.add(juce::String(e.channelCount()));for(int i=0;i<e.broadcastChannelCount();++i)items.add(channelName?channelName(i):"Channel "+juce::String(i+1));for(int b=0;b<B;++b)items.add(busName?busName(b):"Bus "+juce::String(b+1));
   if(items!=lastCue){lastCue=items;cue.clear(juce::dontSendNotification);cue.addItem("Off",1);
    for(int i=0;i<e.broadcastChannelCount();++i)cue.addItem("Broadcast: "+items[i+1],i+2);for(int b=0;b<B;++b)cue.addItem("Broadcast bus: "+items[e.broadcastChannelCount()+1+b],Engine::cueBusBase+b+2);
    for(int i=0;i<e.channelCount();++i)cue.addItem("Main: "+(i<e.broadcastChannelCount()?items[i+1]:"Channel "+juce::String(i+1)),Engine::cueMainChannelBase+i+2);
    for(int b=0;b<B;++b)cue.addItem("Main bus: "+items[e.broadcastChannelCount()+1+b],Engine::cueMainBusBase+b+2);}}
  const int c=e.cueTarget.load();cue.setSelectedId(c<0?1:c+2,juce::dontSendNotification);
  pfl.setToggleState(!e.cueAfl.load(),juce::dontSendNotification);afl.setToggleState(e.cueAfl.load(),juce::dontSendNotification);
  clearCue.setEnabled(c>=0);cueSpeakers.setToggleState(e.cueToSpeakers.load(),juce::dontSendNotification);
  {juce::StringArray names;for(int i=0;i<pulse::cr::presetCount;++i){const auto& x=e.monitorPresets[(size_t)i];names.add(juce::String(i+1)+"  "+(x.used?x.name:juce::String("(empty)")));}
   if(names!=lastPresetNames){const int sel=std::max(1,presets.getSelectedId());lastPresetNames=names;presets.clear(juce::dontSendNotification);for(int i=0;i<names.size();++i)presets.addItem(names[i],i+1);presets.setSelectedId(sel,juce::dontSendNotification);}}
  if(!level.isMouseButtonDown())level.setValue(e.monitorLevelDb(),juce::dontSendNotification);
  if(!phonesLevel.isMouseButtonDown())phonesLevel.setValue(juce::Decibels::gainToDecibels(e.headphoneLevel.load(),-60.f),juce::dontSendNotification);
  dim.setToggleState(e.monitorDim.load(),juce::dontSendNotification);mono.setToggleState(e.monitorMono.load(),juce::dontSendNotification);mute.setToggleState(e.monitorMute.load(),juce::dontSendNotification);
  phonesMute.setToggleState(e.headphoneMute.load(),juce::dontSendNotification);
  dimDepth.setSelectedId((int)std::lround(-pulse::cr::clampDimDb(e.monitorDimDb.load())),juce::dontSendNotification);
  ref.setButtonText("REF "+juce::String(e.monitorReferenceDb.load(),1));ref.setToggleState(e.atReference(),juce::dontSendNotification);
  ref.setTooltip("Recall the reference listening level ("+juce::String(e.monitorReferenceDb.load(),1)+" dB on the speaker control, calibrated for "+juce::String(e.monitorReferenceSpl.load())+" dB SPL)");
  const int spk=e.activeSpeaker.load();juce::String s;
  if(spk<0)s="Speakers off";else if(e.controlRoomPair(spk)<0)s="Choose a pair for speaker "+juce::String::charToString((juce::juce_wchar)('A'+spk))+".";
  else if(!e.monitorAvailable.load())s="Speaker "+juce::String::charToString((juce::juce_wchar)('A'+spk))+" pair unavailable on this device.";
  else{s="Spk "+juce::String::charToString((juce::juce_wchar)('A'+spk))+": "+(c>=0&&e.cueToSpeakers.load()?(e.cueAfl.load()?"AFL ":"PFL ")+cue.getText():listening());
   s<<"  |  "<<(e.monitorMute.load()?"muted":e.monitorDim.load()?"dimmed":"level "+juce::String(level.getValue(),1)+" dB")<<(e.monitorMono.load()?", mono":"");}
  if(e.headphonePair.load()>=0)s<<"\nPhones: "<<(!e.headphoneAvailable.load()?juce::String("unavailable"):e.headphoneMute.load()?juce::String("muted"):c>=0?(e.cueAfl.load()?"AFL ":"PFL ")+cue.getText():listening());
  if(rl>=0)s<<"\nReturn "<<returns.getText()<<": "<<(returnPresent()?"signal present":"silent");
  if(note.isNotEmpty())s<<"\n"<<note;
  status.setText(s,juce::dontSendNotification);
  pulse::DisplaySignature sig;for(float v:{e.monitorPeakL.load(),e.monitorPeakR.load(),e.headphonePeakL.load(),e.headphonePeakR.load(),e.returnPeakL.load(),e.returnPeakR.load()})sig.integer((int)std::lround(juce::Decibels::gainToDecibels(v,-60.f)));
  sig.integer((int)std::lround(20.f*e.monitorCorrelation.correlation.load())).integer(e.monitorCorrelation.valid.load()?1:0);gate.repaintIfChanged(*this,sig);
 }
 void paint(juce::Graphics& g)override{
  g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(9));
  auto meter=[&](juce::Rectangle<int> r,const char* t,float l,float rr){g.setColour(PulseTheme::muted);g.drawText(t,r.withWidth(30),juce::Justification::centredLeft);bcdock::meterPair(g,r.withTrimmedLeft(32),l,rr);};
  meter(monMeter,"MON",e.monitorPeakL.load(),e.monitorPeakR.load());meter(hpMeter,"HP",e.headphonePeakL.load(),e.headphonePeakR.load());meter(retMeter,"RET",e.returnPeakL.load(),e.returnPeakR.load());
  // Correlation: -1 (left) .. +1 (right); mono-sum level beside it.
  auto r=corrMeter;g.setColour(PulseTheme::muted);g.drawText("CORR",r.removeFromLeft(32),juce::Justification::centredLeft);auto txt=r.removeFromRight(70);
  g.setColour(juce::Colour(0xff070b0f));g.fillRect(r.reduced(0,2));const int mid=r.getCentreX();g.setColour(PulseTheme::muted);g.drawVerticalLine(mid,(float)r.getY(),(float)r.getBottom());
  const bool valid=e.monitorCorrelation.valid.load();const float v=e.monitorCorrelation.correlation.load();
  if(valid){const int x=mid+(int)std::lround(v*r.getWidth()*.5f);g.setColour(v<0.f?juce::Colour(0xfffb7185):v<.3f?juce::Colour(0xfff59e0b):PulseTheme::accent);g.fillRect(juce::Rectangle<int>::leftTopRightBottom(std::min(mid,x),r.getY()+3,std::max(mid,x)+1,r.getBottom()-3));}
  g.setColour(PulseTheme::muted);g.drawText(valid?juce::String(v,2)+"  M "+juce::String(e.monitorCorrelation.monoDb.load(),1):juce::String("no signal"),txt,juce::Justification::centredRight);}
 void resized()override{
  auto r=getLocalBounds().reduced(4,2);const int rh=std::min(25,r.getHeight()/6);
  auto col1=r.removeFromLeft(r.getWidth()*35/100);r.removeFromLeft(6);auto col2=r.removeFromLeft(r.getWidth()*50/100);r.removeFromLeft(6);auto col3=r;
  for(int s=0;s<pulse::cr::slotCount;++s){auto a=col1.removeFromTop(rh);outCaption[s].setBounds(a.removeFromLeft(62));routeLabel[s].setBounds(a.removeFromRight(56));outBox[s].setBounds(a.reduced(1));}
  {auto a=col1.removeFromTop(rh);returnCaption.setBounds(a.removeFromLeft(62));returns.setBounds(a.reduced(1));}
  {auto a=col1.removeFromTop(rh);speakerCaption.setBounds(a.removeFromLeft(62));const int w=a.getWidth()/speakerButtons.size();for(auto* b:speakerButtons)b->setBounds(a.removeFromLeft(w).reduced(1));}
  {auto a=col2.removeFromTop(rh);sourceCaption.setBounds(a.removeFromLeft(56));destination.setBounds(a.removeFromRight(52).reduced(1));source.setBounds(a.reduced(1));}
  {auto a=col2.removeFromTop(rh);cueCaption.setBounds(a.removeFromLeft(56));afl.setBounds(a.removeFromRight(40).reduced(1));pfl.setBounds(a.removeFromRight(40).reduced(1));cue.setBounds(a.reduced(1));}
  {auto a=col2.removeFromTop(rh);a.removeFromLeft(56);clearCue.setBounds(a.removeFromLeft(a.getWidth()/2).reduced(1));cueSpeakers.setBounds(a.reduced(1));}
  {auto a=col2.removeFromTop(rh);presetCaption.setBounds(a.removeFromLeft(56));recall.setBounds(a.removeFromRight(52).reduced(1));store.setBounds(a.removeFromRight(48).reduced(1));presets.setBounds(a.reduced(1));}
  status.setBounds(col2);
  {auto a=col3.removeFromTop(rh);levelCaption.setBounds(a.removeFromLeft(44));mute.setBounds(a.removeFromRight(44).reduced(1));mono.setBounds(a.removeFromRight(46).reduced(1));dim.setBounds(a.removeFromRight(40).reduced(1));level.setBounds(a.reduced(1));}
  {auto a=col3.removeFromTop(rh);phonesCaption.setBounds(a.removeFromLeft(44));phonesMute.setBounds(a.removeFromRight(44).reduced(1));a.removeFromRight(86);phonesLevel.setBounds(a.reduced(1));}
  {auto a=col3.removeFromTop(rh);dimDepth.setBounds(a.removeFromRight(86).reduced(1));setRef.setBounds(a.removeFromRight(56).reduced(1));ref.setBounds(a.reduced(1));}
  isolation.setBounds(col3.removeFromBottom(std::min(14,col3.getHeight()/5)));
  const int mh=std::max(8,col3.getHeight()/4);monMeter=col3.removeFromTop(mh).reduced(0,1);hpMeter=col3.removeFromTop(mh).reduced(0,1);retMeter=col3.removeFromTop(mh).reduced(0,1);corrMeter=col3;
 }
 void setOutputForTest(int pair){outBox[0].setSelectedId(pair+2,juce::sendNotificationSync);}
 void setSlotOutputForTest(int slot,int pair){outBox[slot].setSelectedId(pair+2,juce::sendNotificationSync);}
 void setSourceForTest(int s){source.setSelectedId(s+1,juce::sendNotificationSync);}
 void setReturnForTest(int pairIndex){returns.setSelectedId(pairIndex<0?1:pairIndex+2,juce::sendNotificationSync);}
 void setCueForTest(int target,bool after){cue.setSelectedId(target<0?1:target+2,juce::sendNotificationSync);(after?afl:pfl).setToggleState(true,juce::dontSendNotification);(after?afl:pfl).onClick();}
 void setLevelForTest(float dbValue){level.setValue(dbValue,juce::sendNotificationSync);}
 void setPhonesForTest(float dbValue,bool muted){phonesLevel.setValue(dbValue,juce::sendNotificationSync);phonesMute.setToggleState(muted,juce::dontSendNotification);phonesMute.onClick();}
 void setDimMonoMuteForTest(bool d,bool m,bool mu){dim.setToggleState(d,juce::dontSendNotification);dim.onClick();mono.setToggleState(m,juce::dontSendNotification);mono.onClick();mute.setToggleState(mu,juce::dontSendNotification);mute.onClick();}
 void setDimDepthForTest(int db){dimDepth.setSelectedId(-db,juce::sendNotificationSync);}
 void selectSpeakerForTest(int s){auto* b=speakerButtons[s<0?pulse::cr::speakerCount:s];b->setToggleState(true,juce::dontSendNotification);b->onClick();}
 void setCueToSpeakersForTest(bool on){cueSpeakers.setToggleState(on,juce::dontSendNotification);cueSpeakers.onClick();}
 void clearCueForTest(){clearCue.onClick();}
 void referenceForTest(bool set){(set?setRef:ref).onClick();}
 void storePresetForTest(int i){presets.setSelectedId(i+1,juce::dontSendNotification);store.onClick();}
 void recallPresetForTest(int i){presets.setSelectedId(i+1,juce::dontSendNotification);recall.onClick();}
 juce::String routeForTest(int slot)const{return routeLabel[slot].getText();}
 juce::String cueItemForTest(int target)const{for(int i=0;i<cue.getNumItems();++i)if(cue.getItemId(i)==target+2)return cue.getItemText(i);return {};}
 juce::String statusForTest()const{return status.getText();}
private:
 juce::String listening()const{auto t=source.getText();if(e.monitorSource.load()==Engine::monitorDestination)t<<" ("<<destination.getText()<<")";return t;}
 juce::String describe()const{const int spk=e.activeSpeaker.load();return (spk<0?juce::String("Phones"):"Spk "+juce::String::charToString((juce::juce_wchar)('A'+spk)))+", "+listening();}
 Engine& e;
 std::array<juce::Label,pulse::cr::slotCount> outCaption,routeLabel;std::array<juce::ComboBox,pulse::cr::slotCount> outBox;juce::OwnedArray<juce::TextButton> speakerButtons;
 juce::Label sourceCaption,returnCaption,cueCaption,presetCaption,speakerCaption,levelCaption,phonesCaption,status,isolation;juce::ComboBox source,destination,returns,cue,presets,dimDepth;
 juce::TextButton pfl{"PFL"},afl{"AFL"},clearCue{"Solo clear"},cueSpeakers{"Cue to spk"},store{"Store"},recall{"Recall"},dim{"Dim"},mono{"Mono"},mute{"Mute"},phonesMute{"Mute"},ref{"REF"},setRef{"Set ref"};
 juce::Slider level,phonesLevel;juce::String note;
 juce::StringArray lastOutputs,lastInputs,lastCue,lastPresetNames;juce::Rectangle<int> monMeter,hpMeter,retMeter,corrMeter;pulse::RepaintGate gate;
};
