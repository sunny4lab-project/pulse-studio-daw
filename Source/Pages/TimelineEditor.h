#pragma once
#include "../AudioEngine.h"
#include "../TimelineExport.h"
#include "../ProductionTracks.h"
#include "MusicPanel.h"
#include "PluginBrowser.h"
#include "../InstrumentBounce.h"
#include "../AudioEditCommands.h"
#include <cstdlib>
#include "../UI/EnterpriseTheme.h"
class TimelineEditor final : public juce::Component,private juce::Timer {
 using Session=pulse::TimelineSession;using Frame=pulse::Frame;
 Engine& e;Session model;
 int selectedTrack=-1,selectedClip=-1;double pixelsPerSecond=55;
 juce::AudioThumbnailCache cache{64};
 struct Wave {juce::File file;std::unique_ptr<juce::AudioThumbnail> thumbnail;};
 std::vector<Wave> waves;
 juce::Component::SafePointer<juce::DialogWindow> musicDialog,instrumentDialog;std::unique_ptr<pulse::InstrumentBounceTask> bounceTask;int bounceTrack=-1;juce::TextButton audioEdit{"Audio edit"},bounce{"Bounce VSTi"},loopClip{"Loop clip"},launch{"Launch clip"},music{"MIDI / Automation"},addTrack{"Add track"},import{"Import files"},split{"Split at cursor"},duplicate{"Duplicate"},erase{"Delete clip"},eraseTrack{"Delete track"},undo{"Undo"},redo{"Redo"},play{"Play"},stop{"Stop"},exportWav{"Export WAV"},apply{"Apply settings"};
 juce::Label status,trackLabel,clipLabel;juce::TextEditor name,start,offset,length,fadeIn,fadeOut,gain,pan,clipGain,playRate;
 std::array<juce::Label,10> fieldLabels;juce::ToggleButton mute{"Mute track"},solo{"Solo track"};
 juce::ComboBox destination;juce::Slider zoom;juce::Viewport viewport;std::unique_ptr<juce::FileChooser> chooser;std::unique_ptr<pulse::TimelineExportTask> exportTask;
 static constexpr int labelWidth=150,rowHeight=76,rulerHeight=28;
 class Canvas final : public juce::Component {
  TimelineEditor& owner;Frame dragStart=0;int dragTrack=-1,dragClip=-1;bool dragging=false;
 public:
  explicit Canvas(TimelineEditor& o):owner(o){}
  void paint(juce::Graphics& g)override{owner.draw(g);}
  void mouseDown(const juce::MouseEvent& ev)override{
   auto& o=owner;dragTrack=dragClip=-1;dragging=false;
   int t=(ev.y-rulerHeight)/rowHeight;
   if(ev.y>=rulerHeight&&t>=0&&t<(int)o.model.tracks.size()){
    o.selectedTrack=t;o.selectedClip=-1;Frame at=o.frameAt(ev.x);
    if(ev.x>=labelWidth){auto& clips=o.model.tracks[t].clips;for(int i=(int)clips.size()-1;i>=0;--i)if(at>=clips[i].start&&at<clips[i].start+clips[i].length){o.selectedClip=i;dragTrack=t;dragClip=i;dragStart=clips[i].start;break;}}
    o.syncFields();
   }
   if(ev.mods.isPopupMenu()){dragTrack=dragClip=-1;o.openContextMenu(*this);repaint();return;}
   if(ev.x>=labelWidth&&!o.e.trackRecorder.active()&&!o.e.multitrack.active())o.e.transport.setPosition(juce::jlimit(0.0,o.e.transport.getLengthInSeconds(),(double)o.frameAt(ev.x)/pulse::timelineRate));
   repaint();
  }
  void mouseDrag(const juce::MouseEvent& ev)override{if(dragClip>=0&&std::abs(ev.getDistanceFromDragStartX())>3)dragging=true;}
  void mouseUp(const juce::MouseEvent& ev)override{
   if(!dragging||dragTrack<0||dragClip<0||!owner.e.canEditInserts())return;auto& o=owner;auto next=o.model;
   auto& c=next.tracks[dragTrack].clips[dragClip];auto delta=(Frame)std::llround(ev.getDistanceFromDragStartX()/o.pixelsPerSecond*pulse::timelineRate);
   c.start=juce::jlimit((Frame)0,pulse::timelineLimit-c.length,dragStart+delta);o.commit(std::move(next));
  }
 } canvas{*this};
 void openContextMenu(juce::Component& target){
  const bool idle=e.canEditInserts()&&!exportTask&&!bounceTask&&musicDialog==nullptr&&instrumentDialog==nullptr;
  juce::PopupMenu m;m.addItem(1,"Insert audio track",idle);m.addItem(2,"Import audio",idle);m.addItem(3,"Duplicate track",idle&&hasTrack());m.addItem(4,"Delete track",idle&&hasTrack());m.addItem(5,"Rename track",idle&&hasTrack());m.addItem(6,"MIDI / automation",idle&&hasTrack());m.addItem(7,"Bounce instrument to audio",idle&&hasTrack()&&!model.tracks[selectedTrack].notes.empty()&&model.tracks[selectedTrack].clips.empty());m.addSeparator();m.addItem(8,"Split at cursor",idle&&hasClip());m.addItem(9,"Duplicate clip",idle&&hasClip());m.addItem(10,"Delete clip",idle&&hasClip());m.addItem(11,"Loop clip",idle&&hasClip());m.addItem(12,"Launch clip",idle&&hasClip());
  juce::Component::SafePointer<TimelineEditor> self(this);int track=selectedTrack,clip=selectedClip;
  m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target),[self,track,clip](int id){if(!self||!id||!self->e.canEditInserts()||self->exportTask||self->bounceTask||self->selectedTrack!=track||self->selectedClip!=clip)return;
   if(id==3&&self->hasTrack()){auto next=self->model;auto t=next.tracks[track];t.name+=" Copy";t.mute=true;t.solo=false;t.inserts.reset();next.tracks.push_back(std::move(t));if(self->commit(std::move(next))){self->selectedTrack=(int)self->model.tracks.size()-1;self->selectedClip=-1;self->syncFields();}return;}
   if(id==5&&self->hasTrack()){self->name.grabKeyboardFocus();self->name.selectAll();return;}
   juce::TextButton* action=nullptr;switch(id){case 1:action=&self->addTrack;break;case 2:action=&self->import;break;case 4:action=&self->eraseTrack;break;case 6:action=&self->music;break;case 7:action=&self->bounce;break;case 8:action=&self->split;break;case 9:action=&self->duplicate;break;case 10:action=&self->erase;break;case 11:action=&self->loopClip;break;case 12:action=&self->launch;break;}if(action&&action->isEnabled()&&action->onClick)action->onClick();
  });
 }
 bool hasTrack()const{return selectedTrack>=0&&selectedTrack<(int)model.tracks.size();}
 bool hasClip()const{return hasTrack()&&selectedClip>=0&&selectedClip<(int)model.tracks[selectedTrack].clips.size();}
 Frame frameAt(int x)const{return std::max<Frame>(0,(Frame)std::llround((x-labelWidth)/pixelsPerSecond*pulse::timelineRate));}
 int xAt(Frame f)const{return labelWidth+(int)std::min(16000000.0,(double)f/pulse::timelineRate*pixelsPerSecond);}
 static juce::String seconds(Frame f){return juce::String((double)f/pulse::timelineRate,6);}
 static bool parse(const juce::TextEditor& ed,double lo,double hi,double& value){
  auto s=ed.getText().trim();if(s.isEmpty()||s.containsOnly("0123456789.-+eE")==false)return false;
  auto str=s.toStdString();char* end=nullptr;value=std::strtod(str.c_str(),&end);return end==str.c_str()+str.size()&&std::isfinite(value)&&value>=lo&&value<=hi;
 }
 void message(const juce::String& s){status.setText(s,juce::dontSendNotification);}
 void refreshWaves(){
  std::vector<Wave> next;
  for(auto& t:model.tracks)for(auto& c:t.clips){
   if(std::any_of(next.begin(),next.end(),[&](auto& w){return w.file==c.file;}))continue;
   auto old=std::find_if(waves.begin(),waves.end(),[&](auto& w){return w.file==c.file;});
   if(old!=waves.end())next.push_back({old->file,std::move(old->thumbnail)});
   else {auto thumb=std::make_unique<juce::AudioThumbnail>(512,e.formats,cache);thumb->setSource(new juce::FileInputSource(c.file));next.push_back({c.file,std::move(thumb)});}
  }waves.swap(next);
 }
 // Phase 7: clips with realtime edits (reverse, gain envelope, fade curves) are drawn from peak data through the same
 // edits that play (pulse::edit::clipColumns); the gain envelope and transients are drawn on top.
 std::vector<std::unique_ptr<pulse::edit::PeakCache>> peaks;
 const pulse::edit::PeakCache* peaksFor(const juce::File& f){
  for(auto& p:peaks)if(p->file==f)return p.get();
  if(peaks.size()>32)peaks.erase(peaks.begin());
  auto p=std::make_unique<pulse::edit::PeakCache>();if(p->build(e.formats,f).isNotEmpty())return nullptr;peaks.push_back(std::move(p));return peaks.back().get();
 }
 bool drawEditedWave(juce::Graphics& g,const pulse::AudioClip& c,juce::Rectangle<int> rect,juce::Rectangle<int> visible){
  const bool edited=c.reverse||!c.gainEnvelope.empty()||c.fadeCurve!=pulse::fadeLinear||!c.transients.empty();if(!edited)return false;
  auto full=rect.reduced(3).withTrimmedTop(18);auto shown=full.getIntersection(visible);if(shown.isEmpty()||full.getWidth()<=0)return true;
  const auto* p=peaksFor(c.file);if(!p)return true;
  const auto from=(Frame)((double)(shown.getX()-full.getX())/full.getWidth()*c.length),to=(Frame)((double)(shown.getRight()-full.getX())/full.getWidth()*c.length);
  const auto cols=pulse::edit::clipColumns(c,*p,from,std::max(from+1,to),shown.getWidth());const float mid=(float)shown.getCentreY(),half=shown.getHeight()*.5f;
  g.setColour(pulse::look::c(0xff9bd5db));for(int x=0;x<(int)cols.size();++x){const float lo=juce::jlimit(-1.f,1.f,cols[(size_t)x].first),hi=juce::jlimit(-1.f,1.f,cols[(size_t)x].second);g.drawVerticalLine(shown.getX()+x,mid-hi*half,mid-lo*half+1);}
  if(!c.gainEnvelope.empty()){juce::Path env;bool first=true;for(int x=0;x<shown.getWidth();x+=2){const Frame local=from+(Frame)((double)x/shown.getWidth()*(to-from));const float v=pulse::automationAt(c.gainEnvelope,local,1.f);
    const float y=(float)full.getBottom()-juce::jlimit(0.f,1.f,v/2.f)*full.getHeight();if(first)env.startNewSubPath((float)(shown.getX()+x),y);else env.lineTo((float)(shown.getX()+x),y);first=false;}
   g.setColour(pulse::look::c(0xfff0c060));g.strokePath(env,juce::PathStrokeType(1.4f));}
  g.setColour(pulse::look::c(0x99ffffff));for(auto t:c.transients){const double local=c.reverse?(double)c.length-(double)(t-c.offset)/c.playbackRate:(double)(t-c.offset)/c.playbackRate;if(local<0||local>c.length)continue;
   const int x=full.getX()+(int)(local/c.length*full.getWidth());if(x>=shown.getX()&&x<shown.getRight())g.drawVerticalLine(x,(float)full.getY(),(float)full.getBottom());}
  if(c.reverse){g.setColour(PulseTheme::muted);g.setFont(10.f);g.drawText("REV",full.removeFromTop(12).removeFromRight(30),juce::Justification::centredRight);}
  return true;
 }
 void resizeCanvas(){canvas.setSize(std::max(viewport.getWidth()-18,xAt(std::max<Frame>(model.length()+480000,480000))),std::max(viewport.getHeight()-18,rulerHeight+rowHeight*(int)model.tracks.size()));canvas.repaint();}
 void refresh(){if(!hasTrack()){selectedTrack=model.tracks.empty()?-1:juce::jlimit(0,(int)model.tracks.size()-1,selectedTrack);selectedClip=-1;}if(!hasClip())selectedClip=-1;refreshWaves();syncFields();resizeCanvas();}
 // MIDI and automation panel: automation-only changes apply live (also while playing);
 // note or instrument changes rebuild the arrangement, which needs audio stopped.
 static bool sameNotes(const pulse::TimelineTrack& a,const pulse::TimelineTrack& b){
  if(a.instrument!=b.instrument||a.notes.size()!=b.notes.size())return false;
  for(size_t i=0;i<a.notes.size();++i){const auto& x=a.notes[i];const auto& y=b.notes[i];if(x.start!=y.start||x.length!=y.length||x.pitch!=y.pitch||x.velocity!=y.velocity||x.channel!=y.channel)return false;}
  if(a.controls.size()!=b.controls.size()||!(a.midi==b.midi))return false;   // Phase 8: controllers and MIDI settings rebuild too
  for(size_t i=0;i<a.controls.size();++i)if(!pulse::midi::sameControl(a.controls[i],b.controls[i]))return false;
  return true;}
 bool applyMusic(int index,const pulse::TimelineTrack& t){
  if(index<0||index>=(int)model.tracks.size())return false;
  if(e.timeline&&sameNotes(model.tracks[(size_t)index],t))return commitAutomation(index,t);
  auto next=model;next.tracks[(size_t)index]=t;return commit(std::move(next));}
 bool commitAutomation(int index,const pulse::TimelineTrack& t){
  auto error=e.updateTrackAutomation(index,t.gainAutomation,t.panAutomation,t.pluginAutomation);
  if(error.isNotEmpty()){message(error);return false;}
  e.editHistory.push("Automation",model);
  auto& m=model.tracks[(size_t)index];m.gainAutomation=t.gainAutomation;m.panAutomation=t.panAutomation;m.pluginAutomation=t.pluginAutomation;
  refresh();message(e.transport.isPlaying()?"Automation updated while playing.":"Automation updated.");return true;}
 bool commit(Session next,bool history=true,const juce::String& label="Edit"){
  double cursor=e.transport.getCurrentPosition();auto error=history?e.commitEdit(label,std::move(next)):e.setTimeline(std::move(next),cursor);
  if(error.isNotEmpty()){message(error);return false;}
  model=e.timelineSession();refresh();message(history&&label!="Edit"?label+" done.":juce::String("Arrangement updated."));return true;
 }
 // Undo / redo through the shared, labelled history (also covers Arrangement page edits).
 void history(bool back){
  const auto label=back?e.editHistory.undoLabel():e.editHistory.redoLabel();if(label.isEmpty())return;
  if(auto error=e.undoRedo(back);error.isNotEmpty()){message(error);return;}
  model=e.timelineSession();refresh();message((back?"Undone: ":"Redone: ")+label);
 }
 void syncFields(){
  auto set=[](juce::TextEditor& f,const juce::String& s){f.setText(s,false);};
  if(hasTrack()){auto& t=model.tracks[selectedTrack];destination.setSelectedId(t.bus+2,juce::dontSendNotification);set(name,t.name);set(gain,juce::String(t.gain,3));set(pan,juce::String(t.pan,3));mute.setToggleState(t.mute,juce::dontSendNotification);solo.setToggleState(t.solo,juce::dontSendNotification);trackLabel.setText("Track "+juce::String(selectedTrack+1),juce::dontSendNotification);}else{destination.setSelectedId(1,juce::dontSendNotification);set(name,{});set(gain,{});set(pan,{});mute.setToggleState(false,juce::dontSendNotification);solo.setToggleState(false,juce::dontSendNotification);trackLabel.setText("Select a track",juce::dontSendNotification);}
  if(hasClip()){auto& c=model.tracks[selectedTrack].clips[selectedClip];set(start,seconds(c.start));set(offset,seconds(c.offset));set(length,seconds(c.length));set(fadeIn,seconds(c.fadeIn));set(fadeOut,seconds(c.fadeOut));set(clipGain,juce::String(c.gain,3));set(playRate,juce::String(c.playbackRate,3));clipLabel.setText(c.file.getFileName(),juce::dontSendNotification);}else{for(auto* f:{&start,&offset,&length,&fadeIn,&fadeOut,&clipGain,&playRate})set(*f,{});clipLabel.setText("Select a clip",juce::dontSendNotification);}
 }
 void applyFields(){
  if(!hasTrack())return;auto next=model;auto& t=next.tracks[selectedTrack];double g=0,p=0;
  if(!parse(gain,0,4,g)||!parse(pan,-1,1,p)){message("Track gain must be 0–4; pan -1 to 1.");return;}
  t.bus=destination.getSelectedId()-2;t.name=name.getText().trim().substring(0,100);if(t.name.isEmpty())t.name="Audio";t.gain=(float)g;t.pan=(float)p;t.mute=mute.getToggleState();t.solo=solo.getToggleState();
  if(hasClip()){auto& c=t.clips[selectedClip];double values[6]{};juce::TextEditor* fields[]={&start,&offset,&length,&fadeIn,&fadeOut,&clipGain};for(int i=0;i<6;++i)if(!parse(*fields[i],0,i==5?4.0:172800.0,values[i])){message("Invalid clip setting. Enter non-negative seconds and gain 0–4.");return;}
   c.start=(Frame)std::llround(values[0]*pulse::timelineRate);c.offset=(Frame)std::llround(values[1]*pulse::timelineRate);c.length=(Frame)std::llround(values[2]*pulse::timelineRate);c.fadeIn=(Frame)std::llround(values[3]*pulse::timelineRate);c.fadeOut=(Frame)std::llround(values[4]*pulse::timelineRate);c.gain=(float)values[5];double speed;if(!parse(playRate,.5,2,speed)){message("Playback rate must be 0.5–2.0. Adjust length to fit source.");return;}c.playbackRate=speed;
  }commit(std::move(next));
 }
 void importFiles(){
  if(!e.canEditInserts()){message("Stop audio first.");return;}chooser=std::make_unique<juce::FileChooser>("Import mono or stereo audio files",juce::File{},"*.wav;*.aiff;*.flac;*.mp3");
  juce::Component::SafePointer<TimelineEditor> safe(this);
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::canSelectMultipleItems,[safe](const juce::FileChooser& f){
   if(!safe||f.getResults().isEmpty())return;auto& o=*safe.getComponent();auto next=o.model;Frame cursor=(Frame)std::llround(o.e.transport.getCurrentPosition()*pulse::timelineRate);
   int t=o.hasTrack()?o.selectedTrack:-1;bool separate=f.getResults().size()>1;
   for(auto& file:f.getResults()){std::unique_ptr<juce::AudioFormatReader> r(o.e.formats.createReaderFor(file));if(!r||r->numChannels<1||r->numChannels>2||r->sampleRate<8000||r->sampleRate>384000){o.message("Unsupported file: "+file.getFileName());return;}
    if(t<0||separate){pulse::TimelineTrack track;track.name=file.getFileNameWithoutExtension();next.tracks.push_back(std::move(track));t=(int)next.tracks.size()-1;}
    pulse::AudioClip c;c.file=file;c.start=separate?0:cursor;c.length=pulse::TimelineSession::duration(*r);next.tracks[t].clips.push_back(c);
   }if(o.commit(std::move(next))){o.selectedTrack=t;o.selectedClip=(int)o.model.tracks[t].clips.size()-1;o.syncFields();}
  });
 }
 void exportFile(){
  if(exportTask&&!exportTask->completed){message("Export already running.");return;}if(model.length()<=0||!e.canEditInserts()){message("Stop audio and add clips first.");return;}
  chooser=std::make_unique<juce::FileChooser>("Export arrangement only (no master FX)",juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getNonexistentChildFile("Pulse arrangement",".wav"),"*.wav");
  juce::Component::SafePointer<TimelineEditor> safe(this);
  chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){
   if(!safe||f.getResult()==juce::File{}||!safe->e.canEditInserts())return;juce::String error;auto source=pulse::TimelineSource::create(safe->e.formats,safe->e.offlineArrangement(safe->model),error);   /* Phase 4A: linked tracks export with their channel's fader, pan, mute and solo */
   if(!source){safe->message(error);return;}safe->exportTask=std::make_unique<pulse::TimelineExportTask>(std::move(source),f.getResult().withFileExtension("wav"));safe->exportTask->launchThread();
  });
 }
 void draw(juce::Graphics& g){
  g.fillAll(PulseTheme::bgPrimary);auto area=canvas.getLocalBounds();g.setColour(PulseTheme::header);g.fillRect(0,0,area.getWidth(),rulerHeight);
  auto visible=viewport.getViewArea();double step=pixelsPerSecond>=80?1:pixelsPerSecond>=20?5:15;
  int first=std::max(0,(int)((visible.getX()-labelWidth)/(pixelsPerSecond*step)));
  for(int i=first;;++i){int x=labelWidth+(int)(i*step*pixelsPerSecond);if(x>visible.getRight()+100)break;g.setColour(PulseTheme::border);g.drawVerticalLine(x,0,(float)area.getHeight());g.setColour(PulseTheme::muted);g.setFont(11.f);g.drawText(juce::String(i*step,0)+"s",x+3,0,65,rulerHeight,juce::Justification::centredLeft);}
  for(int t=0;t<(int)model.tracks.size();++t){int y=rulerHeight+t*rowHeight;if(y+rowHeight<visible.getY()||y>visible.getBottom())continue;auto& track=model.tracks[t];
   g.setColour(t==selectedTrack?PulseTheme::active:PulseTheme::panel);g.fillRect(0,y,labelWidth-1,rowHeight-1);g.setColour(PulseTheme::text);g.setFont(13.f);g.drawFittedText(track.name,8,y+5,labelWidth-16,25,juce::Justification::centredLeft,1);g.setColour(PulseTheme::muted);g.setFont(11.f);g.drawText((track.mute?juce::String("MUTED "):juce::String())+(track.solo?"SOLO ":"")+juce::String((int)track.clips.size())+" clips / "+juce::String((int)track.notes.size())+" notes"+(track.takes.empty()?juce::String():" / "+juce::String((int)track.takes.size())+" takes")+(track.autoCrossfade?" / XF":""),8,y+33,labelWidth-16,20,juce::Justification::centredLeft);
   for(int i=0;i<(int)track.clips.size();++i){auto& c=track.clips[i];auto rect=juce::Rectangle<int>(xAt(c.start),y+3,std::max(3,xAt(c.start+c.length)-xAt(c.start)),rowHeight-6);if(!rect.intersects(visible))continue;
    g.setColour(t==selectedTrack&&i==selectedClip?pulse::look::c(0xff277f91):pulse::look::c(0xff24465d));g.fillRoundedRectangle(rect.toFloat(),4);g.setColour(PulseTheme::text);g.drawFittedText(c.file.getFileName(),rect.reduced(4).removeFromTop(18),juce::Justification::centredLeft,1);
    if(drawEditedWave(g,c,rect,visible)){}else
    if(auto wave=std::find_if(waves.begin(),waves.end(),[&](auto& w){return w.file==c.file;});wave!=waves.end()&&wave->thumbnail){auto full=rect.reduced(3).withTrimmedTop(18);auto shown=full.getIntersection(visible);if(!shown.isEmpty()&&full.getWidth()>0){double a=(double)(shown.getX()-full.getX())/full.getWidth(),b=(double)(shown.getRight()-full.getX())/full.getWidth();g.setColour(pulse::look::c(0xff9bd5db));wave->thumbnail->drawChannels(g,shown,(c.offset+a*c.length*c.playbackRate)/pulse::timelineRate,(c.offset+b*c.length*c.playbackRate)/pulse::timelineRate,1.f);}}
    g.setColour(PulseTheme::cyan);if(c.fadeIn>0)g.drawLine((float)rect.getX(),(float)rect.getBottom(),(float)xAt(c.start+c.fadeIn),(float)rect.getY(),1.2f);if(c.fadeOut>0)g.drawLine((float)xAt(c.start+c.length-c.fadeOut),(float)rect.getY(),(float)rect.getRight(),(float)rect.getBottom(),1.2f);
   }for(auto& note:track.notes){auto rect=juce::Rectangle<int>(xAt(note.start),y+5+(127-note.pitch)*(rowHeight-14)/128,std::max(2,xAt(note.start+note.length)-xAt(note.start)),4);if(rect.intersects(visible)){g.setColour(pulse::look::c(0xffbfa0ef));g.fillRect(rect);}}g.setColour(PulseTheme::border);g.drawHorizontalLine(y+rowHeight-1,0,(float)area.getWidth());
  }
  g.setColour(PulseTheme::cyan);g.drawVerticalLine(xAt((Frame)(e.transport.getCurrentPosition()*pulse::timelineRate)),0,(float)area.getHeight());
 }
 void timerCallback()override{if(!isShowing())return;if(bounceTask&&bounceTask->completed){auto error=bounceTask->error;auto f=bounceTask->output;bool cancelled=bounceTask->cancelled;bounceTask.reset();if(!cancelled&&error.isEmpty()&&bounceTrack>=0&&bounceTrack<(int)model.tracks.size()){std::unique_ptr<juce::AudioFormatReader> r(e.formats.createReaderFor(f));if(r){auto next=model;auto& original=next.tracks[bounceTrack];pulse::TimelineTrack t;t.name=original.name+" (instrument bounce)";t.bus=original.bus;t.gain=original.gain;t.pan=original.pan;t.gainAutomation=original.gainAutomation;t.panAutomation=original.panAutomation;t.solo=original.solo;original.mute=true;original.solo=false;pulse::AudioClip c;c.file=f;c.length=pulse::TimelineSession::duration(*r);t.clips.push_back(c);next.tracks.push_back(std::move(t));if(commit(std::move(next)))message("Instrument bounce added. Original MIDI track muted.");else message("WAV rendered; import it manually.");}else message("Rendered file could not be read.");}else message(error.isEmpty()?juce::String("Instrument bounce cancelled."):error);}if(exportTask&&exportTask->completed){message(exportTask->cancelled?juce::String("Export cancelled."):exportTask->error.isEmpty()?juce::String("Arrangement exported (pre-master)."):exportTask->error);exportTask.reset();}bool idle=e.canEditInserts()&&!exportTask&&!bounceTask&&musicDialog==nullptr&&instrumentDialog==nullptr;bounce.setEnabled(idle&&hasTrack()&&!model.tracks[selectedTrack].notes.empty()&&model.tracks[selectedTrack].clips.empty());music.setEnabled(hasTrack()&&(idle||e.transport.isPlaying()));launch.setEnabled(hasClip()&&!exportTask&&!bounceTask&&!e.clipLoop&&musicDialog==nullptr&&instrumentDialog==nullptr&&!e.trackRecorder.active()&&!e.multitrack.active());loopClip.setEnabled(idle&&hasClip());for(auto* b:{&addTrack,&import,&split,&duplicate,&erase,&eraseTrack,&undo,&redo,&apply,&exportWav})b->setEnabled(idle);split.setEnabled(idle&&hasClip());duplicate.setEnabled(idle&&hasClip());erase.setEnabled(idle&&hasClip());eraseTrack.setEnabled(idle&&hasTrack());apply.setEnabled(idle&&hasTrack());undo.setEnabled(idle&&e.editHistory.canUndo());redo.setEnabled(idle&&e.editHistory.canRedo());undo.setTooltip(e.editHistory.undoLabel().isNotEmpty()?"Undo "+e.editHistory.undoLabel():juce::String());redo.setTooltip(e.editHistory.redoLabel().isNotEmpty()?"Redo "+e.editHistory.redoLabel():juce::String());audioEdit.setEnabled(idle&&hasTrack());edits.poll();if(edits.busy())message("Processing: "+e.editJobs().currentLabel()+" "+juce::String(juce::roundToInt(e.editJobs().progress()*100.f))+" % (Audio edit > Cancel stops it)");exportWav.setEnabled(idle&&model.length()>0);canvas.repaint();}

 // ---- Phase 7 audio editing (ED-P7-01): Audio edit menu -> pulse::edit::Commands ----
 pulse::edit::Commands edits{e};
 Frame playheadFrame()const{return (Frame)std::llround(e.transport.getCurrentPosition()*pulse::timelineRate);}
 juce::PopupMenu audioEditMenu()const{
  using namespace pulse::edit;juce::PopupMenu m;const bool clip=hasClip(),track=hasTrack();const bool busy=edits.busy();
  const pulse::AudioClip* c=clip?&model.tracks[(size_t)selectedTrack].clips[(size_t)selectedClip]:nullptr;
  m.addSectionHeader("Clip (non-destructive; originals are never changed)");
  m.addItem(cmdReverse,"Reverse",clip,c&&c->reverse);m.addItem(cmdNormalise,"Normalise to -1 dBFS",clip&&!busy);m.addItem(cmdRemoveSilence,"Remove silence...",clip&&!busy);
  juce::PopupMenu gain;gain.addItem(cmdEnvelopePoint,"Add gain point at playhead...",clip);gain.addItem(cmdClearEnvelope,"Clear gain envelope",clip&&c&&!c->gainEnvelope.empty());m.addSubMenu("Clip gain envelope",gain,clip);
  juce::PopupMenu fades;for(int k=0;k<3;++k)fades.addItem(cmdFadeCurve*100+k,k==0?"Linear":k==1?"Equal power":"S-curve",clip,c&&c->fadeCurve==k);fades.addSeparator();
  fades.addItem(cmdCrossfadeNext,"Crossfade with next clip (100 ms)",clip);fades.addItem(cmdAutoCrossfade,"Automatic crossfades on this track",track,track&&model.tracks[(size_t)selectedTrack].autoCrossfade);m.addSubMenu("Fades and crossfades",fades,track);
  m.addSeparator();m.addSectionHeader("Elastic audio (rendered in the background)");
  m.addItem(cmdTimePitch,"Time & pitch...",clip&&!busy);m.addItem(cmdTempoSync,"Sync to project tempo...",clip&&!busy);
  m.addItem(cmdDetectTransients,"Detect transients",clip&&!busy);m.addItem(cmdSplitTransients,"Split at transients",clip&&c&&!c->transients.empty());m.addItem(cmdQuantise,"Quantise transients to 1/16",clip&&!busy);
  m.addItem(cmdClearProcessing,"Remove processing (back to original)",clip&&c&&c->processing.active());
  m.addSeparator();m.addSectionHeader("Spectral");
  m.addItem(cmdDenoise,"Noise reduction...",clip&&!busy);m.addItem(cmdSpectralCut,"Spectral edit (cut a band)...",clip&&!busy);
  m.addSeparator();m.addSectionHeader("Takes and comping");
  m.addItem(cmdAddTake,"Add recording as take...",track);m.addItem(cmdCycleTakes,"Cycle recording to takes...",track);m.addItem(cmdCompTake,"Comp: use take for range...",track&&!model.tracks[(size_t)selectedTrack].takes.empty());
  m.addSeparator();m.addItem(cmdAudioToMidi,"Audio to MIDI (melody)",clip&&!busy);m.addItem(cmdDrumsToMidi,"Audio to MIDI (drums)",clip&&!busy);
  if(busy){m.addSeparator();m.addItem(999,"Cancel background edit");}
  return m;
 }
 pulse::edit::Request editRequest()const{pulse::edit::Request r;r.track=selectedTrack;r.clip=selectedClip;r.at=playheadFrame();return r;}
 // Opens a small form, then runs the command. `fields` are label/default pairs.
 void askThenRun(int command,const juce::String& title,std::vector<std::pair<juce::String,juce::String>> fields,std::function<bool(pulse::edit::Request&,const juce::StringArray&)> fill){
  auto* w=new juce::AlertWindow(title,"",juce::MessageBoxIconType::NoIcon,this);
  for(auto& f:fields)w->addTextEditor(f.first,f.second,f.first);
  w->addButton("Apply",1,juce::KeyPress(juce::KeyPress::returnKey));w->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<TimelineEditor> safe(this);auto request=editRequest();
  w->enterModalState(true,juce::ModalCallbackFunction::create([safe,w,fields,fill,command,request](int result)mutable{
   if(!safe||result!=1)return;juce::StringArray values;for(auto& f:fields)values.add(w->getTextEditorContents(f.first).trim());
   if(!fill(request,values)){safe->message("Invalid value.");return;}safe->runEdit(command,request);}),true);
 }
 static bool number(const juce::String& s,double lo,double hi,double& v){if(s.isEmpty()||!s.containsOnly("0123456789.-+eE"))return false;v=s.getDoubleValue();return std::isfinite(v)&&v>=lo&&v<=hi;}
 void chooseFileThenRun(int command,std::function<void(pulse::edit::Request&)> more={}){
  chooser=std::make_unique<juce::FileChooser>("Choose the recorded audio",juce::File{},"*.wav;*.aiff;*.flac");juce::Component::SafePointer<TimelineEditor> safe(this);auto request=editRequest();
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,request,command,more](const juce::FileChooser& f)mutable{
   if(!safe||f.getResult()==juce::File{})return;request.file=f.getResult();if(more)more(request);safe->runEdit(command,request);});
 }
