#pragma once
#include "../MixerStrip.h"
#include "../UI/EnterpriseCard.h"
#include "../UI/WorkspaceCards.h"
#include "../UI/RepaintGate.h"
// Advisory DSP, not a trained model. All EQ edits are opt-in and bounded.
class AIEngineerPage : public juce::Component {
 Engine& e;OwnedArray<Strip>& strips;EnterpriseCard modeCard,guard;Label recommendation;pulse::RepaintGate pageGate,tableGate,loudGate,spectrumGate;
 TextButton learn{"Analyze / suggest"},apply{"Apply EQ cut"},autoMaster{"Auto master"};ComboBox target,profile;
 std::array<TextButton,4> modes;juce::Rectangle<int> stateBox,loudBox,spectrumBox,suggestBox,channelBox;Viewport channelViewport;struct ChannelTable:Component{OwnedArray<Strip>& strips;explicit ChannelTable(OwnedArray<Strip>& s):strips(s){setOpaque(true);/* paint() fills its whole area, so updates need not repaint the page behind it */}void paint(Graphics& g)override{g.fillAll(PulseTheme::panel);g.setFont(PulseTheme::font(11.5f));auto a=getLocalBounds().reduced(5);auto row=[&](juce::Rectangle<int> q,String n,String in,String out,String state){g.setColour(PulseTheme::border);g.drawHorizontalLine(q.getBottom()-1,0,(float)getWidth());g.setColour(PulseTheme::text);int w=q.getWidth()/4;for(auto t:{n,in,out,state})g.drawFittedText(t,q.removeFromLeft(w).reduced(3,0),Justification::centredLeft,1);};row(a.removeFromTop(23),"Channel","Input peak","Post-fader","State");if(strips.isEmpty()){auto m=a.removeFromTop(std::min(120,a.getHeight())).withSizeKeepingCentre(std::min(a.getWidth(),520),56);g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(14.f,true));g.drawFittedText("No input channels yet",m.removeFromTop(22),Justification::centred,1);g.setColour(Colour(0xffa3aeb8));g.setFont(PulseTheme::font(12.f));g.drawFittedText("Levels and state for each channel appear here once you create mixer inputs in Settings > Audio devices.",m,Justification::centredTop,2);}for(auto* s:strips)row(a.removeFromTop(23),s->name.getText(),String(Decibels::gainToDecibels(s->c.peak.load(),-100.f),1)+" dBFS",String(Decibels::gainToDecibels(s->c.postPeak.load(),-100.f),1)+" dBFS",s->lock.getToggleState()?"Locked":s->c.mute.load()?"Muted":"Available");}} channelTable{strips};float anchor=0;int selected=-1;float cut=0;int lastMode=0;bool armed=false;
