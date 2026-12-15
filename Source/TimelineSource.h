#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <memory>
#include "TimelineMusic.h"
#include "ClipEdits.h"
#include "MixerTopology.h"
#include "InsertRack.h"
#include "PluginSandbox.h"
#include "MidiProduction.h"
namespace pulse {
using Frame=juce::int64;
inline constexpr double timelineRate=48000.0;
inline constexpr Frame timelineLimit=48LL*60*60*48000;
struct AudioClip {
 juce::File file;Frame start=0,offset=0,length=0,fadeIn=0,fadeOut=0;float gain=1.f;double playbackRate=1.0;
 // Phase 7 non-destructive edits (ClipEdits.h). `file` is what plays: the original, or the cached render of
 // `processing` when that is active (then `source` is the original, which is never written).
 juce::File source;ClipProcessing processing;
 std::vector<AutomationPoint> gainEnvelope;   // clip gain envelope: clip-relative frames, linear 0..4, times `gain`
 bool reverse=false;int fadeCurve=fadeLinear;
 std::vector<Frame> transients;               // detected / edited transients, frames of the played file
 int compTake=-1;                             // >= 0: generated from that take by the track's comp
 const juce::File& original()const noexcept{return source!=juce::File{}?source:file;}
 bool usesEdits()const{return source!=juce::File{}||processing.active()||!gainEnvelope.empty()||reverse||fadeCurve!=fadeLinear||!transients.empty()||compTake>=0;}
};
// Automation of one plugin parameter in a track's insert rack. Values are the plugin's normalised
// 0..1 range. `name` records the parameter's name when it was written, so a project can check it
// still matches after a plugin update. Applied once per render block, before that slot processes.
struct PluginAutomation {
 int slot=0,parameter=0;juce::String name;std::vector<AutomationPoint> points;
};
inline constexpr int maxPluginLanes=64;
// Phase 4A: most linked tracks with media that can play into Main channel strips at once (two playback channels each).
inline constexpr int maxArrangementLanes=256;
struct TimelineTrack {
 juce::String name;float gain=1.f,pan=0.f;bool mute=false,solo=false;
 std::vector<AudioClip> clips;std::vector<MidiNote> notes;std::vector<AutomationPoint> gainAutomation,panAutomation;int instrument=0,bus=-1;
 std::array<float,2> sends{};
 float automationGainTrim=1.f,automationPanOffset=0.f;
 std::shared_ptr<InsertRack> inserts;
 std::vector<PluginAutomation> pluginAutomation;
 std::vector<MidiControl> controls;   // sustain, pitch bend and other controllers (Live instrument tracks)
 // Phase 7: automatic crossfades where clips overlap (equal power) plus 2 ms de-click fades at clip edges.
 // Off for tracks from earlier projects, so they play exactly as before; on for new audio tracks.
 bool autoCrossfade=false;
 std::vector<Take> takes;std::vector<CompSegment> comp;Frame compFade=480;
 // Phase 8 (MIDI-P8-01): quantize, scale, MIDI effects, routing, chords, step patterns and MIDI takes (MidiData.h).
 // Default for tracks from earlier projects, which then play exactly as before.
 midi::TrackData midi;
 // Phase 4A unified production tracks (ProductionTracks.h). channelUid: the stable id of the Main Mixer channel this
 // track belongs to (0 = an Arrangement-only track from an earlier project, which plays exactly as before). A linked
 // track has no mix of its own: its clips play once, at unity, into that channel's strip, which applies trim, EQ,
 // dynamics, inserts, fader, pan, mute, solo and bus routing. colour: 0 = palette colour; linked tracks show the
 // channel colour.
 std::uint32_t channelUid=0,colour=0;
 bool linked()const noexcept{return channelUid!=0;}
 bool hasMedia()const{return !clips.empty()||!notes.empty()||!takes.empty()||!midi.patternClips.empty();}
 bool usesEdits()const{if(autoCrossfade||!takes.empty()||!comp.empty())return true;for(auto& c:clips)if(c.usesEdits())return true;return false;}
};
struct TimelineTrackMix {
 float gain=1.f,pan=0.f;
 bool mute=false,solo=false;
 std::array<float,2> sends{};
 float automationGainTrim=1.f,automationPanOffset=0.f;
 void applyTo(TimelineTrack& track)const noexcept{
  track.gain=gain;track.pan=pan;track.mute=mute;track.solo=solo;
  track.sends=sends;
  track.automationGainTrim=automationGainTrim;track.automationPanOffset=automationPanOffset;
 }
};
struct TimelineSession {
 std::vector<TimelineTrack> tracks;
 // Tempo map the MIDI of this arrangement is rendered with (quantize grid, step patterns, MIDI effects). Set by
 // Engine::setTimeline from the project tempo; it does not change how audio clips play.
 launch::TempoMap tempo;
 Frame length()const{Frame end=0;for(auto& t:tracks){for(auto& c:t.clips)end=std::max(end,c.start+c.length);for(auto& n:t.notes)end=std::max(end,n.start+n.length);}return end;}
 bool split(int track,int clip,Frame at){
  if(track<0||track>=(int)tracks.size())return false;auto& v=tracks[track].clips;
  if(clip<0||clip>=(int)v.size())return false;auto c=v[clip];Frame cut=at-c.start;if(cut<=0||cut>=c.length)return false;
  auto right=c;right.start=at;right.offset+=(Frame)std::llround(cut*c.playbackRate);right.length-=cut;right.fadeIn=0;right.fadeOut=std::min(right.fadeOut,right.length);
  if(c.reverse){right.offset=c.offset;c.offset+=(Frame)std::llround((c.length-cut)*c.playbackRate);}   // reversed: the left part plays the end of the source
  splitEnvelope(c.gainEnvelope,right.gainEnvelope,cut);
  c.length=cut;c.fadeOut=0;c.fadeIn=std::min(c.fadeIn,c.length);v[clip]=c;v.insert(v.begin()+clip+1,right);return true;
 }
 // Clip gain envelope cut at clip-relative frame `cut`: the left keeps what is before (plus the value at the cut),
 // the right gets the rest moved to its own start.
 static void splitEnvelope(std::vector<AutomationPoint>& left,std::vector<AutomationPoint>& right,Frame cut){
  if(left.empty()){right.clear();return;}
  const float at=automationAt(left,cut,1.f);std::vector<AutomationPoint> a,b;
  for(auto& p:left){if(p.frame<cut)a.push_back(p);else if(p.frame>cut)b.push_back({p.frame-cut,p.value});}
  a.push_back({cut,at});b.insert(b.begin(),{0,at});left=std::move(a);right=std::move(b);
 }
 static Frame duration(const juce::AudioFormatReader& r){return (Frame)std::min((double)timelineLimit,std::floor((double)r.lengthInSamples*timelineRate/r.sampleRate));}
};
inline bool validClipEdits(const AudioClip& c){
 if(c.fadeCurve<fadeLinear||c.fadeCurve>fadeSCurve||c.gainEnvelope.size()>100000||c.transients.size()>100000||c.compTake<-1||c.compTake>=maxTakes)return false;
 if(!validAutomation(c.gainEnvelope,c.length,0.f,4.f))return false;
 for(std::size_t i=0;i<c.transients.size();++i)if(c.transients[i]<0||(i>0&&c.transients[i]<=c.transients[i-1]))return false;
 return !c.processing.active()||c.source!=juce::File{};
}
inline bool validClip(const AudioClip& c,Frame available){
 return validClipEdits(c)&&c.start>=0&&c.start<=timelineLimit&&c.offset>=0&&c.offset<=available&&c.length>0&&std::isfinite(c.playbackRate)&&c.playbackRate>=.5&&c.playbackRate<=2&&std::ceil(c.length*c.playbackRate)<=available-c.offset&&c.length<=timelineLimit-c.start&&c.fadeIn>=0&&c.fadeOut>=0&&c.fadeIn<=c.length&&c.fadeOut<=c.length&&std::isfinite(c.gain)&&c.gain>=0&&c.gain<=4;
}
// Immutable session snapshot, rendered by the transport read-ahead thread.
// The fixed 48 kHz project clock supports mixed file rates via linear interpolation.
class TimelineSource final : public juce::PositionableAudioSource {
 struct Item {const AudioClip* clip;std::unique_ptr<juce::AudioFormatReader> reader;Frame autoIn=0,autoOut=0;};
 static constexpr int renderFrames=512;
 static constexpr int mixRampFrames=480;
 // Automation the render thread reads: one immutable snapshot for all tracks, swapped
 // by the message thread while playing (hazard-pointer protected, freed on the message thread).
 struct AutomationSet{std::vector<AutomationPoint> gain,pan;std::vector<PluginAutomation> plugin;};
 struct AutomationSnapshot{std::uint64_t version=0;std::vector<AutomationSet> tracks;};
 std::atomic<const AutomationSnapshot*> automationPublished{nullptr},automationHazard{nullptr};
 std::vector<std::unique_ptr<AutomationSnapshot>> automationOwned;   // message thread
 std::uint64_t automationVersion=0;                                    // message thread
 std::uint64_t automationSeen=0;                                       // render thread
 static constexpr int automationRampFrames=480;                        // 10 ms crossfade after a live edit
 struct TrackMixState {
  std::atomic<float> gain{1.f},pan{0.f};
  std::atomic<bool> mute{false},solo{false};
  std::array<std::atomic<float>,2> sends{{0.f,0.f}};
  std::atomic<float> automationGainTrim{1.f},automationPanOffset{0.f};
  // Smoothers and the sampled controls belong exclusively to the render thread.
  TimelineTrackMix sampled;
  juce::SmoothedValue<float> fader, balance, gate;
  std::array<juce::SmoothedValue<float>,2> sendLevels;
  std::array<juce::SmoothedValue<float>,insertsPerRack> insertWet;
  StereoAlignDelay alignment;
  int plannedLatency=0, appliedDelay=-1;
  std::vector<float> laneLast; // last value sent per plugin automation lane (render thread)
  // Live automation edits: envelope and plugin-parameter values glide from where they were.
  float lastEnvGain=1.f,lastEnvPan=0.f,envFromGain=1.f,envFromPan=0.f;int envRampLeft=0;
  std::vector<float> laneFrom;int laneRampLeft=0;bool laneRampStart=false;
 };
 static_assert(std::atomic<float>::is_always_lock_free&&std::atomic<bool>::is_always_lock_free);
 TimelineSession model;std::vector<Item> items;
 // Phase 8: notes each built-in-synth track plays (its notes through quantize, patterns and MIDI effects), computed
 // once in create() on the message thread. Identical to the track notes when the track uses no Phase 8 processing.
 std::vector<std::vector<MidiNote>> playNotes;
 std::vector<TrackMixState> mixes;
 std::vector<int> laneOf;int laneTotal=0;   // Phase 4A: playback lane of each linked track with media (-1 none)
 std::vector<std::size_t> trackItemEnds;
 std::vector<std::array<float,2>> blockPeaks;
 std::vector<std::array<std::atomic<float>,2>> trackPeaks;
 juce::AudioBuffer<float> trackScratch{2,renderFrames};
 juce::AudioBuffer<float> trackDry{2,renderFrames};
 juce::AudioBuffer<float> slotDry{2,renderFrames};
 juce::AudioBuffer<float> scratch{2,8194};std::atomic<Frame> position{0};Frame total=0;bool routed=false,loop=false;unsigned routeMask=0;
 std::atomic<bool> readError{false};
 bool trackSends=false,channelLanes=false;
 bool trackEffects=false,trackEffectsPrepared=false,compensateTrackEffects=false;
 std::atomic<int> preparedLatency{0};
 std::atomic<int>* reportedLatency=nullptr;
 juce::MidiBuffer trackMidi;
 public:
 // Crash-safe (separate-process) track effects: late blocks so far plus stopped helpers.
 // Export compares this before and after so a missing effect never goes unnoticed.
 std::uint64_t sandboxProblems()const{
  std::uint64_t n=0;for(const auto& t:model.tracks)if(t.inserts)for(const auto& slot:t.inserts->slots)
   if(auto* sb=dynamic_cast<const sandbox::SandboxedPlugin*>(slot.plugin.get()))n+=sb->lateBlocks()+(sb->stopped()?1000000u:0u);
  return n;}
 private:
 void publishAutomation(std::unique_ptr<AutomationSnapshot> snap){
  snap->version=++automationVersion;automationPublished.store(snap.get(),std::memory_order_seq_cst);automationOwned.push_back(std::move(snap));
  // Free snapshots that are neither published nor being read by the render thread.
  const auto* busy=automationHazard.load(std::memory_order_seq_cst);const auto* live=automationPublished.load(std::memory_order_seq_cst);
  automationOwned.erase(std::remove_if(automationOwned.begin(),automationOwned.end(),[&](const std::unique_ptr<AutomationSnapshot>& p){return p.get()!=busy&&p.get()!=live;}),automationOwned.end());}
 explicit TimelineSource(TimelineSession s):model(std::move(s)),mixes(model.tracks.size()),blockPeaks(model.tracks.size()),trackPeaks(model.tracks.size()){
  for(auto& mix:mixes){mix.laneLast.assign(maxPluginLanes,-1.f);mix.laneFrom.assign(maxPluginLanes,0.f);}   // sized for any later edit
  for(auto& pair:trackPeaks)for(auto& peak:pair)peak.store(0,std::memory_order_relaxed);
 }
public:
 static std::unique_ptr<TimelineSource> create(juce::AudioFormatManager& formats,TimelineSession s,juce::String& error){
  auto src=std::unique_ptr<TimelineSource>(new TimelineSource(std::move(s)));
  for(auto& t:src->model.tracks){
   if(!t.inserts)t.inserts=std::make_shared<InsertRack>();
   if(t.linked()){   // Phase 4A: the Main channel is the only fader, pan, mute, solo, send and bus of a linked track
    t.gain=1.f;t.pan=0.f;t.mute=false;t.solo=false;t.sends={};t.automationGainTrim=1.f;t.automationPanOffset=0.f;t.bus=-1;
    for(const auto& slot:t.inserts->slots)if(slot.plugin){error="Track \""+t.name+"\" belongs to a Mixer channel: load its effects on the channel.";return {};}}
   if(!std::isfinite(t.gain)||t.gain<0||t.gain>4||!std::isfinite(t.pan)||std::abs(t.pan)>1){error="Invalid track gain/pan.";return {};}
   if(t.bus<-1||t.bus>=10){error="Invalid arrangement bus.";return {};}
   if(t.bus>=0&&(!t.clips.empty()||!t.notes.empty()))src->routeMask|=1u<<t.bus;
   if(t.instrument<0||t.instrument>=liveInstrumentVoice+instrumentSlots){error="Invalid instrument or automation.";return {};}
   if(error=automationError(t.gainAutomation,t.panAutomation,t.pluginAutomation,isInstrumentVoice(t.instrument));error.isNotEmpty())return {};
   if(t.controls.size()>200000){error="Too many MIDI controller events.";return {};}
   for(std::size_t k=0;k<t.controls.size();++k)if(!validControl(t.controls[k],timelineLimit)||(k>0&&t.controls[k].frame<t.controls[k-1].frame)){error="Invalid MIDI controller event.";return {};}
   for(auto& n:t.notes)if(n.start<0||n.start>=timelineLimit||n.length<=0||n.length>timelineLimit-n.start||n.pitch<0||n.pitch>127||!std::isfinite(n.velocity)||n.velocity<0||n.velocity>1||n.channel<0||n.channel>16){error="Invalid MIDI note.";return {};}
   if(t.notes.size()>(std::size_t)midi::maxNotes){error="Too many MIDI notes.";return {};}
   if(error=midi::validate(t.midi);error.isNotEmpty())return {};
   src->playNotes.push_back(isInstrumentVoice(t.instrument)?std::vector<MidiNote>{}:midi::playback(t.notes,{},t.midi,src->model.tempo).notes);
   if(t.bus>=0&&!src->playNotes.back().empty())src->routeMask|=1u<<t.bus;
   for(auto& c:t.clips){
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(c.file));
    if(!r||r->numChannels<1||r->numChannels>2||!std::isfinite(r->sampleRate)||r->sampleRate<8000||r->sampleRate>384000||r->lengthInSamples<=0||!validClip(c,TimelineSession::duration(*r))){error="Missing or invalid clip: "+c.file.getFileName();return {};}
    src->items.push_back({&c,std::move(r)});
   }
   if(t.autoCrossfade)autoFades(src->items,src->trackItemEnds.empty()?0:src->trackItemEnds.back());
   src->trackItemEnds.push_back(src->items.size());
   int lane=-1;
   if(t.linked()&&(!t.clips.empty()||(!isInstrumentVoice(t.instrument)&&(!src->playNotes.back().empty()||!t.midi.patternClips.empty())))){
    if(src->laneTotal>=maxArrangementLanes){error="More than "+juce::String(maxArrangementLanes)+" Mixer tracks hold arrangement media.";return {};}
    lane=src->laneTotal++;}
   src->laneOf.push_back(lane);
  }
  const bool initialSolo=std::any_of(src->model.tracks.begin(),src->model.tracks.end(),[](const auto& t){return t.solo;});
  for(std::size_t i=0;i<src->mixes.size();++i){
   const auto& t=src->model.tracks[i];
   const TimelineTrackMix mix{t.gain,t.pan,t.mute,t.solo,t.sends,t.automationGainTrim,t.automationPanOffset};
   if(!src->setTrackMix(i,mix)){error="Invalid track mix parameters.";return {};}
   auto& state=src->mixes[i];
   for(auto* value:{&state.fader,&state.balance,&state.gate})value->reset(mixRampFrames);
   state.fader.setCurrentAndTargetValue(trackFader(t,mix));
   state.balance.setCurrentAndTargetValue(trackBalance(t,mix));
   state.gate.setCurrentAndTargetValue(trackGate(mix,initialSolo));
   for(int channel=0;channel<2;++channel){
    auto& send=state.sendLevels[channel];
    send.reset(mixRampFrames);
    send.setCurrentAndTargetValue(mix.sends[channel]);
   }
  }
  {auto snap=std::make_unique<AutomationSnapshot>();for(auto& t:src->model.tracks)snap->tracks.push_back({t.gainAutomation,t.panAutomation,t.pluginAutomation});src->publishAutomation(std::move(snap));}
  src->total=src->model.length();for(auto& v:src->playNotes)for(auto& n:v)src->total=std::max(src->total,n.start+n.length);
  for(auto& t:src->model.tracks)for(auto& c:t.midi.patternClips)src->total=std::max(src->total,std::min(timelineLimit,c.start+midi::patternClipLength(t.midi.patterns[(std::size_t)c.pattern],c,src->model.tempo)));error.clear();return src;
 }
 // Automatic crossfades (Phase 7): where two clips of a track overlap, the earlier fades out and the later fades in
 // across the overlap (equal power); every clip edge also gets a 2 ms de-click fade. Manual fades longer than the
 // automatic ones win. Computed once here, on the message thread.
 static void autoFades(std::vector<Item>& items,std::size_t first){
  std::vector<std::size_t> order;for(auto i=first;i<items.size();++i)order.push_back(i);
  std::stable_sort(order.begin(),order.end(),[&](std::size_t a,std::size_t b){return items[a].clip->start<items[b].clip->start;});
  for(auto i:order){auto& it=items[i];it.autoIn=std::min(declickFrames,it.clip->length/2);it.autoOut=it.autoIn;}
  for(std::size_t a=0;a<order.size();++a)for(std::size_t b=a+1;b<order.size();++b){
   auto& x=items[order[a]];auto& y=items[order[b]];const Frame xEnd=x.clip->start+x.clip->length;if(y.clip->start>=xEnd)break;
   const Frame overlap=std::min(xEnd,y.clip->start+y.clip->length)-y.clip->start;
   if(y.clip->start+y.clip->length>=xEnd)x.autoOut=std::max(x.autoOut,std::min(overlap,x.clip->length));
   y.autoIn=std::max(y.autoIn,std::min(overlap,y.clip->length));
  }
 }
 static_assert(instrumentAutomationSlot==insertsPerRack,"instrument automation lanes sit just past the insert slots");
 static juce::String automationError(const std::vector<AutomationPoint>& gain,const std::vector<AutomationPoint>& pan,const std::vector<PluginAutomation>& plugin,bool instrumentTrack){
  if(!validAutomation(gain,timelineLimit,0,4)||!validAutomation(pan,timelineLimit,-1,1))return "Invalid instrument or automation.";
  if((int)plugin.size()>maxPluginLanes)return "Too many plugin automation lanes.";
  for(std::size_t a=0;a<plugin.size();++a){const auto& lane=plugin[a];
   if(lane.slot<0||(lane.slot>=insertsPerRack&&!(instrumentTrack&&lane.slot==instrumentAutomationSlot))||lane.parameter<0||lane.parameter>=4096||lane.points.empty()||!validAutomation(lane.points,timelineLimit,0,1))return "Invalid plugin automation.";
   for(std::size_t b=0;b<a;++b)if(plugin[b].slot==lane.slot&&plugin[b].parameter==lane.parameter)return "Duplicate plugin automation lane.";}
  return {};}
 // Message thread, any time (also while playing): replaces one track's gain, pan and
 // plugin-parameter automation. Playback picks it up on the next render block and glides
 // from the current values over 10 ms; nothing is reallocated or reset on the render thread.
 juce::String setTrackAutomation(int index,std::vector<AutomationPoint> gain,std::vector<AutomationPoint> pan,std::vector<PluginAutomation> plugin){
  if(index<0||index>=(int)model.tracks.size())return "Invalid track.";
  if(auto error=automationError(gain,pan,plugin,isInstrumentVoice(model.tracks[(size_t)index].instrument));error.isNotEmpty())return error;
  const auto* current=automationPublished.load(std::memory_order_acquire);
  auto snap=std::make_unique<AutomationSnapshot>();
  if(current)snap->tracks=current->tracks;else snap->tracks.resize(model.tracks.size());
  snap->tracks[(size_t)index]={gain,pan,plugin};
  auto& t=model.tracks[(size_t)index];t.gainAutomation=std::move(gain);t.panAutomation=std::move(pan);t.pluginAutomation=std::move(plugin);   // the render thread never reads these
  publishAutomation(std::move(snap));
  return {};}
 std::uint64_t automationRevision()const noexcept{return automationVersion;}
 ~TimelineSource()override{automationPublished.store(nullptr);automationOwned.clear();}
 void enableBusOutputs(){routed=true;}
 void enableTrackSends(){trackSends=true;}
 void enableTrackEffects(bool compensated=false,std::atomic<int>* report=nullptr){
  trackEffects=true;
  compensateTrackEffects=compensated;
  reportedLatency=report;
  trackMidi.ensureSize(2048);
 }
 void enableLoop(){loop=total>0;}
 unsigned busMask()const{return routeMask;}
 int trackSendBase()const noexcept{return routed&&routeMask?2*(busCount+1):2;}
 // Phase 4A: the engine enables channel lanes, so each linked track with media gets its own stereo output after the
 // sends, which the engine feeds into the track's Main channel strip. Without lanes (offline renders, clip analysis)
 // a linked track plays at unity on outputs 0/1; the arrangement export applies the channel mix first
 // (ProductionTracks.h, offlineSession).
 void enableChannelLanes(){channelLanes=true;}
 int laneBase()const noexcept{return trackSendBase()+(trackSends?4:0);}
 int laneCount()const noexcept{return channelLanes?laneTotal:0;}
 int laneOfTrack(std::size_t track)const noexcept{return channelLanes&&track<laneOf.size()?laneOf[track]:-1;}
 int playbackChannelCount()const noexcept{return laneBase()+2*laneCount();}
 int outputStart(std::size_t i,const TimelineTrack& t)const{if(t.linked()&&channelLanes){const int lane=laneOfTrack(i);return lane>=0?laneBase()+2*lane:1<<20;}return routed&&t.bus>=0?2*(t.bus+1):0;}
 const TimelineSession& session()const{return model;}
 TimelineTrackMix trackMix(std::size_t i)const noexcept{
  if(i>=mixes.size())return {};
  const auto& mix=mixes[i];
  return {mix.gain.load(std::memory_order_relaxed),mix.pan.load(std::memory_order_relaxed),
          mix.mute.load(std::memory_order_relaxed),mix.solo.load(std::memory_order_relaxed),
          {mix.sends[0].load(std::memory_order_relaxed),mix.sends[1].load(std::memory_order_relaxed)},
          mix.automationGainTrim.load(std::memory_order_relaxed),mix.automationPanOffset.load(std::memory_order_relaxed)};
 }
 bool setTrackMix(std::size_t i,TimelineTrackMix value)noexcept{
  if(i>=mixes.size()||!std::isfinite(value.gain)||!std::isfinite(value.pan)
      ||value.gain<0.f||value.gain>4.f||std::abs(value.pan)>1.f)return false;
  for(auto send:value.sends)if(!std::isfinite(send)||send<0.f||send>1.f)return false;
  if(!std::isfinite(value.automationGainTrim)||value.automationGainTrim<0.f||value.automationGainTrim>4.f
      ||!std::isfinite(value.automationPanOffset)||std::abs(value.automationPanOffset)>1.f)return false;
  auto& mix=mixes[i];
  mix.gain.store(value.gain,std::memory_order_relaxed);
  mix.pan.store(value.pan,std::memory_order_relaxed);
  mix.mute.store(value.mute,std::memory_order_relaxed);
  mix.solo.store(value.solo,std::memory_order_relaxed);
  for(int send=0;send<2;++send)mix.sends[send].store(value.sends[send],std::memory_order_relaxed);
  mix.automationGainTrim.store(value.automationGainTrim,std::memory_order_relaxed);
  mix.automationPanOffset.store(value.automationPanOffset,std::memory_order_relaxed);
  return true;
 }
 TimelineSession sessionWithMix()const{
  auto snapshot=model;
  for(std::size_t i=0;i<mixes.size();++i)trackMix(i).applyTo(snapshot.tracks[i]);
  return snapshot;
 }
 std::array<float,2> trackPeak(std::size_t track)const noexcept{
  if(track>=trackPeaks.size())return {};
  return {trackPeaks[track][0].load(std::memory_order_relaxed),trackPeaks[track][1].load(std::memory_order_relaxed)};
 }
 bool failed()const{return readError.load();}
 void prepareToPlay(int,double)override{
  if(!trackEffects||trackEffectsPrepared)return;
  int longest=0;
  for(std::size_t i=0;i<model.tracks.size();++i){
   auto& track=model.tracks[i];
   try{track.inserts->prepare(timelineRate,renderFrames);}
   catch(...){track.inserts->renderFailed.store(true,std::memory_order_relaxed);}
   int latency=track.inserts->renderFailed.load()?0:track.inserts->latency(compensateTrackEffects);
   if(latency<0){track.inserts->renderFailed.store(true,std::memory_order_relaxed);latency=0;}
   mixes[i].plannedLatency=latency;
   for(int slot=0;slot<insertsPerRack;++slot){
    auto& wet=mixes[i].insertWet[slot];
    wet.reset(mixRampFrames);
    wet.setCurrentAndTargetValue(track.inserts->slots[slot].bypass.load()?0.f:1.f);
   }
   longest=std::max(longest,latency);
  }
  for(auto& mix:mixes){
   if(longest>0)mix.alignment.prepare(longest);
   mix.appliedDelay=-1;
  }
  preparedLatency.store(longest);
  if(reportedLatency)reportedLatency->store(longest);
  trackEffectsPrepared=true;
 }
 void releaseResources()override{
  if(!trackEffectsPrepared)return;
  for(auto& track:model.tracks){
   try{track.inserts->release();}
   catch(...){track.inserts->renderFailed.store(true,std::memory_order_relaxed);}
  }
  preparedLatency=0;
  if(reportedLatency)*reportedLatency=0;
  trackEffectsPrepared=false;
 }
 void setNextReadPosition(Frame p)override{position=std::max<Frame>(0,p);}
 Frame getNextReadPosition()const override{return position.load();}
 Frame getTotalLength()const override{return total>0?total+preparedLatency.load():0;}
 bool isLooping()const override{return loop;}
 void getNextAudioBlock(const juce::AudioSourceChannelInfo& info)override{
  if(!info.buffer||info.numSamples<=0)return;Frame pos=position.load();if(loop&&total>0){int remaining=info.numSamples,offset=info.startSample;Frame at=pos;while(remaining>0){Frame local=at%total;int n=(int)std::min<Frame>(remaining,total-local);renderBlock({info.buffer,offset,n},local);remaining-=n;offset+=n;at+=n;}}else renderBlock(info,pos);position=pos+info.numSamples;
 }
private:
 // Sends automated parameter values for one slot at the start of a block (only when they change).
 // `rampLeft` > 0 right after a live edit: the value glides from where the parameter was.
 static void applyPluginAutomation(const std::vector<PluginAutomation>& lanes,TrackMixState& mix,int slotIndex,juce::AudioPluginInstance& plugin,Frame start,int rampLeft,bool capture){
  const auto& params=plugin.getParameters();
  for(std::size_t i=0;i<lanes.size()&&i<mix.laneLast.size();++i){
   const auto& lane=lanes[i];if(lane.slot!=slotIndex||!juce::isPositiveAndBelow(lane.parameter,params.size()))continue;
   auto* p=params[lane.parameter];float v=juce::jlimit(0.f,1.f,automationAt(lane.points,start,p->getValue()));
   if(rampLeft>0){if(capture)mix.laneFrom[i]=p->getValue();const float k=(float)rampLeft/(float)automationRampFrames;v+=(mix.laneFrom[i]-v)*k;}
   if(std::abs(v-mix.laneLast[i])>1e-5f){p->setValue(v);mix.laneLast[i]=v;}
  }
 }
 static constexpr int automationStep=64;
 static bool laneMovesWithin(const std::vector<PluginAutomation>& lanes,int slotIndex,Frame start,int frames){
  for(const auto& lane:lanes){if(lane.slot!=slotIndex||lane.points.empty())continue;
   if(std::abs(automationAt(lane.points,start,0.f)-automationAt(lane.points,start+frames,0.f))>1e-5f)return true;}
  return false;
 }
 bool processTrackRack(InsertRack& rack,TrackMixState& mix,int frames,const std::vector<PluginAutomation>& lanes,Frame start){
  if(rack.renderFailed.load(std::memory_order_relaxed))return false;
  if(rack.latency(compensateTrackEffects)!=mix.plannedLatency){
   rack.renderFailed.store(true,std::memory_order_relaxed);
   return false;
  }
  bool savedDry=false;
  try{
   for(int i=0;i<insertsPerRack;++i){
    auto& slot=rack.slots[i];
    if(!slot.plugin||(!compensateTrackEffects&&slot.plugin->getLatencySamples()!=0))continue;
    auto& wet=mix.insertWet[i];
    wet.setTargetValue(slot.bypass.load(std::memory_order_relaxed)?0.f:1.f);
    if(!wet.isSmoothing()&&wet.getCurrentValue()==0.f)continue;
    if(!savedDry){
     for(int channel=0;channel<2;++channel)trackDry.copyFrom(channel,0,trackScratch,channel,0,frames);
     savedDry=true;
    }
    if(wet.isSmoothing())
     for(int channel=0;channel<2;++channel)slotDry.copyFrom(channel,0,trackScratch,channel,0,frames);
    float* channels[]={trackScratch.getWritePointer(0),trackScratch.getWritePointer(1)};
    // Automation that moves inside this block is applied every 64 frames (sub-blocks),
    // so parameter ramps are smooth rather than stepping once per render block.
    const bool ramping=mix.laneRampLeft>0;
    const int step=!lanes.empty()&&(ramping||laneMovesWithin(lanes,i,start,frames))?automationStep:frames;
    for(int done=0;done<frames;done+=step){
     const int count=std::min(step,frames-done);
     float* part[]={channels[0]+done,channels[1]+done};juce::AudioBuffer<float> block(part,2,count);
     trackMidi.clear();
     if(!lanes.empty())applyPluginAutomation(lanes,mix,i,*slot.plugin,start+done,std::max(0,mix.laneRampLeft-done),mix.laneRampStart&&done==0);
     slot.plugin->processBlock(block,trackMidi);
    }
    if(invalidPluginOutput(channels,frames)){// broken plugin: dry signal for this block, then bypass the slot
     for(int channel=0;channel<2;++channel)trackScratch.copyFrom(channel,0,wet.isSmoothing()?slotDry:trackDry,channel,0,frames);
     slot.bypass=true;slot.fault=faultInvalidOutput;continue;
    }
    const bool blend=wet.isSmoothing();
    for(int iFrame=0;iFrame<frames;++iFrame){
     const float level=blend?wet.getNextValue():1.f;
     for(int channel=0;channel<2;++channel){
      auto& sample=channels[channel][iFrame];
      if(!std::isfinite(sample))sample=0.f;
      if(blend)sample=level*sample+(1.f-level)*slotDry.getSample(channel,iFrame);
     }
    }
   }
  }catch(...){
   rack.renderFailed.store(true,std::memory_order_relaxed);
   if(savedDry)for(int channel=0;channel<2;++channel)
    trackScratch.copyFrom(channel,0,trackDry,channel,0,frames);
   return false;
  }
  return true;
 }

