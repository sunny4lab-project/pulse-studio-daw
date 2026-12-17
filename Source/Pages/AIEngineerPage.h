#pragma once
#include "../MixerStrip.h"
#include "../UI/EnterpriseCard.h"
#include "../UI/WorkspaceCards.h"
#include "../UI/RepaintGate.h"
#include "../MixAnalysis.h"
#include "AIControlRoom.h"
// Advisory DSP, not a trained model. All EQ edits are opt-in and bounded.
class AIEngineerPage : public juce::Component {
 Engine& e;OwnedArray<Strip>& strips;EnterpriseCard modeCard,guard;Label recommendation;pulse::RepaintGate pageGate,tableGate,loudGate,spectrumGate;
 TextButton learn{"Analyze / suggest"},apply{"Undo last change"},autoMaster{"Auto master"};ComboBox target,profile;
 // Suggestions: rule-based analysis of existing measurements (MixAnalysis.h); applied only on request.
 // Per-channel FFT on demand (ChannelSpectrum.h): one channel captured at a time while the
 // page is visible and analysis is on; results are cached and reused between refreshes.
 pulse::spectrum::Analyzer fft;pulse::spectrum::Scheduler spectra;double captureStarted=0;int spectraShown=0;
 static double clockSeconds(){return juce::Time::getMillisecondCounterHiRes()*.001;}
 void serviceSpectra(bool active){
  auto& cap=e.channelCapture;const double now=clockSeconds();
  if(!active){cap.cancel();if(cap.ready_channel()>=0)cap.release();return;}
  if(const int ch=cap.ready_channel();ch>=0){
   if(ch<e.channelCount()&&ch<strips.size()){auto r=fft.analyze(cap.data(),pulse::spectrum::fftSize,e.rate.load());r.time=now;spectra.store(ch,r);
    if(r.valid){const auto three=r.threeBands();for(int b=0;b<3;++b)e.ch[(size_t)ch].bandEnergy[(size_t)b]=three[(size_t)b];e.ch[(size_t)ch].inputPower=r.meanSquare;}}
   cap.release();}
  else if(cap.busy()&&now-captureStarted>pulse::spectrum::Scheduler::captureTimeout)cap.cancel();
  if(!cap.busy()&&cap.ready_channel()<0){
   std::vector<bool> active((size_t)strips.size());
   for(int i=0;i<strips.size();++i){auto& c=strips[i]->c;active[(size_t)i]=!c.mute.load()&&c.peak.load()>pulse::mixai::Thresholds::signalPeak;}
   if(const int next=spectra.next(active,now);next>=0&&cap.request(next))captureStarted=now;}
 }
 int spectraMeasured()const{int n=0;const double now=clockSeconds();for(int i=0;i<strips.size();++i)if(spectra.get(i,now))++n;return n;}
 pulse::mixai::Analyzer analyzer;double lastAnalysis=0;public:AIControlRoom controlRoom{e,strips};
 void setAiPanel(Component* p){aiPanel=p;if(p){addChildComponent(p);addAndMakeVisible(aiTab);aiTab.setClickingTogglesState(true);aiTab.setTooltip("Show the AI Mix Assistant in place of the channel analysis");aiTab.onClick=[this]{resized();repaint();};}}
 void showAiPanelForTest(bool on){aiTab.setToggleState(on,dontSendNotification);resized();}
private:Component* aiPanel=nullptr;TextButton aiTab{"AI Mix"};int currentMode=1;pulse::RepaintGate suggestGate;
 static constexpr int maxRows=6,rowHeight=36;
 struct Row{TextButton apply{"Apply"},dismiss;};std::array<Row,maxRows> rows;
 struct Undo{int channel=-2;pulse::mixai::Action action=pulse::mixai::Action::none;float previous=0;String channelName,label;bool valid()const{return channel>-2;}} undo;
 std::array<TextButton,4> modes;juce::Rectangle<int> channelArea,stateBox,loudBox,spectrumBox,suggestBox,channelBox;Viewport channelViewport;struct ChannelTable:Component{OwnedArray<Strip>& strips;explicit ChannelTable(OwnedArray<Strip>& s):strips(s){setOpaque(true);/* paint() fills its whole area, so updates need not repaint the page behind it */}void paint(Graphics& g)override{g.fillAll(PulseTheme::panel);g.setFont(PulseTheme::font(11.5f));auto a=getLocalBounds().reduced(5);auto row=[&](juce::Rectangle<int> q,String n,String in,String out,String state){g.setColour(PulseTheme::border);g.drawHorizontalLine(q.getBottom()-1,0,(float)getWidth());g.setColour(PulseTheme::text);int w=q.getWidth()/4;for(auto t:{n,in,out,state})g.drawFittedText(t,q.removeFromLeft(w).reduced(3,0),Justification::centredLeft,1);};row(a.removeFromTop(23),"Channel","Input peak","Post-fader","State");if(strips.isEmpty()){auto m=a.removeFromTop(std::min(120,a.getHeight())).withSizeKeepingCentre(std::min(a.getWidth(),520),56);g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(14.f,true));g.drawFittedText("No input channels yet",m.removeFromTop(22),Justification::centred,1);g.setColour(pulse::look::c(0xffa3aeb8));g.setFont(PulseTheme::font(12.f));g.drawFittedText("Levels and state for each channel appear here once you create mixer inputs in Settings > Audio devices.",m,Justification::centredTop,2);}for(auto* s:strips)row(a.removeFromTop(23),s->name.getText(),String(Decibels::gainToDecibels(s->c.peak.load(),-100.f),1)+" dBFS",String(Decibels::gainToDecibels(s->c.postPeak.load(),-100.f),1)+" dBFS",s->lock.getToggleState()?"Locked":s->c.mute.load()?"Muted":"Available");}} channelTable{strips};float anchor=0;int selected=-1;float cut=0;int lastMode=0;bool armed=false;