public:
 std::function<void(float)> onMasterStep;std::function<void(int)> onMode;
 AIEngineerPage(Engine& engine,OwnedArray<Strip>& s):e(engine),strips(s){setOpaque(true);
  for(auto* c:std::array<Component*,8>{&modeCard,&guard,&recommendation,&learn,&apply,&autoMaster,&target,&profile})addAndMakeVisible(c);
  const char* names[]={"Manual","Assisted","Hybrid","Autonomous"};const int ids[]={1,2,4,3};for(int i=0;i<4;++i){modes[i].setButtonText(names[i]);addAndMakeVisible(modes[i]);modes[i].onClick=[this,i,id=ids[i]]{if(onMode)onMode(id);};}channelViewport.setViewedComponent(&channelTable,false);addAndMakeVisible(channelViewport);recommendation.setFont(Font(11.f));recommendation.setJustificationType(Justification::topLeft);learn.setClickingTogglesState(true);learn.onClick=[this]{e.analyzeMix=learn.getToggleState();};
  target.addItem("-18 LUFS",1);target.addItem("-16 LUFS",2);target.addItem("-14 LUFS",3);target.setSelectedId(1,dontSendNotification);
  profile.addItem("Balanced",1);profile.addItem("Praise",2);profile.addItem("Worship",3);profile.addItem("Sermon",4);profile.setSelectedId(1,dontSendNotification);
  autoMaster.setClickingTogglesState(true);autoMaster.onClick=[this]{armed=autoMaster.getToggleState();anchor=Decibels::gainToDecibels(e.master.load(),-60.f);};
  apply.onClick=[this]{if(selected<0||selected>=strips.size()||cut>=-.1f)return;auto* s=strips[selected];if(s->lock.getToggleState()||s->c.mute.load()||!e.enabled.load()||e.peak.load()>=.9f)return;s->c.eqFreq[6]=2500;s->c.eqQ[6]=1;s->c.eqGain[6]=std::max(-3.f,cut);};
 }
 int getMixProfile()const{return profile.getSelectedId();}
 void refresh(int mode){
  if(mode!=lastMode){if(mode==1){armed=false;autoMaster.setToggleState(false,dontSendNotification);}lastMode=mode;}
  bool solo=false;for(auto& c:e.ch)solo|=c.solo.load();
  bool ready=e.enabled.load()&&e.devices.getCurrentAudioDevice()!=nullptr&&!solo&&e.peak.load()<.9f;
  modeCard.set("MIXING MODE",mode==1?"Manual":mode==2?"Assisted":mode==4?"Hybrid":"Autonomous",profile.getText()+" - rule-based fader control");
  guard.set("AUTOMATION GUARD",ready?"Ready":"Paused",ready?"Locks and gain bounds apply":"Live off, solo or high peak",ready?PulseTheme::cyan:juce::Colour(0xffe8bc62));
  selected=-1;cut=0;float vocal=0;if(e.analyzeMix.load()&&ready){for(auto* s:strips)if(!s->c.mute.load()&&s->c.peak.load()>.0032f&&(s->role.getSelectedId()==2||s->role.getSelectedId()==3))vocal+=s->c.bandEnergy[1].load()*s->c.gain.load()*s->c.gain.load();
   for(int i=0;i<strips.size();++i){auto* s=strips[i];if(s->role.getSelectedId()!=7&&s->role.getSelectedId()!=6)continue;if(s->lock.getToggleState()||s->c.mute.load()||s->c.peak.load()<.0032f||s->c.toneBypass.load()||std::abs(s->c.eqGain[6].load())>.01f)continue;float next=pulse::maskingCut(s->c.bandEnergy[1].load()*s->c.gain.load()*s->c.gain.load(),vocal);if(next<cut){selected=i;cut=next;}}}
  apply.setEnabled(selected>=0&&mode!=1);recommendation.setText(selected>=0?strips[selected]->name.getText()+": suggested "+String(cut,1)+" dB at 2.5 kHz (unused EQ 7)":String("No masking cut suggested. Assign vocal and instrument roles; enable analysis."),dontSendNotification);
  for(int i=0;i<4;++i)modes[i].setToggleState(mode==std::array<int,4>{1,2,4,3}[i],dontSendNotification);channelTable.setSize(std::max(1,channelViewport.getWidth()-12),std::max(channelViewport.getHeight(),30+23*strips.size()));{
   // Lean UI: repaint the page and channel table only when their displayed values change.
   pulse::DisplaySignature table,page;table.integer(strips.size()).integer(channelTable.getWidth());
   for(auto* s:strips)table.text(s->name.getText()).db(s->c.peak.load()).db(s->c.postPeak.load()).flag(s->lock.getToggleState()).flag(s->c.mute.load());
   tableGate.repaintIfChanged(channelTable,table);
   const bool analysing=e.analyzeMix.load()&&e.enabled.load()&&!strips.isEmpty();
   page.flag(e.analyzeMix.load()).flag(e.enabled.load()).flag(e.peak.load()<.9f).flag(analysing).integer(getWidth()).integer(getHeight());
   // Live values repaint only their own cards: loudness/peak and frequency balance.
   pulse::DisplaySignature loud,spectrum;loud.db(e.peak.load(),.5f,-60.f).num(e.shortLufs.load(),.1);
   if(analysing){std::array<float,3> energy{};for(auto* s:strips)if(!s->c.mute.load())for(int b=0;b<3;++b)energy[b]+=s->c.bandEnergy[b].load();
    for(float v:energy)spectrum.num(10.0*std::log10(std::max(1e-10f,v)),.25);}
   if(pageGate.changed(page)){repaint();loudGate.invalidate();spectrumGate.invalidate();loudGate.changed(loud);spectrumGate.changed(spectrum);}
   else{loudGate.repaintIfChanged(*this,loud,loudBox);spectrumGate.repaintIfChanged(*this,spectrum,spectrumBox);}
  }if(armed&&ready&&mode!=1&&e.shortLufs.load()>-60&&onMasterStep){float db=Decibels::gainToDecibels(e.master.load(),-60.f);float step=pulse::masterStep(e.shortLufs.load(),target.getSelectedId()==3?-14.f:target.getSelectedId()==2?-16.f:-18.f,Decibels::gainToDecibels(e.estimatedTruePeak.load(),-100.f),db,anchor);if(std::abs(step)>.0001f)onMasterStep(step);}
 }
 void paint(Graphics& g)override{
  g.fillAll(PulseTheme::bgPrimary);
  pulseui::card(g,stateBox,"AI Engineer / mode");pulseui::card(g,loudBox,"Output loudness target");
  pulseui::card(g,spectrumBox,"Frequency balance");pulseui::card(g,suggestBox,"Mix recommendations");pulseui::card(g,channelBox,"Channel analysis");
  auto a=stateBox.reduced(8).withTrimmedTop(65);
  pulseui::kv(g,a.removeFromTop(25),"Analysis",e.analyzeMix.load()?"Local DSP enabled":"Off");
  pulseui::kv(g,a.removeFromTop(25),"Channel locks","Respected");
  pulseui::kv(g,a.removeFromTop(25),"Automation guard",e.enabled.load()&&e.peak.load()<.9f?"Review mode / locks":"Paused");
  a=loudBox.reduced(8).withTrimmedTop(32);g.setColour(PulseTheme::cyan);g.setFont(PulseTheme::font(20,true));
  float l=e.shortLufs.load();g.drawText(l>-99?String(l,1)+" LUFS":"-- LUFS",a.removeFromTop(28),Justification::centredLeft);
  auto levelRow=a.removeFromTop(20);g.setFont(10.f);g.drawText("Peak",levelRow.removeFromLeft(42),Justification::centredLeft);
  pulseui::meter(g,levelRow.reduced(2,6),e.peak.load());
  auto plot=spectrumBox.reduced(10).withTrimmedTop(36);
  auto footer=plot.removeFromBottom(17);g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(10));
  g.drawFittedText("Measured low, mid and high energy - no FFT when offline",footer,Justification::centredLeft,1);
  if(plot.getWidth()>20&&plot.getHeight()>15){
   for(int i=0;i<=5;++i){int x=plot.getX()+i*plot.getWidth()/5;g.setColour(PulseTheme::border.withAlpha(.7f));g.drawVerticalLine(x,(float)plot.getY(),(float)plot.getBottom());}
   for(int i=0;i<=3;++i){int y=plot.getY()+i*plot.getHeight()/3;g.setColour(PulseTheme::border.withAlpha(.7f));g.drawHorizontalLine(y,(float)plot.getX(),(float)plot.getRight());}
   bool active=e.analyzeMix.load()&&e.enabled.load()&&!strips.isEmpty();
   if(active){
    std::array<float,3> energy{};for(auto* s:strips)if(!s->c.mute.load())for(int b=0;b<3;++b)energy[b]+=s->c.bandEnergy[b].load();
    std::array<float,3> ys{};for(int b=0;b<3;++b){float v=juce::jlimit(0.f,1.f,(10.f*std::log10(std::max(1e-10f,energy[b]))+70.f)/70.f);ys[b]=plot.getBottom()-plot.getHeight()*v;}
    float x0=(float)plot.getX(),xm=(float)plot.getCentreX(),x2=(float)plot.getRight();
    juce::Path curve;curve.startNewSubPath(x0,ys[0]);curve.quadraticTo(xm,ys[1],xm,ys[1]);curve.quadraticTo(x2,ys[2],x2,ys[2]);
    auto fill=curve;fill.lineTo(x2,(float)plot.getBottom());fill.lineTo(x0,(float)plot.getBottom());fill.closeSubPath();
    g.setColour(PulseTheme::cyan.withAlpha(.12f));g.fillPath(fill);g.setColour(PulseTheme::cyan);g.strokePath(curve,juce::PathStrokeType(1.6f));
   }else{g.setColour(PulseTheme::muted);g.drawFittedText("Enable analysis with an active input to view frequency balance",plot.reduced(8),Justification::centred,2);}
  }
  auto table=suggestBox.reduced(10).withTrimmedTop(34).removeFromTop(21);
  g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(10,true));
  g.drawText("CHANNEL",table.removeFromLeft(table.getWidth()/3),Justification::centredLeft);
  g.drawText("SUGGESTION",table.removeFromLeft(table.getWidth()/2),Justification::centredLeft);
  g.drawText("ACTION",table,Justification::centredLeft);
 }
 void resized()override{auto r=getLocalBounds().reduced(5);auto row=r.removeFromTop(std::min(170,r.getHeight()/3));stateBox=row.removeFromLeft((row.getWidth()-6)/2);row.removeFromLeft(6);loudBox=row;r.removeFromTop(6);row=r.removeFromTop(std::min(155,r.getHeight()/2));spectrumBox=row.removeFromLeft((row.getWidth()-6)/2);row.removeFromLeft(6);suggestBox=row;r.removeFromTop(6);channelBox=r;auto a=stateBox.reduced(8).withTrimmedTop(32).removeFromTop(28);for(int i=0;i<4;++i)modes[i].setBounds(a.removeFromLeft(a.getWidth()/(4-i)).reduced(1));a=loudBox.reduced(8).withTrimmedTop(82);auto t=a.removeFromTop(25);target.setBounds(t.removeFromLeft(t.getWidth()/2).reduced(1));profile.setBounds(t.reduced(1));t=a.removeFromTop(25);learn.setBounds(t.removeFromLeft(t.getWidth()/2).reduced(1));autoMaster.setBounds(t.reduced(1));a=suggestBox.reduced(8).withTrimmedTop(57);apply.setBounds(a.removeFromBottom(26));recommendation.setBounds(a);channelViewport.setBounds(channelBox.reduced(6).withTrimmedTop(30));modeCard.setVisible(false);guard.setVisible(false);}
};
