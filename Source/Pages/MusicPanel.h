#pragma once
#include "../TimelineSource.h"
#include "../UI/EnterpriseTheme.h"
#include "../MidiFileIO.h"
#include "PianoRoll.h"
#include "MidiTools.h"
#include <array>
// Instrument rack lookup (set by the app): the plugin loaded in live instrument slot k, or null.
inline std::function<juce::AudioPluginInstance*(int)>& musicInstrumentLookup(){static std::function<juce::AudioPluginInstance*(int)> f;return f;}
// Phase 8 hooks (set by the app): keyboard audition through the track's instrument (voice = track instrument), and
// the project tempo map for the musical grid, quantize and step patterns.
inline std::function<void(int voice,int pitch,float velocity,bool on)>& musicAudition(){static std::function<void(int,int,float,bool)> f;return f;}
inline std::function<pulse::launch::TempoMap()>& musicTempo(){static std::function<pulse::launch::TempoMap()> f;return f;}
class MusicPanel final : public juce::Component,private juce::MidiInputCallback,private juce::Timer {
 using Frame=pulse::Frame;
 pulse::TimelineTrack track;std::function<double()> cursor;std::function<bool(const pulse::TimelineTrack&)> applyTrack;
 juce::ComboBox instrument,mode,device,octave;
 juce::Slider length,velocity,grid;juce::ToggleButton fromCursor{"From playhead"};
 juce::TextButton apply{"Apply to track"},clear{"Clear lane"},record{"Record MIDI"},stop{"Stop MIDI"},importMidi{"Import MIDI"};std::unique_ptr<juce::FileChooser> chooser;
 juce::Label title,status;juce::Array<juce::MidiDeviceInfo> devices;
 std::unique_ptr<juce::MidiInput> input;juce::CriticalSection mutex;
 struct Pending{Frame start=-1;float velocity=0;};std::array<Pending,16*128> held{};
 std::vector<pulse::MidiNote> recorded;double began=0;Frame recordBase=0;bool capturing=false;
 Frame pageStart=0;juce::TextButton prev{"< 8 sec"},next{"> 8 sec"};
 static constexpr Frame pageFrames=384000;static constexpr int rows=36;
 class Grid final:public juce::Component{
  MusicPanel& p;
 public:
  explicit Grid(MusicPanel& panel):p(panel){}
  void paint(juce::Graphics& g)override{p.draw(g,getLocalBounds());}
  void mouseDown(const juce::MouseEvent& e)override{p.click(e,getLocalBounds());}
 } canvas{*this};
 // ---- Phase 8 piano roll and MIDI tools (piano-roll mode)
 PianoRoll roll{track.notes,track.controls};
 juce::ComboBox gridBox,grooveBox,scaleRoot,scaleType,chordBox,laneBox;
 juce::ToggleButton snapToggle{"Snap"},quantizePlay{"Quantize on play"},scaleLock{"Lock"};
 juce::Slider swing,strength;
 juce::TextButton quantizeNow{"Quantize"},invertBtn{"Invert"},semiDown{"-1"},semiUp{"+1"},octDown{"Oct-"},octUp{"Oct+"},humanizeBtn{"Humanize"},progressionBtn{"Progression..."},fxBtn{"MIDI FX..."},stepBtn{"Step sequencer..."},exportBtn{"Export MIDI..."},undoRoll{"Undo"},redoRoll{"Redo"},legatoBtn{"Legato"};
 juce::Component::SafePointer<juce::DialogWindow> toolDialog;std::uint32_t humanizeSeed=1;
 pulse::launch::TempoMap tempoMap()const{return musicTempo()?musicTempo()():pulse::launch::TempoMap{};}
 pulse::midi::Quantize quantizeSettings()const{auto q=track.midi.quantize;const int id=gridBox.getSelectedId();q.division=id>100?id-100:id;q.triplet=id>100;q.swing=(float)swing.getValue();q.strength=(float)strength.getValue();q.groove=grooveBox.getSelectedId()-1;q.starts=true;return q;}
 void syncTools(){
  roll.division=quantizeSettings().division;roll.triplet=quantizeSettings().triplet;roll.snap=snapToggle.getToggleState();roll.scale=track.midi.scale;roll.newVelocity=(float)velocity.getValue();
  const int lane=laneBox.getSelectedId();roll.velocityLane=lane<=1;if(lane==2)roll.lane={0,1,0};if(lane==3)roll.lane={0,64,0};if(lane==4)roll.lane={0,11,0};if(lane==5)roll.lane={1,0,0};if(lane==6)roll.lane={2,0,0};if(lane==7)roll.lane={0,74,0};roll.repaint();}
 void storeQuantize(){auto q=quantizeSettings();q.enabled=quantizePlay.getToggleState();track.midi.quantize=q;}
 pulse::midi::Selection rollSelection()const{return roll.selection.empty()?pulse::midi::selectAll(track.notes):roll.selection;}
 void openTool(juce::Component* content,const juce::String& title,int w,int h){if(toolDialog!=nullptr)toolDialog->exitModalState(0);juce::DialogWindow::LaunchOptions o;o.content.setOwned(content);o.content->setSize(w,h);o.dialogTitle=title;o.dialogBackgroundColour=PulseTheme::bgPrimary;o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;toolDialog=o.launchAsync();}
 void exportTrack(){chooser=std::make_unique<juce::FileChooser>("Export MIDI file",juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getNonexistentChildFile(track.name.isEmpty()?juce::String("Pulse MIDI"):track.name,".mid"),"*.mid");juce::Component::SafePointer<MusicPanel> safe(this);
  chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File{})return;const auto map=safe->tempoMap();auto play=pulse::midi::playback(safe->track.notes,safe->track.controls,safe->track.midi,map);
   pulse::midi::file::ExportTrack x;x.name=safe->track.name;x.notes=play.notes;x.controls=play.controls;x.channel=safe->track.midi.routing.channel;const auto error=pulse::midi::file::writeFile(f.getResult().withFileExtension("mid"),{x},map);safe->message(error.isEmpty()?"Exported "+juce::String((int)x.notes.size())+" notes as played.":error);});}
 void askProgression(){auto* w=new juce::AlertWindow("Chord progression","Chords, one per bar (e.g. C Am F G or Dm7 G7 Cmaj7). They replace the track's previous progression.",juce::MessageBoxIconType::NoIcon);
  w->addTextEditor("chords","C Am F G");w->addButton("Write",1,juce::KeyPress(juce::KeyPress::returnKey));w->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));juce::Component::SafePointer<MusicPanel> safe(this);
  w->enterModalState(true,juce::ModalCallbackFunction::create([safe,w](int r){if(safe&&r==1)safe->writeProgression(w->getTextEditorContents("chords"));}),true);}