 static float trackFader(const TimelineTrack& track,const TimelineTrackMix& mix)noexcept{
  return track.gainAutomation.empty()?mix.gain:mix.automationGainTrim;
 }
 static float trackBalance(const TimelineTrack& track,const TimelineTrackMix& mix)noexcept{
  return track.panAutomation.empty()?mix.pan:mix.automationPanOffset;
 }
 static float trackFader(const AutomationSet& a,const TimelineTrackMix& mix)noexcept{return a.gain.empty()?mix.gain:mix.automationGainTrim;}
 static float trackBalance(const AutomationSet& a,const TimelineTrackMix& mix)noexcept{return a.pan.empty()?mix.pan:mix.automationPanOffset;}
 static float trackGate(const TimelineTrackMix& mix,bool anySolo)noexcept{
  return mix.mute||(anySolo&&!mix.solo)?0.f:1.f;
 }
 void mixTrack(const AutomationSet& a,TrackMixState& mix,Frame start,int frames){
  if(a.gain.empty()&&a.pan.empty()&&mix.envRampLeft==0
     &&!mix.fader.isSmoothing()&&!mix.balance.isSmoothing()&&!mix.gate.isSmoothing()){
   mix.lastEnvGain=1.f;mix.lastEnvPan=0.f;
   const auto gain=mix.fader.getCurrentValue()*mix.gate.getCurrentValue();
   const auto pan=mix.balance.getCurrentValue();
   for(int channel=0;channel<2;++channel)
    trackScratch.applyGain(channel,0,frames,gain*std::min(1.f,1.f+(channel?pan:-pan)));
   return;
  }
  auto* left=trackScratch.getWritePointer(0);
  auto* right=trackScratch.getWritePointer(1);
  for(int i=0;i<frames;++i){
   float envGain=automationAt(a.gain,start+i,1.f),envPan=automationAt(a.pan,start+i,0.f);
   if(mix.envRampLeft>0){const float k=(float)mix.envRampLeft--/(float)automationRampFrames;envGain+=(mix.envFromGain-envGain)*k;envPan+=(mix.envFromPan-envPan)*k;}
   mix.lastEnvGain=envGain;mix.lastEnvPan=envPan;
   const float gain=mix.gate.getNextValue()*mix.fader.getNextValue()*envGain;
   const float pan=std::clamp(mix.balance.getNextValue()+envPan,-1.f,1.f);
   left[i]*=gain*std::min(1.f,1.f-pan);
   right[i]*=gain*std::min(1.f,1.f+pan);
  }
 }

