#pragma once
#include "OutputTargetPicker.h"
// Main Stereo Master: the FOH master section beside the Mixer's pinned master strip.
// It adds no DSP and owns no audio state: the fader drives the same master slider as the strip, mute is the same
// engine mute, and processing controls write the existing master limiter settings. Message thread only.
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/VerticalStereoMeter.h"
#include "../UI/RepaintGate.h"
#include "../UI/StripParts.h"
#include "../UI/DesignBridge/FigmaParts.h"

class MainStereoMaster final : public juce::Component {
public:
 std::function<void()> onRack,onMastering,onExpand;
 // PH12 unified mixer: Option A console column. Compact (default; Phase 4A.1 owner request 2026-12-17): fader,
 // meters, limiter activity, mute and More only; loudness, true peak and output status are in the expanded view. Expanded (about 300 px): limiter settings, rack, mastering,
 // output routing, processing and AI details (the spectrum sits above it). Layout only; no audio state changes.
 bool isExpanded()const{return expanded;}
 // Approved UI (design/approved-ui/main-mixer.png): the compact master is a channel-width strip: name, grey bar, fader,
 // meter, readout, M and More. No pan (the Main master has no pan control; not faked). More reveals the measurements.
 bool approved=false;juce::Label readout;juce::Rectangle<int> bar,panSpace;int panSpaceHeight=60;
 void setApproved(bool a,int alignPanHeight=60){approved=a;panSpaceHeight=alignPanHeight;
  if(readout.getParentComponent()==nullptr){addChildComponent(readout);readout.setJustificationType(juce::Justification::centred);readout.setEditable(false,true,false);readout.setTooltip("Main master level. Double-click to type a value.");
   readout.onTextChange=[this]{const auto t=readout.getText();fader.setValue(t.trim().startsWithIgnoreCase("-inf")?fader.getMinimum():t.retainCharacters("+-0123456789.").getDoubleValue(),juce::sendNotificationSync);updateReadout();};}
  for(auto* b:{&mute,&more}){if(a)b->getProperties().set("pulseApproved",true);else b->getProperties().remove("pulseApproved");}
  if(a)fader.getProperties().set("pulseApproved",true);else fader.getProperties().remove("pulseApproved");resized();repaint();}
 void updateReadout(){if(readout.isBeingEdited())return;const double v=fader.getValue();const juce::String t=pulse::strip::approvedDb(v,fader.getMinimum());if(readout.getText()!=t)readout.setText(t,juce::dontSendNotification);}
 bool approvedCompact()const{return approved&&!expanded;}
 void setExpanded(bool x){expanded=x;more.setButtonText(x?"Less":"More");more.setTooltip(x?"Hide the advanced master controls":"Show limiter settings, master rack, mastering, output routing, spectrum and processing details");resized();update();repaint();}
 std::function<juce::String()> aiSummary;   // FOH AI Mix effective gain; empty when off
 bool captureSample=false;   // approval screenshots only: show the sample values without a device, labelled SAMPLE