public:
 // Runs one Audio edit command (also used by tests). Returns an error or empty (applied or started).
 juce::String runEdit(int command,const pulse::edit::Request& r){auto error=edits.run(command,r);if(error.isEmpty()&&!edits.busy()){model=e.timelineSession();refresh();}return error;}
 pulse::edit::Commands& editCommandsForTest(){return edits;}
 juce::StringArray audioEditMenuForTest()const{juce::StringArray out;auto m=audioEditMenu();for(juce::PopupMenu::MenuItemIterator it(m,true);it.next();){auto& i=it.getItem();if(i.isSeparator||i.isSectionHeader)continue;out.add((i.isEnabled?"":"*")+i.text);}return out;}
 void syncFromEngineForTest(){model=e.timelineSession();refresh();}
 void selectForTest(int track,int clip){selectedTrack=track;selectedClip=clip;refresh();}
private:
 void handleAudioEdit(int id){
  using namespace pulse::edit;if(id<=0)return;
  if(id==999){edits.cancel();message("Background edit cancelled.");return;}
  if(id>=cmdFadeCurve*100){auto r=editRequest();r.value=id-cmdFadeCurve*100;runEdit(cmdFadeCurve,r);return;}
  const double secs=pulse::timelineRate;
  switch(id){
   case cmdTimePitch:{const auto& c=model.tracks[(size_t)selectedTrack].clips[(size_t)selectedClip];
    askThenRun(id,"Time & pitch (elastic, high quality)",{{"Length (% of original)",juce::String(c.processing.stretch*100.0,2)},{"Pitch (semitones)",juce::String(c.processing.pitchSemitones,2)}},
     [](Request& r,const juce::StringArray& v){double a,b;if(!number(v[0],25,400,a)||!number(v[1],-24,24,b))return false;r.processing.stretch=a/100.0;r.processing.pitchSemitones=b;return true;});return;}
   case cmdTempoSync:{const auto& c=model.tracks[(size_t)selectedTrack].clips[(size_t)selectedClip];
    askThenRun(id,"Sync clip to the project tempo map",{{"Source tempo (BPM)",juce::String(c.processing.sourceBpm>0?c.processing.sourceBpm:120.0,2)}},[](Request& r,const juce::StringArray& v){return number(v[0],20,400,r.value);});return;}
   case cmdRemoveSilence:askThenRun(id,"Remove silence",{{"Threshold (dBFS)","-50"},{"Close gaps (0/1)","0"}},[](Request& r,const juce::StringArray& v){double f;if(!number(v[0],-90,-10,r.value)||!number(v[1],0,1,f))return false;r.flag=f>=.5;return true;});return;
   case cmdEnvelopePoint:askThenRun(id,"Clip gain point at the playhead",{{"Level (dB)","0"}},[](Request& r,const juce::StringArray& v){double db;if(!number(v[0],-96,12,db))return false;r.value=juce::Decibels::decibelsToGain(db,-96.0);return true;});return;
   case cmdDenoise:askThenRun(id,"Noise reduction",{{"Reduction (dB)","18"},{"Noise sample from (s, blank = automatic)",""},{"Noise sample length (s)","0.5"}},[this](Request& r,const juce::StringArray& v){double db;if(!number(v[0],1,40,db))return false;r.processing.denoiseDb=(float)db;
     if(v[1].isNotEmpty()){double a,b;if(!number(v[1],0,86400,a)||!number(v[2],.05,600,b))return false;const auto& c=model.tracks[(size_t)r.track].clips[(size_t)r.clip];
      const double src=c.processing.active()?pulse::warpInverse(c.processing,(double)c.offset+(a*pulse::timelineRate-(double)c.start)):(double)c.offset+(a*pulse::timelineRate-(double)c.start)*c.playbackRate;
      r.processing.noiseStart=std::max<Frame>(0,(Frame)std::llround(src));r.processing.noiseLength=(Frame)std::llround(b*pulse::timelineRate);}return true;});return;
   case cmdSpectralCut:{const auto& c=model.tracks[(size_t)selectedTrack].clips[(size_t)selectedClip];
    askThenRun(id,"Spectral edit",{{"From (s, timeline)",juce::String((double)c.start/secs,3)},{"To (s, timeline)",juce::String((double)(c.start+c.length)/secs,3)},{"Low (Hz)","2000"},{"High (Hz)","4000"},{"Gain (dB)","-30"}},
     [this](Request& r,const juce::StringArray& v){double a,b,lo,hi,g;if(!number(v[0],0,86400,a)||!number(v[1],0,86400,b)||!number(v[2],0,24000,lo)||!number(v[3],0,24000,hi)||!number(v[4],-96,12,g)||b<=a||hi<=lo)return false;
      const auto& c=model.tracks[(size_t)r.track].clips[(size_t)r.clip];auto src=[&](double t){const double local=std::clamp(t*pulse::timelineRate-(double)c.start,0.0,(double)c.length);const double played=c.reverse?(double)c.length-local:local;
       return c.processing.active()?pulse::warpInverse(c.processing,(double)c.offset+played):(double)c.offset+played*c.playbackRate;};
      const double s0=std::min(src(a),src(b)),s1=std::max(src(a),src(b));if(s1-s0<1)return false;
      r.processing.cuts.push_back({(Frame)std::llround(s0),(Frame)std::llround(s1-s0),(float)lo,(float)hi,(float)g});return true;});return;}
   case cmdCrossfadeNext:{auto r=editRequest();r.value=4800;r.value2=pulse::fadeEqualPower;runEdit(id,r);return;}
   case cmdAddTake:chooseFileThenRun(id);return;
   case cmdCycleTakes:{TimelineEditor* self=this;askThenRun(id,"Cycle recording to takes (choose the file next)",{{"Loop start (s)","0"},{"Loop length (s)","8"},{"Recording started at (s)","0"}},[self](Request& r,const juce::StringArray& v){double a,b,c0;
     if(!number(v[0],0,86400,a)||!number(v[1],.1,3600,b)||!number(v[2],0,86400,c0)||c0>a)return false;const auto from=(Frame)std::llround(a*pulse::timelineRate),to=from+(Frame)std::llround(b*pulse::timelineRate),at=(Frame)std::llround(c0*pulse::timelineRate);
     juce::Component::SafePointer<TimelineEditor> safe(self);juce::MessageManager::callAsync([safe,from,to,at]{if(safe)safe->chooseFileThenRun(cmdCycleTakes,[from,to,at](Request& q){q.from=from;q.to=to;q.at=at;});});return false;});return;}
   case cmdCompTake:{auto& t=model.tracks[(size_t)selectedTrack];const double at=e.transport.getCurrentPosition();
    askThenRun(id,"Comp: play a take in a range",{{"Take (1-"+juce::String((int)t.takes.size())+")","1"},{"From (s)",juce::String(at,3)},{"To (s)",juce::String(at+2.0,3)}},[](Request& r,const juce::StringArray& v){double k,a,b;
     if(!number(v[0],1,pulse::maxTakes,k)||!number(v[1],0,86400,a)||!number(v[2],0,86400,b)||b<=a)return false;r.take=(int)k-1;r.from=(Frame)std::llround(a*pulse::timelineRate);r.to=(Frame)std::llround(b*pulse::timelineRate);return true;});return;}
   default:runEdit(id,editRequest());return;
  }
 }
