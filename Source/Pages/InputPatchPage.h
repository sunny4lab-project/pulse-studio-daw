#pragma once
#include "../MixerStrip.h"
#include "../UI/EnterpriseTheme.h"
#include "../InputAutoPatch.h"
#include "../UI/SourceMenu.h"
#include <vector>
// One scrollable list, one editor; no per-row widget allocations.
class InputPatchPage : public juce::Component, private juce::ListBoxModel {
 Engine& e; juce::OwnedArray<Strip>& strips; std::array<juce::String,B>& names;
 juce::ListBox list{"Input patch",this};juce::Label header,columns,selected,info,leftLabel,rightLabel,busLabel;juce::TextButton autoMap{"Auto-map unassigned"};
 juce::ComboBox left,right,bus;juce::StringArray inputs;int lastCount=-1;bool editing=false;
 // Phase 3: one Source list (Mono / Stereo / Instruments); the separate left / right lists are under Advanced.
 juce::ComboBox source;juce::Label sourceLabel;juce::TextButton advanced{"Advanced"};std::vector<pulse::layout::Choice> shown;juce::StringArray aliases;int shownSerial=-1;
 juce::String sourceText(int l,int r)const{
  constexpr int live=pulse::LiveInstrument::inputIndex,liveEnd=live+pulse::LiveInstrument::virtualInputs;
  if(l<0)return "Unassigned";if(l>=live&&l<liveEnd)return (l-live<2?juce::String("Live instrument"):"Instrument "+juce::String((l-live)/2+1))+(r==l+1?"":" (one side)");
  if(r<0)return pulse::layout::monoLabel(true,l,aliases)+(l<inputs.size()?"":" (inactive)");
  if(r==l+1&&l%2==0)return pulse::layout::pairLabel(true,l/2,aliases)+(r<inputs.size()?"":" (inactive)");
  return pulse::layout::customLabel(true,l,r,aliases)+" (custom)";}
public:
 juce::ComboBox& sourceForTest(){return source;}
 const std::vector<pulse::layout::Choice>& choicesForTest()const{return shown;}
 bool advancedVisibleForTest()const{return left.isVisible()&&right.isVisible();}
 void setAdvancedForTest(bool on){advanced.setToggleState(on,juce::dontSendNotification);resized();}
 juce::String rowTextForTest(int i)const{return juce::isPositiveAndBelow(i,strips.size())?sourceText(strips[i]->c.source.load(),strips[i]->c.rightSource.load()):juce::String();}
private:
 int getNumRows() override{return strips.size();}
 Strip* current() const {int i=list.getSelectedRow();return juce::isPositiveAndBelow(i,strips.size())?strips[i]:nullptr;}
 juce::String inputName(int i,bool r=false) const {return i<0?(r?"Mono":"Unassigned"):i<inputs.size()?inputs[i]:"Slot "+juce::String(i+1)+" (inactive)";}
 void paintListBoxItem(int i,juce::Graphics& g,int w,int h,bool chosen) override {
  if(!juce::isPositiveAndBelow(i,strips.size()))return;auto& s=*strips[i];g.fillAll(chosen?PulseTheme::active:i%2?PulseTheme::panel:PulseTheme::bgPrimary);
  auto r=juce::Rectangle<int>(8,0,w-16,h);g.setFont(PulseTheme::font(12));g.setColour(PulseTheme::text);
  g.drawFittedText(s.name.getText(),r.removeFromLeft(r.getWidth()/4),juce::Justification::centredLeft,1);g.drawFittedText(sourceText(s.c.source.load(),s.c.rightSource.load()),r.removeFromLeft(r.getWidth()*45/100),juce::Justification::centredLeft,1);g.setColour(PulseTheme::muted);g.drawFittedText(s.c.source.load()<0?juce::String():s.c.rightSource.load()>=0?juce::String("Stereo"):juce::String("Mono"),r.removeFromLeft(r.getWidth()/3),juce::Justification::centredLeft,1);
  g.setColour(PulseTheme::cyan);g.drawFittedText(names[juce::jlimit(0,B-1,s.c.bus.load())],r,juce::Justification::centredLeft,1);
 }
 void selectedRowsChanged(int) override{sync();}
 void sync(){
  auto* s=current();bool allowed=s&&e.canEditChannelRoutes();left.setEnabled(allowed);right.setEnabled(allowed);bus.setEnabled(allowed);source.setEnabled(allowed);editing=true;
  if(s){shown=e.inputSourceChoices(s->c.source.load(),s->c.rightSource.load());pulse::srcui::fillBox(source,shown,s->c.source.load(),s->c.rightSource.load());}else{shown.clear();source.clear(juce::dontSendNotification);}
  selected.setText(s?"PATCH: "+s->name.getText():"Select a mixer channel",juce::dontSendNotification);
  if(s){auto addMissing=[](juce::ComboBox& box,int i){if(i>=0&&box.indexOfItemId(i+2)<0)box.addItem(pulse::src::isInstrument(i)?pulse::src::instrumentLabel(i)+(pulse::src::instrumentSideOf(i)?" R":" L"):"Slot "+juce::String(i+1)+" (inactive)",i+2);};addMissing(left,s->c.source.load());addMissing(right,s->c.rightSource.load());left.setSelectedId(s->c.source.load()+2,juce::dontSendNotification);right.setSelectedId(s->c.rightSource.load()+2,juce::dontSendNotification);bus.setSelectedId(s->c.bus.load()+1,juce::dontSendNotification);}
  else{left.setSelectedId(0,juce::dontSendNotification);right.setSelectedId(0,juce::dontSendNotification);bus.setSelectedId(0,juce::dontSendNotification);}editing=false;
 }
 void autoMapUnassigned(){
  if(!e.canEditInserts()||inputs.isEmpty())return;
  std::vector<int> sources,rights;sources.reserve((size_t)strips.size());rights.reserve((size_t)strips.size());
  for(auto* s:strips){sources.push_back(s->c.source.load());rights.push_back(s->c.rightSource.load());}
  auto plan=pulse::planInputAutoPatch(sources,rights,inputs.size());
  int assigned=0;
  for(int i=0;i<strips.size();++i){
   int freeInput=plan[(size_t)i];if(freeInput<0)continue;
   auto* s=strips[i];
   s->refreshInputs(inputs,true);
   s->input.setSelectedId(freeInput+2,juce::sendNotificationSync);
   s->rightInput.setSelectedId(1,juce::sendNotificationSync);
   ++assigned;
  }
  refresh();
  juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon,"Input patch",
   juce::String(assigned)+" channels assigned to unused hardware inputs. Newly mapped channels remain muted.\nExisting input assignments were preserved.");
 }