 MainStereoMaster(Engine& engine,juce::Slider& masterSlider):e(engine),strip(masterSlider){
  for(auto* c:std::array<juce::Component*,16>{&title,&state,&shortTerm,&details,&reset,&fader,&mute,&limiter,&ceiling,&release,&rack,&mastering,&inserts,&outputCaption,&output,&info})addAndMakeVisible(c);
  PulseTheme::style(title,11,true,PulseTheme::muted);title.setText("MAIN STEREO MASTER",juce::dontSendNotification);
  PulseTheme::style(state,10,true,PulseTheme::muted);state.setJustificationType(juce::Justification::centredRight);
  PulseTheme::style(shortTerm,24,true,PulseTheme::accent);
  PulseTheme::style(details,11,false,PulseTheme::text);details.setJustificationType(juce::Justification::topLeft);
  details.setTooltip("FOH master loudness and peak estimate after the master limiter. Not an IEC/ITU conformance-tested meter.");
  PulseTheme::style(info,10,false,PulseTheme::muted);info.setJustificationType(juce::Justification::topLeft);
  PulseTheme::style(inserts,10,false,PulseTheme::muted);inserts.setJustificationType(juce::Justification::topLeft);
  PulseTheme::style(outputCaption,10,false,PulseTheme::muted);outputCaption.setText("OUTPUT",juce::dontSendNotification);
  reset.setTooltip("Reset integrated loudness and the peak and clip holds");reset.onClick=[this]{e.resetLoudness=true;hold={};};
  fader.setSliderStyle(juce::Slider::LinearVertical);pulse::strip::styleFader(fader);syncRange();
  fader.setTextValueSuffix(" dB");fader.setDoubleClickReturnValue(true,0);
  fader.setTooltip("Main master level (the same control as the master strip fader). Independent of the Broadcast Program Master.");
  fader.onValueChange=[this]{if(std::abs(strip.getValue()-fader.getValue())>1e-6)strip.setValue(fader.getValue(),juce::sendNotificationSync);};
  mute.setClickingTogglesState(true);mute.setColour(juce::TextButton::buttonOnColourId,pulse::look::c(0xff8a2430));mute.setTooltip("Mute the Main (FOH) output only");
  mute.onClick=[this]{e.masterMute=mute.getToggleState();};
  limiter.setClickingTogglesState(true);limiter.setColour(juce::TextButton::buttonOnColourId,PulseTheme::active);
  limiter.setTooltip("Main master limiter (sample peak, zero latency)");limiter.onClick=[this]{e.limiterEnabled=limiter.getToggleState();};
  for(float c:{-0.1f,-0.3f,-0.5f,-1.f,-2.f,-3.f,-6.f})ceiling.addItem("Ceiling "+juce::String(c,1)+" dBFS",(int)std::lround(-c*10)+1);
  ceiling.setTooltip("Main limiter ceiling (sample peak)");ceiling.onChange=[this]{e.limiterCeiling=-(float)(ceiling.getSelectedId()-1)/10.f;};
  for(int ms:{20,50,100,200,500})release.addItem(juce::String(ms)+" ms",ms);
  release.setTooltip("Main limiter release");release.onChange=[this]{e.limiterRelease=(float)release.getSelectedId();};
  rack.setTooltip("Open the Main master insert rack");rack.onClick=[this]{if(onRack)onRack();};
  mastering.setTooltip("Open the Mastering workspace");mastering.onClick=[this]{if(onMastering)onMastering();};
  output.setTooltip("Main output pair, or No output (Main is still mixed, metered and recorded internally). Change with audio stopped; a pair used by an AUX, Broadcast destination or the monitor is refused.");
  output.onChange=[this]{if(pulse::ioui::intercept(output,e,0,e.masterPair.load()))return;const int id=output.getSelectedId();if(id<=0)return;const int pair=id-2;const auto why=e.outputRouteRefusal(0,pair);if(!e.setOutputPair(0,pair))note=why.isNotEmpty()?why:juce::String("That output cannot be used");else note.clear();update();};
  addAndMakeVisible(more);more.onClick=[this]{if(onExpand)onExpand();else setExpanded(!expanded);};setExpanded(false);title.addMouseListener(this,false);
  addAndMakeVisible(outStatus);PulseTheme::style(outStatus,10,false,PulseTheme::muted);outStatus.setMinimumHorizontalScale(.7f);
  update();
 }
 void update(){
  auto* dev=e.devices.getCurrentAudioDevice();const bool online=dev&&dev->isPlaying()&&!e.deviceFault.load(),live=e.enabled.load();
  const juce::String st=captureSample?"SAMPLE":!online?"OFFLINE":live?"CONNECTED":"DISCONNECTED";
  state.setText(st,juce::dontSendNotification);state.setColour(juce::Label::textColourId,st=="CONNECTED"||st=="SAMPLE"?PulseTheme::accent:PulseTheme::muted);
  const bool active=(online&&live)||captureSample;
  const float m=e.momentaryLufs.load(),s=e.shortLufs.load(),i=e.integratedLufs.load(),tp=juce::Decibels::gainToDecibels(e.estimatedTruePeak.load(),-100.f);
  auto v=[active](float x){return active&&x>-99.f?juce::String(x,1):juce::String("--");};
  shortTerm.setText(v(s),juce::dontSendNotification);shortTerm.setColour(juce::Label::textColourId,active&&s>-99.f?PulseTheme::accent:PulseTheme::muted);
  const float pk=juce::Decibels::gainToDecibels(std::max(e.masterLeft.load(),e.masterRight.load()),-100.f);
  if(expanded)details.setText("S LUFS\nM "+v(m)+"   I "+v(i)+"\nPeak "+v(pk)+" dBFS   TP "+v(tp)+" dBTP (est.)",juce::dontSendNotification);
  else details.setText("S LUFS   M "+v(m)+"\nI "+v(i)+"   Pk "+v(pk)+" dBFS\nTP "+v(tp)+" dBTP (est.)",juce::dontSendNotification);
  syncRange();
  if(!fader.isMouseButtonDown()&&std::abs(fader.getValue()-strip.getValue())>1e-6)fader.setValue(strip.getValue(),juce::dontSendNotification);
  mute.setToggleState(e.masterMute.load(),juce::dontSendNotification);limiter.setToggleState(e.limiterEnabled.load(),juce::dontSendNotification);limiter.setButtonText(e.limiterEnabled.load()?"Limiter on":"Limiter off");
  {const int id=(int)std::lround(-e.limiterCeiling.load()*10)+1;if(ceiling.indexOfItemId(id)<0)ceiling.addItem("Ceiling "+juce::String(e.limiterCeiling.load(),1)+" dBFS",id);if(ceiling.getSelectedId()!=id)ceiling.setSelectedId(id,juce::dontSendNotification);}
  {const int id=(int)std::lround(e.limiterRelease.load());if(release.indexOfItemId(id)<0)release.addItem(juce::String(id)+" ms",id);if(release.getSelectedId()!=id)release.setSelectedId(id,juce::dontSendNotification);}
  {juce::String t="Inserts: ";int n=0;for(size_t k=0;k<e.masterInserts.slots.size();++k){const auto& slot=e.masterInserts.slots[k];if(!slot.plugin)continue;t<<(n++?", ":"")<<slot.plugin->getName()<<(slot.bypass.load()?" (bypassed)":"");}
   inserts.setText(n?t:"Inserts: none",juce::dontSendNotification);}
  const auto outs=e.activeChannelNames(false);
  if(const auto k=pulse::ioui::key(outs,e);k!=lastOutputs||output.getNumItems()==0){lastOutputs=k;pulse::ioui::fill(output,e,outs,"No output (internal only)");}
  if(!output.isPopupActive())pulse::ioui::select(output,e,e.masterPair.load(),outs);output.setEnabled(e.canEditInserts());
  {const float now=e.limiterReduction.load();if(now>=grHold){grHold=now;grTicks=15;}else if(grTicks>0)--grTicks;else grHold=std::max(now,grHold-1.f);}
  const double fs=std::max(8000.0,e.rate.load());const int pdc=e.compensated.load()?e.alignmentSamples.load():0,rackLat=e.mainMasterLatency();
  const int deviceOut=dev?dev->getOutputLatencyInSamples():0;
  const juce::String ai=aiSummary?aiSummary():juce::String();
  info.setText((dev?dev->getTypeName()+" | "+dev->getName():juce::String("No audio device"))
   +"\nLimiter "+(e.limiterEnabled.load()?(grHold<.05f?juce::String("0.0"):"-"+juce::String(grHold,1))+" dB":juce::String("off"))+"   "+(ai.isEmpty()?juce::String("AI Mix off"):ai)
   +"\nProcessing "+juce::String(1000.0*(pdc+rackLat)/fs,2)+" ms (plug-in delay "+juce::String(pdc+rackLat)+" smp), device out "+juce::String(1000.0*deviceOut/fs,1)+" ms"
   +(note.isNotEmpty()?"\n"+note:juce::String()),juce::dontSendNotification);
  {const juce::String o=output.getSelectedId()<=0?juce::String("No output selected"):output.getText();const juce::String t="Out: "+o+"   Lim "+(e.limiterEnabled.load()?(grHold<.05f?juce::String("0.0"):"-"+juce::String(grHold,1))+" dB":juce::String("off"));
   if(outStatus.getText()!=t){outStatus.setText(t,juce::dontSendNotification);outStatus.setTooltip(t+(note.isNotEmpty()?"\n"+note:juce::String()));}}
  const float pl=e.masterLeft.load(),pr=e.masterRight.load();hold.update(pl,pr);if(approved)updateReadout();
  pulse::DisplaySignature sig;if(approvedCompact()&&figmaGeom.ok)pulse::bridge::signMeters(sig,figmaGeom,pl,pr,hold.clip);else PulseMeter::sign(sig,meter,pl,pr,hold,approvedCompact()?20:8);sig.integer((int)std::lround(grHold*4)).flag(active);gate.repaintIfChanged(*this,sig);
 }
 void paint(juce::Graphics& g)override{
  if(approvedCompact()&&figmaGeom.ok){// Pulse Design Bridge: Figma master strip 4:1005
   pulse::bridge::paintStrip(g,figmaGeom,getLocalBounds(),{},false,true);
   // The Figma Master pan knob, kept for future reference (owner 2026-12-18): drawn centred, not a control, no audio effect.
   // The stereo Master has no pan or balance in the engine.
   pulse::bridge::paintKnob(g,figmaGeom.knobF.isEmpty()?figmaGeom.a.pan.toFloat():figmaGeom.knobF.expanded(6.f),0.f,false,true);pulse::bridge::paintPanLabels(g,figmaGeom);
   pulse::bridge::paintMeters(g,figmaGeom,e.masterLeft.load(),e.masterRight.load(),hold.clip);
   if(grHold>.05f&&!grBar.isEmpty()){g.setColour(pulse::bridge::token(pulse::bridge::Tok::yellow));g.fillRect(grBar.withHeight((int)std::lround(juce::jlimit(0.f,1.f,grHold/12.f)*grBar.getHeight())));}   // limiter gain reduction, only while limiting
   return;}
  if(approvedCompact()){auto s=getLocalBounds().toFloat().reduced(.5f);g.setColour(PulseTheme::strip);g.fillRoundedRectangle(s,6.f);g.setColour(PulseTheme::border.withAlpha(.85f));g.drawRoundedRectangle(s,6.f,1.f);
   g.setColour(PulseTheme::faderCap.withAlpha(.9f));g.fillRoundedRectangle(bar.toFloat(),2.f);
   PulseMeter::drawStereoHold(g,meter,e.masterLeft.load(),e.masterRight.load(),hold,20);
   if(grHold>.05f&&!grBar.isEmpty()){g.setColour(pulse::look::c(0xfff59e0b));g.fillRect(grBar.withHeight((int)std::lround(juce::jlimit(0.f,1.f,grHold/12.f)*grBar.getHeight())));}   // limiter gain reduction, only while limiting
   return;}
  g.setColour(PulseTheme::panel);g.fillRoundedRectangle(getLocalBounds().toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),5,1);
  if(meter.isEmpty())return;
  const auto bars=PulseMeter::barsArea(meter);g.setFont(PulseTheme::font(9));
  for(int db:{0,-6,-12,-18,-24,-36,-48,-60}){const int y=bars.getBottom()-(int)std::lround((db+60.f)/60.f*bars.getHeight());
   g.setColour(PulseTheme::border);g.drawHorizontalLine(y,(float)scale.getRight()-3,(float)scale.getRight());g.setColour(PulseTheme::muted);g.drawText(juce::String(db),scale.withY(y-6).withHeight(12).withTrimmedRight(4),juce::Justification::centredRight);}
  PulseMeter::drawStereoHold(g,meter,e.masterLeft.load(),e.masterRight.load(),hold);
  auto gr=grBar.withTrimmedTop(bars.getY()-meter.getY());g.setColour(pulse::look::c(0xff070b0f));g.fillRect(gr);
  g.setColour(pulse::look::c(0xfff59e0b));g.fillRect(gr.withHeight((int)std::lround(juce::jlimit(0.f,1.f,grHold/12.f)*gr.getHeight())));
  g.setColour(PulseTheme::muted);g.drawText("LIM",grBar.withHeight(10).translated(-4,-11).withWidth(grBar.getWidth()+8),juce::Justification::centred);
 }
 void layoutApproved(){
  state.setVisible(false);readout.setVisible(true);title.setText("Master",juce::dontSendNotification);title.setJustificationType(juce::Justification::centred);title.setFont(pulse::strip::nameFont());title.setColour(juce::Label::textColourId,PulseTheme::text);
  mute.setButtonText("M");more.setButtonText(juce::String::fromUTF8("\xe2\x8b\xaf"));readout.setFont(pulse::strip::readoutFont());readout.setColour(juce::Label::textColourId,PulseTheme::text.withAlpha(.82f));updateReadout();
  shortTerm.setBounds({});details.setBounds({});outStatus.setBounds({});
  figmaGeom=pulse::bridge::on()?pulse::bridge::stripLayout(getLocalBounds(),false,0,false,true,true,0,true):pulse::bridge::StripGeometry{};
  for(auto* x:std::array<juce::Component*,3>{&fader,&mute,&more})if(figmaGeom.ok)x->getProperties().set("pulseFigma",true);else x->getProperties().remove("pulseFigma");
  syncRange();
  pulse::bridge::markText(title,figmaGeom.ok);pulse::bridge::markText(readout,figmaGeom.ok);
  if(figmaGeom.ok){title.setFont(pulse::bridge::font(pulse::figma::text::stripName));title.setColour(juce::Label::textColourId,pulse::bridge::resolve(pulse::figma::text::stripName.c));
   readout.setFont(pulse::bridge::font(pulse::figma::text::readout));readout.setColour(juce::Label::textColourId,pulse::bridge::resolve(pulse::figma::text::readout.c));}
  const auto a=figmaGeom.ok?figmaGeom.a:pulse::strip::approvedLayout(getLocalBounds(),false,0,false,true,true,0,false);
  title.setBounds(a.name);bar=a.bar;
  if(figmaGeom.ok){pulse::bridge::placeExact(mute,figmaGeom.muteF);more.setVisible(false);more.setBounds(0,0,0,0);}   // Figma 4:1005: M only (owner 2026-12-18); the full Master opens from its name
  else pulse::strip::placeApprovedButtons(a.buttons,{&mute,&more});readout.setBounds(a.readout);
  fader.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);fader.setBounds(a.fader);meter=a.meter;grBar=juce::Rectangle<int>(meter.getRight()+2,meter.getY(),3,meter.getHeight());scale={};}
 void resized()override{
  for(auto* c:std::array<juce::Component*,12>{&reset,&limiter,&ceiling,&release,&rack,&mastering,&inserts,&info,&output,&outputCaption,&shortTerm,&details})c->setVisible(expanded);
  readout.setVisible(false);state.setVisible(true);title.setJustificationType(juce::Justification::centredLeft);title.setColour(juce::Label::textColourId,PulseTheme::muted);title.setFont(PulseTheme::font(11,true));mute.setButtonText("Mute");more.setButtonText(expanded?"Less":"More");
  if(approvedCompact()){outStatus.setVisible(false);layoutApproved();return;}
  figmaGeom={};more.setVisible(true);for(auto* x:std::array<juce::Component*,3>{&fader,&mute,&more})x->getProperties().remove("pulseFigma");
  outStatus.setVisible(false);   // 4A.1: the output text ("Out: ... (unavailable)") is shown only in the expanded view
  more.setTooltip(expanded?"Hide the advanced master controls":"Show loudness (LUFS), true peak, output routing, limiter settings, master rack, mastering, spectrum and processing details");
  if(!expanded){// Option A console column, compact
   title.setText("MAIN MASTER",juce::dontSendNotification);
   auto r=getLocalBounds().reduced(6,6);auto head=r.removeFromTop(16);state.setBounds(head.removeFromRight(62));title.setBounds(head);
   shortTerm.setBounds({});details.setBounds({});outStatus.setBounds({});r.removeFromTop(16);   // room for the LIM caption under the title row
   auto buttons=r.removeFromBottom(22);mute.setBounds(buttons.removeFromLeft(buttons.getWidth()/2).reduced(1));more.setBounds(buttons.reduced(1));r.removeFromBottom(3);
   auto col=r.removeFromLeft(44);fader.setBounds(col);fader.setTextBoxStyle(juce::Slider::TextBoxBelow,false,col.getWidth(),pulse::strip::readoutHeight);
   scale=r.removeFromLeft(20);grBar=r.removeFromRight(7);r.removeFromRight(2);meter=r.withTrimmedBottom(pulse::strip::readoutHeight+2);grBar=grBar.withY(meter.getY()).withHeight(meter.getHeight());return;}
  title.setText("MAIN STEREO MASTER",juce::dontSendNotification);shortTerm.setFont(PulseTheme::font(24,true));details.setFont(PulseTheme::font(11));
  auto r=getLocalBounds().reduced(8,6);const bool compact=getWidth()<214||getHeight()<560;
  more.setBounds(r.removeFromBottom(24).reduced(1));r.removeFromBottom(2);
  auto head=r.removeFromTop(18);state.setBounds(head.removeFromRight(64));title.setBounds(head);
  auto loud=r.removeFromTop(compact?50:56);reset.setBounds(loud.removeFromRight(52).removeFromTop(22).reduced(1));shortTerm.setBounds(loud.removeFromTop(compact?24:28));details.setBounds(loud);
  details.setBounds(r.removeFromTop(compact?34:40).withX(details.getX()));
  auto outRow=r.removeFromBottom(24);outputCaption.setBounds(outRow.removeFromLeft(48));output.setBounds(outRow.reduced(1));
  info.setBounds(r.removeFromBottom(compact?44:58));inserts.setBounds(r.removeFromBottom(16));
  auto procRow=r.removeFromBottom(24);rack.setBounds(procRow.removeFromLeft(procRow.getWidth()/2).reduced(1));mastering.setBounds(procRow.reduced(1));
  auto limRow2=r.removeFromBottom(24);ceiling.setBounds(limRow2.removeFromLeft(limRow2.getWidth()*3/5).reduced(1));release.setBounds(limRow2.reduced(1));
  auto limRow=r.removeFromBottom(24);limiter.setBounds(limRow.removeFromLeft(limRow.getWidth()/2).reduced(1));mute.setBounds(limRow.reduced(1));
  r.removeFromBottom(4);
  auto col=r.removeFromLeft(compact?48:54);fader.setBounds(col);fader.setTextBoxStyle(juce::Slider::TextBoxBelow,false,col.getWidth(),pulse::strip::readoutHeight);
  scale=r.removeFromLeft(22);grBar=r.removeFromRight(9);r.removeFromRight(3);meter=r.withTrimmedBottom(pulse::strip::readoutHeight+2);grBar=grBar.withY(meter.getY()).withHeight(meter.getHeight());
 }
 // The master slider gets its range after this component is built, so the range is mirrored on every update.
 void syncRange(){if(fader.getMinimum()!=strip.getMinimum()||fader.getMaximum()!=strip.getMaximum()||fader.getInterval()!=strip.getInterval()){fader.setRange(strip.getMinimum(),strip.getMaximum(),strip.getInterval());fader.setValue(strip.getValue(),juce::dontSendNotification);}
  if(figmaGeom.ok){pulse::bridge::applyFaderLaw(fader,pulse::bridge::masterCapDb,pulse::bridge::masterCapShare());return;}   // Figma position law (the value stays in dB)
  if(fader.getProperties().contains("pulseFigmaLaw")){fader.getProperties().remove("pulseFigmaLaw");fader.setRange(strip.getMinimum(),strip.getMaximum(),strip.getInterval());fader.setSkewFactor(strip.getSkewFactor());fader.setValue(strip.getValue(),juce::dontSendNotification);}
  if(fader.getSkewFactor()!=strip.getSkewFactor())fader.setSkewFactor(strip.getSkewFactor());}
 void setFaderForTest(float db){syncRange();fader.setValue(db,juce::sendNotificationSync);}
 void setMuteForTest(bool on){mute.setToggleState(on,juce::dontSendNotification);mute.onClick();}
 void setLimiterForTest(bool on,float ceilingDb,int releaseMs){limiter.setToggleState(on,juce::dontSendNotification);limiter.onClick();ceiling.setSelectedId((int)std::lround(-ceilingDb*10)+1,juce::sendNotificationSync);release.setSelectedId(releaseMs,juce::sendNotificationSync);}
 void setOutputForTest(int pair){output.setSelectedId(pair<0?1:pair+2,juce::sendNotificationSync);}
 juce::String outputNoteForTest()const{return note;}
 juce::StringArray outputItemsForTest()const{juce::StringArray r;for(int i=0;i<output.getNumItems();++i)r.add(output.getItemText(i));return r;}
 juce::String infoForTest()const{return info.getText();}
 double faderForTest()const{return fader.getValue();}
 bool showsLoudnessTextForTest()const{return shortTerm.isVisible()||details.isVisible()||outStatus.isVisible()||output.isVisible();}
