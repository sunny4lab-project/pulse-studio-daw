#pragma once
#include "PluginSafety.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <array>
#include <algorithm>
#include "Dsp.h"
#include "CallbackDeadline.h"
#include "SpectrumCapture.h"
#include "ToneDSP.h"
#include "BroadcastEq.h"
#include "StemSource.h"
#include "TimelineSource.h"
#include "LinkedReadAhead.h"
#include "ProductionTracks.h"
#include "AudioEditing.h"
#include "MixIntelligence.h"
#include "OutputMix.h"
#include "AudioChannelConfig.h"
#include "UniversalRouting.h"
#include "ControlRoom.h"
#include "InsertRack.h"
#include "MultitrackRecorder.h"
#include "TrackRecorder.h"
#include "MasterDSP.h"
#include "BroadcastTruePeakLimiter.h"
#include "BroadcastBusDynamics.h"
#include "SendEffects.h"
#include "MixerTopology.h"
#include "PluginSandbox.h"
#include "SessionMarkers.h"
#include "LaunchQuantize.h"
#include "BroadcastAutomation.h"
#include "LiveInstrument.h"
#include "StageProfile.h"
#include "PluginLatencyCache.h"
#include "PerformanceSet.h"
#include "MidiLatency.h"
#include "MonitorMix.h"
#include "HardwareInsert.h"
#include "ChannelSpectrum.h"
#include "ChannelColours.h"
#include "AdvancedRouting.h"
#include "BroadcastInventory.h"
#include "ChannelLayout.h"
#include <atomic>
#include <cmath>
#include <optional>
#include <thread>
#include <chrono>
using namespace juce;
constexpr int B=pulse::busCount;
static String busName(int b){switch(b){case 0:return "Drums";case 1:return "Instruments";case 2:return "Vocals";case 3:return "Other";default:return "Bus "+String(b+1);}}
struct BroadcastChannel {
 std::atomic<float> broadcastReverbSend{0.f},broadcastDelaySend{0.f};
 std::atomic<float> aiBroadcastGain{1.f};   /* AI Mix offset on the broadcast channel only (AutoMixEngine.h) */
 std::atomic<int> aiBroadcastState{0};      /* AI Mix ownership shown on the broadcast row (AutoMixHost.h) */
 float broadcastReverbSmooth=0.f,broadcastDelaySmooth=0.f;
 String broadcastName;std::shared_ptr<pulse::InsertRack> inserts;std::atomic<int> bus{3}, source{-1}, rightSource{-1}; float broadcastSmooth=0.f,independentBroadcastSmooth=0.f;std::atomic<int> broadcastSource{-2},broadcastRightSource{-1},broadcastBus{9};std::atomic<bool> broadcastSolo{false};std::atomic<float> broadcastPostL{0},broadcastPostR{0};std::atomic<float> broadcastInputPeak{0.f};std::atomic<float> broadcastGain{0.f},broadcastPan{0.f},broadcastPeak{0.f};std::atomic<bool> broadcastMute{false},broadcastLock{false};std::atomic<int> mixRole{1};std::atomic<std::uint32_t> customColour{0xffb6c8d9u};std::atomic<bool> automaticColour{true};
 /* Phase 12 Broadcast inventory (BroadcastInventory.h). uid: stable channel id. originUid: the Main channel an unlinked or
    retained Broadcast channel came from. broadcastPresent: in the Broadcast mixer (false fades the channel out).
    broadcastSynced: follows its Main channel per the sync settings. broadcastExcluded: removed by the operator, so Auto
    Sync does not recreate it. broadcastOrphan: source lost when its Main channel was deleted. broadcastSourceMissing and
    broadcastAudible are written by the audio thread. broadcastColour: own colour (0 = use customColour). */
 std::uint32_t uid=0,originUid=0;
 std::atomic<bool> broadcastPresent{true},broadcastSynced{true},broadcastExcluded{false},broadcastOrphan{false},broadcastRetiring{false};bool broadcastLossReported=false;   /* message thread */
 std::atomic<bool> broadcastSourceMissing{false},broadcastAudible{false};
 std::atomic<std::uint32_t> broadcastColour{0}; };
struct Channel : BroadcastChannel {std::atomic<float> aiGain{1.f};std::atomic<int> aiState{0};/* AI Mix offset and ownership on the FOH channel only */pulse::MixSpectrum spectrum;std::array<std::atomic<float>,3> bandEnergy{{0.f,0.f,0.f}};std::atomic<float> inputPower{0}; std::atomic<float> gain{0.25f}, pan{0}, peak{0}, postPeak{0}, postL{0},postR{0}, hp{0}, threshold{-18}, ratio{1};  pulse::StripDSP dsp, rightDsp; pulse::ToneDSP toneLeft,toneRight; bool processingActive=false; std::array<std::atomic<float>,pulse::eqBandCount> eqFreq{{120.f,1000.f,6500.f,60.f,250.f,500.f,2500.f,12000.f}},eqGain{{0.f,0.f,0.f,0.f,0.f,0.f,0.f,0.f}},eqQ{{.8f,1.f,.8f,1.f,1.f,1.f,1.f,1.f}};std::atomic<float> trimDb{0},lowPass{0},attackShape{0},saturation{0},limitDb{0},compAttack{5.3f},compRelease{79.6f};std::atomic<bool> polarity{false},channelLimit{false},recordArm{false};std::atomic<int> dca{-1};std::atomic<float> gateThreshold{-80.f},deessThreshold{-80.f};std::atomic<bool> toneBypass{false};
 pulse::ToneSettings toneSettings() const {pulse::ToneSettings t;for(int i=0;i<pulse::eqBandCount;++i){t.frequency[i]=eqFreq[i].load();t.gain[i]=eqGain[i].load();t.q[i]=eqQ[i].load();}t.gate=gateThreshold.load();t.deess=deessThreshold.load();t.bypass=toneBypass.load();t.lowPass=lowPass.load();t.attackShape=attackShape.load();t.saturation=saturation.load();t.limit=channelLimit.load();t.limitDb=limitDb.load();return t;}
  std::atomic<bool> mute{false}, solo{false};   // Phase 1 corrective: new Main channels start unmuted (no input until patched; clicks are prevented by ramps)
 std::atomic<bool> removing{false};   /* Phase 12: fading out before a live removal */
 int syncedMainSource=-3,syncedMainRight=-3;   /* Phase 1 audit (P1-AUD-01): Main input last copied to the counterpart; -3 = not seen yet. Message thread. */
 std::atomic<int> keySource{-1};   /* Phase 4: compressor sidechain key input (-1 = the channel itself) */
 /* Phase 2 (P2-IEM-01): send level and pan into each musician monitor mix (MonitorMix.h). Atomics written by the message
    thread; iemAppliedL/R and iemBlock belong to the audio thread (ramped gains, block in which the channel tap was mixed). */
 std::array<std::atomic<float>,pulse::iem::maxMixes> iemSend{},iemPan{};
 std::array<float,pulse::iem::maxMixes> iemAppliedL{},iemAppliedR{};std::uint32_t iemBlock=0; };