std::vector<pulse::mixai::ChannelMetrics> measure()const{
  std::vector<pulse::mixai::ChannelMetrics> out;out.reserve((size_t)strips.size());
  for(auto* s:strips){pulse::mixai::ChannelMetrics m;auto& c=s->c;m.name=s->name.getText().toStdString();m.role=s->role.getSelectedId();
   m.muted=c.mute.load();m.locked=s->lock.getToggleState();m.toneBypass=c.toneBypass.load();m.peak=c.peak.load();m.meanSquare=c.inputPower.load();
   for(int b=0;b<3;++b)m.band[(size_t)b]=c.bandEnergy[(size_t)b].load();m.fader=c.gain.load();
   if(const auto* r=spectra.get((int)out.size(),clockSeconds())){m.hasSpectrum=true;m.spectrum=r->power;m.meanSquare=r->meanSquare;}m.highPassHz=c.hp.load();m.trimDb=c.trimDb.load();
   m.deEssDb=c.deessThreshold.load();m.presenceGainDb=c.eqGain[6].load();out.push_back(std::move(m));}
  return out;
 }
 float targetLufs()const{return target.getSelectedId()==3?-14.f:target.getSelectedId()==2?-16.f:-18.f;}
 bool analysisActive()const{return e.analyzeMix.load()&&e.enabled.load()&&e.devices.getCurrentAudioDevice()!=nullptr;}
 static String describe(const pulse::mixai::Suggestion& sg){return String(sg.title)+" - "+String(sg.detail);}