private:
 Engine& e;juce::Slider& strip;
public:
 // Figma compact Master (M only): the name opens the full Master, double-click or right-click (menu).
 void openFullFromTitle(){if(more.onClick)more.onClick();}
 bool moreShownForTest()const{return more.isVisible();}
 bool figmaForTest()const{return figmaGeom.ok;}
 juce::Slider& faderSliderForTest(){return fader;}
 void mouseDoubleClick(const juce::MouseEvent& ev)override{if(ev.eventComponent==&title&&figmaGeom.ok)openFullFromTitle();}
 void mouseDown(const juce::MouseEvent& ev)override{if(ev.eventComponent!=&title||!figmaGeom.ok||!ev.mods.isPopupMenu())return;juce::PopupMenu m;m.addItem(1,expanded?"Hide the full Master":"Show the full Master");
  juce::Component::SafePointer<MainStereoMaster> self(this);m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&title),[self](int id){if(self&&id==1)self->openFullFromTitle();});}
 ~MainStereoMaster()override{title.removeMouseListener(this);}
private:
 bool expanded=false;juce::TextButton more{"More"};juce::Label outStatus;
 juce::Label title,state,shortTerm,details,info,inserts,outputCaption;juce::TextButton reset{"Reset"},mute{"Mute"},limiter{"Limiter off"},rack{"Master rack"},mastering{"Mastering"};
 juce::ComboBox ceiling,release,output;juce::Slider fader;juce::StringArray lastOutputs;juce::String note;
 pulse::bridge::StripGeometry figmaGeom;
 juce::Rectangle<int> meter,scale,grBar;PulseMeter::Hold hold;pulse::RepaintGate gate;float grHold=0.f;int grTicks=0;
};