 void renderClip(const Item& item,Frame start,int frames){
  const auto& clip=*item.clip;
  if(clip.reverse||item.autoIn>0||item.autoOut>0||!clip.gainEnvelope.empty()||clip.fadeCurve!=fadeLinear){renderEditedClip(item,start,frames);return;}
  auto& reader=*item.reader;
  const Frame begin=std::max(start,clip.start);
  const Frame end=std::min(start+frames,clip.start+clip.length);
  if(end<=begin||clip.gain==0)return;
  const int count=(int)(end-begin);
  const double ratio=reader.sampleRate/timelineRate*clip.playbackRate;
  const double first=(clip.offset+(begin-clip.start)*clip.playbackRate)*reader.sampleRate/timelineRate;
  const Frame base=(Frame)std::floor(first);
  const int need=(int)std::floor(first-base+(count-1)*ratio)+2;
  const int available=(int)std::min<Frame>(need,std::max<Frame>(0,reader.lengthInSamples-base));
  scratch.clear();
  if(available<=0||!reader.read(&scratch,0,available,base,true,true)){readError=true;return;}
  for(int i=0;i<count;++i){
   const double x=first-base+i*ratio;
   const int index=(int)x;
   const float fraction=(float)(x-index);
   const Frame local=begin+i-clip.start;
   float envelope=1.f;
   if(clip.fadeIn>0)envelope=std::min(envelope,(float)local/(float)clip.fadeIn);
   if(clip.fadeOut>0)envelope=std::min(envelope,(float)(clip.length-1-local)/(float)clip.fadeOut);
   const float gain=clip.gain*envelope;
   for(int channel=0;channel<2;++channel){
    const auto* data=scratch.getReadPointer(reader.numChannels==1?0:channel);
    const float value=(data[index]+fraction*(data[index+1]-data[index]))*gain;
    if(std::isfinite(value))
     trackScratch.addSample(channel,(int)(begin-start)+i,value);
   }
  }
 }