public:
 // Applies one suggestion (operator request). Re-checks the target, records a one-step undo.
 bool applySuggestion(const pulse::mixai::Suggestion& sg){
  using pulse::mixai::Action;if(!sg.canApply()||currentMode==1)return false;
  Strip* s=nullptr;
  if(sg.channel>=0){if(sg.channel>=strips.size())return false;s=strips[sg.channel];
   if(sg.title.rfind(s->name.getText().toStdString()+": ",0)!=0||s->lock.getToggleState())return false;}// strip list changed or locked since
  Undo u;u.channel=sg.channel;u.action=sg.action;u.channelName=s?s->name.getText():String("Master");u.label=String(sg.title);
  switch(sg.action){
   case Action::setTrim:u.previous=s->c.trimDb.load();s->c.trimDb=juce::jlimit(-24.f,24.f,sg.value);break;
   case Action::setHighPass:u.previous=(float)s->hp.getValue();s->hp.setValue(juce::jlimit(0.f,250.f,sg.value),sendNotificationSync);break;
   case Action::setDeEss:u.previous=s->c.deessThreshold.load();s->c.deessThreshold=juce::jlimit(-80.f,-6.f,sg.value);break;
   case Action::setPresenceCut:u.previous=s->c.eqGain[6].load();s->c.eqFreq[6]=2500;s->c.eqQ[6]=1;s->c.eqGain[6]=juce::jlimit(-3.f,0.f,sg.value);break;
   case Action::enableLimiter:u.previous=e.limiterEnabled.load()?1.f:0.f;e.limiterEnabled=true;break;
   default:return false;}
  undo=u;analyzer.applied(sg.key);suggestGate.invalidate();layoutRows();repaint(suggestBox);return true;
 }
 bool undoLast(){
  using pulse::mixai::Action;if(!undo.valid())return false;
  Strip* s=undo.channel>=0&&undo.channel<strips.size()?strips[undo.channel]:nullptr;
  if(undo.channel>=0&&(!s||s->name.getText()!=undo.channelName)){undo={};layoutRows();return false;}
  switch(undo.action){
   case Action::setTrim:s->c.trimDb=undo.previous;break;
   case Action::setHighPass:s->hp.setValue(undo.previous,sendNotificationSync);break;
   case Action::setDeEss:s->c.deessThreshold=undo.previous;break;
   case Action::setPresenceCut:s->c.eqGain[6]=undo.previous;break;
   case Action::enableLimiter:e.limiterEnabled=undo.previous>.5f;break;
   default:break;}
  undo={};layoutRows();repaint(suggestBox);return true;
 }
 const std::vector<pulse::mixai::Suggestion>& suggestions()const{return analyzer.current();}
 // Test hooks for the on-demand FFT.
 void serviceSpectraForTest(){serviceSpectra(true);}
 const pulse::spectrum::Result* spectrumForTest(int channel)const{return spectra.get(channel,clockSeconds());}
 const pulse::spectrum::Result* spectrumFor(int channel)const{return spectra.get(channel,clockSeconds());}   /* Phase 5 analysis uses the FFT bands when measured */
 std::uint64_t spectraAnalysedForTest()const{return spectra.analysedCount();}
 std::vector<pulse::mixai::ChannelMetrics> measureForTest()const{return measure();}
 // Test hook: feed measurements directly (no audio device needed).
 const std::vector<pulse::mixai::Suggestion>& analyse(const std::vector<pulse::mixai::ChannelMetrics>& m,const pulse::mixai::MasterMetrics& master,double dt){analyzer.update(m,master,dt);layoutRows();return analyzer.current();}
 void setModeForTest(int mode){currentMode=mode;layoutRows();}
 std::function<void(float)> onMasterStep;std::function<void(int)> onMode;
 AIEngineerPage(Engine& engine,OwnedArray<Strip>& s):e(engine),strips(s){setOpaque(true);
  for(auto* c:std::array<Component*,8>{&modeCard,&guard,&recommendation,&learn,&apply,&autoMaster,&target,&profile})addAndMakeVisible(c);
  const char* names[]={"Manual","Assisted","Hybrid","Autonomous"};const int ids[]={1,2,4,3};for(int i=0;i<4;++i){modes[i].setButtonText(names[i]);addAndMakeVisible(modes[i]);modes[i].onClick=[this,i,id=ids[i]]{if(onMode)onMode(id);};}channelViewport.setViewedComponent(&channelTable,false);addAndMakeVisible(channelViewport);recommendation.setFont(Font(11.f));recommendation.setJustificationType(Justification::topLeft);learn.setClickingTogglesState(true);learn.onClick=[this]{e.analyzeMix=learn.getToggleState();};
  target.addItem("-18 LUFS",1);target.addItem("-16 LUFS",2);target.addItem("-14 LUFS",3);target.setSelectedId(1,dontSendNotification);
  profile.addItem("Balanced",1);profile.addItem("Praise",2);profile.addItem("Worship",3);profile.addItem("Sermon",4);profile.setSelectedId(1,dontSendNotification);
  for(int i=0;i<maxRows;++i){auto& r=rows[(size_t)i];r.dismiss.setButtonText(juce::String::fromUTF8("\xe2\x9c\x95"));r.dismiss.setTooltip("Dismiss this suggestion");
   r.apply.setTooltip("Apply this change (Assisted, Hybrid or Autonomous mode). Undo last change reverts it.");
   r.apply.onClick=[this,i]{if(i<(int)analyzer.current().size())applySuggestion(analyzer.current()[(size_t)i]);};
   r.dismiss.onClick=[this,i]{if(i<(int)analyzer.current().size()){analyzer.dismiss(analyzer.current()[(size_t)i].key);layoutRows();repaint(suggestBox);}};
   addChildComponent(r.apply);addChildComponent(r.dismiss);}
  learn.setTooltip("Measure each channel's level and low/mid/high balance and suggest fixes. Nothing changes until you click Apply.");
  autoMaster.setClickingTogglesState(true);autoMaster.onClick=[this]{armed=autoMaster.getToggleState();anchor=Decibels::gainToDecibels(e.master.load(),-60.f);};
  apply.onClick=[this]{undoLast();};
  controlRoom.measure=[this]{return measure();};controlRoom.targetLufs=[this]{return targetLufs();};
  controlRoom.onMasterStep=[this](float step){if(onMasterStep)onMasterStep(step);else e.master=Decibels::decibelsToGain(Decibels::gainToDecibels(e.master.load(),-60.f)+step,-60.f);};
  addAndMakeVisible(controlRoom);
 }
 int getMixProfile()const{return profile.getSelectedId();}
 void refresh(int mode){
  if(mode!=lastMode){if(mode==1){armed=false;autoMaster.setToggleState(false,dontSendNotification);}lastMode=mode;}
  bool solo=false;for(auto& c:e.ch)solo|=c.solo.load();
  bool ready=e.enabled.load()&&e.devices.getCurrentAudioDevice()!=nullptr&&!solo&&e.peak.load()<.9f;
  modeCard.set("MIXING MODE",mode==1?"Manual":mode==2?"Assisted":mode==4?"Hybrid":"Autonomous",profile.getText()+" - rule-based fader control");
  guard.set("AUTOMATION GUARD",ready?"Ready":"Paused",ready?"Locks and gain bounds apply":"Live off, solo or high peak",ready?PulseTheme::cyan:pulse::look::c(0xffe8bc62));
  currentMode=mode;
  serviceSpectra(analysisActive());
  {const double now=juce::Time::getMillisecondCounterHiRes()*.001;const double dt=lastAnalysis>0?now-lastAnalysis:0;lastAnalysis=now;
   if(analysisActive()){pulse::mixai::MasterMetrics m;m.active=true;m.shortLufs=e.shortLufs.load();m.truePeakDb=juce::Decibels::gainToDecibels(e.estimatedTruePeak.load(),-100.f);m.targetLufs=targetLufs();m.limiterOn=e.limiterEnabled.load();
    analyzer.update(measure(),m,dt);}else if(!analyzer.current().empty())analyzer.reset();
   pulse::DisplaySignature sg;sg.flag(analysisActive()).integer(mode).flag(undo.valid()).text(undo.label).integer(suggestBox.getWidth());
   for(auto& x:analyzer.current())sg.text(String(x.key)).text(String(x.detail));
   if(suggestGate.changed(sg)){layoutRows();repaint(suggestBox);}}
  for(int i=0;i<4;++i)modes[i].setToggleState(mode==std::array<int,4>{1,2,4,3}[i],dontSendNotification);channelTable.setSize(std::max(1,channelViewport.getWidth()-12),std::max(channelViewport.getHeight(),30+23*strips.size()));{
   // Lean UI: repaint the page and channel table only when their displayed values change.
   pulse::DisplaySignature table,page;table.integer(strips.size()).integer(channelTable.getWidth());
   for(auto* s:strips)table.text(s->name.getText()).db(s->c.peak.load()).db(s->c.postPeak.load()).flag(s->lock.getToggleState()).flag(s->c.mute.load());
   tableGate.repaintIfChanged(channelTable,table);
   const bool analysing=e.analyzeMix.load()&&e.enabled.load()&&!strips.isEmpty();
   spectraShown=spectraMeasured();page.integer(spectraShown).flag(e.analyzeMix.load()).flag(e.enabled.load()).flag(e.peak.load()<.9f).flag(analysing).integer(getWidth()).integer(getHeight());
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
  pulseui::card(g,spectrumBox,"Frequency balance");pulseui::card(g,suggestBox,"Mix recommendations");pulseui::card(g,channelArea,"Channel analysis");
  auto a=stateBox.reduced(8).withTrimmedTop(65);
  pulseui::kv(g,a.removeFromTop(25),"Analysis",e.analyzeMix.load()?"Per-channel FFT: "+String(spectraShown)+" of "+String(strips.size())+" channels":"Off");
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
  {auto list=suggestList();const auto& items=analyzer.current();
   if(items.empty()){g.setColour(pulse::look::c(0xffa3aeb8));g.setFont(PulseTheme::font(11.5f));
    g.drawFittedText(!e.analyzeMix.load()?"Click Analyze / suggest to measure each channel and get suggestions."
      :!analysisActive()?"Analysis is on. Suggestions appear while audio is running with live inputs on."
      :"No issues found. Suggestions appear here when a channel clips, is too quiet, builds up low end or masks the vocal.",list.reduced(4,0).removeFromTop(40),Justification::topLeft,3);}
   for(int i=0;i<std::min((int)items.size(),visibleRows());++i){auto row=list.removeFromTop(rowHeight);const auto& sg=items[(size_t)i];
    g.setColour(sg.priority==0?pulse::look::c(0xfffb7185):sg.priority==1?pulse::look::c(0xffefb379):PulseTheme::cyan);g.fillRoundedRectangle(row.removeFromLeft(3).reduced(0,4).toFloat(),1.5f);row.removeFromLeft(7);
    row.removeFromRight(rows[0].apply.isVisible()||currentMode!=1?92:30);
    g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(11.5f,true));g.drawFittedText(String(sg.title),row.removeFromTop(17),Justification::bottomLeft,1);
    g.setColour(pulse::look::c(0xffa3aeb8));g.setFont(PulseTheme::font(10.5f));g.drawFittedText(String(sg.detail),row,Justification::topLeft,1,.85f);
    g.setColour(PulseTheme::border.withAlpha(.6f));g.drawHorizontalLine(row.getBottom(),(float)list.getX(),(float)list.getRight());}
   if((int)items.size()>visibleRows()){g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(10.5f));g.drawText("+ "+String((int)items.size()-visibleRows())+" more",list.removeFromTop(16),Justification::centredLeft);}
   auto foot=suggestFooter();g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(10.5f));
   g.drawFittedText(undo.valid()?"Last change: "+undo.label:currentMode==1&&!items.empty()?String("Manual mode: switch to Assisted to apply suggestions."):String(),foot.withTrimmedRight(apply.getWidth()+8),Justification::centredLeft,1);}
 }
 juce::Rectangle<int> suggestList()const{return suggestBox.reduced(10).withTrimmedTop(32).withTrimmedBottom(32);}
 juce::Rectangle<int> suggestFooter()const{return suggestBox.reduced(10).removeFromBottom(26);}
 int visibleRows()const{return juce::jlimit(0,maxRows,suggestList().getHeight()/rowHeight);}
 void layoutRows(){
  const auto& items=analyzer.current();auto list=suggestList();
  for(int i=0;i<maxRows;++i){auto& r=rows[(size_t)i];const bool show=i<(int)items.size()&&i<visibleRows();
   r.dismiss.setVisible(show);r.apply.setVisible(show&&items[(size_t)i].canApply()&&currentMode!=1);
   if(show){auto row=list.removeFromTop(rowHeight).reduced(0,6);r.dismiss.setBounds(row.removeFromRight(24));row.removeFromRight(6);r.apply.setBounds(row.removeFromRight(58));}}
  apply.setVisible(undo.valid());apply.setEnabled(undo.valid());
 }
 void resized()override{auto r=getLocalBounds().reduced(5);auto row=r.removeFromTop(std::min(170,r.getHeight()/3));stateBox=row.removeFromLeft((row.getWidth()-6)/2);row.removeFromLeft(6);loudBox=row;r.removeFromTop(6);row=r.removeFromTop(std::min(260,std::max(80,std::min(r.getHeight()*3/5,r.getHeight()-156))));/* PH12: keep at least 150 px for the AI Control Room so its approval buttons stay full height */spectrumBox=row.removeFromLeft((row.getWidth()-6)/2);row.removeFromLeft(6);suggestBox=row;r.removeFromTop(6);channelBox=r;auto a=stateBox.reduced(8).withTrimmedTop(32).removeFromTop(28);for(int i=0;i<4;++i)modes[i].setBounds(a.removeFromLeft(a.getWidth()/(4-i)).reduced(1));a=loudBox.reduced(8).withTrimmedTop(82);auto t=a.removeFromTop(25);target.setBounds(t.removeFromLeft(t.getWidth()/2).reduced(1));profile.setBounds(t.reduced(1));t=a.removeFromTop(25);learn.setBounds(t.removeFromLeft(t.getWidth()/2).reduced(1));autoMaster.setBounds(t.reduced(1));apply.setBounds(suggestFooter().removeFromRight(130));recommendation.setVisible(false);layoutRows();{auto room=channelBox;const bool side=channelBox.getWidth()>=760;   /* AI Control Room beside the channel analysis, or below it when narrow */
   if(side){controlRoom.setBounds(room.removeFromRight(std::max(380,channelBox.getWidth()*2/5)).withTrimmedLeft(6));}else{controlRoom.setBounds(room.removeFromBottom(std::max(170,channelBox.getHeight()/2)).withTrimmedTop(6));}
   channelArea=room;channelViewport.setBounds(room.reduced(6).withTrimmedTop(30));
   if(aiPanel){aiTab.setBounds(room.reduced(6).removeFromTop(24).removeFromRight(70));const bool on=aiTab.getToggleState();aiPanel->setVisible(on);channelViewport.setVisible(!on);if(on)aiPanel->setBounds(room);aiTab.toFront(false);}}modeCard.setVisible(false);guard.setVisible(false);}
};