public:
 // Writes a progression (one chord per bar from the playhead's bar) with voice leading into the working copy.
 juce::String writeProgression(const juce::String& text){
  const auto map=tempoMap();const double startBeat=pulse::midi::barStartBeat(map,pulse::midi::beatAt(map,cursor?cursor():0.0));juce::String error;
  auto chords=pulse::midi::progressionFromText(text,startBeat,(double)std::max(1,map.beatsAt(pulse::midi::secondsAtBeat(map,startBeat))),map,error);if(error.isNotEmpty()){message(error);return error;}
  pulse::midi::voiceLead(chords);roll.edit("Chord progression",[&]{const auto old=pulse::midi::renderChords(track.midi.chords);for(auto& n:old){auto it=std::find_if(track.notes.begin(),track.notes.end(),[&](const pulse::MidiNote& x){return pulse::midi::sameNote(x,n);});if(it!=track.notes.end())track.notes.erase(it);}
   track.midi.chords=chords;auto add=pulse::midi::renderChords(chords);track.notes.insert(track.notes.end(),add.begin(),add.end());pulse::midi::sortNotes(track.notes);});
  message(juce::String((int)chords.size())+" chords written with voice leading. Apply to track to hear them.");return {};}
 PianoRoll& pianoRollForTest(){return roll;}
 pulse::TimelineTrack& trackForTest(){return track;}
 void setGhostNotes(std::vector<pulse::MidiNote> g){roll.ghosts=std::move(g);roll.repaint();}
 juce::String applyForTest(){if(apply.onClick)apply.onClick();return status.getText();}   // triggerClick() is asynchronous