 // Phase 7 realtime clip edits: reverse, clip gain envelope, fade curves and automatic crossfades. Same
 // interpolation as renderClip; no allocation, no locks. A clip without these edits takes the original path, so
 // earlier projects render bit-identically.
 void renderEditedClip(const Item& item,Frame start,int frames){
  const auto& clip=*item.clip;
  auto& reader=*item.reader;
  const Frame begin=std::max(start,clip.start);
  const Frame end=std::min(start+frames,clip.start+clip.length);
  if(end<=begin||clip.gain==0)return;
  const int count=(int)(end-begin);
  const double scale=reader.sampleRate/timelineRate;
  const Frame l0=begin-clip.start;
  // File position (file samples) of clip-relative frame L.
  auto at=[&](Frame local){const double p=clip.reverse?(double)(clip.length-1-local):(double)local;return (clip.offset+p*clip.playbackRate)*scale;};
  const double p0=at(l0),p1=at(l0+count-1);
  const double lo=std::min(p0,p1),hi=std::max(p0,p1);
  const Frame base=(Frame)std::floor(lo);
  const int need=(int)std::floor(hi-base)+2;
  const int available=(int)std::min<Frame>(need,std::max<Frame>(0,reader.lengthInSamples-base));
  scratch.clear();
  if(available<=0||!reader.read(&scratch,0,available,base,true,true)){readError=true;return;}
  const Frame fadeInLength=std::max(clip.fadeIn,item.autoIn),fadeOutLength=std::max(clip.fadeOut,item.autoOut);
  const int inCurve=clip.fadeIn>=item.autoIn?clip.fadeCurve:(int)fadeEqualPower,outCurve=clip.fadeOut>=item.autoOut?clip.fadeCurve:(int)fadeEqualPower;
  for(int i=0;i<count;++i){
   const Frame local=l0+i;
   const double x=at(local)-(double)base;
   const int index=std::clamp((int)x,0,std::max(0,available-1));
   const float fraction=(float)(x-index);
   float envelope=1.f;
   if(fadeInLength>0)envelope=std::min(envelope,fadeShape(inCurve,(float)local/(float)fadeInLength));
   if(fadeOutLength>0)envelope=std::min(envelope,fadeShape(outCurve,(float)(clip.length-1-local)/(float)fadeOutLength));
   float gain=clip.gain*envelope;
   if(!clip.gainEnvelope.empty())gain*=automationAt(clip.gainEnvelope,local,1.f);
   for(int channel=0;channel<2;++channel){
    const auto* data=scratch.getReadPointer(reader.numChannels==1?0:channel);
    const float next=index+1<available?data[index+1]:data[index];
    const float value=(data[index]+fraction*(next-data[index]))*gain;
    if(std::isfinite(value))
     trackScratch.addSample(channel,(int)(begin-start)+i,value);
   }
  }
 }

