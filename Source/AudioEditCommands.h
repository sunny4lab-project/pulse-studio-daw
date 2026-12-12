#pragma once
// Phase 7 (ED-P7-01) audio edit commands: one path for the Timeline editor's Audio edit menu, keyboard and tests.
// Cheap edits (reverse, envelope, crossfades, takes and comps) apply at once; analysis and processed edits run
// as background jobs (AudioEditing.h) and are committed on the message thread when they finish, only if the
// arrangement has not changed meanwhile. Every edit goes through Engine::commitEdit, so it can be undone, and
// is refused while the transport plays, LIVE is on or recording runs: live audio is never interrupted.
#include "AudioEngine.h"
namespace pulse::edit {
enum Command{
 cmdReverse=1,cmdNormalise,cmdRemoveSilence,cmdDetectTransients,cmdSplitTransients,cmdQuantise,cmdTimePitch,cmdTempoSync,
 cmdDenoise,cmdSpectralCut,cmdClearProcessing,cmdEnvelopePoint,cmdClearEnvelope,cmdCrossfadeNext,cmdAutoCrossfade,cmdFadeCurve,
 cmdAddTake,cmdCycleTakes,cmdCompTake,cmdAudioToMidi,cmdDrumsToMidi
};
inline juce::String commandName(int c){
 static const char* names[]={"","Reverse","Normalise","Remove silence","Detect transients","Split at transients","Quantise to grid","Time & pitch","Sync to project tempo",
  "Noise reduction","Spectral edit","Remove processing","Clip gain point","Clear clip gain envelope","Crossfade with next clip","Automatic crossfades","Fade curve",
  "Add take","Cycle recording to takes","Comp take","Audio to MIDI (melody)","Audio to MIDI (drums)"};
 return juce::isPositiveAndBelow(c,(int)std::size(names))?juce::String(names[c]):juce::String("Edit");
}
struct Request{
 int track=-1,clip=-1;
 double value=0,value2=0;                 // gain dB, threshold dB, grid beats, bpm, envelope level, crossfade frames, fade curve ...
 Frame from=0,to=0,at=0;                  // timeline frames (comp range, cycle loop, envelope point)
 int take=-1;juce::File file;bool flag=false;
 ClipProcessing processing;               // Time & pitch, noise reduction, spectral edit
};
class Commands {
public:
 explicit Commands(Engine& engine):e(engine){formats.registerBasicFormats();}
 ~Commands(){*alive=false;}
 std::function<void(const juce::String&)> onMessage;   // status text for the user
 std::function<void()> onCommitted;                   // after any edit was applied
 juce::String lastResult;                              // tests: result of the last finished command
 bool busy()const{return pendingJobs>0;}
 void poll(){e.editJobs().poll();}
 void cancel(){e.editJobs().cancelAll();}
 // Starts a command. Returns an error, or empty when it was applied or queued.
 juce::String run(int command,const Request& r){
  if(!e.canEditInserts())return fail("Stop playback, live audio and recording before editing audio.");
  auto s=e.timelineSession();const auto label=commandName(command);
  const bool trackOk=juce::isPositiveAndBelow(r.track,(int)s.tracks.size());
  const bool clipOk=trackOk&&juce::isPositiveAndBelow(r.clip,(int)s.tracks[(size_t)r.track].clips.size());
  auto needClip=[&]{return clipOk?juce::String():juce::String("Select an audio clip.");};
  switch(command){
   case cmdReverse:{if(auto m=needClip();m.isNotEmpty())return fail(m);auto& c=clip(s,r);c.reverse=!c.reverse;return commit(label,std::move(s));}
   case cmdEnvelopePoint:{if(auto m=needClip();m.isNotEmpty())return fail(m);auto& c=clip(s,r);const Frame local=r.at-c.start;
    if(local<0||local>c.length||!std::isfinite(r.value)||r.value<0||r.value>4)return fail("Place the playhead inside the clip; level 0-4.");putAutomation(c.gainEnvelope,local,(float)r.value);return commit(label,std::move(s));}
   case cmdClearEnvelope:{if(auto m=needClip();m.isNotEmpty())return fail(m);clip(s,r).gainEnvelope.clear();return commit(label,std::move(s));}
   case cmdFadeCurve:{if(auto m=needClip();m.isNotEmpty())return fail(m);const int curve=(int)r.value;if(curve<fadeLinear||curve>fadeSCurve)return fail("Invalid fade curve.");clip(s,r).fadeCurve=curve;return commit(label,std::move(s));}
   case cmdAutoCrossfade:{if(!trackOk)return fail("Select a track.");auto& t=s.tracks[(size_t)r.track];t.autoCrossfade=!t.autoCrossfade;return commit(t.autoCrossfade?"Automatic crossfades on":"Automatic crossfades off",std::move(s));}
   case cmdCrossfadeNext:{if(auto m=needClip();m.isNotEmpty())return fail(m);auto& v=s.tracks[(size_t)r.track].clips;const auto& c=v[(size_t)r.clip];int next=-1;
    for(int i=0;i<(int)v.size();++i)if(i!=r.clip&&v[(size_t)i].start>c.start&&(next<0||v[(size_t)i].start<v[(size_t)next].start))next=i;
    if(next<0)return fail("There is no later clip on this track.");
    if(auto m=crossfade(formats,s,r.track,r.clip,next,(Frame)std::llround(r.value>0?r.value:4800.0),r.value2>0?(int)r.value2:(int)fadeEqualPower);m.isNotEmpty())return fail(m);return commit(label,std::move(s));}
   case cmdSplitTransients:{if(auto m=needClip();m.isNotEmpty())return fail(m);if(clip(s,r).transients.empty())return fail("Detect transients first.");if(splitAtTransients(s,r.track,r.clip)==0)return fail("No transients inside the clip.");return commit(label,std::move(s));}
   case cmdAddTake:{if(!trackOk)return fail("Select a track.");const Frame frames=fileFrames(formats,r.file);if(frames<=0)return fail("Cannot read the take file.");
    Take k;k.file=r.file;k.start=std::max<Frame>(0,r.at);k.offset=0;k.length=std::min(frames,timelineLimit-k.start);k.name=r.file.getFileNameWithoutExtension();
    auto& t=s.tracks[(size_t)r.track];if(t.takes.empty())t.autoCrossfade=true;if(auto m=addTakes(formats,t,{k});m.isNotEmpty())return fail(m);return commit(label,std::move(s));}
   case cmdCycleTakes:{if(!trackOk)return fail("Select a track.");const Frame frames=fileFrames(formats,r.file);if(frames<=0)return fail("Cannot read the recording.");
    auto takes=takesFromCycle(r.file,frames,r.at,r.from,r.to-r.from,r.file.getFileNameWithoutExtension());if(takes.empty())return fail("The recording does not cover one loop pass.");
    auto& t=s.tracks[(size_t)r.track];if(auto m=addTakes(formats,t,takes);m.isNotEmpty())return fail(m);return commit(label+" ("+juce::String((int)takes.size())+")",std::move(s));}
   case cmdCompTake:{if(!trackOk)return fail("Select a track.");auto& t=s.tracks[(size_t)r.track];if(!juce::isPositiveAndBelow(r.take,(int)t.takes.size())||r.to<=r.from)return fail("Choose a take and a range.");
    setComp(t,r.take,r.from,r.to);if(auto m=rebuildComp(formats,t);m.isNotEmpty())return fail(m);return commit(label+" "+juce::String(r.take+1),std::move(s));}
   case cmdClearProcessing:{if(auto m=needClip();m.isNotEmpty())return fail(m);auto& c=clip(s,r);if(!c.processing.active())return fail("The clip has no processing.");c=withProcessing(c,{});return commit(label,std::move(s));}
   case cmdNormalise:case cmdRemoveSilence:case cmdDetectTransients:case cmdQuantise:case cmdTimePitch:case cmdTempoSync:case cmdDenoise:case cmdSpectralCut:case cmdAudioToMidi:case cmdDrumsToMidi:
    if(auto m=needClip();m.isNotEmpty())return fail(m);
    return startJob(command,label,r,std::move(s));
   default:return fail("Unknown edit.");
  }
 }
private:
 static AudioClip& clip(TimelineSession& s,const Request& r){return s.tracks[(size_t)r.track].clips[(size_t)r.clip];}
 juce::String fail(const juce::String& m){lastResult=m;if(onMessage)onMessage(m);return m;}
 juce::String commit(const juce::String& label,TimelineSession next){
  if(auto error=e.commitEdit(label,std::move(next));error.isNotEmpty())return fail(error);
  lastResult.clear();if(onMessage)onMessage(label+" done. Undo: Ctrl/Cmd+Z");if(onCommitted)onCommitted();return {};
 }
 // Background part: works on a copy of the session; the result is committed on the message thread if nothing changed.
 juce::String startJob(int command,const juce::String& label,const Request& r,TimelineSession s){
  const auto revision=e.editHistory.changes();const auto before=s.tracks[(size_t)r.track].clips[(size_t)r.clip];
  const auto tempo=e.tempo();
  auto result=std::make_shared<TimelineSession>(std::move(s));auto message=std::make_shared<juce::String>();
  auto jobFormats=std::make_shared<juce::AudioFormatManager>();jobFormats->registerBasicFormats();
  Jobs::Job j;j.label=label;
  j.work=[command,r,result,message,jobFormats,tempo](JobContext& ctx)->juce::String{
   auto& s=*result;auto& f=*jobFormats;auto& c=s.tracks[(size_t)r.track].clips[(size_t)r.clip];
   switch(command){
    case cmdNormalise:{float g=1;if(auto m=normaliseGain(f,c,r.value!=0?(float)r.value:-1.f,g);m.isNotEmpty())return m;c.gain=g;*message="Clip gain "+juce::String(juce::Decibels::gainToDecibels(g),1)+" dB";return {};}
    case cmdRemoveSilence:{SilenceOptions o;if(r.value!=0)o.thresholdDb=(float)r.value;o.closeGaps=r.flag;int pieces=0;if(auto m=removeSilence(f,s,r.track,r.clip,o,pieces);m.isNotEmpty())return m;*message=juce::String(pieces)+" parts kept";return {};}
    case cmdDetectTransients:{AudioBuffer<float> a;if(auto m=loadAudio(f,c.file,a);m.isNotEmpty())return m;TransientOptions o;if(r.value>0)o.sensitivity=(float)r.value;
     c.transients=detectTransients(a,o,&ctx);if(ctx.cancel.load())return "Cancelled.";*message=juce::String((int)c.transients.size())+" transients";return {};}
    case cmdQuantise:{AudioBuffer<float> a;if(auto m=loadAudio(f,c.original(),a);m.isNotEmpty())return m;auto t=c.transients.empty()?detectTransients(a,{},&ctx):c.transients;AudioClip next;
     if(auto m=quantiseTransients(c,a.getNumSamples(),t,r.value>0?r.value:.25,tempo,next);m.isNotEmpty())return m;c=next;return renderClipProcessing(f,c,&ctx);}
    case cmdTimePitch:case cmdDenoise:case cmdSpectralCut:{
     auto p=c.processing;
     if(command==cmdTimePitch){p.stretch=r.processing.stretch;p.pitchSemitones=r.processing.pitchSemitones;if(r.processing.stretch!=c.processing.stretch)p.warp.clear();}
     if(command==cmdDenoise){p.denoiseDb=r.processing.denoiseDb;p.noiseStart=r.processing.noiseStart;p.noiseLength=r.processing.noiseLength;}
     if(command==cmdSpectralCut)for(auto& cut:r.processing.cuts)p.cuts.push_back(cut);
     const Frame frames=fileFrames(f,c.original());if(auto m=processingError(p,frames);m.isNotEmpty())return m;
     c=withProcessing(c,p);return renderClipProcessing(f,c,&ctx);}
    case cmdTempoSync:{AudioClip next;if(auto m=tempoSync(c,fileFrames(f,c.original()),r.value,tempo,next);m.isNotEmpty())return m;c=next;return renderClipProcessing(f,c,&ctx);}
    case cmdAudioToMidi:case cmdDrumsToMidi:{MidiOptions o;o.drums=command==cmdDrumsToMidi;std::vector<MidiNote> notes;if(auto m=audioToMidi(f,c,o,notes,&ctx);m.isNotEmpty())return m;
     if(notes.empty())return "No notes found.";TimelineTrack t;t.name=s.tracks[(size_t)r.track].name+(o.drums?" drums MIDI":" MIDI");t.notes=std::move(notes);t.bus=s.tracks[(size_t)r.track].bus;
     *message=juce::String((int)t.notes.size())+" notes";s.tracks.insert(s.tracks.begin()+r.track+1,std::move(t));return {};}
    default:return "Unknown edit.";
   }
  };
  std::weak_ptr<bool> token=alive;
  j.done=[this,token,label,revision,before,r,result,message](const juce::String& error){
   if(token.expired()||!*token.lock())return;
   --pendingJobs;
   if(error.isNotEmpty()){fail(label+": "+error);return;}
   auto now=e.timelineSession();
   const bool same=e.editHistory.changes()==revision&&juce::isPositiveAndBelow(r.track,(int)now.tracks.size())&&juce::isPositiveAndBelow(r.clip,(int)now.tracks[(size_t)r.track].clips.size())
     &&[&]{const auto& c=now.tracks[(size_t)r.track].clips[(size_t)r.clip];return c.file==before.file&&c.start==before.start&&c.offset==before.offset&&c.length==before.length&&c.processing==before.processing;}();
   if(!same){fail(label+": the arrangement changed while processing; nothing was applied.");return;}
   if(!e.canEditInserts()){fail(label+": stop playback and recording, then run it again (nothing was applied).");return;}
   if(commit(label,*result).isEmpty()&&message->isNotEmpty()&&onMessage)onMessage(label+" done: "+*message+". Undo: Ctrl/Cmd+Z");
  };
  ++pendingJobs;e.editJobs().add(std::move(j));
  lastResult.clear();if(onMessage)onMessage(label+" running in the background...");return {};
 }
 Engine& e;juce::AudioFormatManager formats;std::shared_ptr<bool> alive=std::make_shared<bool>(true);int pendingJobs=0;
};
}