private:
 int bottomNote()const{return juce::jlimit(0,92,(octave.getSelectedId()-1)*12);}
 bool automation()const{return mode.getSelectedId()>1;}
 // Lane modes: 2 = gain, 3 = pan, >= 1000 = plugin parameter (1000 + slot*4096 + parameter index).
 bool pluginMode()const{return mode.getSelectedId()>=1000;}
 int laneSlot()const{return (mode.getSelectedId()-1000)/4096;}
 int laneParameter()const{return (mode.getSelectedId()-1000)%4096;}
 juce::AudioPluginInstance* trackInstrument()const{return pulse::isInstrumentVoice(track.instrument)&&musicInstrumentLookup()?musicInstrumentLookup()(pulse::slotForVoice(track.instrument)):nullptr;}
 juce::AudioProcessorParameter* parameter()const{
  if(pluginMode()&&laneSlot()==pulse::instrumentAutomationSlot){auto* p=trackInstrument();if(!p)return nullptr;const auto& ps=p->getParameters();return juce::isPositiveAndBelow(laneParameter(),ps.size())?ps[laneParameter()]:nullptr;}
  if(!pluginMode()||!track.inserts)return nullptr;const auto& slot=track.inserts->slots[(size_t)juce::jlimit(0,pulse::insertsPerRack-1,laneSlot())];
  if(!slot.plugin)return nullptr;const auto& ps=slot.plugin->getParameters();return juce::isPositiveAndBelow(laneParameter(),ps.size())?ps[laneParameter()]:nullptr;}
 std::vector<pulse::AutomationPoint>& points(){
  if(pluginMode()){for(auto& l:track.pluginAutomation)if(l.slot==laneSlot()&&l.parameter==laneParameter())return l.points;
   pulse::PluginAutomation lane;lane.slot=laneSlot();lane.parameter=laneParameter();if(auto* p=parameter())lane.name=p->getName(64);
   track.pluginAutomation.push_back(std::move(lane));return track.pluginAutomation.back().points;}
  return mode.getSelectedId()==2?track.gainAutomation:track.panAutomation;}
 float low()const{return pluginMode()?0.f:mode.getSelectedId()==2?0.f:-1.f;}
 float high()const{return pluginMode()?1.f:mode.getSelectedId()==2?4.f:1.f;}
 float fallback()const{if(pluginMode())if(auto* p=parameter())return p->getValue();return mode.getSelectedId()==2?track.gain:track.pan;}
 // Offers every automatable parameter of the track's loaded effects (first 128 per effect).
 void addPluginModes(){
  if(auto* plugin=trackInstrument()){bool header=false;const auto& ps=plugin->getParameters();   /* the track's live instrument */
   for(int i=0;i<std::min(ps.size(),128);++i){if(!ps[i]->isAutomatable())continue;
    if(!header){mode.addSeparator();mode.addSectionHeading("Instrument parameters");header=true;}
    mode.addItem("Instrument: "+plugin->getName()+": "+ps[i]->getName(40),1000+pulse::instrumentAutomationSlot*4096+i);}}
  if(!track.inserts)return;bool header=false;
  for(int slot=0;slot<pulse::insertsPerRack;++slot){const auto& fx=track.inserts->slots[(size_t)slot];if(!fx.plugin)continue;
   const auto& ps=fx.plugin->getParameters();
   for(int i=0;i<std::min(ps.size(),128);++i){if(!ps[i]->isAutomatable())continue;
    if(!header){mode.addSeparator();mode.addSectionHeading("Effect parameters");header=true;}
    mode.addItem("FX "+juce::String(slot+1)+" "+fx.plugin->getName()+": "+ps[i]->getName(40),1000+slot*4096+i);}}
 }
 void fillModes(){const int keep=mode.getSelectedId();mode.clear(juce::dontSendNotification);mode.addItem("Piano roll",1);mode.addItem("Gain automation",2);mode.addItem("Pan automation",3);addPluginModes();
  mode.setSelectedId(keep>0&&mode.indexOfItemId(keep)>=0?keep:1,juce::dontSendNotification);canvas.repaint();}
 void message(juce::String s){status.setText(s,juce::dontSendNotification);}
 void updateMode(){const bool pr=!automation();roll.setVisible(pr);canvas.setVisible(!pr);
  for(auto* c:std::array<juce::Component*,25>{&gridBox,&grooveBox,&scaleRoot,&scaleType,&chordBox,&laneBox,&snapToggle,&quantizePlay,&scaleLock,&swing,&strength,&quantizeNow,&invertBtn,&semiDown,&semiUp,&octDown,&octUp,&humanizeBtn,&progressionBtn,&fxBtn,&stepBtn,&exportBtn,&undoRoll,&redoRoll,&legatoBtn})c->setVisible(pr);
  for(auto* c:std::array<juce::Component*,4>{&length,&grid,&prev,&next})c->setVisible(!pr);octave.setVisible(!pr);canvas.repaint();roll.repaint();}
 void draw(juce::Graphics& g,juce::Rectangle<int> r){
  g.fillAll(PulseTheme::bgPrimary);auto plot=r.withTrimmedLeft(52).reduced(1);
  auto xAt=[&](Frame f){return (float)(plot.getX()+(double)(f-pageStart)/pageFrames*plot.getWidth());};
  if(!automation()){for(int i=0;i<rows;++i){int pitch=bottomNote()+rows-1-i;float y=plot.getY()+i*plot.getHeight()/(float)rows,h=plot.getHeight()/(float)rows;
   bool black=pitch%12==1||pitch%12==3||pitch%12==6||pitch%12==8||pitch%12==10;g.setColour(black?pulse::look::c(0xff192733):pulse::look::c(0xff263747));g.fillRect(juce::Rectangle<float>(0,y,51,h-1));g.setColour(PulseTheme::muted);g.setFont(10.f);g.drawText(juce::MidiMessage::getMidiNoteName(pitch,true,true,3),2,(int)y,49,(int)h,juce::Justification::centredLeft);g.setColour(PulseTheme::border);g.drawHorizontalLine((int)y,(float)plot.getX(),(float)plot.getRight());}}
  for(int i=0;i<=16;++i){float x=plot.getX()+plot.getWidth()*i/16.f;g.setColour(PulseTheme::border);g.drawVerticalLine((int)x,(float)plot.getY(),(float)plot.getBottom());}
  if(automation()){auto& list=points();const float low=this->low(),high=this->high();
   auto yAt=[&](float v){return plot.getBottom()-(v-low)/(high-low)*plot.getHeight();};
   g.setColour(PulseTheme::cyan);float y=yAt(pulse::automationAt(list,pageStart,fallback()));float x=(float)plot.getX();
   for(auto& a:list)if(a.frame>=pageStart&&a.frame<=pageStart+pageFrames){float xx=xAt(a.frame),yy=yAt(a.value);g.drawLine(x,y,xx,yy,2);g.fillEllipse(xx-3,yy-3,6,6);x=xx;y=yy;}
   g.drawLine(x,y,(float)plot.getRight(),yAt(pulse::automationAt(list,pageStart+pageFrames,fallback())),2);
   g.setColour(PulseTheme::muted);g.drawText(juce::String(high,0),2,0,48,20,juce::Justification::centred);g.drawText(juce::String(low,0),2,r.getBottom()-20,48,20,juce::Justification::centred);
  }else{g.setColour(PulseTheme::cyan);for(auto& n:track.notes){if(n.pitch<bottomNote()||n.pitch>=bottomNote()+rows||n.start+n.length<=pageStart||n.start>=pageStart+pageFrames)continue;
   float y=plot.getY()+(bottomNote()+rows-1-n.pitch)*plot.getHeight()/(float)rows,h=plot.getHeight()/(float)rows;
   float a=std::max((float)plot.getX(),xAt(n.start)),b=std::min((float)plot.getRight(),xAt(n.start+n.length));g.fillRoundedRectangle(a,y+1,std::max(1.f,b-a),std::max(1.f,h-2),2);}}
 }
 void click(const juce::MouseEvent& ev,juce::Rectangle<int> r){
  if(capturing)return;auto plot=r.withTrimmedLeft(52).reduced(1);if(!plot.contains(ev.getPosition()))return;
  Frame at=pageStart+(Frame)((double)(ev.x-plot.getX())/plot.getWidth()*pageFrames);
  Frame step=(Frame)std::llround(grid.getValue()*48000);if(step>0)at=(at/step)*step;
  if(automation()){auto& a=points();if(ev.mods.isRightButtonDown()){auto it=std::min_element(a.begin(),a.end(),[&](auto& x,auto& y){return std::abs(x.frame-at)<std::abs(y.frame-at);});if(it!=a.end())a.erase(it);}else{float v=1.f-(float)(ev.y-plot.getY())/plot.getHeight();pulse::putAutomation(a,at,juce::jlimit(low(),high(),low()+v*(high()-low())));}}
  else{int pitch=bottomNote()+rows-1-juce::jlimit(0,rows-1,(ev.y-plot.getY())*rows/plot.getHeight());auto& notes=track.notes;
   if(ev.mods.isRightButtonDown()){auto it=std::find_if(notes.begin(),notes.end(),[&](auto& n){return n.pitch==pitch&&n.start<=at&&at<n.start+n.length;});if(it!=notes.end())notes.erase(it);}
   else if(at<pulse::timelineLimit){Frame n=std::min((Frame)(length.getValue()*48000),pulse::timelineLimit-at);if(n>0)notes.push_back({at,n,pitch,(float)velocity.getValue()});}}
  canvas.repaint();
 }
 void handleIncomingMidiMessage(juce::MidiInput*,const juce::MidiMessage& m)override{
  const juce::ScopedLock lock(mutex);if(!capturing||(!m.isNoteOn()&&!m.isNoteOff()))return;
  Frame at=recordBase+std::max<Frame>(0,(Frame)((juce::Time::getMillisecondCounterHiRes()-began)*48.0));at=std::min(at,pulse::timelineLimit-1);
  int index=(m.getChannel()-1)*128+m.getNoteNumber();auto& h=held[(size_t)index];
  if(h.start>=0&&at>h.start)recorded.push_back({h.start,at-h.start,m.getNoteNumber(),h.velocity});
  h.start=-1;if(m.isNoteOn()){h.start=at;h.velocity=m.getFloatVelocity();}
 }
 void finishCapture(){
  if(input){input->stop();input.reset();}
  {const juce::ScopedLock lock(mutex);if(!capturing)return;Frame at=std::min(pulse::timelineLimit,recordBase+std::max<Frame>(1,(Frame)((juce::Time::getMillisecondCounterHiRes()-began)*48.0)));
   for(int i=0;i<(int)held.size();++i)if(held[i].start>=0&&at>held[i].start)recorded.push_back({held[i].start,at-held[i].start,i%128,held[i].velocity});
   roll.history.push("Record MIDI",track.notes,track.controls);track.notes.insert(track.notes.end(),recorded.begin(),recorded.end());pulse::midi::sortNotes(track.notes);recorded.clear();capturing=false;}roll.repaint();
  canvas.repaint();message("MIDI captured. Apply to track to hear it in arrangement playback.");
 }
 void beginCapture(){
  if(capturing)return;int id=device.getSelectedId()-1;if(!juce::isPositiveAndBelow(id,devices.size())){message("Select a MIDI input.");return;}
  input=juce::MidiInput::openDevice(devices[id].identifier,this);if(!input){message("Could not open MIDI input.");return;}
  {const juce::ScopedLock lock(mutex);for(auto& h:held)h=Pending{};recorded.clear();began=juce::Time::getMillisecondCounterHiRes();recordBase=fromCursor.getToggleState()&&cursor?juce::jlimit((Frame)0,pulse::timelineLimit-1,(Frame)std::llround(cursor()*48000)):pageStart;capturing=true;}input->start();message("Recording from "+juce::String((double)recordBase/48000,2)+" s (elapsed time; no live monitoring).");
 }
 void importFile(){if(capturing)return;chooser=std::make_unique<juce::FileChooser>("Import standard MIDI file",juce::File{},"*.mid;*.midi");juce::Component::SafePointer<MusicPanel> safe(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File{}||safe->capturing)return;safe->importMidiFile(f.getResult());});}
 // Phase 8: notes, channels and controllers of every MIDI track, merged into this track at the page start (the
 // Arrangement's MIDI import in the timeline adds one track per MIDI track instead).
 juce::String importMidiFile(const juce::File& file){pulse::midi::file::Imported in;if(auto error=pulse::midi::file::readFile(file,in);error.isNotEmpty()){message(error);return error;}
  int count=0;roll.edit("Import MIDI",[&]{for(auto& t:in.tracks){for(auto n:t.notes){n.start+=pageStart;if(n.start+n.length<=pulse::timelineLimit){track.notes.push_back(n);++count;}}for(auto c:t.controls){c.frame+=pageStart;if(c.frame<pulse::timelineLimit)track.controls.push_back(c);}}pulse::midi::sortNotes(track.notes);pulse::midi::sortControls(track.controls);});
  canvas.repaint();roll.scrollToNotes();message(juce::String(count)+" notes imported"+(in.tracks.size()>1?" from "+juce::String((int)in.tracks.size())+" MIDI tracks":juce::String())+"; channels kept.");return {};}
 void timerCallback()override{importMidi.setEnabled(!capturing);record.setEnabled(!capturing);stop.setEnabled(capturing);apply.setEnabled(!capturing);clear.setEnabled(!capturing);prev.setEnabled(!capturing);next.setEnabled(!capturing);}
