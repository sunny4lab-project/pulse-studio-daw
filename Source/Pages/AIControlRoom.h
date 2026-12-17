#pragma once
#include "../MixerStrip.h"
#include "../MixCommands.h"
#include "../AutoMixEngine.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/WorkspaceCards.h"
// AI Control Room: the AI Engineer's command bar. The operator types a request ("tighten the
// vocals", "balance the band", "get the stream ready", "master to -14"); Preview builds a plan
// from the current measurements without changing anything; the plan is listed for review (click a
// row to accept or reject that change); Apply makes the accepted changes to the built-in
// processors; Undo restores every value the last Apply changed. While the console is live, the
// transport is playing or recording is running, Apply asks for explicit approval first.
// Plugins are only recommended (installed ones, by name); they are never loaded by a command.
class AIControlRoom final : public juce::Component {
 using Plan=pulse::mixai::commands::Plan;using Change=pulse::mixai::commands::Change;using Param=pulse::mixai::commands::Param;using Scope=pulse::mixai::commands::Scope;
 Engine& e;juce::OwnedArray<Strip>& strips;
 juce::Label heading{{},"AI CONTROL ROOM"},status;
 juce::TextEditor command;juce::ComboBox quick;
 juce::TextButton preview{"Preview changes"},keep{"Keep current mix"},applyButton{"Apply"},undoButton{"Undo"},send{"Send"};juce::Label listHeading{{},"PROPOSED CHANGES"};
 pulse::mixai::commands::Planner planner;Plan plan;
 struct Applied{std::vector<Change> changes;bool broadcastEqWasEnabled=false;bool valid()const{return !changes.empty();}} last;
 struct PlanView final : juce::Component {
  AIControlRoom& owner;explicit PlanView(AIControlRoom& o):owner(o){}
  static constexpr int rowHeight=34,noteHeight=18;
  int heightFor()const{return 4+(int)owner.plan.changes.size()*rowHeight+(int)owner.plan.notes.size()*noteHeight+(owner.plan.error.empty()?0:noteHeight*2);}
  void paint(juce::Graphics& g)override{
   g.fillAll(PulseTheme::panel);auto a=getLocalBounds().reduced(4,2);
   if(!owner.plan.error.empty()){g.setColour(pulse::look::c(0xffefb379));g.setFont(PulseTheme::font(11.f));g.drawFittedText(owner.plan.error,a.removeFromTop(noteHeight*2),juce::Justification::topLeft,2);}
   for(auto& c:owner.plan.changes){auto row=a.removeFromTop(rowHeight);
    auto box=row.removeFromLeft(18).withSizeKeepingCentre(12,12).toFloat();g.setColour(PulseTheme::border);g.drawRoundedRectangle(box,2.f,1.f);
    if(c.accepted){g.setColour(PulseTheme::cyan);g.fillRoundedRectangle(box.reduced(2.5f),1.5f);}
    row.removeFromLeft(4);
    g.setColour(c.accepted?PulseTheme::text:PulseTheme::muted);g.setFont(PulseTheme::font(11.5f,true));
    g.drawFittedText(juce::String(c.target)+": "+juce::String(c.label),row.removeFromTop(17),juce::Justification::bottomLeft,1);
    g.setColour(pulse::look::c(0xffa3aeb8));g.setFont(PulseTheme::font(10.5f));
    g.drawFittedText(juce::String(c.reason)+"  (now "+owner.valueText(c.param,c.previous)+")",row,juce::Justification::topLeft,1,.85f);
    g.setColour(PulseTheme::border.withAlpha(.5f));g.drawHorizontalLine(row.getBottom(),(float)a.getX(),(float)a.getRight());}
   g.setFont(PulseTheme::font(10.5f));
   for(auto& n:owner.plan.notes){g.setColour(PulseTheme::muted);g.drawFittedText(juce::String::fromUTF8("\xe2\x80\xa2 ")+juce::String(n),a.removeFromTop(noteHeight),juce::Justification::centredLeft,1,.8f);}
  }
  void mouseDown(const juce::MouseEvent& ev)override{
   const int top=4+(owner.plan.error.empty()?0:noteHeight*2);const int i=(ev.y-top)/rowHeight;
   if(ev.y>=top&&juce::isPositiveAndBelow(i,(int)owner.plan.changes.size()))owner.toggle(i);
  }
 } view{*this};
 juce::Viewport viewport;
 static float gainDb(float linear){return juce::Decibels::gainToDecibels(linear,-60.f);}
 Strip* stripFor(const Change& c)const{
  if(c.scope!=Scope::channel)return nullptr;
  if(!juce::isPositiveAndBelow(c.channel,strips.size()))return nullptr;
  auto* s=strips[c.channel];return s->name.getText()==juce::String(c.target)?s:nullptr;   // the console changed since the plan
 }
 void refreshButtons(){
  const bool idle=plan.acceptedCount()>0;
  applyButton.setEnabled(idle);undoButton.setEnabled(last.valid());keep.setEnabled(!plan.changes.empty()||!plan.notes.empty()||!plan.error.empty());
  applyButton.setButtonText(liveProcessing()?"Apply (live)...":"Apply");
  view.setSize(std::max(1,viewport.getWidth()-10),std::max(viewport.getHeight(),view.heightFor()));view.repaint();
 }
 static std::vector<pulse::mixai::commands::Processor> installedProcessors(){
  std::vector<pulse::mixai::commands::Processor> out;
  const auto file=Engine::deviceSettingsFile().getParentDirectory().getChildFile("plugin-library.xml");
  if(!file.existsAsFile()||file.getSize()>32*1024*1024)return out;
  if(auto xml=juce::XmlDocument::parse(file))if(auto* known=xml->getChildByName("KNOWNPLUGINS")){
   juce::KnownPluginList list;list.recreateFromXml(*known);
   for(auto& d:list.getTypes())out.push_back({d.name.toStdString(),d.manufacturerName.toStdString(),d.category.toStdString(),d.isInstrument});}
  return out;
 }
public:
 std::function<std::vector<pulse::mixai::ChannelMetrics>()> measure;   // the AI Engineer's measurements
 std::function<float()> targetLufs;std::function<void(float)> onMasterStep;
 // AI auto mix engines (AutoMixHost): state for planning, and the actions behind Scope::autoMix changes.
 std::function<void(pulse::mixai::commands::MixState&)> addAutoMixState;
 std::function<float(const Change&)> readAutoMix;std::function<bool(const Change&,float)> writeAutoMix;
 std::function<std::vector<pulse::mixai::commands::Processor>()> processors=[]{return installedProcessors();};
 AIControlRoom(Engine& engine,juce::OwnedArray<Strip>& s):e(engine),strips(s){
  heading.setFont(PulseTheme::font(10.5f,true));heading.setColour(juce::Label::textColourId,PulseTheme::muted);addAndMakeVisible(heading);
  status.setFont(PulseTheme::font(10.5f));status.setColour(juce::Label::textColourId,PulseTheme::muted);addAndMakeVisible(status);
  command.setTextToShowWhenEmpty("Ask the AI Engineer, e.g. \"tighten the vocals\" or \"master to -14\"",PulseTheme::muted);
  command.setTooltip("Type a mixing request and press Enter or Preview. Nothing changes until you review the plan and press Apply.");
  command.onReturnKey=[this]{previewCommand(command.getText());};addAndMakeVisible(command);
  send.setTooltip("Plan this request (same as Preview changes)");send.onClick=[this]{previewCommand(command.getText());};addAndMakeVisible(send);
  keep.setTooltip("Discard the proposed changes and keep the current mix");keep.onClick=[this]{plan={};status.setText("Kept the current mix. Nothing was changed.",juce::dontSendNotification);refreshButtons();};
  listHeading.setFont(PulseTheme::font(10.f,true));listHeading.setColour(juce::Label::textColourId,PulseTheme::muted);addAndMakeVisible(listHeading);
  preview.setColour(juce::TextButton::buttonColourId,PulseTheme::accent);preview.setColour(juce::TextButton::textColourOffId,pulse::look::c(0xff15181c));
  int id=1;for(auto* q:{"Vocal processing","Balance the instruments","Fix muddy or harsh EQ","Control dynamics","Prepare the broadcast mix","Master to -16 LUFS"})quick.addItem(q,id++);
  quick.setTextWhenNothingSelected("Quick request");quick.setTooltip("Fill in a common request");
  quick.onChange=[this]{static const char* text[]={"vocal processing","balance the instruments","fix the muddy and harsh EQ","compress and control dynamics","prepare the broadcast mix","master to -16 LUFS"};
   const int i=quick.getSelectedId()-1;if(i>=0&&i<6){command.setText(text[i]);previewCommand(text[i]);}quick.setSelectedId(0,juce::dontSendNotification);};
  addAndMakeVisible(quick);
  preview.setTooltip("Build a plan from the current measurements. Nothing changes.");preview.onClick=[this]{previewCommand(command.getText());};
  applyButton.setTooltip("Apply the accepted changes. While live, you are asked to approve first.");applyButton.onClick=[this]{requestApply();};
  undoButton.setTooltip("Restore every value the last Apply changed");undoButton.onClick=[this]{undo();};
  for(auto* b:{&preview,&keep,&applyButton,&undoButton})addAndMakeVisible(b);
  viewport.setViewedComponent(&view,false);viewport.setScrollBarsShown(true,false);addAndMakeVisible(viewport);
  status.setText("Read-only until approved. Preview first, apply only what you accept.",juce::dontSendNotification);
  refreshButtons();
 }
 bool liveProcessing()const{return e.enabled.load()||e.transport.isPlaying()||e.trackRecorder.active();}
 juce::String valueText(Param p,float v)const{
  switch(p){case Param::highPassHz:return v<1?juce::String("off"):juce::String(v,0)+" Hz";case Param::compRatio:return juce::String(v,1)+":1";
   case Param::limiterOn:case Param::aiHoldLoudness:return v>.5f?"on":"off";
   case Param::aiLock:return v>.5f?"locked":"unlocked";
   case Param::aiMode:return pulse::aimix::modeName((pulse::aimix::Mode)juce::jlimit(0,pulse::aimix::modeCount-1,juce::roundToInt(v)));
   case Param::aiPriority:return "priority "+juce::String(juce::roundToInt(v));
   case Param::aiBalance:return "current levels";
   case Param::aiTargetLufs:return juce::String(v,1)+" LUFS";case Param::deEssDb:case Param::gateDb:return v<=-79.f?juce::String("off"):juce::String(v,1)+" dB";
   default:return juce::String(v,1)+" dB";}
 }
 pulse::mixai::commands::MixState state()const{
  pulse::mixai::commands::MixState s;auto metrics=measure?measure():std::vector<pulse::mixai::ChannelMetrics>{};
  for(int i=0;i<strips.size();++i){auto& c=strips[i]->c;pulse::mixai::commands::ChannelState x;
   if(i<(int)metrics.size())static_cast<pulse::mixai::ChannelMetrics&>(x)=metrics[(size_t)i];
   else{x.name=strips[i]->name.getText().toStdString();x.role=strips[i]->role.getSelectedId();x.fader=c.gain.load();x.peak=c.peak.load();x.meanSquare=c.inputPower.load();x.muted=c.mute.load();x.locked=strips[i]->lock.getToggleState();x.highPassHz=c.hp.load();x.deEssDb=c.deessThreshold.load();}
   x.compThresholdDb=c.threshold.load();x.compRatio=c.ratio.load();x.gateDb=c.gateThreshold.load();
   for(int b=0;b<8;++b)x.eqGain[(size_t)b]=c.eqGain[(size_t)b].load();
   x.onBroadcast=!c.broadcastMute.load()&&c.broadcastGain.load()>0.f;x.broadcastGain=c.broadcastGain.load();
   s.channels.push_back(std::move(x));}
  s.master.active=e.enabled.load();s.master.shortLufs=e.shortLufs.load();s.master.truePeakDb=gainDb(e.estimatedTruePeak.load());s.master.targetLufs=targetLufs?targetLufs():-18.f;s.master.limiterOn=e.limiterEnabled.load();
  s.masterDb=gainDb(e.master.load());s.limiterCeilingDb=e.limiterCeiling.load();
  s.broadcastActive=e.broadcastShortLufs.load()>-99.f;s.broadcastShortLufs=e.broadcastShortLufs.load();s.broadcastTruePeakDb=gainDb(e.broadcastTruePeakEstimate.load());s.broadcastMasterDb=gainDb(e.broadcastMasterGain.load());
  for(int b=0;b<3;++b)s.broadcastEq[(size_t)b]=e.broadcastEqEnabled.load()?e.broadcastEqGain[(size_t)b].load():0.f;
  if(processors)s.plugins=processors();
  if(addAutoMixState)addAutoMixState(s);
  return s;
 }
 // Preview: plan only. Returns the plan for tests.
 const Plan& previewCommand(const juce::String& text){
  plan=planner.plan(text.trim().toStdString(),state());
  status.setText(!plan.error.empty()?juce::String("No plan."):plan.changes.empty()?juce::String("No changes needed."):juce::String(plan.changes.size())+" proposed change"+(plan.changes.size()==1?"":"s")+" - click a row to reject it, then Apply.",juce::dontSendNotification);
  refreshButtons();return plan;
 }
 const Plan& currentPlan()const{return plan;}
 void toggle(int i){if(juce::isPositiveAndBelow(i,(int)plan.changes.size())){plan.changes[(size_t)i].accepted=!plan.changes[(size_t)i].accepted;refreshButtons();}}
 void requestApply(){
  if(!liveProcessing()){applyPlan(false);return;}
  juce::Component::SafePointer<AIControlRoom> self(this);
  juce::AlertWindow::showOkCancelBox(juce::AlertWindow::WarningIcon,"Apply to live processing?",
   juce::String(plan.acceptedCount())+" change(s) will be made to the live console now (the audience and the stream will hear them). Undo restores the previous values.",
   "Apply now","Cancel",this,juce::ModalCallbackFunction::create([self](int r){if(self&&r==1)self->applyPlan(true);}));
 }
 // Apply: refused while live unless the operator approved. Returns the number of changes made.
 int applyPlan(bool operatorApproved){
  if(liveProcessing()&&!operatorApproved){status.setText("Live: approve the changes before they are applied.",juce::dontSendNotification);return 0;}
  Applied done;done.broadcastEqWasEnabled=e.broadcastEqEnabled.load();int skipped=0;
  for(auto& c:plan.changes){if(!c.accepted)continue;auto x=c;x.previous=read(c);if(write(c,c.value))done.changes.push_back(x);else ++skipped;}
  const int n=(int)done.changes.size();if(n>0)last=std::move(done);
  status.setText(juce::String(n)+" change(s) applied"+(skipped?", "+juce::String(skipped)+" skipped (console changed or locked)":juce::String())+". Undo restores them.",juce::dontSendNotification);
  plan={};refreshButtons();return n;
 }
 bool undo(){
  if(!last.valid())return false;
  for(auto it=last.changes.rbegin();it!=last.changes.rend();++it)write(*it,it->previous);
  if(!last.broadcastEqWasEnabled)e.broadcastEqEnabled=false;
  last={};status.setText("Restored the values from before the last Apply.",juce::dontSendNotification);refreshButtons();return true;
 }
 bool canUndo()const{return last.valid();}
 float read(const Change& c)const{
  if(c.scope==Scope::autoMix)return readAutoMix?readAutoMix(c):c.previous;
  if(c.scope==Scope::master){if(c.param==Param::limiterOn)return e.limiterEnabled.load()?1.f:0.f;if(c.param==Param::limiterCeilingDb)return e.limiterCeiling.load();return gainDb(e.master.load());}
  if(c.scope==Scope::broadcastMaster){if(c.param==Param::broadcastEqDb)return e.broadcastEqGain[(size_t)juce::jlimit(0,2,c.band)].load();return gainDb(e.broadcastMasterGain.load());}
  auto* s=stripFor(c);if(!s)return c.previous;auto& ch=s->c;
  switch(c.param){case Param::faderDb:return (float)s->gain.getValue();case Param::trimDb:return ch.trimDb.load();case Param::highPassHz:return ch.hp.load();
   case Param::eqGainDb:return ch.eqGain[(size_t)juce::jlimit(0,7,c.band)].load();case Param::deEssDb:return ch.deessThreshold.load();case Param::compThresholdDb:return ch.threshold.load();
   case Param::compRatio:return ch.ratio.load();case Param::gateDb:return ch.gateThreshold.load();case Param::broadcastSendDb:return gainDb(ch.broadcastGain.load());default:return c.previous;}
 }
 bool write(const Change& c,float v){
  using juce::jlimit;
  if(c.scope==Scope::autoMix)return writeAutoMix&&writeAutoMix(c,v);
  if(c.scope==Scope::master){
   if(c.param==Param::limiterOn){e.limiterEnabled=v>.5f;return true;}
   if(c.param==Param::limiterCeilingDb){e.limiterCeiling=jlimit(-12.f,0.f,v);return true;}
   if(c.param==Param::masterDb){const float now=gainDb(e.master.load()),next=jlimit(-60.f,0.f,v);if(onMasterStep)onMasterStep(next-now);else e.master=juce::Decibels::decibelsToGain(next,-60.f);return true;}
   return false;}
  if(c.scope==Scope::broadcastMaster){
   if(c.param==Param::broadcastEqDb){e.broadcastEqGain[(size_t)jlimit(0,2,c.band)]=jlimit(-12.f,12.f,v);e.broadcastEqEnabled=true;return true;}
   if(c.param==Param::broadcastMasterDb){e.broadcastMasterGain=juce::Decibels::decibelsToGain(jlimit(-60.f,6.f,v),-60.f);return true;}
   return false;}
  auto* s=stripFor(c);if(!s||s->lock.getToggleState())return false;auto& ch=s->c;
  switch(c.param){
   case Param::faderDb:s->gain.setValue(jlimit(-60.f,3.5f,v),juce::sendNotificationSync);return true;
   case Param::trimDb:ch.trimDb=jlimit(-24.f,24.f,v);return true;
   case Param::highPassHz:s->hp.setValue(jlimit(0.f,250.f,v),juce::sendNotificationSync);return true;
   case Param::eqGainDb:ch.eqGain[(size_t)jlimit(0,7,c.band)]=jlimit(-12.f,12.f,v);return true;
   case Param::deEssDb:ch.deessThreshold=jlimit(-80.f,-6.f,v);return true;
   case Param::compThresholdDb:ch.threshold=jlimit(-60.f,0.f,v);return true;
   case Param::compRatio:s->ratio.setValue(jlimit(1.f,8.f,v),juce::sendNotificationSync);return true;
   case Param::gateDb:ch.gateThreshold=jlimit(-80.f,-10.f,v);return true;
   case Param::broadcastSendDb:ch.broadcastGain=jlimit(0.f,1.5f,juce::Decibels::decibelsToGain(v,-60.f));return true;
   default:return false;}
 }
 void paint(juce::Graphics& g)override{g.fillAll(PulseTheme::bgPrimary);pulseui::card(g,getLocalBounds(),"AI Control Room");}   /* same card as the rest of the page */
 void resized()override{
  /* Approved AI Engineer frame: proposed changes, review actions, then the ask box at the bottom. */
  heading.setVisible(false);auto r=getLocalBounds().reduced(10).withTrimmedTop(26);
  auto ask=r.removeFromBottom(28);send.setBounds(ask.removeFromRight(64).reduced(1));quick.setBounds(ask.removeFromRight(std::min(150,ask.getWidth()/3)).reduced(1));command.setBounds(ask.reduced(1));
  status.setBounds(r.removeFromBottom(18));r.removeFromBottom(4);
  auto row=r.removeFromBottom(28);
  preview.setBounds(row.removeFromLeft(std::min(124,row.getWidth())).reduced(1));keep.setBounds(row.removeFromLeft(std::min(124,row.getWidth())).reduced(1));
  undoButton.setBounds(row.removeFromRight(std::min(70,row.getWidth())).reduced(1));applyButton.setBounds(row.removeFromRight(std::min(110,row.getWidth())).reduced(1));
  listHeading.setBounds(r.removeFromTop(18));viewport.setBounds(r.reduced(0,2));refreshButtons();
 }
};