 void renderBlock(const juce::AudioSourceChannelInfo& info,Frame pos){
  // Crash-safe track effects wait with the read-ahead policy here (export sets Offline itself).
  sandbox::WaitPolicyScope sandboxPolicy(sandbox::waitPolicy()==sandbox::WaitPolicy::Offline?sandbox::WaitPolicy::Offline:sandbox::WaitPolicy::ReadAhead);
  info.clearActiveBufferRegion();
  // Automation snapshot for this block (hazard pointer: the message thread will not free it).
  const AutomationSnapshot* automation=nullptr;
  do{automation=automationPublished.load(std::memory_order_seq_cst);automationHazard.store(automation,std::memory_order_seq_cst);}while(automation!=automationPublished.load(std::memory_order_seq_cst));
  struct HazardRelease{std::atomic<const AutomationSnapshot*>& h;~HazardRelease(){h.store(nullptr,std::memory_order_release);}}hazardRelease{automationHazard};
  if(!automation||automation->tracks.size()!=model.tracks.size())return;
  if(automation->version!=automationSeen){
   if(automationSeen!=0)for(auto& mix:mixes){   // a live edit: glide envelopes and plugin parameters
    mix.envFromGain=mix.lastEnvGain;mix.envFromPan=mix.lastEnvPan;mix.envRampLeft=automationRampFrames;
    mix.laneRampStart=true;mix.laneRampLeft=automationRampFrames;std::fill(mix.laneLast.begin(),mix.laneLast.end(),-1.f);}
   automationSeen=automation->version;}
  std::fill(blockPeaks.begin(),blockPeaks.end(),std::array<float,2>{});
  for(int offset=0;offset<info.numSamples;offset+=renderFrames){
   const int frames=std::min(renderFrames,info.numSamples-offset);
   const Frame start=pos+offset;
   const int timelineDelay=preparedLatency.load(std::memory_order_relaxed);
   bool anySolo=false;
   for(std::size_t i=0;i<mixes.size();++i){
    mixes[i].sampled=trackMix(i);
    anySolo|=mixes[i].sampled.solo&&!model.tracks[i].linked();
   }
   for(std::size_t i=0;i<model.tracks.size();++i){
    const auto& track=model.tracks[i];
    auto& mix=mixes[i];
    const auto& lanes=automation->tracks[i];
    mix.fader.setTargetValue(trackFader(lanes,mix.sampled));
    mix.balance.setTargetValue(trackBalance(lanes,mix.sampled));
    mix.gate.setTargetValue(track.linked()?1.f:trackGate(mix.sampled,anySolo));   // linked: the channel mutes and solos
    if(trackSends)for(int send=0;send<2;++send)
     mix.sendLevels[send].setTargetValue(mix.sampled.sends[send]);
    if((!mix.gate.isSmoothing()&&mix.gate.getCurrentValue()==0.f)
       ||(!mix.fader.isSmoothing()&&mix.fader.getCurrentValue()==0.f)){
     mix.gate.skip(frames);mix.fader.skip(frames);mix.balance.skip(frames);
     if(trackSends)for(auto& level:mix.sendLevels)level.skip(frames);
     if(mix.appliedDelay>0)mix.alignment.configure(0);
     mix.appliedDelay=-1;
     continue;
    }
    const auto first=i==0?0:trackItemEnds[i-1];
    const auto& notes=playNotes[i];
    if(first==trackItemEnds[i]&&(notes.empty()||isInstrumentVoice(track.instrument)))continue;
    const int output=outputStart(i,track);
    if(output>=info.buffer->getNumChannels())continue;
    trackScratch.clear();
    for(auto item=first;item<trackItemEnds[i];++item)renderClip(items[item],start,frames);
    if(!isInstrumentVoice(track.instrument))for(const auto& note:notes){
     const auto begin=std::max(start,note.start);
     const auto end=std::min(start+frames,note.start+note.length);
     for(Frame frame=begin;frame<end;++frame){
      const float value=instrumentSample(track.instrument,note.pitch,frame-note.start,note.length,note.velocity,timelineRate);
      for(int channel=0;channel<2;++channel)
       trackScratch.addSample(channel,(int)(frame-start),value);
     }
    }
    auto& inserts=*track.inserts;
    const int processedLatency=!track.linked()&&trackEffectsPrepared&&processTrackRack(inserts,mix,frames,lanes.plugin,start)?mix.plannedLatency:0;
    mix.laneRampStart=false;mix.laneRampLeft=std::max(0,mix.laneRampLeft-frames);
    // A linked lane is aligned by its channel's own delay compensation, like a live input, so it takes no timeline delay.
    const int trackDelay=track.linked()?0:timelineDelay-processedLatency;
    if(mix.appliedDelay!=trackDelay){
     if(timelineDelay>0)mix.alignment.configure(trackDelay);
     mix.appliedDelay=trackDelay;
    }
    if(trackDelay>0)mix.alignment.process(trackScratch.getWritePointer(0),trackScratch.getWritePointer(1),frames);
    mixTrack(lanes,mix,start-timelineDelay,frames);
    for(int channel=0;channel<2;++channel){
     if(output+channel>=info.buffer->getNumChannels())continue;
     info.buffer->addFrom(output+channel,info.startSample+offset,trackScratch,channel,0,frames);
     blockPeaks[i][channel]=std::max(blockPeaks[i][channel],trackScratch.getMagnitude(channel,0,frames));
    }
    if(trackSends&&trackSendBase()+4<=info.buffer->getNumChannels()){
     for(int send=0;send<2;++send){
      auto& level=mix.sendLevels[send];
      const int outputSend=trackSendBase()+send*2;
      if(level.isSmoothing()){
       auto* left=info.buffer->getWritePointer(outputSend,info.startSample+offset);
       auto* right=info.buffer->getWritePointer(outputSend+1,info.startSample+offset);
       const auto* trackLeft=trackScratch.getReadPointer(0);
       const auto* trackRight=trackScratch.getReadPointer(1);
       for(int frame=0;frame<frames;++frame){
        const float gain=level.getNextValue();
        left[frame]+=trackLeft[frame]*gain;
        right[frame]+=trackRight[frame]*gain;
       }
      }else if(const auto gain=level.getCurrentValue();gain>0.f){
       for(int channel=0;channel<2;++channel)
        info.buffer->addFrom(outputSend+channel,info.startSample+offset,trackScratch,channel,0,frames,gain);
      }
     }
    }
   }
  }
  for(std::size_t i=0;i<trackPeaks.size();++i)
   for(int channel=0;channel<2;++channel)
    trackPeaks[i][channel].store(blockPeaks[i][channel],std::memory_order_relaxed);
 }
};
}
