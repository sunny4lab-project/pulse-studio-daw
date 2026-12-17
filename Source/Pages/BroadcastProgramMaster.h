#pragma once
// Broadcast Program Master: the permanently visible stereo master strip of Broadcast Control.
// Binds to the Broadcast engine (Broadcast Master gain, mute and output, limiter, loudness meter); it adds no DSP of its
// own and owns no audio state. Message thread only; update() is called from the page refresh (15 Hz).
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/VerticalStereoMeter.h"
#include "../UI/RepaintGate.h"
#include "../UI/StripParts.h"
#include "OutputTargetPicker.h"

class BroadcastProgramMaster final : public juce::Component {
public:
 std::function<void()> onRack,onProcessing,onOutputs,onRecord,onAiMenu,onExpand;
 std::function<juce::String()> aiSummary;std::function<void(const juce::String&)> onRefused;   // e.g. "AI +1.2 dB · 6 ch"; empty when AI Mix is off for Broadcast

 explicit BroadcastProgramMaster(Engine& engine):e(engine){
  for(auto* c:std::array<juce::Component*,15>{&title,&state,&shortTerm,&details,&target,&reset,&output,&input,&inputCaption,&mute,&rack,&processing,&ceiling,&record,&outputs})addAndMakeVisible(c);
  addAndMakeVisible(info);
  PulseTheme::style(title,11,true,PulseTheme::muted);title.setText("PROGRAM MASTER",juce::dontSendNotification);
  PulseTheme::style(state,10,true,PulseTheme::muted);state.setJustificationType(juce::Justification::centredRight);
  PulseTheme::style(shortTerm,26,true,PulseTheme::accent);shortTerm.setJustificationType(juce::Justification::centredLeft);
  shortTerm.setTooltip("Short-term loudness (3 s) of the transmitted programme, after the output gain");
  PulseTheme::style(details,11,false,PulseTheme::text);details.setJustificationType(juce::Justification::topLeft);
  details.setTooltip("Momentary (400 ms), integrated, loudness range and true peak of the transmitted programme. "
                     "Measured in Pulse Studio; not an IEC/ITU conformance-tested meter.");
  PulseTheme::style(info,10,false,PulseTheme::muted);info.setJustificationType(juce::Justification::topLeft);
  for(auto [lufs,name]:std::array<std::pair<int,const char*>,6>{{{-14,"-14 LUFS  streaming"},{-16,"-16 LUFS  AES streaming"},{-18,"-18 LUFS"},{-20,"-20 LUFS"},{-23,"-23 LUFS  EBU R128"},{-24,"-24 LKFS  ATSC A/85"}}})
   target.addItem(name,lufs+100);
  target.setTooltip("Loudness target for the transmitted programme. Shown against the short-term and integrated values; "
                    "AI Mix uses its own target in the AI Mix Assistant.");
  target.onChange=[this]{e.broadcastLoudnessTargetLufs=(float)(target.getSelectedId()-100);repaint();};
  reset.setTooltip("Reset integrated loudness, loudness range, true-peak and clip holds");
  reset.onClick=[this]{e.resetBroadcastMeters=true;hold={};for(auto& d:e.destinations)d.clip=false;};
  output.setSliderStyle(juce::Slider::LinearVertical);pulse::strip::styleFader(output);output.setRange(-60,0,.1);output.setSkewFactorFromMidPoint(-12);
  output.setTextBoxStyle(juce::Slider::TextBoxBelow,false,56,pulse::strip::readoutHeight);output.setTextValueSuffix(" dB");output.setDoubleClickReturnValue(true,0);
  output.setTooltip("Program output gain, after the limiter. It only attenuates, so the true-peak ceiling always holds. "
                    "Feeds every Broadcast destination.");
  output.onValueChange=[this]{e.broadcastMasterGain=juce::Decibels::decibelsToGain((float)output.getValue(),-60.f);};
  input.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);input.setRange(Engine::minBroadcastInputDb,Engine::maxBroadcastInputDb,.5);
  input.setTextBoxStyle(juce::Slider::TextBoxBelow,false,52,16);input.setTextValueSuffix(" dB");input.setDoubleClickReturnValue(true,0);
  input.setTooltip("Program input gain, before EQ, dynamics and the limiter");
  input.onValueChange=[this]{e.broadcastInputGainDb=(float)input.getValue();};
  PulseTheme::style(inputCaption,10,false,PulseTheme::muted);inputCaption.setText("INPUT",juce::dontSendNotification);inputCaption.setJustificationType(juce::Justification::centred);
  mute.setClickingTogglesState(true);mute.setColour(juce::TextButton::buttonOnColourId,pulse::look::c(0xff8a2430));
  mute.setTooltip("Mute the Broadcast Master (every Broadcast destination). Main is never affected. Ramped, so it does not click.");
  mute.onClick=[this]{e.broadcastMasterMute=mute.getToggleState();update();};
  rack.setTooltip("Open the Program Master plug-in rack");rack.onClick=[this]{if(onRack)onRack();};
  processing.setTooltip("Show EQ, dynamics, limiter and processing mode");processing.onClick=[this]{if(onProcessing)onProcessing();};
  for(float c:{-0.1f,-0.5f,-1.f,-1.5f,-2.f,-3.f,-6.f,-9.f})ceiling.addItem("Ceiling "+juce::String(c,1)+" dBTP",(int)std::lround(-c*10)+1);
  ceiling.setTooltip("Limiter ceiling (true peak). -1 dBTP suits most streaming encoders.");
  ceiling.onChange=[this]{e.broadcastCeilingDb=-(float)(ceiling.getSelectedId()-1)/10.f;};
  record.setClickingTogglesState(false);record.setTooltip("Record the processed programme (after the limiter) to a stereo WAV");
  record.onClick=[this]{if(onRecord)onRecord();};
  outputs.setTooltip("Show the Broadcast destinations");outputs.onClick=[this]{if(onOutputs)onOutputs();};
  // Phase 1 corrective: the Broadcast Master's own output (no arming, no feed switch). No output keeps the Broadcast
  // mixer processing, metered and recordable internally. Pairs used by Main or another destination are refused.
  addAndMakeVisible(route);
  route.setTooltip("Broadcast Master output, or No output (Broadcast is still mixed, metered and recorded internally). "
                   "Independent of Main. A pair already used by Main, an AUX or the Control Room is refused.");
  route.onChange=[this]{if(pulse::ioui::intercept(route,e,Engine::broadcastLogical,e.broadcastPair.load()))return;const int id=route.getSelectedId();if(id<=0)return;const int pair=id-2;
   const auto why=e.outputRouteRefusal(Engine::broadcastLogical,pair);if(!e.setBroadcastPair(pair)){routeNote=why.isNotEmpty()?why:juce::String("That output cannot be used.");if(onRefused)onRefused(routeNote);}else routeNote.clear();update();};
  // PH12 layout proposals (owner approval pending; 0 = approved layout stays the default).
  for(auto* b:{&more,&railIn,&railEq,&railFx,&railAi,&railOut})addChildComponent(b);
  more.setTooltip("Show or hide input gain, loudness target, limiter ceiling, processing, AI and A/V details");more.onClick=[this]{if(onExpand)onExpand();};
  railIn.setTooltip("Input gain, loudness target and limiter ceiling (expands the Program Master)");railIn.onClick=[this]{if(onExpand)onExpand();};
  railEq.setTooltip("EQ, dynamics and limiter");railEq.onClick=[this]{if(onProcessing)onProcessing();};
  railFx.setTooltip("Program Master plug-in rack");railFx.onClick=[this]{if(onRack)onRack();};
  railAi.setTooltip("AI Mix for Broadcast");railAi.onClick=[this]{if(onAiMenu)onAiMenu();};
  railOut.setTooltip("Broadcast destinations and output routing");railOut.onClick=[this]{if(onOutputs)onOutputs();};
  setInterceptsMouseClicks(false,true);
  update();
 }
 void setLayoutStyle(int style,bool expanded){layoutStyle=style;layoutExpanded=expanded;more.setButtonText(expanded?"Less":"More");resized();update();repaint();}
 bool collapsedLayout()const{return layoutStyle!=0&&!layoutExpanded;}
 void setAiClickable(){addMouseListener(this,false);}
 void mouseDown(const juce::MouseEvent& m)override{if(aiArea.contains(m.getEventRelativeTo(this).getPosition())&&onAiMenu)onAiMenu();}

 // Values drawn by paint() and the labels; called at the page refresh rate.
 void update(){
  // Status says what the Broadcast mixer is actually doing. It processes whenever the engine runs (Phase 1: no feed
  // switch, no arming); the output part says where the programme goes.
  const bool running=e.enabled.load()&&!e.deviceFault.load(),assigned=e.broadcastPair.load()>=0,muted=e.broadcastMasterMute.load();
  const juce::String st=!running?"OFFLINE":assigned&&!e.broadcastAvailable.load()?"OUT N/A":muted?"MUTED":assigned?"ON AIR":"INTERNAL";
  state.setText(st,juce::dontSendNotification);state.setColour(juce::Label::textColourId,st=="ON AIR"?pulse::look::c(0xffff6b6b):st=="OUT N/A"||st=="MUTED"?pulse::look::c(0xfff59e0b):PulseTheme::muted);
  state.setTooltip(!running?"Audio engine disconnected: connect an audio device.":st=="OUT N/A"?"The Broadcast Master output is not on the device or is used by another destination. Broadcast is still processed internally.":
                   muted?"Broadcast Master muted. Main is not affected.":assigned?"Broadcast is processed and playing on its output.":"No output selected: Broadcast is processed, metered and recordable internally.");
  const bool active=running;   // meters and loudness show whenever Broadcast processes, with or without a physical output
  const float m=e.broadcastMomentaryLufs.load(),s=e.broadcastShortLufs.load(),i=e.broadcastIntegratedLufs.load(),lra=e.broadcastLoudness.loudnessRange();
  const float tp=juce::Decibels::gainToDecibels(e.broadcastTruePeakEstimate.load(),-100.f),tgt=e.broadcastLoudnessTargetLufs.load();
  auto v=[active](float x,int places=1){return active&&x>-99.f?juce::String(x,places):juce::String("--");};
  shortTerm.setText(v(s),juce::dontSendNotification);
  const float off=active&&s>-99.f?s-tgt:0.f;
  shortTerm.setColour(juce::Label::textColourId,!active||s<=-99.f?PulseTheme::muted:std::abs(off)<=2.f?PulseTheme::accent:off>2.f?pulse::look::c(0xfff59e0b):pulse::look::c(0xff7cc4ff));
  if(collapsedLayout())details.setText(juce::String(layoutStyle==2?"S LUFS":"S LUFS   ")+(layoutStyle==2?"":"tgt "+juce::String((int)tgt))+"\nTP "+(active&&tp>-99.f?juce::String(tp,1):juce::String("--"))+" dBTP   I "+v(i),juce::dontSendNotification);
  else details.setText("S LUFS   target "+juce::String((int)tgt)+(active&&s>-99.f?"   "+juce::String(off>=0?"+":"")+juce::String(off,1)+" LU":juce::String())
   +"\nM "+v(m)+"   I "+v(i)+"   LRA "+(active&&lra>=0?juce::String(lra,1):juce::String("--"))+"\nTP "+(active&&tp>-99.f?juce::String(tp,1):juce::String("--"))+" dBTP",juce::dontSendNotification);
  if(target.getSelectedId()!=(int)tgt+100)target.setSelectedId((int)std::lround(tgt)+100,juce::dontSendNotification);
  {const int id=(int)std::lround(-e.broadcastCeilingDb.load()*10)+1;if(ceiling.getSelectedId()!=id)ceiling.setSelectedId(id,juce::dontSendNotification);}
  const float gain=e.broadcastMasterGain.load();
  if(!output.isMouseButtonDown()&&gain>.00001f)output.setValue(juce::Decibels::gainToDecibels(gain,-60.f),juce::dontSendNotification);
  mute.setToggleState(muted,juce::dontSendNotification);
  {const auto outs=e.activeChannelNames(false);if(const auto k=pulse::ioui::key(outs,e);k!=routeOutputs||route.getNumItems()==0){routeOutputs=k;pulse::ioui::fill(route,e,outs,"No output (internal)");}
   if(!route.isPopupActive())pulse::ioui::select(route,e,e.broadcastPair.load(),outs);route.setEnabled(e.canEditRouting());}
  if(!input.isMouseButtonDown())input.setValue(e.broadcastInputGainDb.load(),juce::dontSendNotification);
  // Limiter gain reduction: the largest since the last refresh, held about 1 s for readability.
  {const float now=e.broadcastLimiterReductionDb.exchange(0.f);if(now>=grHold){grHold=now;grTicks=15;}else if(grTicks>0)--grTicks;else grHold=std::max(now,grHold-1.f);}
  // Bus compressor (glue band) gain reduction, current block, held like the limiter's. Read-only: the Processing tab owns the peak exchange.
  {const float now=e.broadcastDynamicsEnabled.load()?std::max(0.f,e.broadcastGlueCurrentDb.load()):0.f;if(now>=dynHold){dynHold=now;dynTicks=15;}else if(dynTicks>0)--dynTicks;else dynHold=std::max(now,dynHold-1.f);}
  const auto lat=e.broadcastLatency();const double fs=std::max(8000.0,e.rate.load());
  const juce::String ai=aiSummary?aiSummary():juce::String();
  auto grText=[active](float x){return active?(x<.05f?juce::String("0.0"):"-"+juce::String(x,1))+" dB":juce::String("--");};
  info.setText("Limiter "+grText(grHold)+"   Comp "+(e.broadcastDynamicsEnabled.load()?grText(dynHold):juce::String("off"))
   +"\n"+(ai.isEmpty()?juce::String("AI Mix off"):ai)
   +"\nA/V delay "+juce::String(e.broadcastDelayMs.load())+" ms   total "+juce::String(1000.0*lat.total()/fs,1)+" ms"
   +(e.broadcastQualityMode.load()?"\nQuality mode: rack "+juce::String(1000.0*lat.rack/fs,1)+" ms":juce::String()),juce::dontSendNotification);
  const bool rec=e.broadcastRecorder.active();record.setButtonText(rec?"Stop":"Rec");record.setColour(juce::TextButton::buttonColourId,rec?pulse::look::c(0xff8a2430):PulseTheme::button);
  {int on=0;for(const auto& x:e.destinations)if(x.active.load()&&!x.mute.load())++on;outputs.setButtonText("Outputs "+juce::String(on)+"/"+juce::String(Engine::destinationCount));}
  const float pl=e.broadcastLeftPeak.load(),pr=e.broadcastRightPeak.load();hold.update(pl,pr);
  pulse::DisplaySignature sig;if(approvedLayout())sig.integer(PulseMeter::litSegments(meter,pl,20)).integer(PulseMeter::litSegments(meter,pr,20));else PulseMeter::sign(sig,meter,pl,pr,hold);sig.integer((int)std::lround(grHold*4)).integer((int)std::lround(dynHold*4)).flag(active).integer((int)std::lround(tgt));
  if(approvedLayout()){const bool warn=st!="ON AIR"&&st!="INTERNAL";if(state.isVisible()!=warn)state.setVisible(warn);title.setTooltip("Program Master: "+st+". "+state.getTooltip());updateApprovedReadout();}
  gate.repaintIfChanged(*this,sig);
 }
 // Approved UI Program Master (layout 4, design/approved-ui/broadcast-mixer.png): channel-width card, "Program Master",
 // grey bar, input-gain knob in the pan position (the Program Master has no pan; the knob is the real input gain, so it
 // is not labelled L / R), fader, one stereo meter, readout, M and More. Loudness, true peak, ceiling, routing and
 // recording are behind More (owner amendment: hidden by default). A fault state (offline, output unavailable, muted)
 // is always shown on the card.
 bool approvedFaders=true,approvedMeters=true;juce::Rectangle<int> approvedBar;juce::Label approvedReadout;
 void setApprovedSections(bool faders,bool meters){approvedFaders=faders;approvedMeters=meters;if(layoutStyle==4){resized();repaint();}}
 bool approvedLayout()const{return layoutStyle==4&&!layoutExpanded;}
 void updateApprovedReadout(){if(!approvedLayout()||approvedReadout.isBeingEdited())return;const auto t=pulse::strip::approvedDb(output.getValue(),output.getMinimum());if(approvedReadout.getText()!=t)approvedReadout.setText(t,juce::dontSendNotification);}
 void paintApproved(juce::Graphics& g){auto b=getLocalBounds().toFloat().reduced(.5f);g.setColour(PulseTheme::strip);g.fillRoundedRectangle(b,6.f);g.setColour(PulseTheme::border.withAlpha(.85f));g.drawRoundedRectangle(b,6.f,1.f);
  g.setColour(pulse::look::c(0xff9c9c9e));g.fillRoundedRectangle(approvedBar.toFloat(),2.f);
  if(approvedMeters&&!meter.isEmpty()){PulseMeter::drawStereo(g,meter,e.broadcastLeftPeak.load(),e.broadcastRightPeak.load(),20);
   if(grHold>=.05f){const int h=(int)std::lround(juce::jlimit(0.f,1.f,grHold/12.f)*grBar.getHeight());g.setColour(pulse::look::c(0xfff59e0b));g.fillRect(grBar.withHeight(std::max(2,h)));}}}
 void resizedApproved(){
  for(auto* c:std::array<juce::Component*,14>{&shortTerm,&details,&target,&reset,&inputCaption,&rack,&processing,&ceiling,&info,&record,&outputs,&route,&railIn,&railEq})c->setVisible(false);
  for(auto* c:{&railFx,&railAi,&railOut})c->setVisible(false);
  if(approvedReadout.getParentComponent()==nullptr){addChildComponent(approvedReadout);approvedReadout.setJustificationType(juce::Justification::centred);approvedReadout.setEditable(false,true,false);approvedReadout.setTooltip("Program output gain. Double-click to type a value.");
   approvedReadout.onTextChange=[this]{const auto t=approvedReadout.getText();output.setValue(t.trim().startsWithIgnoreCase("-inf")?output.getMinimum():juce::jmin(0.0,t.retainCharacters("+-0123456789.").getDoubleValue()),juce::sendNotificationSync);updateApprovedReadout();};}
  title.setText("Program\nMaster",juce::dontSendNotification);title.setFont(pulse::strip::nameFont());title.setColour(juce::Label::textColourId,PulseTheme::text);title.setJustificationType(juce::Justification::centred);
  approvedReadout.setFont(pulse::strip::readoutFont());approvedReadout.setColour(juce::Label::textColourId,PulseTheme::text.withAlpha(.82f));approvedReadout.setVisible(approvedFaders);
  for(auto* b:{&mute,&more})b->getProperties().set("pulseApproved",true);output.getProperties().set("pulseApproved",true);input.getProperties().set("pulseApproved",true);
  mute.setButtonText("M");more.setButtonText(juce::String::fromUTF8("\xe2\x8b\xaf"));more.setTooltip("More: loudness, true peak, target, limiter ceiling, processing, rack, output and recording");more.setVisible(true);
  output.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);input.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);output.setVisible(approvedFaders);input.setVisible(true);
  auto a=pulse::strip::approvedLayout(getLocalBounds(),false,0,false,approvedFaders,approvedMeters,0,true);
  // Two-line title: the name row grows upwards into the top padding, as in the design.
  title.setBounds(a.name.withTop(2).withHeight(a.name.getBottom()-2));approvedBar=a.bar;
  const bool warn=state.getText()!="ON AIR"&&state.getText()!="INTERNAL";state.setVisible(warn);state.setJustificationType(juce::Justification::centred);state.setBounds(a.panLabels.expanded(10,0));
  input.setBounds(a.pan);input.setTooltip("Program input gain, before EQ, dynamics and the limiter (the Program Master has no pan)");
  pulse::strip::placeApprovedButtons(a.buttons,{&mute,&more});approvedReadout.setBounds(a.readout);output.setBounds(a.fader);meter=a.meter;
  grBar=juce::Rectangle<int>(meter.getRight()+2,meter.getY(),3,meter.getHeight());dynBar={};scale={};updateApprovedReadout();}
 void paint(juce::Graphics& g)override{
  if(approvedLayout()){paintApproved(g);return;}
  g.setColour(PulseTheme::panel);g.fillRoundedRectangle(getLocalBounds().toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),5,1);
  if(meter.isEmpty())return;
  // dB scale beside the meters.
  g.setFont(PulseTheme::font(9));
  const auto bars=PulseMeter::barsArea(meter);
  for(int db:{0,-6,-12,-18,-24,-36,-48,-60}){const float n=(db+60.f)/60.f;const int y=bars.getBottom()-(int)std::lround(n*bars.getHeight());
   g.setColour(PulseTheme::border);g.drawHorizontalLine(y,(float)scale.getRight()-3,(float)scale.getRight());
   g.setColour(PulseTheme::muted);g.drawText(juce::String(db),scale.withY(y-6).withHeight(12).withTrimmedRight(4),juce::Justification::centredRight);}
  PulseMeter::drawStereoHold(g,meter,e.broadcastLeftPeak.load(),e.broadcastRightPeak.load(),hold);
  // Limiter gain reduction, drawn down from the top (0 to 12 dB).
  auto gr=grBar.withTrimmedTop(bars.getY()-meter.getY());g.setColour(pulse::look::c(0xff070b0f));g.fillRect(gr);
  const int h=(int)std::lround(juce::jlimit(0.f,1.f,grHold/12.f)*gr.getHeight());g.setColour(pulse::look::c(0xfff59e0b));g.fillRect(gr.withHeight(h));
  g.setColour(PulseTheme::muted);g.drawText(collapsedLayout()?"L":"LIM",grBar.withHeight(10).translated(-4,-11).withWidth(grBar.getWidth()+8),juce::Justification::centred);
  // Bus compressor gain reduction beside it (0 to 12 dB).
  auto dr=dynBar.withTrimmedTop(bars.getY()-meter.getY());g.setColour(pulse::look::c(0xff070b0f));g.fillRect(dr);
  g.setColour(pulse::look::c(0xff7cc4ff));g.fillRect(dr.withHeight((int)std::lround(juce::jlimit(0.f,1.f,dynHold/12.f)*dr.getHeight())));
  g.setColour(PulseTheme::muted);g.drawText("C",dynBar.withHeight(10).translated(0,-11),juce::Justification::centred);
  // Target line on the meter scale (short-term LUFS shares the dB axis only as a visual reference).
 }
 void resized()override{
  if(approvedLayout()){resizedApproved();return;}
  approvedReadout.setVisible(false);input.setTextBoxStyle(juce::Slider::TextBoxBelow,false,52,16);title.setFont(PulseTheme::font(11,true));title.setColour(juce::Label::textColourId,PulseTheme::muted);title.setJustificationType(juce::Justification::centredLeft);state.setVisible(true);for(auto* c:std::array<juce::Component*,3>{&shortTerm,&details,&route})c->setVisible(true);mute.setButtonText("Mute");
  const bool collapsed=collapsedLayout();
  more.setVisible(layoutStyle!=0&&layoutStyle!=3);if(layoutStyle==4)more.setButtonText("Less");for(auto* b:{&railIn,&railEq,&railFx,&railAi,&railOut})b->setVisible(collapsed&&layoutStyle==3);
  for(auto* c:std::array<juce::Component*,10>{&target,&reset,&input,&inputCaption,&rack,&processing,&ceiling,&info,&record,&outputs})c->setVisible(!collapsed);
  if(collapsed){resizedProposal();return;}
  if(layoutStyle==3)railIn.setVisible(true);
  title.setText("PROGRAM MASTER",juce::dontSendNotification);state.setJustificationType(juce::Justification::centredRight);
  auto r=getLocalBounds().reduced(8,6);
  if(layoutStyle!=0){auto top=r.removeFromBottom(24);(layoutStyle==3?(juce::Component&)railIn:(juce::Component&)more).setBounds(top.reduced(1));if(layoutStyle==3)railIn.setButtonText("Less");}
  const bool compact=getWidth()<214||getHeight()<470;
  auto head=r.removeFromTop(18);state.setBounds(head.removeFromRight(70));title.setBounds(head);
  shortTerm.setBounds(r.removeFromTop(compact?26:32));
  details.setBounds(r.removeFromTop(compact?40:44));
  auto row=r.removeFromTop(24);reset.setBounds(row.removeFromRight(52).reduced(1));target.setBounds(row.reduced(1));
  r.removeFromTop(4);
  // Bottom: limiter / AI / latency lines, then one row with recording and destination status.
  auto last=r.removeFromBottom(24);record.setBounds(last.removeFromLeft(compact?56:72).reduced(1));
  outputs.setBounds(last.removeFromRight(std::min(96,last.getWidth()/3)).reduced(1));route.setBounds(last.reduced(1));
  info.setBounds(r.removeFromBottom(compact?44:58).reduced(0,2));
  ceiling.setBounds(r.removeFromBottom(24).reduced(1));r.removeFromBottom(2);
  // Body: fader | scale | meters | GR, and a control column on the right.
  auto controls=r.removeFromRight(compact?58:74);
  inputCaption.setBounds(controls.removeFromTop(12));input.setBounds(controls.removeFromTop(compact?50:64));
  controls.removeFromTop(2);for(auto* b:{&mute,&rack,&processing})b->setBounds(controls.removeFromTop(compact?22:24).reduced(1));
  auto faderColumn=r.removeFromLeft(compact?44:50);output.setBounds(faderColumn);output.setTextBoxStyle(juce::Slider::TextBoxBelow,false,faderColumn.getWidth(),pulse::strip::readoutHeight);
  scale=r.removeFromLeft(22);
  grBar=r.removeFromRight(8);r.removeFromRight(2);dynBar=r.removeFromRight(6);r.removeFromRight(3);
  meter=r.withTrimmedBottom(pulse::strip::readoutHeight+2);
  grBar=grBar.withY(meter.getY()).withHeight(meter.getHeight());dynBar=dynBar.withY(meter.getY()).withHeight(meter.getHeight());
 }
 // Collapsed proposals: fader, stereo meters, short-term LUFS, true peak, mute and output status always visible.
 //  A (1) console column 170 px: status, LUFS, TP / I, fader + meters, Mute + More, Broadcast Master output.
 //  B (2) meter-first 160 px: status band, LUFS and TP readouts, wide meters with a slim fader, Mute + More.
 //  C (3) rail 180 px: as A, with a slim section rail (IN, EQ, FX, AI, OUT) instead of a More button.
 void resizedProposal(){
  railIn.setButtonText("IN");
  auto r=getLocalBounds().reduced(6,6);
  auto head=r.removeFromTop(18);
  if(layoutStyle==2){state.setBounds(head);title.setBounds({});state.setJustificationType(juce::Justification::centred);}
  else{state.setJustificationType(juce::Justification::centredRight);state.setBounds(head.removeFromRight(64));title.setBounds(head);}
  title.setText(layoutStyle==2?"PROGRAM MASTER":"PROGRAM",juce::dontSendNotification);
  shortTerm.setBounds(r.removeFromTop(30));details.setBounds(r.removeFromTop(30));
  r.removeFromTop(4);
  auto last=r.removeFromBottom(24);route.setBounds(last.reduced(1));
  auto actions=r.removeFromBottom(26);
  if(layoutStyle==3){mute.setBounds(actions.reduced(1));}else{more.setBounds(actions.removeFromRight(actions.getWidth()/2).reduced(1));mute.setBounds(actions.reduced(1));}
  r.removeFromBottom(4);
  if(layoutStyle==3){auto rail=r.removeFromRight(30);for(auto* b:{&railIn,&railEq,&railFx,&railAi,&railOut})b->setBounds(rail.removeFromTop(28).reduced(1));r.removeFromRight(4);}
  const int faderW=layoutStyle==2?38:40;
  auto faderColumn=layoutStyle==2?r.removeFromRight(faderW):r.removeFromLeft(faderW);output.setBounds(faderColumn);output.setTextBoxStyle(juce::Slider::TextBoxBelow,false,faderColumn.getWidth(),pulse::strip::readoutHeight);
  scale=r.removeFromLeft(20);
  grBar=r.removeFromRight(7);r.removeFromRight(2);dynBar=r.removeFromRight(5);r.removeFromRight(2);
  meter=r.withTrimmedBottom(pulse::strip::readoutHeight+2);
  grBar=grBar.withY(meter.getY()).withHeight(meter.getHeight());dynBar=dynBar.withY(meter.getY()).withHeight(meter.getHeight());
 }
 // Test hooks: the same handlers a click or drag would run.
 void setOutputForTest(float db){output.setValue(db,juce::sendNotificationSync);}
 void setInputForTest(float db){input.setValue(db,juce::sendNotificationSync);}
 void setCeilingForTest(float db){ceiling.setSelectedId((int)std::lround(-db*10)+1,juce::sendNotificationSync);}
 void setTargetForTest(int lufs){target.setSelectedId(lufs+100,juce::sendNotificationSync);}
 void setMuteForTest(bool on){mute.setToggleState(on,juce::dontSendNotification);mute.onClick();}
 void resetForTest(){reset.onClick();}
 juce::String stateForTest()const{return state.getText();}
 juce::String infoForTest()const{return info.getText();}
 void setRouteForTest(int pair){route.setSelectedId(pulse::ioui::idFor(pair),juce::sendNotificationSync);}
 juce::String statusForTest()const{return state.getText();}
private:
 Engine& e;
 juce::Label title,state,shortTerm,details,info,inputCaption;
 juce::ComboBox target,ceiling;
 juce::TextButton reset{"Reset"},mute{"Mute"},rack{"Rack"},processing{"EQ / Dyn"},record{"Rec"},outputs;
 juce::TextButton more{"More"},railIn{"IN"},railEq{"EQ"},railFx{"FX"},railAi{"AI"},railOut{"OUT"};int layoutStyle=0;bool layoutExpanded=false;
 juce::Slider output,input;
 juce::Rectangle<int> meter,scale,grBar,aiArea;
 PulseMeter::Hold hold;pulse::RepaintGate gate;float grHold=0.f,dynHold=0.f,restore=1.f;int grTicks=0,dynTicks=0;juce::ComboBox route;juce::StringArray routeOutputs;juce::String routeNote;juce::Rectangle<int> dynBar;
};
