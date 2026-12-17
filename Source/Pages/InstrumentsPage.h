#pragma once
#include "../AudioEngine.h"
#include "../MidiCommands.h"
#include "../UI/EnterpriseTheme.h"
#include "PluginBrowser.h"
#include "SoundLibraryPanel.h"
#include <optional>

// A lightweight view of the actual timeline instruments and MIDI notes.
// Editing remains in TimelineEditor so both workspaces share one session.
class InstrumentsPage final : public juce::Component, private juce::Timer {
 Engine& e;
 std::array<juce::TextButton,4> select{{juce::TextButton{"Edit Sine"},juce::TextButton{"Edit Keys"},juce::TextButton{"Edit Organ"},juce::TextButton{"Edit Pluck"}}};
 juce::TextButton edit{"Open MIDI / Automation"},import{"Import MIDI / edit notes"};
 juce::Label status,midiInput,grid,voice;
 // Live instrument (VSTi) and transport-locked MIDI overdub.
 // Instrument rack: the page works on one slot at a time (slot selector); each slot keeps its own
 // plugin, MIDI input assignment, editor window and crash-safe setting.
 int slot=0,recordSlot=0;juce::ComboBox slotBox,midiDevice,midiChannel;juce::TextButton mixerChannel{"Mixer channel"},latency{"Latency..."};std::unique_ptr<juce::MidiOutput> probeOutput;juce::Array<juce::MidiDeviceInfo> midiDevices;
 pulse::LiveInstrument& live(){return e.instrumentSlot(slot);}
 juce::Label liveName,liveStatus,overdubStatus;juce::ToggleButton liveSandbox{"Load in a separate process (crash-safe)"};juce::TextButton loadLive{"Load instrument..."},editorLive{"Editor"},unloadLive{"Unload"},overdub{"Overdub"},undoOverdub{"Undo overdub"};juce::ComboBox target;
 pulse::MidiOverdub recorder;std::vector<pulse::RecordedMidiEvent> incoming;bool wasPlaying=false;double lastPosition=0;std::vector<pulse::MidiNote> pendingTake;std::vector<pulse::MidiControl> pendingControls;int pendingTrack=-1;
 // Phase 8: record mode (overdub / replace / cycle takes), cycle playback, MIDI panic, take selection.
 juce::ComboBox recordMode,takeBox;juce::ToggleButton cycle{"Cycle"};juce::TextEditor cycleBars;juce::TextButton panicBtn{"Panic"};
 pulse::CycleRecorder cycleRec;bool usingCycleRec=false;int lastPasses=0;std::vector<pulse::midi::Pass> pendingPasses;int pendingMode=0;
 struct UndoOverdub{int track;std::vector<pulse::MidiNote> notes;int instrument;std::vector<pulse::MidiControl> controls;};std::optional<UndoOverdub> undoState;
 std::array<std::unique_ptr<juce::DocumentWindow>,pulse::instrumentSlots> editorWindows;juce::Component::SafePointer<juce::DialogWindow> browserDialog;juce::StringArray trackNames;
 struct Note {float start=0,length=0;int pitch=60;};
 std::vector<Note> notes;
 int trackCount=0;
 float span=1;
 juce::Rectangle<int> libraryRect,controlRect,rollRect;
 // PH12-03: the rack card is split into labelled sections (instrument, MIDI input, audio routing, recording) with a
 // full-width MIDI input selector, a Refresh button and a live activity light.
 struct ActivityLight final:juce::Component,public juce::SettableTooltipClient{bool lit=false;void paint(juce::Graphics& g)override{auto c=getLocalBounds().toFloat().withSizeKeepingCentre(10,10);g.setColour(lit?PulseTheme::active.brighter(.6f):PulseTheme::header.brighter(.15f));g.fillEllipse(c);g.setColour(PulseTheme::border);g.drawEllipse(c,1);}};
 ActivityLight midiLight;juce::Label slotLabel,deviceLabel,channelLabel,activityText,routingHint;juce::TextButton refreshMidi{"Refresh"};
 std::array<juce::Label,4> sectionHead;std::array<int,4> sectionY{};unsigned lastSeen=0;double litUntil=0;unsigned eventsShown=0;
 // Phase 9: sound library / live performance / built-in timeline synths tabs in the library card.
 std::unique_ptr<pulse::native::SoundLibrary> library;std::unique_ptr<pulse::native::SoundLibraryPanel> sounds;pulse::native::PerformancePanel perform{e};
 juce::TextButton tabSounds{"Sounds"},tabPerform{"Performance"},tabBuiltin{"Timeline synths"};int libraryTab=0;
 void showLibraryTab(int t){libraryTab=t;tabSounds.setToggleState(t==0,juce::dontSendNotification);tabPerform.setToggleState(t==1,juce::dontSendNotification);tabBuiltin.setToggleState(t==2,juce::dontSendNotification);
  if(sounds)sounds->setVisible(t==0);perform.setVisible(t==1);for(auto& b:select)b.setVisible(t==2);if(t==1)perform.refresh();resized();repaint();}
 static void card(juce::Graphics& g,juce::Rectangle<int> area,const juce::String& caption){
  g.setColour(PulseTheme::panel);g.fillRoundedRectangle(area.toFloat(),5);
  g.setColour(PulseTheme::border);g.drawRoundedRectangle(area.toFloat().reduced(.5f),5,1);
  g.drawLine((float)area.getX(),(float)area.getY()+34,(float)area.getRight(),(float)area.getY()+34,1);
  g.setColour(PulseTheme::text);g.setFont(juce::Font(13.f,juce::Font::bold));g.drawText(caption,area.withHeight(34).reduced(12,0),juce::Justification::centredLeft);
 }
public:
 std::function<void()> onEdit;
 std::function<juce::String(int)> onCreateChannel;   // adds a mixer channel patched to slot k (app)
 explicit InstrumentsPage(Engine& engine):e(engine){
  for(auto& b:select){addAndMakeVisible(b);b.onClick=[this]{if(onEdit)onEdit();};}
  library=std::make_unique<pulse::native::SoundLibrary>();sounds=std::make_unique<pulse::native::SoundLibraryPanel>(e,*library);addAndMakeVisible(*sounds);addChildComponent(perform);
  sounds->slot=[this]{return slot;};perform.slot=[this]{return slot;};sounds->onLoaded=[this](const juce::String&){closeEditor();fillSlots();updateLive();};perform.onRackChanged=[this]{closeAllEditors();fillSlots();updateLive();};
  for(auto* b:{&tabSounds,&tabPerform,&tabBuiltin}){addAndMakeVisible(b);b->setClickingTogglesState(false);b->setColour(juce::TextButton::buttonOnColourId,PulseTheme::active);}
  tabSounds.onClick=[this]{showLibraryTab(0);};tabPerform.onClick=[this]{showLibraryTab(1);};tabBuiltin.onClick=[this]{showLibraryTab(2);};
  for(auto* b:{&edit,&import}){addAndMakeVisible(b);b->onClick=[this]{if(onEdit)onEdit();};}
  addAndMakeVisible(status);PulseTheme::style(status,11,false,PulseTheme::muted);status.setJustificationType(juce::Justification::centredLeft);
  for(auto* field:{&midiInput,&grid,&voice}){addAndMakeVisible(field);PulseTheme::style(*field,12);field->setColour(juce::Label::backgroundColourId,PulseTheme::header);field->setColour(juce::Label::outlineColourId,PulseTheme::border);}
  for(auto* field:{&midiInput,&grid,&voice})field->setVisible(false);
  for(auto* c:std::array<juce::Component*,14>{&liveName,&liveStatus,&overdubStatus,&loadLive,&editorLive,&unloadLive,&overdub,&undoOverdub,&target,&liveSandbox,&slotBox,&midiDevice,&midiChannel,&mixerChannel})addAndMakeVisible(c);
  slotBox.setTooltip("Instrument rack: each instrument has its own plugin, MIDI input, mixer inputs and Arrangement tracks");fillSlots();slotBox.setSelectedId(1,juce::dontSendNotification);
  slotBox.onChange=[this]{if(live().recording.load()){slotBox.setSelectedId(slot+1,juce::dontSendNotification);overdubStatus.setText("Stop the overdub before switching instruments.",juce::dontSendNotification);return;}slot=juce::jlimit(0,pulse::instrumentSlots-1,slotBox.getSelectedId()-1);showMidiAssignment();updateLive();perform.refresh();};
  midiDevice.setTooltip("MIDI input that plays this instrument");midiChannel.setTooltip("MIDI channel (Omni = all channels)");
  midiChannel.addItem("Omni",1);for(int c=1;c<=16;++c)midiChannel.addItem("Ch "+juce::String(c),c+1);
  midiDevice.onChange=[this]{applyMidiAssignment();};midiChannel.onChange=[this]{applyMidiAssignment();};
  mixerChannel.setTooltip("Add a mixer channel patched to this instrument (gain, pan, mute, solo, inserts, buses, broadcast)");
  mixerChannel.onClick=[this]{if(onCreateChannel)overdubStatus.setText(onCreateChannel(slot),juce::dontSendNotification);};
  latency.setTooltip("Measure MIDI input latency: connect a MIDI cable (or loopback port) from a MIDI output to this instrument's MIDI input, then choose that output");
  latency.onClick=[this]{showLatencyMenu();};addAndMakeVisible(latency);
  e.midiLatency.onFinished=[this](const pulse::midilatency::Stats& st){probeOutput.reset();overdubStatus.setText(latencyText(st),juce::dontSendNotification);latency.setButtonText("Latency...");};
  {const char* heads[]={"INSTRUMENT","MIDI INPUT","AUDIO ROUTING","RECORDING"};for(int i=0;i<4;++i){sectionHead[(size_t)i].setText(heads[i],juce::dontSendNotification);PulseTheme::style(sectionHead[(size_t)i],10,true,PulseTheme::muted);addAndMakeVisible(sectionHead[(size_t)i]);}
   slotLabel.setText("Instrument slot",juce::dontSendNotification);deviceLabel.setText("MIDI input device",juce::dontSendNotification);channelLabel.setText("MIDI channel",juce::dontSendNotification);
   for(auto* l:{&slotLabel,&deviceLabel,&channelLabel}){PulseTheme::style(*l,11,false,PulseTheme::muted);l->setJustificationType(juce::Justification::centredLeft);addAndMakeVisible(*l);}
   PulseTheme::style(activityText,11,false,PulseTheme::muted);activityText.setJustificationType(juce::Justification::centredRight);activityText.setText("No MIDI received",juce::dontSendNotification);addAndMakeVisible(activityText);
   midiLight.setTooltip("Lights when a MIDI message arrives from the selected input on the selected channel");addAndMakeVisible(midiLight);
   PulseTheme::style(routingHint,11,false,PulseTheme::muted);routingHint.setJustificationType(juce::Justification::centredLeft);addAndMakeVisible(routingHint);
   refreshMidi.setTooltip("Look for MIDI devices again (after plugging in a keyboard)");refreshMidi.onClick=[this]{fillMidiDevices();showMidiAssignment();activityText.setText(juce::String(midiDevices.size())+" MIDI input"+(midiDevices.size()==1?"":"s")+" found",juce::dontSendNotification);};addAndMakeVisible(refreshMidi);}
  fillMidiDevices();showMidiAssignment();
  liveSandbox.setTooltip("Run the instrument in a helper process: if it crashes or hangs, only the instrument goes silent and Pulse Studio keeps running. Costs a little CPU per block.");
  PulseTheme::style(liveName,13,true);for(auto* l:{&liveStatus,&overdubStatus}){PulseTheme::style(*l,11,false,PulseTheme::muted);l->setJustificationType(juce::Justification::centredLeft);}
  loadLive.setTooltip("Choose a VST3/AU instrument. It plays from every enabled MIDI input and from Arrangement tracks set to Live instrument, and appears in the mixer as the inputs Live instrument L/R.");
  loadLive.onClick=[this]{openInstrumentBrowser();};unloadLive.onClick=[this]{closeEditor();live().unload();fillSlots();updateLive();};editorLive.onClick=[this]{openEditor();};
  overdub.setClickingTogglesState(true);overdub.setTooltip("While the transport plays, record what you play into the selected track. The take is added when the transport stops (existing notes are kept).");
  overdub.onClick=[this]{const bool on=overdub.getToggleState();if(on&&target.getSelectedId()<1){overdub.setToggleState(false,juce::dontSendNotification);overdubStatus.setText("Choose the track to record into.",juce::dontSendNotification);return;}
   if(on){recordSlot=slot;usingCycleRec=recordMode.getSelectedId()>1||cycle.getToggleState();if(usingCycleRec){const auto [a,b]=cycleFrames();cycleRec.begin(a,b,cycle.getToggleState());lastPasses=e.cyclePasses;}}
   live().recording=on;if(!on&&!e.transport.isPlaying())finishTake();updateLive();};
  undoOverdub.setTooltip("Remove the last overdub take");undoOverdub.onClick=[this]{undoLastOverdub();};
  target.onChange=[this]{fillTakes();};target.setTextWhenNothingSelected("Record into track...");target.setTooltip("Arrangement track that overdubs are added to");
  // ---- Phase 8 recording controls
  for(auto* c:std::array<juce::Component*,5>{&recordMode,&takeBox,&cycle,&cycleBars,&panicBtn})addAndMakeVisible(c);
  for(int m=0;m<3;++m)recordMode.addItem(pulse::midi::recordModeName(m),m+1);recordMode.setSelectedId(1,juce::dontSendNotification);
  recordMode.setTooltip("Overdub adds to the track; Replace removes what was there in the recorded range; Cycle takes keeps every loop pass as a take");
  cycleBars.setText("1-5",juce::dontSendNotification);cycleBars.setTooltip("Cycle range in bars: from-to (the end bar is not included)");
  cycle.setTooltip("Loop playback between the cycle bars (for cycle recording)");cycle.onClick=[this]{applyCycle();};cycleBars.onReturnKey=[this]{if(cycle.getToggleState())applyCycle();};
  panicBtn.setTooltip("MIDI panic: end every sounding note on every instrument");panicBtn.onClick=[this]{e.midiPanic();overdubStatus.setText("All notes off sent to every instrument.",juce::dontSendNotification);};
  takeBox.setTextWhenNothingSelected("MIDI takes");takeBox.setTooltip("Choose which recorded take plays (target track)");takeBox.onChange=[this]{const int k=takeBox.getSelectedId()-1;if(k<0)return;const auto error=pulse::midi::chooseTake(e,target.getSelectedId()-1,k);overdubStatus.setText(error.isEmpty()?"Take "+juce::String(k+1)+" plays.":error,juce::dontSendNotification);refresh();};
  startTimerHz(15);liveStatus.setText("Load a VST3/AU instrument to play it from a MIDI keyboard.",juce::dontSendNotification);updateLive();
  midiInput.setText("MIDI editor / imported notes",juce::dontSendNotification);grid.setText("1/4 - timeline grid",juce::dontSendNotification);voice.setText("Choose a voice in the timeline editor",juce::dontSendNotification);
  refresh();showLibraryTab(0);
 }
 pulse::native::SoundLibraryPanel& soundsForTest(){return *sounds;}
 pulse::native::PerformancePanel& performForTest(){return perform;}
 int libraryTabForTest()const{return libraryTab;}
 void refresh(){
  auto session=e.timelineSession();notes.clear();trackCount=0;span=1;
  for(const auto& t:session.tracks)if(!t.notes.empty()){
   ++trackCount;
   for(const auto& n:t.notes)if(notes.size()<4000){notes.push_back({(float)n.start,(float)n.length,n.pitch});span=std::max(span,(float)(n.start+n.length));}
  }
  status.setText(trackCount==0?"No MIDI notes in the current arrangement. Open the timeline to create or import notes.":juce::String(trackCount)+" MIDI tracks | "+juce::String(notes.size())+" notes in the arrangement",juce::dontSendNotification);
  repaint();
 }
 void paint(juce::Graphics& g)override{
  g.fillAll(PulseTheme::bgPrimary);card(g,libraryRect,libraryTab==0?"Sound library":libraryTab==1?"Live performance":"Timeline synths");card(g,controlRect,"Instrument rack & MIDI");
  g.setColour(PulseTheme::border.withAlpha(.6f));for(int i=1;i<4;++i)if(sectionY[(size_t)i]>0)g.drawHorizontalLine(sectionY[(size_t)i]-3,(float)controlRect.getX()+12,(float)controlRect.getRight()-12);card(g,rollRect,"Piano roll - current arrangement");
  if(libraryTab==2){
  auto table=libraryRect.reduced(12);table.removeFromTop(45);auto head=table.removeFromTop(26);
  g.setColour(PulseTheme::muted);g.setFont(11.f);g.drawText("Instrument",head.removeFromLeft(head.getWidth()/2),juce::Justification::centredLeft);g.drawText("Engine",head,juce::Justification::centredLeft);
  constexpr const char* names[]={"Sine Synth","Electric Keys","Organ","Pluck"};
  for(int i=0;i<4;++i){auto row=table.removeFromTop(37);g.setColour(i%2?PulseTheme::panel:PulseTheme::header);g.fillRect(row);g.setColour(PulseTheme::text);g.setFont(12.f);g.drawText(names[i],row.removeFromLeft(row.getWidth()/2).reduced(5,0),juce::Justification::centredLeft);g.setColour(PulseTheme::muted);g.drawText("Native synth",row.reduced(5,0),juce::Justification::centredLeft);}
  auto message=libraryRect.reduced(12);message.removeFromTop(45+26+4*37+12);auto banner=message.removeFromTop(32);g.setColour(PulseTheme::cyan.withAlpha(.15f));g.fillRoundedRectangle(banner.toFloat(),3);g.setColour(PulseTheme::cyan);g.setFont(11.f);g.drawFittedText("Built-in synths render timeline MIDI. A loaded live instrument plays tracks set to Live instrument.",banner.reduced(7,0),juce::Justification::centredLeft,2);}
  auto control=controlRect.reduced(12);control.removeFromTop(45);g.setColour(PulseTheme::muted);g.setFont(11.f);
  (void)control;
  auto area=rollRect.reduced(12);area.removeFromTop(43);area.removeFromBottom(36);
  g.setColour(PulseTheme::bgPrimary);g.fillRect(area);
  g.setColour(PulseTheme::border.withAlpha(.65f));
  for(int i=0;i<=12;++i){float y=(float)area.getY()+area.getHeight()*i/12.f;g.drawHorizontalLine((int)y,(float)area.getX(),(float)area.getRight());}
  for(int i=0;i<=16;++i){float x=(float)area.getX()+area.getWidth()*i/16.f;g.drawVerticalLine((int)x,(float)area.getY(),(float)area.getBottom());}
  if(notes.empty()){
   g.setColour(PulseTheme::muted);g.setFont(13.f);g.drawFittedText("No MIDI notes yet - use Open MIDI / Automation to create a part.",area.reduced(15),juce::Justification::centred,2);
  }else{
   const float bar=area.getHeight()/12.f;
   for(const auto& n:notes){float x=area.getX()+area.getWidth()*n.start/span,w=std::max(3.f,area.getWidth()*n.length/span);int folded=(n.pitch-48)%12;if(folded<0)folded+=12;float y=area.getBottom()-(folded+1)*bar;
    g.setColour(PulseTheme::cyan);g.fillRoundedRectangle(x,y+2,std::min(w,(float)area.getRight()-x),std::max(2.f,bar-4),2);
   }
  }
 }
 ~InstrumentsPage()override{stopTimer();e.midiLatency.cancel();e.midiLatency.onFinished=nullptr;for(auto& w:editorWindows)w.reset();if(browserDialog!=nullptr)browserDialog->exitModalState(0);}
 // ---- live instrument
 void openInstrumentBrowser(){
  if(browserDialog!=nullptr)return;juce::Component::SafePointer<InstrumentsPage> safe(this);juce::DialogWindow::LaunchOptions o;
  o.content.setOwned(new PluginBrowser(e,[safe](const juce::PluginDescription& d){if(!safe)return;if(safe->browserDialog!=nullptr)safe->browserDialog->exitModalState(0);safe->loadInstrument(d);},true));
  o.content->setSize(760,520);o.dialogTitle="Choose instrument "+juce::String(slot+1);o.dialogBackgroundColour=PulseTheme::bgPrimary;o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;browserDialog=o.launchAsync();}
 juce::String loadInstrument(const juce::PluginDescription& d){
  closeEditor();const auto error=live().load(e.pluginFormats,d,liveSandbox.getToggleState());
  if(error.isEmpty())for(auto& device:juce::MidiInput::getAvailableDevices())e.devices.setMidiInputDeviceEnabled(device.identifier,true);
  if(error.isEmpty())overdubStatus.setText("To hear it, use Mixer channel (or set a channel's input to "+inputName(slot)+" L and R).",juce::dontSendNotification);else liveStatus.setText(error,juce::dontSendNotification);fillSlots();updateLive();return error;}
 static juce::String inputName(int k){return k==0?juce::String("Live instrument"):"Instrument "+juce::String(k+1);}
 void fillSlots(){const int keep=slotBox.getSelectedId();slotBox.clear(juce::dontSendNotification);
  for(int k=0;k<pulse::instrumentSlots;++k){auto& i=e.instrumentSlot(k);slotBox.addItem("Instrument "+juce::String(k+1)+(i.loaded()?" - "+i.name():juce::String(" (empty)")),k+1);}
  slotBox.setSelectedId(keep>0?keep:slot+1,juce::dontSendNotification);}
 void fillMidiDevices(){midiDevices=juce::MidiInput::getAvailableDevices();const auto keep=live().midiDevice;midiDevice.clear(juce::dontSendNotification);midiDevice.addItem("All MIDI inputs",1);
  for(int i=0;i<midiDevices.size();++i)midiDevice.addItem(midiDevices[i].name,i+2);}
 void showMidiAssignment(){const auto& id=live().midiDevice;int sel=1;for(int i=0;i<midiDevices.size();++i)if(midiDevices[i].identifier==id)sel=i+2;
  if(id.isNotEmpty()&&sel==1){midiDevice.addItem("(not connected) "+id,999);sel=999;}
  midiDevice.setSelectedId(sel,juce::dontSendNotification);midiChannel.setSelectedId(live().midiChannel.load()+1,juce::dontSendNotification);showDeviceTooltip();}
 void showDeviceTooltip(){midiDevice.setTooltip("MIDI input that plays this instrument: "+midiDevice.getText());lastSeen=live().midiSeen.load();eventsShown=0;litUntil=0;}
 void applyMidiAssignment(){const int d=midiDevice.getSelectedId();if(d==999)return;const auto id=d>=2&&d-2<midiDevices.size()?midiDevices[d-2].identifier:juce::String();
  live().setMidiInput(id,midiChannel.getSelectedId()-1);if(id.isNotEmpty())e.devices.setMidiInputDeviceEnabled(id,true);showDeviceTooltip();activityText.setText("Waiting for MIDI...",juce::dontSendNotification);updateLive();}
 // Test hooks for the rack.
 void closeAllEditors(){for(auto& w:editorWindows)w.reset();}
 void rackChanged(){fillSlots();fillMidiDevices();showMidiAssignment();updateLive();}
 void selectSlotForTest(int k){slotBox.setSelectedId(k+1,juce::sendNotificationSync);}
 void setMidiForTest(const juce::String& device,int channel){live().setMidiInput(device,channel);showMidiAssignment();}
 void openEditor(){
  auto* plugin=live().instance();if(!plugin)return;
  if(auto* remote=live().sandboxed()){liveStatus.setText(remote->showEditorWindow()?"The editor opened in its own window (separate process).":"This instrument has no editor.",juce::dontSendNotification);return;}
  auto& editorWindow=editorWindows[(size_t)slot];
  if(editorWindow){editorWindow->toFront(true);return;}
  auto* editor=plugin->createEditorIfNeeded();if(!editor){liveStatus.setText("This instrument has no editor.",juce::dontSendNotification);return;}
  struct Window final:juce::DocumentWindow{std::function<void()> onClose;Window(const juce::String& n):DocumentWindow(n,PulseTheme::bgPrimary,closeButton){}void closeButtonPressed()override{if(onClose)onClose();}};
  auto w=std::make_unique<Window>("Instrument "+juce::String(slot+1)+" - "+live().name());const int editorSlot=slot;w->setUsingNativeTitleBar(true);w->setContentOwned(editor,true);juce::Component::SafePointer<InstrumentsPage> self(this);w->onClose=[self,editorSlot]{juce::MessageManager::callAsync([self,editorSlot]{if(self)self->closeEditor(editorSlot);});};
  w->centreWithSize(w->getWidth(),w->getHeight());w->setVisible(true);editorWindow=std::move(w);}
 void closeEditor(){editorWindows[(size_t)slot].reset();}
 void closeEditor(int k){editorWindows[(size_t)juce::jlimit(0,pulse::instrumentSlots-1,k)].reset();}
 // ---- overdub
 void refreshTargets(){
  juce::StringArray names;auto session=e.timelineSession();for(auto& t:session.tracks)names.add(t.name.isEmpty()?juce::String("Track"):t.name);
  if(names==trackNames)return;trackNames=names;const int keep=target.getSelectedId();target.clear(juce::dontSendNotification);
  for(int i=0;i<names.size();++i)target.addItem(juce::String(i+1)+". "+names[i],i+1);if(keep>0&&keep<=names.size())target.setSelectedId(keep,juce::dontSendNotification);}
 std::pair<pulse::Frame,pulse::Frame> cycleFrames()const{const auto map=e.tempo();auto parts=juce::StringArray::fromTokens(cycleBars.getText(),"-",{});const int a=std::max(1,parts.size()>0?parts[0].getIntValue():1),b=std::max(a+1,parts.size()>1?parts[1].getIntValue():a+4);
  return {pulse::midi::framesAt(map.secondsAtBar(a)),pulse::midi::framesAt(map.secondsAtBar(b))};}
 void applyCycle(){const auto [a,b]=cycleFrames();const auto error=e.setCycle(cycle.getToggleState(),pulse::midi::secondsOf(a),pulse::midi::secondsOf(b));
  if(error.isNotEmpty()){cycle.setToggleState(false,juce::dontSendNotification);overdubStatus.setText(error,juce::dontSendNotification);return;}
  overdubStatus.setText(cycle.getToggleState()?"Cycle on: bars "+cycleBars.getText()+" loop while playing.":juce::String("Cycle off."),juce::dontSendNotification);}
 void fillTakes(){takeBox.clear(juce::dontSendNotification);auto session=e.timelineSession();const int t=target.getSelectedId()-1;if(!juce::isPositiveAndBelow(t,(int)session.tracks.size()))return;
  const auto& d=session.tracks[(size_t)t].midi;for(int k=0;k<(int)d.takes.size();++k)takeBox.addItem(d.takes[(size_t)k].name+" ("+juce::String((int)d.takes[(size_t)k].notes.size())+" notes)",k+1);if(d.activeTake>=0)takeBox.setSelectedId(d.activeTake+1,juce::dontSendNotification);}
 // Phase 8 recording (replace / cycle takes / any cycle): passes go through MidiCommands (undoable).
 void finishCycleTake(){
  auto passes=cycleRec.finish((pulse::Frame)std::llround(lastPosition*pulse::LiveInstrument::clock));usingCycleRec=false;
  if(passes.empty())return;pendingPasses.insert(pendingPasses.end(),passes.begin(),passes.end());pendingMode=recordMode.getSelectedId()-1;pendingTrack=target.getSelectedId()-1;commitPendingPasses();}
 void commitPendingPasses(){
  if(pendingPasses.empty())return;
  if(!e.canEditInserts()){overdubStatus.setText(juce::String((int)pendingPasses.size())+" recorded passes waiting - stop playback and recording to add them",juce::dontSendNotification);return;}
  int notes=0;for(auto& p:pendingPasses)notes+=(int)p.notes.size();const int passes=(int)pendingPasses.size();
  const auto error=pulse::midi::commitRecording(e,pendingTrack,pendingPasses,pendingMode,recordSlot);pendingPasses.clear();
  overdubStatus.setText(error.isEmpty()?juce::String(pulse::midi::recordModeName(pendingMode))+": "+juce::String(notes)+" notes from "+juce::String(passes)+" pass"+(passes==1?"":"es")+" on track "+juce::String(pendingTrack+1)+" (undo with Ctrl+Z in the Arrangement)":"Recording not added: "+error,juce::dontSendNotification);
  trackNames.clear();refresh();fillTakes();updateLive();}
 void finishTake(){if(usingCycleRec){finishCycleTake();return;}
  auto take=recorder.finish((pulse::Frame)std::llround(lastPosition*pulse::LiveInstrument::clock));auto controls=recorder.takeControls();
  if(take.empty()&&controls.empty())return;pendingTake.insert(pendingTake.end(),take.begin(),take.end());pendingControls.insert(pendingControls.end(),controls.begin(),controls.end());pendingTrack=target.getSelectedId()-1;commitPending();}
 // Adds the take to the track once the session can be edited (transport stopped, LIVE off).
 void commitPending(){
  if(pendingTake.empty()&&pendingControls.empty())return;
  if(!e.canEditInserts()){overdubStatus.setText(juce::String(pendingTake.size())+" recorded notes waiting - stop playback and recording to add them",juce::dontSendNotification);return;}
  auto session=e.timelineSession();if(!juce::isPositiveAndBelow(pendingTrack,(int)session.tracks.size())){overdubStatus.setText("The overdub track no longer exists; take discarded.",juce::dontSendNotification);pendingTake.clear();pendingControls.clear();return;}
  auto& t=session.tracks[(size_t)pendingTrack];UndoOverdub undo{pendingTrack,t.notes,t.instrument,t.controls};
  for(auto n:pendingTake){n.start=std::clamp<pulse::Frame>(n.start,0,pulse::timelineLimit-1);n.length=std::clamp<pulse::Frame>(n.length,1,pulse::timelineLimit-n.start);t.notes.push_back(n);}
  std::sort(t.notes.begin(),t.notes.end(),[](auto& a,auto& b){return a.start<b.start;});t.instrument=pulse::liveInstrumentVoice+recordSlot;
  for(auto c:pendingControls){c.frame=std::clamp<pulse::Frame>(c.frame,0,pulse::timelineLimit-1);t.controls.push_back(c);}
  std::stable_sort(t.controls.begin(),t.controls.end(),[](auto& a,auto& b){return a.frame<b.frame;});const auto controlCount=pendingControls.size();
  const auto count=pendingTake.size();const auto error=e.setTimeline(std::move(session),e.transport.getCurrentPosition());
  if(error.isNotEmpty()){overdubStatus.setText("Overdub not added: "+error,juce::dontSendNotification);return;}
  pendingTake.clear();pendingControls.clear();undoState=std::move(undo);trackNames.clear();refresh();
  overdubStatus.setText("Added "+juce::String(count)+" notes"+(controlCount?" and "+juce::String(controlCount)+" controller events":juce::String())+" to track "+juce::String(undoState->track+1),juce::dontSendNotification);updateLive();}
 bool undoLastOverdub(){
  if(!undoState||!e.canEditInserts())return false;auto session=e.timelineSession();if(!juce::isPositiveAndBelow(undoState->track,(int)session.tracks.size()))return false;
  auto& t=session.tracks[(size_t)undoState->track];t.notes=undoState->notes;t.instrument=undoState->instrument;t.controls=undoState->controls;
  if(e.setTimeline(std::move(session),e.transport.getCurrentPosition()).isNotEmpty())return false;
  overdubStatus.setText("Removed the last overdub take",juce::dontSendNotification);undoState.reset();refresh();updateLive();return true;}
 void updateLive(){
  const bool loaded=live().loaded();liveName.setText(loaded?live().name():juce::String("No live instrument"),juce::dontSendNotification);
  editorLive.setEnabled(loaded);unloadLive.setEnabled(loaded);mixerChannel.setEnabled(loaded);
  routingHint.setText(loaded?"Mixer input: "+inputName(slot)+" L / R":juce::String("Load an instrument to route it to the mixer"),juce::dontSendNotification);undoOverdub.setEnabled(undoState.has_value()&&e.canEditInserts());
  overdub.setColour(juce::TextButton::buttonOnColourId,pulse::look::c(0xffb23b3b));}
 void timerCallback()override{
  refreshTargets();incoming.clear();e.instrumentSlot(recordSlot).drain(incoming);for(auto& ev:incoming){if(usingCycleRec)cycleRec.add(ev);else recorder.add(ev);}
  if(usingCycleRec&&e.cyclePasses!=lastPasses){lastPasses=e.cyclePasses;if(incoming.empty())cycleRec.wrapped();}
  for(int k=0;k<pulse::instrumentSlots;++k)if(k!=recordSlot){incoming.clear();e.instrumentSlot(k).drain(incoming);}   /* keep the other recorders' queues empty */
  incoming.clear();
  const bool playing=e.transport.isPlaying();if(playing)lastPosition=e.transport.getCurrentPosition();
  if(wasPlaying&&!playing)finishTake();else if(!playing){commitPending();commitPendingPasses();}
  wasPlaying=playing;
  if(live().loaded()){const auto devices=juce::MidiInput::getAvailableDevices();int enabled=0;for(auto& d:devices)if(e.devices.isMidiInputDeviceEnabled(d.identifier))++enabled;
   const juce::String text=live().stopped()?juce::String("Instrument process stopped (crashed or not responding). Load it again to restart."):live().fault.load()?juce::String("Output invalid - muted. Check the instrument."):juce::String(enabled)+" MIDI input"+(enabled==1?"":"s")+" | "+juce::String(live().playbackNoteCount())+" arrangement notes | level "+juce::String(juce::Decibels::gainToDecibels(live().peak.load(),-100.f),0)+" dB";
   if(liveStatus.getText()!=text)liveStatus.setText(text,juce::dontSendNotification);}
  if(overdub.getToggleState()&&playing){const auto t="Recording into track "+juce::String(target.getSelectedId())+" - "+(usingCycleRec?juce::String(cycleRec.notesSoFar())+" notes, pass "+juce::String(std::max(1,cycleRec.passCount())):juce::String(recorder.noteCount())+" notes so far");if(overdubStatus.getText()!=t)overdubStatus.setText(t,juce::dontSendNotification);}
  undoOverdub.setEnabled(undoState.has_value()&&e.canEditInserts());
  {const unsigned seen=live().midiSeen.load(std::memory_order_relaxed);const double now=juce::Time::getMillisecondCounterHiRes();
   if(seen!=lastSeen){eventsShown+=seen-lastSeen;lastSeen=seen;litUntil=now+250;activityText.setText(juce::String(eventsShown)+" MIDI message"+(eventsShown==1?"":"s")+" received",juce::dontSendNotification);}
   const bool lit=now<litUntil;if(lit!=midiLight.lit){midiLight.lit=lit;midiLight.repaint();}}}
 bool midiLitForTest()const{return midiLight.lit;}
 juce::String midiActivityForTest()const{return activityText.getText();}
 juce::Rectangle<int> midiDeviceBoundsForTest()const{return midiDevice.getBounds();}
 juce::Rectangle<int> rackBoundsForTest()const{return controlRect;}
 juce::String midiDeviceTextForTest()const{return midiDevice.getText();}
 juce::Font midiDeviceFontForTest(){return getLookAndFeel().getComboBoxFont(midiDevice);}
 void addMidiDeviceForTest(const juce::String& name){midiDevice.addItem(name,900);midiDevice.setSelectedId(900,juce::dontSendNotification);showDeviceTooltip();}
 // Test hooks
 void selectTargetForTest(int track){refreshTargets();target.setSelectedId(track+1,juce::dontSendNotification);}
 void armOverdubForTest(bool on){overdub.setToggleState(on,juce::sendNotificationSync);}
 void setRecordModeForTest(int mode){recordMode.setSelectedId(mode+1,juce::dontSendNotification);}
 void setCycleForTest(bool on,const juce::String& bars){cycleBars.setText(bars,juce::dontSendNotification);cycle.setToggleState(on,juce::sendNotificationSync);}
 void pollForTest(){timerCallback();}
 bool undoOverdubForTest(){return undoLastOverdub();}
 juce::String overdubStatusForTest()const{return overdubStatus.getText();}
 // MIDI input latency (hardware acceptance): probes go out of the chosen MIDI output and come back
 // through the same router as instrument input.
 void showLatencyMenu(){
  if(e.midiLatency.isRunning()){e.midiLatency.cancel();probeOutput.reset();latency.setButtonText("Latency...");overdubStatus.setText("MIDI latency measurement cancelled.",juce::dontSendNotification);return;}
  juce::PopupMenu m;m.addSectionHeader("Send probe notes from (cable back to this input)");
  const auto outs=juce::MidiOutput::getAvailableDevices();for(int i=0;i<outs.size();++i)m.addItem(i+1,outs[i].name);
  if(outs.isEmpty())m.addItem(-1,"No MIDI outputs found",false);
  juce::Component::SafePointer<InstrumentsPage> self(this);
  m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&latency),[self,outs](int id){if(self&&id>0)self->startLatency(outs[id-1]);});
 }
 bool startLatency(const juce::MidiDeviceInfo& out){
  probeOutput=juce::MidiOutput::openDevice(out.identifier);
  if(!probeOutput){overdubStatus.setText("Could not open MIDI output "+out.name+".",juce::dontSendNotification);return false;}
  auto* port=probeOutput.get();
  if(!startLatencyWith([port](const juce::MidiMessage& m){port->sendMessageNow(m);}))return false;
  overdubStatus.setText("Measuring MIDI latency through "+out.name+"...",juce::dontSendNotification);return true;
 }
 bool startLatencyWith(std::function<void(const juce::MidiMessage&)> send){
  if(!e.midiLatency.start(std::move(send)))return false;latency.setButtonText("Cancel");return true;
 }
 juce::String latencyText(const pulse::midilatency::Stats& st)const{
  if(!st.valid())return "No probe notes came back ("+juce::String(st.sent)+" sent). Check the cable from the MIDI output to this input and that the input is enabled.";
  int buffer=0;double rate=0;if(auto* d=e.devices.getCurrentAudioDevice()){buffer=d->getCurrentBufferSizeSamples();rate=d->getCurrentSampleRate();}
  const int out=e.instrumentSlot(slot).outputLatency.load();
  auto t=juce::String::formatted("MIDI round trip %.2f ms median (%.2f-%.2f, jitter %.2f), %d/%d returned; input about %.2f ms",st.medianMs,st.minMs,st.maxMs,st.jitterMs,st.received,st.sent,st.inputMs());
  if(rate>0)t<<juce::String::formatted("; key to sound about %.1f ms at %d samples",pulse::midilatency::playingLatencyMs(st,buffer,out,rate),buffer);
  return t+".";
 }
 void resized()override{
  // PH12-03: library and piano roll on the left, the instrument rack card full height on the right, in four
  // labelled sections. The MIDI input selector gets its own full-width row so long device names stay readable.
  auto r=getLocalBounds().reduced(4);
  auto right=r.removeFromRight(std::clamp(r.getWidth()*42/100,std::min(330,r.getWidth()/2),560));controlRect=right.reduced(2);
  auto top=r.removeFromTop(std::max(200,r.getHeight()*55/100));libraryRect=top.reduced(2);rollRect=r.reduced(2);
  {auto tabs=libraryRect.reduced(12).removeFromTop(34).removeFromRight(std::min(330,libraryRect.getWidth()-150));const int w=tabs.getWidth()/3;for(auto* b:{&tabSounds,&tabPerform,&tabBuiltin})b->setBounds(tabs.removeFromLeft(w).reduced(2,5));}
  {auto content=libraryRect.reduced(12);content.removeFromTop(42);if(sounds)sounds->setBounds(content);perform.setBounds(content);}
  auto rows=libraryRect.reduced(12);rows.removeFromTop(45+26);
  for(auto& button:select){auto line=rows.removeFromTop(37);button.setBounds(line.removeFromRight(86).reduced(3,5));}
  auto c=controlRect.reduced(12);c.removeFromTop(40);liveName.setVisible(false);
  auto section=[&](int i,int h){if(i>0)c.removeFromTop(6);sectionY[(size_t)i]=c.getY();auto head=c.removeFromTop(h);sectionHead[(size_t)i].setBounds(head.removeFromLeft(std::min(120,head.getWidth()/3)));return head;};
  section(0,18);
  {auto row=c.removeFromTop(28);slotLabel.setBounds(row.removeFromLeft(std::min(104,row.getWidth()/3)));slotBox.setBounds(row.reduced(1));}
  {auto row=c.removeFromTop(28);const int w=row.getWidth();loadLive.setBounds(row.removeFromLeft(w*46/100).reduced(1));editorLive.setBounds(row.removeFromLeft(w*27/100).reduced(1));unloadLive.setBounds(row.reduced(1));}
  liveSandbox.setBounds(c.removeFromTop(22));liveStatus.setBounds(c.removeFromTop(20));
  {auto head=section(1,24);refreshMidi.setBounds(head.removeFromRight(std::min(76,head.getWidth()/3)).reduced(1));midiLight.setBounds(head.removeFromRight(18));activityText.setBounds(head.withTrimmedRight(4));}
  deviceLabel.setBounds(c.removeFromTop(16));midiDevice.setBounds(c.removeFromTop(28).reduced(1));
  {auto row=c.removeFromTop(28);channelLabel.setBounds(row.removeFromLeft(std::min(90,row.getWidth()/4)));midiChannel.setBounds(row.removeFromLeft(std::min(100,row.getWidth()/2)).reduced(1));latency.setBounds(row.removeFromRight(std::min(96,row.getWidth())).reduced(1));}
  section(2,18);
  {auto row=c.removeFromTop(28);mixerChannel.setBounds(row.removeFromLeft(std::min(130,row.getWidth()/2)).reduced(1));routingHint.setBounds(row.withTrimmedLeft(8));}
  section(3,18);
  {auto row=c.removeFromTop(28);undoOverdub.setBounds(row.removeFromRight(std::min(104,row.getWidth()/4)).reduced(1));overdub.setBounds(row.removeFromRight(std::min(84,row.getWidth()/3)).reduced(1));target.setBounds(row.reduced(1));}
  {auto row=c.removeFromTop(28);panicBtn.setBounds(row.removeFromRight(std::min(60,row.getWidth()/5)).reduced(1));cycleBars.setBounds(row.removeFromRight(std::min(56,row.getWidth()/4)).reduced(1));cycle.setBounds(row.removeFromRight(std::min(64,row.getWidth()/3)));recordMode.setBounds(row.reduced(1));}
  {auto row=c.removeFromTop(28);takeBox.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(1));edit.setBounds(row.reduced(1));}
  overdubStatus.setBounds(c.removeFromTop(22));
  auto bottom=rollRect.reduced(12).removeFromBottom(31);import.setBounds(bottom.removeFromLeft(std::min(190,bottom.getWidth())));status.setBounds(bottom.reduced(8,0));
  repaint();
 }
};