public:
 MusicPanel(pulse::TimelineTrack t,std::function<bool(const pulse::TimelineTrack&)> fn,std::function<double()> position={}):track(std::move(t)),cursor(std::move(position)),applyTrack(std::move(fn)){
  for(auto* c:std::array<juce::Component*,17>{&instrument,&mode,&device,&octave,&length,&velocity,&grid,&apply,&clear,&record,&stop,&title,&status,&prev,&next,&importMidi,&fromCursor})addAndMakeVisible(c);addAndMakeVisible(canvas);
  title.setText("PIANO ROLL / TRACK AUTOMATION",juce::dontSendNotification);PulseTheme::style(title,17,true);PulseTheme::style(status,12,false,PulseTheme::muted);
  int id=1;for(auto* s:{"Sine","Electric keys","Organ","Pluck"})instrument.addItem(s,id++);
  for(int k=0;k<pulse::instrumentSlots;++k){auto* p=musicInstrumentLookup()?musicInstrumentLookup()(k):nullptr;instrument.addItem("Instrument "+juce::String(k+1)+(p?" - "+p->getName():juce::String(" (plugin)")),id++);}
  instrument.setSelectedId(track.instrument+1,juce::dontSendNotification);instrument.onChange=[this]{track.instrument=instrument.getSelectedId()-1;fillModes();};
  fillModes();mode.onChange=[this]{updateMode();};
  for(int i=0;i<=8;++i){int base=std::min(92,i*12);octave.addItem("Pitch "+juce::String(base)+"–"+juce::String(base+35),i+1);}octave.setSelectedId(5,juce::dontSendNotification);octave.onChange=[this]{canvas.repaint();};
  devices=juce::MidiInput::getAvailableDevices();for(int i=0;i<devices.size();++i)device.addItem(devices[i].name,i+1);device.setTextWhenNothingSelected("MIDI input");if(!devices.isEmpty())device.setSelectedId(1,juce::dontSendNotification);
  auto setup=[](juce::Slider& s,double lo,double hi,double step,double value,const char* suffix){s.setSliderStyle(juce::Slider::LinearHorizontal);s.setRange(lo,hi,step);s.setValue(value);s.setTextValueSuffix(suffix);s.setTextBoxStyle(juce::Slider::TextBoxRight,false,75,22);};
  setup(length,.0625,4,.0625,.5," s note");setup(velocity,.05,1,.05,.8," vel");setup(grid,.0625,1,.0625,.125," s grid");
  prev.onClick=[this]{pageStart=std::max<Frame>(0,pageStart-pageFrames);canvas.repaint();message("Page starts at "+juce::String(pageStart/48000)+" s");};
  next.onClick=[this]{pageStart=std::min(pulse::timelineLimit-pageFrames,pageStart+pageFrames);canvas.repaint();message("Page starts at "+juce::String(pageStart/48000)+" s");};
  clear.onClick=[this]{if(automation())points().clear();else roll.edit("Clear notes",[this]{track.notes.clear();roll.selection.clear();});canvas.repaint();};
  apply.onClick=[this]{track.pluginAutomation.erase(std::remove_if(track.pluginAutomation.begin(),track.pluginAutomation.end(),[](const pulse::PluginAutomation& l){return l.points.empty();}),track.pluginAutomation.end());// an emptied lane is removed
   if(applyTrack&&applyTrack(track))message(automation()?"Automation applied (works while playing).":"Applied to arrangement. Play in Timeline.");else message(automation()?"Automation could not be applied.":"Stop audio before applying note or instrument changes. Automation changes apply while playing.");};
  importMidi.onClick=[this]{importFile();};record.onClick=[this]{beginCapture();};stop.onClick=[this]{finishCapture();};
  // ---- Phase 8 tools
  addAndMakeVisible(roll);for(auto* c:std::array<juce::Component*,25>{&gridBox,&grooveBox,&scaleRoot,&scaleType,&chordBox,&laneBox,&snapToggle,&quantizePlay,&scaleLock,&swing,&strength,&quantizeNow,&invertBtn,&semiDown,&semiUp,&octDown,&octUp,&humanizeBtn,&progressionBtn,&fxBtn,&stepBtn,&exportBtn,&undoRoll,&redoRoll,&legatoBtn})addAndMakeVisible(c);
  roll.tempo=tempoMap();roll.scale=track.midi.scale;
  roll.audition=[this](int pitch,float v,bool on){if(musicAudition())musicAudition()(track.instrument,pitch,v,on);};
  roll.onMessage=[this](const juce::String& m){message(m+". Apply to track to hear it in the Arrangement.");};
  for(auto [id,name]:std::initializer_list<std::pair<int,const char*>>{{1,"1/4"},{2,"1/8"},{4,"1/16"},{8,"1/32"},{16,"1/64"},{102,"1/8 triplet"},{104,"1/16 triplet"},{108,"1/32 triplet"}})gridBox.addItem(name,id);
  {const auto& q=track.midi.quantize;gridBox.setSelectedId(q.triplet?100+q.division:q.division,juce::dontSendNotification);if(gridBox.getSelectedId()==0)gridBox.setSelectedId(4,juce::dontSendNotification);}
  gridBox.setTooltip("Grid and snap resolution (also the quantize grid)");gridBox.onChange=[this]{syncTools();storeQuantize();};
  for(int g=0;g<pulse::midi::grooveCount;++g)grooveBox.addItem(juce::String("Groove: ")+pulse::midi::grooveName(g),g+1);grooveBox.setSelectedId(track.midi.quantize.groove+1,juce::dontSendNotification);grooveBox.onChange=[this]{storeQuantize();};
  snapToggle.setToggleState(true,juce::dontSendNotification);snapToggle.onClick=[this]{syncTools();};
  quantizePlay.setToggleState(track.midi.quantize.enabled,juce::dontSendNotification);quantizePlay.setTooltip("Non-destructive: notes stay as played and are quantized when the track plays");quantizePlay.onClick=[this]{storeQuantize();message(quantizePlay.getToggleState()?"The track will play quantized (notes are kept as recorded).":"Quantize on playback off.");};
  for(auto* sl:{&swing,&strength}){sl->setSliderStyle(juce::Slider::LinearHorizontal);sl->setTextBoxStyle(juce::Slider::TextBoxRight,false,44,20);sl->setRange(0,1,.01);}
  swing.setValue(track.midi.quantize.swing,juce::dontSendNotification);strength.setValue(track.midi.quantize.strength,juce::dontSendNotification);swing.setTooltip("Swing");strength.setTooltip("Quantize strength");
  swing.onValueChange=[this]{storeQuantize();};strength.onValueChange=[this]{storeQuantize();};
  quantizeNow.setTooltip("Quantize the selected notes (all when none is selected) now (Q)");quantizeNow.onClick=[this]{roll.quantizeSelection(quantizeSettings());};
  for(int pc=0;pc<12;++pc)scaleRoot.addItem(pulse::midi::pitchClassName(pc),pc+1);for(int t=0;t<pulse::midi::scaleCount;++t)scaleType.addItem(pulse::midi::scaleName(t),t+1);
  scaleRoot.setSelectedId(track.midi.scale.root+1,juce::dontSendNotification);scaleType.setSelectedId(track.midi.scale.type+1,juce::dontSendNotification);scaleLock.setToggleState(track.midi.scale.lock,juce::dontSendNotification);
  auto scaleChanged=[this]{track.midi.scale.root=scaleRoot.getSelectedId()-1;track.midi.scale.type=scaleType.getSelectedId()-1;track.midi.scale.lock=scaleLock.getToggleState();syncTools();};
  scaleRoot.onChange=scaleChanged;scaleType.onChange=scaleChanged;scaleLock.onClick=scaleChanged;scaleLock.setTooltip("Scale lock: new and moved notes stay in the scale");
  chordBox.setTextWhenNothingSelected("Add chord...");for(int q=0;q<pulse::midi::chordQualityCount;++q)chordBox.addItem(juce::String("Chord ")+(q==0?juce::String("maj"):juce::String(pulse::midi::chordSymbol(q))),q+1);
  chordBox.setTooltip("Adds a chord on the selected note (or C4 at the playhead); in a scale it is built from the scale");
  chordBox.onChange=[this]{const int q=chordBox.getSelectedId()-1;chordBox.setSelectedId(0,juce::dontSendNotification);if(q<0)return;const auto map=tempoMap();int root=60;Frame at=pulse::midi::frameAtBeat(map,roll.floorBeat(pulse::midi::beatAt(map,cursor?cursor():0.0)));Frame len=pulse::midi::frameAtBeat(map,pulse::midi::beatAt(map,pulse::midi::secondsOf(at))+1.0)-at;
   if(!roll.selection.empty()){const auto& n=track.notes[(size_t)roll.selection.front()];root=n.pitch;at=n.start;len=n.length;}
   roll.edit("Add chord",[&]{const auto* sc=track.midi.scale.type!=pulse::midi::scaleChromatic?&track.midi.scale:nullptr;roll.selection=pulse::midi::addChord(track.notes,root,q,0,at,len,(float)velocity.getValue(),sc);});};
  invertBtn.setTooltip("Invert the selected chords (notes starting together)");invertBtn.onClick=[this]{roll.edit("Invert chord",[&]{pulse::midi::invertChords(track.notes,rollSelection(),1);});};
  semiDown.onClick=[this]{roll.edit("Transpose",[&]{auto sel=rollSelection();if(track.midi.scale.lock)pulse::midi::transposeInScale(track.notes,sel,-1,track.midi.scale);else pulse::midi::transpose(track.notes,sel,-1);});};
  semiUp.onClick=[this]{roll.edit("Transpose",[&]{auto sel=rollSelection();if(track.midi.scale.lock)pulse::midi::transposeInScale(track.notes,sel,1,track.midi.scale);else pulse::midi::transpose(track.notes,sel,1);});};
  octDown.onClick=[this]{roll.edit("Octave down",[&]{pulse::midi::octaveShift(track.notes,rollSelection(),-1);});};octUp.onClick=[this]{roll.edit("Octave up",[&]{pulse::midi::octaveShift(track.notes,rollSelection(),1);});};
  humanizeBtn.setTooltip("Small random timing (up to 10 ms) and velocity changes");humanizeBtn.onClick=[this]{roll.edit("Humanize",[&]{pulse::midi::humanize(track.notes,rollSelection(),480,.08f,humanizeSeed++);});roll.selection.clear();};
  legatoBtn.onClick=[this]{roll.edit("Legato",[&]{pulse::midi::legato(track.notes,rollSelection());});};
  progressionBtn.onClick=[this]{askProgression();};
  laneBox.addItem("Lane: velocity",1);laneBox.addItem("Lane: modulation",2);laneBox.addItem("Lane: sustain pedal",3);laneBox.addItem("Lane: expression",4);laneBox.addItem("Lane: pitch bend",5);laneBox.addItem("Lane: channel pressure",6);laneBox.addItem("Lane: brightness (CC 74)",7);
  laneBox.setSelectedId(1,juce::dontSendNotification);laneBox.onChange=[this]{syncTools();};
  fxBtn.onClick=[this]{auto* p=new MidiEffectsPanel(track);p->onChanged=[this]{message("MIDI effects / routing changed. Apply to track to hear it.");};openTool(p,"MIDI effects and routing - "+track.name,820,560);};
  stepBtn.onClick=[this]{auto* p=new StepSequencerPanel(track,tempoMap(),cursor);p->audition=roll.audition;p->onMessage=[this](const juce::String& m){message(m+". Apply to track to hear it.");};openTool(p,"Step sequencer - "+track.name,900,420);};
  velocity.onValueChange=[this]{roll.newVelocity=(float)velocity.getValue();};
  exportBtn.onClick=[this]{exportTrack();};undoRoll.onClick=[this]{roll.undo(true);};redoRoll.onClick=[this]{roll.undo(false);};
  syncTools();updateMode();roll.scrollToNotes();
  message("Click to add notes, drag to move or resize, Shift-click to select more, right-click to delete. Apply to track, then play.");setSize(1120,780);startTimerHz(5);
 }
 ~MusicPanel()override{stopTimer();chooser.reset();finishCapture();}
 void resized()override{auto r=getLocalBounds().reduced(8);title.setBounds(r.removeFromTop(30));auto row=r.removeFromTop(32);int n=4;for(auto* b:{&mode,&instrument,&octave,&device})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));
  row=r.removeFromTop(30);fromCursor.setBounds(row.removeFromRight(128));n=3;for(auto* s:{&length,&velocity,&grid})s->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));
  if(!automation()){auto v=velocity.getBounds();velocity.setBounds(v.withX(r.getX()).withWidth(220));}
  row=r.removeFromTop(32);n=7;for(auto* b:{&prev,&next,&record,&stop,&importMidi,&clear,&apply})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));status.setBounds(r.removeFromBottom(26));
  // Phase 8 tool rows (piano-roll mode)
  row=r.removeFromTop(30);for(auto [c,w]:std::initializer_list<std::pair<juce::Component*,int>>{{&gridBox,110},{&snapToggle,60},{&quantizeNow,74},{&quantizePlay,124},{&grooveBox,150},{&swing,120},{&strength,120},{&undoRoll,54},{&redoRoll,54}})c->setBounds(row.removeFromLeft(w).reduced(2));
  row=r.removeFromTop(30);for(auto [c,w]:std::initializer_list<std::pair<juce::Component*,int>>{{&scaleRoot,56},{&scaleType,130},{&scaleLock,56},{&chordBox,110},{&invertBtn,56},{&progressionBtn,100},{&semiDown,36},{&semiUp,36},{&octDown,46},{&octUp,46},{&humanizeBtn,78},{&legatoBtn,60}})c->setBounds(row.removeFromLeft(w).reduced(2));
  row=r.removeFromTop(30);for(auto [c,w]:std::initializer_list<std::pair<juce::Component*,int>>{{&laneBox,180},{&fxBtn,100},{&stepBtn,130},{&exportBtn,110}})c->setBounds(row.removeFromLeft(w).reduced(2));
  canvas.setBounds(r);roll.setBounds(r);}
};