public:
 explicit TimelineEditor(Engine& engine):e(engine),model(e.timelineSession()){
  for(auto* b:{&addTrack,&import,&split,&duplicate,&erase,&eraseTrack,&undo,&redo,&play,&stop,&exportWav,&apply,&music,&launch,&bounce,&loopClip,&audioEdit})addAndMakeVisible(*b);
  edits.onMessage=[this](const juce::String& m){message(m);};edits.onCommitted=[this]{model=e.timelineSession();refresh();};
  audioEdit.onClick=[this]{juce::Component::SafePointer<TimelineEditor> safe(this);audioEditMenu().showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&audioEdit),[safe](int id){if(safe)safe->handleAudioEdit(id);});};
  for(auto* c:std::array<juce::Component*,6>{&status,&trackLabel,&clipLabel,&zoom,&mute,&solo})addAndMakeVisible(c);
  juce::TextEditor* fields[]={&name,&gain,&pan,&start,&offset,&length,&fadeIn,&fadeOut,&clipGain,&playRate};const char* labels[]={"Track name","Gain (linear)","Pan (-1..1)","Start (s)","Source in (s)","Length (s)","Fade in (s)","Fade out (s)","Clip gain","Playback rate"};
  for(int i=0;i<10;++i){addAndMakeVisible(*fields[i]);fieldLabels[i].setText(labels[i],juce::dontSendNotification);addAndMakeVisible(fieldLabels[i]);}
  addAndMakeVisible(destination);destination.addItem("Direct master",1);for(int b=0;b<B;++b)destination.addItem("Bus "+juce::String(b+1),b+2);destination.setSelectedId(1,juce::dontSendNotification);viewport.setViewedComponent(&canvas,false);addAndMakeVisible(viewport);
  zoom.setRange(5,240,1);zoom.setValue(pixelsPerSecond);zoom.setTextBoxStyle(juce::Slider::TextBoxRight,false,58,20);zoom.setTextValueSuffix(" px/s");zoom.onValueChange=[this]{pixelsPerSecond=zoom.getValue();resizeCanvas();};
  addTrack.onClick=[this]{auto next=model;pulse::TimelineTrack t;t.name="Audio "+juce::String((int)next.tracks.size()+1);next.tracks.push_back(std::move(t));if(commit(std::move(next))){selectedTrack=(int)model.tracks.size()-1;selectedClip=-1;syncFields();}};
  import.onClick=[this]{importFiles();};split.onClick=[this]{auto next=model;auto at=(Frame)std::llround(e.transport.getCurrentPosition()*pulse::timelineRate);if(next.split(selectedTrack,selectedClip,at))commit(std::move(next));else message("Place playhead inside the selected clip.");};
  duplicate.onClick=[this]{if(!hasClip())return;auto next=model;auto& v=next.tracks[selectedTrack].clips;auto c=v[selectedClip];c.start+=c.length;v.push_back(c);if(commit(std::move(next))){selectedClip=(int)model.tracks[selectedTrack].clips.size()-1;syncFields();}};
  erase.onClick=[this]{if(!hasClip())return;auto next=model;auto& v=next.tracks[selectedTrack].clips;v.erase(v.begin()+selectedClip);commit(std::move(next));};
  eraseTrack.onClick=[this]{if(!hasTrack())return;auto next=model;next.tracks.erase(next.tracks.begin()+selectedTrack);commit(std::move(next));};
  undo.onClick=[this]{history(true);};redo.onClick=[this]{history(false);};apply.onClick=[this]{applyFields();};
  play.onClick=[this]{auto* d=e.devices.getCurrentAudioDevice();if(!d||!d->isPlaying()){message("Connect an audio device for playback; offline export does not need hardware.");return;}if(!e.timeline){if(!commit(model,false))return;}e.transport.start();};stop.onClick=[this]{if(e.clipLoop)e.stopClipLoop();else e.transport.stop();};
  bounce.onClick=[this]{if(!hasTrack()||!e.canEditInserts()||bounceTask||instrumentDialog!=nullptr||model.tracks[selectedTrack].notes.empty()||!model.tracks[selectedTrack].clips.empty())return;int index=selectedTrack;juce::Component::SafePointer<TimelineEditor> safe(this);juce::DialogWindow::LaunchOptions o;o.content.setOwned(new PluginBrowser(e,[safe,index](const juce::PluginDescription& desc){if(!safe||!safe->e.canEditInserts())return;if(safe->instrumentDialog!=nullptr)safe->instrumentDialog->exitModalState(0);safe->chooser=std::make_unique<juce::FileChooser>("Save isolated instrument bounce",juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getNonexistentChildFile("Pulse instrument",".wav"),"*.wav");safe->chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,index,desc](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File{}||!safe->e.canEditInserts()||index<0||index>=(int)safe->model.tracks.size())return;auto output=f.getResult().withFileExtension("wav");if(output.exists()){safe->message("Select a new WAV file.");return;}safe->bounceTrack=index;safe->bounceTask=std::make_unique<pulse::InstrumentBounceTask>(desc,safe->model.tracks[index].notes,output);safe->bounceTask->launchThread();});},true));o.dialogTitle="Select instrument to render";o.dialogBackgroundColour=PulseTheme::panel;instrumentDialog=o.launchAsync();};
  loopClip.onClick=[this]{if(!hasClip()||!e.canEditInserts())return;auto* d=e.devices.getCurrentAudioDevice();if(!d||!d->isPlaying()){message("Connect audio first.");return;}if(!e.timeline&&!commit(model,false))return;auto error=e.startClipLoop(selectedTrack,selectedClip);message(error.isEmpty()?juce::String("Looping selected clip alone. Stop to return to arrangement."):error);};
  launch.onClick=[this]{if(!hasClip()||e.trackRecorder.active()||e.multitrack.active())return;auto* d=e.devices.getCurrentAudioDevice();if(!d||!d->isPlaying()){message("Connect audio first.");return;}if(!e.timeline&&!commit(model,false))return;e.transport.setPosition((double)model.tracks[selectedTrack].clips[selectedClip].start/pulse::timelineRate);e.transport.start();message("Launched arrangement from selected clip start (all tracks).");};
  music.onClick=[this]{if(!hasTrack()||!(e.canEditInserts()||e.transport.isPlaying())||musicDialog!=nullptr)return;int index=selectedTrack;juce::Component::SafePointer<TimelineEditor> safe(this);juce::DialogWindow::LaunchOptions o;auto* panel=new MusicPanel(model.tracks[index],[safe,index](const pulse::TimelineTrack& t){if(!safe||index<0||index>=(int)safe->model.tracks.size())return false;return safe->applyMusic(index,t);},[safe]{return safe?safe->e.transport.getCurrentPosition():0.0;});
   {std::vector<pulse::MidiNote> ghosts;for(int k=0;k<(int)model.tracks.size();++k)if(k!=index)ghosts.insert(ghosts.end(),model.tracks[(size_t)k].notes.begin(),model.tracks[(size_t)k].notes.end());if(ghosts.size()>20000)ghosts.resize(20000);panel->setGhostNotes(std::move(ghosts));}   /* Phase 8 ghost notes */
   o.content.setOwned(panel);o.dialogTitle="MIDI and automation";o.dialogBackgroundColour=PulseTheme::panel;o.resizable=true;musicDialog=o.launchAsync();};
  exportWav.onClick=[this]{exportFile();};setSize(1120,700);refresh();message("Select clips; drag to move, edit fields and Apply. Multiple-file import creates aligned tracks.");startTimerHz(10);
 }
 void shutdown(){stopTimer();chooser.reset();exportTask.reset();bounceTask.reset();if(instrumentDialog!=nullptr){if(auto* b=dynamic_cast<PluginBrowser*>(instrumentDialog->getContentComponent()))b->shutdown();instrumentDialog->exitModalState(0);instrumentDialog=nullptr;}if(musicDialog!=nullptr){musicDialog->exitModalState(0);musicDialog=nullptr;}}
 ~TimelineEditor()override{shutdown();viewport.setViewedComponent(nullptr,false);}
 void resized()override{
  auto r=getLocalBounds().reduced(8);auto row=r.removeFromTop(32);int n=7;for(auto* b:{&addTrack,&import,&split,&duplicate,&erase,&eraseTrack,&exportWav})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));
  row=r.removeFromTop(30);for(auto* b:{&undo,&redo,&play,&stop,&music,&launch,&loopClip,&audioEdit})b->setBounds(row.removeFromLeft(b==&music?140:b==&launch?88:b==&loopClip||b==&audioEdit?80:60).reduced(2));zoom.setBounds(row.removeFromRight(190));status.setBounds(r.removeFromBottom(28));auto inspector=r.removeFromRight(std::min(260,r.getWidth()/3));trackLabel.setBounds(inspector.removeFromTop(25));destination.setBounds(inspector.removeFromTop(26).reduced(2));bounce.setBounds(inspector.removeFromTop(28).reduced(2));juce::TextEditor* fields[]={&name,&gain,&pan,&start,&offset,&length,&fadeIn,&fadeOut,&clipGain,&playRate};
  for(int i=0;i<10;++i){if(i==3){auto toggles=inspector.removeFromTop(26);mute.setBounds(toggles.removeFromLeft(toggles.getWidth()/2));solo.setBounds(toggles);clipLabel.setBounds(inspector.removeFromTop(26));}auto line=inspector.removeFromTop(29);fieldLabels[i].setBounds(line.removeFromLeft(100));fields[i]->setBounds(line.reduced(2));}apply.setBounds(inspector.removeFromTop(30).reduced(2));viewport.setBounds(r.reduced(2));resizeCanvas();
 }
};