public:
 InputPatchPage(Engine& engine,juce::OwnedArray<Strip>& s,std::array<juce::String,B>& n):e(engine),strips(s),names(n){
  for(auto* c:std::array<juce::Component*,12>{&list,&header,&columns,&selected,&info,&leftLabel,&rightLabel,&busLabel,&left,&right,&bus,&autoMap})addAndMakeVisible(c);
  for(auto* c:std::array<juce::Component*,3>{&source,&sourceLabel,&advanced})addAndMakeVisible(c);sourceLabel.setText("Source (mono or stereo)",juce::dontSendNotification);
  source.setTitle("Input source");source.setTooltip("Mono: one input. Stereo: an input pair. Only inputs switched on in Settings > Input Configuration are listed.");
  source.onChange=[this]{if(editing)return;const int k=source.getSelectedId()-1;if(auto* s=current();s&&e.canEditInserts()&&k>=0&&k<(int)shown.size())s->assignSource(shown[(size_t)k].left,shown[(size_t)k].right);sync();list.repaint();};
  advanced.setClickingTogglesState(true);advanced.setTooltip("Separate left and right inputs, for custom (nonconsecutive) stereo pairs.");advanced.onClick=[this]{resized();};
  header.setText("HARDWARE INPUT PATCH",juce::dontSendNotification);PulseTheme::style(header,14,true);columns.setText("CHANNEL                         SOURCE                                                 TYPE                    BUS",juce::dontSendNotification);PulseTheme::style(columns,11,false,PulseTheme::muted);PulseTheme::style(selected,12,true);PulseTheme::style(info,11,false,PulseTheme::muted);
  leftLabel.setText("Left / mono (advanced)",juce::dontSendNotification);rightLabel.setText("Right (advanced)",juce::dontSendNotification);busLabel.setText("Destination bus",juce::dontSendNotification);
  list.setRowHeight(28);list.setColour(juce::ListBox::backgroundColourId,PulseTheme::bgPrimary);
  left.onChange=[this]{if(editing)return;if(auto* s=current();s&&e.canEditInserts()){s->refreshInputs(inputs,true);s->input.setSelectedId(left.getSelectedId(),juce::sendNotificationSync);}sync();list.repaint();};
  right.onChange=[this]{if(editing)return;if(auto* s=current();s&&e.canEditInserts()){s->refreshInputs(inputs,true);s->rightInput.setSelectedId(right.getSelectedId(),juce::sendNotificationSync);}sync();list.repaint();};
  bus.onChange=[this]{if(editing)return;if(auto* s=current();s&&e.canEditInserts())s->group.setSelectedId(bus.getSelectedId(),juce::sendNotificationSync);sync();list.repaint();};
  autoMap.setTooltip("Assign unused active hardware input slots to unassigned mixer channels, one mono input each. Existing routes stay unchanged; newly patched channels are muted.");
  autoMap.onClick=[this]{autoMapUnassigned();};
  refresh();
 }
 ~InputPatchPage()override{list.setModel(nullptr);}
 void refresh(){
  auto now=e.activeChannelNames(true);if(shownSerial!=e.layoutSerial.load()){shownSerial=e.layoutSerial.load();left.clear(juce::dontSendNotification);}
  if(now!=inputs||left.getNumItems()==0){aliases=e.layoutDevice(true).aliases;inputs=now;left.clear(juce::dontSendNotification);right.clear(juce::dontSendNotification);left.addItem("Unassigned",1);right.addItem("Mono",1);for(int i=0;i<inputs.size()&&i<pulse::src::hardwareLimit;++i){left.addItem(inputs[i],i+2);right.addItem(inputs[i],i+2);}}   /* P3A-01: hardware ids only; instruments are typed ids above */
  if(bus.getNumItems()!=B){bus.clear(juce::dontSendNotification);for(int b=0;b<B;++b)bus.addItem(names[b].isEmpty()?busName(b):names[b],b+1);}else for(int b=0;b<B;++b)if(names[b].isNotEmpty()&&bus.getItemText(b)!=names[b])bus.changeItemText(b+1,names[b]);
  if(lastCount!=strips.size()){lastCount=strips.size();list.updateContent();if(lastCount>0&&list.getSelectedRow()<0)list.selectRow(0);}
  bool canMap=false;if(e.canEditInserts()&&!inputs.isEmpty())for(auto* s:strips)if(s->c.source.load()<0&&s->c.rightSource.load()<0){canMap=true;break;}
  autoMap.setEnabled(canMap);
  info.setText(!e.canEditInserts()?"Release the routing lock and stop playback/recording to change patches.":inputs.isEmpty()?"Connect an audio device and enable its input channels before assigning patches.":strips.isEmpty()?"Add channels in Mixer, then return here to patch inputs.":"Choose a source for a channel, or auto-map unused inputs (new routes remain muted).",juce::dontSendNotification);
  if(!left.isPopupActive()&&!right.isPopupActive()&&!bus.isPopupActive()&&!source.isPopupActive())sync();list.repaint();
 }
 void resized()override{auto r=getLocalBounds().reduced(6);auto top=r.removeFromTop(28);autoMap.setBounds(top.removeFromRight(std::min(154,top.getWidth()/2)).reduced(2));header.setBounds(top);info.setBounds(r.removeFromTop(26));
  const bool adv=advanced.getToggleState();for(auto* c:std::array<juce::Component*,4>{&left,&right,&leftLabel,&rightLabel})c->setVisible(adv);
  auto edit=r.removeFromTop(adv?132:84);selected.setBounds(edit.removeFromTop(24));auto labels=edit.removeFromTop(20);auto boxes=edit.removeFromTop(28);
  sourceLabel.setBounds(labels.removeFromLeft(labels.getWidth()*55/100).reduced(2,0));busLabel.setBounds(labels.reduced(2,0));
  advanced.setBounds(boxes.removeFromRight(96).reduced(2,1));source.setBounds(boxes.removeFromLeft(boxes.getWidth()*60/100).reduced(2,1));bus.setBounds(boxes.reduced(2,1));
  if(adv){edit.removeFromTop(4);auto l2=edit.removeFromTop(20);leftLabel.setBounds(l2.removeFromLeft(l2.getWidth()/2).reduced(2,0));rightLabel.setBounds(l2.reduced(2,0));auto b2=edit.removeFromTop(28);left.setBounds(b2.removeFromLeft(b2.getWidth()/2).reduced(2,1));right.setBounds(b2.reduced(2,1));}
  columns.setBounds(r.removeFromTop(20));list.setBounds(r.removeFromTop(std::min(r.getHeight(),std::max(84,28*strips.size()+12))).reduced(1));}
};
