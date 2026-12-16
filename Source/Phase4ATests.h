// Phase 4A regression groups (docs/PHASE4A_TRACKS.md): unified Mixer and Arrangement production tracks.
// Included inside class Main (Main.cpp), because the groups drive the real Mixer strips, the Arrangement page and the
// engine together. Each group runs in its own preview window (Main(false)) and turns production sync on itself; the
// 147 earlier groups never turn it on, so they run exactly as before.
 bool p4aFail(int line){return pulse::testFailure("Phase4ATests.h",line);}
 // n Main channels named CH 1..n with no input, an empty arrangement, production sync on and reconciled.
 bool p4aSetup(int n){
  {const ScopedValueSetter<bool> busy(productionBusy,true);
   rackPanel.closeEditor();chosenStrip=nullptr;
   while(e.channelCount()>0){const int i=e.channelCount()-1;if(i<strips.size())strips.remove(i,true);if(!e.removeChannel(i))return false;}
   strips.clear();
   if(n>0&&!e.addChannels(std::vector<int>((size_t)n,-1)))return false;
   for(int i=0;i<n;++i){appendStrip(i);strips[i]->name.setText("CH "+String(i+1),dontSendNotification);}
   if(e.setTimeline({},0).isNotEmpty())return false;e.editHistory.clear();topologyChanged();}
  enableProductionTracks();syncTracks();
  return p4aAligned();}
 // Every Main channel has exactly one linked track, in Mixer order, with the channel's name and colour.
 bool p4aAligned(){
  if(!e.timeline||strips.size()!=e.channelCount())return false;
  std::vector<std::uint32_t> order;std::set<std::uint32_t> seen;
  for(const auto& t:e.timeline->session().tracks)if(t.linked()){
   if(!seen.insert(t.channelUid).second)return false;order.push_back(t.channelUid);
   const int c=e.channelIndexOf(t.channelUid);if(c<0)return false;
   const auto name=strips[c]->name.getText().trim();if(name.isNotEmpty()&&t.name!=name.substring(0,64))return false;
   if(t.colour!=getChannelColour(e.ch[c]).getARGB())return false;}
  if((int)order.size()!=e.channelCount())return false;
  for(int i=0;i<e.channelCount();++i)if(order[(size_t)i]!=e.ch[i].uid)return false;
  return true;}
 int p4aTrackOf(std::uint32_t uid){return e.timeline?pulse::ptrack::trackOf(e.timeline->session(),uid):-1;}
 const pulse::TimelineTrack* p4aTrack(std::uint32_t uid){const int t=p4aTrackOf(uid);return t>=0?&e.timeline->session().tracks[(size_t)t]:nullptr;}
 // A stereo 48 kHz WAV: an impulse of `value` at `at` (at < 0: a 440 Hz sine of amplitude `value`; value 0: silence).
 File p4aWav(const String& name,float value,int frames,int at){
  auto f=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-p4a-"+name+".wav");f.deleteFile();
  WavAudioFormat wav;std::unique_ptr<OutputStream> os(f.createOutputStream());if(!os)return {};
  std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(),48000,2,24,{},0));if(!w)return {};os.release();
  AudioBuffer<float> b(2,frames);b.clear();
  if(at>=0&&at<frames){b.setSample(0,at,value);b.setSample(1,at,value);}
  else if(at<0&&value!=0.f)for(int i=0;i<frames;++i){const float v=value*std::sin(2.f*MathConstants<float>::pi*440.f*(float)i/48000.f);b.setSample(0,i,v);b.setSample(1,i,v);}
  w->writeFromAudioSampleBuffer(b,0,frames);return f;}
 // Places `file` on the track linked to `uid` (a production edit: arrangement replaced, transport stopped).
 bool p4aClip(std::uint32_t uid,const File& file,int frames){
  auto s=e.timelineSession();const int t=pulse::ptrack::trackOf(s,uid);if(t<0)return false;
  pulse::AudioClip c;c.file=file;c.start=0;c.length=frames;s.tracks[(size_t)t].clips.push_back(c);
  const ScopedValueSetter<bool> busy(productionBusy,true);return e.setTimeline(std::move(s),0).isEmpty();}
 // Plays the arrangement from 0 through the engine callback (synthetic 2-in / 2-out device, 256-sample blocks) and
 // returns the left Main output. `input` (optional) feeds input 1. `during(block)` runs between blocks.
 AudioBuffer<float> p4aRender(int samples,bool live,const std::function<void(int)>& during={},const std::function<float(int)>& input={},double* worstMs=nullptr,long* allocations=nullptr,double* meanMs=nullptr){
  constexpr int block=256;AudioBuffer<float> all(1,samples);all.clear();
  pulse::bench::SyntheticDevice device(48000,block,2,2);e.audioDeviceAboutToStart(&device);e.enabled=live;
  std::vector<float> in0(block),zero(block),l(block),r(block);const float* ins[2]{in0.data(),zero.data()};float* outs[2]{l.data(),r.data()};
  if(e.timeline&&e.timeline->getTotalLength()>0){e.transport.setPosition(0);Thread::sleep(300);e.transport.start();}   // read-ahead filled: sample-exact timing
  int written=0,sample=0,calls=0;double worst=0,total=0;long allocs=0;
  for(int k=0;k<40000&&written<samples;++k){
   for(int i=0;i<block;++i)in0[(size_t)i]=input?input(sample+i):0.f;
   const double p=e.transport.getCurrentPosition();const auto t0=Time::getHighResolutionTicks();
   if(allocations&&k>8){pulse::allocprobe::Scope scope;e.audioDeviceIOCallbackWithContext(ins,2,outs,2,block,{});allocs+=scope.count();}
   else e.audioDeviceIOCallbackWithContext(ins,2,outs,2,block,{});
   {const double ms=Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks()-t0)*1000.0;worst=std::max(worst,ms);total+=ms;++calls;}
   if(e.transport.isPlaying()&&e.transport.getCurrentPosition()==p){Thread::sleep(2);continue;}   // read-ahead catching up
   const int n=std::min(block,samples-written);all.copyFrom(0,written,l.data(),n);written+=n;sample+=block;
   if(during)during(written/block);}
  e.transport.stop();e.audioDeviceStopped();e.enabled=false;
  if(worstMs)*worstMs=worst;if(allocations)*allocations=allocs;if(meanMs)*meanMs=calls?total/calls:0.0;
  return all;}
 static std::pair<int,float> p4aPeak(const AudioBuffer<float>& b){int at=-1;float v=0;for(int i=0;i<b.getNumSamples();++i)if(std::abs(b.getSample(0,i))>v){v=std::abs(b.getSample(0,i));at=i;}return {at,v};}

 // 1. Main-to-Arrangement creation, and the original issue: 28 Main channels show 28 Arrangement tracks.
 bool testP4AMainToArrangement(){
  if(!p4aSetup(28))return p4aFail(__LINE__);
  if(e.timeline->session().tracks.size()!=28||timelineArrangement.trackCountForTest()!=28)return p4aFail(__LINE__);
  for(int i=0;i<28;++i)if(timelineArrangement.trackKindForTest(i)!="Empty")return p4aFail(__LINE__);   // empty tracks are shown
  pulse::testLogLine("28 Main channels -> "+String(timelineArrangement.trackCountForTest())+" Arrangement tracks, all linked by channel uid");
  // Mixer "Insert audio channel": the track appears, in Mixer order, as one undo step.
  addTrack.onClick();if(e.channelCount()!=29||!p4aAligned()||e.timeline->session().tracks.size()!=29)return p4aFail(__LINE__);
  if(e.editHistory.undoLabel()!="Add channel")return p4aFail(__LINE__);
  // Create channels from hardware inputs and Duplicate channel settings add tracks too.
  duplicateSettings(*strips[3]);if(e.channelCount()!=30||!p4aAligned()||e.timeline->session().tracks.back().name!="CH 4 Copy")return p4aFail(__LINE__);
  // Repeated syncs change nothing (no duplicates).
  for(int k=0;k<3;++k)if(syncTracks().changed())return p4aFail(__LINE__);
  return p4aAligned()||p4aFail(__LINE__);}

 // 2. Arrangement-to-Main creation: Insert audio / MIDI track creates the Mixer channel at the same position.
 bool testP4AArrangementToMain(){
  if(!p4aSetup(4))return p4aFail(__LINE__);auto& a=timelineArrangement;
  if(!a.perform(14,1,-1,0))return p4aFail(__LINE__);   // ctxInsertAudio after track 2
  if(e.channelCount()!=5||!p4aAligned()||e.timeline->session().tracks[2].name!="Audio 5"||strips[2]->name.getText()!="Audio 5")return p4aFail(__LINE__);
  const auto audioUid=e.ch[2].uid;
  if(!a.perform(100+1,4,-1,0))return p4aFail(__LINE__);   // ctxInsertMidi, built-in Electric keys voice, at the end
  if(e.channelCount()!=6||!p4aAligned()||e.timeline->session().tracks[5].instrument!=1||e.ch[5].source.load()!=-1)return p4aFail(__LINE__);
  // Undo removes the channel with its track; redo brings it back with the same identity.
  if(!a.perform(16,-1,-1,0)||e.channelCount()!=5||!p4aAligned())return p4aFail(__LINE__);
  if(!a.perform(16,-1,-1,0)||e.channelCount()!=4||e.channelIndexOf(audioUid)>=0||!p4aAligned())return p4aFail(__LINE__);
  if(!a.perform(17,-1,-1,0)||e.channelCount()!=5||e.channelIndexOf(audioUid)!=2||!p4aAligned()||strips[2]->name.getText()!="Audio 5")return p4aFail(__LINE__);
  // A legacy Arrangement-only track gets its channel on request ("Create Mixer channel for this track").
  {auto s=e.timelineSession();pulse::TimelineTrack t;t.name="Old Pad";t.gain=.5f;t.pan=-.25f;s.tracks.insert(s.tracks.begin()+1,t);const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(s,0).isNotEmpty())return p4aFail(__LINE__);}
  syncTracks();if(e.channelCount()!=5||e.timeline->session().tracks.size()!=6||e.timeline->session().tracks[1].linked())return p4aFail(__LINE__);
  if(!a.contextMenuLabels(1,-1,true).contains("Create Mixer channel for this track"))return p4aFail(__LINE__);
  if(!a.perform(203,1,-1,0)||e.channelCount()!=6||!p4aAligned())return p4aFail(__LINE__);
  {const int c=e.channelIndexOf(e.timeline->session().tracks[1].channelUid);if(c!=1||strips[1]->name.getText()!="Old Pad"||std::abs(e.ch[1].gain.load()-.5f)>.01f||std::abs(e.ch[1].pan.load()+.25f)>.01f)return p4aFail(__LINE__);}
  return true;}

 // 3. Instrument track creation without duplication: one MIDI track and one audio Mixer path per instrument slot.
 bool testP4AInstrumentTracks(){
  if(!p4aSetup(3))return p4aFail(__LINE__);auto& a=timelineArrangement;
  const int voice=pulse::liveInstrumentVoice+2;
  if(!a.perform(100+voice,2,-1,0))return p4aFail(__LINE__);
  if(e.channelCount()!=4||!p4aAligned())return p4aFail(__LINE__);
  const int c=instrumentChannelOf(2);if(c!=3||e.ch[c].rightSource.load()!=pulse::LiveInstrument::inputFor(2)+1)return p4aFail(__LINE__);
  if(e.timeline->session().tracks[3].instrument!=voice||!e.timeline->session().tracks[3].linked())return p4aFail(__LINE__);
  // Again: the instrument already has its channel, so the new MIDI track layers on it without a second channel.
  if(!a.perform(100+voice,3,-1,0)||e.channelCount()!=4||e.timeline->session().tracks.size()!=5||e.timeline->session().tracks[4].linked())return p4aFail(__LINE__);
  // Mixer "Mixer channel" for the same instrument: still one channel (PH12-05), and syncs add no track.
  if(createInstrumentChannel(2).isEmpty()||e.channelCount()!=4)return p4aFail(__LINE__);
  for(int k=0;k<2;++k)syncTracks();
  int linkedToSlot=0;for(auto& t:e.timeline->session().tracks)if(t.channelUid==e.ch[c].uid)++linkedToSlot;
  if(linkedToSlot!=1||!p4aAligned())return p4aFail(__LINE__);
  // A Mixer channel playing instrument 1 (from the Instruments page path) gets a MIDI track for that instrument.
  {const ScopedValueSetter<bool> busy(productionBusy,true);if(!e.addChannel())return p4aFail(__LINE__);auto& x=e.ch[e.channelCount()-1];x.source=pulse::LiveInstrument::inputFor(0);x.rightSource=pulse::LiveInstrument::inputFor(0)+1;appendStrip(e.channelCount()-1);}
  topologyChanged();if(!p4aAligned()||!p4aTrack(e.ch[e.channelCount()-1].uid)||p4aTrack(e.ch[e.channelCount()-1].uid)->instrument!=pulse::liveInstrumentVoice)return p4aFail(__LINE__);
  // Instrument tracks keep playing through their channel: the timeline gives the slot a neutral mix.
  const auto mix=e.instrumentMixes();if(mix[2].mute||std::abs(mix[2].gain-1.f)>1e-6f||mix[0].mute)return p4aFail(__LINE__);
  return true;}

 // 4. Name and colour sync in both directions.
 bool testP4ANameColour(){
  if(!p4aSetup(4))return p4aFail(__LINE__);auto& a=timelineArrangement;
  strips[1]->name.setText("Lead Vox",sendNotificationSync);productionCheck=99;productionTick();
  if(e.timeline->session().tracks[1].name!="Lead Vox")return p4aFail(__LINE__);
  if(!a.setTrackName(2,"Bass DI")||strips[2]->name.getText()!="Bass DI"||e.timeline->session().tracks[2].name!="Bass DI")return p4aFail(__LINE__);
  // Mixer colour menu -> track colour; Arrangement colour menu -> channel colour.
  applyTrackColour(e.ch[0],12000+5,12000);productionCheck=99;productionTick();
  if(e.timeline->session().tracks[0].colour!=pulse::channelPalette[4]||a.mixerTrackColour(0).getARGB()!=pulse::channelPalette[4])return p4aFail(__LINE__);
  if(!a.perform(220+7,3,-1,0)||e.ch[3].automaticColour.load()||e.ch[3].customColour.load()!=pulse::channelPalette[6])return p4aFail(__LINE__);
  if(e.timeline->session().tracks[3].colour!=pulse::channelPalette[6]||!p4aAligned())return p4aFail(__LINE__);
  // Names never pair tracks: two channels with one name keep two tracks.
  strips[0]->name.setText("Bass DI",sendNotificationSync);productionCheck=99;productionTick();
  if(e.timeline->session().tracks[0].channelUid==e.timeline->session().tracks[2].channelUid||!p4aAligned())return p4aFail(__LINE__);
  return true;}

 // 5. Stable identity after reordering, from either view.
 bool testP4AReorderIdentity(){
  if(!p4aSetup(5))return p4aFail(__LINE__);auto& a=timelineArrangement;
  std::vector<std::uint32_t> uids;std::vector<pulse::InsertRack*> racks;for(int i=0;i<5;++i){uids.push_back(e.ch[i].uid);racks.push_back(&e.channelInserts[i]);}
  e.ch[0].gain=.7f;e.ch[0].source=1;
  if(!moveMixerChannel(0,1)||e.ch[1].uid!=uids[0]||e.ch[0].uid!=uids[1]||&e.channelInserts[1]!=racks[0]||!p4aAligned())return p4aFail(__LINE__);
  if(strips[1]->name.getText()!="CH 1"||std::abs(e.ch[1].gain.load()-.7f)>1e-6f||e.ch[1].source.load()!=1)return p4aFail(__LINE__);
  if(e.editHistory.undoLabel()!="Move channel")return p4aFail(__LINE__);
  // Arrangement Move track down: the channel follows.
  if(!a.perform(202,2,-1,0)||e.ch[3].uid!=uids[2]||e.ch[2].uid!=uids[3]||!p4aAligned())return p4aFail(__LINE__);
  // Undo both: the original order comes back in both views.
  if(!a.perform(16,-1,-1,0)||!a.perform(16,-1,-1,0)||!p4aAligned())return p4aFail(__LINE__);
  for(int i=0;i<5;++i)if(e.ch[i].uid!=uids[(size_t)i]||&e.channelInserts[i]!=racks[(size_t)i])return p4aFail(__LINE__);
  // An Arrangement-only track between linked tracks keeps its place when channels move.
  {auto s=e.timelineSession();pulse::TimelineTrack t;t.name="Legacy";s.tracks.insert(s.tracks.begin()+2,t);const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(s,0).isNotEmpty())return p4aFail(__LINE__);}
  if(!moveMixerChannel(4,-1)||e.timeline->session().tracks[2].name!="Legacy"||!p4aAligned())return p4aFail(__LINE__);
  return true;}

 // 6. Record arm: one state, shown and changed in both views, under the strip's own guard.
 bool testP4AArmSync(){
  if(!p4aSetup(3))return p4aFail(__LINE__);auto& a=timelineArrangement;a.setBounds(0,0,1100,600);
  if(a.armButtonForTest(1)!=0)return p4aFail(__LINE__);
  if(!a.pressArmForTest(1)||!e.ch[1].recordArm.load()||!strips[1]->arm.getToggleState()||a.armButtonForTest(1)!=1)return p4aFail(__LINE__);
  strips[2]->arm.setToggleState(true,sendNotificationSync);if(!e.ch[2].recordArm.load()||a.armButtonForTest(2)!=1)return p4aFail(__LINE__);
  if(!a.perform(200,2,-1,0)||e.ch[2].recordArm.load())return p4aFail(__LINE__);   // menu "Arm recording"
  // Not while the arrangement plays (the strip's canArm guard).
  const auto clip=p4aWav("arm",0.f,48000,-1);if(!p4aClip(e.ch[0].uid,clip,48000))return p4aFail(__LINE__);
  e.transport.setPosition(0);e.transport.start();const bool refused=!setChannelArm(e.ch[0].uid,true)&&!e.ch[0].recordArm.load();e.transport.stop();
  if(!refused)return p4aFail(__LINE__);
  // An Arrangement-only track has no arm control.
  {auto s=e.timelineSession();s.tracks.push_back({});const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(s,0).isNotEmpty())return p4aFail(__LINE__);}
  const int unlinkedArm=a.armButtonForTest(3);const auto unlinkedMenu=a.contextMenuLabels(3,-1,true);
  if(unlinkedArm!=-1||unlinkedMenu.contains("Arm recording")){pulse::testLogLine("arm sync: Arrangement-only track arm "+String(unlinkedArm)+", tracks "+String(a.trackCountForTest())+", menu "+unlinkedMenu.joinIntoString("|"));return p4aFail(__LINE__);}
  return true;}

 // 7. Fader, pan, mute and solo: one value, the Main channel's, from either view.
 bool testP4AMixConsistency(){
  if(!p4aSetup(3))return p4aFail(__LINE__);auto& a=timelineArrangement;a.setBounds(0,0,1100,600);
  const auto clip=p4aWav("mix",0.f,48000,-1);if(!p4aClip(e.ch[1].uid,clip,48000))return p4aFail(__LINE__);
  if(!a.updateTrackMix(e.timeline.get(),1,[](pulse::TimelineTrackMix& m){m.gain=.5f;m.pan=.3f;}))return p4aFail(__LINE__);
  if(std::abs(e.ch[1].gain.load()-.5f)>1e-3f||std::abs(e.ch[1].pan.load()-.3f)>1e-3f)return p4aFail(__LINE__);
  if(std::abs(strips[1]->gain.getValue()-Decibels::gainToDecibels(.5f))>.02||std::abs(strips[1]->pan.getValue()-.3)>1e-3)return p4aFail(__LINE__);
  const auto own=e.timeline->trackMix(1);if(own.gain!=1.f||own.pan!=0.f||own.mute||own.solo)return p4aFail(__LINE__);   // the track keeps a neutral mix
  strips[1]->gain.setValue(-12.0,sendNotificationSync);if(std::abs(a.displayMix(1).gain-Decibels::decibelsToGain(-12.f))>1e-3f)return p4aFail(__LINE__);
  // Mute and solo from the track header, while the arrangement plays (no edit lock).
  e.transport.setPosition(0);e.transport.start();
  if(!a.pressMuteForTest(1,true)||!e.ch[1].mute.load()||!strips[1]->mute.getToggleState()||e.timeline->trackMix(1).mute)return p4aFail(__LINE__);
  if(!a.pressMuteForTest(1,false)||!e.ch[1].solo.load()||!strips[1]->solo.getToggleState()||e.timeline->trackMix(1).solo)return p4aFail(__LINE__);
  e.transport.stop();
  strips[1]->mute.setToggleState(false,sendNotificationSync);strips[1]->solo.setToggleState(false,sendNotificationSync);
  if(a.displayMix(1).mute||a.displayMix(1).solo||e.ch[1].mute.load())return p4aFail(__LINE__);
  // The Arrangement mixer strip shows the channel's fader and its inserts, not a second set.
  arrangementMix.refresh();if(std::abs(a.displayMix(1).gain-e.ch[1].gain.load())>1e-6f)return p4aFail(__LINE__);
  return true;}

 // 8. Plugin and automation association: channel inserts stay on the channel, clips and automation on the track.
 bool testP4APluginAutomation(){
  if(!p4aSetup(3))return p4aFail(__LINE__);
  const auto uid=e.ch[0].uid;e.channelInserts[0].slots[0].plugin=std::make_unique<pulse::TestDelayEffect>(8);e.channelInserts[0].prepare(48000,256);
  const auto clip=p4aWav("auto",0.f,48000,-1);if(!p4aClip(uid,clip,48000))return p4aFail(__LINE__);
  {auto s=e.timelineSession();auto& t=s.tracks[(size_t)pulse::ptrack::trackOf(s,uid)];t.gainAutomation={{0,1.f},{24000,.5f}};const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(s,0).isNotEmpty())return p4aFail(__LINE__);}
  if(!moveMixerChannel(0,1)||!moveMixerChannel(1,1))return p4aFail(__LINE__);
  const int c=e.channelIndexOf(uid);if(c!=2||!e.channelInserts[c].slots[0].plugin||e.channelInserts[0].slots[0].plugin)return p4aFail(__LINE__);
  const auto* t=p4aTrack(uid);if(!t||t->clips.size()!=1||t->gainAutomation.size()!=2||p4aTrackOf(uid)!=2)return p4aFail(__LINE__);
  // The Arrangement mixer opens the channel's rack for a linked track.
  if(timelineArrangement.channelOf(2)!=2)return p4aFail(__LINE__);
  // A linked track cannot carry its own plugins (they would process twice): the arrangement is refused, nothing lost.
  {auto s=e.timelineSession();auto& x=s.tracks[2];x.inserts=std::make_shared<pulse::InsertRack>();x.inserts->slots[0].plugin=std::make_unique<pulse::TestDelayEffect>(4);
   if(!e.setTimeline(s,0).contains("belongs to a Mixer channel"))return p4aFail(__LINE__);}
  if(!p4aTrack(uid)||p4aTrack(uid)->clips.size()!=1)return p4aFail(__LINE__);
  e.channelInserts[c].slots[0].plugin.reset();
  return p4aAligned()||p4aFail(__LINE__);}

 // 9. Deletion and undo: deleting never silently deletes source audio; Undo restores channel and track.
 bool testP4ADeleteUndo(){
  if(!p4aSetup(4))return p4aFail(__LINE__);auto& a=timelineArrangement;
  const auto clip=p4aWav("delete",.25f,48000,4800);const auto uid=e.ch[1].uid;if(!p4aClip(uid,clip,48000))return p4aFail(__LINE__);
  strips[1]->name.setText("Snare",sendNotificationSync);syncTracks();e.ch[1].gain=.4f;strips[1]->gain.setValue(Decibels::gainToDecibels(.4f),sendNotificationSync);e.ch[1].source=1;e.editHistory.clear();
  // Arrangement "Delete track": the track and its channel go; the file stays.
  if(!a.perform(13,1,-1,0)||e.channelCount()!=3||e.channelIndexOf(uid)>=0||p4aTrackOf(uid)>=0||!clip.existsAsFile()||!p4aAligned())return p4aFail(__LINE__);
  if(!a.perform(16,-1,-1,0))return p4aFail(__LINE__);
  {const int c=e.channelIndexOf(uid);const auto* t=p4aTrack(uid);
   if(c!=1||!t||t->clips.size()!=1||strips[1]->name.getText()!="Snare"||std::abs(e.ch[1].gain.load()-.4f)>.01f||e.ch[1].source.load()!=1||e.ch[1].recordArm.load()||!p4aAligned())return p4aFail(__LINE__);}
  if(!a.perform(17,-1,-1,0)||e.channelIndexOf(uid)>=0||!p4aAligned())return p4aFail(__LINE__);
  if(!a.perform(16,-1,-1,0)||e.channelIndexOf(uid)!=1||!p4aAligned())return p4aFail(__LINE__);
  // Mixer delete of a channel whose track has clips: the track stays, Arrangement-only, with its clips.
  deleteMixerChannel(1);
  {int kept=-1;const auto& tr=e.timeline->session().tracks;for(int i=0;i<(int)tr.size();++i)if(!tr[(size_t)i].linked()&&tr[(size_t)i].clips.size()==1)kept=i;
   if(e.channelCount()!=3||kept!=1||e.timeline->session().tracks[1].name!="Snare"||!clip.existsAsFile())return p4aFail(__LINE__);}
  if(e.editHistory.undoLabel()!="Delete channel")return p4aFail(__LINE__);
  if(!a.perform(16,-1,-1,0)||e.channelIndexOf(uid)!=1||!p4aTrack(uid)||p4aTrack(uid)->clips.size()!=1||e.timeline->session().tracks.size()!=4||!p4aAligned())return p4aFail(__LINE__);
  // Mixer delete of an empty channel: its empty track goes; undo brings both back.
  const auto empty=e.ch[3].uid;deleteMixerChannel(3);if(e.channelCount()!=3||p4aTrackOf(empty)>=0||e.timeline->session().tracks.size()!=3)return p4aFail(__LINE__);
  if(!a.perform(16,-1,-1,0)||e.channelIndexOf(empty)!=3||!p4aAligned())return p4aFail(__LINE__);
  return true;}

 // 10. Save and recall: identities, links, names, colours, clips and order survive; nothing is duplicated.
 bool testP4ASaveRecall(){
  if(!p4aSetup(6))return p4aFail(__LINE__);
  const auto clip=p4aWav("save",.25f,48000,100);if(!p4aClip(e.ch[2].uid,clip,48000))return p4aFail(__LINE__);
  const auto kick=e.ch[2].uid;strips[2]->name.setText("Kick",sendNotificationSync);applyTrackColour(e.ch[2],12000+7,12000);syncTracks();
  {auto s=e.timelineSession();pulse::TimelineTrack t;t.name="Arrangement only";s.tracks.insert(s.tracks.begin()+1,t);const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(s,0).isNotEmpty())return p4aFail(__LINE__);}
  if(!moveMixerChannel(5,-3))return p4aFail(__LINE__);
  const auto saved=e.timelineSession();std::vector<std::uint32_t> uids;for(auto& c:e.ch)uids.push_back(c.uid);
  auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-p4a-recall.pulse");file.deleteFile();
  if(saveProjectTo(file).isNotEmpty())return p4aFail(__LINE__);
  auto other=std::make_unique<Main>(false);other->enableProductionTracks();other->loadProjectFrom(file);
  auto& o=*other;
  {String d="recall: "+String(o.e.channelCount())+" channels, "+String(o.e.timeline?(int)o.e.timeline->session().tracks.size():-1)+" tracks;";
   if(o.e.timeline)for(auto& x:o.e.timeline->session().tracks)d<<" ["<<x.name<<" "<<(int)x.channelUid<<"]";d<<" mixer:";for(int i=0;i<o.e.channelCount();++i)d<<" "<<(int)o.e.ch[i].uid<<"/"<<o.strips[i]->name.getText();
   d<<" saved:";for(auto& x:saved.tracks)d<<" ["<<x.name<<" "<<(int)x.channelUid<<"]";pulse::testLogLine(d+" | "+o.trackReport);}
  if(o.e.channelCount()!=6||!o.p4aAligned())return p4aFail(__LINE__);
  for(int i=0;i<6;++i)if(o.e.ch[i].uid!=uids[(size_t)i])return p4aFail(__LINE__);
  const auto& tr=o.e.timeline->session().tracks;pulse::testLogLine("recall: saved "+String((int)saved.tracks.size())+" tracks, loaded "+String((int)tr.size())+"; "+o.trackReport);
  if(tr.size()!=saved.tracks.size()||tr.size()!=7)return p4aFail(__LINE__);
  for(size_t i=0;i<tr.size();++i)if(tr[i].channelUid!=saved.tracks[i].channelUid||tr[i].name!=saved.tracks[i].name||tr[i].clips.size()!=saved.tracks[i].clips.size())return p4aFail(__LINE__);
  if(tr[1].linked()||tr[1].name!="Arrangement only"||o.e.editHistory.canUndo())return p4aFail(__LINE__);
  {const int k=o.e.channelIndexOf(kick);if(k<0||o.strips[k]->name.getText()!="Kick"||o.e.ch[k].customColour.load()!=pulse::channelPalette[6])return p4aFail(__LINE__);}
  // Loading the same project again (or syncing) adds nothing.
  o.loadProjectFrom(file);if(o.e.timeline->session().tracks.size()!=7||!o.p4aAligned()||o.syncTracks().changed())return p4aFail(__LINE__);
  pulse::testLogLine("save / recall: 6 channels, 7 tracks (1 Arrangement-only), uids and links identical");
  return true;}

 // 11. Legacy migration: deterministic, never by name, nothing recorded is lost.
 bool testP4ALegacyMigration(){
  if(!p4aSetup(0))return p4aFail(__LINE__);
  // An earlier project: 3 Main channels, 3 unlinked Arrangement tracks (one named like a channel), saved without links.
  productionTracks=false;
  {const ScopedValueSetter<bool> busy(productionBusy,true);if(!e.addChannels({-1,-1,-1}))return p4aFail(__LINE__);for(int i=0;i<3;++i){appendStrip(i);strips[i]->name.setText("IN "+String(i+1),dontSendNotification);}topologyChanged();}
  const auto clip=p4aWav("legacy",.25f,48000,100);
  pulse::TimelineSession s;for(auto name:{"IN 1","Guitar take","Empty idea"}){pulse::TimelineTrack t;t.name=name;if(String(name)!="Empty idea"){pulse::AudioClip c;c.file=clip;c.length=48000;t.clips.push_back(c);}s.tracks.push_back(t);}
  if(e.setTimeline(s,0).isNotEmpty())return p4aFail(__LINE__);
  auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-p4a-legacy.pulse");file.deleteFile();
  if(saveProjectTo(file).isNotEmpty())return p4aFail(__LINE__);
  {auto xml=XmlDocument::parse(file);if(!xml||xml->toString().contains("channelUid"))return p4aFail(__LINE__);}   // no links: as an earlier build saved it
  auto run=[&](std::unique_ptr<Main>& m){m=std::make_unique<Main>(false);m->enableProductionTracks();m->loadProjectFrom(file);return m->e.timeline?m->e.timeline->session():pulse::TimelineSession{};};
  std::unique_ptr<Main> first,second;const auto a=run(first),b=run(second);
  if(a.tracks.size()!=6||!first->p4aAligned())return p4aFail(__LINE__);
  for(size_t i=0;i<3;++i)if(a.tracks[i].linked()||a.tracks[i].name!=s.tracks[i].name||a.tracks[i].clips.size()!=s.tracks[i].clips.size())return p4aFail(__LINE__);   // kept as they were, "IN 1" not matched by name
  for(size_t i=0;i<a.tracks.size();++i)if(a.tracks[i].channelUid!=b.tracks[i].channelUid||a.tracks[i].name!=b.tracks[i].name)return p4aFail(__LINE__);   // deterministic
  if(!first->trackReport.contains("3 tracks created")||!first->trackReport.contains("3 Arrangement-only"))return p4aFail(__LINE__);
  pulse::testLogLine("legacy migration: "+first->trackReport);
  // A track linked to a channel that no longer exists keeps its clips (unlinked); an empty one is dropped; a second
  // claim on one channel is unlinked and reported, never merged.
  auto& m=*first;auto x=m.e.timelineSession();
  {pulse::TimelineTrack lost;lost.name="Lost";lost.channelUid=999999;pulse::AudioClip c;c.file=clip;c.length=48000;lost.clips.push_back(c);x.tracks.push_back(lost);
   pulse::TimelineTrack gone;gone.name="Gone";gone.channelUid=999998;x.tracks.push_back(gone);
   pulse::TimelineTrack twin;twin.name="Twin";twin.channelUid=m.e.ch[0].uid;twin.clips.push_back(c);x.tracks.push_back(twin);}
  auto r=pulse::ptrack::reconcile(m.productionChannels(),x);
  if(r.unlinked!=2||r.removedEmpty!=1||r.notes.size()!=2||x.tracks.size()!=8)return p4aFail(__LINE__);
  for(auto& t:x.tracks)if((t.name=="Lost"||t.name=="Twin")&&(t.linked()||t.clips.size()!=1))return p4aFail(__LINE__);
  return true;}

 // 12. Broadcast-only channels stay independent of Main and the Arrangement.
 bool testP4ABroadcastIndependence(){
  if(!p4aSetup(4))return p4aFail(__LINE__);
  const int tracks=(int)e.timeline->session().tracks.size(),mains=e.channelCount(),broadcast=e.broadcastChannelCount();
  if(!e.addIndependentBroadcast())return p4aFail(__LINE__);topologyChanged();productionCheck=99;productionTick();
  if(e.channelCount()!=mains||(int)e.timeline->session().tracks.size()!=tracks||e.broadcastChannelCount()!=broadcast+1)return p4aFail(__LINE__);
  if(!e.removeIndependentBroadcast(e.broadcastChannelCount()-1))return p4aFail(__LINE__);topologyChanged();
  if(e.channelCount()!=mains||(int)e.timeline->session().tracks.size()!=tracks)return p4aFail(__LINE__);
  // Removing a Main channel's Broadcast counterpart leaves the Main channel and its track.
  e.broadcastSync.managed=true;e.broadcastSync.mode=pulse::bcinv::Mode::AutoSync;e.syncBroadcastNow();
  if(!e.removeBroadcastChannel(0))return p4aFail(__LINE__);for(int k=0;k<40;++k)e.serviceBroadcastInventory();topologyChanged();
  if(e.channelCount()!=mains||(int)e.timeline->session().tracks.size()!=tracks||!p4aAligned())return p4aFail(__LINE__);
  // A Main channel deleted with "keep Broadcast" leaves a Broadcast-only channel, which gets no track.
  e.broadcastSync.keepOnMainDelete=true;e.ch[2].source=1;const int before=e.broadcastChannelCount();deleteMixerChannel(2);
  if(e.channelCount()!=mains-1||(int)e.timeline->session().tracks.size()!=tracks-1||e.broadcastChannelCount()!=before||!p4aAligned())return p4aFail(__LINE__);
  return true;}

 // 13. Buses, FX returns, DCAs and the masters are not recording tracks.
 bool testP4ABusMasterExclusion(){
  if(!p4aSetup(5))return p4aFail(__LINE__);
  e.ch[1].bus=4;e.ch[2].dca=1;e.dcaGain[1]=.5f;e.busGain[4]=.3f;e.sends.enabled=true;syncTracks();
  if(e.timeline->session().tracks.size()!=5||!p4aAligned())return p4aFail(__LINE__);
  for(auto& t:e.timeline->session().tracks)if(e.channelIndexOf(t.channelUid)<0)return p4aFail(__LINE__);
  // A channel's bus stays on the channel; the track routes nowhere of its own.
  for(auto& t:e.timeline->session().tracks)if(t.bus!=-1)return p4aFail(__LINE__);
  return true;}

 // 14. Arrangement audio of a linked track is processed once: through its channel strip, not also on the playback bus.
 bool testP4ANoDuplicateProcessing(){
  if(!p4aSetup(2))return p4aFail(__LINE__);
  const auto clip=p4aWav("impulse",.25f,48000,4800);const auto uid=e.ch[0].uid;if(!p4aClip(uid,clip,48000))return p4aFail(__LINE__);
  e.master=1.f;for(auto& c:e.ch){c.pan=0;c.mute=false;c.solo=false;}
  auto gainOf=[&](float g){e.ch[0].gain=g;return p4aPeak(p4aRender(9600,false));};
  const auto a=gainOf(.25f),b=gainOf(.5f);
  pulse::testLogLine("linked impulse: gain .25 -> "+String(a.second,5)+" at "+String(a.first)+", gain .5 -> "+String(b.second,5)+" at "+String(b.first));
  if(a.first<0||a.second<1e-4f||std::abs(b.second/a.second-2.f)>.02f||a.first!=b.first)return p4aFail(__LINE__);   // gain applied once (x2, not x4)
  if(e.timeline->trackMix(0).gain!=1.f||e.timeline->session().tracks[0].gain!=1.f)return p4aFail(__LINE__);
  // Channel mute silences it completely: nothing reaches Main by another path.
  e.ch[0].mute=true;if(p4aPeak(p4aRender(9600,false)).second>1e-6f)return p4aFail(__LINE__);e.ch[0].mute=false;
  // One channel insert (a x2 gain effect) applies once: x2, not x4.
  e.channelInserts[0].slots[0].plugin=std::make_unique<pulse::TestDelayEffect>(0,2.f);e.channelInserts[0].prepare(48000,256);
  const auto d=gainOf(.25f);e.channelInserts[0].slots[0].plugin.reset();
  pulse::testLogLine("linked impulse with a x2 channel insert: "+String(d.second,5)+" at "+String(d.first));
  if(d.first!=a.first||std::abs(d.second/a.second-2.f)>.02f)return p4aFail(__LINE__);
  // With plugin delay compensation on, an 8-sample channel insert delays it once (8 samples), not twice.
  if(!e.setCompensated(true))return p4aFail(__LINE__);
  e.channelInserts[0].slots[0].plugin=std::make_unique<pulse::TestDelayEffect>(8);e.channelInserts[0].prepare(48000,256);e.channelInserts[0].prepareAlignment(true);
  const auto lat=gainOf(.25f);e.channelInserts[0].slots[0].plugin.reset();e.setCompensated(false);
  pulse::testLogLine("linked impulse with an 8-sample channel insert, compensated: "+String(lat.second,5)+" at "+String(lat.first));
  if(lat.first!=a.first+8||std::abs(lat.second/a.second-1.f)>.02f)return p4aFail(__LINE__);
  // LIVE on with silent inputs: the same result (the lane is added to the live input, not replacing it).
  e.ch[0].source=0;e.ch[0].rightSource=1;const auto l=p4aPeak(p4aRender(9600,true));e.ch[0].source=-1;e.ch[0].rightSource=-1;   // a stereo input pair
  pulse::testLogLine("linked impulse with LIVE on (silent stereo input): "+String(l.second,5)+" at "+String(l.first));
  if(l.first!=a.first||std::abs(l.second/a.second-1.f)>.02f)return p4aFail(__LINE__);
  // No added latency: an Arrangement-only track with the same clip at unity arrives at the same sample.
  {auto s=e.timelineSession();auto t=s.tracks[0];t.channelUid=0;t.gain=1.f;s.tracks[0].clips.clear();s.tracks.push_back(t);const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(s,0).isNotEmpty())return p4aFail(__LINE__);}
  const auto u=p4aPeak(p4aRender(9600,false));pulse::testLogLine("Arrangement-only impulse: "+String(u.second,5)+" at "+String(u.first));
  if(u.first!=a.first)return p4aFail(__LINE__);
  return true;}

 // 15. Audio continuity during supported track operations: live audio keeps running, no device restart, no
 // allocation on the audio thread while linked tracks play.
 bool testP4AAudioContinuity(){
  if(!p4aSetup(3))return p4aFail(__LINE__);auto& a=timelineArrangement;a.setBounds(0,0,1100,600);
  const auto silent=p4aWav("continuity",0.f,96000,-1);if(!p4aClip(e.ch[1].uid,silent,96000))return p4aFail(__LINE__);
  e.ch[0].source=0;e.ch[0].gain=.5f;e.master=1.f;
  const auto epoch=e.deviceEpoch.load();
  std::vector<float> rms;double worst=0;long allocs=0;
  auto sine=[](int i){return .1f*std::sin(2.f*MathConstants<float>::pi*375.f*(float)i/48000.f);};   // two whole periods per 256-sample block
  auto out=p4aRender(256*300,true,[&](int b){
   if(b==60)a.pressMuteForTest(1,true);if(b==80)a.pressMuteForTest(1,true);
   if(b==100)a.updateTrackMix(e.timeline.get(),1,[](pulse::TimelineTrackMix& m){m.gain=.2f;m.pan=-.5f;});
   if(b==120)a.setTrackName(1,"Renamed while playing");   // deferred: the arrangement is not rebuilt mid-play
   if(b==140&&insertProductionTrack(1,-1,"Refused")!=0)rms.push_back(-1.f);   // structural edits wait for stop
   if(b==160)a.perform(200,1,-1,0);   // arm refused while playing
  },sine,&worst,&allocs);
  for(int b=40;b<300;++b){double s=0;for(int i=0;i<256;++i){const float v=out.getSample(0,b*256+i);s+=v*v;}rms.push_back((float)std::sqrt(s/256));}
  const auto [lo,hi]=std::minmax_element(rms.begin(),rms.end());
  pulse::testLogLine("live channel during track edits: block RMS "+String(*lo,5)+" .. "+String(*hi,5)+", worst callback "+String(worst,3)+" ms, audio-thread allocations "+String(allocs));
  if(*lo<=0.f||*hi/std::max(1e-9f,*lo)>1.02f)return p4aFail(__LINE__);   // no gap, no jump in the live channel
  if(e.channelCount()!=3||e.ch[1].recordArm.load()||e.deviceEpoch.load()!=epoch+2)return p4aFail(__LINE__);   // one start / stop pair: the test's own
  if(allocs!=0)return p4aFail(__LINE__);
  if(strips[1]->name.getText()!="Renamed while playing")return p4aFail(__LINE__);
  productionCheck=99;productionTick();if(e.timeline->session().tracks[1].name!="Renamed while playing"||!p4aAligned())return p4aFail(__LINE__);
  // Adding a channel while LIVE runs (transport stopped) leaves the live channel's output identical.
  {pulse::bench::SyntheticDevice device(48000,256,2,2);e.audioDeviceAboutToStart(&device);e.enabled=true;std::vector<float> in0(256),zero(256),l(256),r(256);const float* ins[2]{in0.data(),zero.data()};float* outs[2]{l.data(),r.data()};
   std::vector<float> before,after;int sample=0;
   auto run=[&](std::vector<float>& into){for(int k=0;k<40;++k){for(int i=0;i<256;++i)in0[(size_t)i]=sine(sample+i);sample+=256;e.audioDeviceIOCallbackWithContext(ins,2,outs,2,256,{});double s=0;for(float v:l)s+=v*v;into.push_back((float)std::sqrt(s/256));}};
   run(before);addTrack.onClick();run(after);e.audioDeviceStopped();e.enabled=false;
   if(e.channelCount()!=4||!p4aAligned()||std::abs(after.back()-before.back())>1e-4f*std::max(1.f,before.back()*1e4f))return p4aFail(__LINE__);}
  return true;}

 // Scale: 2 to 128 production tracks reconcile once, stay aligned, and play through their channels. Logs the sync time
 // and the callback cost with every track playing a clip, linked (through the channel) and Arrangement-only.
 bool testP4AScale(){
  // An empty ring must return silence without consuming time. Exercise wrap,
  // a non-aligned seek and stereo output with an untouched destination margin.
  {
   TimeSliceThread diskReader("linked ring test");
   AudioBuffer<float> ramp(2,64000),out(2,515);
   for(int i=0;i<64000;++i){ramp.setSample(0,i,(float)i);ramp.setSample(1,i,-(float)i);}
   MemoryAudioSource source(ramp,false,false);
   pulse::LinkedReadAhead reader(source,diskReader,2);reader.prepareToPlay(513,48000);
   out.clear();out.setSample(0,1,1.f);
   reader.getNextAudioBlock({&out,1,513});
   if(reader.misses!=1||reader.getNextReadPosition()!=0||out.getSample(0,1)!=0.f)return p4aFail(__LINE__);
   diskReader.startThread();int pos=0;
   for(int k=0;k<80;++k){
    if(k==40){pos=711;reader.setNextReadPosition(pos);}
    for(int wait=0;wait<1000&&!reader.ready(513);++wait)Thread::sleep(1);
    out.setSample(0,0,3.f);out.setSample(1,514,5.f);
    {pulse::allocprobe::Scope scope;reader.getNextAudioBlock({&out,1,513});if(scope.count())return p4aFail(__LINE__);}
    for(int i=0;i<513;++i)if(out.getSample(0,i+1)!=pos+i||out.getSample(1,i+1)!=-(pos+i))return p4aFail(__LINE__);
    pos+=513;
    if(reader.getNextReadPosition()!=pos||out.getSample(0,0)!=3.f||out.getSample(1,514)!=5.f)return p4aFail(__LINE__);
   }
   reader.releaseResources();diskReader.stopThread(1000);
  }
  const auto clip=p4aWav("scale",0.f,48000,-1);
  for(int n:{2,8,16,32,48,64,128}){
   const auto t0=Time::getMillisecondCounterHiRes();if(!p4aSetup(n))return p4aFail(__LINE__);const double syncMs=Time::getMillisecondCounterHiRes()-t0;
   if((int)e.timeline->session().tracks.size()!=n||syncTracks().changed())return p4aFail(__LINE__);
   auto s=e.timelineSession();for(auto& t:s.tracks){pulse::AudioClip c;c.file=clip;c.length=48000;t.clips.push_back(c);}
   auto cost=[&](const pulse::TimelineSession& model,double& worst,long& allocs){
    {const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(model,0).isNotEmpty())return -1.0;}
    double mean=0;p4aRender(256*120,false,{},{},&worst,&allocs,&mean);return mean;};
   double worstLinked=0,worstPlain=0;long allocLinked=0,allocPlain=0;
   const double linked=cost(s,worstLinked,allocLinked);const int lanes=e.mappedLaneCount();auto plain=s;for(auto& t:plain.tracks)t.channelUid=0;const double unlinked=cost(plain,worstPlain,allocPlain);
   if(linked<0||unlinked<0)return p4aFail(__LINE__);
   // The same channels processing live input instead (the Phase 3 live-strip cost), no arrangement.
   double worstLive=0,live=0;long allocLive=0;
   {{const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(pulse::TimelineSession{},0).isNotEmpty())return p4aFail(__LINE__);}
    for(auto& c:e.ch)c.source=0;p4aRender(256*120,true,{},[](int i){return .05f*std::sin((float)i*.05f);},&worstLive,&allocLive,&live);for(auto& c:e.ch)c.source=-1;}
   pulse::testLogLine(String(n)+" tracks: sync "+String(syncMs,1)+" ms; mean callback linked "+String(linked,4)+" ms (worst "+String(worstLinked,3)+"), Arrangement-only "+String(unlinked,4)+" ms (worst "+String(worstPlain,3)+"), same channels on live input "+String(live,4)+" ms (worst "+String(worstLive,3)+"); lanes "+String(lanes)+"; audio-thread allocations "+String(allocLinked)+" / "+String(allocPlain));
   if(allocLinked!=0||lanes!=n)return p4aFail(__LINE__);
  }
  return true;}

 // --capture-phase4a: native Mixer and Arrangement screenshots of 28 production tracks at 800x600, 1366x768 and
 // 1920x1080 (docs/evidence/phase4a). Some tracks hold clips, one is armed, one muted, one is Arrangement-only.
 bool captureP4A(const File& dir){
  if(!p4aSetup(28))return false;
  const char* names[]={"Kick","Snare","Hat","Tom 1","Tom 2","OH L","OH R","Bass DI","Bass Amp","Gtr 1","Gtr 2","Keys L","Keys R","Lead Vox","BGV 1","BGV 2","BGV 3","Pastor","Host","Choir L","Choir R","Click","Tracks L","Tracks R","Pad","Organ","Room L","Room R"};
  for(int i=0;i<28;++i)strips[i]->name.setText(names[i],sendNotificationSync);   // the operator's rename path
  for(int i:{0,1,7,13,14})applyTrackColour(e.ch[i],12000+1+(i%12),12000);
  syncTracks();
  const auto take=p4aWav("capture",.4f,48000*20,-1);
  for(int i:{0,1,7,13,14,22,23}){auto s=e.timelineSession();const int t=pulse::ptrack::trackOf(s,e.ch[i].uid);pulse::AudioClip c;c.file=take;c.start=(pulse::Frame)(48000*(i%3));c.length=48000*(12+i%5);s.tracks[(size_t)t].clips.push_back(c);
   const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(s,0).isNotEmpty())return false;}
  {auto s=e.timelineSession();pulse::TimelineTrack legacy;legacy.name="Guide (Arrangement only)";pulse::AudioClip c;c.file=take;c.length=48000*8;legacy.clips.push_back(c);s.tracks.insert(s.tracks.begin()+2,legacy);
   const ScopedValueSetter<bool> busy(productionBusy,true);if(e.setTimeline(s,0).isNotEmpty())return false;}
  strips[1]->arm.setToggleState(true,sendNotificationSync);strips[0]->mute.setToggleState(true,sendNotificationSync);   // Snare armed, Kick muted
  timelineArrangement.refresh(true);
  PNGImageFormat png;bool ok=true;dir.createDirectory();
  for(auto size:{Point<int>(800,600),Point<int>(1366,768),Point<int>(1920,1080)}){
   setSize(size.x,size.y);selectSidebarForCapture(size.x>=1360?0:1);
   for(int w:{(int)Workspace::Mixer,(int)Workspace::Recording}){
    selectWorkspaceForCapture(w);timelineArrangement.refresh(true);resized();timerCallback();
    auto img=createComponentSnapshot(getLocalBounds());
    auto f=dir.getChildFile("PulseStudio-P4A-"+String(w==(int)Workspace::Mixer?"Mixer":"Arrangement")+"-"+String(size.x)+"x"+String(size.y)+".png");f.deleteFile();
    FileOutputStream out(f);ok=out.openedOk()&&png.writeImageToStream(img,out)&&ok;}}
  return ok;}

 bool testP4ARackHistory(){
  e.broadcastSync.managed=true;e.broadcastSync.mode=pulse::bcinv::Mode::AutoSync;
  e.broadcastSync.keepOnMainDelete=true;
  if(!p4aSetup(2))return p4aFail(__LINE__);
  const auto desc=pulse::sandbox::TestSandboxEffect::description("gain");
  if(e.changeInsertDescription(0,1,&desc,true).isNotEmpty())return p4aFail(__LINE__);
  auto& original=e.rackAt(0);original.visibleSlots=5;original.slots[1].bypass=true;
  auto* fx=original.slots[1].plugin.get();if(!fx)return p4aFail(__LINE__);
  fx->getParameters()[0]->setValue(.73f); // save before any audio block
  auto check=[&](int n){
   auto& r=e.rackAt(n);auto& slot=r.slots[1];
   if(!slot.plugin||slot.plugin.get()==fx||!slot.bypass.load()||r.visibleSlots!=5||e.ch[n].recordArm.load())return false;
   if(slot.plugin->getParameters().size()!=1||std::abs(slot.plugin->getParameters()[0]->getValue()-.73f)>1e-6f)return false;
   MemoryBlock state;slot.plugin->getStateInformation(state);float v=0;
   if(state.getSize()!=sizeof v)return false;std::memcpy(&v,state.getData(),sizeof v);
   return std::abs(v-.73f)<1e-6f&&p4aAligned();};
  if(!duplicateProductionTrack(0)||!check(1))return p4aFail(__LINE__);
  const auto uid=e.ch[1].uid;
  for(int k=0;k<3;++k){
   if(!timelineArrangement.perform(16,-1,-1,0)||e.channelIndexOf(uid)>=0)return p4aFail(__LINE__);
   if(!timelineArrangement.perform(17,-1,-1,0)||e.channelIndexOf(uid)!=1||!check(1))return p4aFail(__LINE__);
   int rows=e.broadcastVisible(1)?1:0;
   for(auto& row:e.independentBroadcast)if(row.originUid==uid)++rows;
   if(rows!=1||e.importFromMixer({1},true)!=0)return p4aFail(__LINE__);
  }
  duplicateSettings(*strips[0]);
  if(e.channelCount()!=4||!check(3))return p4aFail(__LINE__);
  return true;
 }