class Engine : public AudioIODeviceCallback {
public:
 pulse::StableList<Channel> ch;
 pulse::bcinv::PublishedList<BroadcastChannel,pulse::bcinv::poolCapacity> independentBroadcast; std::atomic<float> master{0.5f}, peak{0}; std::atomic<bool> enabled{false};
 pulse::CallbackDeadline callbackDeadline;
 pulse::SpectrumCapture masterSpectrum;
 float broadcastAutoCutDb=6.f,broadcastAutoBoostDb=3.f; // Message-thread settings.
 pulse::SessionMarkers markers; // session markers (message thread only; no audio impact)
 pulse::spectrum::Capture channelCapture; /* one channel at a time, for the AI Engineer FFT */
 /* Instrument rack: independent live instruments (slots 0..7, heap-allocated), each with its own
    MIDI input assignment, virtual inputs LiveInstrument::inputFor(slot), Arrangement track and
    optional crash-safe hosting. `instrument` is slot 0 (the original single live instrument). */
 std::array<std::unique_ptr<pulse::LiveInstrument>,pulse::instrumentSlots> instruments=[]{std::array<std::unique_ptr<pulse::LiveInstrument>,pulse::instrumentSlots> a;for(auto& i:a)i=std::make_unique<pulse::LiveInstrument>();return a;}();
 pulse::LiveInstrument& instrument=*instruments[0];
 pulse::LiveInstrument& instrumentSlot(int k){return *instruments[(size_t)std::clamp(k,0,pulse::instrumentSlots-1)];}
 bool anyInstrumentLoaded()const{for(auto& i:instruments)if(i->loaded())return true;return false;}
 // Routes each MIDI message to the instruments whose input assignment matches (MIDI thread).
 pulse::midilatency::Meter midiLatency;
 std::atomic<bool> performanceProgramChange{false};std::atomic<int> pendingPerformanceSet{-1};std::vector<pulse::perform::Set> performanceSets;int activePerformanceSet=-1;   /* Phase 9 live performance (LivePerformance.h) */
 std::atomic<unsigned> fohRecalls{0},broadcastRecalls{0};   /* scene / cue recalls: fader moves the AI treats as automation */
 struct MidiRouter final:MidiInputCallback{Engine& e;explicit MidiRouter(Engine& engine):e(engine){}
  void handleIncomingMidiMessage(MidiInput* source,const MidiMessage& m)override{
   if(e.midiLatency.received(m,Time::getMillisecondCounterHiRes()))return;   /* latency probe: never reaches an instrument */
   const juce::int64 h=source?source->getIdentifier().hashCode64():0;
   if(m.isProgramChange()&&e.performanceProgramChange.load()){e.pendingPerformanceSet.store(m.getProgramChangeNumber());return;}   /* Phase 9: program change recalls a performance set */
   for(auto& i:e.instruments)if(i->acceptsMidi(h,m)){i->midiSeen.fetch_add(1,std::memory_order_relaxed);if(i->loaded()){MidiMessage routed(m);if(i->perform.route(routed))i->collector.addMessageToQueue(routed);}}}
 } midiRouter{*this};
 pulse::bcauto::Lanes broadcastAutomation; int broadcastAutomationMode=0; /* message thread only; see BroadcastAutomation.h */
 pulse::bcauto::Lanes broadcastMixAutomation; /* broadcast buses 0..B-1 and the broadcast master (lane B); same modes; message thread only */
 /* Phase 1 corrective (P1-ARCH-01): the Broadcast mixer has its own master output. It no longer rides on AUX 1 and
    needs no feed switch or arming: with a running device it always processes its channels.
    broadcastPair: Broadcast Master output (-1 = No output: processed in an internal pair that never reaches the driver).
    broadcastMasterGain: programme output gain after the limiter (<= 0 dB). broadcastMasterMute: ramped on the audio thread.
    broadcastAvailable: the assigned physical output is on the device and not claimed by another destination this block. */
 std::atomic<int> broadcastPair{-1};std::atomic<float> broadcastMasterGain{1.f},broadcastOutputPeak{0.f};std::atomic<bool> broadcastMasterMute{false},broadcastAvailable{false};
 float broadcastMasterApplied=-1.f;int blockBroadcastPair=-1,lastBroadcastDestPair=-1;   // audio thread
 bool broadcastHasPhysicalOutput()const{return broadcastPair.load()>=0;}
 std::atomic<int> broadcastDelayMs{0};static constexpr int maxBroadcastDelayMs=500;std::atomic<int> projectBpm{120},projectBeats{4};
 /* Tempo changes after bar 1 (message thread); the base tempo and meter stay in projectBpm/projectBeats.
    tempo() is the full map; the audio thread reads tempoShared (click). See LaunchQuantize.h. */
 pulse::launch::TempoMap tempoChanges;pulse::launch::SharedTempo tempoShared;pulse::launch::TempoMap clickTempo;
 pulse::launch::TempoMap tempo()const{auto m=tempoChanges;m.bpm=(double)std::max(1,projectBpm.load());m.beatsPerBar=std::max(1,projectBeats.load());return m;}
 std::uint32_t tempoRevision=0;void publishTempo(){tempoShared.write(tempoChanges);++tempoRevision;syncAutomationTempo();}
 /* Tempo-relative Broadcast lanes follow the tempo map (message thread). */
 void syncAutomationTempo(){const auto m=tempo();broadcastAutomation.setTempo(m);broadcastMixAutomation.setTempo(m);}
 bool setTempoChange(int bar,double bpm,int beats){if(!tempoChanges.set(bar,bpm,beats))return false;publishTempo();return true;}
 bool removeTempoChange(int bar){if(!tempoChanges.remove(bar))return false;publishTempo();return true;}
 void setTempoChanges(const pulse::launch::TempoMap& m){tempoChanges=m;tempoChanges.bpm=120;tempoChanges.beatsPerBar=4;publishTempo();}
 pulse::launch::PendingCue launchCue; std::atomic<int> launchQuantize{0}; /* see LaunchQuantize.h / CueLauncher.h */std::atomic<bool> playbackClick{false},stereoRecording{false};
 std::atomic<bool> broadcastEqEnabled{false};std::array<std::atomic<float>,pulse::BroadcastEq::bands> broadcastEqGain{};pulse::BroadcastEq broadcastEq;
 /* Broadcast bus compressor (two-band, ahead of the limiter; BroadcastBusDynamics.h). Off by default; settings may change while on air. */
 pulse::BroadcastBusDynamics broadcastDynamics;bool broadcastDynamicsWasActive=false;std::atomic<bool> broadcastDynamicsEnabled{false};
 std::atomic<float> broadcastDynamicsLowThresholdDb{-18.f},broadcastDynamicsGlueThresholdDb{-18.f},broadcastDynamicsMakeupDb{0.f};
 std::atomic<float> broadcastDynamicsLowReductionDb{0},broadcastDynamicsGlueReductionDb{0}; /* largest reduction since the display last read it (dB, >= 0) */
 void setBroadcastDynamics(bool on,float lowThresholdDb,float glueThresholdDb,float makeupDb){
  pulse::BroadcastBusDynamics::Settings s;s.enabled=on;s.lowThresholdDb=lowThresholdDb;s.glueThresholdDb=glueThresholdDb;s.makeupDb=makeupDb;s=pulse::BroadcastBusDynamics::sanitise(s);
  broadcastDynamicsLowThresholdDb=s.lowThresholdDb;broadcastDynamicsGlueThresholdDb=s.glueThresholdDb;broadcastDynamicsMakeupDb=s.makeupDb;broadcastDynamicsEnabled=on;}
 std::atomic<float> broadcastLimiterReductionDb{0};
 /* ---- Broadcast Program Master (docs/BROADCAST_OUTPUT.md) ----
    Program chain on the Broadcast Master buffers: buses -> [pre tap] -> input gain -> EQ -> master rack -> compressor -> limiter (ceiling)
    -> [program tap, recorder] -> Broadcast Master gain and mute (<= 0 dB) -> A/V delay -> Broadcast 2/3 copies -> destination trim/mono/mute.
    Since Phase 1 corrective the chain runs on the Broadcast Master pair (broadcastPair or an internal pair), never on AUX 1. */
 std::atomic<float> broadcastInputGainDb{0.f},broadcastCeilingDb{-1.f};float broadcastInputApplied=1.f;
 static constexpr float minBroadcastCeilingDb=-9.f,maxBroadcastCeilingDb=-.1f,minBroadcastInputDb=-24.f,maxBroadcastInputDb=12.f;
 std::atomic<bool> broadcastQualityMode{false},resetBroadcastMeters{false};
 std::atomic<float> broadcastLoudnessTargetLufs{-16.f};   /* operator target shown on the Program Master (message thread) */   /* Quality mode: latency plug-ins allowed on the Program Master rack only */
 std::atomic<float> broadcastLimiterCurrentDb{0},broadcastGlueCurrentDb{0};   /* this block's reduction, for the AI loudness guard (never reset by the display) */
 std::atomic<float> broadcastPrePeakL{0},broadcastPrePeakR{0},broadcastProgramPeakL{0},broadcastProgramPeakR{0},broadcastMomentaryLufs{-100.f};
 /* Destinations: 0 = Broadcast Master output, 1..2 = optional Broadcast copies. Trim never boosts, so true-peak protection holds. */
 static String defaultDestinationName(int d){return d==0?String("Broadcast Master"):"Broadcast copy "+String(d);}
 static constexpr int destinationCount=1+2;
 struct Destination{std::atomic<float> trim{1.f},peakL{0.f},peakR{0.f};std::atomic<bool> mute{false},mono{false},clip{false},active{false};float applied=1.f;juce::String name;};
 std::array<Destination,destinationCount> destinations;
 /* Control Room: monitoring only. It writes its own output pair and never changes a transmitted or FOH sample. */
 enum MonitorSource{monitorPreMaster=0,monitorProgram=1,monitorDestination=2,monitorReturn=3,monitorMainPre=4,monitorMain=5,monitorSourceCount=6};
 std::atomic<int> monitorPair{-1},monitorSource{monitorProgram},monitorDestinationIndex{0},cueTarget{-1},returnLeft{-1},returnRight{-1};   /* cueTarget: broadcast channel index, or cueBusBase+bus */
 static constexpr int cueBusBase=100000;
 std::atomic<bool> cueAfl{false},monitorDim{false},monitorMute{false},monitorMono{false},monitorAvailable{false};
 std::atomic<float> monitorLevel{.5f},monitorPeakL{0},monitorPeakR{0},returnPeakL{0},returnPeakR{0};float monitorApplied=0.f;
 /* Phase 3 Control Room, extending the monitoring above. Speaker A is monitorPair; B and C are further speaker pairs; one
    speaker set plays at a time. The headphone pair has its own level and mute. A cue (PFL / AFL) always reaches the
    headphones and reaches the speakers unless cueToSpeakers is off. Main mixer channels and buses can be cued too.
    Everything here writes only Control Room pairs and Control Room state. */
 std::array<std::atomic<int>,pulse::cr::speakerCount-1> extraSpeakerPair{{-1,-1}};
 std::atomic<int> activeSpeaker{0},headphonePair{-1},monitorReferenceSpl{79};
 static constexpr int cueMainChannelBase=200000,cueMainBusBase=300000;
 std::atomic<bool> headphoneMute{false},headphoneAvailable{false},cueToSpeakers{true};
 std::array<std::atomic<bool>,pulse::cr::speakerCount> speakerAvailable{};
 std::atomic<float> headphoneLevel{.5f},headphonePeakL{0},headphonePeakR{0},monitorDimDb{-20.f},monitorReferenceDb{-10.f};
 float headphoneApplied=0.f;int lastSpeaker=-1;
 pulse::cr::CorrelationMeter monitorCorrelation;
 /* PFL fallback (audio thread only): a cue-only copy of one channel's tone / dynamics state, used when the mix skipped
    the cued channel this block. Seeded from the channel's own state, never written back. */
 pulse::StripDSP cueDsp,cueRightDsp;pulse::ToneDSP cueToneLeft,cueToneRight;int cueStripChannel=-1;
 std::array<pulse::cr::MonitorPreset,pulse::cr::presetCount> monitorPresets;   // message thread only
 AudioBuffer<float> programPre,programPost,cueBuffer,mainPre;bool cueWritten=false,programTapped=false,mainPreTapped=false; /* largest broadcast limiter gain reduction since the display last read it (dB, >= 0) */
 std::atomic<float> broadcastLeftPeak{0},broadcastRightPeak{0},broadcastShortLufs{-100},broadcastIntegratedLufs{-100},broadcastTruePeakEstimate{0};
 std::array<AudioBuffer<float>,B> broadcastBuses;std::array<std::atomic<float>,B> busAiGain{},broadcastBusAiGain{};   /* AI Mix group offsets, FOH and Broadcast separately */
 std::array<std::atomic<float>,B> broadcastBusGain{},broadcastBusL{},broadcastBusR{};std::array<std::atomic<bool>,B> broadcastBusMute{},broadcastBusSolo{};pulse::LoudnessMeter broadcastLoudness{false}; bool broadcastMeterActive=false;
 pulse::StereoAlignDelay broadcastAVDelay;int broadcastDelayLastSamples=-1;bool broadcastDelayWasActive=false;
 pulse::SendEffects broadcastSends{true};
 AudioDeviceManager devices; AudioFormatManager formats; AudioTransportSource transport; TimeSliceThread disk{"Recording disk"}, stemDisk{"Stem read ahead"};
 pulse::MultitrackRecorder multitrack{disk};pulse::MultitrackRecorder broadcastRecorder{disk};/* processed Broadcast program, stereo */pulse::TrackRecorder trackRecorder{disk};static constexpr int dcaCount=8;std::array<std::atomic<float>,dcaCount> dcaGain{};std::array<std::atomic<bool>,dcaCount> dcaMute{}; pulse::SendEffects sends; pulse::MasterLimiter limiter;pulse::BroadcastTruePeakLimiter broadcastLimiter;bool broadcastLimiterWasActive=false;pulse::LoudnessMeter loudness;
 std::atomic<bool> limiterEnabled{false},resetLoudness{false};std::atomic<float> limiterCeiling{-1.f},limiterRelease{100.f},limiterReduction{0.f},momentaryLufs{-100.f},shortLufs{-100.f},integratedLufs{-100.f},estimatedTruePeak{0.f};
 /* The transport's read-ahead is owned here (same size and thread JUCE would use) so the audio
   callback can tell, before the live instrument renders, whether the transport will advance
   this block: on a read-ahead miss the transport holds its position and the instrument must too. */
 std::unique_ptr<pulse::LinkedReadAhead> linkedReader; pulse::LinkedReadAhead* linkedLive=nullptr;
 std::unique_ptr<BufferingAudioSource> readAhead;std::atomic<BufferingAudioSource*> readAheadLive{nullptr};SpinLock readAheadLock;
 void setTransportSource(PositionableAudioSource* s,double sourceRate=0,int channels=2){
  transport.setSource(nullptr);{const SpinLock::ScopedLockType l(readAheadLock);readAheadLive=nullptr;linkedLive=nullptr;}readAhead.reset();linkedReader.reset();
  if(!s)return;
  if(s==timeline.get()&&timeline->laneCount()>0&&!s->isLooping()){
   linkedReader=std::make_unique<pulse::LinkedReadAhead>(*s,stemDisk,channels);
   transport.setSource(linkedReader.get(),0,nullptr,sourceRate,channels);
   const SpinLock::ScopedLockType lock(readAheadLock);linkedLive=linkedReader.get();return;
  }
  readAhead=std::make_unique<BufferingAudioSource>(s,stemDisk,false,16384,channels);
  transport.setSource(readAhead.get(),0,nullptr,sourceRate,channels);
  const SpinLock::ScopedLockType l(readAheadLock);readAheadLive=readAhead.get();}
 /* True when playing and the next n device samples are not fully in the read-ahead yet. */
 bool transportMayHold(int n){
  if(!transport.isPlaying())return false;
  const SpinLock::ScopedTryLockType l(readAheadLock);
  if(l.isLocked()&&linkedLive)return !linkedLive->ready(n);
  auto* b=readAheadLive.load();if(!l.isLocked()||!b||b->getTotalLength()<=0)return false;
  /* The transport holds only on a total miss (nothing buffered at the play position);
     a partial miss still advances, so ask about the first sample only. */
  ignoreUnused(n);AudioBuffer<float> none;AudioSourceChannelInfo info(&none,0,1);return !b->waitForNextAudioBlockReady(info,0);}
 std::unique_ptr<pulse::StemSource> reader;std::unique_ptr<pulse::TimelineSource> timeline,clipLoop;double loopReturnCursor=0;std::atomic<unsigned> arrangementMask{0};std::atomic<bool> analyzeMix{false},aiAnalysis{false};/* aiAnalysis: Phase 5 AI mixing also uses the one-channel FFT capture (ProMixHost.h) */std::array<pulse::StereoAlignDelay,B> arrangementAlign;std::array<int,B> arrangementDelay{},arrangementLast{}; std::array<std::atomic<float>,pulse::stemCount> stemTrims{}; std::array<std::atomic<bool>,pulse::stemCount> stemMutes{}; Array<File> stemFiles; std::atomic<float> rms{0}; std::atomic<unsigned> clippedBlocks{0}; std::unique_ptr<AudioFormatWriter::ThreadedWriter> writer; CriticalSection recordLock; std::atomic<unsigned> missedWrites{0}; std::atomic<double> rate{48000}; AudioBuffer<float> playback; std::array<AudioBuffer<float>,B> buses; std::array<std::atomic<float>,B> busGain{}, busPeak{},busLeft{},busRight{},busPan{};std::array<std::atomic<bool>,B> busMute{},busSolo{};std::atomic<float> masterLeft{0},masterRight{0};std::atomic<bool> masterMute{false};
 std::array<std::atomic<float>,B*pulse::auxMixCount> auxSend{}; std::array<std::atomic<float>,pulse::auxMixCount> auxGain{},auxPeak{}; std::array<std::atomic<bool>,pulse::auxMixCount> auxAvailable{};   /* Phase 1: no arming; an assigned, free AUX output plays */
 float getAuxSend(int bus,int mix) const noexcept {return auxSend[bus*pulse::auxMixCount+mix].load();}
 AudioPluginFormatManager pluginFormats; pulse::StableList<pulse::InsertRack> channelInserts;std::array<pulse::InsertRack,B> busInserts,broadcastBusInserts;pulse::InsertRack masterInserts,broadcastInserts;
 int channelCount()const{return ch.size();}
 // ---- Phase 4A unified production tracks (ProductionTracks.h, docs/PHASE4A_TRACKS.md) ----
 // A Main channel and its Arrangement track share one identity: the channel's stable uid, stored on the track as
 // channelUid. When the arrangement plays, each linked track with media renders into its own stereo lane of `playback`
 // (TimelineSource::enableChannelLanes), and the callback adds that lane to the channel's live input before the strip,
 // so the strip's trim, EQ, dynamics, inserts, fader, pan, mute, solo and bus apply once. Lanes are mapped on the
 // message thread while the transport is stopped (channel edits are refused while it plays).
 std::array<std::atomic<int>,pulse::mixerChannelCapacity> channelLanePlusOne{};   // lane + 1 per channel index (0 = none)
 std::atomic<int> laneChannelBase{0};int playbackLaneChannels=0;AudioBuffer<float> laneInput;
 int channelIndexOf(std::uint32_t uid)const{if(!uid)return -1;for(int i=0;i<channelCount();++i)if(ch[i].uid==uid)return i;return -1;}
 int channelLaneOf(int c)const noexcept{return c>=0&&c<(int)channelLanePlusOne.size()?channelLanePlusOne[(size_t)c].load(std::memory_order_relaxed)-1:-1;}
 void clearChannelLanes()noexcept{for(auto& l:channelLanePlusOne)l.store(0,std::memory_order_relaxed);}
 int mappedLaneCount()const noexcept{int n=0;for(auto& l:channelLanePlusOne)n+=l.load(std::memory_order_relaxed)>0?1:0;return n;}
 bool preparePlaybackLanes(const pulse::TimelineSource* src){
  clearChannelLanes();
  if(!src)return true;
  const int need=src->playbackChannelCount();
  playbackLaneChannels=std::max(playbackLaneChannels,need-2*(B+3));   // kept for later device starts (bounded by maxArrangementLanes)
  if(need>playback.getNumChannels()){
   AudioBuffer<float> bigger(need,std::max(1,playback.getNumSamples()));bigger.clear();
   if(!runAtBlockBoundary([&]{std::swap(playback,bigger);}))return false;}   // the old buffer is freed here, not on the audio thread
  laneChannelBase.store(src->laneBase(),std::memory_order_relaxed);
  const auto& tracks=src->session().tracks;
  for(std::size_t i=0;i<tracks.size();++i){const int lane=src->laneOfTrack(i);if(!tracks[i].linked()||lane<0)continue;
   const int c=channelIndexOf(tracks[i].channelUid);if(c>=0&&c<(int)channelLanePlusOne.size())channelLanePlusOne[(size_t)c].store(lane+1,std::memory_order_relaxed);}
  return true;
 }
 // Remaps lanes after a channel was removed or moved (message thread, transport stopped).
 void relinkLanes(){if(timeline&&!clipLoop&&timeline->getTotalLength()>0)preparePlaybackLanes(timeline.get());else clearChannelLanes();}
 // Audio thread. The channel's input this block: the live input as before, plus its arrangement lane while the
 // transport plays. A live mono input stays mono (the lane is folded to mono); a channel with no input plays its lane
 // in stereo. Returns false when the channel has neither.
 // With LIVE off (enabled false) a channel playing its lane hears only the lane: the arrangement plays as before
 // LIVE was needed, and live inputs stay closed. laneOn tells the caller the channel passes audio for its lane.
 bool channelInput(int c,const Channel& s,const float* const* in,int ni,int n,bool lanesPlaying,const float*& x,const float*& xr,int& rs,bool& laneOn)noexcept{
  laneOn=false;const int src=s.source.load();rs=s.rightSource.load();
  x=in&&src>=0&&src<ni?in[src]:nullptr;xr=x&&rs>=0&&rs<ni?in[rs]:nullptr;
  const int lane=lanesPlaying?channelLaneOf(c):-1;const int first=laneChannelBase.load(std::memory_order_relaxed)+2*lane;
  if(lane<0||first+1>=playback.getNumChannels()||n>laneInput.getNumSamples()||n>playback.getNumSamples())return x!=nullptr;
  const float* a=playback.getReadPointer(first);const float* b=playback.getReadPointer(first+1);laneOn=true;
  if(!enabled.load(std::memory_order_relaxed)){x=nullptr;xr=nullptr;}
  if(!x){x=a;xr=b;if(rs<0)rs=0;return true;} // lane already has stereo storage
  auto* l=laneInput.getWritePointer(0);auto* r=laneInput.getWritePointer(1);
  if(x&&rs<0){for(int i=0;i<n;++i)l[i]=x[i]+.5f*(a[i]+b[i]);x=l;xr=nullptr;return true;}
  for(int i=0;i<n;++i){l[i]=(x?x[i]:0.f)+a[i];r[i]=(xr?xr[i]:0.f)+b[i];}
  x=l;xr=r;if(rs<0)rs=0;return true;
 }
 static constexpr int maxIndependentBroadcastTracks=pulse::bcinv::poolCapacity;
 int broadcastChannelCount()const{return channelCount()+independentBroadcast.size();}
 bool isIndependentBroadcast(int index)const{return index>=channelCount()&&index<broadcastChannelCount();}
 BroadcastChannel& broadcastChannel(int index){
  return isIndependentBroadcast(index)?independentBroadcast[index-channelCount()]:static_cast<BroadcastChannel&>(ch[index]);
 }
 const BroadcastChannel& broadcastChannel(int index)const{
  return isIndependentBroadcast(index)?independentBroadcast[index-channelCount()]:static_cast<const BroadcastChannel&>(ch[index]);
 }
 // ---- Phase 12: Broadcast channel inventory (BroadcastInventory.h, docs/BROADCAST_CHANNEL_SYNC.md) ----
 // Message thread only, except where marked. No operation here removes, restarts or blocks the audio callback, and no
 // operation writes any Main Mixer parameter: sync copies names, colours, order and the initial input patch only.
 pulse::bcinv::Settings broadcastSync;          // saved per project (BroadcastProject.h)
 std::vector<std::uint32_t> broadcastOrder;     // Broadcast display order by stable id
 std::uint32_t nextBroadcastUid=1;
 std::function<juce::String(int)> mainChannelName;   // Main Mixer channel names live in the window; set by it
 juce::String mainNameAt(int i)const{return mainChannelName?mainChannelName(i):"CH "+juce::String(i+1);}
 std::uint32_t issueUid(){return nextBroadcastUid++;}
 void ensureUids(){for(auto& c:ch)if(!c.uid)c.uid=issueUid();for(auto& t:independentBroadcast)if(!t.uid)t.uid=issueUid();}
 int broadcastIndexOf(std::uint32_t uid)const{if(!uid)return -1;for(int i=0;i<channelCount();++i)if(ch[i].uid==uid)return i;for(int k=0;k<independentBroadcast.size();++k)if(independentBroadcast[k].uid==uid)return channelCount()+k;return -1;}
 bool broadcastVisible(int i)const{if(i<0||i>=broadcastChannelCount())return false;const auto& c=broadcastChannel(i);return c.broadcastPresent.load()&&!c.broadcastRetiring.load();}
 bool broadcastLinked(int i)const{return i>=0&&i<channelCount();}
 bool broadcastSyncedRow(int i)const{return broadcastLinked(i)&&ch[i].broadcastSynced.load()&&broadcastSync.mode!=pulse::bcinv::Mode::Independent&&broadcastSync.mode!=pulse::bcinv::Mode::CopyFromMixer;}
 pulse::bcinv::Status broadcastStatus(int i)const{using S=pulse::bcinv::Status;const auto& c=broadcastChannel(i);
  if(c.broadcastOrphan.load()||c.broadcastSourceMissing.load())return S::SourceMissing;
  if(broadcastLinked(i))return broadcastSyncedRow(i)?S::Synced:S::Linked;
  return c.originUid?S::Unlinked:S::BroadcastOnly;}
 // A Main channel already represented in Broadcast: its counterpart is present, or a Broadcast channel came from it.
 bool mainRepresented(int m)const{if(m<0||m>=channelCount())return false;if(broadcastVisible(m))return true;const auto id=ch[m].uid;
  if(id)for(const auto& t:independentBroadcast)if(t.originUid==id&&!t.broadcastRetiring.load())return true;return false;}
 juce::String broadcastDisplayName(int i)const{if(i<0||i>=broadcastChannelCount())return {};const auto& c=broadcastChannel(i);
  if(!broadcastLinked(i))return c.broadcastName;
  return (broadcastSyncedRow(i)&&broadcastSync.names)||c.broadcastName.isEmpty()?mainNameAt(i):c.broadcastName;}
 // Own colour for a counterpart that does not follow Main's colour; 0 = use the channel colour.
 std::uint32_t broadcastOwnColour(int i)const{if(!broadcastLinked(i))return 0;if(broadcastSyncedRow(i)&&broadcastSync.colours)return 0;return ch[i].broadcastColour.load();}
 void orderInsertAfterMain(std::uint32_t id,int mainIndex){
  if(std::find(broadcastOrder.begin(),broadcastOrder.end(),id)!=broadcastOrder.end())return;
  for(int m=mainIndex-1;m>=0;--m){auto it=std::find(broadcastOrder.begin(),broadcastOrder.end(),ch[m].uid);if(it!=broadcastOrder.end()&&broadcastVisible(m)){broadcastOrder.insert(it+1,id);return;}}
  // before the first non-Main channel, so counterparts stay together ahead of Broadcast-only channels
  for(auto it=broadcastOrder.begin();it!=broadcastOrder.end();++it){const int at=broadcastIndexOf(*it);if(at>=channelCount()){broadcastOrder.insert(it,id);return;}}
  broadcastOrder.push_back(id);}
 void orderErase(std::uint32_t id){broadcastOrder.erase(std::remove(broadcastOrder.begin(),broadcastOrder.end(),id),broadcastOrder.end());}
 // Display order: engine indices of the visible Broadcast channels. Ids that no longer exist are dropped; visible
 // channels missing from the order are added (counterparts after their Main neighbours, Broadcast-only at the end).
 // With order sync, synced counterparts keep Main order within the positions they occupy.
 std::vector<int> broadcastRows(){
  ensureUids();std::vector<std::uint32_t> kept;kept.reserve(broadcastOrder.size());
  for(auto id:broadcastOrder){const int i=broadcastIndexOf(id);if(i>=0&&broadcastVisible(i)&&std::find(kept.begin(),kept.end(),id)==kept.end())kept.push_back(id);}
  broadcastOrder.swap(kept);
  for(int i=0;i<channelCount();++i)if(broadcastVisible(i))orderInsertAfterMain(ch[i].uid,i);
  for(auto& t:independentBroadcast)if(!t.broadcastRetiring.load()&&t.broadcastPresent.load()&&std::find(broadcastOrder.begin(),broadcastOrder.end(),t.uid)==broadcastOrder.end())broadcastOrder.push_back(t.uid);
  std::vector<int> rows;rows.reserve(broadcastOrder.size());for(auto id:broadcastOrder)rows.push_back(broadcastIndexOf(id));
  if(broadcastSync.order){std::vector<size_t> slots;std::vector<int> synced;
   for(size_t k=0;k<rows.size();++k)if(broadcastSyncedRow(rows[k])){slots.push_back(k);synced.push_back(rows[k]);}
   std::sort(synced.begin(),synced.end());for(size_t k=0;k<slots.size();++k){rows[slots[k]]=synced[k];broadcastOrder[slots[k]]=ch[synced[k]].uid;}}
  return rows;}
 // Defaults for a channel entering the Broadcast mixer (Phase 1 corrective, owner decision 2026-12-13): unmuted at the
 // approved initial gain (-12 dB), centre pan, no solo or lock, and an independent dry tap of Main's input (never Main's
 // processing). Clicks are prevented by the per-channel gain smoothing on the audio thread, not by muting. Main is not written.
 void initCounterpart(int m,bool synced){
  auto& c=ch[m];c.broadcastPresent=false;c.broadcastMute=false;c.broadcastSolo=false;c.broadcastLock=false;c.broadcastPan=0.f;c.broadcastGain=broadcastSync.newGain;
  const int src=c.source.load();if(broadcastSync.inputs&&src>=0){c.broadcastSource=src;c.broadcastRightSource=c.rightSource.load();}else{c.broadcastSource=-1;c.broadcastRightSource=-1;}
  c.syncedMainSource=src;c.syncedMainRight=src>=0?c.rightSource.load():-1;
  c.broadcastSynced=synced;c.broadcastExcluded=false;c.broadcastOrphan=false;c.broadcastSourceMissing=false;c.broadcastRetiring=false;
  c.broadcastName=synced&&broadcastSync.names?juce::String():mainNameAt(m);
  c.broadcastColour=synced&&broadcastSync.colours?0u:(std::uint32_t)getMainColour(m);
  if(!c.uid)c.uid=issueUid();
  c.broadcastPresent=true;orderInsertAfterMain(c.uid,m);}
 std::uint32_t getMainColour(int m)const{const auto& c=ch[m];const auto custom=c.customColour.load();return c.automaticColour.load()||!pulse::validChannelColour(custom)?pulse::defaultChannelColour(c.mixRole.load(),c.bus.load()):custom;}
 // New Main channels (any path that creates them). Legacy (unmanaged) projects keep the pre-Phase-12 counterpart.
 void mainChannelsAdded(int first){
  for(int m=first;m<channelCount();++m){auto& c=ch[m];if(!c.uid)c.uid=issueUid();
   if(!broadcastSync.managed){orderInsertAfterMain(c.uid,m);continue;}
   if(broadcastSync.mode==pulse::bcinv::Mode::AutoSync)initCounterpart(m,true);
   else{c.broadcastPresent=false;c.broadcastSynced=false;c.broadcastSolo=false;}}}
 // Imports Main channels into Broadcast. A Main channel that is already represented (present counterpart, or a
 // Broadcast channel unlinked from it) is skipped, so repeating an import never duplicates. Returns channels created.
 int importFromMixer(const std::vector<int>& mains,bool synced){
  ensureUids();broadcastSync.managed=true;int created=0;
  for(int m:mains){if(m<0||m>=channelCount()||mainRepresented(m))continue;initCounterpart(m,synced);++created;}
  return created;}
 int importAllFromMixer(bool synced){std::vector<int> all;for(int m=0;m<channelCount();++m)all.push_back(m);return importFromMixer(all,synced);}
 // Applies the current mode now: Auto Sync creates counterparts for Main channels that are not represented and were not
 // removed by the operator. Other modes create nothing. Returns channels created.
 int syncBroadcastNow(){ensureUids();if(broadcastSync.mode!=pulse::bcinv::Mode::AutoSync)return 0;int created=0;
  for(int m=0;m<channelCount();++m){if(mainRepresented(m)||ch[m].broadcastExcluded.load())continue;initCounterpart(m,true);++created;}
  broadcastRows();return created;}
 void setCounterpartSynced(int m,bool on){if(!broadcastLinked(m))return;auto& c=ch[m];
  if(!on&&c.broadcastSynced.load()){if(c.broadcastName.isEmpty())c.broadcastName=mainNameAt(m);if(!c.broadcastColour.load())c.broadcastColour=getMainColour(m);}
  if(on){c.broadcastName={};c.broadcastColour=0;}
  c.broadcastSynced=on;}
 // Changing the mode never deletes a channel. Auto Sync and Copy from Mixer import the Main channels that are not yet
 // represented (synced or as independent copies). Independent and Copy from Mixer stop all following.
 int setBroadcastSyncMode(pulse::bcinv::Mode m){
  ensureUids();broadcastSync.managed=true;broadcastSync.mode=m;int created=0;
  if(m==pulse::bcinv::Mode::Independent||m==pulse::bcinv::Mode::CopyFromMixer)for(int i=0;i<channelCount();++i)if(broadcastVisible(i))setCounterpartSynced(i,false);
  if(m==pulse::bcinv::Mode::AutoSync){for(int i=0;i<channelCount();++i)if(broadcastVisible(i))setCounterpartSynced(i,true);created=syncBroadcastNow();}
  if(m==pulse::bcinv::Mode::CopyFromMixer)created=importAllFromMixer(false);
  broadcastRows();return created;}
 // Selective Sync: the operator picks which Main channels are synchronized. Turning a channel on creates its counterpart
 // (if absent); turning it off keeps the Broadcast channel as an independent copy.
 bool setSelectiveSync(int m,bool on){if(!broadcastLinked(m))return false;ensureUids();broadcastSync.managed=true;
  if(on){if(!broadcastVisible(m)){if(mainRepresented(m))return false;initCounterpart(m,true);}else setCounterpartSynced(m,true);}
  else if(broadcastVisible(m))setCounterpartSynced(m,false);
  broadcastRows();return true;}
 // Adds a Broadcast-only channel while audio runs: prepared off the audio thread, published unmuted at -12 dB with no
 // source (silent until patched).
 int addBroadcastChannel(const juce::String& wanted={},float gain=-1.f){
  if(independentBroadcast.size()>=maxIndependentBroadcastTracks)return -1;
  try{
   juce::String name=wanted.trim().substring(0,100);
   if(name.isEmpty())for(int number=1;;++number){name="BC "+juce::String(number);bool taken=false;for(const auto& t:independentBroadcast)taken|=t.broadcastName==name;if(!taken)break;}
   auto inserts=std::make_shared<pulse::InsertRack>();inserts->prepareAlignment(broadcastQualityMode.load());
   auto& c=independentBroadcast.stage();
   c.inserts=std::move(inserts);c.broadcastSource=-1;c.broadcastRightSource=-1;c.broadcastMute=false;c.broadcastName=name;c.broadcastGain=gain<0.f?broadcastSync.newGain:gain;
   c.bus=c.broadcastBus.load();c.uid=issueUid();c.broadcastSynced=false;c.broadcastPresent=true;
   independentBroadcast.publish();broadcastOrder.push_back(c.uid);
   return broadcastChannelCount()-1;
  }catch(const std::bad_alloc&){return -1;}
 }
 // Pre-Phase-12 entry point (refused during recording / arrangement playback). It no longer detaches the callback.
 bool addIndependentBroadcast(){if(!canEditInserts())return false;return addBroadcastChannel({},0.f)>=0;}
 void retargetCueAfterErase(int index){const int t=cueTarget.load();if(t==index)cueTarget=-1;else if(t>index&&t<cueBusBase)cueTarget=t-1;}
 void eraseIndependent(int k){const int index=channelCount()+k;orderErase(independentBroadcast[k].uid);independentBroadcast.erase(k);retargetCueAfterErase(index);}
 bool removeIndependentBroadcast(int index){
  if(!isIndependentBroadcast(index)||!canEditInserts())return false;
  eraseIndependent(index-channelCount());return true;}
 // Removes a channel from Broadcast while audio runs. Its gain fades to zero first; a Broadcast-only channel is then
 // erased by serviceBroadcastInventory(). A Main counterpart is hidden and marked removed; Main is never touched.
 bool removeBroadcastChannel(int index){
  if(index<0||index>=broadcastChannelCount()||!broadcastVisible(index))return false;
  auto& c=broadcastChannel(index);c.broadcastSolo=false;
  if(broadcastLinked(index)){c.broadcastExcluded=true;c.broadcastPresent=false;orderErase(c.uid);}
  else{c.broadcastRetiring=true;c.broadcastPresent=false;orderErase(c.uid);}
  serviceBroadcastInventory();return true;}
 // Copies a counterpart into a new Broadcast-only channel (same settings, a dry tap of Main's input instead of Main's
 // processing), then hides the counterpart. The two cross-fade, so the change does not click.
 int detachCounterpart(int m,bool mainDeleted){
  if(!broadcastLinked(m))return -1;auto& c=ch[m];const juce::String name=broadcastDisplayName(m);const auto colour=broadcastOwnColour(m)?broadcastOwnColour(m):getMainColour(m);
  int src=c.broadcastSource.load(),right=c.broadcastRightSource.load();if(src==-2){src=c.source.load();right=src>=0?c.rightSource.load():-1;}
  const bool orphan=src<0&&mainDeleted;
  if(independentBroadcast.size()>=maxIndependentBroadcastTracks)return -1;
  try{
   auto inserts=std::make_shared<pulse::InsertRack>();inserts->prepareAlignment(broadcastQualityMode.load());
   auto& t=independentBroadcast.stage();t.inserts=std::move(inserts);
   t.broadcastName=name;t.broadcastSource=src;t.broadcastRightSource=src>=0?right:-1;t.broadcastBus=c.broadcastBus.load();t.bus=t.broadcastBus.load();
   t.broadcastGain=c.broadcastGain.load();t.broadcastPan=c.broadcastPan.load();t.broadcastMute=c.broadcastMute.load();   /* an orphan has no source, so it is silent without a forced mute */t.broadcastSolo=false;t.broadcastLock=c.broadcastLock.load();
   t.mixRole=c.mixRole.load();t.customColour=colour;t.automaticColour=false;t.uid=issueUid();t.originUid=c.uid;t.broadcastOrphan=orphan;t.broadcastSynced=false;t.broadcastPresent=true;
   const auto at=std::find(broadcastOrder.begin(),broadcastOrder.end(),c.uid);if(at!=broadcastOrder.end())*at=t.uid;else broadcastOrder.push_back(t.uid);
   c.broadcastPresent=false;c.broadcastSolo=false;c.broadcastExcluded=true;c.broadcastSynced=false;
   independentBroadcast.publish();return broadcastChannelCount()-1;
  }catch(const std::bad_alloc&){return -1;}
 }
 int unlinkBroadcastChannel(int index){if(!broadcastLinked(index)||!broadcastVisible(index))return -1;broadcastSync.managed=true;return detachCounterpart(index,false);}
 bool renameBroadcastChannel(int index,const juce::String& name){
  const auto n=name.trim().substring(0,100);if(n.isEmpty()||index<0||index>=broadcastChannelCount())return false;
  if(broadcastLinked(index)&&broadcastSyncedRow(index)&&broadcastSync.names)return false;   // names follow Main
  broadcastChannel(index).broadcastName=n;return true;}
 // Moves a visible row to another visible position (display order only; audio is unaffected).
 bool moveBroadcastRow(int fromRow,int toRow){
  auto rows=broadcastRows();if(fromRow<0||toRow<0||fromRow>=(int)rows.size()||toRow>=(int)rows.size())return false;
  if(broadcastSync.order&&broadcastSyncedRow(rows[(size_t)fromRow]))return false;   // order follows Main
  auto id=broadcastOrder[(size_t)fromRow];broadcastOrder.erase(broadcastOrder.begin()+fromRow);broadcastOrder.insert(broadcastOrder.begin()+toRow,id);
  broadcastRows();return true;}
 // Phase 1 audit (P1-AUD-01): with Auto Sync / Selective Sync and "inputs" on, a synced counterpart follows its Main
 // channel's input also when Main is patched after the counterpart was created (add a channel, then choose its input).
 // Before this, the counterpart kept the input Main had at creation (usually none), so Broadcast stayed silent while
 // Main had the microphone. A counterpart whose input the operator changed on the Broadcast strip keeps that input, and
 // a counterpart that taps Main's processing (-2) is never touched. Message thread; returns counterparts re-patched.
 int followMainInputs(){
  int changed=0;
  for(int m=0;m<channelCount();++m){auto& c=ch[m];const int l=c.source.load(),r=l>=0?c.rightSource.load():-1;
   if(c.syncedMainSource<-2){c.syncedMainSource=l;c.syncedMainRight=r;continue;}   // first look (loaded project): remember only
   if(l==c.syncedMainSource&&r==c.syncedMainRight)continue;
   const bool following=c.broadcastSource.load()==c.syncedMainSource&&(c.syncedMainSource<0||c.broadcastRightSource.load()==c.syncedMainRight);
   if(broadcastSync.inputs&&broadcastSyncedRow(m)&&broadcastVisible(m)&&following){c.broadcastSource=l;c.broadcastRightSource=r;++changed;}
   c.syncedMainSource=l;c.syncedMainRight=r;}
  return changed;}
 // Message thread housekeeping (the Broadcast page calls it every tick): frees what the callback no longer reads,
 // erases Broadcast-only channels whose fade-out finished and reports channels whose source disappeared. Phase 1: such a
 // channel is silent because it has no audio; its mute state is left as the operator set it.
 // Returns the number of channels that newly lost their source.
 int serviceBroadcastInventory(){
  followMainInputs();
  for(int k=independentBroadcast.size()-1;k>=0;--k){auto& t=independentBroadcast[k];if(t.broadcastRetiring.load()&&!t.broadcastAudible.load())eraseIndependent(k);}
  independentBroadcast.collect();int missing=0;
  for(int i=0;i<broadcastChannelCount();++i){auto& c=broadcastChannel(i);if(!broadcastVisible(i))continue;
   const bool lost=c.broadcastSourceMissing.load()||c.broadcastOrphan.load();if(lost&&!c.broadcastLossReported){c.broadcastLossReported=true;++missing;}else if(!lost)c.broadcastLossReported=false;
   if(c.broadcastOrphan.load()&&c.broadcastSource.load()>=0)c.broadcastOrphan=false;}   // operator re-patched it
  return missing;}
 // Main channel deletion: with "keep" on, a present counterpart becomes an independent Broadcast channel. Its source
 // stays Main's input where that input exists; otherwise it is marked missing and muted. Callback is detached here.
 void mainChannelRemoving(int m){
  if(!broadcastLinked(m))return;auto& c=ch[m];
  if(broadcastSync.keepOnMainDelete&&broadcastVisible(m))detachCounterpart(m,true);
  orderErase(c.uid);c.broadcastPresent=false;}
 // ---- audio thread: Broadcast channels as seen by this block ----
 const pulse::bcinv::PublishedList<BroadcastChannel,pulse::bcinv::poolCapacity>::View* audioPool=nullptr;
 int audioBroadcastCount()const noexcept{return channelCount()+(audioPool?audioPool->count:0);}
 BroadcastChannel& audioBroadcast(int i)noexcept{return i<channelCount()?static_cast<BroadcastChannel&>(ch[i]):*audioPool->items[(size_t)(i-channelCount())];}
 struct AudioPoolScope{Engine& e;explicit AudioPoolScope(Engine& x):e(x){e.audioPool=&e.independentBroadcast.enter();}~AudioPoolScope(){e.audioPool=nullptr;e.independentBroadcast.leave();}};
 int rackCount()const{return channelCount()+B;}
 int broadcastRackIndex()const{return rackCount()+1;}
 int broadcastBusRackIndex(int bus)const{return broadcastRackIndex()+1+bus;}
 int broadcastTrackRackIndex(int dedicatedIndex)const{return broadcastBusRackIndex(B-1)+1+dedicatedIndex;}
 int lastBroadcastRackIndex()const{return broadcastBusRackIndex(B-1)+independentBroadcast.size();}
 bool isBroadcastRack(int rack)const{return rack>=broadcastRackIndex()&&rack<=lastBroadcastRackIndex();}
 bool isBroadcastTrackRack(int rack)const{return rack>broadcastBusRackIndex(B-1)&&rack<=lastBroadcastRackIndex();}
 int timelineInsertCount()const{return timeline?(int)timeline->session().tracks.size():0;}
 int lastRackIndex()const{return lastBroadcastRackIndex()+timelineInsertCount();}
 int timelineRackIndex(int track)const{return lastBroadcastRackIndex()+1+track;}
 bool isTimelineRack(int rack)const{return rack>lastBroadcastRackIndex()&&rack<=lastRackIndex();}
 std::shared_ptr<pulse::InsertRack> timelineRack(int rack)const{
  return isTimelineRack(rack)?timeline->session().tracks[(std::size_t)(rack-timelineRackIndex(0))].inserts:nullptr;
 }
 std::shared_ptr<pulse::InsertRack> retainedRack(int rack)const{
  if(isBroadcastTrackRack(rack))return independentBroadcast[rack-broadcastTrackRackIndex(0)].inserts;
  return timelineRack(rack);
 }
 pulse::InsertRack& rackAt(int i){return const_cast<pulse::InsertRack&>(static_cast<const Engine&>(*this).rackAt(i));}
 const pulse::InsertRack& rackAt(int i)const{
  if(isTimelineRack(i)||isBroadcastTrackRack(i))return *retainedRack(i);
  if(i==broadcastRackIndex())return broadcastInserts;
  if(isBroadcastRack(i))return broadcastBusInserts[i-broadcastBusRackIndex(0)];
  if(i==rackCount())return masterInserts;
  return i<channelCount()?channelInserts[i]:busInserts[i-channelCount()];
 }
 // ---- Phase 12: structural edits without detaching the audio callback ----
 // runAtBlockBoundary(op) hands a pointer-only edit (no allocation, no free, no locks) to the audio thread, which runs it
 // at the start of its next block, so a block never sees a half-made change and the callback is never removed. When no
 // block arrives (device stopped, or tests driving the engine by hand) the message thread runs it itself.
 std::atomic<bool> controlledRestart{false};   // engine-initiated re-attach (compensation mode changes): not a device stop
 struct ControlledRestart{Engine& e;bool attached;explicit ControlledRestart(Engine& x):e(x),attached(x.started){e.controlledRestart=true;if(attached)e.devices.removeAudioCallback(&e);}~ControlledRestart(){if(attached)e.devices.addAudioCallback(&e);e.controlledRestart=false;}};
 std::atomic<int> blockOpState{0};std::function<void()> blockOp;   // 0 idle, 1 posted, 2 running, 3 done
 std::atomic<std::uint64_t> structuralEdits{0};
 bool audioCallbackRunning(){auto* d=devices.getCurrentAudioDevice();return started&&d&&d->isPlaying();}
 // Phase 1 audit (P1-AUD-06): a structural edit never overlaps a callback. callbackGate is held by the audio callback for
 // its whole block and by the message thread while it applies an edit the audio thread did not pick up. Before, after a
 // 400 ms wait the message thread ran the edit unguarded, so a driver that resumed (or a callback stuck in a plug-in)
 // could read the channel list while it changed. Now: the audio thread runs the edit at its next block as before; after
 // blockOpHandOffMs the edit is withdrawn and applied under the gate (a callback arriving then outputs one silent block
 // instead of reading half-made state); if the gate stays held (callback stuck in one block) for blockOpGiveUpMs the edit
 // is refused, nothing is changed, and structuralEditError says why. Returns true when the edit was applied.
 std::atomic<bool> callbackGate{false};std::atomic<std::uint64_t> gatedBlocks{0};String structuralEditError;   // structuralEditError: message thread
 static constexpr double blockOpHandOffMs=400.0,blockOpGiveUpMs=2000.0;
 static String driverNotRespondingMessage(){return "The audio driver is not responding (the audio callback has been busy for over 2 seconds). Nothing was changed; try again when audio is running normally.";}
 // Never wait for a lower-priority editor. Normal edits use runPendingBlockOp.
 std::atomic<std::uint64_t> gateWaits{0};std::atomic<std::uint32_t> gateWaitMaxMicros{0};
 bool acquireGateForBlock(int)noexcept{
  bool free=false;
  return callbackGate.compare_exchange_strong(free,true,std::memory_order_acquire,std::memory_order_relaxed);
 }
 bool acquireCallbackGate(double deadlineMs){for(;;){bool expected=false;if(callbackGate.compare_exchange_strong(expected,true,std::memory_order_acquire))return true;if(Time::getMillisecondCounterHiRes()>deadlineMs)return false;Thread::sleep(1);}}
 bool runAtBlockBoundary(std::function<void()> op){
  ++structuralEdits;structuralEditError.clear();
  const double start=Time::getMillisecondCounterHiRes();
  if(!audioCallbackRunning()){   // stopped device: a last callback may still be finishing, so take the gate too
   if(!acquireCallbackGate(start+blockOpGiveUpMs)){structuralEditError=driverNotRespondingMessage();return false;}
   op();callbackGate.store(false,std::memory_order_release);return true;}
  blockOp=std::move(op);blockOpState.store(1,std::memory_order_seq_cst);
  bool applied=true;
  for(;;){
   const int st=blockOpState.load(std::memory_order_seq_cst);
   if(st==3)break;   // the audio thread ran it at a block boundary
   if(st==1&&Time::getMillisecondCounterHiRes()>start+blockOpHandOffMs){int expected=1;
    if(blockOpState.compare_exchange_strong(expected,0,std::memory_order_seq_cst)){   // withdrawn: the audio thread can no longer take it
     if(acquireCallbackGate(start+blockOpGiveUpMs)){blockOp();callbackGate.store(false,std::memory_order_release);}
     else{applied=false;structuralEditError=driverNotRespondingMessage();}
     break;}}
   Thread::sleep(1);
  }
  blockOpState.store(0,std::memory_order_seq_cst);blockOp=nullptr;return applied;}
 void runPendingBlockOp()noexcept{int expected=1;if(blockOpState.compare_exchange_strong(expected,2,std::memory_order_seq_cst)){blockOp();blockOpState.store(3,std::memory_order_seq_cst);}}
 void reserveMixerCapacity(){ch.reserve(pulse::mixerChannelCapacity);channelInserts.reserve(pulse::mixerChannelCapacity);channelDelay.reserve(pulse::mixerChannelCapacity);channelGroup.reserve(pulse::mixerChannelCapacity);}
 // Structural edits (channels, inserts) need no audio stop. Recording and arrangement playback still hold them, so a
 // take or a playback pass is never altered half way.
 bool canEditStructure(){const ScopedLock lock(recordLock);return !transport.isPlaying()&&!writer&&!multitrack.active()&&!trackRecorder.active();}
 // Adds Main channels while audio runs: built and prepared here, published at a block boundary. Main is unaffected
 // until the operator patches the new channel (it starts with no input).
 bool addChannels(const std::vector<int>& sources,std::unique_ptr<pulse::InsertRack>* supplied=nullptr){
  if(supplied&&sources.size()!=1)return false;
  if(sources.empty()||!canEditInserts())return false;
  const int old=channelCount(),count=(int)sources.size();
  std::vector<std::unique_ptr<Channel>> made;std::vector<std::unique_ptr<pulse::InsertRack>> racks;
  try{
   reserveMixerCapacity();
   if(!ch.hasRoomFor(count)||!channelInserts.hasRoomFor(count))return false;
   const bool on=compensated.load();
   made.reserve(sources.size());racks.reserve(sources.size());
   for(int source:sources){auto c=std::make_unique<Channel>();c->source=source;made.push_back(std::move(c));auto fresh=supplied&&*supplied?nullptr:std::make_unique<pulse::InsertRack>();
    auto& r=fresh?fresh:*supplied;
    r->prepareAlignment(on);
    for(auto& slot:r->slots)if(auto* hw=dynamic_cast<pulse::hwinsert::ExternalInsert*>(slot.plugin.get()))hw->portsConfirmed=false;
    if(const auto prep=pluginPreparation();prep.connected)r->prepare(prep.sampleRate,prep.blockSize);else r->prepareKeyAlignment();
    racks.push_back(std::move(r));}
  }catch(...){return false;}
  if(!runAtBlockBoundary([&]{for(size_t k=0;k<made.size();++k){ch.adopt(std::move(made[k]));channelInserts.adopt(std::move(racks[k]));}
   if(compensated.load()){channelDelay.resize((size_t)channelCount(),0);channelGroup.resize((size_t)channelCount(),0);}})){
    if(supplied){racks.front()->release();*supplied=std::move(racks.front());}
    return false;}
  mainChannelsAdded(old);
  return true;
 }
 bool addChannel(){return addChannels(std::vector<int>{-1});}
 // Removes a Main channel while audio runs: its output fades (about 30 ms), then it leaves the graph at a block
 // boundary and is freed here. Its Broadcast counterpart follows the inventory rules (BroadcastInventory.h).
 bool removeChannel(int i,std::unique_ptr<pulse::InsertRack>* retained=nullptr){
  if(i<0||i>=channelCount()||!canEditInserts())return false;
  if(!runAtBlockBoundary([]{}))return false;   // P1-AUD-06: confirm the callback is not stuck before changing anything
  const bool hadCounterpart=broadcastVisible(i),keptCounterpart=hadCounterpart&&broadcastSync.keepOnMainDelete;
  ch[i].removing=true;mainChannelRemoving(i);
  if(audioCallbackRunning())Thread::sleep(60);
  std::unique_ptr<Channel> gone;std::unique_ptr<pulse::InsertRack> goneRack;
  const int cue=cueTarget.load();
  const bool applied=runAtBlockBoundary([&]{goneRack=channelInserts.take(i);gone=ch.take(i);
   if(channelDelay.size()>(size_t)i)channelDelay.erase(channelDelay.begin()+i);if(channelGroup.size()>(size_t)i)channelGroup.erase(channelGroup.begin()+i);
   if(cue==i||cue==cueMainChannelBase+i)cueTarget=-1;else if(cue>i&&cue<cueBusBase)cueTarget=cue-1;else if(cue>cueMainChannelBase+i&&cue<cueMainBusBase)cueTarget=cue-1;
   for(auto& lane:channelLanePlusOne)lane.store(0,std::memory_order_relaxed);});
  if(!applied){ch[i].removing=false;structuralEditError=String("The audio driver stopped responding while the channel was being deleted (the audio callback has been busy for over 2 seconds). The Main channel was kept")+(keptCounterpart?"; its Broadcast channel now stands on its own.":hadCounterpart?"; its Broadcast channel was taken out of Broadcast.":".")+" Try again when audio is running normally.";return false;}
  if(goneRack)goneRack->release();
  if(retained)*retained=std::move(goneRack);
  relinkLanes();
  return true;}
 // Phase 4A: moves Main channel `from` to position `to` (Mixer and Arrangement order are one order). The channel keeps
 // its uid, inserts, sends and Broadcast counterpart (uid based); per-index engine state is rotated with it at a block
 // boundary, with no allocation (the vectors only rotate). Arrangement lanes are remapped by the caller's next sync.
 bool moveChannel(int from,int to){
  const int n=channelCount();if(from<0||from>=n||to<0||to>=n||!canEditInserts())return false;if(from==to)return true;
  const int cue=cueTarget.load();
  auto rotate=[&](auto& v){if((int)v.size()!=n)return;if(from<to)std::rotate(v.begin()+from,v.begin()+from+1,v.begin()+to+1);else std::rotate(v.begin()+to,v.begin()+from,v.begin()+from+1);};
  auto movedIndex=[&](int i){if(i==from)return to;if(from<to&&i>from&&i<=to)return i-1;if(from>to&&i>=to&&i<from)return i+1;return i;};
  return runAtBlockBoundary([&]{rotate(ch.raw());rotate(channelInserts.raw());rotate(channelDelay);rotate(channelGroup);
   for(auto& lane:channelLanePlusOne)lane.store(0,std::memory_order_relaxed);
   if(cue>=0&&cue<n)cueTarget=movedIndex(cue);else if(cue>=cueMainChannelBase&&cue<cueMainChannelBase+n)cueTarget=cueMainChannelBase+movedIndex(cue-cueMainChannelBase);})&&(relinkLanes(),true);}
 // Phase 4A: puts the channels in a new order in one block-boundary edit. order[p] = the current index of the channel
 // that goes to position p (a permutation). The swaps and the index map are worked out here; the audio thread only swaps.
 bool reorderChannels(const std::vector<int>& order){
  const int n=channelCount();if((int)order.size()!=n||!canEditInserts())return false;
  std::vector<int> check(order);std::sort(check.begin(),check.end());for(int i=0;i<n;++i)if(check[(size_t)i]!=i)return false;
  std::vector<int> newIndex((size_t)n),at((size_t)n),who((size_t)n);std::vector<std::pair<int,int>> swaps;
  for(int p=0;p<n;++p){newIndex[(size_t)order[(size_t)p]]=p;at[(size_t)p]=p;who[(size_t)p]=p;}   // at[channel] = slot, who[slot] = channel
  for(int p=0;p<n;++p){const int want=order[(size_t)p];const int from=at[(size_t)want];if(from==p)continue;
   swaps.emplace_back(p,from);const int other=who[(size_t)p];std::swap(who[(size_t)p],who[(size_t)from]);at[(size_t)want]=p;at[(size_t)other]=from;}
  if(swaps.empty())return true;
  const int cue=cueTarget.load();
  return runAtBlockBoundary([&]{auto& c=ch.raw();auto& r=channelInserts.raw();const bool aligned=(int)channelDelay.size()==n&&(int)channelGroup.size()==n;
   for(auto [a,b]:swaps){std::swap(c[(size_t)a],c[(size_t)b]);std::swap(r[(size_t)a],r[(size_t)b]);if(aligned){std::swap(channelDelay[(size_t)a],channelDelay[(size_t)b]);std::swap(channelGroup[(size_t)a],channelGroup[(size_t)b]);}}
   for(auto& lane:channelLanePlusOne)lane.store(0,std::memory_order_relaxed);
   if(cue>=0&&cue<n)cueTarget=newIndex[(size_t)cue];else if(cue>=cueMainChannelBase&&cue<cueMainChannelBase+n)cueTarget=cueMainChannelBase+newIndex[(size_t)(cue-cueMainChannelBase)];})&&(relinkLanes(),true);}
 // Phase 4A: the arrangement for offline rendering (WAV export), with each linked track at its channel's mix.
 pulse::TimelineSession offlineArrangement(const pulse::TimelineSession& s)const{
  return pulse::ptrack::offlineSession(s,[this](std::uint32_t uid){pulse::ptrack::ChannelMix m;const int c=channelIndexOf(uid);if(c<0)return m;
   m.found=true;m.gain=ch[c].gain.load();m.pan=ch[c].pan.load();m.mute=ch[c].mute.load();m.solo=ch[c].solo.load();return m;});}
 std::function<void()> onTimelineChanged;
 // Message thread: changes whenever the arrangement source is replaced. Views compare this, not the pointer, because a
 // new source can be allocated at the address of the one it replaces (the Arrangement then kept showing the old tracks).
 std::uint64_t timelineGeneration=0;   // Phase 4A: message thread, after every arrangement replacement (edit, undo, load)
 std::atomic<bool> compensated{false},alignmentFault{false};std::atomic<int> alignmentSamples{0};
 std::atomic<int> masterPair{0};std::array<std::atomic<int>,pulse::auxMixCount> auxPair{{-1,-1,-1}};   /* Phase 1: AUX mixes are optional, unassigned by default */
 // ---- UNI-IO-01 universal output targets (UniversalRouting.h) ----
 // Every output selector stores a pair id. Ids below io::customBase are the classic consecutive pairs (0 = Out 1/2); ids in
 // the custom range name a slot holding any two physical channels (nonconsecutive stereo) or one channel (true mono).
 // Custom slots are mixed into internal buffers and copied to their channels at the end of each block (finishLogicalOutputs).
 // Conflicts are checked on physical channels, so a custom target never shares a channel with another destination.
 std::array<std::atomic<int>,pulse::io::customSlots> customLeft{},customRight{};
 bool customSlotsCleared=[this]{for(auto& a:customLeft)a=-1;for(auto& a:customRight)a=-1;return true;}();
 pulse::io::Target pairTarget(int pair)const{if(pair<0)return {};if(const int k=pulse::io::customIndex(pair);k>=0)return {customLeft[(size_t)k].load(std::memory_order_relaxed),customRight[(size_t)k].load(std::memory_order_relaxed)};return pulse::io::regularPair(pair);}
 bool pairsOverlap(int a,int b)const{if(a<0||b<0)return false;if(a==b)return true;return pairTarget(a).overlaps(pairTarget(b));}
 bool pairCovers(int pair,int channel)const{return pair>=0&&pairTarget(pair).covers(channel);}
 // The pair exists on the running device: every channel of a custom target, or the first channel of a classic pair.
 bool pairOnDevice(int pair)const{auto* d=devices.getCurrentAudioDevice();const auto t=pairTarget(pair);if(!d||!t.valid())return false;const int n=d->getOutputChannelNames().size();return t.regular()?t.left<n:t.left<n&&t.right<n;} // a classic pair whose partner is missing plays a mono fold
 int destinationPairs(std::vector<int>& out)const{out.clear();out.push_back(masterPair.load());out.push_back(broadcastPair.load());for(auto& a:auxPair)out.push_back(a.load());for(auto& c:broadcastCopyPair)out.push_back(c.load());for(int s=0;s<pulse::cr::slotCount;++s)out.push_back(controlRoomPair(s));return (int)out.size();}
 bool customSlotReferenced(int k)const{const int id=pulse::io::customBase+k;std::vector<int> used;destinationPairs(used);for(int p:used)if(p==id)return true;
  for(const auto& m:iem)if(m.exists.load()&&m.pair.load()==id)return true;
  for(const auto& pr:routingPresets)if(pr.used){if(pr.routes.masterPair==id||pr.routes.broadcastPair==id)return true;for(int p:pr.routes.auxPair)if(p==id)return true;for(int p:pr.routes.copyPair)if(p==id)return true;}return false;}
 // Pair id for a target (message thread): the classic id for consecutive odd/even pairs, otherwise a custom slot with the
 // same channels, a free slot, or a slot nothing references any more. -1 with `why` set when no slot is left.
 int outputTargetPair(const pulse::io::Target& t,String* why=nullptr){
  if(!t.valid()){if(why)*why="Invalid output channels.";return -1;}
  if(t.regular())return t.left/2;
  for(int k=0;k<pulse::io::customSlots;++k)if(pairTarget(pulse::io::customBase+k)==t)return pulse::io::customBase+k;
  int pick=-1;for(int k=0;k<pulse::io::customSlots&&pick<0;++k)if(customLeft[(size_t)k].load()<0)pick=k;
  for(int k=0;k<pulse::io::customSlots&&pick<0;++k)if(!customSlotReferenced(k))pick=k;
  if(pick<0){if(why)*why="All "+String(pulse::io::customSlots)+" custom output pairs are in use. Free one by moving a destination back to a standard pair.";return -1;}
  customRight[(size_t)pick]=t.right;customLeft[(size_t)pick]=t.left;return pulse::io::customBase+pick;}
 // Project file: one attribute per defined custom slot, "ioTarget<k>"="left,right". Older builds ignore them (a custom id then
 // plays internally only). Loading clears every slot first, so a project never inherits another project's targets.
 void saveOutputTargets(XmlElement& root)const{for(int k=0;k<pulse::io::customSlots;++k){const auto t=pairTarget(pulse::io::customBase+k);if(t.valid())root.setAttribute("ioTarget"+String(k),t.encode());}}
 void loadOutputTargets(const XmlElement& root){for(int k=0;k<pulse::io::customSlots;++k)restoreCustomSlot(k,pulse::io::Target::decode(root.getStringAttribute("ioTarget"+String(k))));}
 // Project / preset recall: restores a custom slot definition exactly (audio stopped).
 bool restoreCustomSlot(int k,const pulse::io::Target& t){if(k<0||k>=pulse::io::customSlots)return false;customLeft[(size_t)k]=t.valid()?t.left:-1;customRight[(size_t)k]=t.valid()?t.right:-1;return t.valid();}
 // "Outputs 3/4", "Outputs 3 + 6", "Output 5 (mono)" for messages; selector labels use outputChoiceLabel.
 String targetName(int pair)const{if(pair<0)return "No output";const auto t=pairTarget(pair);if(!t.valid())return "an undefined custom output";
  if(t.mono())return "Output "+String(t.left+1)+" (mono)";return t.regular()?"Outputs "+String(t.left+1)+"/"+String(t.right+1):"Outputs "+String(t.left+1)+" + "+String(t.right+1);}
 std::vector<int> channelDelay,channelGroup;std::array<int,B> busDelay{};pulse::StereoAlignDelay playbackAlignment;int playbackDelay=-1;
 std::array<pulse::StereoAlignDelay,2> trackSendAlignment;
 int trackSendDelay=-1;
 std::atomic<int> timelineFxDelay{0};
 // ---- Phase 6: Broadcast plug-in delay compensation (docs/BROADCAST_PDC.md) ----
 // Broadcast mode Low latency (broadcastQualityMode off): latency effects in every Broadcast rack are bypassed and
 // reported. Compensated (on): they run, and the Broadcast mix is aligned on its own: own-patch Broadcast tracks align
 // at broadcastChannelAlign, Broadcast buses at broadcastBusAlign, channel-level sends with bus-level sends. Nothing
 // here touches Main: FOH-following Broadcast channels tap the strip before its inserts, and Main never reads these.
 std::atomic<int> broadcastChannelAlign{0},broadcastBusAlign{0};std::atomic<bool> broadcastAlignmentFault{false};
 std::array<pulse::StereoAlignDelay,B> broadcastInputAlign;std::array<int,B> broadcastInputLast{};
 std::array<AudioBuffer<float>,B> broadcastLate;std::array<bool,B> broadcastLateUsed{};
 AudioBuffer<float> broadcastSendLate;std::array<pulse::StereoAlignDelay,2> broadcastSendAlign,broadcastSendLateAlign;std::array<int,2> broadcastSendLast{{-1,-1}},broadcastSendLateLast{{-1,-1}};
 // Main subgroup sends (AdvancedRouting.h sendDelay): every AUX / FX send leaves at the Main reference time.
 std::array<pulse::StereoAlignDelay,B> busSendAlign;std::array<int,B> busSendDelay{},busSendLast{},busArrival{};AudioBuffer<float> sendScratch;std::atomic<bool> sendAlignFault{false};
 static bool alignStage(pulse::StereoAlignDelay& d,int& last,int want,float* l,float* r,int n)noexcept{
  if(want!=last){if(want>d.capacity()||!d.configure(want)){d.configure(0);last=0;return want<=0;}last=want;}
  if(last>0)d.process(l,r,n);return true;}
 bool setBroadcastCompensated(bool on){
  if(!canChangeLatencyMode())return false;if(on==broadcastQualityMode.load())return true;
  {ControlledRestart restart(*this);broadcastQualityMode=on;prepareAlignment();}return true;}
 static int broadcastRackLatency(const pulse::InsertRack& rack)noexcept{return rack.renderFailed.load(std::memory_order_relaxed)||!rack.active(true)?0:rack.latency(true);}
 // Who already carries an output pair (empty: free). skipLogical is the destination being changed (0 Main, 1..3 AUX,
 // 4..5 Broadcast copies, broadcastLogical the Broadcast Master), skipCr a Control Room slot. Used for accurate conflict messages in every route selector.
 String outputPairUser(int pair,int skipLogical=-1,int skipCr=-1,int skipIem=-1)const{
  if(pair<0)return {};
  for(int m=0;m<pulse::iem::maxMixes;++m)if(m!=skipIem&&iem[(size_t)m].exists.load()&&pairsOverlap(iem[(size_t)m].pair.load(),pair))return "monitor mix \""+monitorMixName(m)+"\"";
  if(skipLogical!=0&&pairsOverlap(masterPair.load(),pair))return "Main";
  if(skipLogical!=broadcastLogical&&pairsOverlap(broadcastPair.load(),pair))return "Broadcast Master";
  for(int a=0;a<pulse::auxMixCount;++a)if(skipLogical!=1+a&&pairsOverlap(auxPair[(size_t)a].load(),pair))return "AUX "+String(a+1);
  for(int c=0;c<broadcastCopyCount;++c)if(skipLogical!=1+pulse::auxMixCount+c&&pairsOverlap(broadcastCopyPair[(size_t)c].load(),pair))return "Broadcast copy "+String(c+1);
  for(int s=0;s<pulse::cr::slotCount;++s)if(s!=skipCr&&pairsOverlap(controlRoomPair(s),pair))return s==pulse::cr::headphones?String("Control Room headphones"):"Control Room speaker "+String::charToString((juce_wchar)('A'+s));
  {const auto t=pairTarget(pair);for(int b=0;b<B;++b)if(directCovers(b,t.left)||directCovers(b,t.right))return busName(b)+" direct output";}
  if(externalInsertUsesPair(pair))return "an external hardware insert";
  return {};}
 // Who writes one physical output channel (empty: free). skip* as in outputPairUser.
 String outputChannelUser(int channel,int skipLogical=-1,int skipCr=-1)const{
  if(channel<0)return {};
  for(int m=0;m<pulse::iem::maxMixes;++m)if(iem[(size_t)m].exists.load()&&pairCovers(iem[(size_t)m].pair.load(),channel))return "monitor mix \""+monitorMixName(m)+"\"";
  if(skipLogical!=0&&pairCovers(masterPair.load(),channel))return "Main";
  if(skipLogical!=broadcastLogical&&pairCovers(broadcastPair.load(),channel))return "Broadcast Master";
  for(int a=0;a<pulse::auxMixCount;++a)if(skipLogical!=1+a&&pairCovers(auxPair[(size_t)a].load(),channel))return "AUX "+String(a+1);
  for(int c=0;c<broadcastCopyCount;++c)if(skipLogical!=1+pulse::auxMixCount+c&&pairCovers(broadcastCopyPair[(size_t)c].load(),channel))return "Broadcast copy "+String(c+1);
  for(int s=0;s<pulse::cr::slotCount;++s)if(s!=skipCr&&pairCovers(controlRoomPair(s),channel))return s==pulse::cr::headphones?String("Control Room headphones"):"Control Room speaker "+String::charToString((juce_wchar)('A'+s));
  for(int b=0;b<B;++b)if(directCovers(b,channel))return busName(b)+" direct output";
  if(externalInsertUsesPair(channel/2))return "an external hardware insert";
  return {};}
 // Selector labels for output pairs: "A / B", or "C (mono)" for an odd last channel, which plays a mono fold.
 static StringArray pairLabels(const StringArray& outs){StringArray r;for(int i=0;i<outs.size();i+=2)r.add(i+1<outs.size()?outs[i]+" / "+outs[i+1]:outs[i]+" (mono)");return r;}
 static String pairName(int pair){return "Outputs "+String(2*pair+1)+"/"+String(2*pair+2);}
 // Why a route change would be refused, in operator words (empty: it would be accepted). logical as in outputPairUser.
 String outputRouteRefusal(int logical,int pair){
  if(!canEditRouting())return routingLockedMessage();
  if(pair<0)return {};
  auto* d=devices.getCurrentAudioDevice();if(!d)return "No audio device is open. Connect one in Audio interface first.";
  if(!pairOnDevice(pair))return targetName(pair)+(pairTarget(pair).mono()?" is":" are")+" not on "+d->getName()+" ("+String(d->getOutputChannelNames().size())+" outputs).";
  if(auto u=outputPairUser(pair,logical);u.isNotEmpty())return targetName(pair)+(pairTarget(pair).mono()?" already carries ":" already carry ")+u+". Choose another output, or set "+u+" to No output first.";
  return {};}
 bool setOutputPair(int mix,int pair){
  if(!canEditRouting()||mix<0||mix>pulse::auxMixCount||pair<-1||pair>=pulse::maxOutputChannels/2)return false; // pair -1: No output (Main still mixes internally)
  if(pair>=0&&!pairOnDevice(pair))return false; // any pair the interface has: enabled (stereo or mono fold) or internal only; custom targets too
  if(pair>=0){if(mix!=0&&pairsOverlap(masterPair.load(),pair))return false;if(pairsOverlap(broadcastPair.load(),pair))return false;for(int a=0;a<pulse::auxMixCount;++a)if(mix!=a+1&&pairsOverlap(auxPair[a].load(),pair))return false;for(auto& c:broadcastCopyPair)if(pairsOverlap(c.load(),pair))return false;if(controlRoomUses(pair)||busDirectUsesPair(pair)||externalInsertUsesPair(pair)||monitorMixUsesPair(pair))return false;}
  if(mix==0)masterPair=pair;else auxPair[mix-1]=pair;return true;
 }
 // Broadcast Master output (Phase 1 corrective). -1 = No output: the Broadcast mixer keeps processing internally.
 // Same rules as Main: the pair must exist on the device and be free of every other destination. Nothing is armed.
 static constexpr int broadcastLogical=1+pulse::auxMixCount+2;   // outputPairUser index of the Broadcast Master
 bool setBroadcastPair(int pair){
  if(!canEditRouting()||pair<-1||pair>=pulse::maxOutputChannels/2)return false;
  if(pair>=0&&!pairOnDevice(pair))return false;
  if(pair>=0&&outputPairUser(pair,broadcastLogical).isNotEmpty())return false;
  broadcastPair=pair;return true;}
 // Additional broadcast destinations: copies of the finished Broadcast Master output (after
 // A/V delay and the broadcast limiter) on further hardware pairs, each with its own level and
 // mute. They never carry FOH. Phase 1: optional and unassigned by default; an assigned copy plays without arming.
 static constexpr int broadcastCopyCount=2;static_assert(broadcastLogical==1+pulse::auxMixCount+broadcastCopyCount);
 std::array<std::atomic<int>,broadcastCopyCount> broadcastCopyPair{{-1,-1}};
 std::array<std::atomic<bool>,broadcastCopyCount> broadcastCopyAvailable{};
 std::array<std::atomic<float>,broadcastCopyCount> broadcastCopyGain{{1.f,1.f}},broadcastCopyPeak{};
 std::array<float,broadcastCopyCount> broadcastCopyApplied{{0.f,0.f}};   // audio thread: last applied gain (ramped)
 bool setBroadcastCopyPair(int copy,int pair){
  if(!canEditInserts()||copy<0||copy>=broadcastCopyCount||pair<-1||pair>=pulse::maxOutputChannels/2)return false;
  if(pair>=0&&!pairOnDevice(pair))return false; // any pair the interface has: enabled (stereo or mono fold) or internal only; custom targets too
  if(pair>=0){if(pairsOverlap(masterPair.load(),pair)||pairsOverlap(broadcastPair.load(),pair))return false;for(auto& a:auxPair)if(pairsOverlap(a.load(),pair))return false;for(int c=0;c<broadcastCopyCount;++c)if(c!=copy&&pairsOverlap(broadcastCopyPair[(size_t)c].load(),pair))return false;if(controlRoomUses(pair)||busDirectUsesPair(pair)||externalInsertUsesPair(pair)||monitorMixUsesPair(pair))return false;}
  broadcastCopyPair[(size_t)copy]=pair;return true;}
 // ---- Program Master / Output Manager / Control Room, message thread ----
 // Control Room output pair: any free pair (not FOH master, an AUX, or a Broadcast destination). -1 = off.
 bool setMonitorPair(int pair){return setControlRoomPair(pulse::cr::speakerA,pair);}
 // ---- Phase 3 Control Room, message thread ----
 int controlRoomPair(int slot)const{
  if(slot==pulse::cr::speakerA)return monitorPair.load();
  if(slot>pulse::cr::speakerA&&slot<pulse::cr::speakerCount)return extraSpeakerPair[(size_t)slot-1].load();
  return slot==pulse::cr::headphones?headphonePair.load():-1;}
 bool controlRoomUses(int pair,int exceptSlot=-1)const{if(pair<0)return false;for(int s=0;s<pulse::cr::slotCount;++s)if(s!=exceptSlot&&pairsOverlap(controlRoomPair(s),pair))return true;return false;}
 bool transmittedUses(int pair)const{if(pair<0)return false;if(pairsOverlap(masterPair.load(),pair)||pairsOverlap(broadcastPair.load(),pair)||externalInsertUsesPair(pair))return true;for(auto& a:auxPair)if(pairsOverlap(a.load(),pair))return true;for(auto& c:broadcastCopyPair)if(pairsOverlap(c.load(),pair))return true;return busDirectUsesPair(pair)||monitorMixUsesPair(pair);}
 // A Control Room pair must exist on the device and be free of FOH, every AUX, every Broadcast destination and the
 // other Control Room outputs. It never disarms or arms anything and is allowed while LIVE (it carries no programme).
 bool setControlRoomPair(int slot,int pair){
  if(slot<0||slot>=pulse::cr::slotCount||pair<-1||pair>=pulse::maxOutputChannels/2)return false;
  if(pair>=0){auto* d=devices.getCurrentAudioDevice();if(!d)return false;const auto m=d->getActiveOutputChannels();const auto t=pairTarget(pair);if(!t.valid()||!m[t.left]||(!t.mono()&&!m[t.right]))return false; // monitoring needs every physical channel of the target
   if(transmittedUses(pair)||controlRoomUses(pair,slot))return false;}
  if(slot==pulse::cr::speakerA)monitorPair=pair;else if(slot<pulse::cr::speakerCount)extraSpeakerPair[(size_t)slot-1]=pair;else headphonePair=pair;
  return true;}
 pulse::cr::Route controlRoomRoute(int slot)const{
  const int p=controlRoomPair(slot);if(p<0)return pulse::cr::Route::off;
  auto* d=devices.getCurrentAudioDevice();if(!d||deviceFault.load())return pulse::cr::Route::noDevice;
  {const auto m=d->getActiveOutputChannels();const auto t=pairTarget(p);if(!t.valid()||!m[t.left]||(!t.mono()&&!m[t.right]))return pulse::cr::Route::missingOnDevice;}
  if(transmittedUses(p)||controlRoomUses(p,slot))return pulse::cr::Route::conflict;
  return pulse::cr::Route::ready;}
 void clearCue(){cueTarget=-1;}   // Solo Clear: ends every PFL / AFL. Mix solos, faders and outputs are untouched.
 bool selectSpeaker(int s){if(s<-1||s>=pulse::cr::speakerCount)return false;activeSpeaker=s;return true;}   // -1 = speakers off
 float monitorLevelDb()const{return juce::Decibels::gainToDecibels(monitorLevel.load(),-60.f);}
 void setReferenceFromCurrent(){monitorReferenceDb=pulse::cr::clampReferenceDb(monitorLevelDb());}
 void recallReference(){monitorLevel=juce::Decibels::decibelsToGain(pulse::cr::clampReferenceDb(monitorReferenceDb.load()));monitorDim=false;}
 bool atReference()const{return std::abs(monitorLevelDb()-monitorReferenceDb.load())<.05f&&!monitorDim.load()&&!monitorMute.load();}
 bool storeMonitorPreset(int i,const juce::String& name){
  if(i<0||i>=pulse::cr::presetCount)return false;auto& p=monitorPresets[(size_t)i];
  p.used=true;p.name=name.trim().substring(0,32);if(p.name.isEmpty())p.name="Preset "+juce::String(i+1);
  p.source=monitorSource.load();p.destination=monitorDestinationIndex.load();p.speaker=activeSpeaker.load();p.speakerLevel=monitorLevel.load();
  p.headphoneLevel=headphoneLevel.load();p.dimDb=monitorDimDb.load();p.dim=monitorDim.load();p.mono=monitorMono.load();p.cueToSpeakers=cueToSpeakers.load();return true;}
 // Recall changes listening state only: never a pair, a return input, arming, LIVE, mute or anything transmitted.
 bool recallMonitorPreset(int i){
  if(i<0||i>=pulse::cr::presetCount||!monitorPresets[(size_t)i].used)return false;const auto& p=monitorPresets[(size_t)i];
  monitorSource=std::clamp(p.source,0,(int)monitorSourceCount-1);monitorDestinationIndex=std::clamp(p.destination,0,destinationCount-1);selectSpeaker(std::clamp(p.speaker,-1,pulse::cr::speakerCount-1));
  monitorLevel=pulse::cr::clampLevel(p.speakerLevel);headphoneLevel=pulse::cr::clampLevel(p.headphoneLevel);monitorDimDb=pulse::cr::clampDimDb(p.dimDb);
  monitorDim=p.dim;monitorMono=p.mono;cueToSpeakers=p.cueToSpeakers;return true;}
 // True when the hardware input feeds any broadcast channel (its own patch, or the FOH channel it follows).
 bool inputFeedsBroadcast(int input)const{
  if(input<0)return false;
  for(int i=0;i<broadcastChannelCount();++i){const auto& b=broadcastChannel(i);const int src=b.broadcastSource.load();
   if(src==-2&&i<channelCount()){if(ch[i].source.load()==input||ch[i].rightSource.load()==input)return true;}
   else if(src==input||b.broadcastRightSource.load()==input)return true;}
  return false;}
 // External return (e.g. the encoder's or stream's audio coming back): monitored only, never mixed. Refused when the
 // input already feeds the broadcast mix, which would loop the programme back into itself.
 juce::String setReturnInputs(int left,int right){
  if(left<-1||right<-1)return "Invalid input.";
  if(inputFeedsBroadcast(left)||inputFeedsBroadcast(right))return "That input already feeds the broadcast mix; using it as the return would loop the programme back into itself.";
  returnLeft=left;returnRight=left<0?-1:right;return {};}
 bool startBroadcastRecording(const File& f){auto* d=devices.getCurrentAudioDevice();if(!d||!d->isPlaying())return false;return broadcastRecorder.start(f,d->getCurrentSampleRate(),2,std::min(2048,d->getCurrentBufferSizeSamples()));}
 void stopBroadcastRecording(){broadcastRecorder.stop();}
 struct BroadcastLatency{int limiter=0,dynamics=0,rack=0,avDelay=0,pdc=0;int total()const{return limiter+dynamics+rack+avDelay+pdc;}int processing()const{return limiter+dynamics+rack+pdc;}};
 BroadcastLatency broadcastLatency()const{BroadcastLatency l;const double fs=std::max(8000.0,rate.load());l.limiter=pulse::BroadcastTruePeakLimiter::latencySamples;l.dynamics=pulse::BroadcastBusDynamics::lookaheadSamples(fs);
  l.rack=broadcastQualityMode.load()?std::max(0,broadcastInserts.latency(true)):0;l.pdc=broadcastChannelAlign.load()+broadcastBusAlign.load();
  const int applied=broadcastAvAppliedSamples.load();l.avDelay=broadcastAvAuto.load()&&applied>=0?applied:(int)std::lround(fs*broadcastDelayMs.load()/1000.0);return l;}
 // ---- Phase 6 broadcast A/V sync ----
 // Manual: the A/V delay slider sets the delay. Auto: the operator enters the video path delay (camera to programme
 // output, ms) and the A/V delay becomes video - (device input + output latency + Broadcast processing latency), so
 // audio leaves in step with the picture. While LIVE an automatic change is held (no gap on air) until the operator
 // re-syncs or LIVE ends; the residual offset is shown. Positive residual = audio later than video.
 std::atomic<int> broadcastVideoDelayMs{0},deviceInputLatency{0},deviceOutputLatency{0},broadcastAvAppliedSamples{-1},broadcastAvResidualSamples{0},broadcastAvWantedSamples{0};
 std::atomic<bool> broadcastAvAuto{false},broadcastAvResync{false},broadcastAvClamped{false};
 static constexpr int maxVideoDelayMs=2000;
 bool setBroadcastAvSync(bool automatic,int videoMs){if(!canChangeLatencyMode())return false;broadcastVideoDelayMs=std::clamp(videoMs,0,maxVideoDelayMs);broadcastAvAuto=automatic;broadcastAvResync=true;return true;}   // applied on the next block
 void requestAvResync(){broadcastAvResync=true;}   // operator action, allowed while on air: the new delay starts from silence
 int broadcastProcessingLatencyRt()const noexcept{const double fs=std::max(8000.0,rate.load(std::memory_order_relaxed));
  return pulse::BroadcastTruePeakLimiter::latencySamples+pulse::BroadcastBusDynamics::lookaheadSamples(fs)+(broadcastQualityMode.load(std::memory_order_relaxed)?std::max(0,broadcastInserts.latency(true)):0)
   +broadcastChannelAlign.load(std::memory_order_relaxed)+broadcastBusAlign.load(std::memory_order_relaxed);}
 void renderBroadcastCopies(float* const* out,int no,int n,int mPair,int bPair,const std::array<int,pulse::auxMixCount>& pair,bool feed){
  for(int c=0;c<broadcastCopyCount;++c){
   const int p=broadcastCopyPair[(size_t)c].load();bool available=p>=0&&p!=mPair&&p!=bPair&&pulse::outputPairAvailable(out,no,p);
   for(int a=0;a<pulse::auxMixCount;++a)if(pair[(size_t)a]==p)available=false;
   for(int o=0;o<c;++o)if(broadcastCopyPair[(size_t)o].load()==p)available=false;
   broadcastCopyAvailable[(size_t)c]=available;
   const bool active=available&&feed&&enabled.load();destinations[(size_t)c+1].active=active;
   if(!active){broadcastCopyPeak[(size_t)c]=0.f;broadcastCopyApplied[(size_t)c]=0.f;continue;}
   const float target=std::clamp(broadcastCopyGain[(size_t)c].load(),0.f,1.f),from=broadcastCopyApplied[(size_t)c];float peak=0.f;
   for(int k=0;k<2;++k){const float* src=out[2*bPair+k];float* dst=out[2*p+k];
    for(int i=0;i<n;++i){const float g=from+(target-from)*(float)(i+1)/(float)n;dst[i]=src[i]*g;peak=std::max(peak,std::abs(dst[i]));}}
   broadcastCopyApplied[(size_t)c]=target;broadcastCopyPeak[(size_t)c]=peak;
  }
 }
 bool setBroadcastDelayMs(int milliseconds){if(!canChangeLatencyMode())return false;broadcastDelayMs=std::clamp(milliseconds,0,maxBroadcastDelayMs);return true;}
 bool setBroadcastSendsEnabled(bool enabled){
  if(!canEditInserts())return false;
  if(broadcastSends.enabled.load()==enabled)return true;
  {ControlledRestart restart(*this);broadcastSends.enabled=enabled;}
  return true;
 }
 bool setBroadcastEqEnabled(bool on){if(!canEditInserts())return false;broadcastEqEnabled=on;return true;}
 bool setBroadcastEqGain(int band,float db){if(!canEditInserts()||band<0||band>=pulse::BroadcastEq::bands||!std::isfinite(db))return false;broadcastEqGain[(size_t)band]=std::clamp(db,-12.f,12.f);return true;}
 void prepareAlignment(){
  bool on=compensated.load();channelDelay.assign(on?channelCount():0,0);channelGroup.assign(on?channelCount():0,0);
  for(auto& rack:channelInserts)rack.prepareAlignment(on);for(auto& rack:busInserts)rack.prepareAlignment(on);
  broadcastInserts.prepareAlignment(false);
  {const bool bc=broadcastQualityMode.load();const int cap=bc?pulse::maxAlignmentLatency:0;
   for(auto& rack:broadcastBusInserts)rack.prepareAlignment(bc);for(auto& t:independentBroadcast)if(t.inserts)t.inserts->prepareAlignment(bc);
   for(auto& a:broadcastInputAlign)a.prepare(cap);broadcastInputLast.fill(-1);
   for(auto& a:broadcastSendAlign)a.prepare(cap);for(auto& a:broadcastSendLateAlign)a.prepare(cap);broadcastSendLast={{-1,-1}};broadcastSendLateLast={{-1,-1}};
   broadcastChannelAlign=0;broadcastBusAlign=0;broadcastAlignmentFault=false;}
  for(auto& a:busSendAlign)a.prepare(on?pulse::maxAlignmentLatency:0);busSendLast.fill(-1);busSendDelay.fill(0);sendAlignFault=false;
  for(auto& rack:channelInserts)rack.prepareKeyAlignment();for(auto& rack:busInserts)rack.prepareKeyAlignment();
  for(auto& a:arrangementAlign)a.prepare(on?pulse::maxAlignmentLatency:0);arrangementLast.fill(-1);playbackAlignment.prepare(on?pulse::maxAlignmentLatency:0);playbackDelay=-1;alignmentSamples=0;alignmentFault=false;
  for(auto& send:trackSendAlignment)send.prepare(on?pulse::maxAlignmentLatency:0);
  trackSendDelay=-1;
  // Preallocate up to 500 ms at the active device rate outside the live callback.
  broadcastAVDelay.prepare((int)std::ceil(std::max(1.0,rate.load())*maxBroadcastDelayMs/1000.0)+1);
  broadcastDelayLastSamples=-1;broadcastDelayWasActive=false;
  broadcastEq.reset();broadcastDynamics.reset();broadcastDynamics.clearDelay();broadcastDynamicsLowReductionDb=0.f;broadcastDynamicsGlueReductionDb=0.f;
 }
 bool setCompensated(bool on){
  if(!canChangeLatencyMode())return false;if(on==compensated.load())return true;
  if(clipLoop)return false;
  std::optional<SuspendTimeline> paused;
  if(timeline)paused.emplace(*this);
  {ControlledRestart restart(*this);compensated=on;prepareAlignment();}return true;
 }
 // Plugin delay compensation over the bus graph (AdvancedRouting.h): channels align at their bus, each bus's output
 // aligns with the other inputs of the bus it feeds, and buses feeding Main align with the longest path.
 bool calculateAlignment(int ni,const float* const* in,unsigned routed=0,int timelineLatency=0,const std::array<int,B>* targets=nullptr){
  if(channelDelay.size()!=(size_t)channelCount()||channelGroup.size()!=channelDelay.size())return false;
  std::array<int,B> target{};if(targets)target=*targets;else{target=busTargets();pulse::routing::breakCycles(target);}
  std::array<int,B> order{};pulse::routing::busOrder(target,order);
  std::array<int,B> channelMax{},busLat{};std::array<bool,B> channelUsed{};
  for(int c=0;c<channelCount();++c){int group=std::clamp(ch[c].bus.load(),0,B-1);channelGroup[c]=group;int src=ch[c].source.load();channelDelay[c]=-1;if(!in||src<0||src>=ni||!in[src])continue;
   int latency=channelInserts[c].latency(true);if(latency<0)return false;channelDelay[c]=latency;channelUsed[group]=true;channelMax[group]=std::max(channelMax[group],latency);
  }
  for(int b=0;b<B;++b)busLat[b]=busInserts[b].latency(true);
  const auto plan=pulse::routing::planBusAlignment(target,order,channelMax,channelUsed,busLat,routed,timelineLatency,pulse::maxAlignmentLatency);
  if(!plan.valid)return false;
  for(int c=0;c<channelCount();++c)if(channelDelay[c]>=0)channelDelay[c]=plan.arrival[(size_t)channelGroup[c]]-channelDelay[c];
  for(int b=0;b<B;++b){busDelay[b]=plan.busDelay[(size_t)b];arrangementDelay[b]=plan.arrangementDelay[(size_t)b];busSendDelay[(size_t)b]=plan.sendDelay[(size_t)b];busArrival[(size_t)b]=plan.arrival[(size_t)b];}
  alignmentSamples=plan.total;return true;
 }
 std::unique_ptr<AudioPluginInstance>& masterPlugin=masterInserts.slots[0].plugin; AudioBuffer<float> pluginBuffer; MidiBuffer pluginMidi; std::atomic<bool>& pluginBypass=masterInserts.slots[0].bypass; String deviceError; bool started=false;
 std::atomic<bool> deviceFault{false},deviceFaultNotice{false};std::atomic<unsigned> deviceStopSerial{0};
 Engine(){reserveMixerCapacity();for(auto& t:busOutput)t=pulse::routing::toMain;broadcastMixAutomation.resize(B+1);devices.addMidiInputDeviceCallback({},&midiRouter);for(auto& b:broadcastBuses)b.setSize(2,2048);for(auto& b:broadcastLate)b.setSize(2,2048);broadcastSendLate.setSize(4,2048);sendScratch.setSize(2,2048);for(auto* b:{&programPre,&programPost,&cueBuffer,&mainPre})b->setSize(2,2048);for(int d=0;d<destinationCount;++d)destinations[(size_t)d].name=defaultDestinationName(d);for(auto& g:broadcastBusGain)g=1.f;for(auto& g:busAiGain)g=1.f;for(auto& g:broadcastBusAiGain)g=1.f;for(auto& v:dcaGain)v=1.f;for(auto& v:dcaMute)v=false;for(auto& v:auxSend)v=0.f;for(auto& v:auxGain)v=0.25f;for(auto& v:auxPeak)v=0.f;for(auto& a:auxAvailable)a=false;for(auto& t:stemTrims)t=1.f;for(auto& m:stemMutes)m=false;juce::addDefaultFormatsToManager(pluginFormats);pulse::native::addFormat(pluginFormats);for(auto& g:busGain)g.store(1.f);for(auto& p:busPeak)p.store(0.f);formats.registerBasicFormats(); disk.startThread();stemDisk.startThread();}
 static File deviceSettingsFile(){return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PulseStudio").getChildFile("audio-device.xml");}
 String saveDeviceSettings(){
  if(!canEditInserts())return "Stop live audio, playback and recording before saving device settings.";
  auto* d=devices.getCurrentAudioDevice();if(!d||!d->isPlaying())return "No active audio device.";
  auto xml=devices.createStateXml();
  if(!xml)return "Select the driver and channel configuration in Device first.";
  auto file=deviceSettingsFile();
  if(!file.getParentDirectory().createDirectory().wasOk()||!xml->writeTo(file))return "Could not write audio-device settings.";
  return {};
 }
 void startAudio(){if(started)return;started=true;auto file=deviceSettingsFile();auto saved=file.existsAsFile()&&file.getSize()<1024*1024?XmlDocument::parse(file):nullptr;
  // Restore the last explicitly saved driver, sample rate, buffer and channel masks.
  // Never arm live monitoring or auxiliary outputs automatically.
  enabled=false;if(saved)deviceError=devices.initialise(2,2,saved.get(),false);devices.addAudioCallback(this);
 }
 // Open exactly the selected endpoints without first opening a default device.
 // Count-based entry point: the first N inputs and outputs (either may be 0).
 String openSelectedDevice(const String& type,const String& input,const String& output,double sampleRate,int bufferSize,int inputCount,int outputCount){
  if(inputCount<0||outputCount<0||inputCount>pulse::devcfg::maxChannels||outputCount>pulse::devcfg::maxChannels)return "Select valid channel counts.";
  pulse::devcfg::Request r;r.type=type;r.inputDevice=input;r.outputDevice=output;r.sampleRate=sampleRate;r.bufferSize=bufferSize;
  r.inputs=pulse::devcfg::firstChannels(input.isEmpty()?0:inputCount);r.outputs=pulse::devcfg::firstChannels(output.isEmpty()?0:outputCount);
  return openDevice(r);
 }
 // Opens one explicit configuration: independent input/output devices where the backend
 // allows it, any individual channels on each side, zero inputs or zero outputs.
 // Never enables LIVE, never arms an output, never changes a route.
 String openDevice(pulse::devcfg::Request r){
  if(!canChangeLatencyMode())return "Set the Broadcast Master to No output, unassign the Broadcast copies, and stop playback and recording first (the change restarts the audio engine).";
  AudioIODeviceType* type=nullptr;for(auto* t:devices.getAvailableDeviceTypes())if(t->getTypeName()==r.type)type=t;
  if(r.type.isNotEmpty()&&!type)return "Selected audio backend is unavailable.";
  const bool shared=type&&!type->hasSeparateInputsAndOutputs();
  const auto selected=r; // preference key: the endpoints the operator chose
  if(shared){const auto name=r.outputDevice.isNotEmpty()?r.outputDevice:r.inputDevice;r.inputDevice=r.outputDevice=name;}
  if(auto invalid=pulse::devcfg::validate(r);invalid.isNotEmpty())return invalid; // checked as selected, before unused endpoints are dropped
  if(!shared){if(r.inputs.isZero())r.inputDevice.clear();if(r.outputs.isZero())r.outputDevice.clear();} // an unused endpoint is not opened
  if(auto invalid=pulse::devcfg::validate(r);invalid.isNotEmpty())return invalid;
  if((r.outputDevice.isNotEmpty()&&!type->getDeviceNames(false).contains(r.outputDevice)&&!(shared&&type->getDeviceNames(true).contains(r.outputDevice)))
   ||(!shared&&r.inputDevice.isNotEmpty()&&!type->getDeviceNames(true).contains(r.inputDevice)))return "The selected device is no longer listed. Refresh devices.";
  XmlElement xml("DEVICESETUP");xml.setAttribute("deviceType",r.type);xml.setAttribute("audioInputDeviceName",r.inputDevice);xml.setAttribute("audioOutputDeviceName",r.outputDevice);
  if(r.sampleRate>0)xml.setAttribute("audioDeviceRate",r.sampleRate);
  if(r.bufferSize>0)xml.setAttribute("audioDeviceBufferSize",r.bufferSize);
  xml.setAttribute("audioDeviceInChans",r.inputs.toString(2));xml.setAttribute("audioDeviceOutChans",r.outputs.toString(2));
  enabled=false;devices.closeAudioDevice();deviceFault=false;deviceFaultNotice=false;deviceNotice.clear();
  auto error=devices.initialise(0,0,&xml,false);
  auto* d=devices.getCurrentAudioDevice();
  if(error.isEmpty()&&(!d||!d->isOpen()||!d->isPlaying()))error="The driver did not enter a running state.";
  if(error.isNotEmpty()){devices.closeAudioDevice();deviceError=r.type+" | in: "+(r.inputDevice.isEmpty()?String("<none>"):r.inputDevice)+" | out: "+(r.outputDevice.isEmpty()?String("<none>"):r.outputDevice)+" | "+String(r.sampleRate,0)+" Hz | "+String(r.bufferSize)+" samples | requested inputs "+pulse::devcfg::channelList(r.inputs)+", outputs "+pulse::devcfg::channelList(r.outputs)+": "+error;return deviceError;}
  enabled=d->isPlaying()&&!deviceFault.load(); // Phase 12: a running device is Audio Engine Connected; opening never arms an output
  const auto actualIn=d->getActiveInputChannels(),actualOut=d->getActiveOutputChannels();
  deviceNotice=pulse::devcfg::compareWithRequest(r,actualIn,actualOut);
  {BigInteger extra;for(int i=actualOut.findNextSetBit(0);i>=0;i=actualOut.findNextSetBit(i+1))if(!r.outputs[i])extra.setBit(i);if(!extra.isZero())deviceNotice<<(deviceNotice.isEmpty()?"":"\n")<<"The driver keeps outputs "<<pulse::devcfg::channelList(extra)<<" open although they were not requested. They are cleared every block and stay silent; nothing is routed to them unless you assign it.";}
  if(auto stereo=pulse::devcfg::stereoNote(actualOut);stereo.isNotEmpty())deviceNotice<<(deviceNotice.isEmpty()?"":"\n")<<stereo;
  if(r.bufferSize>0&&d->getCurrentBufferSizeSamples()!=r.bufferSize){String sizes;for(auto v:d->getAvailableBufferSizes())sizes<<(sizes.isEmpty()?"":", ")<<v;   /* Phase 2: only driver-supported buffer sizes run */
   deviceNotice<<(deviceNotice.isEmpty()?"":"\n")<<"The driver does not run "<<r.bufferSize<<" samples; it chose "<<d->getCurrentBufferSizeSamples()<<" samples. Sizes it offers: "<<(sizes.isEmpty()?String("not reported"):sizes)<<".";}
  auto remembered=selected;remembered.inputs=actualIn;remembered.outputs=actualOut;remembered.sampleRate=d->getCurrentSampleRate();remembered.bufferSize=d->getCurrentBufferSizeSamples();remembered.totalInputs=d->getInputChannelNames().size();remembered.totalOutputs=d->getOutputChannelNames().size();
  if(shared)remembered.inputDevice=remembered.outputDevice=r.outputDevice;
  devicePreferences.remember(remembered);
  deviceError.clear();return {};
 }
 // Reopens the running device with a new channel selection (same backend, endpoints, rate and buffer).
 // If the driver refuses, the previous selection is reopened with every output disarmed and the refusal is reported.
 String applyChannelSelection(const BigInteger& inputs,const BigInteger& outputs){
  if(!canChangeLatencyMode())return "Set the Broadcast Master to No output, unassign the Broadcast copies, and stop recording or playback first: changing channels restarts the audio engine.";
  auto* d=devices.getCurrentAudioDevice();if(!d||!d->isPlaying())return "Connect an audio device first.";
  const auto setup=devices.getAudioDeviceSetup();pulse::devcfg::Request r,previous;
  r.type=devices.getCurrentAudioDeviceType();r.inputDevice=setup.inputDeviceName;r.outputDevice=setup.outputDeviceName;r.sampleRate=d->getCurrentSampleRate();r.bufferSize=d->getCurrentBufferSizeSamples();
  previous=r;previous.inputs=d->getActiveInputChannels();previous.outputs=d->getActiveOutputChannels();
  r.inputs=inputs;r.outputs=outputs;
  if(auto invalid=pulse::devcfg::validate(r);invalid.isNotEmpty())return invalid;
  auto error=openDevice(r);if(error.isEmpty())return {};
  if(openDevice(previous).isEmpty()){deviceError=error;return error+"\nThe previous channel selection was reopened; output assignments are unchanged.";}
  return error;
 }
 pulse::devcfg::Preferences devicePreferences{deviceSettingsFile().getSiblingFile("audio-device-preferences.xml")};
 String deviceNotice; // driver limitations found by the last explicit open; shown with the device setup
 // Routing index list: entry i is physical channel i, so a route keeps its hardware channel when
 // other channels are enabled or disabled. Disabled channels inside the range are marked.
 // UNI-IO-01: operator aliases (channelAliases) replace the driver's channel name wherever channels are listed.
 pulse::io::Aliases channelAliases{deviceSettingsFile().getSiblingFile("audio-channel-aliases.xml")};
 String deviceEndpointName(bool input){const auto s=devices.getAudioDeviceSetup();return input?s.inputDeviceName:s.outputDeviceName;}
 StringArray channelDisplayNames(bool input){auto* d=devices.getCurrentAudioDevice();if(!d)return {};auto names=input?d->getInputChannelNames():d->getOutputChannelNames();
  const auto alias=channelAliases.all(devices.getCurrentAudioDeviceType(),deviceEndpointName(input),input,names.size());
  for(int i=0;i<names.size();++i)if(alias[i].isNotEmpty())names.set(i,alias[i]);return names;}
 std::atomic<int> layoutSerial{0};   /* Phase 3: bumped when aliases or the Mono / Stereo layout change, so selectors rebuild */
 bool setChannelAlias(bool input,int channel,const String& alias){auto* d=devices.getCurrentAudioDevice();if(!d)return false;++layoutSerial;return channelAliases.set(devices.getCurrentAudioDeviceType(),deviceEndpointName(input),input,channel,alias);}
 String channelAlias(bool input,int channel){return channelAliases.get(devices.getCurrentAudioDeviceType(),deviceEndpointName(input),input,channel);}
 // Kind of the open input / output device (physical, virtual, network): a display hint the operator can override.
 pulse::io::Kind deviceKind(bool input){return channelAliases.kindOf(devices.getCurrentAudioDeviceType(),deviceEndpointName(input));}
 StringArray activeChannelNames(bool input){
  StringArray result;auto* d=devices.getCurrentAudioDevice();if(!d)return result;
  auto names=channelDisplayNames(input);
  auto mask=input?d->getActiveInputChannels():d->getActiveOutputChannels();
  const int span=mask.isZero()?0:std::min(mask.getHighestBit()+1,pulse::devcfg::maxChannels);
  for(int i=0;i<span;++i)result.add(String(i+1)+" | "+(i<names.size()?names[i]:String(input?"Input":"Output"))+(mask[i]?"":" (disabled)"));
  return result;
 }
 // Phase 3: hardware channel layout (which enabled channels are offered as Mono, which pairs as Stereo) and the
 // simplified source lists built from it. Stored per backend + device next to the aliases; see ChannelLayout.h.
 pulse::layout::Layout channelLayout(bool input){const auto t=devices.getCurrentAudioDeviceType();const auto d=deviceEndpointName(input);
  return {pulse::layout::decode(channelAliases.layoutValue(t,d,input,false)),pulse::layout::decode(channelAliases.layoutValue(t,d,input,true))};}
 bool setChannelLayout(bool input,const pulse::layout::Layout& l){const auto t=devices.getCurrentAudioDeviceType();const auto d=deviceEndpointName(input);if(d.isEmpty()||!devices.getCurrentAudioDevice())return false;++layoutSerial;
  return channelAliases.setLayoutValue(t,d,input,false,pulse::layout::encode(l.monoOff))&&channelAliases.setLayoutValue(t,d,input,true,pulse::layout::encode(l.pairOff));}
 bool setPairAlias(bool input,int pair,const String& alias){if(!devices.getCurrentAudioDevice())return false;++layoutSerial;return channelAliases.setPairAlias(devices.getCurrentAudioDeviceType(),deviceEndpointName(input),input,pair,alias);}
 String pairAlias(bool input,int pair){return channelAliases.pairAlias(devices.getCurrentAudioDeviceType(),deviceEndpointName(input),input,pair);}
 pulse::layout::Device layoutDevice(bool input){pulse::layout::Device r;auto* d=devices.getCurrentAudioDevice();if(!d)return r;
  r.driverNames=input?d->getInputChannelNames():d->getOutputChannelNames();r.span=std::min(r.driverNames.size(),pulse::devcfg::maxChannels);
  r.enabled=input?d->getActiveInputChannels():d->getActiveOutputChannels();if(r.enabled.getHighestBit()>=r.span&&r.span>0)r.enabled.setRange(r.span,r.enabled.getHighestBit()+1-r.span,false);
  const auto t=devices.getCurrentAudioDeviceType();const auto dev=deviceEndpointName(input);
  r.aliases=channelAliases.all(t,dev,input,r.span);r.pairAliases=channelAliases.allPairAliases(t,dev,input,(r.span+1)/2);r.layout=channelLayout(input);r.kind=deviceKind(input);return r;}
 pulse::layout::Instruments layoutInstruments(){pulse::layout::Instruments r;r.firstInput=pulse::LiveInstrument::inputIndex;r.slots=pulse::instrumentSlots;
  for(int k=0;k<r.slots;++k){auto& slot=instrumentSlot(k);r.names.add(slot.loaded()?slot.name():String());}return r;}
 std::vector<pulse::layout::Choice> inputSourceChoices(int left,int right){return pulse::layout::inputChoices(layoutDevice(true),layoutInstruments(),left,right);}
 std::vector<pulse::layout::Choice> outputChoices(){return pulse::layout::outputChoices(layoutDevice(false));}
 // Only the enabled hardware channels, "number | driver name", for display and counts.
 StringArray enabledChannelNames(bool input){
  StringArray result;auto* d=devices.getCurrentAudioDevice();if(!d)return result;
  auto names=channelDisplayNames(input);
  auto mask=input?d->getActiveInputChannels():d->getActiveOutputChannels();
  for(int i=mask.findNextSetBit(0);i>=0&&i<pulse::devcfg::maxChannels;i=mask.findNextSetBit(i+1))result.add(String(i+1)+" | "+(i<names.size()?names[i]:String(input?"Input":"Output")));
  return result;
 }
 bool channelEnabled(bool input,int physical){auto* d=devices.getCurrentAudioDevice();if(!d||physical<0)return false;return (input?d->getActiveInputChannels():d->getActiveOutputChannels())[physical];}
 // Physical-order expansion of the driver's packed channel arrays (see AudioChannelConfig.h).
 pulse::prof::StageProfile stageProfile;   // P3A-10
 pulse::sandbox::WorkReserve ownWorkReserve;   // P3A-12: audio thread only; recent peak of callback work excluding helper waits (s)
 pulse::devcfg::ChannelMap inputMap,outputMap;std::vector<const float*> physicalIn;std::vector<float*> physicalOut;const float* const* deviceIn=nullptr;int deviceInputs=0;
 void configureChannelMaps(const BigInteger& inputs,const BigInteger& outputs){
  inputMap.configure(inputs);outputMap.configure(outputs,pulse::io::physicalOutputLimit);
  physicalIn.assign((size_t)inputMap.span,nullptr);physicalOut.assign((size_t)outputMap.span,nullptr);
  logicalOut.assign((size_t)pulse::maxOutputChannels,nullptr);
 }
 // Logical output bank (DEV-02b; Broadcast Master added in Phase 1 corrective, last index). Main, Broadcast Master, AUX 1-3 and Broadcast 2-3 are mixed and processed
 // (meters, loudness, limiter, programme recording) even when their pair has no enabled physical
 // output: the missing channels are internal buffers that never reach the driver. A pair with only
 // one physical channel plays a mono fold (L+R)/2 there. Physical outputs that nothing is routed to
 // are cleared every block, so a driver that keeps extra outputs open hears silence.
 static constexpr int logicalPairCount=2+pulse::auxMixCount+broadcastCopyCount;static constexpr int broadcastLogicalIndex=logicalPairCount-1;   // logicalState index of the Broadcast Master
 std::vector<float*> logicalOut;AudioBuffer<float> internalOut;
 static constexpr int boundPairCount=logicalPairCount+pulse::cr::slotCount; // logical destinations + Control Room custom targets
 std::array<int,2*boundPairCount> internalBound{};int internalCount=0;
 struct CustomJob{int pair,left,right;};std::array<CustomJob,boundPairCount> customJobs{};int customJobCount=0,customPhysical=0;
 std::array<int,logicalPairCount> monoFold{};int monoFoldCount=0;
 int mainBoundPair=-1,broadcastBoundPair=-1; // audio thread: the pairs Main and Broadcast are mixed into this block (internal pairs when set to No output)
 std::array<std::atomic<int>,logicalPairCount> logicalState{}; // per destination: PairState as int
 enum PairState{pairNone=-1,pairInternal=0,pairMono=1,pairStereo=2,pairMonoOutput=3};
 // Physical state of an output pair on the running device (message thread).
 int pairPhysicalState(int pair){auto* d=devices.getCurrentAudioDevice();if(pair<0||pair>=pulse::maxOutputChannels/2)return pairNone;const auto t=pairTarget(pair);if(!t.valid())return pairNone;if(!d)return pairInternal;const auto m=d->getActiveOutputChannels();
  if(t.mono())return m[t.left]?pairMonoOutput:pairInternal;const int k=(m[t.left]?1:0)+(m[t.right]?1:0);return k==2?pairStereo:k==1?pairMono:pairInternal;}
 static String pairStateText(int state){return state==pairMonoOutput?"mono output (L+R)/2":state==pairStereo?"stereo":state==pairMono?"mono fold (partner channel disabled)":state==pairInternal?"internal only, no physical output (silent)":"not assigned";}
 // Logical destinations and where they play: physical stereo, mono fold, or internal only.
 StringArray logicalRoutingRows(){
  StringArray rows;std::array<int,logicalPairCount> pairs{};pairs[0]=masterPair.load();
  for(int a=0;a<pulse::auxMixCount;++a)pairs[(size_t)(1+a)]=auxPair[(size_t)a].load();
  for(int c=0;c<broadcastCopyCount;++c)pairs[(size_t)(1+pulse::auxMixCount+c)]=broadcastCopyPair[(size_t)c].load();
  pairs[(size_t)broadcastLogicalIndex]=broadcastPair.load();
  for(int k=0;k<logicalPairCount;++k){const int p=pairs[(size_t)k];const bool master=k==0||k==broadcastLogicalIndex;
   const String name=k==0?String("Main Master"):k==broadcastLogicalIndex?String("Broadcast Master"):k<=pulse::auxMixCount?"AUX "+String(k):"Broadcast copy "+String(k-pulse::auxMixCount);
   rows.add(name+"  ->  "+(p<0?String(master?"No output":"--"):pairTarget(p).regular()?"Out "+String(2*p+1)+"/"+String(2*p+2):targetName(p))+"  |  "+(p<0&&master?String("internal only, no physical output (silent)"):pairStateText(p<0?pairNone:pairPhysicalState(p))));}
  return rows;
 }
 float* const* bindLogicalOutputs(float* const* out,int& no,int n) noexcept {
  internalCount=0;monoFoldCount=0;
  if(logicalOut.size()<(size_t)pulse::maxOutputChannels||n>internalOut.getNumSamples()||internalOut.getNumChannels()<2*boundPairCount){for(auto& s:logicalState)s=pairNone;mainBoundPair=-1;broadcastBoundPair=-1;return out;}
  const int physical=std::min(no,pulse::io::physicalOutputLimit);customPhysical=physical;customJobCount=0;
  for(int c=0;c<physical;++c)logicalOut[(size_t)c]=out?out[c]:nullptr;
  int span=physical;
  std::array<int,logicalPairCount> pairs{};pairs[0]=masterPair.load(std::memory_order_relaxed);
  for(int a=0;a<pulse::auxMixCount;++a)pairs[(size_t)(1+a)]=auxPair[(size_t)a].load(std::memory_order_relaxed);
  for(int c=0;c<broadcastCopyCount;++c)pairs[(size_t)(1+pulse::auxMixCount+c)]=broadcastCopyPair[(size_t)c].load(std::memory_order_relaxed);
  pairs[(size_t)broadcastLogicalIndex]=broadcastPair.load(std::memory_order_relaxed);
  // No output: Main and the Broadcast Master each get an internal pair past the physical outputs, distinct from every
  // assigned pair, so both mixers keep processing (meters, loudness, recording) without reaching the driver.
  for(int k:{0,broadcastLogicalIndex})if(pairs[(size_t)k]<0){int q=(physical+1)/2;for(bool clash=true;clash&&q<pulse::maxOutputChannels/2;){clash=false;for(int j=0;j<logicalPairCount;++j)if(j!=k&&pairs[(size_t)j]==q){clash=true;++q;break;}}pairs[(size_t)k]=q<pulse::maxOutputChannels/2?q:-1;}
  mainBoundPair=pairs[0];broadcastBoundPair=pairs[(size_t)broadcastLogicalIndex];
  for(int k=0;k<logicalPairCount;++k){const int p=pairs[(size_t)k];
   if(p<0||p>=pulse::maxOutputChannels/2){logicalState[(size_t)k]=pairNone;continue;}
   int phys=0;
   for(int side=0;side<2;++side){const int ch=2*p+side;
    if(ch<physical&&logicalOut[(size_t)ch]){++phys;continue;}
    bool bound=false;for(int j=0;j<internalCount;++j)if(internalBound[(size_t)j]==ch)bound=true;
    if(bound||internalCount>=(int)internalBound.size())continue;
    float* buf=internalOut.getWritePointer(internalCount);logicalOut[(size_t)ch]=buf;internalBound[(size_t)internalCount++]=ch;span=std::max(span,ch+1);}
   if(pulse::io::isCustom(p)){logicalState[(size_t)k]=bindCustom(p,physical);continue;}
   logicalState[(size_t)k]=phys==2?pairStereo:phys==1?pairMono:pairInternal;
   if(phys==1&&monoFoldCount<logicalPairCount){bool dup=false;for(int j=0;j<monoFoldCount;++j)if(monoFold[(size_t)j]==p)dup=true;if(!dup)monoFold[(size_t)monoFoldCount++]=p;}}
  // Control Room custom targets: mixed into internal buffers like the destinations above (classic Control Room pairs stay physical).
  for(int s=0;s<pulse::cr::slotCount;++s){const int p=controlRoomPair(s);if(!pulse::io::isCustom(p))continue;
   for(int side=0;side<2;++side){const int ch=2*p+side;bool bound=false;for(int j=0;j<internalCount;++j)if(internalBound[(size_t)j]==ch)bound=true;
    if(bound||internalCount>=(int)internalBound.size())continue;logicalOut[(size_t)ch]=internalOut.getWritePointer(internalCount);internalBound[(size_t)internalCount++]=ch;span=std::max(span,ch+1);}
   bindCustom(p,physical);}
  no=span;return logicalOut.data();
 }
 // Records the copy of custom pair p (internal L/R) to its physical channels; returns its PairState. Audio thread.
 int bindCustom(int p,int physical) noexcept {
  const auto t=pairTarget(p);if(!t.valid())return pairNone;
  bool dup=false;for(int j=0;j<customJobCount;++j)if(customJobs[(size_t)j].pair==p)dup=true;
  if(!dup&&customJobCount<(int)customJobs.size())customJobs[(size_t)customJobCount++]={p,t.left,t.right};
  const bool l=t.left<physical&&logicalOut[(size_t)t.left],r=!t.mono()&&t.right<physical&&logicalOut[(size_t)t.right];
  return t.mono()?(l?pairMonoOutput:pairInternal):(l&&r?pairStereo:l||r?pairMono:pairInternal);}
 void finishLogicalOutputs(int n) noexcept {
  // Custom targets: internal L/R to the chosen physical channels. Stereo copies; mono (or a stereo target with one channel
  // missing) plays (L+R)/2. Missing channels stay silent, like a classic pair with no enabled output.
  for(int j=0;j<customJobCount;++j){const auto job=customJobs[(size_t)j];const float* l=logicalOut[(size_t)(2*job.pair)];const float* r=logicalOut[(size_t)(2*job.pair+1)];if(!l||!r)continue;
   float* dl=job.left<customPhysical?logicalOut[(size_t)job.left]:nullptr;float* dr=job.right>=0&&job.right<customPhysical?logicalOut[(size_t)job.right]:nullptr;
   if(dl&&dr){FloatVectorOperations::copy(dl,l,n);FloatVectorOperations::copy(dr,r,n);}
   else if(float* d1=dl?dl:dr){for(int i=0;i<n;++i)d1[i]=.5f*(l[i]+r[i]);}}
  customJobCount=0;
  for(int j=0;j<monoFoldCount;++j){const int p=monoFold[(size_t)j];float* l=logicalOut[(size_t)(2*p)];float* r=logicalOut[(size_t)(2*p+1)];if(!l||!r)continue;
   bool lInternal=false;for(int k=0;k<internalCount;++k)if(internalBound[(size_t)k]==2*p)lInternal=true;
   float* dst=lInternal?r:l;const float* other=lInternal?l:r;for(int i=0;i<n;++i)dst[i]=.5f*(dst[i]+other[i]);}
  for(int k=0;k<internalCount;++k)logicalOut[(size_t)internalBound[(size_t)k]]=nullptr;
  internalCount=0;monoFoldCount=0;
 }
 // Read-only inventory of the backends registered by JUCE. Scanning is
 // explicit and idle-only, because some vendor drivers can block on enumeration.
 StringArray discoverAudioDevices(bool rescan=true){
  StringArray result;
  if(rescan&&!canEditInserts())return result;
  for(auto* type:devices.getAvailableDeviceTypes()){
   if(rescan)type->scanForDevices();
   result.add("["+type->getTypeName()+"]");
   auto ins=type->getDeviceNames(true),outs=type->getDeviceNames(false);
   if(ins.isEmpty()&&outs.isEmpty()){result.add("  No devices reported");continue;}
   if(!type->hasSeparateInputsAndOutputs()){
    StringArray combined=outs;combined.addArray(ins);combined.removeDuplicates(false);
    for(auto& name:combined)result.add("  I/O: "+name);
   }else{
    for(auto& name:ins)result.add("  Input: "+name);
    for(auto& name:outs)result.add("  Output: "+name);
   }
  }
  return result;
 }
 StringArray registeredAudioBackends(){
  StringArray names;for(auto* type:devices.getAvailableDeviceTypes())names.add(type->getTypeName());return names;
 }
 // ======== Phase 4 advanced routing (AdvancedRouting.h, docs/ROUTING.md). Message thread unless marked. ========
 // Bus outputs: Main (default, the pre-Phase-4 behaviour), another bus (subgroup) or none (direct output only).
 std::array<std::atomic<int>,B> busOutput{};   // set to toMain in the constructor
 // Bus direct outputs: a post-fader copy of a bus on its own physical output(s), stereo (first, first+1) or mono (first).
 // Never armed automatically; disarmed with the auxiliaries; transmitted only while LIVE and armed.
 struct BusDirect{std::atomic<int> first{-1};std::atomic<bool> mono{false},available{false},active{false};std::atomic<float> peakL{0.f},peakR{0.f};};
 std::array<BusDirect,B> busDirect;
 // Pre-fader (true) or post-fader (false, the pre-Phase-4 behaviour) for each bus's AUX sends and its reverb/delay sends.
 // Pre-fader sends follow the bus mute but not its fader, pan or solo.
 std::array<std::atomic<bool>,B*pulse::auxMixCount> auxSendPre{};std::array<std::atomic<bool>,B> fxSendPre{};
 std::atomic<bool> routingLock{false};            // operator lock: refuses every routing edit, even when idle
 std::atomic<unsigned> brokenBusCycles{0};        // audio thread: snapshots that needed a cycle broken (should stay 0)
 std::array<std::atomic<float>,pulse::routing::activityInputs> inputActivity{};   // audio thread: per-input block peak
 std::vector<std::pair<int,int>> loopbacks;       // (input, physical output channel) the operator declared as a loopback
 struct RoutingPreset{bool used=false;String name;pulse::routing::Snapshot routes;};
 std::array<RoutingPreset,pulse::routing::presetCount> routingPresets;
 StringArray routingNotices;                    // what the last project load changed in the routing (message thread)
 bool canEditRouting(){return !routingLock.load()&&canEditInserts();}
 bool recordingActive(){const ScopedLock lock(recordLock);return writer!=nullptr||multitrack.active()||trackRecorder.active();}
 // Mixer-strip input and bus selectors: refused while recording or locked, and when they would close a feedback loop.
 // While LIVE they keep their pre-Phase-4 behaviour (deliberate console edits); the routing lock prevents them too.
 // Channel input patch and bus assignment from the mixer strips. Refused while LIVE unless the operator turned on
 // "Allow live routing edits"; lock, recording and feedback protection always apply.
 String stripRouteGuard(){if(routingLock.load())return routingLockedMessage();if(recordingActive())return "Recording is running: stop it before changing input or bus routes.";
  return feedbackLoop();}
 // Same rule for the Routing Matrix grid, the Input Patch page and the engine API (patchChannel / setChannelBus).
 bool canEditChannelRoutes(){return !routingLock.load()&&!recordingActive();}   // Phase 12: channel input patch / bus assignment follow the routing lock and recording protection only
 static String routingLockedMessage(){return "Routing is locked: release the routing lock (Routing > Buses & flow), and stop recording or arrangement playback, to change routes.";}
 std::array<int,B> busTargets()const{std::array<int,B> t{};for(int b=0;b<B;++b)t[(size_t)b]=busOutput[(size_t)b].load(std::memory_order_relaxed);return t;}
 bool directCovers(int bus,int channel)const{const int f=busDirect[(size_t)bus].first.load(std::memory_order_relaxed);return f>=0&&channel>=0&&(channel==f||(!busDirect[(size_t)bus].mono.load(std::memory_order_relaxed)&&channel==f+1));}
 bool busDirectUsesPair(int pair,int exceptBus=-1)const{if(pair<0)return false;const auto t=pairTarget(pair);for(int b=0;b<B;++b)if(b!=exceptBus&&(directCovers(b,t.left)||directCovers(b,t.right)))return true;return false;}
 // Any destination that writes this physical output channel (FOH, AUX, Broadcast copies, Control Room, other bus directs).
 bool outputChannelTaken(int channel,int exceptBus=-1)const{
  if(channel<0)return false;const int p=channel/2;
  if(pairCovers(masterPair.load(),channel)||pairCovers(broadcastPair.load(),channel))return true;for(int s=0;s<pulse::cr::slotCount;++s)if(pairCovers(controlRoomPair(s),channel))return true;for(auto& a:auxPair)if(pairCovers(a.load(),channel))return true;for(auto& c:broadcastCopyPair)if(pairCovers(c.load(),channel))return true;
  if(externalInsertUsesPair(p)||monitorMixCovers(channel))return true;
  for(int b=0;b<B;++b)if(b!=exceptBus&&directCovers(b,channel))return true;return false;}
 // ---- Phase 2 (P2-IEM-01): musician monitor mixes (MonitorMix.h) ----
 // Optional (none by default). Each mix has its own output target, master level and mute, and one send and pan per Main
 // channel. Fed inside the same callback from a tap before inserts, PDC and the Broadcast mixer: 0 samples of added latency.
 std::array<pulse::iem::Mix,pulse::iem::maxMixes> iem;
 AudioBuffer<float> iemBus,iemTap;   // iemBus: L/R per mix; iemTap: one channel's tap. Sized at device start, never on the audio thread.
 std::uint32_t iemBlockSerial=0;std::array<bool,pulse::iem::maxMixes> iemActive{};std::array<pulse::io::Target,pulse::iem::maxMixes> iemTarget{};
 int iemActiveCount=0,iemPhysical=0;bool iemChannelTaps=false,iemInputTaps=false;
 std::array<int,pulse::iem::maxMixes> iemTapMode{};
 std::array<bool,pulse::iem::maxMixes> iemPhysicalWrite{};
 std::array<std::atomic<bool>,pulse::iem::maxMixes> resetMix{};
 std::atomic<std::uint64_t> iemBlocksRendered{0};
 int monitorMixCount()const{int k=0;for(auto& m:iem)if(m.exists.load())++k;return k;}
 bool monitorMixUsesPair(int pair,int except=-1)const{if(pair<0)return false;for(int m=0;m<pulse::iem::maxMixes;++m)if(m!=except&&iem[(size_t)m].exists.load()&&pairsOverlap(iem[(size_t)m].pair.load(),pair))return true;return false;}
 bool monitorMixCovers(int channel,int except=-1)const{if(channel<0)return false;for(int m=0;m<pulse::iem::maxMixes;++m)if(m!=except&&iem[(size_t)m].exists.load()&&pairCovers(iem[(size_t)m].pair.load(),channel))return true;return false;}
 String monitorMixName(int m)const{if(m<0||m>=pulse::iem::maxMixes)return {};const auto& x=iem[(size_t)m];return x.name.isNotEmpty()?x.name:"Monitor "+String(m+1);}
 // Message thread. Returns the new mix index, or -1 when all mixes are in use. The mix starts with no output and no sends.
 int addMonitorMix(const String& name={}){
  for(int m=0;m<pulse::iem::maxMixes;++m){auto& x=iem[(size_t)m];if(x.exists.load())continue;
   for(auto& c:ch){c.iemSend[(size_t)m]=0.f;c.iemPan[(size_t)m]=0.f;}
   x.mute=false;x.postFader=false;x.pair=-1;x.tap=(int)pulse::iem::tapChannel;x.gain=1.f;x.peakL=0.f;x.peakR=0.f;x.name=name.trim().substring(0,40);
   resetMix[(size_t)m]=true;x.exists.store(true,std::memory_order_release);return m;}
  return -1;}
 // Message thread. The audio thread stops reading the mix at its next block; its sends are then cleared.
 bool removeMonitorMix(int m){
  if(m<0||m>=pulse::iem::maxMixes||!iem[(size_t)m].exists.load())return false;
  auto& x=iem[(size_t)m];x.exists.store(false,std::memory_order_release);x.pair=-1;x.available=false;x.peakL=0.f;x.peakR=0.f;x.name.clear();
  for(auto& c:ch){c.iemSend[(size_t)m]=0.f;c.iemPan[(size_t)m]=0.f;}
  return true;}
 // Why an output would be refused for monitor mix m (empty: accepted). Allowed while audio runs: a monitor mix carries no programme.
 String monitorMixRouteRefusal(int m,int pair)const{
  if(m<0||m>=pulse::iem::maxMixes||!iem[(size_t)m].exists.load())return "That monitor mix does not exist.";
  if(pair<0)return {};
  if(pair>=pulse::maxOutputChannels/2)return "That output does not exist.";
  auto* d=devices.getCurrentAudioDevice();if(!d)return "No audio device is open. Connect one in Audio interface first.";
  const auto t=pairTarget(pair);if(!t.valid())return "That output target is not set up.";
  const auto active=d->getActiveOutputChannels();
  if(!active[t.left]||(!t.mono()&&!active[t.right]))return targetName(pair)+" is not enabled on "+d->getName()+": a monitor mix needs every channel of its output.";
  if(auto u=outputPairUser(pair,-1,-1,m);u.isNotEmpty())return targetName(pair)+(t.mono()?" already carries ":" already carry ")+u+". Choose another output, or set "+u+" to No output first.";
  return {};}
 String setMonitorMixPair(int m,int pair){if(auto r=monitorMixRouteRefusal(m,pair);r.isNotEmpty())return r;iem[(size_t)m].pair=pair<0?-1:pair;return {};}
 bool setMonitorSend(int channel,int m,float level){if(channel<0||channel>=channelCount()||m<0||m>=pulse::iem::maxMixes||!iem[(size_t)m].exists.load()||!std::isfinite(level))return false;ch[channel].iemSend[(size_t)m]=std::clamp(level,0.f,2.f);return true;}
 bool setMonitorPan(int channel,int m,float pan){if(channel<0||channel>=channelCount()||m<0||m>=pulse::iem::maxMixes||!std::isfinite(pan))return false;ch[channel].iemPan[(size_t)m]=std::clamp(pan,-1.f,1.f);return true;}
 bool setMonitorMixLevel(int m,float gain,bool mute){if(m<0||m>=pulse::iem::maxMixes||!iem[(size_t)m].exists.load()||!std::isfinite(gain))return false;iem[(size_t)m].gain=std::clamp(gain,0.f,2.f);iem[(size_t)m].mute=mute;return true;}
 bool setMonitorMixTap(int m,int tap,bool postFader){if(m<0||m>=pulse::iem::maxMixes||!iem[(size_t)m].exists.load()||(tap!=pulse::iem::tapChannel&&tap!=pulse::iem::tapInput))return false;iem[(size_t)m].tap=tap;iem[(size_t)m].postFader=postFader;return true;}
 bool setMonitorMixName(int m,const String& name){if(m<0||m>=pulse::iem::maxMixes||!iem[(size_t)m].exists.load())return false;iem[(size_t)m].name=name.trim().substring(0,40);return true;}
 // Audio thread, start of every callback (after the logical outputs are bound): which mixes play this block.
 void beginMonitorMixes(float* const* out,int no,int n)noexcept{
  ++iemBlockSerial;iemActiveCount=0;iemChannelTaps=iemInputTaps=false;
  const bool sized=n>0&&n<=iemBus.getNumSamples()&&iemBus.getNumChannels()>=2*pulse::iem::maxMixes&&n<=iemTap.getNumSamples()&&iemTap.getNumChannels()>=2;
  const bool running=sized&&out&&enabled.load(std::memory_order_relaxed)&&!deviceFault.load(std::memory_order_relaxed);
  const int physical=std::min(iemPhysical,no);
  for(int m=0;m<pulse::iem::maxMixes;++m){auto& x=iem[(size_t)m];bool on=false;
   const bool active=running&&x.exists.load(std::memory_order_acquire);
   if(!active&&!iemActive[m]&&!x.available.load(std::memory_order_relaxed))continue;
   if(active&&resetMix[m].load(std::memory_order_acquire)&&resetMix[m].exchange(false)){x.applied=0.f;for(auto& c:ch)c.iemAppliedL[m]=c.iemAppliedR[m]=0.f;}
   if(active){const int p=x.pair.load(std::memory_order_relaxed);
    if(p>=0){const auto t=pairTarget(p);if(!iemPhysicalWrite[m]||!(iemTarget[m]==t))x.applied=0.f;on=t.valid()&&t.left<physical&&out[t.left]&&(t.mono()||(t.right<physical&&out[t.right]));iemTarget[(size_t)m]=t;}}
   x.available.store(on,std::memory_order_relaxed);iemPhysicalWrite[m]=on;iemActive[m]=active;
   if(!active){x.applied=0.f;x.peakL.store(0.f,std::memory_order_relaxed);x.peakR.store(0.f,std::memory_order_relaxed);continue;}
   ++iemActiveCount;iemTapMode[m]=x.tap.load(std::memory_order_relaxed);
   if(iemTapMode[m]==pulse::iem::tapChannel)iemChannelTaps=true;else iemInputTaps=true;
   FloatVectorOperations::clear(iemBus.getWritePointer(2*m),n);FloatVectorOperations::clear(iemBus.getWritePointer(2*m+1),n);}
 }
 // Audio thread: the channel feeds at least one playing channel-tap mix (or is still ramping out of one).
 bool monitorChannelFeeds(const Channel& s)const noexcept{
  if(!iemChannelTaps)return false;
  for(int m=0;m<pulse::iem::maxMixes;++m)if(iemActive[(size_t)m]&&iemTapMode[m]==pulse::iem::tapChannel&&(s.iemSend[(size_t)m].load(std::memory_order_relaxed)>0.f||s.iemAppliedL[(size_t)m]!=0.f||s.iemAppliedR[(size_t)m]!=0.f))return true;
  return false;}
 // Audio thread: adds one source (channel tap or input tap) of channel s to every playing mix that uses that tap.
 // mainGain is the channel's Main fader gain (fader x DCA x AI, 0 when muted / soloed out), used by post-fader mixes.
 void mixMonitorSource(Channel& s,const float* l,const float* r,bool stereo,float scale,float mainGain,int tap,int n)noexcept{
  for(int m=0;m<pulse::iem::maxMixes;++m){if(!iemActive[(size_t)m])continue;const auto& x=iem[(size_t)m];if(iemTapMode[m]!=tap)continue;
   const float send=(s.removing.load(std::memory_order_relaxed)?0.f:s.iemSend[(size_t)m].load(std::memory_order_relaxed))*(x.postFader.load(std::memory_order_relaxed)?mainGain:1.f)*scale;
   float pl=0.f,pr=0.f;pulse::iem::panGains(s.iemPan[(size_t)m].load(std::memory_order_relaxed),stereo,pl,pr);
   float& al=s.iemAppliedL[(size_t)m];float& ar=s.iemAppliedR[(size_t)m];const float tl=send*pl,tr=send*pr;
   pulse::iem::addRamped(iemBus.getWritePointer(2*m),l,n,al,tl);pulse::iem::addRamped(iemBus.getWritePointer(2*m+1),stereo&&r?r:l,n,ar,tr);al=tl;ar=tr;}
 }
 static constexpr float iemSilent=1.0e-9f;
 // Audio thread, inside the Main channel loop: the channel tap (pre-fader, post channel processing) of channel s.
 void mixMonitorChannel(Channel& s,const float* l,const float* r,bool stereo,float mainGain,int n)noexcept{
  mixMonitorSource(s,l,r,stereo,1.f,mainGain,pulse::iem::tapChannel,n);s.iemBlock=iemBlockSerial;}
 // Audio thread, after the mixers: input taps, channel taps the Main loop did not reach (Main path unavailable this
 // block: they fall back to the input tap), master level / mute ramps, output and meters.
 void renderMonitorMixes(const float* const* in,int ni,float* const* out,int n)noexcept{
  if(iemActiveCount==0||!out)return;
  bool solo=false;for(int c=0;c<channelCount();++c)solo|=ch[c].solo.load(std::memory_order_relaxed);
  for(int c=0;c<channelCount();++c){auto& s=ch[c];if(!iemInputTaps&&s.iemBlock==iemBlockSerial)continue;
   bool any=false;
   for(int m=0;m<pulse::iem::maxMixes&&!any;++m)if(iemActive[(size_t)m]&&(s.iemSend[(size_t)m].load(std::memory_order_relaxed)>0.f||s.iemAppliedL[(size_t)m]!=0.f||s.iemAppliedR[(size_t)m]!=0.f))any=true;
   if(!any)continue;
   const int src=s.source.load(std::memory_order_relaxed),rs=s.rightSource.load(std::memory_order_relaxed);
   const float* x=in&&src>=0&&src<ni?in[src]:nullptr;const float* xr=in&&rs>=0&&rs<ni?in[rs]:nullptr;
   const int dca=s.dca.load(std::memory_order_relaxed);const float dg=dca>=0&&dca<dcaCount?(dcaMute[dca].load(std::memory_order_relaxed)?0.f:dcaGain[dca].load(std::memory_order_relaxed)):1.f;
   const float mainGain=(enabled.load(std::memory_order_relaxed)&&!s.mute.load(std::memory_order_relaxed)&&!s.removing.load(std::memory_order_relaxed)&&(!solo||s.solo.load(std::memory_order_relaxed)))?s.gain.load(std::memory_order_relaxed)*dg*s.aiGain.load(std::memory_order_relaxed):0.f;
   const float trim=pulse::dbGain(std::clamp(s.trimDb.load(std::memory_order_relaxed),-24.f,24.f))*(s.polarity.load(std::memory_order_relaxed)?-1.f:1.f);
   if(!x){for(int m=0;m<pulse::iem::maxMixes;++m){s.iemAppliedL[(size_t)m]=0.f;s.iemAppliedR[(size_t)m]=0.f;}continue;}   /* no input this block: nothing to ramp from */
   mixMonitorSource(s,x,xr,rs>=0,trim,mainGain,pulse::iem::tapInput,n);
   if(s.iemBlock!=iemBlockSerial)mixMonitorSource(s,x,xr,rs>=0,trim,mainGain,pulse::iem::tapChannel,n);}
  for(int m=0;m<pulse::iem::maxMixes;++m){if(!iemActive[(size_t)m])continue;auto& x=iem[(size_t)m];
   const float target=x.mute.load(std::memory_order_relaxed)?0.f:std::clamp(x.gain.load(std::memory_order_relaxed),0.f,2.f);
   const auto t=iemTarget[(size_t)m];float* dl=iemPhysicalWrite[m]?out[t.left]:nullptr;float* dr=dl&&!t.mono()?out[t.right]:nullptr;
   const float* bl=iemBus.getReadPointer(2*m);const float* br=iemBus.getReadPointer(2*m+1);
   const float from=x.applied,step=(target-from)/(float)n;float g=from,pkL=0.f,pkR=0.f;
   for(int i=0;i<n;++i){g+=step;const float l=bl[i]*g,r=br[i]*g;
    if(!dl){pkL=std::max(pkL,std::abs(l));pkR=std::max(pkR,std::abs(r));}
    else if(dr){const float a=pulse::safeOutputSample(dl[i]+l),b=pulse::safeOutputSample(dr[i]+r);dl[i]=a;dr[i]=b;pkL=std::max(pkL,std::abs(l));pkR=std::max(pkR,std::abs(r));}
    else{const float v=.5f*(l+r);dl[i]=pulse::safeOutputSample(dl[i]+v);pkL=std::max(pkL,std::abs(v));pkR=pkL;}}
   x.applied=target;x.peakL.store(pkL,std::memory_order_relaxed);x.peakR.store(pkR,std::memory_order_relaxed);}
  iemBlocksRendered.fetch_add(1,std::memory_order_relaxed);
 }
 // ---- Phase 6 external hardware inserts (HardwareInsert.h) ----
 pulse::hwinsert::DeviceIo deviceIo;pulse::hwinsert::LoopMeasure loopMeasure;
 template<class F> void forEachLiveRack(F&& f)const{for(int r=0;r<=lastBroadcastRackIndex();++r)f(r,rackAt(r));}
 const pulse::hwinsert::ExternalInsert* externalInsertAt(int rack,int slot)const{
  if(rack<0||rack>lastBroadcastRackIndex()||slot<0||slot>=pulse::insertsPerRack)return nullptr;return dynamic_cast<const pulse::hwinsert::ExternalInsert*>(rackAt(rack).slots[(size_t)slot].plugin.get());}
 bool externalInsertUsesPair(int pair,const pulse::hwinsert::ExternalInsert* except=nullptr)const{
  if(pair<0)return false;bool used=false;
  forEachLiveRack([&](int,const pulse::InsertRack& rack){for(const auto& slot:rack.slots)if(auto* x=dynamic_cast<const pulse::hwinsert::ExternalInsert*>(slot.plugin.get());x&&x!=except&&pairsOverlap(x->sendChannel()/2,pair))used=true;});
  return used;}
 bool inputInUse(int input)const{
  if(input<0)return false;if(inputFeedsBroadcast(input)||returnLeft.load()==input||returnRight.load()==input)return true;
  for(const auto& c:ch)if(c.source.load()==input||c.rightSource.load()==input||c.keySource.load()==input)return true;
  bool used=false;forEachLiveRack([&](int,const pulse::InsertRack& rack){for(const auto& slot:rack.slots){if(slot.keyChannels>0&&slot.keySource.load()==input)used=true;
   if(auto* x=dynamic_cast<const pulse::hwinsert::ExternalInsert*>(slot.plugin.get());x&&(x->returnChannel()==input||x->returnChannel()+1==input))used=true;}});
  return used;}
 // Send: an even output channel whose pair carries nothing else. Return: an input pair that feeds nothing else (no loop).
 String checkHardwareInsertPorts(int sendFirst,int returnFirst)const{
  auto* d=devices.getCurrentAudioDevice();if(!d)return "Open an audio device first.";
  if(sendFirst<0||sendFirst%2!=0||sendFirst>=pulse::io::physicalOutputLimit-1)return "Choose an output pair for the insert send.";
  if(!d->getActiveOutputChannels()[sendFirst]||!d->getActiveOutputChannels()[sendFirst+1])return "That output pair is not enabled on the current audio device.";
  if(returnFirst<0||returnFirst>=pulse::devcfg::maxChannels-1||!d->getActiveInputChannels()[returnFirst]||!d->getActiveInputChannels()[returnFirst+1])return "That input pair is not enabled on the current audio device.";
  if(outputChannelTaken(sendFirst)||outputChannelTaken(sendFirst+1)||busDirectUsesPair(sendFirst/2))return "Output "+String(sendFirst+1)+"/"+String(sendFirst+2)+" already carries another destination.";
  if(inputInUse(returnFirst)||inputInUse(returnFirst+1))return "Input "+String(returnFirst+1)+"/"+String(returnFirst+2)+" already feeds the mix; the return needs its own inputs (feedback protection).";
  for(const auto& l:loopbacks)if(l.first==returnFirst||l.first==returnFirst+1)return "That input is declared as a loopback of an output.";
  return {};}
 String startInsertMeasurement(int sendFirst,int returnFirst){
  if(roundTrip.busy()||loopMeasure.busy())return "A measurement is already running.";
  if(onAir()||recordingActive()||broadcastRecorder.active())return "Set the Broadcast Master to No output, unassign the Broadcast copies, and stop recording before measuring: the measurement plays a test signal on the insert send.";
  if(auto error=checkHardwareInsertPorts(sendFirst,returnFirst);error.isNotEmpty())return error;
  insertEpoch=deviceEpoch.load();
  if(!loopMeasure.start(sendFirst,returnFirst,rate.load()))return "A measurement is already running.";return {};}
 pulse::hwinsert::LoopMeasure::Result insertMeasurementResult()const{return loopMeasure.result();}
 // A restored insert sends only after its ports pass the same checks again on this device (it is skipped by its own check).
 String confirmExternalInsert(int rack,int slot){
  if(!canEditInserts())return "Stop audio first.";auto* x=const_cast<pulse::hwinsert::ExternalInsert*>(externalInsertAt(rack,slot));if(!x)return "No hardware insert in that slot.";
  x->portsConfirmed=false;
  const int send=x->sendChannel(),ret=x->returnChannel();
  bool clash=false;forEachLiveRack([&](int,const pulse::InsertRack& r){for(const auto& sl:r.slots)if(auto* o=dynamic_cast<const pulse::hwinsert::ExternalInsert*>(sl.plugin.get());o&&o!=x&&(o->sendChannel()/2==send/2||o->returnChannel()/2==ret/2))clash=true;});
  if(clash)return "Another hardware insert uses these ports.";
  auto* d=devices.getCurrentAudioDevice();if(!d||!d->getActiveOutputChannels()[send]||!d->getActiveOutputChannels()[send+1]||!d->getActiveInputChannels()[ret]||!d->getActiveInputChannels()[ret+1])return "The insert's ports are not enabled on this audio device.";
  {const int p=send/2;if(pairsOverlap(masterPair.load(),p)||pairsOverlap(broadcastPair.load(),p)||controlRoomUses(p)||busDirectUsesPair(p))return "The insert send pair carries another destination.";for(auto& a:auxPair)if(pairsOverlap(a.load(),p))return "The insert send pair carries an AUX mix.";for(auto& c:broadcastCopyPair)if(pairsOverlap(c.load(),p))return "The insert send pair carries a Broadcast destination.";}
  for(int k=0;k<2;++k){const int in=ret+k;if(inputFeedsBroadcast(in)||returnLeft.load()==in||returnRight.load()==in)return "The insert return feeds the mix (feedback protection).";
   for(const auto& c:ch)if(c.source.load()==in||c.rightSource.load()==in||c.keySource.load()==in)return "The insert return feeds a channel (feedback protection).";}
  x->portsConfirmed=true;return {};}
 // Places a hardware insert in a mixer, bus, master or Broadcast rack (not Arrangement tracks: they render ahead of the device).
 String addExternalInsert(int rack,int slot,int sendFirst,int returnFirst,int latencySamples){
  if(!canEditInserts())return "Stop audio first.";
  if(rack<0||rack>lastBroadcastRackIndex()||slot<0||slot>=pulse::insertsPerRack)return "Hardware inserts are available on mixer, bus, master and Broadcast racks.";
  if(latencySamples<0||latencySamples>pulse::hwinsert::maxInsertLatency)return "Measure the round trip first (0 to 4096 samples).";
  if(rackAt(rack).slots[(size_t)slot].plugin)return "Choose an empty slot.";
  if(auto error=checkHardwareInsertPorts(sendFirst,returnFirst);error.isNotEmpty())return error;
  if(rack!=rackCount()){int other=0;for(const auto& x:rackAt(rack).slots)if(x.plugin)other+=std::max(0,x.plugin->getLatencySamples());if(latencySamples>pulse::maxRackLatency-other)return "Effect chain latency exceeds the 4096-sample per-rack budget.";}
  auto insert=std::make_unique<pulse::hwinsert::ExternalInsert>(deviceIo,sendFirst,returnFirst,latencySamples);insert->portsConfirmed=true;
  if(!editInsertGraph(rack,[&]{auto& chain=rackAt(rack);auto& target=chain.slots[(size_t)slot];target.plugin=std::move(insert);target.bypass=false;target.fault=pulse::faultNone;target.keyChannels=0;target.keySource=-1;
   chain.renderFailed=false;chain.visibleSlots=std::max(chain.visibleSlots,slot+1);}))return structuralEditError;
  return {};}
 String setBusOutput(int bus,int target){
  if(!canEditRouting())return routingLockedMessage();
  if(bus<0||bus>=B||target<pulse::routing::toNone||target>=B||target==bus)return "Invalid bus route.";
  if(pulse::routing::wouldCycle(busTargets(),bus,target))return "Routing "+busName(bus)+" to "+busName(target)+" would feed the bus back into itself.";
  const int old=busOutput[(size_t)bus].load();busOutput[(size_t)bus]=target;
  if(auto loop=feedbackLoop();loop.isNotEmpty()){busOutput[(size_t)bus]=old;return loop;}
  return {};}
 String setBusDirect(int bus,int first,bool mono){
  if(!canEditRouting())return routingLockedMessage();
  if(bus<0||bus>=B||first<-1||first+(mono?0:1)>=pulse::maxOutputChannels)return "Invalid output.";
  if(first>=0){
   if(!channelEnabled(false,first)||(!mono&&!channelEnabled(false,first+1)))return "That output is not enabled on the current audio device.";
   for(int k=0;k<(mono?1:2);++k)if(outputChannelTaken(first+k,bus))return "Output "+String(first+k+1)+" is already used by another destination.";}
  auto& d=busDirect[(size_t)bus];const int oldFirst=d.first.load();const bool oldMono=d.mono.load();
  d.first=first;d.mono=mono;
  if(auto loop=feedbackLoop();loop.isNotEmpty()){d.first=oldFirst;d.mono=oldMono;return loop;}
  return {};}
 bool setAuxSendPre(int bus,int mix,bool pre){if(!canEditRouting()||bus<0||bus>=B||mix<0||mix>=pulse::auxMixCount)return false;auxSendPre[(size_t)(bus*pulse::auxMixCount+mix)]=pre;return true;}
 bool setFxSendPre(int bus,bool pre){if(!canEditRouting()||bus<0||bus>=B)return false;fxSendPre[(size_t)bus]=pre;return true;}
 // Channel compressor key: any input (hardware or virtual), or -1 for the channel's own signal.
 bool setChannelKey(int channel,int input){if(!canEditRouting()||channel<0||channel>=channelCount()||!pulse::src::packedValid(input))return false;ch[channel].keySource=input;return true;}
 // Sidechain for effects that offer an aux input (channel and bus inserts). Enables the key layout when first used.
 String setInsertKey(int rack,int slot,int input){
  if(!canEditRouting())return routingLockedMessage();
  if(rack<0||rack>=rackCount()||slot<0||slot>=pulse::insertsPerRack||!pulse::src::packedValid(input))return "Sidechain keys are available on mixer channel and bus inserts.";
  auto& s=rackAt(rack).slots[(size_t)slot];if(!s.plugin)return "Load an effect in this slot first.";
  if(s.keyChannels==0&&input>=0){
   if(!pulse::supportsSidechain(*s.plugin))return s.plugin->getName()+" has no sidechain input.";
   String error;if(!editInsertGraph(rack,[&]{s.plugin->releaseResources();const int k=pulse::configureInsertLayout(*s.plugin,true);
    if(k<=0){pulse::configureInsertLayout(*s.plugin,false);error=s.plugin->getName()+" refused a sidechain layout.";}else s.keyChannels=k;
    if(const auto prep=pluginPreparation();prep.connected)rackAt(rack).prepare(prep.sampleRate,prep.blockSize);}))return structuralEditError;
   if(error.isNotEmpty())return error;}
  s.keySource=input;return {};}
 // Channel input patch with feedback protection (left / right: physical or virtual inputs, -1 = none).
 String patchChannel(int channel,int left,int right){
  if(!canEditChannelRoutes())return routingLockedMessage();
  if(channel<0||channel>=channelCount()||left<-1||right<-1)return "Invalid input.";
  auto& c=ch[channel];const int ol=c.source.load(),orr=c.rightSource.load();c.source=left;c.rightSource=left<0?-1:right;
  if(auto loop=feedbackLoop();loop.isNotEmpty()){c.source=ol;c.rightSource=orr;return loop;}
  followMainInputs();
  return {};}
 String setChannelBus(int channel,int bus){
  if(!canEditChannelRoutes())return routingLockedMessage();
  if(channel<0||channel>=channelCount()||bus<0||bus>=B)return "Invalid bus.";
  const int old=ch[channel].bus.load();ch[channel].bus=bus;if(auto loop=feedbackLoop();loop.isNotEmpty()){ch[channel].bus=old;return loop;}return {};}
 // Loopback inputs: the interface returns a physical output on an input (e.g. a driver loopback or a patch cable).
 // Any route that would then feed itself is refused.
 String declareLoopback(int input,int output){
  if(!canEditRouting())return routingLockedMessage();
  if(input<0||input>=pulse::maxOutputChannels||output<-1||output>=pulse::maxOutputChannels)return "Invalid loopback.";
  auto old=loopbacks;loopbacks.erase(std::remove_if(loopbacks.begin(),loopbacks.end(),[&](auto& l){return l.first==input;}),loopbacks.end());
  if(output>=0)loopbacks.push_back({input,output});
  if(auto loop=feedbackLoop();loop.isNotEmpty()){loopbacks=old;return "Input "+String(input+1)+" cannot be a loopback of output "+String(output+1)+" while it feeds that output. "+loop;}
  return {};}
 // ---- Signal graph: feedback detection and signal-flow inspection ----
 // conservative (feedback checks): every path that a live control (send level, monitor source) could open during the show.
 // Otherwise (signal-flow view): only the paths that carry signal with the current settings.
 pulse::routing::SignalGraph signalGraph(bool conservative=true)const{
  using pulse::routing::Node;using pulse::routing::NodeId;pulse::routing::SignalGraph g;
  auto input=[](int i){return NodeId{Node::input,i};};auto outputs=[&](NodeId from,int pair){if(pair>=0){const auto t=pairTarget(pair);if(t.left>=0)g.link(from,{Node::output,t.left});if(t.right>=0)g.link(from,{Node::output,t.right});}};
  const NodeId main{Node::main,0},broadcast{Node::broadcast,0};g.node(main);
  for(int c=0;c<channelCount();++c){const auto& x=ch[c];const NodeId chan{Node::channel,c};g.node(chan);
   if(x.source.load()>=0)g.link(input(x.source.load()),chan);if(x.source.load()>=0&&x.rightSource.load()>=0)g.link(input(x.rightSource.load()),chan);
   g.link(chan,{Node::bus,std::clamp(x.bus.load(),0,B-1)});}
  for(int i=0;i<broadcastChannelCount();++i){const auto& x=broadcastChannel(i);const int src=x.broadcastSource.load();
   if(src==-2&&i<channelCount())g.link({Node::channel,i},broadcast);
   else if(src>=0){g.link(input(src),broadcast);if(x.broadcastRightSource.load()>=0)g.link(input(x.broadcastRightSource.load()),broadcast);}}
  for(int b=0;b<B;++b){const NodeId bus{Node::bus,b};const int t=busOutput[(size_t)b].load();
   if(t==pulse::routing::toMain)g.link(bus,main);else if(t>=0&&t<B)g.link(bus,{Node::bus,t});
   if(const int f=busDirect[(size_t)b].first.load();f>=0){g.link(bus,{Node::output,f});if(!busDirect[(size_t)b].mono.load())g.link(bus,{Node::output,f+1});}
   for(int a=0;a<pulse::auxMixCount;++a)if(auxPair[(size_t)a].load()>=0&&(conservative||getAuxSend(b,a)>0.f))g.link(bus,{Node::aux,a});}   // any send level may be raised live
  outputs(main,masterPair.load());
  for(int a=0;a<pulse::auxMixCount;++a)outputs({Node::aux,a},auxPair[(size_t)a].load());
  outputs(broadcast,broadcastPair.load());for(auto& c:broadcastCopyPair)outputs(broadcast,c.load());
  const int ms=monitorSource.load();const bool monitorsMain=conservative||ms==monitorMain||ms==monitorMainPre,monitorsBroadcast=conservative||ms==monitorPreMaster||ms==monitorProgram||ms==monitorDestination;
  for(int s=0;s<pulse::cr::slotCount;++s)if(const int p=controlRoomPair(s);p>=0){if(monitorsMain)outputs(main,p);if(monitorsBroadcast)outputs(broadcast,p);   // the monitor source can change live
   if(returnLeft.load()>=0){g.link(input(returnLeft.load()),{Node::output,2*p});g.link(input(returnLeft.load()),{Node::output,2*p+1});}
   if(returnRight.load()>=0){g.link(input(returnRight.load()),{Node::output,2*p});g.link(input(returnRight.load()),{Node::output,2*p+1});}}
  for(auto& [in,out]:loopbacks)g.link({Node::output,out},input(in));
  return g;}
 String nodeName(const pulse::routing::NodeId& n,const std::array<String,B>* busNames=nullptr,const StringArray* channelNames=nullptr)const{
  using pulse::routing::Node;
  switch(n.kind){case Node::input:return "Input "+String(n.index+1);case Node::channel:return channelNames&&n.index<channelNames->size()&&(*channelNames)[n.index].isNotEmpty()?(*channelNames)[n.index]:"Channel "+String(n.index+1);
   case Node::bus:return busNames&&(*busNames)[(size_t)n.index].isNotEmpty()?(*busNames)[(size_t)n.index]:busName(n.index);case Node::main:return "Main mix";
   case Node::aux:return "AUX "+String(n.index+1);case Node::broadcast:return "Broadcast";case Node::output:return "Output "+String(n.index+1);}
  return {};}
 String feedbackLoop()const{
  const auto g=signalGraph();const auto c=g.cycle();if(c.empty())return {};
  StringArray names;for(int i:c)names.add(nodeName(g.nodes[(size_t)i]));
  return "Feedback loop: "+names.joinIntoString(" > ")+".";}
 // Every route from a channel's input to its final outputs, for the signal-flow view.
 StringArray signalPaths(int channel,const std::array<String,B>* busNames=nullptr,const StringArray* channelNames=nullptr)const{
  StringArray result;if(channel<0||channel>=channelCount())return result;
  const auto g=signalGraph(false);const int src=ch[channel].source.load();
  const pulse::routing::NodeId start=src>=0?pulse::routing::NodeId{pulse::routing::Node::input,src}:pulse::routing::NodeId{pulse::routing::Node::channel,channel};
  for(auto& path:g.paths(start)){bool through=src<0;StringArray names;
   for(int i:path){const auto& n=g.nodes[(size_t)i];if(n.kind==pulse::routing::Node::channel&&n.index!=channel){through=false;break;}if(n.kind==pulse::routing::Node::channel)through=true;names.add(nodeName(n,busNames,channelNames));}
   if(through&&names.size()>0)result.add(names.joinIntoString(" > ")+(g.nodes[(size_t)path.back()].kind==pulse::routing::Node::output?"":" (no output)"));}
  return result;}
 // ---- Phase 2 (P2-LAT-01): plug-in latency inventory, insert advice, latency breakdown, measured round trip ----
 // Every loaded effect with its reported latency and which paths it delays right now. Main channel and bus effects with
 // latency run only in Compensated mode, including the Main master. Their
 // latency then reaches FOH. Musician monitor mixes are tapped before every insert: no effect delays them. Broadcast
 // effects delay only Broadcast (independent compensation).
 struct PluginLatencyLine{int rack=-1,slot=-1;String where,name;int samples=0;bool bypassed=false,running=false,skipped=false,high=false,foh=false,broadcast=false,auxMixes=false;};
 struct PluginLatencyInventory{double rate=48000.0;int highThreshold=48;bool compensated=false,broadcastCompensated=false;
  int mainPath=0,mainMaster=0,monitorPath=0,broadcastPath=0,highOnFoh=0,skippedOnFoh=0;std::vector<PluginLatencyLine> lines;
  double ms(int samples)const{return 1000.0*samples/std::max(1.0,rate);}};
 static int highLatencyThreshold(double fs){return std::max(1,(int)std::lround(std::max(8000.0,fs)*0.001));}   // 1 ms
 PluginLatencyInventory pluginLatencyInventory()const{
  PluginLatencyInventory v;v.rate=std::max(8000.0,rate.load());v.highThreshold=highLatencyThreshold(v.rate);v.compensated=compensated.load();v.broadcastCompensated=broadcastQualityMode.load();
  const auto main=latencyReport();v.mainPath=main.total;v.mainMaster=main.master;v.monitorPath=0;v.broadcastPath=broadcastLatency().processing();
  for(int r=0;r<=lastBroadcastRackIndex();++r){const auto& rack=rackAt(r);const bool bc=isBroadcastRack(r),master=r==rackCount();
   for(int k=0;k<pulse::insertsPerRack;++k){const auto& x=rack.slots[(size_t)k];if(!x.plugin)continue;PluginLatencyLine l;l.rack=r;l.slot=k;l.where=rackLabel(r)+" insert "+String(k+1);l.name=x.plugin->getName();
    l.samples=std::max(0,x.plugin->getLatencySamples());l.bypassed=x.bypass.load();l.high=l.samples>=v.highThreshold;
    const bool modeRuns=bc?(v.broadcastCompensated||l.samples==0):(v.compensated||l.samples==0);
    l.running=!l.bypassed&&!rack.editing.load()&&!rack.renderFailed.load()&&modeRuns;l.skipped=!l.bypassed&&!modeRuns&&l.samples>0;
    l.broadcast=bc&&l.running&&l.samples>0;l.foh=!bc&&l.running&&l.samples>0;l.auxMixes=l.foh&&!master;   /* AUX bus sends wait for the Main reference time */
    if(l.foh&&l.high)++v.highOnFoh;if(!bc&&l.skipped)++v.skippedOnFoh;v.lines.push_back(l);}}
  return v;}
 // Shown right after an effect is loaded into (rack, slot): empty when it adds no delay anywhere that matters live.
 String insertLatencyAdvice(int rack,int slot)const{
  if(rack<0||rack>lastBroadcastRackIndex()||slot<0||slot>=pulse::insertsPerRack)return {};
  const auto& x=rackAt(rack).slots[(size_t)slot];if(!x.plugin)return {};
  return latencyAdviceFor(rack,x.plugin->getName(),std::max(0,x.plugin->getLatencySamples()));}
 // P3A-11: the same assessment from a latency value, so it can be made before the effect is published to the callback.
 String latencyAdviceFor(int rack,const String& name,int l)const{
  if(rack<0||rack>lastBroadcastRackIndex()||l<=0)return {};
  const double fs=std::max(8000.0,rate.load());const String amount=String(l)+" samples ("+String(1000.0*l/fs,2)+" ms)";
  if(isBroadcastRack(rack))return {};   /* Broadcast-only delay, compensated independently; never reaches FOH or monitors */
  if(rack==rackCount()&&compensated.load())return name+" reports "+amount+". Compensated mode delays Main by this amount. Monitor mixes are unaffected. Bypass to remove this delay.";
  if(!compensated.load())return name+" reports "+amount+". Low latency mode (the default) skips it, so FOH and monitor mixes are not delayed and it is not heard on Main. It is heard only after you switch to Compensated mode, which would then delay FOH by at least that much.";
  return name+" reports "+amount+". In Compensated mode the whole Main mix, and the AUX mixes, are delayed by at least that much to stay aligned. Musician monitor mixes are not delayed. Bypass it, or return to Low latency mode, for the lowest FOH latency.";}
 // True when an effect of `samples` latency in `rack` would delay FOH as soon as it runs (Compensated mode, Main racks).
 bool insertWouldDelayFoh(int rack,int samples)const{return samples>0&&rack>=0&&rack<=lastBroadcastRackIndex()&&!isBroadcastRack(rack)&&compensated.load();}
 pulse::PluginLatencyCache latencyCache;   // P3A-11: last reported latency per plug-in, rate and block (message thread)
 std::atomic<bool> lastInsertHeld{false};   // the last changeInsertDescription(hold) published the effect bypassed
 // Bypass every Main effect that reports latency (channel, bus and master racks). Message thread. Returns how many.
 int bypassMainLatencyPlugins(){int k=0;for(int r=0;r<=rackCount();++r){auto& rack=rackAt(r);for(auto& x:rack.slots)if(x.plugin&&!x.bypass.load()&&x.plugin->getLatencySamples()>0){x.bypass=true;++k;}}return k;}
 // Round trip measured with a loopback cable from an output pair to an input (Measure round trip). Kept until the device,
 // rate or buffer changes. Audio thread plays a -20 dBFS noise burst on the pair; nothing else is routed there.
 pulse::hwinsert::LoopMeasure roundTrip;
 struct MeasuredRoundTrip{bool valid=false;int samples=0;double ms=0,rate=0;int buffer=0;String device,when;float confidence=0.f;};
 MeasuredRoundTrip measuredRoundTrip;
 std::atomic<unsigned> deviceEpoch{0};
 unsigned measuredEpoch=0,insertEpoch=0;
 int measuredMain=0,measuredBroadcast=0;
 bool measuredComp=false,measuredQuality=false;
 bool measurementConflict(int send)const noexcept{
  if(deviceFault.load()||stereoRecording.load()||multitrack.active()||trackRecorder.active()||broadcastRecorder.active()||broadcastPair.load()>=0)return true;
  for(auto& c:broadcastCopyPair)if(c.load()>=0)return true;
  for(int i=send;i<=send+1;++i){
   if(pairCovers(masterPair.load(),i)||monitorMixCovers(i))return true;
   for(auto& a:auxPair)if(pairCovers(a.load(),i))return true;
   for(int s=0;s<pulse::cr::slotCount;++s)if(pairCovers(controlRoomPair(s),i))return true;
   for(int b=0;b<B;++b)if(directCovers(b,i))return true;
  }
  return false;
 }
 bool skipsMasterDelay()const{
  if(!compensated.load())for(const auto& x:masterInserts.slots)
   if(x.plugin&&!x.bypass.load()&&x.plugin->getLatencySamples()>0)return true;
  return false;
 }
 bool measurementCurrent()const{
  return measuredEpoch==deviceEpoch.load()&&measuredComp==compensated.load()&&measuredQuality==broadcastQualityMode.load()
      &&measuredMain==latencyReport().total&&measuredBroadcast==broadcastLatency().processing();
 }
 String startRoundTripMeasurement(int outFirst,int inFirst){
  if(roundTrip.busy()||loopMeasure.busy())return "A measurement is already running.";
  if(onAir()||recordingActive()||broadcastRecorder.active())return "Set the Broadcast Master to No output, unassign the Broadcast copies, and stop recording first: the measurement plays a test signal.";
  if(auto error=checkHardwareInsertPorts(outFirst,inFirst);error.isNotEmpty())return error;
  if(measurementConflict(outFirst)||transport.isPlaying())return "Stop playback and recording and clear Broadcast outputs before calibration.";
  measuredRoundTrip.valid=false;measuredEpoch=deviceEpoch.load();measuredMain=latencyReport().total;
  measuredBroadcast=broadcastLatency().processing();measuredComp=compensated.load();measuredQuality=broadcastQualityMode.load();
  if(!roundTrip.start(outFirst,inFirst,rate.load()))return "A measurement is already running.";return {};}
 // Message thread: call until it returns true. On success the result is stored in measuredRoundTrip.
 bool pollRoundTripMeasurement(String& message){
  const auto st=roundTrip.status();if(st==pulse::hwinsert::LoopMeasure::armed||st==pulse::hwinsert::LoopMeasure::running)return false;
  if(st==pulse::hwinsert::LoopMeasure::idle){message="No measurement is running.";return true;}
  const auto r=roundTrip.result(false);roundTrip.cancel();
  if(!measurementCurrent()){message="Device or processing changed. Measure again.";return true;}
  if(!r.ok){message=r.error;return true;}
  auto* d=devices.getCurrentAudioDevice();measuredRoundTrip={true,r.samples,r.ms,rate.load(),d?d->getCurrentBufferSizeSamples():0,d?d->getName():String(),Time::getCurrentTime().toString(true,true),r.confidence};
  message="Measured round trip: "+String(r.samples)+" samples ("+String(r.ms,2)+" ms), confidence "+String(r.confidence,1)+".";return true;}
 // Every latency figure, kept apart. Buffer duration is one block and never the round trip.
 struct LatencyBreakdown{double rate=48000.0;int buffer=0,hardwareIn=0,hardwareOut=0,mainInternal=0,mainPlugins=0,monitorInternal=0,broadcastInternal=0,broadcastPlugins=0;
  bool driverReports=false,measured=false;int measuredSamples=0;String measuredNote;StringArray notes;
  double ms(int samples)const{return 1000.0*samples/std::max(1.0,rate);}
  double bufferMs()const{return ms(buffer);}
  int driverRoundTripFoh()const{return hardwareIn+hardwareOut+mainInternal;}
  int driverRoundTripMonitor()const{return hardwareIn+hardwareOut+monitorInternal;}};
 LatencyBreakdown latencyBreakdown()const{
  LatencyBreakdown b;b.rate=std::max(8000.0,rate.load());const auto main=latencyReport();const auto bc=broadcastLatency();
  if(auto* d=devices.getCurrentAudioDevice()){b.buffer=d->getCurrentBufferSizeSamples();b.hardwareIn=std::max(0,d->getInputLatencyInSamples());b.hardwareOut=std::max(0,d->getOutputLatencyInSamples());}
  b.driverReports=b.hardwareIn>0&&b.hardwareOut>0;b.mainInternal=main.total;b.mainPlugins=main.total;b.monitorInternal=0;b.broadcastInternal=bc.processing();b.broadcastPlugins=bc.rack+bc.pdc;
  if(measuredRoundTrip.valid){auto* d=devices.getCurrentAudioDevice();const bool same=d&&measurementCurrent()&&d->getName()==measuredRoundTrip.device&&std::abs(measuredRoundTrip.rate-b.rate)<1.0&&measuredRoundTrip.buffer==b.buffer;
   b.measured=same;b.measuredSamples=measuredRoundTrip.samples;b.measuredNote=same?"measured "+measuredRoundTrip.when:"device or processing changed, measure again";}
  b.notes.add("Buffer duration is one audio block ("+String(b.bufferMs(),2)+" ms); it is not the round-trip latency.");
  if(!b.driverReports)b.notes.add("The driver reports no input / output latency for at least one direction, so no driver round-trip estimate is available. Measure it with a loopback cable.");
  else b.notes.add("Driver round-trip estimate = reported input + output latency + internal processing. What a driver includes (buffers, converters, safety offsets) varies; only a loopback measurement is physical.");
  b.notes.add("Musician monitor mixes add 0 samples (tap before inserts, Main compensation and the Broadcast mixer).");
  if(b.broadcastInternal>0)b.notes.add("Broadcast processing adds "+String(b.broadcastInternal)+" samples to the Broadcast output only; FOH and monitor mixes are not delayed by it.");
  b.notes.add(pulse::iem::directMonitoringNote());
  return b;}
 // ---- Latency reporting ----
 struct LatencyLine{int channel=-1;int plugin=0,compensation=0,buses=0,total=0;bool reachesMain=false;};
 struct LatencyReport{bool compensated=false;int inputLatency=0,outputLatency=0,master=0,total=0;double rate=48000.0;std::vector<LatencyLine> channels;StringArray notes;
  double ms(int samples)const{return 1000.0*samples/std::max(1.0,rate);}};
 // Master is serial, outside the alignment rings. Its delay may exceed maxRackLatency.
 int mainMasterLatency()const{
  if(!compensated.load()||masterInserts.renderFailed.load())return 0;
  int64_t sum=0;
  for(const auto& x:masterInserts.slots)if(x.plugin&&!x.bypass.load())sum+=std::max(0,x.plugin->getLatencySamples());
  return (int)std::min<int64_t>(sum,1<<29);
 }
 LatencyReport latencyReport()const{
  LatencyReport r;const bool pdc=compensated.load();r.compensated=pdc;r.rate=std::max(8000.0,rate.load());
  if(auto* d=devices.getCurrentAudioDevice()){r.inputLatency=d->getInputLatencyInSamples();r.outputLatency=d->getOutputLatencyInSamples();}
  auto target=busTargets();pulse::routing::breakCycles(target);std::array<int,B> order{};pulse::routing::busOrder(target,order);
  std::array<int,B> channelMax{},busLat{};std::array<bool,B> channelUsed{};
  for(int c=0;c<channelCount();++c){if(ch[c].source.load()<0)continue;const int g=std::clamp(ch[c].bus.load(),0,B-1);channelUsed[(size_t)g]=true;channelMax[(size_t)g]=std::max(channelMax[(size_t)g],std::max(0,channelInserts[c].latency(pdc)));}
  for(int b=0;b<B;++b)busLat[(size_t)b]=std::max(0,busInserts[b].latency(pdc));
  const auto plan=pulse::routing::planBusAlignment(target,order,channelMax,channelUsed,busLat,arrangementMask.load(),pdc?(int)std::lround(timelineFxDelay.load()*r.rate/pulse::timelineRate):0,1<<30);
  r.master=mainMasterLatency();r.total=(pdc?plan.total:0)+r.master;
  for(int c=0;c<channelCount();++c){if(ch[c].source.load()<0)continue;LatencyLine l;l.channel=c;l.plugin=std::max(0,channelInserts[c].latency(pdc));
   int b=std::clamp(ch[c].bus.load(),0,B-1);if(pdc)l.compensation=plan.arrival[(size_t)b]-l.plugin;
   for(int step=0;step<=B&&b>=0&&b<B;++step){l.buses+=busLat[(size_t)b]+(pdc?plan.busDelay[(size_t)b]:0);const int t=target[(size_t)b];if(t==pulse::routing::toMain)l.reachesMain=true;b=t;}
   l.total=l.plugin+l.compensation+l.buses+(l.reachesMain?r.master:0);
   if(!pdc){/* uncompensated: only each path's own plug-ins */ }
   r.channels.push_back(l);}
  if(!pdc){auto note=[&](const pulse::InsertRack& rack,const String& where){for(int s=0;s<pulse::insertsPerRack;++s){const auto& x=rack.slots[(size_t)s];if(x.plugin&&!x.bypass.load()&&x.plugin->getLatencySamples()>0)
    r.notes.add(where+" insert "+String(s+1)+": "+x.plugin->getName()+" reports "+String(x.plugin->getLatencySamples())+" samples and is bypassed in Low latency mode.");}};
   for(int c=0;c<channelCount();++c)note(channelInserts[c],"Channel "+String(c+1));for(int b=0;b<B;++b)note(busInserts[b],busName(b));note(masterInserts,"Main master");}
  if(alignmentFault.load())r.notes.add("Latency compensation exceeded "+String(pulse::maxAlignmentLatency)+" samples; Main is muted until compensation fits (lower plug-in latency or turn compensation off).");
  addSharedLatencyNotes(r.notes,false);
  return r;}
 // Phase 6 notes shared by the Main and Broadcast reports: crash-safe effects running on their aligned fallback,
 // hardware inserts that are not sending, sidechain keys or subgroup sends that could not be aligned.
 void addSharedLatencyNotes(StringArray& notes,bool broadcast)const{
  for(int r=0;r<=lastBroadcastRackIndex();++r){if(isBroadcastRack(r)!=broadcast)continue;const auto& rack=rackAt(r);
   for(int k=0;k<pulse::insertsPerRack;++k){const auto& x=rack.slots[(size_t)k];if(!x.plugin)continue;const String where=rackLabel(r)+" insert "+String(k+1)+": ";
    if(auto* sb=dynamic_cast<const pulse::sandbox::SandboxedPlugin*>(x.plugin.get());sb&&sb->stopped())
     notes.add(where+x.plugin->getName()+" stopped; its audio passes through delayed by "+String(sb->fallbackLatency())+" samples so the path stays aligned.");
    if(auto* hw=dynamic_cast<const pulse::hwinsert::ExternalInsert*>(x.plugin.get())){
     if(!hw->portsConfirmed.load())notes.add(where+"hardware insert restored from the project: confirm its ports before it sends (audio passes through aligned).");
     else if(hw->returnFault.load())notes.add(where+"hardware insert return is invalid (non-finite or over +24 dBFS); aligned dry audio is used.");
     else if(enabled.load()&&!hw->sending.load()&&!x.bypass.load())notes.add(where+"hardware insert is not sending: its output or return pair is unavailable.");}}
   if(rack.keyUnaligned.load())notes.add(rackLabel(r)+": a sidechain key could not be aligned (stop audio and re-assign the key).");}
  if(!broadcast&&sendAlignFault.load())notes.add("A subgroup AUX / FX send could not be aligned; restart audio to re-prepare compensation.");}
 String rackLabel(int r)const{if(r<channelCount())return "Channel "+String(r+1);if(r<rackCount())return busName(r-channelCount());if(r==rackCount())return "Main master";
  if(r==broadcastRackIndex())return "Broadcast Program Master";if(isBroadcastTrackRack(r))return independentBroadcast[r-broadcastTrackRackIndex(0)].broadcastName;
  if(isBroadcastRack(r))return "Broadcast "+busName(r-broadcastBusRackIndex(0));return "Arrangement";}
 // ---- Phase 6 Broadcast latency report (samples and ms) ----
 struct BroadcastLatencyLine{int index=-1;String name;int plugin=0,compensation=0,total=0;};
 struct BroadcastLatencyReport{bool compensated=false,fault=false,avAuto=false,avClamped=false,avHeld=false;int channelAlign=0,busAlign=0,master=0,dynamics=0,limiter=0,avDelay=0,processing=0,total=0;
  int deviceInput=0,deviceOutput=0,video=0,residual=0;double rate=48000.0;std::vector<BroadcastLatencyLine> tracks;std::array<int,B> busPlugin{},busCompensation{};StringArray notes;
  double ms(int samples)const{return 1000.0*samples/std::max(1.0,rate);}};
 BroadcastLatencyReport broadcastLatencyReport()const{
  BroadcastLatencyReport r;r.rate=std::max(8000.0,rate.load());const bool comp=broadcastQualityMode.load();r.compensated=comp;r.fault=broadcastAlignmentFault.load();
  const auto lat=broadcastLatency();r.limiter=lat.limiter;r.dynamics=lat.dynamics;r.master=lat.rack;
  if(comp&&!r.fault){for(int i=0;i<broadcastChannelCount();++i){const auto& x=broadcastChannel(i);if(x.inserts&&x.broadcastSource.load()>=0)r.channelAlign=std::max(r.channelAlign,std::max(0,broadcastRackLatency(*x.inserts)));}
   for(int b=0;b<B;++b)r.busAlign=std::max(r.busAlign,std::max(0,broadcastRackLatency(broadcastBusInserts[b])));}
  for(int i=0;i<broadcastChannelCount();++i){const auto& x=broadcastChannel(i);if(!x.inserts||x.broadcastSource.load()<0)continue;BroadcastLatencyLine l;l.index=i;l.name=x.broadcastName;
   l.plugin=comp&&!r.fault?std::max(0,broadcastRackLatency(*x.inserts)):0;l.compensation=r.channelAlign-l.plugin;l.total=r.channelAlign+r.busAlign;r.tracks.push_back(l);}
  for(int b=0;b<B;++b){r.busPlugin[(size_t)b]=comp&&!r.fault?std::max(0,broadcastRackLatency(broadcastBusInserts[b])):0;r.busCompensation[(size_t)b]=r.busAlign-r.busPlugin[(size_t)b];}
  r.processing=r.channelAlign+r.busAlign+r.master+r.dynamics+r.limiter;r.deviceInput=deviceInputLatency.load();r.deviceOutput=deviceOutputLatency.load();
  r.avAuto=broadcastAvAuto.load();r.video=(int)std::lround(r.rate*broadcastVideoDelayMs.load()/1000.0);
  const int applied=broadcastAvAppliedSamples.load();r.avDelay=r.avAuto&&applied>=0?applied:(int)std::lround(r.rate*broadcastDelayMs.load()/1000.0);
  r.total=r.processing+r.avDelay;r.residual=r.deviceInput+r.deviceOutput+r.total-r.video;
  r.avClamped=r.avAuto&&broadcastAvClamped.load();const int wanted=std::max(0,broadcastAvWantedSamples.load());r.avHeld=r.avAuto&&applied>=0&&!r.avClamped&&wanted!=applied;
  if(!comp){auto note=[&](const pulse::InsertRack& rack,const String& where){for(int k=0;k<pulse::insertsPerRack;++k){const auto& x=rack.slots[(size_t)k];if(x.plugin&&!x.bypass.load()&&x.plugin->getLatencySamples()!=0)
    r.notes.add(where+" insert "+String(k+1)+": "+x.plugin->getName()+" reports "+String(x.plugin->getLatencySamples())+" samples ("+String(r.ms(x.plugin->getLatencySamples()),2)+" ms) and is bypassed in Broadcast Low latency mode.");}};
   note(broadcastInserts,"Broadcast Program Master");for(int b=0;b<B;++b)note(broadcastBusInserts[b],"Broadcast "+busName(b));
   for(int i=0;i<independentBroadcast.size();++i)if(independentBroadcast[i].inserts)note(*independentBroadcast[i].inserts,independentBroadcast[i].broadcastName);}
  if(r.fault)r.notes.add("Broadcast latency compensation is unavailable (over "+String(pulse::maxAlignmentLatency)+" samples, or not prepared): Broadcast runs in Low latency mode and latency effects are bypassed.");
  if(r.avAuto&&r.avClamped&&broadcastAvWantedSamples.load()<0)r.notes.add("Audio is "+String(r.ms(-broadcastAvWantedSamples.load()),1)+" ms later than the video path: add that much video delay, or remove Broadcast latency.");
  if(r.avHeld)r.notes.add("A/V sync is held while the Broadcast output is on air: re-sync to apply "+String(r.ms(wanted),1)+" ms (currently "+String(r.ms(applied),1)+" ms).");
  addSharedLatencyNotes(r.notes,true);
  return r;}
 // ---- Warnings: unavailable devices and conflicting routes ----
 StringArray routingWarnings()const{
  StringArray w;auto* d=devices.getCurrentAudioDevice();
  if(broadcastAlignmentFault.load())w.add("Broadcast latency compensation is unavailable: Broadcast latency effects are bypassed.");
  if(sendAlignFault.load())w.add("A subgroup AUX / FX send could not be aligned.");
  if(!d||deviceFault.load())w.add("No running audio device: hardware inputs and outputs are unavailable.");
  const auto ins=d?d->getActiveInputChannels():BigInteger(),outs=d?d->getActiveOutputChannels():BigInteger();
  auto inputOk=[&](int i){return i<0||pulse::src::isInstrument(i)||(pulse::src::isHardware(i)&&d&&ins[i]);};
  auto outputOk=[&](int o){return d&&o>=0&&outs[o];};
  for(int c=0;c<channelCount();++c){const auto& x=ch[c];
   if(!inputOk(x.source.load()))w.add("Channel "+String(c+1)+": input "+String(x.source.load()+1)+" is unavailable.");
   if(x.source.load()>=0&&!inputOk(x.rightSource.load()))w.add("Channel "+String(c+1)+": right input "+String(x.rightSource.load()+1)+" is unavailable.");
   if(!inputOk(x.keySource.load()))w.add("Channel "+String(c+1)+": sidechain key input "+String(x.keySource.load()+1)+" is unavailable.");}
  auto pairCheck=[&](const String& what,int p){if(p<0)return;const auto t=pairTarget(p);if(!t.valid()){w.add(what+": its custom output is undefined.");return;}if(!outputOk(t.left)||(!t.mono()&&!outputOk(t.right)))w.add(what+": "+targetName(p)+(t.mono()?" is":" are")+" unavailable.");};
  pairCheck("Main",masterPair.load());pairCheck("Broadcast Master",broadcastPair.load());for(int a=0;a<pulse::auxMixCount;++a)pairCheck("AUX "+String(a+1),auxPair[(size_t)a].load());
  for(int c=0;c<broadcastCopyCount;++c)pairCheck("Broadcast "+String(c+2),broadcastCopyPair[(size_t)c].load());
  for(int s=0;s<pulse::cr::slotCount;++s)pairCheck(s==pulse::cr::headphones?String("Headphones"):"Speaker "+String::charToString((juce_wchar)('A'+s)),controlRoomPair(s));
  for(int b=0;b<B;++b){const auto& x=busDirect[(size_t)b];const int f=x.first.load();if(f<0)continue;
   for(int k=0;k<(x.mono.load()?1:2);++k){if(!outputOk(f+k))w.add(busName(b)+" direct out: output "+String(f+k+1)+" is unavailable.");if(outputChannelTaken(f+k,b))w.add(busName(b)+" direct out: output "+String(f+k+1)+" conflicts with another destination.");}}
  {std::vector<int> owners;auto claim=[&](const String& what,int p){if(p<0)return;for(int q:owners)if(pairsOverlap(q,p)){w.add(what+" shares "+targetName(p)+" with another destination.");return;}owners.push_back(p);};
   claim("Main",masterPair.load());claim("Broadcast Master",broadcastPair.load());for(int a=0;a<pulse::auxMixCount;++a)claim("AUX "+String(a+1),auxPair[(size_t)a].load());for(int c=0;c<broadcastCopyCount;++c)claim("Broadcast "+String(c+2),broadcastCopyPair[(size_t)c].load());}
  {std::array<bool,B> fed{};for(int c=0;c<channelCount();++c)if(ch[c].source.load()>=0)fed[(size_t)std::clamp(ch[c].bus.load(),0,B-1)]=true;
   auto t=busTargets();for(int pass=0;pass<B;++pass)for(int b=0;b<B;++b)if(fed[(size_t)b]&&t[(size_t)b]>=0&&t[(size_t)b]<B)fed[(size_t)t[(size_t)b]]=true;
   for(int b=0;b<B;++b){if(!fed[(size_t)b])continue;int x=b;for(int step=0;step<=B&&x>=0&&x<B;++step){if(t[(size_t)x]==pulse::routing::toNone&&busDirect[(size_t)x].first.load()<0){w.add(busName(b)+" has no output: it ends at "+busName(x)+", which feeds neither Main nor a direct output.");break;}x=t[(size_t)x];}}}
  if(auto loop=feedbackLoop();loop.isNotEmpty())w.add(loop);
  if(brokenBusCycles.load()>0)w.add("The audio engine broke a bus loop and sent it to Main. Check the bus routes.");
  if(alignmentFault.load())w.add("Latency compensation exceeded its limit; Main is muted until it fits.");
  return w;}
 // ---- Routing presets (routes only: never levels or the device) ----
 pulse::routing::Snapshot captureRouting()const{
  pulse::routing::Snapshot s;for(int c=0;c<channelCount();++c){const auto& x=ch[c];pulse::routing::ChannelRoute r;r.source=x.source.load();r.rightSource=x.rightSource.load();r.bus=std::clamp(x.bus.load(),0,B-1);
   r.broadcastSource=x.broadcastSource.load();r.broadcastRightSource=x.broadcastRightSource.load();r.broadcastBus=std::clamp(x.broadcastBus.load(),0,B-1);r.key=x.keySource.load();s.channels.push_back(r);}
  for(int b=0;b<B;++b){auto& x=s.buses[(size_t)b];x.output=busOutput[(size_t)b].load();x.directFirst=busDirect[(size_t)b].first.load();x.directMono=busDirect[(size_t)b].mono.load();x.fxPre=fxSendPre[(size_t)b].load();
   for(int a=0;a<pulse::auxMixCount;++a)x.auxPre[(size_t)a]=auxSendPre[(size_t)(b*pulse::auxMixCount+a)].load();}
  s.masterPair=masterPair.load();s.broadcastPair=broadcastPair.load();for(int a=0;a<pulse::auxMixCount;++a)s.auxPair[(size_t)a]=auxPair[(size_t)a].load();for(int c=0;c<broadcastCopyCount;++c)s.copyPair[(size_t)c]=broadcastCopyPair[(size_t)c].load();
  return s;}
 // Applies a snapshot with audio idle. Output assignments that collide are
 // dropped (reported); assignments to channels the device does not have are kept and reported, as with project recall.
 // A snapshot that would close a feedback loop is refused as a whole. Returns the notes (empty: applied cleanly), or the
 // refusal in `error`.
 StringArray applyRouting(const pulse::routing::Snapshot& s,String& error){
  StringArray notes;error.clear();
  if(!canEditRouting()){error=routingLockedMessage();return notes;}
  {std::array<int,B> t{};for(int b=0;b<B;++b)t[(size_t)b]=s.buses[(size_t)b].output;std::array<int,B> o{};if(!pulse::routing::busOrder(t,o)){error="The preset's bus routes form a loop.";return notes;}}
  const auto before=captureRouting();
     // a recalled preset never leaves an output armed
  if((int)s.channels.size()!=channelCount())notes.add("The preset has "+String((int)s.channels.size())+" channels and the mixer has "+String(channelCount())+"; the first "+String(std::min((int)s.channels.size(),channelCount()))+" were recalled.");
  for(int c=0;c<std::min((int)s.channels.size(),channelCount());++c){const auto& r=s.channels[(size_t)c];auto& x=ch[c];
   x.source=r.source;x.rightSource=r.source<0?-1:r.rightSource;x.bus=std::clamp(r.bus,0,B-1);x.broadcastSource=r.broadcastSource;x.broadcastRightSource=r.broadcastRightSource;x.broadcastBus=std::clamp(r.broadcastBus,0,B-1);x.keySource=r.key;}
  // Outputs: Main first, then AUX, Broadcast copies, Control Room (unchanged) and bus directs; later collisions are dropped.
  for(auto& d:busDirect)d.first=-1;
  masterPair=std::max(-1,s.masterPair);
  {int p=std::max(-1,s.broadcastPair);if(p>=0&&pairsOverlap(p,masterPair.load())){notes.add("The Broadcast Master output collided with Main and was set to No output.");p=-1;}broadcastPair=p;}
  for(int a=0;a<pulse::auxMixCount;++a){int p=s.auxPair[(size_t)a];if(p>=0&&(pairsOverlap(p,masterPair.load())||pairsOverlap(p,broadcastPair.load())||[&]{for(int j=0;j<a;++j)if(pairsOverlap(auxPair[(size_t)j].load(),p))return true;return false;}())){notes.add("AUX "+String(a+1)+" collided with another output and was disabled.");p=-1;}auxPair[(size_t)a]=p;}
  for(int c=0;c<broadcastCopyCount;++c){int p=s.copyPair[(size_t)c];if(p>=0){bool clash=pairsOverlap(p,masterPair.load())||pairsOverlap(p,broadcastPair.load());for(auto& a:auxPair)clash|=pairsOverlap(a.load(),p);for(int j=0;j<c;++j)clash|=pairsOverlap(broadcastCopyPair[(size_t)j].load(),p);if(clash){notes.add("Broadcast "+String(c+2)+" collided with another output and was disabled.");p=-1;}}broadcastCopyPair[(size_t)c]=p;}
  for(int s2=0;s2<pulse::cr::slotCount;++s2)if(const int p=controlRoomPair(s2);p>=0&&transmittedUses(p)){notes.add("A Control Room output collided with the recalled outputs and was switched off.");setControlRoomPairUnchecked(s2,-1);}
  for(int b=0;b<B;++b){const auto& r=s.buses[(size_t)b];busOutput[(size_t)b]=r.output;fxSendPre[(size_t)b]=r.fxPre;for(int a=0;a<pulse::auxMixCount;++a)auxSendPre[(size_t)(b*pulse::auxMixCount+a)]=r.auxPre[(size_t)a];
   busDirect[(size_t)b].mono=r.directMono;
   if(r.directFirst>=0){bool clash=false;for(int k=0;k<(r.directMono?1:2);++k)clash|=outputChannelTaken(r.directFirst+k,b);if(clash){notes.add(busName(b)+" direct out collided with another output and was cleared.");continue;}busDirect[(size_t)b].first=r.directFirst;}}
  if(auto loop=feedbackLoop();loop.isNotEmpty()){applyRoutingUnchecked(before);error="Not recalled. "+loop;return {};}
  
  for(auto& x:routingWarnings())notes.addIfNotAlreadyThere(x);
  return notes;}
 void setControlRoomPairUnchecked(int slot,int pair){if(slot==pulse::cr::speakerA)monitorPair=pair;else if(slot<pulse::cr::speakerCount)extraSpeakerPair[(size_t)slot-1]=pair;else headphonePair=pair;}
 void applyRoutingUnchecked(const pulse::routing::Snapshot& s){
  for(int c=0;c<std::min((int)s.channels.size(),channelCount());++c){const auto& r=s.channels[(size_t)c];auto& x=ch[c];x.source=r.source;x.rightSource=r.rightSource;x.bus=r.bus;x.broadcastSource=r.broadcastSource;x.broadcastRightSource=r.broadcastRightSource;x.broadcastBus=r.broadcastBus;x.keySource=r.key;}
  masterPair=s.masterPair;broadcastPair=s.broadcastPair;for(int a=0;a<pulse::auxMixCount;++a)auxPair[(size_t)a]=s.auxPair[(size_t)a];for(int c=0;c<broadcastCopyCount;++c)broadcastCopyPair[(size_t)c]=s.copyPair[(size_t)c];
  for(int b=0;b<B;++b){const auto& r=s.buses[(size_t)b];busOutput[(size_t)b]=r.output;busDirect[(size_t)b].first=r.directFirst;busDirect[(size_t)b].mono=r.directMono;fxSendPre[(size_t)b]=r.fxPre;for(int a=0;a<pulse::auxMixCount;++a)auxSendPre[(size_t)(b*pulse::auxMixCount+a)]=r.auxPre[(size_t)a];}
  }
 bool storeRoutingPreset(int i,const String& name){if(i<0||i>=pulse::routing::presetCount)return false;auto& p=routingPresets[(size_t)i];p.used=true;p.name=name.trim().substring(0,32);if(p.name.isEmpty())p.name="Routing "+String(i+1);p.routes=captureRouting();return true;}
 StringArray recallRoutingPreset(int i,String& error){if(i<0||i>=pulse::routing::presetCount||!routingPresets[(size_t)i].used){error="Store a routing preset in this slot first.";return {};}return applyRouting(routingPresets[(size_t)i].routes,error);}
 // Audio thread: block peak of every input with an activity indicator.
 static const float* silentKey() noexcept {static const std::array<float,pulse::LiveInstrument::maxBlock> zero{};return zero.data();}   // a key input that is not delivered is silence
 void measureInputs(const float* const* in,int ni,int n) noexcept {
  const int count=std::min(ni,pulse::routing::activityInputs);
  for(int i=0;i<count;++i){const float* x=in?in[i]:nullptr;float p=0.f;if(x){const auto r=FloatVectorOperations::findMinAndMax(x,n);p=std::max(std::abs(r.getStart()),std::abs(r.getEnd()));if(!std::isfinite(p))p=0.f;}inputActivity[(size_t)i].store(p,std::memory_order_relaxed);}
  for(int i=count;i<pulse::routing::activityInputs;++i)inputActivity[(size_t)i].store(0.f,std::memory_order_relaxed);}
 ~Engine() override {devices.removeAudioCallback(this);devices.removeMidiInputDeviceCallback({},&midiRouter);for(auto& i:instruments)i->unload(); trackRecorder.stop();multitrack.stop();broadcastRecorder.stop();stopRecord(); setTransportSource(nullptr); stemDisk.stopThread(2000);disk.stopThread(2000);}
 void audioDeviceAboutToStart(AudioIODevice* d) override {++deviceEpoch;lastBroadcastDestPair=-1;internalOut.setSize(2*boundPairCount,std::max(d->getCurrentBufferSizeSamples(),2048),false,true,false);internalOut.clear();deviceInputLatency=std::max(0,d->getInputLatencyInSamples());deviceOutputLatency=std::max(0,d->getOutputLatencyInSamples());configureChannelMaps(d->getActiveInputChannels(),d->getActiveOutputChannels());for(auto& i:instruments){i->prepare(d->getCurrentSampleRate(),d->getCurrentBufferSizeSamples());i->outputLatency=d->getOutputLatencyInSamples();}pulse::platform::calibrateThreadCpuClock();callbackDeadline.reset();monitorApplied=0.f;headphoneApplied=0.f;lastSpeaker=-1;cueStripChannel=-1;monitorCorrelation.reset();deviceFault=false;if(!controlledRestart.load())   /* a device start never activates a Broadcast or AUX output */for(auto& a:auxAvailable)a=false;rate=d->getCurrentSampleRate();multitrack.invalidate();broadcastRecorder.invalidate();trackRecorder.invalidate();sends.prepare(rate.load(),d->getCurrentBufferSizeSamples());if(broadcastSends.enabled.load())broadcastSends.prepare(rate.load(),d->getCurrentBufferSizeSamples());limiter.reset();broadcastLimiter.prepare();broadcastLimiterWasActive=false;broadcastLoudness.reset(rate.load());broadcastMeterActive=false;broadcastLeftPeak=0;broadcastRightPeak=0;broadcastShortLufs=-100;broadcastIntegratedLufs=-100;broadcastTruePeakEstimate=0;loudness.reset(rate.load());for(auto& c:ch){c.broadcastSmooth=0.f;c.independentBroadcastSmooth=0.f;c.broadcastInputPeak=0.f;c.broadcastPeak=0.f;c.dsp.reset();c.rightDsp.reset();c.toneLeft.reset();c.toneRight.reset();c.spectrum.reset();for(auto& a:c.bandEnergy)a=0;c.inputPower=0;} for(auto& b:broadcastBuses)b.setSize(2,d->getCurrentBufferSizeSamples());for(auto& b:broadcastLate)b.setSize(2,std::max(2048,d->getCurrentBufferSizeSamples()));broadcastSendLate.setSize(4,std::max(2048,d->getCurrentBufferSizeSamples()));sendScratch.setSize(2,std::max(2048,d->getCurrentBufferSizeSamples()));iemBus.setSize(2*pulse::iem::maxMixes,std::max(2048,d->getCurrentBufferSizeSamples()));iemBus.clear();iemTap.setSize(2,std::max(2048,d->getCurrentBufferSizeSamples()));for(auto& m:iem)m.applied=0.f;for(auto& c:ch){c.iemAppliedL.fill(0.f);c.iemAppliedR.fill(0.f);}playback.setSize(2*(B+3)+playbackLaneChannels,d->getCurrentBufferSizeSamples());laneInput.setSize(2,d->getCurrentBufferSizeSamples());pluginBuffer.setSize(2,d->getCurrentBufferSizeSamples());masterInserts.prepare(rate,d->getCurrentBufferSizeSamples());broadcastInserts.prepare(rate,d->getCurrentBufferSizeSamples());for(auto& rack:broadcastBusInserts)prepareBroadcastRack(rack,d->getCurrentBufferSizeSamples());for(auto& track:independentBroadcast){track.independentBroadcastSmooth=0.f;track.broadcastReverbSmooth=0.f;track.broadcastDelaySmooth=0.f;prepareBroadcastRack(*track.inserts,d->getCurrentBufferSizeSamples());}for(auto& rack:channelInserts)rack.prepare(rate,d->getCurrentBufferSizeSamples());for(auto& rack:busInserts)rack.prepare(rate,d->getCurrentBufferSizeSamples());pluginMidi.ensureSize(2048); for(auto& b:buses)b.setSize(2,d->getCurrentBufferSizeSamples());transport.prepareToPlay(d->getCurrentBufferSizeSamples(),rate);prepareAlignment();enabled=!deviceFault.load();}   /* Phase 12: a running, configured device is the Audio Engine Connected state (no global LIVE switch) */
 void audioDeviceError(const String&) override {++deviceEpoch;trackRecorder.invalidate();multitrack.invalidate();broadcastRecorder.invalidate();deviceFault=true;deviceFaultNotice=true;enabled=false;peak=0;rms=0;}
 void audioDeviceStopped() override {++deviceEpoch;masterLeft=0;masterRight=0;for(auto& c:ch){c.postL=0;c.postR=0;}for(int b=0;b<B;++b){busLeft[b]=0;busRight[b]=0;}if(!controlledRestart.load())++deviceStopSerial;monitorAvailable=false;headphoneAvailable=false;for(auto& a:speakerAvailable)a=false;monitorPeakL=0;monitorPeakR=0;headphonePeakL=0;headphonePeakR=0;monitorCorrelation.reset();enabled=false;multitrack.invalidate();broadcastRecorder.invalidate();trackRecorder.invalidate();limiterReduction=0;momentaryLufs=-100;shortLufs=-100;integratedLufs=-100;estimatedTruePeak=0;if(!controlledRestart.load()){for(auto& a:auxAvailable)a=false;broadcastAvailable=false;}for(auto& p:auxPeak)p=0;for(auto& m:iem){m.available=false;m.peakL=0.f;m.peakR=0.f;}peak=0;rms=0;transport.releaseResources();masterInserts.release();broadcastInserts.release();for(auto& rack:broadcastBusInserts)releaseBroadcastRack(rack);for(auto& track:independentBroadcast)releaseBroadcastRack(*track.inserts);for(auto& rack:channelInserts)rack.release();for(auto& rack:busInserts)rack.release();}
 // Bypass costly per-sample DSP and plugin processing for silent strips, while
 // preserving their pre-fader hardware input meter and optional spectrum data.
 // This runs exclusively on the audio callback thread and never allocates.
 bool skipSilentChannel(Channel& s,int index,const float* x,const float* xr,int n,bool solo,bool pdc,bool broadcastActive,bool laneOn=false){
  const int dca=s.dca.load();
  const float dcaLevel=dca>=0&&dca<dcaCount?(dcaMute[dca].load()?0.f:dcaGain[dca].load()):1.f;
  bool mainAudible=(enabled.load()||laneOn)&&!s.mute.load()&&(!solo||s.solo.load())&&s.gain.load()*dcaLevel>0.f;
  bool broadcastAudible=broadcastActive&&!s.broadcastMute.load()&&s.broadcastGain.load()>0.f;
  if(x&&(mainAudible||broadcastAudible||monitorChannelFeeds(s))){s.processingActive=true;return false;}   /* Phase 2: a channel-tap monitor mix keeps the channel processing when Main and Broadcast are silent */
  if(s.processingActive){s.dsp.reset();s.rightDsp.reset();s.toneLeft.reset();s.toneRight.reset();s.processingActive=false;}
  s.broadcastSmooth=0.f;s.broadcastPeak=0.f;s.broadcastPostL=0.f;s.broadcastPostR=0.f;
  if(pdc)channelInserts[index].clearAlignment();
  if(x&&(analyzeMix.load(std::memory_order_relaxed)||aiAnalysis.load(std::memory_order_relaxed)))channelCapture.push(index,x,xr,n);   // on-demand FFT capture (ChannelSpectrum.h)
  float inputPeak=0;if(x)for(int i=0;i<n;++i){inputPeak=std::max(inputPeak,std::abs(x[i]));if(xr)inputPeak=std::max(inputPeak,std::abs(xr[i]));}
  s.peak=inputPeak;s.postPeak=0;s.postL=0;s.postR=0;return true;
 }
 void prepareBroadcastRack(pulse::InsertRack& rack,int block){
  try{rack.prepare(rate.load(),block);}catch(...){rack.renderFailed=true;}
 }
 static void releaseBroadcastRack(pulse::InsertRack& rack){
  try{rack.release();}catch(...){rack.renderFailed=true;}
 }
 bool canRenderBroadcastRack(const pulse::InsertRack& rack,int n,bool compensatedMode=false)const{
  return !rack.renderFailed.load(std::memory_order_relaxed)&&rack.active(compensatedMode)
      &&pluginBuffer.getNumChannels()>=2&&pluginBuffer.getNumSamples()>=n;
 }
 bool renderBroadcastRack(pulse::InsertRack& rack,int n,bool compensatedMode=false){
  try{
   rack.process(pluginBuffer.getWritePointer(0),pluginBuffer.getWritePointer(1),n,pluginMidi,compensatedMode);
   return true;
  }catch(...){rack.renderFailed.store(true,std::memory_order_relaxed);return false;}
 }
 void renderDirectBroadcast(const float* const* in,int ni,float* broadcastL,float* broadcastR,int n,bool broadcastActive,bool anyBroadcastSolo,const std::array<float,B>& broadcastGains,bool houseAvailable){
  broadcastSends.begin(n,broadcastActive);
  const auto trackSends=broadcastSends.trackSendBuffer();
  // Phase 6 Broadcast alignment plan for this block (no allocation; latency read from the effects every block).
  bool bcComp=false,bcFault=false;int chAlign=0,busAlign=0;
  if(broadcastActive&&broadcastQualityMode.load(std::memory_order_relaxed)){
   for(int i=0;i<audioBroadcastCount()&&!bcFault;++i){const auto& x=audioBroadcast(i);if(!x.inserts||x.broadcastSource.load()<0)continue;const int l=broadcastRackLatency(*x.inserts);
    if(l<0||(l>0&&x.inserts->alignment.capacity()<pulse::maxAlignmentLatency))bcFault=true;else chAlign=std::max(chAlign,l);}
   for(int b=0;b<B&&!bcFault;++b){const int l=broadcastRackLatency(broadcastBusInserts[b]);if(l<0)bcFault=true;else busAlign=std::max(busAlign,l);}
   if(busAlign>0)for(auto& rack:broadcastBusInserts)if(rack.alignment.capacity()<pulse::maxAlignmentLatency)bcFault=true;
   if(chAlign+busAlign>pulse::maxAlignmentLatency||broadcastInputAlign[0].capacity()<pulse::maxAlignmentLatency||broadcastSendAlign[0].capacity()<pulse::maxAlignmentLatency
      ||n>broadcastLate[0].getNumSamples()||n>broadcastSendLate.getNumSamples())bcFault=true;
   bcComp=!bcFault;if(bcFault){chAlign=0;busAlign=0;}}
  if(broadcastActive){broadcastAlignmentFault.store(bcFault,std::memory_order_relaxed);broadcastChannelAlign.store(chAlign,std::memory_order_relaxed);broadcastBusAlign.store(busAlign,std::memory_order_relaxed);
   if(chAlign>0){for(auto& late:broadcastLate)late.clear(0,n);broadcastSendLate.clear(0,n);}}
  // Explicit hardware input patches bypass the FOH channel path. No extra audio buffers or allocations.
  for(int i=0;i<audioBroadcastCount();++i){auto& s=audioBroadcast(i);
   int src=s.broadcastSource.load();const int rs=s.broadcastRightSource.load();s.broadcastSourceMissing.store(src>=0&&(!in||src>=ni||!in[src]||(rs>=0&&(rs>=ni||!in[rs]))),std::memory_order_relaxed);   // Phase 12: own patch no longer delivers audio
   const bool present=s.broadcastPresent.load(std::memory_order_acquire);   // removed channels fade out before they go
   if(src==-2){s.independentBroadcastSmooth=0.f;s.broadcastInputPeak=houseAvailable&&i<channelCount()?ch[i].peak.load():0.f;if(!houseAvailable){s.broadcastSmooth=0.f;s.broadcastPeak=0.f;s.broadcastPostL=0.f;s.broadcastPostR=0.f;}continue;}
   const float* l=in&&src>=0&&src<ni?in[src]:nullptr;const float* rr=in&&rs>=0&&rs<ni?in[rs]:nullptr;
   float ip=0.f,op=0.f,lp=0.f,rp=0.f;if(!broadcastActive||!l||(!present&&s.independentBroadcastSmooth<=1.0e-6f)){s.broadcastAudible.store(false,std::memory_order_release);s.independentBroadcastSmooth=0.f;s.broadcastReverbSmooth=0.f;s.broadcastDelaySmooth=0.f;s.broadcastInputPeak=0.f;s.broadcastPeak=0.f;s.broadcastPostL=0.f;s.broadcastPostR=0.f;continue;}auto& bcBus=broadcastBuses[std::clamp(s.broadcastBus.load(),0,B-1)];auto* bcL=bcBus.getWritePointer(0);auto* bcR=bcBus.getWritePointer(1);
   const float target=!present||s.broadcastMute.load()||(anyBroadcastSolo&&!s.broadcastSolo.load())?0.f:std::clamp(s.broadcastGain.load(),0.f,1.5f)*std::clamp(s.aiBroadcastGain.load(std::memory_order_relaxed),0.f,4.f),pan=std::clamp(s.broadcastPan.load(),-1.f,1.f),smooth=pulse::coefficient(100,rate.load());
   const float lg=rs>=0?std::min(1.f,1.f-pan):std::sqrt((1.f-pan)*.5f),rg=rs>=0?std::min(1.f,1.f+pan):std::sqrt((1.f+pan)*.5f);
   auto inputRight=[&](int sample,float left){
    return rs>=0?(rr&&std::isfinite(rr[sample])?rr[sample]:0.f):left;
   };
   bool processed=false;
   if(s.inserts&&(target>0.f||s.independentBroadcastSmooth>1.0e-6f)&&canRenderBroadcastRack(*s.inserts,n,bcComp)){
    auto* insertL=pluginBuffer.getWritePointer(0);
    auto* insertR=pluginBuffer.getWritePointer(1);
    for(int sample=0;sample<n;++sample){
     insertL[sample]=std::isfinite(l[sample])?l[sample]:0.f;
     insertR[sample]=inputRight(sample,insertL[sample]);
    }
    processed=renderBroadcastRack(*s.inserts,n,bcComp);
   }
   // Phase 6: a track whose effects added latency is delayed to chAlign and mixed into the late accumulators; every
   // other contribution (FOH-following channels included) is delayed to chAlign as a whole before the bus stage.
   const int trackLatency=processed&&bcComp?std::max(0,s.inserts->latency(true)):0;const bool lateTrack=trackLatency>0;
   if(lateTrack)s.inserts->align(pluginBuffer.getWritePointer(0),pluginBuffer.getWritePointer(1),n,chAlign-trackLatency);else if(s.inserts&&s.inserts->lastDelay>0)s.inserts->clearAlignment();
   if(lateTrack){const int bus=std::clamp(s.broadcastBus.load(),0,B-1);bcL=broadcastLate[(size_t)bus].getWritePointer(0);bcR=broadcastLate[(size_t)bus].getWritePointer(1);}
   const auto chSends=lateTrack&&trackSends.reverbLeft?pulse::SendEffects::TrackSendBuffer{broadcastSendLate.getWritePointer(0),broadcastSendLate.getWritePointer(1),broadcastSendLate.getWritePointer(2),broadcastSendLate.getWritePointer(3)}:trackSends;
   const auto* insertL=processed?pluginBuffer.getReadPointer(0):nullptr;
   const auto* insertR=processed?pluginBuffer.getReadPointer(1):nullptr;
   const float reverb=s.inserts&&trackSends.reverbLeft?s.broadcastReverbSend.load():0.f;
   const float delay=s.inserts&&trackSends.delayLeft?s.broadcastDelaySend.load():0.f;
   const bool sendReverb=trackSends.reverbLeft&&(reverb>0.f||s.broadcastReverbSmooth>1.0e-6f);
   const bool sendDelay=trackSends.delayLeft&&(delay>0.f||s.broadcastDelaySmooth>1.0e-6f);
   if(!sendReverb)s.broadcastReverbSmooth=0.f;
   if(!sendDelay)s.broadcastDelaySmooth=0.f;
   const bool cueHere=cueTarget.load(std::memory_order_relaxed)==i&&n<=cueBuffer.getNumSamples(),cueAfter=cueAfl.load(std::memory_order_relaxed);
   float* cueL=cueHere?cueBuffer.getWritePointer(0):nullptr;float* cueR=cueHere?cueBuffer.getWritePointer(1):nullptr;if(cueHere)cueWritten=true;
   for(int sample=0;sample<n;++sample){
    const float x=std::isfinite(l[sample])?l[sample]:0.f;
    const float y=inputRight(sample,x);
    ip=std::max({ip,std::abs(x),std::abs(y)});
    s.independentBroadcastSmooth+=smooth*(target-s.independentBroadcastSmooth);
    const float left=(processed?insertL[sample]:x)*lg*s.independentBroadcastSmooth;
    const float right=(processed?insertR[sample]:y)*rg*s.independentBroadcastSmooth;
    bcL[sample]+=left;bcR[sample]+=right;
    if(cueHere){cueL[sample]=cueAfter?left:(processed?insertL[sample]:x);cueR[sample]=cueAfter?right:(processed?insertR[sample]:y);}
    // Sends are post-track fader and inserts, before the dry bus processor.
    if(sendReverb){
     s.broadcastReverbSmooth+=smooth*(reverb-s.broadcastReverbSmooth);
     chSends.reverbLeft[sample]+=left*s.broadcastReverbSmooth;
     chSends.reverbRight[sample]+=right*s.broadcastReverbSmooth;
    }
    if(sendDelay){
     s.broadcastDelaySmooth+=smooth*(delay-s.broadcastDelaySmooth);
     chSends.delayLeft[sample]+=left*s.broadcastDelaySmooth;
     chSends.delayRight[sample]+=right*s.broadcastDelaySmooth;
    }
    lp=std::max(lp,std::abs(left));rp=std::max(rp,std::abs(right));
    op=std::max({op,lp,rp});
   }
   s.broadcastInputPeak=ip;s.broadcastPeak=op;s.broadcastPostL=lp;s.broadcastPostR=rp;
   s.broadcastAudible.store(target>0.f||s.independentBroadcastSmooth>1.0e-6f,std::memory_order_release);
  }
  if(broadcastActive){
   // Phase 6 channel stage: zero-latency contributions wait chAlign samples; latency-compensated tracks join them.
   for(int b=0;b<B;++b){auto& bus=broadcastBuses[b];alignStage(broadcastInputAlign[(size_t)b],broadcastInputLast[(size_t)b],chAlign,bus.getWritePointer(0),bus.getWritePointer(1),n);
    if(chAlign>0)for(int c=0;c<2;++c)bus.addFrom(c,0,broadcastLate[(size_t)b],c,0,n);}
   if(trackSends.reverbLeft){   // channel-level sends leave with the bus-level sends (chAlign + busAlign)
    alignStage(broadcastSendAlign[0],broadcastSendLast[0],chAlign+busAlign,trackSends.reverbLeft,trackSends.reverbRight,n);
    alignStage(broadcastSendAlign[1],broadcastSendLast[1],chAlign+busAlign,trackSends.delayLeft,trackSends.delayRight,n);
    if(chAlign>0){alignStage(broadcastSendLateAlign[0],broadcastSendLateLast[0],busAlign,broadcastSendLate.getWritePointer(0),broadcastSendLate.getWritePointer(1),n);
     alignStage(broadcastSendLateAlign[1],broadcastSendLateLast[1],busAlign,broadcastSendLate.getWritePointer(2),broadcastSendLate.getWritePointer(3),n);
     float* dst[4]={trackSends.reverbLeft,trackSends.reverbRight,trackSends.delayLeft,trackSends.delayRight};for(int c=0;c<4;++c)FloatVectorOperations::add(dst[c],broadcastSendLate.getReadPointer(c),n);}}
   for(int b=0;b<B;++b){
    const float gain=broadcastGains[b];
    if(gain<=0.f){   // muted bus: PFL still hears what is in the bus (its rack is not run, so its state is untouched)
     if(cueTarget.load(std::memory_order_relaxed)==cueBusBase+b&&!cueAfl.load(std::memory_order_relaxed)&&n<=cueBuffer.getNumSamples()){
      for(int channel=0;channel<2;++channel)cueBuffer.copyFrom(channel,0,broadcastBuses[b],channel,0,n);cueWritten=true;}
     if(broadcastBusInserts[b].lastDelay>0)broadcastBusInserts[b].clearAlignment();
     continue;}
    auto& rack=broadcastBusInserts[b];
    const AudioBuffer<float>* signal=&broadcastBuses[b];
    if(canRenderBroadcastRack(rack,n,bcComp)){
     for(int channel=0;channel<2;++channel)
      pluginBuffer.copyFrom(channel,0,broadcastBuses[b],channel,0,n);
     if(renderBroadcastRack(rack,n,bcComp))signal=&pluginBuffer;
    }
    if(busAlign>0){auto* aligned=signal==&pluginBuffer?&pluginBuffer:&broadcastBuses[b];const int own=signal==&pluginBuffer?std::max(0,rack.latency(true)):0;
     rack.align(aligned->getWritePointer(0),aligned->getWritePointer(1),n,std::max(0,busAlign-own));}
    else if(rack.lastDelay>0)rack.clearAlignment();
    for(int channel=0;channel<2;++channel){
     const auto* input=signal->getReadPointer(channel);
     auto* destination=channel?broadcastR:broadcastL;
     float peak=0.f;
     for(int i=0;i<n;++i){
      const float value=input[i]*gain;
      destination[i]+=value;
      peak=std::max(peak,std::abs(value));
     }
     if(channel)broadcastBusR[b]=peak;else broadcastBusL[b]=peak;
     broadcastSends.send(b,channel,input,gain,n);
     if(cueTarget.load(std::memory_order_relaxed)==cueBusBase+b&&n<=cueBuffer.getNumSamples()){   // bus PFL (pre bus fader) / AFL (post)
      auto* cue=cueBuffer.getWritePointer(channel);if(cueAfl.load(std::memory_order_relaxed))for(int i=0;i<n;++i)cue[i]=input[i]*gain;else FloatVectorOperations::copy(cue,input,n);cueWritten=true;}
    }
   }
   broadcastSends.render(broadcastL,broadcastR,n);
   // Program Master input: the pre-mastering tap (Control Room "Pre"), then the input gain (ramped).
   {float pl=0.f,pr=0.f;for(int c=0;c<2;++c){const float* src=c?broadcastR:broadcastL;FloatVectorOperations::copy(programPre.getWritePointer(c),src,n);}
    pl=std::max(FloatVectorOperations::findMaximum(broadcastL,n),-FloatVectorOperations::findMinimum(broadcastL,n));pr=std::max(FloatVectorOperations::findMaximum(broadcastR,n),-FloatVectorOperations::findMinimum(broadcastR,n));
    broadcastPrePeakL=pl;broadcastPrePeakR=pr;
    const float target=pulse::dbGain(std::clamp(broadcastInputGainDb.load(std::memory_order_relaxed),minBroadcastInputDb,maxBroadcastInputDb)),from=broadcastInputApplied;
    if(from!=1.f||target!=1.f)for(int i=0;i<n;++i){const float g=from+(target-from)*(float)(i+1)/(float)n;broadcastL[i]*=g;broadcastR[i]*=g;}
    broadcastInputApplied=target;}
   std::array<float,pulse::BroadcastEq::bands> eqDb{};for(int b=0;b<pulse::BroadcastEq::bands;++b)eqDb[(size_t)b]=broadcastEqGain[(size_t)b].load();
   broadcastEq.process(broadcastL,broadcastR,n,rate.load(),eqDb,broadcastEqEnabled.load());
   broadcastInserts.process(broadcastL,broadcastR,n,pluginMidi,broadcastQualityMode.load(std::memory_order_relaxed));   /* live mode: zero-latency plug-ins only */
   {pulse::BroadcastBusDynamics::Settings dyn;dyn.enabled=broadcastDynamicsEnabled.load(std::memory_order_relaxed);dyn.lowThresholdDb=broadcastDynamicsLowThresholdDb.load(std::memory_order_relaxed);
    dyn.glueThresholdDb=broadcastDynamicsGlueThresholdDb.load(std::memory_order_relaxed);dyn.makeupDb=broadcastDynamicsMakeupDb.load(std::memory_order_relaxed);
    broadcastDynamics.process(broadcastL,broadcastR,n,rate.load(),dyn);broadcastDynamicsWasActive=true;
    if(broadcastDynamics.peakLowDb>broadcastDynamicsLowReductionDb.load(std::memory_order_relaxed))broadcastDynamicsLowReductionDb.store(broadcastDynamics.peakLowDb,std::memory_order_relaxed);
    if(broadcastDynamics.peakGlueDb>broadcastDynamicsGlueReductionDb.load(std::memory_order_relaxed))broadcastDynamicsGlueReductionDb.store(broadcastDynamics.peakGlueDb,std::memory_order_relaxed);
    broadcastGlueCurrentDb.store(-broadcastDynamics.glue.reductionDb,std::memory_order_relaxed);broadcastDynamics.peakLowDb=broadcastDynamics.peakGlueDb=0.f;}
   broadcastLimiter.process(broadcastL,broadcastR,n,rate.load(),std::clamp(broadcastCeilingDb.load(std::memory_order_relaxed),minBroadcastCeilingDb,maxBroadcastCeilingDb),100.f,true);broadcastLimiterWasActive=true;
   broadcastLimiterCurrentDb.store(broadcastLimiter.reduction,std::memory_order_relaxed);
   if(broadcastLimiter.reduction>broadcastLimiterReductionDb.load(std::memory_order_relaxed))broadcastLimiterReductionDb.store(broadcastLimiter.reduction,std::memory_order_relaxed);
   // Program tap (after the limiter, before the output gain and A/V delay): Control Room "Program" and the program recorder.
   for(int c=0;c<2;++c)FloatVectorOperations::copy(programPost.getWritePointer(c),c?broadcastR:broadcastL,n);programTapped=true;
   broadcastProgramPeakL=std::max(FloatVectorOperations::findMaximum(broadcastL,n),-FloatVectorOperations::findMinimum(broadcastL,n));
   broadcastProgramPeakR=std::max(FloatVectorOperations::findMaximum(broadcastR,n),-FloatVectorOperations::findMinimum(broadcastR,n));
   {const float* rec[2]={programPost.getReadPointer(0),programPost.getReadPointer(1)};broadcastRecorder.push(rec,2,n);}}
 }
 void applyAuxLevel(float* left,float* right,int index,int n){
  const float gain=auxGain[index].load();
  float peak=0.f;
  for(auto* destination:{left,right})
   for(int i=0;i<n;++i){
    const float value=pulse::outputMixSample(destination[i],gain);
    peak=std::max(peak,std::abs(value));
    destination[i]=pulse::safeOutputSample(value);
   }
  auxPeak[index]=peak;
 }
 // Broadcast Master gain and mute (Phase 1). Ramped over the block, so muting or unmuting never clicks; never above unity.
 void applyBroadcastMaster(float* left,float* right,int n){
  const float target=broadcastMasterMute.load(std::memory_order_relaxed)?0.f:std::clamp(broadcastMasterGain.load(std::memory_order_relaxed),0.f,1.f);
  const float from=broadcastMasterApplied<0.f?target:broadcastMasterApplied;float peak=0.f;
  for(auto* destination:{left,right})
   for(int i=0;i<n;++i){const float g=from+(target-from)*(float)(i+1)/(float)n;const float value=pulse::safeOutputSample(destination[i]*g);peak=std::max(peak,std::abs(value));destination[i]=value;}
  broadcastMasterApplied=target;broadcastOutputPeak=peak;}
 // Destination stage, after the Broadcast 2/3 copies were taken: mono fold, trim (never above unity) and mute,
 // ramped over the block; signal and clip indication per side. The copies already passed renderBroadcastCopies.
 void renderDestinations(float* const* out,int no,int n,int bPair,bool broadcastActive){
  for(int d=0;d<destinationCount;++d){auto& dest=destinations[(size_t)d];
   const int p=d==0?(broadcastActive?bPair:-1):(dest.active.load(std::memory_order_relaxed)?broadcastCopyPair[(size_t)d-1].load():-1);
   if(d==0)dest.active=broadcastActive&&broadcastAvailable.load(std::memory_order_relaxed);   // on a physical output
   if(d==0){const int physical=dest.active.load(std::memory_order_relaxed)?p:-1;if(physical>=0&&physical!=lastBroadcastDestPair)dest.applied=0.f;lastBroadcastDestPair=physical;}   /* Phase 1 audit (P1-AUD-02): ramp in on a newly assigned or moved physical output, never step to programme level */
   if(p<0){dest.peakL=0.f;dest.peakR=0.f;dest.applied=dest.mute.load()?0.f:std::clamp(dest.trim.load(),0.f,1.f);continue;}
   if(2*p+1>=no)continue;float* l=out[2*p];float* r=out[2*p+1];if(!l||!r)continue;
   const float target=dest.mute.load(std::memory_order_relaxed)?0.f:std::clamp(dest.trim.load(std::memory_order_relaxed),0.f,1.f),from=dest.applied;const bool mono=dest.mono.load(std::memory_order_relaxed);
   float pl=0.f,pr=0.f;bool clip=false;
   for(int i=0;i<n;++i){float a=l[i],b=r[i];if(mono){const float m=.5f*(a+b);a=m;b=m;}const float g=from+(target-from)*(float)(i+1)/(float)n;a*=g;b*=g;
    l[i]=a;r[i]=b;pl=std::max(pl,std::abs(a));pr=std::max(pr,std::abs(b));clip|=std::abs(a)>=.999f||std::abs(b)>=.999f;}
   dest.applied=target;dest.peakL=pl;dest.peakR=pr;if(clip)dest.clip=true;}
 }
 // Control Room: reads taps and outputs, writes only its own pairs (speaker A/B/C, headphones). Level, dim, mono and
 // mute act on these copies alone. Called last in the callback, after every transmitted, FOH and recorded sample is final.
 void renderMonitor(const float* const* in,int ni,float* const* out,int no,int n,int mPair,const std::array<int,pulse::auxMixCount>& pair,bool broadcastActive,const float* mainL=nullptr,const float* mainR=nullptr){
  {const int rl=returnLeft.load(),rr=returnRight.load();const float* a=in&&rl>=0&&rl<ni?in[rl]:nullptr;const float* b=in&&rr>=0&&rr<ni?in[rr]:(rr<0?a:nullptr);
   float pa=0.f,pb=0.f;for(int i=0;a&&i<n;++i)pa=std::max(pa,std::abs(a[i]));for(int i=0;b&&i<n;++i)pb=std::max(pb,std::abs(b[i]));returnPeakL=pa;returnPeakR=pb;}
  // Output slots: never the FOH pair, an AUX pair or a Broadcast copy pair, and never a pair an earlier slot writes.
  std::array<bool,pulse::cr::slotCount> ok{};
  for(int s=0;s<pulse::cr::slotCount;++s){const int p=controlRoomPair(s);bool a=p>=0&&p!=mPair&&p!=blockBroadcastPair&&pulse::outputPairAvailable(out,no,p);
   for(int k=0;k<pulse::auxMixCount;++k)if(pair[(size_t)k]==p)a=false;
   for(int c=0;c<broadcastCopyCount;++c)if(broadcastCopyPair[(size_t)c].load()==p)a=false;
   if(busDirectUsesPair(p))a=false;   // Phase 4 bus direct outputs are transmitted feeds
   for(int o=0;o<s;++o)if(controlRoomPair(o)==p)a=false;ok[(size_t)s]=a;}
  for(int s=0;s<pulse::cr::speakerCount;++s)speakerAvailable[(size_t)s]=ok[(size_t)s];headphoneAvailable=ok[pulse::cr::headphones];
  const int spk=activeSpeaker.load();const bool speakerOn=spk>=0&&spk<pulse::cr::speakerCount&&ok[(size_t)std::max(0,spk)];
  monitorAvailable=speakerOn;
  const float* progL=nullptr;const float* progR=nullptr;
  switch(monitorSource.load()){
   case monitorPreMaster:if(broadcastActive&&programTapped){progL=programPre.getReadPointer(0);progR=programPre.getReadPointer(1);}break;
   case monitorProgram:if(broadcastActive&&programTapped){progL=programPost.getReadPointer(0);progR=programPost.getReadPointer(1);}break;
   case monitorDestination:{const int d=std::clamp(monitorDestinationIndex.load(),0,destinationCount-1);const int dp=d==0?blockBroadcastPair:broadcastCopyPair[(size_t)d-1].load();
    if(destinations[(size_t)d].active.load()&&dp>=0&&pulse::outputPairAvailable(out,no,dp)){progL=out[2*dp];progR=out[2*dp+1];}break;}
   case monitorReturn:{const int rl=returnLeft.load(),rr=returnRight.load();if(in&&rl>=0&&rl<ni){progL=in[rl];progR=rr>=0&&rr<ni?in[rr]:in[rl];}break;}
   case monitorMainPre:if(mainPreTapped){progL=mainPre.getReadPointer(0);progR=mainPre.getReadPointer(1);}break;
   case monitorMain:if(mainL&&mainR){progL=mainL;progR=mainR;}break;
   default:break;}
  const bool cueOn=cueTarget.load()>=0;const float* cL=cueOn&&cueWritten?cueBuffer.getReadPointer(0):nullptr;const float* cR=cL?cueBuffer.getReadPointer(1):nullptr;
  const bool speakerCue=cueOn&&cueToSpeakers.load();
  const float* sL=speakerCue?cL:progL;const float* sR=speakerCue?cR:progR;   // speakers
  const float* hL=cueOn?cL:progL;const float* hR=cueOn?cR:progR;             // headphones: the cue always reaches them
  // Correlation / mono compatibility of what is being listened to (before level and mono fold).
  {const bool metersSpeakers=speakerOn||!ok[pulse::cr::headphones];monitorCorrelation.process(metersSpeakers?sL:hL,metersSpeakers?sR:hR,n,rate.load());}
  const bool mono=monitorMono.load();
  auto write=[&](int p,const float* a0,const float* b0,float from,float to,float& peakL,float& peakR){
   float* l=out[2*p];float* r=out[2*p+1];float pl=0.f,pr=0.f;
   for(int i=0;i<n;++i){float a=a0?a0[i]:0.f,b=b0?b0[i]:0.f;if(!std::isfinite(a))a=0.f;if(!std::isfinite(b))b=0.f;if(mono){const float m=.5f*(a+b);a=m;b=m;}
    const float g=from+(to-from)*(float)(i+1)/(float)n;a=pulse::safeOutputSample(a*g);b=pulse::safeOutputSample(b*g);l[i]=a;r[i]=b;pl=std::max(pl,std::abs(a));pr=std::max(pr,std::abs(b));}
   peakL=pl;peakR=pr;};
  const float dim=juce::Decibels::decibelsToGain(pulse::cr::clampDimDb(monitorDimDb.load()));
  const float level=std::clamp(monitorLevel.load(),0.f,1.f)*(monitorDim.load()?dim:1.f)*(monitorMute.load()?0.f:1.f);
  // Speaker switch: the previous set fades out over this block, the new one fades in from silence.
  if(lastSpeaker!=spk){if(lastSpeaker>=0&&lastSpeaker<pulse::cr::speakerCount&&ok[(size_t)lastSpeaker]&&monitorApplied>0.f){float a=0.f,b=0.f;write(controlRoomPair(lastSpeaker),sL,sR,monitorApplied,0.f,a,b);}monitorApplied=0.f;lastSpeaker=spk;}
  if(speakerOn){float pl=0.f,pr=0.f;write(controlRoomPair(spk),sL,sR,monitorApplied,level,pl,pr);monitorApplied=level;monitorPeakL=pl;monitorPeakR=pr;}
  else{monitorApplied=0.f;monitorPeakL=0.f;monitorPeakR=0.f;}
  if(ok[pulse::cr::headphones]){const float hl=std::clamp(headphoneLevel.load(),0.f,1.f)*(headphoneMute.load()?0.f:1.f);float pl=0.f,pr=0.f;
   write(headphonePair.load(),hL,hR,headphoneApplied,hl,pl,pr);headphoneApplied=hl;headphonePeakL=pl;headphonePeakR=pr;}
  else{headphoneApplied=0.f;headphonePeakL=0.f;headphonePeakR=0.f;}
  cueWritten=false;programTapped=false;mainPreTapped=false;
 }
 // PFL fallback: the cued channel was not processed by the mix this block (muted, fader at -inf, not feeding Broadcast,
 // Main or Broadcast not rendered). Its trim, polarity, EQ / tone and dynamics settings run on the cue-only state above
 // and write only the cue buffer. The channel's own state, inserts, buses and sends are never touched, so Main,
 // Broadcast and recordings stay bit-identical, and no plug-in runs twice (channel inserts are post-fader here).
 // Own-patch broadcast inputs whose rack is not running are heard from the input (pre-rack). AFL is post-mute: silent.
 void renderPflFallback(const float* const* in,int ni,int n){
  const int t=cueTarget.load(std::memory_order_relaxed);bool used=false;
  if(t>=0&&!cueWritten&&!cueAfl.load(std::memory_order_relaxed)&&in&&n>0&&n<=cueBuffer.getNumSamples()){
   int c=-1;
   if(t>=cueMainChannelBase&&t<cueMainBusBase&&t-cueMainChannelBase<channelCount())c=t-cueMainChannelBase;
   else if(t<cueBusBase&&t<audioBroadcastCount()){
    const auto& b=audioBroadcast(t);const int src=b.broadcastSource.load();
    if(src==-2&&t<channelCount())c=t;
    else if(src>=0&&src<ni&&in[src]){const int rs=b.broadcastRightSource.load();const float* l=in[src];const float* r=rs>=0&&rs<ni&&in[rs]?in[rs]:(rs<0?l:nullptr);
     float* cl=cueBuffer.getWritePointer(0);float* cr=cueBuffer.getWritePointer(1);
     for(int i=0;i<n;++i){cl[i]=std::isfinite(l[i])?l[i]:0.f;cr[i]=r&&std::isfinite(r[i])?r[i]:0.f;}cueWritten=true;}}
   if(c>=0){auto& s=ch[c];const int src=s.source.load();
    if(src>=0&&src<ni&&in[src]){
     const int rs=s.rightSource.load();const float* x=in[src];const float* xr=rs>=0&&rs<ni?in[rs]:nullptr;const bool stereo=rs>=0;
     if(cueStripChannel!=c){cueDsp=s.dsp;cueRightDsp=s.rightDsp;cueToneLeft=s.toneLeft;cueToneRight=s.toneRight;cueStripChannel=c;}   // read-only seed
     const float trim=pulse::dbGain(std::clamp(s.trimDb.load(),-24.f,24.f))*(s.polarity.load()?-1.f:1.f);
     const float hp=pulse::coefficient(s.hp.load(),rate),th=pulse::dbGain(s.threshold),ratio=s.ratio,attack=1.f-std::exp(-1000.f/(std::clamp(s.compAttack.load(),.1f,100.f)*(float)rate.load())),
      release=1.f-std::exp(-1000.f/(std::clamp(s.compRelease.load(),10.f,1000.f)*(float)rate.load())),smooth=pulse::coefficient(100,rate);
     const auto tone=s.toneSettings();cueToneLeft.prepare(tone,rate.load());if(stereo)cueToneRight.prepare(tone,rate.load());
     float* cl=cueBuffer.getWritePointer(0);float* cr=cueBuffer.getWritePointer(1);
     for(int i=0;i<n;++i){cueDsp.process(cueToneLeft.process(x[i]*trim),0.f,hp,th,ratio,attack,release,smooth);cl[i]=cueDsp.lastPreGain;
      if(stereo){cueRightDsp.process(cueToneRight.process(xr?xr[i]*trim:0.f),0.f,hp,th,ratio,attack,release,smooth);cr[i]=cueRightDsp.lastPreGain;}else cr[i]=cl[i];}
     cueWritten=true;used=true;}}
  }
  if(!used)cueStripChannel=-1;
 }
 void cueCapture(int index,const float* l,const float* r,int n){   // PFL/AFL source for the Control Room
  if(cueTarget.load(std::memory_order_relaxed)!=index||n>cueBuffer.getNumSamples())return;
  FloatVectorOperations::copy(cueBuffer.getWritePointer(0),l,n);FloatVectorOperations::copy(cueBuffer.getWritePointer(1),r?r:l,n);cueWritten=true;}
 void finishBroadcastOutput(float* broadcastL,float* broadcastR,int n,bool active,bool broadcastActive){
  // The Broadcast Master pair (physical or internal). Main and the AUX pairs are never passed through this delay.
  if(active){
   const int maxDelay=(int)std::ceil(rate.load()*maxBroadcastDelayMs/1000.0);
   int desired=std::clamp((int)std::lround(rate.load()*broadcastDelayMs.load()/1000.0),0,maxDelay);
   const int audioPath=deviceInputLatency.load(std::memory_order_relaxed)+deviceOutputLatency.load(std::memory_order_relaxed)+broadcastProcessingLatencyRt();
   const int video=(int)std::lround(rate.load()*broadcastVideoDelayMs.load(std::memory_order_relaxed)/1000.0);
   if(broadcastAvAuto.load(std::memory_order_relaxed)){
    const int want=video-audioPath;broadcastAvWantedSamples.store(want,std::memory_order_relaxed);broadcastAvClamped.store(want<0||want>maxDelay,std::memory_order_relaxed);
    desired=std::clamp(want,0,maxDelay);
    const bool resync=broadcastAvResync.exchange(false);
    if(broadcastDelayWasActive&&broadcastDelayLastSamples>=0&&broadcastAvailable.load(std::memory_order_relaxed)&&enabled.load(std::memory_order_relaxed)&&!resync)desired=broadcastDelayLastSamples;}   // hold while on air (physical output)
   else broadcastAvClamped.store(false,std::memory_order_relaxed);
   if(!broadcastDelayWasActive||desired!=broadcastDelayLastSamples){
    if(broadcastAVDelay.configure(desired))broadcastDelayLastSamples=desired;
    else{broadcastAVDelay.configure(0);broadcastDelayLastSamples=0;}
   }
   broadcastAVDelay.process(broadcastL,broadcastR,n);
   broadcastAvAppliedSamples.store(broadcastDelayLastSamples,std::memory_order_relaxed);
   broadcastAvResidualSamples.store(audioPath+broadcastDelayLastSamples-video,std::memory_order_relaxed);
   if(broadcastDelayLastSamples>0){float p=0.f;for(int i=0;i<n;++i)p=std::max({p,std::abs(broadcastL[i]),std::abs(broadcastR[i])});broadcastOutputPeak=p;}
   broadcastDelayWasActive=true;
  }else if(broadcastDelayWasActive){
   broadcastAVDelay.configure(0);broadcastDelayLastSamples=-1;broadcastDelayWasActive=false;broadcastAvAppliedSamples.store(-1,std::memory_order_relaxed);
  }
  if(broadcastActive){if(!broadcastMeterActive||resetBroadcastMeters.exchange(false)){broadcastLoudness.reset(rate.load());broadcastLimiter.heldPostPeak=0.f;broadcastMeterActive=true;}broadcastLeftPeak=FloatVectorOperations::findMaximum(broadcastL,n);broadcastRightPeak=FloatVectorOperations::findMaximum(broadcastR,n);broadcastLeftPeak=std::max(broadcastLeftPeak.load(),-FloatVectorOperations::findMinimum(broadcastL,n));broadcastRightPeak=std::max(broadcastRightPeak.load(),-FloatVectorOperations::findMinimum(broadcastR,n));broadcastLoudness.process(broadcastL,broadcastR,n);broadcastShortLufs=broadcastLoudness.getShortTerm();broadcastMomentaryLufs=broadcastLoudness.getMomentary();broadcastIntegratedLufs=broadcastLoudness.getIntegrated();broadcastLimiter.measureOutput(broadcastL,broadcastR,n);broadcastTruePeakEstimate=broadcastLimiter.heldPostPeak;}
 }
 // Adds the live instrument's output as virtual inputs (LiveInstrument::inputIndex, +1)
 // when one is loaded; hardware-only paths (recorders) still see the device inputs.
 void audioDeviceIOCallbackWithContext(const float* const* in,int ni,float* const* out,int no,int n,const AudioIODeviceCallbackContext& context) override {
  pulse::CallbackDeadline::Scope callbackTiming(callbackDeadline,n,rate.load());
  pulse::prof::Scope stageScope(stageProfile,n,rate.load());   /* P3A-10: per-stage profile (off unless enabled) */
  if(!acquireGateForBlock(n)){if(out)for(int c=0;c<no;++c)if(out[c])FloatVectorOperations::clear(out[c],n);gatedBlocks.fetch_add(1,std::memory_order_relaxed);return;}   /* P1-AUD-06: a structural edit is still being applied by the editor; one silent block, nothing read */
  struct GateScope{std::atomic<bool>& g;~GateScope(){g.store(false,std::memory_order_release);}} gateScope{callbackGate};
  deviceIn=in;deviceInputs=ni; // packed, as delivered: the multitrack recorder writes every enabled input in order
  // Expand to physical order so routes keep their hardware channel whatever else is enabled.
  if(!inputMap.identity&&ni==inputMap.active&&(int)physicalIn.size()>=inputMap.span){for(int p=0;p<inputMap.span;++p){const int c=inputMap.compactOf[(size_t)p];physicalIn[(size_t)p]=in&&c>=0?in[c]:nullptr;}in=physicalIn.data();ni=inputMap.span;}
  if(out&&!outputMap.identity&&no==outputMap.active&&(int)physicalOut.size()>=outputMap.span){for(int p=0;p<outputMap.span;++p){const int c=outputMap.compactOf[(size_t)p];physicalOut[(size_t)p]=c>=0?out[c]:nullptr;}out=physicalOut.data();no=outputMap.span;}
  hardwareIn=in;hardwareInputs=ni;
  if(ni>pulse::src::hardwareLimit)ni=pulse::src::hardwareLimit;   /* P3A-01: routes address hardware 0..hardwareLimit-1 only; instruments live above, never shared */
  // Exclusive calibration uses physical pointers before logical output substitution.
  // No mixer, cue, insert, recorder or send can relay the return to a listener.
  if(roundTrip.busy()||loopMeasure.busy()){
   runPendingBlockOp();
   if(out)for(int i=0;i<no;++i)if(out[i])FloatVectorOperations::clear(out[i],n);
   auto& probe=roundTrip.busy()?roundTrip:loopMeasure;
   const bool stale=(&probe==&roundTrip?measuredEpoch:insertEpoch)!=deviceEpoch.load();
   probe.process(in,ni,out,no,n,stale||measurementConflict(probe.sendChannel()));
   return;
  }
  iemPhysical=std::min(no,pulse::io::physicalOutputLimit);   /* Phase 2: monitor mixes write physical channels only */
  out=bindLogicalOutputs(out,no,n);
  beginMonitorMixes(out,no,n);
  struct LogicalScope{Engine& e;int n;~LogicalScope(){e.finishLogicalOutputs(n);}} logicalScope{*this,n};
  // One budget for the whole callback: crash-safe effects and a crash-safe live instrument
  // share it, so several slow helpers can never add up past the device deadline.
  // P3A-12: helpers get what the rest of this callback leaves (recent peak of the callback's own work), not a fixed 70 %.
  const double period=n/std::max(1.0,rate.load());
  pulse::sandbox::CallbackBudget sandboxBudget(n,rate.load(),callbackTiming.started,ownWorkReserve.fraction(period));
  struct OwnWork{Engine& e;std::chrono::steady_clock::time_point t0;std::int64_t wait0;double period;
   ~OwnWork(){const double own=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count()-1e-9*(double)(pulse::prof::sandboxWaitNs()-wait0);
    e.ownWorkReserve.observe(own,period);}} ownWork{*this,callbackTiming.started,pulse::prof::sandboxWaitNs(),period};
  pulse::prof::mark(pulse::prof::prelude);
  if(!anyInstrumentLoaded()||n>pulse::LiveInstrument::maxBlock){   /* P3A-01: no longer dropped when the device has more than 256 inputs */processDevice(in,ni,out,no,n,context);renderMonitorMixes(in,ni,out,n);pulse::prof::mark(pulse::prof::monitors);return;}
  const bool playing=transport.isPlaying();const double position=transport.getCurrentPosition();const bool hold=transportMayHold(n);
  for(int i=0;i<ni;++i)extendedInputs[(size_t)i]=in?in[i]:nullptr;
  if(ni<extendedFilled)std::fill(extendedInputs.begin()+ni,extendedInputs.begin()+extendedFilled,nullptr);extendedFilled=ni;   /* gaps up to the instruments stay null (cleared once) */
  for(int k=0;k<pulse::instrumentSlots;++k){auto& slot=*instruments[(size_t)k];const auto at=(size_t)pulse::LiveInstrument::inputFor(k);
   if(!slot.loaded()){extendedInputs[at]=extendedInputs[at+1]=nullptr;continue;}
   slot.render(n,playing,position,hold);extendedInputs[at]=slot.leftChannel();extendedInputs[at+1]=slot.rightChannel();}
  pulse::prof::mark(pulse::prof::instruments);
  processDevice(extendedInputs.data(),pulse::LiveInstrument::inputIndex+pulse::LiveInstrument::virtualInputs,out,no,n,context);
  renderMonitorMixes(extendedInputs.data(),pulse::LiveInstrument::inputIndex+pulse::LiveInstrument::virtualInputs,out,n);
  pulse::prof::mark(pulse::prof::monitors);
 }
 std::array<const float*,pulse::src::resolvedInputs> extendedInputs{};int extendedFilled=pulse::src::hardwareLimit;   /* P3A-01: resolved input table indexed by packed SourceId */const float* const* hardwareIn=nullptr;int hardwareInputs=0;
 void processDevice(const float* const* in,int ni,float* const* out,int no,int n,const AudioIODeviceCallbackContext&){
  ScopedNoDenormals noDenormals;runPendingBlockOp();AudioPoolScope poolScope(*this);   // Broadcast-only channels: one published view per block

  if(n<=0)return;if(deviceFault.load()){if(out)for(int c=0;c<no;++c)if(out[c])FloatVectorOperations::clear(out[c],n);return;}multitrack.push(deviceIn,deviceInputs,n);trackRecorder.push(hardwareIn,hardwareInputs,n);measureInputs(in,ni,n);if(!out)return;
  for(int c=0;c<no;++c) if(out[c]) FloatVectorOperations::clear(out[c],n);
  deviceIo.in=hardwareIn;deviceIo.ni=hardwareInputs;deviceIo.out=out;deviceIo.no=no;deviceIo.live=enabled.load(std::memory_order_relaxed);
  int mPair=masterPair.load();if(mPair<0)mPair=mainBoundPair; // No output: mixed into an internal pair, never a physical one
  // Phase 1 corrective: the Broadcast Master has its own pair (physical, or internal with No output). It needs no feed
  // switch and no arming; it processes whenever the engine runs. It never shares a pair with Main.
  const int assignedBroadcast=broadcastPair.load();int bPair=assignedBroadcast<0?broadcastBoundPair:assignedBroadcast;
  const bool broadcastPairOk=bPair>=0&&bPair!=mPair&&pulse::outputPairAvailable(out,no,bPair);
  {const int bState=logicalState[(size_t)broadcastLogicalIndex].load(std::memory_order_relaxed);   // pairNone: outputs not bound (raw driver buffers, already checked above)
  broadcastAvailable=assignedBroadcast>=0&&broadcastPairOk&&(bState==pairNone||bState>pairInternal);}   // must reach a physical channel; an assigned pair that is switched off or not on the device processes internally and is reported unavailable
  blockBroadcastPair=broadcastPairOk?bPair:-1;
  std::array<int,pulse::auxMixCount> pair{};std::array<bool,pulse::auxMixCount> auxActive{};
  for(int a=0;a<pulse::auxMixCount;++a){pair[a]=auxPair[a].load();bool available=pair[a]!=mPair&&pair[a]!=blockBroadcastPair&&pulse::outputPairAvailable(out,no,pair[a]);for(int j=0;j<a;++j)if(pair[j]==pair[a])available=false;auxAvailable[a]=available;auxActive[a]=available&&enabled.load();auxPeak[a]=0;}
  bool broadcastActive=broadcastPairOk&&enabled.load()&&n<=broadcastBuses[0].getNumSamples();if(!broadcastActive)broadcastOutputPeak=0.f;bool anyBroadcastSolo=false,anyBroadcastBusSolo=false;std::array<float,B> broadcastGains{};for(int i=0;i<audioBroadcastCount();++i){const auto& sb=audioBroadcast(i);anyBroadcastSolo|=sb.broadcastSolo.load()&&sb.broadcastPresent.load(std::memory_order_relaxed);}for(auto& b:broadcastBusSolo)anyBroadcastBusSolo|=b.load();for(int b=0;b<B;++b){broadcastBusL[b]=0;broadcastBusR[b]=0;broadcastGains[b]=broadcastBusMute[b].load()||(anyBroadcastBusSolo&&!broadcastBusSolo[b].load())?0.f:broadcastBusGain[b].load()*broadcastBusAiGain[b].load(std::memory_order_relaxed);if(broadcastActive)broadcastBuses[b].clear(0,n);}
  if(!broadcastActive){if(broadcastEq.active)broadcastEq.reset();if(broadcastDynamicsWasActive){broadcastDynamics.reset();broadcastDynamics.clearDelay();broadcastDynamicsLowReductionDb=0.f;broadcastDynamicsGlueReductionDb=0.f;broadcastDynamicsWasActive=false;}if(broadcastLimiterWasActive){broadcastLimiter.reset();broadcastLimiterWasActive=false;}broadcastLimiterReductionDb=0.f;broadcastLeftPeak=0;broadcastRightPeak=0;broadcastShortLufs=-100;broadcastIntegratedLufs=-100;broadcastTruePeakEstimate=0;broadcastMeterActive=false;}
  float* broadcastL=broadcastActive?out[2*bPair]:nullptr;
  float* broadcastR=broadcastActive?out[2*bPair+1]:nullptr;
  unsigned routed=playback.getNumChannels()>=2*(B+1)?arrangementMask.load():0;bool pdc=compensated.load();const int timelineLatency=pdc?(int)std::lround(timelineFxDelay.load(std::memory_order_relaxed)*rate.load()/pulse::timelineRate):0;std::array<int,B> busTarget=busTargets();if(pulse::routing::breakCycles(busTarget)>0)brokenBusCycles.fetch_add(1,std::memory_order_relaxed);std::array<int,B> busSequence{};pulse::routing::busOrder(busTarget,busSequence);
  // Main's latency plan is impossible: Main stays silent, but Broadcast is independent and keeps running (below).
  bool mainAlignmentFailed=false;
  if(pulse::outputPairAvailable(out,no,mPair)&&n<=playback.getNumSamples()){
   if(pdc&&!calculateAlignment(ni,in,routed,timelineLatency,&busTarget)){alignmentFault=true;alignmentSamples=0;mainAlignmentFailed=true;}else alignmentFault=false;}
  if(mainAlignmentFailed||!pulse::outputPairAvailable(out,no,mPair)||n>playback.getNumSamples()){
   peak=0;rms=0;masterLeft=0;masterRight=0;
   bool explicitSolo=false;
   for(int i=0;i<audioBroadcastCount();++i){const auto& channel=audioBroadcast(i);explicitSolo|=channel.broadcastSource.load()>=0&&channel.broadcastSolo.load()&&channel.broadcastPresent.load(std::memory_order_relaxed);}
   renderDirectBroadcast(in,ni,broadcastL,broadcastR,n,broadcastActive,explicitSolo,broadcastGains,false);
   renderPflFallback(in,ni,n);
   if(broadcastActive)applyBroadcastMaster(broadcastL,broadcastR,n);
   finishBroadcastOutput(broadcastL,broadcastR,n,broadcastActive,broadcastActive);
   renderBroadcastCopies(out,no,n,mPair,bPair,pair,broadcastActive);
   renderDestinations(out,no,n,bPair,broadcastActive);
   for(auto& d:busDirect){d.active=false;d.available=false;d.peakL=0.f;d.peakR=0.f;}
   renderMonitor(in,ni,out,no,n,mPair,pair,broadcastActive);
   return;
  }
  float* mixOut[]={out[2*mPair],out[2*mPair+1]};
  sends.begin(n);std::array<bool,B> used{}; bool solo=false; for(auto& c:ch) solo|=c.solo.load();
  const bool clickActive=playbackClick.load()&&transport.isPlaying();const double clickStart=clickActive?transport.getCurrentPosition():0.0;playback.clear();
  // Phase 4A: the arrangement renders before the channels, so linked tracks can play through their Main strips.
  // Quantized cues: split the block at the boundary sample, jump there if asked.
  // Phase 8 cycle: an outer cue jumps from the cycle end to its start; with no cycle armed it renders the whole
  // block through the quantized-cue path exactly as before.
  {auto seek=[this](double seconds){transport.setPosition(jlimit(0.0,transport.getLengthInSeconds(),seconds));};
   auto part=[this,&seek](int offset,int count){pulse::launch::renderWithCue(launchCue,transport.isPlaying(),transport.getCurrentPosition(),rate.load(),count,
    [this,offset](int o,int c){AudioSourceChannelInfo section(&playback,offset+o,c);transport.getNextAudioBlock(section);},seek);};
   pulse::launch::renderWithCue(cycleCue,transport.isPlaying(),transport.getCurrentPosition(),rate.load(),n,part,seek);}
  const bool lanesPlaying=transport.isPlaying();std::uint32_t laneBuses=0;   // buses fed by a channel playing its lane (LIVE off: their inserts still run)
  for(int c=0;c<channelCount();++c){auto& s=ch[c]; float p=0, post=0,pl=0,pr=0; int group=pdc?channelGroup[c]:std::clamp(s.bus.load(),0,B-1);const float* xin=nullptr;const float* xr=nullptr;int rs=-1;bool laneOn=false; if(channelInput(c,s,in,ni,n,lanesPlaying,xin,xr,rs,laneOn)) {if(laneOn)laneBuses|=1u<<std::clamp(s.bus.load(),0,B-1);const bool bcPresent=s.broadcastPresent.load(std::memory_order_acquire);const bool followBroadcast=broadcastActive&&s.broadcastSource.load()==-2&&(bcPresent||s.broadcastSmooth>1.0e-6f);if(skipSilentChannel(s,c,xin,xr,n,solo,pdc,followBroadcast,laneOn))continue;if(!used[group]){buses[group].clear(0,n);used[group]=true;}auto* bl=buses[group].getWritePointer(0);auto* br=buses[group].getWritePointer(1);auto* x=xin;bool stereo=rs>=0;const int keyInput=s.keySource.load(std::memory_order_relaxed);const float* key=keyInput>=0&&keyInput<ni?in[keyInput]:nullptr;if(keyInput>=0&&!key&&n<=pulse::LiveInstrument::maxBlock)key=silentKey();const bool mainCue=cueTarget.load(std::memory_order_relaxed)==cueMainChannelBase+c&&n<=cueBuffer.getNumSamples(),mainAfl=cueAfl.load(std::memory_order_relaxed);float* mcL=mainCue?cueBuffer.getWritePointer(0):nullptr;float* mcR=mainCue?cueBuffer.getWritePointer(1):nullptr;if(mainCue)cueWritten=true;if(analyzeMix.load(std::memory_order_relaxed)||aiAnalysis.load(std::memory_order_relaxed))channelCapture.push(c,x,xr,n);for(int i=0;i<n;++i){p=std::max(p,std::abs(x[i]));if(xr)p=std::max(p,std::abs(xr[i]));} {int dca=s.dca.load();float dg=dca>=0&&dca<dcaCount?(dcaMute[dca].load()?0.f:dcaGain[dca].load()):1.f;float g=((enabled||laneOn) && !s.mute && !s.removing.load(std::memory_order_relaxed) && (!solo || s.solo))?s.gain.load()*dg*s.aiGain.load(std::memory_order_relaxed):0.f, a=s.pan;float trim=pulse::dbGain(std::clamp(s.trimDb.load(),-24.f,24.f))*(s.polarity.load()?-1.f:1.f); float l=std::sqrt((1-a)*0.5f),r=std::sqrt((1+a)*0.5f); float hp=pulse::coefficient(s.hp.load(),rate), th=pulse::dbGain(s.threshold), ratio=s.ratio, attack=1.f-std::exp(-1000.f/(std::clamp(s.compAttack.load(),.1f,100.f)*(float)rate.load())), release=1.f-std::exp(-1000.f/(std::clamp(s.compRelease.load(),10.f,1000.f)*(float)rate.load())), smooth=pulse::coefficient(100,rate); bool insertActive=(g>0.f&&channelInserts[c].active(pdc))||(pdc&&channelDelay[c]>0);if(!insertActive&&pdc)channelInserts[c].clearAlignment();auto* il=insertActive?pluginBuffer.getWritePointer(0):nullptr;auto* ir=insertActive?pluginBuffer.getWritePointer(1):nullptr;auto& bcBus=broadcastBuses[std::clamp(s.broadcastBus.load(),0,B-1)];float* bcL=followBroadcast?bcBus.getWritePointer(0):nullptr;float* bcR=followBroadcast?bcBus.getWritePointer(1):nullptr;float broadcastTarget=followBroadcast&&bcPresent&&!s.broadcastMute.load()&&(!anyBroadcastSolo||s.broadcastSolo.load())?std::clamp(s.broadcastGain.load(),0.f,1.5f)*std::clamp(s.aiBroadcastGain.load(std::memory_order_relaxed),0.f,4.f):0.f;float broadcastPan=std::clamp(s.broadcastPan.load(),-1.f,1.f);float broadcastP=0.f,bcPeakL=0.f,bcPeakR=0.f;if(!followBroadcast)s.broadcastSmooth=0.f;auto tone=s.toneSettings();s.toneLeft.prepare(tone,rate.load());if(stereo)s.toneRight.prepare(tone,rate.load());float* iemL=monitorChannelFeeds(s)?iemTap.getWritePointer(0):nullptr;float* iemR=iemL&&stereo?iemTap.getWritePointer(1):nullptr;for(int i=0;i<n;++i){float y=s.dsp.process(s.toneLeft.process(x[i]*trim),g,hp,th,ratio,attack,release,smooth,pulse::routing::keyLevel(key,i));if(iemL)iemL[i]=s.dsp.lastPreGain;if(followBroadcast)s.broadcastSmooth+=smooth*(broadcastTarget-s.broadcastSmooth);post=std::max(post,std::abs(y));if(stereo){float yr=s.rightDsp.process(s.toneRight.process(xr?xr[i]*trim:0.f),g,hp,th,ratio,attack,release,smooth,pulse::routing::keyLevel(key,i));if(iemR)iemR[i]=s.rightDsp.lastPreGain;post=std::max(post,std::abs(yr));if(followBroadcast){float lb=s.dsp.lastPreGain*s.broadcastSmooth*std::min(1.f,1.f-broadcastPan),rb=s.rightDsp.lastPreGain*s.broadcastSmooth*std::min(1.f,1.f+broadcastPan);bcL[i]+=lb;bcR[i]+=rb;if(cueTarget.load(std::memory_order_relaxed)==c&&i<cueBuffer.getNumSamples()){const bool after=cueAfl.load(std::memory_order_relaxed);cueBuffer.setSample(0,i,after?lb:s.dsp.lastPreGain);cueBuffer.setSample(1,i,after?rb:s.rightDsp.lastPreGain);cueWritten=true;}bcPeakL=std::max(bcPeakL,std::abs(lb));bcPeakR=std::max(bcPeakR,std::abs(rb));broadcastP=std::max(broadcastP,std::max(std::abs(lb),std::abs(rb)));}float left=y*std::min(1.f,1-a),right=yr*std::min(1.f,1+a);if(mainCue){mcL[i]=mainAfl?left:s.dsp.lastPreGain;mcR[i]=mainAfl?right:s.rightDsp.lastPreGain;}if(insertActive){il[i]=left;ir[i]=right;}else{bl[i]+=left;br[i]+=right;pl=std::max(pl,std::abs(left));pr=std::max(pr,std::abs(right));}}else{if(followBroadcast){float v=s.dsp.lastPreGain*s.broadcastSmooth;float lb=v*std::sqrt((1.f-broadcastPan)*.5f),rb=v*std::sqrt((1.f+broadcastPan)*.5f);bcL[i]+=lb;bcR[i]+=rb;if(cueTarget.load(std::memory_order_relaxed)==c&&i<cueBuffer.getNumSamples()){const bool after=cueAfl.load(std::memory_order_relaxed);cueBuffer.setSample(0,i,after?lb:s.dsp.lastPreGain);cueBuffer.setSample(1,i,after?rb:s.dsp.lastPreGain);cueWritten=true;}bcPeakL=std::max(bcPeakL,std::abs(lb));bcPeakR=std::max(bcPeakR,std::abs(rb));broadcastP=std::max(broadcastP,std::max(std::abs(lb),std::abs(rb)));}if(mainCue){mcL[i]=mainAfl?y*l:s.dsp.lastPreGain;mcR[i]=mainAfl?y*r:s.dsp.lastPreGain;}if(insertActive){il[i]=y*l;ir[i]=y*r;}else{bl[i]+=y*l;br[i]+=y*r;pl=std::max(pl,std::abs(y*l));pr=std::max(pr,std::abs(y*r));}}}if(insertActive){if(g>0.f)channelInserts[c].process(il,ir,n,pluginMidi,pdc,in,ni);if(pdc){if(g>0.f)channelInserts[c].align(il,ir,n,std::max(0,channelDelay[c]));else{channelInserts[c].clearAlignment();FloatVectorOperations::clear(il,n);FloatVectorOperations::clear(ir,n);}}if(mainCue&&mainAfl){FloatVectorOperations::copy(mcL,il,n);FloatVectorOperations::copy(mcR,ir,n);}post=0;for(int i=0;i<n;++i){post=std::max(post,std::max(std::abs(il[i]),std::abs(ir[i])));bl[i]+=il[i];br[i]+=ir[i];pl=std::max(pl,std::abs(il[i]));pr=std::max(pr,std::abs(ir[i]));}}if(iemL)mixMonitorChannel(s,iemL,iemR,iemR!=nullptr,g,n);s.broadcastPeak=broadcastP;s.broadcastPostL=bcPeakL;s.broadcastPostR=bcPeakR;}}else {skipSilentChannel(s,c,nullptr,nullptr,n,solo,pdc,broadcastActive&&s.broadcastSource.load()==-2);} s.peak=p;s.postPeak=post;s.postL=pl;s.postR=pr;}
  pulse::prof::mark(pulse::prof::channels);   /* P3A-10 */
  if(laneBuses)for(int b=0;b<B;++b)if(laneBuses&(1u<<b))for(int x=busTarget[(size_t)b],step=0;x>=0&&x<B&&step<=B;x=busTarget[(size_t)x],++step)laneBuses|=1u<<x;
  for(int b=0;b<B;++b)if(routed&(1u<<b)){auto* l=playback.getWritePointer(2*(b+1));auto* r=playback.getWritePointer(2*(b+1)+1);if(pdc){int delay=arrangementDelay[b];if(arrangementLast[b]!=delay){arrangementAlign[b].configure(delay);arrangementLast[b]=delay;}arrangementAlign[b].process(l,r,n);}if(!used[b]){buses[b].clear(0,n);used[b]=true;}buses[b].addFrom(0,0,l,n);buses[b].addFrom(1,0,r,n);}
  bool anyBusSolo=false;for(auto& s:busSolo)anyBusSolo|=s.load();
  // Phase 4: solo follows the bus graph. A bus plays under solo when it, a bus it feeds, or a bus feeding it is soloed.
  std::array<bool,B> busSoloed{};
  if(anyBusSolo)for(int b=0;b<B;++b){if(!busSolo[b].load())continue;
   for(int x=b,step=0;x>=0&&x<B&&step<=B;x=busTarget[(size_t)x],++step)busSoloed[(size_t)x]=true;
   for(int f=0;f<B;++f)for(int x=f,step=0;x>=0&&x<B&&step<=B;x=busTarget[(size_t)x],++step)if(x==b){busSoloed[(size_t)f]=true;break;}}
  // Bus direct outputs: an assigned, enabled output that no other destination uses this block (Phase 1: no arming).
  // They yield to Main, the Broadcast Master, every AUX and Broadcast destination and the Control Room.
  std::array<int,B> directFirst{};std::array<bool,B> directMono{};
  for(int b=0;b<B;++b){auto& d=busDirect[(size_t)b];const int f=d.first.load(std::memory_order_relaxed);const bool mono=d.mono.load(std::memory_order_relaxed);directFirst[(size_t)b]=-1;directMono[(size_t)b]=mono;
   bool ok=f>=0&&f+(mono?0:1)<no&&out[f]&&(mono||out[f+1]);
   for(int k=0;ok&&k<(mono?1:2);++k){const int p=(f+k)/2;if(p==mPair||p==blockBroadcastPair||controlRoomUses(p))ok=false;for(int a=0;a<pulse::auxMixCount;++a)if(pair[(size_t)a]==p)ok=false;for(auto& c:broadcastCopyPair)if(c.load(std::memory_order_relaxed)==p)ok=false;for(int o=0;o<b;++o)if(directCovers(o,f+k))ok=false;for(int m=0;m<pulse::iem::maxMixes;++m)if(iemActive[(size_t)m]&&iemTarget[(size_t)m].covers(f+k))ok=false;}
   d.available=ok;const bool active=ok&&enabled.load();d.active=active;if(active)directFirst[(size_t)b]=f;else{d.peakL=0.f;d.peakR=0.f;}}
  for(int step=0;step<B;++step){const int b=busSequence[(size_t)step];   // sources before the buses they feed
   if(!used[b]){busPeak[b]=0;busLeft[b]=0;busRight[b]=0;busDirect[(size_t)b].peakL=0.f;busDirect[(size_t)b].peakR=0.f;if(pdc)busInserts[b].clearAlignment();continue;}
   bool busActive=enabled.load()||(routed&(1u<<b))||(laneBuses&(1u<<b));if(busActive)busInserts[b].process(buses[b].getWritePointer(0),buses[b].getWritePointer(1),n,pluginMidi,pdc,in,ni,pdc?busArrival[(size_t)b]:0);
   if(pdc){if(busActive)busInserts[b].align(buses[b].getWritePointer(0),buses[b].getWritePointer(1),n,busDelay[b]);else{busInserts[b].clearAlignment();buses[b].clear(0,n);}}
   const bool busCue=cueTarget.load(std::memory_order_relaxed)==cueMainBusBase+b&&n<=cueBuffer.getNumSamples(),busAfl=busCue&&cueAfl.load(std::memory_order_relaxed);if(busCue&&!busAfl){cueBuffer.copyFrom(0,0,buses[b],0,0,n);cueBuffer.copyFrom(1,0,buses[b],1,0,n);cueWritten=true;}   /* Control Room PFL: bus after inserts, before fader */
   float g=busMute[b].load()||(anyBusSolo&&!busSoloed[(size_t)b])?0.f:busGain[b].load()*busAiGain[b].load(std::memory_order_relaxed),p=0;float pan=std::clamp(busPan[b].load(),-1.f,1.f);
   const float preGain=busMute[b].load()?0.f:1.f;   // pre-fader sends: after the mute, before the fader
   std::array<float,pulse::auxMixCount> send{};for(int a=0;a<pulse::auxMixCount;++a)if(auxActive[a])send[a]=getAuxSend(b,a);
   const int t=busTarget[(size_t)b];float* dest[2]={nullptr,nullptr};
   if(t==pulse::routing::toMain){dest[0]=mixOut[0];dest[1]=mixOut[1];}
   else if(t>=0&&t<B){if(!used[t]){buses[t].clear(0,n);used[t]=true;}dest[0]=buses[t].getWritePointer(0);dest[1]=buses[t].getWritePointer(1);}
   const int df=directFirst[(size_t)b];const bool dm=directMono[(size_t)b];
   // Phase 6: AUX / FX sends of a subgroup (or a send-only bus) wait until the Main reference time.
   const float* sendSrc[2]={buses[b].getReadPointer(0),buses[b].getReadPointer(1)};
   if(pdc&&(busSendDelay[(size_t)b]>0||busSendLast[(size_t)b]>0)){
    if(n<=sendScratch.getNumSamples()){for(int k=0;k<2;++k)FloatVectorOperations::copy(sendScratch.getWritePointer(k),buses[b].getReadPointer(k),n);
     if(alignStage(busSendAlign[(size_t)b],busSendLast[(size_t)b],busSendDelay[(size_t)b],sendScratch.getWritePointer(0),sendScratch.getWritePointer(1),n)){sendSrc[0]=sendScratch.getReadPointer(0);sendSrc[1]=sendScratch.getReadPointer(1);}
     else sendAlignFault.store(true,std::memory_order_relaxed);}
    else sendAlignFault.store(true,std::memory_order_relaxed);}
   for(int k=0;k<2;++k){float kg=g*std::min(1.f,1.f+(k?pan:-pan)),kp=0;auto* x=buses[b].getReadPointer(k);float* direct=df>=0?out[dm?df:df+k]:nullptr;const float directScale=dm?.5f:1.f;
    for(int i=0;i<n;++i){float y=pulse::outputMixSample(x[i],kg);kp=std::max(kp,std::abs(y));if(dest[k])dest[k][i]+=y;if(direct)direct[i]+=y*directScale;}
    p=std::max(p,kp);if(busAfl){auto* cw=cueBuffer.getWritePointer(k);for(int i=0;i<n;++i)cw[i]=pulse::outputMixSample(x[i],kg);cueWritten=true;}if(k)busRight[b]=kp;else busLeft[b]=kp;
    sends.send(b,k,sendSrc[k],fxSendPre[(size_t)b].load(std::memory_order_relaxed)?preGain:kg,n);
    for(int a=0;a<pulse::auxMixCount;++a)if(send[a]>0.f)FloatVectorOperations::addWithMultiply(out[2*pair[a]+k],sendSrc[k],(auxSendPre[(size_t)(b*pulse::auxMixCount+a)].load(std::memory_order_relaxed)?preGain:kg)*send[a],n);}
   busPeak[b]=p;
   if(df>=0)for(int k=0;k<(dm?1:2);++k){float* o=out[df+k];float q=0.f;for(int i=0;i<n;++i){o[i]=pulse::safeOutputSample(o[i]);q=std::max(q,std::abs(o[i]));}if(k)busDirect[(size_t)b].peakR=q;else{busDirect[(size_t)b].peakL=q;if(dm)busDirect[(size_t)b].peakR=q;}}}
  renderDirectBroadcast(in,ni,broadcastL,broadcastR,n,broadcastActive,anyBroadcastSolo,broadcastGains,true);
  renderPflFallback(in,ni,n);
  for(int a=0;a<pulse::auxMixCount;++a)
   if(auxActive[a])applyAuxLevel(out[2*pair[a]],out[2*pair[a]+1],a,n);
  if(broadcastActive)applyBroadcastMaster(broadcastL,broadcastR,n);
  finishBroadcastOutput(broadcastL,broadcastR,n,broadcastActive,broadcastActive);
  renderBroadcastCopies(out,no,n,mPair,bPair,pair,broadcastActive);
  renderDestinations(out,no,n,bPair,broadcastActive);
  const int sendBase=routed?2*(B+1):2;
  if(pdc&&playback.getNumChannels()>=sendBase+4){
   const int delay=alignmentSamples.load()-timelineLatency;
   if(trackSendDelay!=delay){
    for(auto& send:trackSendAlignment)send.configure(delay);
    trackSendDelay=delay;
   }
   for(int send=0;send<2;++send)
    trackSendAlignment[send].process(playback.getWritePointer(sendBase+send*2),playback.getWritePointer(sendBase+send*2+1),n);
  }
  sends.addTrackSends(playback,sendBase,n);
  sends.render(mixOut[0],mixOut[1],n);
  if(clickActive){const double sr=rate.load();{pulse::launch::TempoMap m;if(tempoShared.read(m))clickTempo=m;}clickTempo.bpm=std::clamp(projectBpm.load(),40,240);clickTempo.beatsPerBar=std::clamp(projectBeats.load(),2,7);
   /* follows the tempo map; with no changes this is the original constant-tempo click */
   if(sr>0){int k=clickTempo.segmentAt(clickStart);auto seg=clickTempo.segment(k);double nextStart=k+1<clickTempo.segments()?clickTempo.segment(k+1).start:1e300;
    for(int i=0;i<n;++i){double t=clickStart+i/sr;if(t>=nextStart){++k;seg=clickTempo.segment(k);nextStart=k+1<clickTempo.segments()?clickTempo.segment(k+1).start:1e300;}
     const double beatLength=60.0/seg.bpm,rel=t-seg.start;auto beatIndex=(int64)std::floor(rel/beatLength);double phase=rel-beatIndex*beatLength;if(phase>=0&&phase<.016){float tick=(float)(.045*(1.0-phase/.016)*std::sin(6.283185307179586*(beatIndex%std::max(1,seg.beats)==0?1500.0:1000.0)*phase));mixOut[0][i]+=tick;mixOut[1][i]+=tick;}}}}
  if(pdc){int delay=alignmentSamples.load()-timelineLatency;if(delay!=playbackDelay){playbackAlignment.configure(delay);playbackDelay=delay;}playbackAlignment.process(playback.getWritePointer(0),playback.getWritePointer(1),n);}
  for(int c=0;c<2;++c)FloatVectorOperations::add(mixOut[c],playback.getReadPointer(c),n);if(monitorSource.load(std::memory_order_relaxed)==monitorMainPre&&n<=mainPre.getNumSamples()){mainPre.copyFrom(0,0,mixOut[0],n);mainPre.copyFrom(1,0,mixOut[1],n);mainPreTapped=true;}   /* Control Room: Main before master inserts, fader and limiter */
  masterInserts.process(mixOut[0],mixOut[1],n,pluginMidi,pdc);float p=0;double squares=0;const bool muteMaster=masterMute.load();float masterGain=muteMaster?0.f:master.load();for(int c=0;c<2;++c)FloatVectorOperations::multiply(mixOut[c],masterGain,n);
  limiter.process(mixOut[0],mixOut[1],n,rate.load(),limiterCeiling.load(),limiterRelease.load(),limiterEnabled.load());limiterReduction=limiter.reduction;
  for(int c=0;c<2;++c){float cp=0;for(int i=0;i<n;++i){if(muteMaster)mixOut[c][i]=0.f;p=std::max(p,std::abs(mixOut[c][i]));mixOut[c][i]=pulse::safeOutputSample(mixOut[c][i]);cp=std::max(cp,std::abs(mixOut[c][i]));squares+=mixOut[c][i]*mixOut[c][i];}if(c)masterRight=cp;else masterLeft=cp;}peak=p;
  if(resetLoudness.exchange(false))loudness.reset(rate.load());loudness.process(mixOut[0],mixOut[1],n);momentaryLufs=loudness.getMomentary();shortLufs=loudness.getShortTerm();integratedLufs=loudness.getIntegrated();estimatedTruePeak=loudness.getHeldPeak();rms=n>0?(float)std::sqrt(squares/(2.0*n)):0.f;if(p>1.f)++clippedBlocks;
  masterSpectrum.push(mixOut[0],mixOut[1],n,rate.load(std::memory_order_relaxed));
  {const ScopedTryLock lock(recordLock); if(lock.isLocked() && writer && !writer->write(mixOut,n)) ++missedWrites;}
  renderMonitor(in,ni,out,no,n,mPair,pair,broadcastActive,mixOut[0],mixOut[1]);   // last: every other output is final
  pulse::prof::mark(pulse::prof::mix);   /* P3A-10 */
 }
 // Phase 12: no global LIVE mode. Edits are refused only while a recording or arrangement playback is running.
 bool canEditInserts(){return canEditStructure();}
 // Phase 1 corrective: "on air" is a fact, not a mode. The Broadcast Master plays on a physical output with the engine
 // running. Latency mode changes use a controlled restart and are refused only during recording and arrangement
 // playback; the Audio interface page warns before a device change interrupts a live Broadcast output.
 bool onAir()const{if(!enabled.load())return false;if(broadcastAvailable.load())return true;for(auto& c:broadcastCopyAvailable)if(c.load())return true;return false;}   /* Phase 1 audit (P1-AUD-03): a Broadcast copy on a physical output is on air too */
 bool canChangeLatencyMode(){return canEditStructure()&&!onAir();}   // on-air protection: a controlled restart would interrupt the transmitted programme
 // Phase 12: engine status replaces the old global LIVE indicator. Highest-priority state first;
 // level 0 neutral, 1 good, 2 attention (on air / recording / unavailable output), 3 fault.
 struct EngineStatus{juce::String text;int level=0;juce::StringArray all;};
 EngineStatus engineStatus(){
  EngineStatus st;const bool fault=deviceFault.load(),on=enabled.load();bool recording=false;{const ScopedLock lock(recordLock);recording=writer!=nullptr||multitrack.active()||trackRecorder.active();}
  const bool assigned=broadcastPair.load()>=0,active=on&&assigned&&broadcastAvailable.load()&&!broadcastMasterMute.load(),conflict=on&&assigned&&!broadcastAvailable.load();
  if(fault)st.all.add("Device Fault");
  st.all.add(on?"Audio Engine Connected":"Audio Engine Disconnected");
  if(recording)st.all.add("Recording");
  if(transport.isPlaying())st.all.add("Playing");
  if(active)st.all.add("Broadcast Output Active");else if(conflict)st.all.add("Broadcast Output Unavailable");else if(on)st.all.add(assigned?"Broadcast Master Muted":"Broadcast: No output (internal)");
  if(routingLock.load())st.all.add("Routing Locked");
  if(fault){st.text="Device Fault";st.level=3;}
  else if(!on){st.text="Audio Engine Disconnected";st.level=0;}
  else if(recording){st.text="Recording";st.level=2;}
  else if(active){st.text="Broadcast Output Active";st.level=2;}
  else if(conflict){st.text="Broadcast Output Unavailable";st.level=2;}
  else if(transport.isPlaying()){st.text="Playing";st.level=1;}
  else if(routingLock.load()){st.text="Routing Locked";st.level=1;}
  else{st.text="Audio Engine Connected";st.level=1;}
  return st;}
 // Offline session setup does not open or arm any physical device. Plugins
 // are re-prepared at the actual device rate/block in audioDeviceAboutToStart.
 struct PluginPreparation {double sampleRate=48000.0;int blockSize=256;bool connected=false;};
 PluginPreparation pluginPreparation()const{
  if(auto* d=devices.getCurrentAudioDevice();d&&d->isPlaying()&&d->getCurrentSampleRate()>0&&d->getCurrentBufferSizeSamples()>0)
   return {d->getCurrentSampleRate(),d->getCurrentBufferSizeSamples(),true};
  return {};
 }
 void attachTimeline(double cursor){
  if(!timeline||timeline->getTotalLength()<=0)return;
  timeline->enableTrackEffects(compensated.load(),&timelineFxDelay);
  timeline->enableChannelLanes();preparePlaybackLanes(timeline.get());   /* Phase 4A */
  setTransportSource(timeline.get(),pulse::timelineRate,timeline->playbackChannelCount());
  arrangementMask=timeline->busMask();
  transport.setPosition(jlimit(0.0,transport.getLengthInSeconds(),cursor));
 }
 struct SuspendTimeline {
  Engine& engine;
  double cursor;
  explicit SuspendTimeline(Engine& e):engine(e),cursor(e.transport.getCurrentPosition()){
   jassert(!e.transport.isPlaying()&&!e.clipLoop);
   e.setTransportSource(nullptr);
   e.arrangementMask=0;
   e.timelineFxDelay=0;
  }
  ~SuspendTimeline(){engine.attachTimeline(cursor);}
 };
 // Phase 12: inserts change while audio runs. The rack is taken out of the signal path (dry pass-through, latency held)
 // from the next block on, edited here, the changed effects are prepared at the running rate, and the rack goes back
 // in. Only that rack is affected; the callback is never detached and other channels stay sample-identical.
 template<class Operation> bool editInsertGraph(int rack,Operation&& operate){
  if(isTimelineRack(rack)){
   SuspendTimeline pause(*this);
   operate();
   return true;
  }
  auto& chain=rackAt(rack);
  std::array<const AudioPluginInstance*,pulse::insertsPerRack> before{};for(int i=0;i<pulse::insertsPerRack;++i)before[(size_t)i]=chain.slots[(size_t)i].plugin.get();
  chain.editLatency.store(std::max(0,chain.latency(true)));chain.editing.store(true,std::memory_order_seq_cst);
  if(!runAtBlockBoundary([]{})){chain.editing.store(false,std::memory_order_seq_cst);return false;}   // any block that was inside this rack has finished (P1-AUD-06: refused if one is stuck there)
  operate();
  if(const auto prep=pluginPreparation();prep.connected){
   for(int i=0;i<pulse::insertsPerRack;++i){auto& s=chain.slots[(size_t)i];if(s.plugin&&s.plugin.get()!=before[(size_t)i])try{s.plugin->prepareToPlay(prep.sampleRate,prep.blockSize);}catch(...){s.bypass=true;}}
   chain.prepareBuffers(prep.sampleRate,prep.blockSize);}
  else chain.prepareKeyAlignment();
  chain.editing.store(false,std::memory_order_seq_cst);
  return true;
 }
 bool reorderInsert(int rack,int from,int to){
  if(rack<0||rack>lastRackIndex()||from<0||from>=pulse::insertsPerRack
     ||to<0||to>=pulse::insertsPerRack||!canEditInserts()||(isTimelineRack(rack)&&clipLoop))return false;
  return editInsertGraph(rack,[&]{
   auto& chain=rackAt(rack);
   auto& slots=chain.slots;
   std::swap(slots[from].plugin,slots[to].plugin);
   const bool previous=slots[from].bypass.load();
   slots[from].bypass=slots[to].bypass.load();
   slots[to].bypass=previous;
   std::swap(slots[from].keyChannels,slots[to].keyChannels);
   const int key=slots[from].keySource.load();slots[from].keySource=slots[to].keySource.load();slots[to].keySource=key;
   chain.visibleSlots=std::max(chain.visibleSlots,to+1);
  });
 }
 // sandboxed: host the effect in a helper process (see PluginSandbox.h). Arrangement track racks use the
 // read-ahead wait policy (they render ahead of playback), live racks the real-time one.
 // holdIfDelaysFoh (P3A-11): the effect's latency is assessed before it is published; one that would delay FOH is
 // published bypassed (lastInsertHeld) so nothing is delayed until the operator accepts it.
 String changeInsertDescription(int rack,int slot,const PluginDescription* desc,bool sandboxed=false,bool holdIfDelaysFoh=false){
  if(rack<0||rack>lastRackIndex()||slot<0||slot>=pulse::insertsPerRack)return "Invalid insert slot";
  if(isTimelineRack(rack)&&clipLoop)return "Close the clip loop before changing track inserts.";
  if(!canEditInserts())return "Stop playback and recording and disable live inputs first.";
  const auto prep=isTimelineRack(rack)?PluginPreparation{pulse::timelineRate,512,false}:pluginPreparation();
  std::unique_ptr<AudioPluginInstance> instance;int keyChannels=0,measured=-1;lastInsertHeld=false;
  try{
  if(desc){
   if(desc->isInstrument)return "Virtual instruments are not yet supported.";
   if(pulse::pluginsafety::isQuarantined(*desc))return pulse::pluginsafety::quarantineMessage(*desc);
   String error;
   if(sandboxed){instance=pulse::sandbox::SandboxedPlugin::create(*desc,prep.sampleRate,prep.blockSize,error);}
   else{pulse::pluginsafety::LoadGuard guard(*desc);instance=pluginFormats.createPluginInstance(*desc,prep.sampleRate,prep.blockSize,error);}
   if(!instance)return error.isEmpty()?String("Plugin load failed"):error;
   keyChannels=pulse::configureInsertLayout(*instance,false);
   if(keyChannels<0||instance->getTotalNumOutputChannels()!=2)return "Only stereo 2-in/2-out effects are supported";
   if(keyChannels>0&&(sandboxed||rack>=rackCount()))return "This effect needs a sidechain input; sidechain effects run on mixer channel and bus inserts only.";
   instance->prepareToPlay(prep.sampleRate,prep.blockSize);int latency=instance->getLatencySamples();instance->releaseResources();measured=latency;latencyCache.remember(*desc,prep.sampleRate,prep.blockSize,latency);
   if(rack!=rackCount()){int other=0;auto& rackRef=rackAt(rack);for(int i=0;i<pulse::insertsPerRack;++i)if(i!=slot&&rackRef.slots[i].plugin){int l=rackRef.slots[i].plugin->getLatencySamples();if(l<0||l>pulse::maxRackLatency-other)return "Existing rack latency exceeds budget.";other+=l;}
   if(latency<0||latency>pulse::maxRackLatency-other)return "Effect chain latency exceeds the 4096-sample per-rack budget.";}
  }
  }catch(...){return "The effect reported an error while loading or preparing.";}
  if(!canEditInserts())return "Transport or live state changed. Stop audio first.";
  if(!editInsertGraph(rack,[&]{
   auto& chain=rackAt(rack);
   auto& target=chain.slots[slot];const bool held=holdIfDelaysFoh&&instance!=nullptr&&insertWouldDelayFoh(rack,measured);
   target.plugin=std::move(instance);target.bypass=held;target.fault=pulse::faultNone;target.keyChannels=std::max(0,keyChannels);target.keySource=-1;lastInsertHeld=held;
   chain.renderFailed=false;
   chain.visibleSlots=std::max(chain.visibleSlots,slot+1);
  }))return structuralEditError;
  return {};
 }
 String changeInsert(int rack,int slot,const File& file){
  if(file==File{})return changeInsertDescription(rack,slot,nullptr);
  if(!canEditInserts())return "Stop audio before scanning effects.";
  OwnedArray<PluginDescription> found;for(auto* format:pluginFormats.getFormats())if(format->fileMightContainThisPluginType(file.getFullPathName()))format->findAllTypesForFile(found,file.getFullPathName());
  if(found.isEmpty())return "No compatible plugin found";if(found.size()!=1)return "This file exposes multiple plugins. Choose the individual effect in the plugin browser.";
  return changeInsertDescription(rack,slot,found[0]);
 }
 String loadPluginDescription(const PluginDescription& desc){return changeInsertDescription(rackCount(),0,&desc);}
 String loadPlugin(const File& file){
  if(!canEditInserts())return "Stop audio before scanning effects.";
  OwnedArray<PluginDescription> found;for(auto* format:pluginFormats.getFormats())if(format->fileMightContainThisPluginType(file.getFullPathName()))format->findAllTypesForFile(found,file.getFullPathName());
  if(found.isEmpty())return "No compatible plugin found";if(found.size()!=1)return "This file exposes multiple plugins. Choose the individual effect in the plugin browser.";
  return loadPluginDescription(*found[0]);
 }
 // Live automation edit (gain, pan and plugin-parameter lanes of one Arrangement track).
 // Safe while playing or LIVE: the timeline swaps an automation snapshot; nothing else changes.
 String updateTrackAutomation(int track,std::vector<pulse::AutomationPoint> gain,std::vector<pulse::AutomationPoint> pan,std::vector<pulse::PluginAutomation> plugin){
  if(!timeline)return "Commit an arrangement first.";
  auto error=timeline->setTrackAutomation(track,std::move(gain),std::move(pan),std::move(plugin));
  if(error.isEmpty())refreshInstrumentMix();   /* instrument tracks: mix/automation only, notes keep sounding */
  return error;}
 // Instrument tracks: notes and controllers of every track set to slot k play through slot k.
 // The slot's track mix comes from its first track; it is muted when all its tracks are muted,
 // or when another Arrangement track is soloed and none of the slot's tracks is.
 std::array<pulse::LiveInstrument::TrackMix,pulse::instrumentSlots> instrumentMixes() const {
  std::array<pulse::LiveInstrument::TrackMix,pulse::instrumentSlots> mix{};if(!timeline)return mix;
  /* gain, pan, mute and solo are the live values from the Arrangement mixer */
  const auto& tracks=timeline->session().tracks;bool anySolo=false;for(size_t i=0;i<tracks.size();++i)anySolo|=!tracks[i].linked()&&timeline->trackMix(i).solo;
  std::array<bool,pulse::instrumentSlots> seen{},allMuted{},soloed{};allMuted.fill(true);
  for(size_t i=0;i<tracks.size();++i){const auto& t=tracks[i];if(!pulse::isInstrumentVoice(t.instrument))continue;const auto k=(size_t)pulse::slotForVoice(t.instrument);const auto live=timeline->trackMix(i);
   if(!seen[k]){seen[k]=true;mix[k].gain=live.gain;mix[k].pan=live.pan;mix[k].gainAutomation=t.gainAutomation;mix[k].panAutomation=t.panAutomation;
    for(auto& lane:t.pluginAutomation)if(lane.slot==pulse::instrumentAutomationSlot)mix[k].parameters.push_back(lane);}
   allMuted[k]=allMuted[k]&&live.mute&&!t.linked();soloed[k]=soloed[k]||live.solo||t.linked();}   /* Phase 4A: a linked track's mute and solo are its channel's */
  for(size_t k=0;k<mix.size();++k)mix[k].mute=seen[k]&&(allMuted[k]||(anySolo&&!soloed[k]));
  return mix;}
 // Phase 8: each track's notes go through its playback pipeline (quantize, step patterns, MIDI effects, channel /
 // MPE, MidiProduction.h) here on the message thread; a track also plays the slots in its layer mask. A slot's live
 // MIDI effects, scale and MPE setting come from its first track (like its mix).
 void distributeInstrumentNotes(){
  std::array<std::vector<pulse::MidiNote>,pulse::instrumentSlots> notes;std::array<std::vector<pulse::MidiControl>,pulse::instrumentSlots> controls;
  std::array<pulse::LiveMidiSetup,pulse::instrumentSlots> setup;std::array<bool,pulse::instrumentSlots> seen{};
  const auto map=timeline?timeline->session().tempo:tempo();for(auto& x:setup)x.tempo=map;
  if(timeline)for(auto& t:timeline->session().tracks)if(pulse::isInstrumentVoice(t.instrument)){const auto k=(size_t)pulse::slotForVoice(t.instrument);
   auto play=pulse::midi::playback(t.notes,t.controls,t.midi,map);
   for(size_t s=0;s<notes.size();++s){if(s!=k&&!(t.midi.routing.layers&(1u<<s)))continue;
    notes[s].insert(notes[s].end(),play.notes.begin(),play.notes.end());controls[s].insert(controls[s].end(),play.controls.begin(),play.controls.end());}
   if(!seen[k]){seen[k]=true;setup[k].effects=t.midi.effects;setup[k].scale=t.midi.scale;setup[k].mpe=t.midi.routing.mpe;setup[k].bendRange=t.midi.routing.bendRange;}}
  auto mix=instrumentMixes();
  for(size_t k=0;k<instruments.size();++k)instruments[k]->setNotes(std::move(notes[k]),std::move(controls[k]),std::move(mix[k]),setup[k]);}
 // Phase 8: tempo or meter changed after the arrangement was committed. Tracks whose MIDI depends on the beat grid
 // (quantize, patterns, time-based effects) are re-rendered once the arrangement can be edited (not while playing
 // or LIVE). Returns true when it re-applied the arrangement.
 bool refreshMidiTempo(){
  if(!timeline)return false;const auto t=tempo();if(timeline->session().tempo==t)return false;
  bool depends=false;for(auto& x:timeline->session().tracks)depends|=x.midi.processesPlayback();
  if(!depends||!canEditInserts()||clipLoop)return false;
  return setTimeline(timelineSession(),transport.getCurrentPosition()).isEmpty();}
 // Phase 8 keyboard audition: the note plays through instrument slot `slot` like MIDI input (never the timeline,
 // never any output path change).
 void auditionNote(int slot,int pitch,float velocity,bool on,int channel=1){if(!juce::isPositiveAndBelow(slot,pulse::instrumentSlots))return;auto& i=*instruments[(size_t)slot];if(on)i.previewNote(pitch,velocity,channel);else i.previewOff(pitch,channel);}
 // MIDI panic: every slot ends all notes (Arrangement, live input, effects, previews) at its next block.
 void midiPanic(){for(auto& i:instruments)i->panic();}
 // ---- Phase 8 cycle (loop) playback for cycle recording. The audio callback jumps from cycleEnd to cycleStart with
 // the sample-accurate cue mechanism (LaunchQuantize.h); the message thread re-arms it each pass (pollCycle). Off
 // (default): the callback renders exactly as before.
 pulse::launch::PendingCue cycleCue;std::atomic<bool> cycleOn{false};double cycleStartSeconds=0,cycleEndSeconds=0;std::uint32_t cycleArmed=0;int cyclePasses=0;
 String setCycle(bool on,double startSeconds,double endSeconds){
  if(on&&(!std::isfinite(startSeconds)||!std::isfinite(endSeconds)||startSeconds<0||endSeconds-startSeconds<.25))return "The cycle must be at least a quarter of a second long.";
  cycleCue.cancel();cycleArmed=0;cycleOn=on;for(auto& i:instruments)i->catchUpJumps=on;cycleStartSeconds=startSeconds;cycleEndSeconds=endSeconds;cyclePasses=0;pollCycle();return {};}
 // Message thread (UI timer, tests): arms the jump for the next pass. Returns true when a pass wrapped since the last call.
 bool pollCycle(){
  bool wrapped=false;
  if(cycleArmed!=0&&cycleCue.fired(cycleArmed)){cycleArmed=0;++cyclePasses;wrapped=true;}
  if(!cycleOn.load()){if(cycleArmed!=0){cycleCue.cancel();cycleArmed=0;}return wrapped;}
  if(cycleArmed==0&&transport.isPlaying()&&transport.getCurrentPosition()<cycleEndSeconds-1e-6)cycleArmed=cycleCue.arm(cycleEndSeconds,cycleStartSeconds);
  return wrapped;}
 void refreshInstrumentMix(){auto mix=instrumentMixes();for(size_t k=0;k<instruments.size();++k)instruments[k]->setMix(std::move(mix[k]));}
 pulse::TimelineSession timelineSession(){if(timeline)return timeline->sessionWithMix();pulse::TimelineSession session;for(int i=0;i<stemFiles.size();++i){std::unique_ptr<AudioFormatReader> r(formats.createReaderFor(stemFiles[i]));if(!r)continue;pulse::TimelineTrack t;t.name=stemFiles[i].getFileNameWithoutExtension();t.gain=stemTrims[i].load()/std::max(1,stemFiles.size());t.mute=stemMutes[i].load();pulse::AudioClip clip;clip.file=stemFiles[i];clip.length=pulse::TimelineSession::duration(*r);t.clips.push_back(clip);session.tracks.push_back(std::move(t));}return session;}
 String startClipLoop(int track,int clip){if(!canEditInserts()||clipLoop||!timeline)return "Stop audio and commit an arrangement first.";auto& model=timeline->session();if(track<0||track>=(int)model.tracks.size()||clip<0||clip>=(int)model.tracks[track].clips.size())return "Select a clip.";pulse::TimelineSession preview;pulse::TimelineTrack t=model.tracks[track];timeline->trackMix((std::size_t)track).applyTo(t);auto c=t.clips[clip];t.clips.clear();t.notes.clear();t.gainAutomation.clear();t.panAutomation.clear();t.mute=false;t.solo=false;c.start=0;t.clips.push_back(c);preview.tracks.push_back(std::move(t));String error;auto source=pulse::TimelineSource::create(formats,std::move(preview),error);if(!source)return error;source->enableBusOutputs();source->enableTrackSends();source->enableTrackEffects(compensated.load(),&timelineFxDelay);source->enableLoop();source->enableChannelLanes();loopReturnCursor=transport.getCurrentPosition();transport.stop();setTransportSource(nullptr);preparePlaybackLanes(source.get());clipLoop=std::move(source);setTransportSource(clipLoop.get(),pulse::timelineRate,clipLoop->playbackChannelCount());arrangementMask=clipLoop->busMask();transport.start();return {};}
 void stopClipLoop(){if(!clipLoop)return;transport.stop();setTransportSource(nullptr);clearChannelLanes();clipLoop.reset();arrangementMask=0;attachTimeline(loopReturnCursor);}
 void applyTimeline(std::unique_ptr<pulse::TimelineSource> next,double cursor){transport.stop();setTransportSource(nullptr);clearChannelLanes();clipLoop.reset();reader.reset();stemFiles.clear();timeline=std::move(next);++timelineGeneration;distributeInstrumentNotes();arrangementMask=0;if(timeline&&timeline->getTotalLength()>0){timeline->enableBusOutputs();timeline->enableTrackSends();attachTimeline(cursor);}if(onTimelineChanged)onTimelineChanged();}
 String setTimeline(pulse::TimelineSession model,double cursor){if(!canEditInserts())return "Stop playback, live audio and recording before editing clips.";model.tempo=tempo();String error;auto next=pulse::TimelineSource::create(formats,std::move(model),error);if(!next)return error;applyTimeline(std::move(next),cursor);return {};}
 bool replaceStems(const Array<File>& files,bool reset){if(files.isEmpty()||files.size()>pulse::stemCount)return false;auto next=std::make_unique<pulse::StemSource>(stemTrims,stemMutes);for(const auto& f:files)if(!next->add(std::unique_ptr<AudioFormatReader>(formats.createReaderFor(f))))return false;transport.stop();setTransportSource(nullptr);clearChannelLanes();clipLoop.reset();timeline.reset();++timelineGeneration;arrangementMask=0;if(reset){for(auto& t:stemTrims)t=1.f;for(auto& m:stemMutes)m=false;}reader=std::move(next);stemFiles=files;instrument.setNotes({});setTransportSource(reader.get(),reader->getRate());transport.setPosition(0);return true;}
 bool load(File f){Array<File> files;files.add(f);return replaceStems(files,true);}
 bool addStem(File f){if(stemFiles.size()>=pulse::stemCount)return false;auto files=stemFiles;files.add(f);int index=files.size()-1;stemTrims[index]=1.f;stemMutes[index]=false;return replaceStems(files,false);}
 bool removeStem(){if(stemFiles.size()<2)return false;auto files=stemFiles;files.removeLast();return replaceStems(files,false);}
 bool recordInputs(const File& f){if(trackRecorder.active())return false;auto* d=devices.getCurrentAudioDevice();if(!d||!d->isPlaying())return false;return multitrack.start(f,d->getCurrentSampleRate(),d->getActiveInputChannels().countNumberOfSetBits(),d->getCurrentBufferSizeSamples());}
 bool record(File f){stopRecord(); auto stream=f.createOutputStream(); if(!stream)return false; WavAudioFormat wav; auto* w=wav.createWriterFor(stream.get(),rate,2,24,{},0); if(!w)return false; stream.release(); auto next=std::make_unique<AudioFormatWriter::ThreadedWriter>(w,disk,65536); const ScopedLock lock(recordLock); writer=std::move(next);stereoRecording=true; return true;}
 void stopRecord(){std::unique_ptr<AudioFormatWriter::ThreadedWriter> old; {const ScopedLock lock(recordLock); old=std::move(writer);stereoRecording=false;} }
 // ---- Phase 7 audio editing (ED-P7-01) ----
 // One undo / redo history for every arrangement and audio edit (Arrangement page and Timeline editor).
 pulse::EditHistory editHistory;
 // Applies an arrangement edit (transport stopped, LIVE off, not recording: setTimeline refuses otherwise, so an
 // edit never interrupts live audio) and records the previous arrangement for undo under `label`.
 String commitEdit(const String& label,pulse::TimelineSession next){auto before=timelineSession();if(auto error=setTimeline(std::move(next),transport.getCurrentPosition());error.isNotEmpty())return error;editHistory.push(label,std::move(before));return {};}
 String undoRedo(bool back){const auto* entry=editHistory.peek(back);if(!entry)return back?"Nothing to undo.":"Nothing to redo.";auto current=timelineSession();
  timelineFromHistory=true;auto error=setTimeline(entry->session,transport.getCurrentPosition());timelineFromHistory=false;
  if(error.isNotEmpty())return error;editHistory.commitStep(back,std::move(current));return {};}
 bool timelineFromHistory=false;   // Phase 4A: set while undo / redo replaces the arrangement (onTimelineChanged)
 // Background editing jobs (render, analysis): one low-priority thread, throttled while live audio runs.
 pulse::edit::Jobs& editJobs(){if(!jobs)jobs=std::make_unique<pulse::edit::Jobs>([this]{return enabled.load()||transport.isPlaying();});return *jobs;}
 bool editJobsBusy()const{return jobs&&jobs->busy();}
private:
 std::unique_ptr<pulse::edit::Jobs> jobs;   // last member: stopped before anything a job could use
};
