#pragma once
#include "../MixerStrip.h"
#include "../DelayAlignment.h"
#include "PluginBrowser.h"
#include "../UI/EnterpriseTheme.h"
class PluginRackPanel : public Component, private ListBoxModel {
 Engine& e;OwnedArray<Strip>& strips;std::array<String,B>& names;
 ComboBox destination,slotChoice;Label heading,note,latency,destinationLabel,modeLabel,slotHeader;ComboBox latencyMode;ListBox rackList{"Insert slots",nullptr};std::unique_ptr<PluginBrowser> library;StringArray rowNames,rowStates;bool picking=false;TextButton load{"Load effect"},remove{"Remove"},bypass{"Bypass"},editorButton{"Open editor"},savePreset{"Save preset"},loadPreset{"Recall preset"},addSlot{"+ Insert slot"},compensate{"Compensated mode"};ToggleButton sandboxToggle{"Load in a separate process (crash-safe)"};Component::SafePointer<DialogWindow> browserDialog;
 std::unique_ptr<FileChooser> chooser;
 int shownHouse=-1,shownBroadcast=-1,shownTimeline=-1;
 struct EditorWindow : DocumentWindow {
  explicit EditorWindow(const String& name):DocumentWindow(name,PulseTheme::panel,DocumentWindow::closeButton){setUsingNativeTitleBar(true);}
  void closeButtonPressed() override {setVisible(false);}
 };
 std::shared_ptr<pulse::InsertRack> editorRack;
 std::unique_ptr<EditorWindow> window;
 int rackIndex() const {return jlimit(0,e.lastRackIndex(),destination.getSelectedId()-1);}
 int slotIndex() const {return jlimit(0,pulse::insertsPerRack-1,slotChoice.getSelectedId()-1);}
 pulse::InsertSlot& selected(){return e.rackAt(rackIndex()).slots[slotIndex()];}
 int getNumRows()override{return rowNames.size();}
 void paintListBoxItem(int row,Graphics& g,int w,int h,bool chosen)override{
  if(row<0||row>=rowNames.size())return;
  // Same slot language as the channel strips: dashed = empty, lime pip = active, amber = bypassed, red = skipped / error.
  g.fillAll(chosen?PulseTheme::active:PulseTheme::panel);const bool empty=rowStates[row]=="Empty";
  auto a=juce::Rectangle<int>(7,0,std::max(0,w-14),h);g.setColour(chosen?PulseTheme::text:PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::plain));
  g.drawText(String(row+1).paddedLeft('0',2),a.removeFromLeft(28),Justification::centredLeft);
  auto action=a.removeFromRight(std::min(52,a.getWidth()/3)).reduced(2,5);a.removeFromRight(6);
  if(empty){auto slot=a.reduced(0,4).toFloat();Path p;p.addRoundedRectangle(slot,4.f);Path d;const float dash[]={3.f,2.f};PathStrokeType(1.f).createDashedStroke(d,p,dash,2);g.setColour(pulse::look::c(0xff4a525b));g.fillPath(d);
   g.setColour(pulse::look::c(0xff8a949e));g.setFont(PulseTheme::font(11.5f));g.drawFittedText("Empty slot",slot.toNearestInt().reduced(9,0),Justification::centredLeft,1);}
  else{const auto& st=rowStates[row];const bool active=st.endsWith("Active");const bool byp=st=="Bypassed";
   g.setColour(active?PulseTheme::cyan:byp?pulse::look::c(0xffe0a23a):pulse::look::c(0xfffb7185));g.fillEllipse((float)a.getX(),(float)h*.5f-6.f,6.f,6.f);a.removeFromLeft(12);
   g.setColour(byp?pulse::look::c(0xffa3aeb8):PulseTheme::text);g.setFont(PulseTheme::font(12.5f,true));g.drawFittedText(rowNames[row],a.removeFromTop(h/2+1),Justification::bottomLeft,1);
   g.setFont(PulseTheme::font(10.5f));g.setColour(pulse::look::c(0xff9aa6b2));g.drawFittedText(st,a,Justification::topLeft,1);}
  g.setColour(PulseTheme::button);g.fillRoundedRectangle(action.toFloat(),4);g.setColour(PulseTheme::border);g.drawRoundedRectangle(action.toFloat(),4,1);
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(11.f));g.drawText(empty?"Load":"Edit",action,Justification::centred);
  g.setColour(PulseTheme::border.withAlpha(.6f));g.drawHorizontalLine(h-1,0,(float)w);
 }
 void selectedRowsChanged(int row)override{if(picking||row<0)return;slotChoice.setSelectedId(row+1,dontSendNotification);refresh();}
 void activateSlot(){if(selected().plugin){if(editorButton.isEnabled()&&editorButton.onClick)editorButton.onClick();}else if(load.isEnabled()&&load.onClick)load.onClick();}
 void listBoxItemClicked(int row,const MouseEvent& ev)override{if(row<0||row>=rowNames.size())return;slotChoice.setSelectedId(row+1,dontSendNotification);refresh();if(ev.mods.isPopupMenu()){slotMenu();return;}if(ev.x>=ev.eventComponent->getWidth()-60)activateSlot();}
 void listBoxItemDoubleClicked(int row,const MouseEvent&)override{if(row<0||row>=rowNames.size())return;slotChoice.setSelectedId(row+1,dontSendNotification);refresh();activateSlot();}
 pulse::sandbox::SandboxedPlugin* sandboxed(){return dynamic_cast<pulse::sandbox::SandboxedPlugin*>(selected().plugin.get());}
 // Restarts a sandboxed effect (after a crash or a stall) with its last known state.
 void restartSandbox(){
  auto* sb=sandboxed();if(!sb||!e.canEditInserts()){message("Stop live audio, playback and recording before restarting the effect.");return;}
  const auto desc=sb->getPluginDescription();const auto state=sb->cachedState();window.reset();
  const auto error=e.changeInsertDescription(rackIndex(),slotIndex(),&desc,true);
  if(error.isEmpty()&&state.getSize()>0)if(auto* fresh=sandboxed())fresh->setStateInformation(state.getData(),(int)state.getSize());
  message(error.isEmpty()?String("Restarted ")+desc.name+" in a separate process.":error);refresh();
 }
 void slotMenu(){PopupMenu m;m.addItem(1,"Load / replace effect",load.isEnabled());m.addItem(2,"Open editor",editorButton.isEnabled());m.addItem(3,"Bypass",bypass.isEnabled(),bypass.getToggleState());m.addItem(4,"Remove",remove.isEnabled());m.addSeparator();m.addItem(5,"Save preset",savePreset.isEnabled());m.addItem(6,"Recall preset",loadPreset.isEnabled());m.addSeparator();m.addItem(7,"Move up",remove.isEnabled()&&slotIndex()>0);m.addItem(8,"Move down",remove.isEnabled()&&slotIndex()+1<pulse::insertsPerRack);if(sandboxed()){m.addSeparator();m.addItem(9,"Restart separate process",e.canEditInserts());}Component::SafePointer<PluginRackPanel> self(this);int rack=rackIndex(),slot=slotIndex();m.showMenuAsync(PopupMenu::Options().withTargetComponent(&rackList),[self,rack,slot](int id){if(!self||!id||self->rackIndex()!=rack||self->slotIndex()!=slot)return;
  if(id==9){self->restartSandbox();return;}
  if(id==7||id==8){
   const int target=slot+(id==7?-1:1);
   self->window.reset();self->editorRack.reset();
   if(self->e.reorderInsert(rack,slot,target))self->slotChoice.setSelectedId(target+1,dontSendNotification);
   self->refresh();return;
  }
  auto* b=id==1?&self->load:id==2?&self->editorButton:id==3?&self->bypass:id==4?&self->remove:id==5?&self->savePreset:&self->loadPreset;if(b->isEnabled()){if(id==3)b->setToggleState(!b->getToggleState(),dontSendNotification);if(b->onClick)b->onClick();}});}
 void ensureLibrary(){if(library)return;library=std::make_unique<PluginBrowser>(e,[this](const PluginDescription& desc){if(!e.canEditInserts())return;window.reset();auto error=e.changeInsertDescription(rackIndex(),slotIndex(),&desc,sandboxToggle.getToggleState(),true);   /* P3A-11: assessed before it goes live; held bypassed if it would delay FOH */message(error);if(error.isEmpty())adviseLatency(rackIndex(),slotIndex());refresh();});addAndMakeVisible(*library);resized();}
 // Phase 2 (P2-LAT-01): right after a load, an effect that delays FOH (or would in Compensated mode) is named with its
 // latency, with safe choices: keep it, bypass it, or remove it. Broadcast effects never delay FOH or monitor mixes.
 String lastAdvice;bool quietAdvice=false;
 void adviseLatency(int rack,int slot){lastAdvice=e.insertLatencyAdvice(rack,slot);if(lastAdvice.isEmpty()||quietAdvice)return;
  Component::SafePointer<PluginRackPanel> self(this);
  const bool held=e.lastInsertHeld.load()&&e.rackAt(rack).slots[(size_t)slot].bypass.load();
  if(held)lastAdvice<<" It was inserted bypassed, so FOH is not delayed until you activate it.";
  AlertWindow::showAsync(MessageBoxOptions().withIconType(MessageBoxIconType::WarningIcon).withTitle("Effect latency").withMessage(lastAdvice).withButton(held?"Activate it":"Bypass it").withButton("Remove it").withButton(held?"Keep bypassed":"Keep"),
   [self,rack,slot,held,original=e.rackAt(rack).slots[(size_t)slot].plugin.get()](int r){
    if(!self||rack>self->e.lastRackIndex()||r==0)return;
    auto& x=self->e.rackAt(rack).slots[(size_t)slot];if(!x.plugin||x.plugin.get()!=original)return;
    if(r==1)x.bypass=!held;else if(r==2&&self->e.canEditInserts()){self->window.reset();self->e.changeInsert(rack,slot,File{});}self->refresh();});}
 void message(const String& error){if(error.isNotEmpty())AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Plugin rack",error);}
public:
 int selectedRackIndex()const{return rackIndex();}
 void setQuietAdviceForTest(bool q){quietAdvice=q;}
 String lastAdviceForTest()const{return lastAdvice;}
 void adviseLatencyForTest(int rack,int slot){adviseLatency(rack,slot);}
 bool setBypassForTest(bool on){if(!bypass.isEnabled())return false;bypass.setToggleState(on,dontSendNotification);bypass.onClick();return true;}
 void closeEditor(){chooser.reset();window.reset();editorRack.reset();if(browserDialog!=nullptr){if(auto* p=dynamic_cast<PluginBrowser*>(browserDialog->getContentComponent()))p->shutdown();browserDialog->exitModalState(0);browserDialog=nullptr;}}
 ~PluginRackPanel()override{closeEditor();if(library)library->shutdown();rackList.setModel(nullptr);}
 void visibilityChanged()override{if(isShowing()){bool existed=library!=nullptr;ensureLibrary();if(existed)library->reloadLibrary();refresh();}}
 void selectRack(int index){if(index<0||index>e.lastRackIndex())return;refresh();destination.setSelectedId(index+1,sendNotificationSync);slotChoice.setSelectedId(1,dontSendNotification);refresh();}
 // PH12 strip inserts: bypass / open the editor of one channel insert from the mixer strip.
 bool toggleChannelBypass(int channel,int slot){selectChannel(channel);if(rackIndex()!=channel)return false;slotChoice.setSelectedId(slot+1,sendNotificationSync);refresh();if(!bypass.isEnabled())return false;bypass.setToggleState(!bypass.getToggleState(),dontSendNotification);bypass.onClick();return true;}
 bool openChannelEditor(int channel,int slot){selectChannel(channel);if(rackIndex()!=channel)return false;slotChoice.setSelectedId(slot+1,sendNotificationSync);refresh();if(!editorButton.isEnabled())return false;editorButton.onClick();return true;}
 void selectChannel(int index){if(index<0||index>=e.channelCount())return;refresh();destination.setSelectedId(index+1,sendNotificationSync);slotChoice.setSelectedId(1,dontSendNotification);refresh();}
 void openBrowserForMaster(){refresh();destination.setSelectedId(e.rackCount()+1,dontSendNotification);refresh();auto& rack=e.masterInserts;int slot=0;while(slot<pulse::insertsPerRack&&rack.slots[slot].plugin)++slot;if(slot>=pulse::insertsPerRack){message("Master rack is full. Remove an effect first.");return;}rack.visibleSlots=std::max(rack.visibleSlots,slot+1);refresh();slotChoice.setSelectedId(slot+1,dontSendNotification);openBrowser(true);}
 void openBrowser(bool master=false){if(!e.canEditInserts()){message("Stop live audio, playback and recording before opening the plugin library.");return;}if(isShowing()){ensureLibrary();library->focusLibrary();return;}if(browserDialog!=nullptr){browserDialog->toFront(true);return;}int rack=rackIndex(),slot=slotIndex();auto expected=e.retainedRack(rack);Component::SafePointer<PluginRackPanel> safe(this);DialogWindow::LaunchOptions o;o.content.setOwned(new PluginBrowser(e,[safe,master,rack,slot,expected](const PluginDescription& desc){if(!safe||rack>safe->e.lastRackIndex()||expected!=safe->e.retainedRack(rack))return;safe->window.reset();auto error=safe->e.changeInsertDescription(rack,slot,&desc);if(error.isEmpty()){if(safe->browserDialog!=nullptr)safe->browserDialog->exitModalState(0);}else safe->message(error);safe->refresh();}));o.dialogTitle=master?"Master plugin library":"Insert plugin library";o.dialogBackgroundColour=PulseTheme::panel;browserDialog=o.launchAsync();}
 PluginRackPanel(Engine& engine,OwnedArray<Strip>& channels,std::array<String,B>& buses):e(engine),strips(channels),names(buses){
  addAndMakeVisible(sandboxToggle);sandboxToggle.setTooltip("Run new effects in a helper process: if the effect crashes or hangs, only that slot stops (it passes audio through) and Pulse Studio keeps running. Costs a little CPU per block.");for(auto* c:std::array<Component*,17>{&destination,&slotChoice,&heading,&note,&rackList,&load,&remove,&bypass,&editorButton,&savePreset,&loadPreset,&latency,&addSlot,&compensate,&destinationLabel,&modeLabel,&slotHeader})addAndMakeVisible(c);
  heading.setText("Insert rack",dontSendNotification);PulseTheme::style(heading,14,true);destinationLabel.setText("Destination",dontSendNotification);modeLabel.setText("Latency mode",dontSendNotification);slotHeader.setText("Slot     Effect / status                 Action",dontSendNotification);for(auto* l:{&destinationLabel,&modeLabel,&slotHeader})PulseTheme::style(*l,11,false,PulseTheme::muted);addAndMakeVisible(latencyMode);latencyMode.addItem("Low latency",1);latencyMode.addItem("Compensated",2);latencyMode.onChange=[this]{if(!e.setCompensated(latencyMode.getSelectedId()==2))message("Stop audio before changing latency mode.");refresh();};rackList.setModel(this);rackList.setRowHeight(40);rackList.setTooltip("Select a slot; click Load or Edit, or right-click for bypass, remove and presets.");rackList.setColour(ListBox::backgroundColourId,PulseTheme::panel);
  note.setText("Select a slot, then double-click a library effect. Right-click a slot for more actions.",dontSendNotification);note.setJustificationType(Justification::topLeft);PulseTheme::style(note,12,false,PulseTheme::muted);latency.setJustificationType(Justification::topLeft);PulseTheme::style(latency,12,false,PulseTheme::muted);
  
  destination.setSelectedId(1,dontSendNotification);for(int i=0;i<pulse::insertsPerRack;++i)slotChoice.addItem("Insert "+String(i+1),i+1);slotChoice.setSelectedId(1,dontSendNotification);
  destination.onChange=[this]{slotChoice.setSelectedId(1,dontSendNotification);refresh();};slotChoice.onChange=[this]{refresh();};
  load.onClick=[this]{openBrowser();};
  addSlot.onClick=[this]{if(!e.canEditInserts())return;auto& rack=e.rackAt(rackIndex());if(rack.visibleSlots<pulse::insertsPerRack){++rack.visibleSlots;refresh();slotChoice.setSelectedId(rack.visibleSlots,dontSendNotification);refresh();}};
  compensate.setClickingTogglesState(true);compensate.onClick=[this]{if(!e.setCompensated(compensate.getToggleState()))message("Stop audio before changing compensation mode.");refresh();};
  remove.onClick=[this]{if(!e.canEditInserts()){message("Stop playback and recording and disable live inputs first.");return;}window.reset();message(e.changeInsert(rackIndex(),slotIndex(),File{}));refresh();};
  bypass.setClickingTogglesState(true);bypass.setColour(TextButton::buttonOnColourId,pulse::look::c(0xff967322));bypass.onClick=[this]{const int rack=rackIndex();const bool state=bypass.getToggleState();if(!state)selected().fault=pulse::faultNone;// re-enabling clears an automatic bypass
  if(e.isTimelineRack(rack)&&e.compensated.load()&&selected().plugin->getLatencySamples()!=0){if(e.canEditInserts()&&!e.clipLoop)e.editInsertGraph(rack,[&]{selected().bypass=state;});}else selected().bypass=state;refresh();};
  editorButton.onClick=[this]{auto* p=selected().plugin.get();if(!p)return;if(auto* sb=sandboxed()){message(sb->showEditorWindow()?"The editor opened in its own window (separate process).":"The editor could not be opened.");return;}window.reset();editorRack=e.retainedRack(rackIndex());auto* editor=p->createEditorIfNeeded();if(!editor){message("This effect has no native editor.");return;}window=std::make_unique<EditorWindow>(p->getName());window->setContentOwned(editor,true);window->setResizable(false,false);window->centreWithSize(std::max(120,editor->getWidth()),std::max(100,editor->getHeight()));window->setVisible(true);};
  savePreset.onClick=[this]{preset(true);};loadPreset.onClick=[this]{preset(false);};
  refresh();
 }
 void preset(bool save){
  if(!selected().plugin||!e.canEditInserts()){message("Select an installed effect and stop live audio, playback and recording.");return;}
  const int rack=rackIndex(),slot=slotIndex();
  const auto expected=e.retainedRack(rack);
  chooser=std::make_unique<FileChooser>(save?"Save effect state":"Recall effect state",File::getSpecialLocation(File::userDocumentsDirectory),"*.pulsefx");
  Component::SafePointer<PluginRackPanel> safe(this);
  chooser->launchAsync((save?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode)|FileBrowserComponent::canSelectFiles,[safe,rack,slot,save,expected](const FileChooser& f){
   if(safe==nullptr||f.getResult()==File{})return;auto& e=safe->e;if(rack>e.lastRackIndex()||expected!=e.retainedRack(rack))return;auto& s=e.rackAt(rack).slots[slot];
   if(!e.canEditInserts()||!s.plugin||(e.isTimelineRack(rack)&&e.clipLoop)){safe->message("Effect missing or audio is active.");return;}
   auto desc=s.plugin->getPluginDescription().createIdentifierString();auto file=f.getResult();MemoryBlock state;
   std::unique_ptr<XmlElement> xml;
   if(!save){if(file.getSize()>24*1024*1024){safe->message("Preset exceeds 24 MB limit.");return;}xml=XmlDocument::parse(file);if(!xml||!xml->hasTagName("PulseFX")||xml->getStringAttribute("plugin")!=desc||!state.fromBase64Encoding(xml->getStringAttribute("state"))||state.getSize()>16*1024*1024){safe->message("Invalid preset or different effect.");return;}}
   try{
    e.editInsertGraph(rack,[&]{
     if(save)s.plugin->getStateInformation(state);
     else{s.plugin->setStateInformation(state.getData(),(int)state.getSize());s.bypass=xml->getBoolAttribute("bypass",false);}
    });
   }catch(...){safe->message("The effect reported an error reading or writing its state.");return;}
   if(save){XmlElement doc("PulseFX");doc.setAttribute("plugin",desc);doc.setAttribute("state",state.toBase64Encoding());doc.setAttribute("bypass",s.bypass.load());if(state.getSize()>16*1024*1024||!doc.writeTo(file.withFileExtension("pulsefx")))safe->message("Preset could not be saved (16 MB state limit).");}
   safe->refresh();
  });
 }
 void refresh(){if(isShowing())ensureLibrary();int count=e.channelCount();if(count!=shownHouse||e.independentBroadcast.size()!=shownBroadcast||e.timelineInsertCount()!=shownTimeline){shownHouse=count;shownBroadcast=e.independentBroadcast.size();shownTimeline=e.timelineInsertCount();destination.clear(dontSendNotification);for(int i=0;i<count;++i)destination.addItem("Channel "+String(i+1),i+1);for(int b=0;b<B;++b)destination.addItem("Bus "+String(b+1),count+b+1);destination.addItem("MASTER",count+B+1);destination.addItem("BROADCAST FX | AUX 1",count+B+2);for(int bus=0;bus<B;++bus)destination.addItem("BROADCAST BUS "+String(bus+1),e.broadcastBusRackIndex(bus)+1);for(int track=0;track<e.independentBroadcast.size();++track)destination.addItem("Broadcast track "+String(track+1),e.broadcastTrackRackIndex(track)+1);for(int track=0;track<e.timelineInsertCount();++track)destination.addItem("Track "+String(track+1),e.timelineRackIndex(track)+1);destination.setSelectedId(1,dontSendNotification);}for(int i=0;i<count;++i){String n="CH "+String(i+1)+" | "+(i<strips.size()?strips[i]->name.getText():String());if(destination.getItemText(i)!=n)destination.changeItemText(i+1,n);}for(int b=0;b<B;++b){String n="BUS "+String(b+1)+" | "+names[b];if(destination.getItemText(count+b)!=n)destination.changeItemText(count+b+1,n);}for(int track=0;track<e.independentBroadcast.size();++track){const int rack=e.broadcastTrackRackIndex(track);const String title="BROADCAST | "+e.independentBroadcast[track].broadcastName;if(destination.getItemText(rack)!=title)destination.changeItemText(rack+1,title);}for(int track=0;track<e.timelineInsertCount();++track){const int rack=e.timelineRackIndex(track);String title="TRACK "+String(track+1)+" | "+e.timeline->session().tracks[(std::size_t)track].name;if(destination.getItemText(rack)!=title)destination.changeItemText(rack+1,title);}
  auto& rack=e.rackAt(rackIndex());auto& s=selected();bool loaded=s.plugin!=nullptr;bool idle=e.canEditInserts();addSlot.setEnabled(idle&&rack.visibleSlots<pulse::insertsPerRack);compensate.setEnabled(idle&&!e.isBroadcastRack(rackIndex()));compensate.setToggleState(e.compensated.load(),dontSendNotification);load.setEnabled(idle);remove.setEnabled(loaded&&idle);bypass.setEnabled(loaded&&(!e.compensated.load()||idle||e.isBroadcastRack(rackIndex())||(e.isTimelineRack(rackIndex())&&s.plugin->getLatencySamples()==0)));{auto* sb=dynamic_cast<pulse::sandbox::SandboxedPlugin*>(s.plugin.get());editorButton.setEnabled(loaded&&(s.plugin->hasEditor()||(sb&&sb->remoteEditor()&&!sb->crashed())));}savePreset.setEnabled(loaded&&idle);loadPreset.setEnabled(loaded&&idle);bypass.setToggleState(s.bypass.load(),dontSendNotification);
  StringArray titles,states;for(int i=0;i<pulse::insertsPerRack;++i){auto& item=rack.slots[i];titles.add(item.plugin?item.plugin->getName():String("Empty"));if(!item.plugin)states.add("Empty");else if(rack.renderFailed.load())states.add("Rack bypassed after render error");else if(auto* sb=dynamic_cast<pulse::sandbox::SandboxedPlugin*>(item.plugin.get());sb&&sb->stopped())states.add(sb->crashed()?"Separate process stopped: the effect crashed. Right-click > Restart separate process":"Separate process stopped responding in time and is passing audio through. Right-click > Restart separate process");else if(item.fault.load()==pulse::faultInvalidOutput)states.add("Auto-bypassed: invalid or runaway output");else if(item.fault.load()==pulse::faultOverload)states.add("Auto-bypassed: CPU overload");else if(item.bypass.load())states.add("Bypassed");else if(item.plugin->getLatencySamples()!=0&&!(e.isBroadcastRack(rackIndex())?e.broadcastQualityMode.load():e.compensated.load()))states.add("Skipped - low latency");else{const int cpu=(int)std::lround(item.load.load()*100.f);const bool remote=dynamic_cast<pulse::sandbox::SandboxedPlugin*>(item.plugin.get())!=nullptr;const int lat=item.plugin->getLatencySamples();states.add((remote?String("Separate process | "):String())+(cpu>0?"CPU "+String(cpu)+"% | ":String())+String(lat)+" samples"+(lat>0?" ("+String(1000.0*lat/std::max(8000.0,e.rate.load()),2)+" ms, "+(e.isBroadcastRack(rackIndex())?"Broadcast only":e.isTimelineRack(rackIndex())?"track":"delays FOH")+")":String())+" | Active");}}picking=true;if(titles!=rowNames||states!=rowStates){rowNames=titles;rowStates=states;rackList.updateContent();rackList.repaint();}if(rackList.getSelectedRow()!=slotIndex())rackList.selectRow(slotIndex());picking=false;latencyMode.setEnabled(idle&&!e.isBroadcastRack(rackIndex()));if(!latencyMode.isPopupActive())latencyMode.setSelectedId(e.compensated.load()?2:1,dontSendNotification);if(library)library->refreshAvailability();
  const auto m=e.mainMasterLatency();
  latency.setText((!e.pluginPreparation().connected?String("Offline setup (48 kHz / 256 samples) | "):String())+(e.alignmentFault.load()?String("Alignment budget exceeded: outputs silenced"):e.compensated.load()?String("Active path alignment: ")+String(e.alignmentSamples.load())+" samples":String("Low-latency mode: delayed channel, bus and master effects skipped"))+" | Master rack: "+String(m)+" samples",dontSendNotification);
  note.setText(e.isBroadcastRack(rackIndex())?"Broadcast FX follow Broadcast Low latency or Quality mode independently.":e.isTimelineRack(rackIndex())?"Timeline track FX: stereo effects. Enable compensated mode for delayed effects. Stop audio to change the rack.":"Select a slot, then double-click a library effect. Right-click a slot for more actions.",dontSendNotification);
 }

 void paint(Graphics& g) override {g.fillAll(PulseTheme::bgPrimary);auto a=destination.getBounds();auto panel=juce::Rectangle<int>(a.getX()-8,0,a.getWidth()+16,getHeight()).toFloat().reduced(.5f);g.setColour(PulseTheme::panel);g.fillRoundedRectangle(panel,5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(panel,5,1);g.drawHorizontalLine(34,panel.getX(),panel.getRight());}
 void resized() override {
  // A hidden-window UI snapshot does not satisfy isShowing(); still lay out the
  // real installed-plugin library when the plugin workspace becomes visible.
  if(isVisible()&&getWidth()>0&&!library)ensureLibrary();
  auto r=getLocalBounds();auto right=r.removeFromRight(std::min(330,std::max(216,r.getWidth()*31/100)));r.removeFromRight(8);if(library)library->setBounds(r);
  right=right.reduced(8);heading.setBounds(right.removeFromTop(26));right.removeFromTop(5);destinationLabel.setBounds(right.removeFromTop(18));destination.setBounds(right.removeFromTop(29));right.removeFromTop(4);modeLabel.setBounds(right.removeFromTop(18));latencyMode.setBounds(right.removeFromTop(29));right.removeFromTop(4);slotHeader.setBounds(right.removeFromTop(24));note.setBounds(right.removeFromBottom(35));latency.setBounds(right.removeFromBottom(44));sandboxToggle.setBounds(right.removeFromBottom(24));auto row=right.removeFromBottom(26);load.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(1));editorButton.setBounds(row.reduced(1));rackList.setBounds(right);for(auto* c:std::array<Component*,7>{&slotChoice,&addSlot,&compensate,&bypass,&remove,&savePreset,&loadPreset})c->setVisible(false);
 }
};
