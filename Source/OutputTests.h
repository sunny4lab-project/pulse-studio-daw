#pragma once
#include "TestDiagnostics.h"
#include "AudioEngine.h"
#include "BroadcastProject.h"
#include "ConsolidatedTests.h"
#include "PluginProject.h"
namespace pulse {
inline bool testOutputMixes(){
 Engine engine;if(!engine.addChannel())return pulse::testFailure(__FILE__,__LINE__);
 constexpr int samples=2048;
 engine.playback.setSize(2,samples);
 for(auto& b:engine.buses)b.setSize(2,samples);
 for(auto& c:engine.ch)c.source=-1;
 auto& ch=engine.ch[0];ch.source=0;ch.rightSource=1;ch.gain=1;ch.mute=false;ch.bus=3;
 engine.enabled=true;engine.master=.5f;
 engine.auxSend[3*auxMixCount]=.5f;engine.auxGain[0]=.25f;engine.auxPair[0]=1;   // Phase 1: AUX 1 is an ordinary AUX mix on an explicit pair
 juce::AudioBuffer<float> input(2,samples),output(defaultOutputChannels,samples);
 for(int i=0;i<samples;++i){input.setSample(0,i,.2f);input.setSample(1,i,.4f);}
 const float* inputs[]={input.getReadPointer(0),input.getReadPointer(1)};
 float* outputs[defaultOutputChannels];for(int c=0;c<defaultOutputChannels;++c)outputs[c]=output.getWritePointer(c);
 juce::AudioIODeviceCallbackContext context{};
 engine.masterSpectrum.request();
 engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,defaultOutputChannels,samples,context);
 auto close=[](float a,float b){return std::abs(a-b)<.001f;};
 pulse::SpectrumCapture::Frame spectrum;
 if(!engine.masterSpectrum.read(spectrum)||spectrum.rate!=48000)return pulse::testFailure(__FILE__,__LINE__);
 for(int i=0;i<(int)pulse::SpectrumCapture::frameSize;++i)
  if(!close(spectrum.channels[0][i],output.getSample(0,i))||!close(spectrum.channels[1][i],output.getSample(1,i)))
   return pulse::testFailure(__FILE__,__LINE__);
 if(!engine.auxAvailable[0].load()||!close(output.getSample(0,samples-1),.1f)||!close(output.getSample(1,samples-1),.2f)||!close(output.getSample(2,samples-1),.025f)||!close(output.getSample(3,samples-1),.05f)||!close(output.getSample(4,samples-1),0.f))return pulse::testFailure(__FILE__,__LINE__);
 if(!close(ch.postL.load(),.2f)||!close(ch.postR.load(),.4f)||!close(engine.busLeft[3].load(),.2f)||!close(engine.busRight[3].load(),.4f)||!close(engine.masterLeft.load(),.1f)||!close(engine.masterRight.load(),.2f))return pulse::testFailure(__FILE__,__LINE__);
 engine.busPan[3]=1.f;engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,defaultOutputChannels,samples,context);if(!close(output.getSample(0,samples-1),0.f)||!close(output.getSample(1,samples-1),.2f))return pulse::testFailure(__FILE__,__LINE__);engine.busPan[3]=0.f;engine.busMute[3]=true;engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,defaultOutputChannels,samples,context);if(!close(output.getSample(1,samples-1),0.f)||!close(output.getSample(3,samples-1),0.f))return pulse::testFailure(__FILE__,__LINE__);engine.busMute[3]=false;engine.masterMute=true;engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,defaultOutputChannels,samples,context);if(!close(output.getSample(1,samples-1),0.f)||!close(output.getSample(3,samples-1),.05f))return pulse::testFailure(__FILE__,__LINE__);engine.masterMute=false;
 engine.auxPair[0]=-1;engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,defaultOutputChannels,samples,context);   // unassigned: silent, no arming involved
 if(!close(output.getSample(2,samples-1),0.f)||!close(output.getSample(3,samples-1),0.f))return pulse::testFailure(__FILE__,__LINE__);
 engine.auxPair[0]=1;engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,2,samples,context);
 if(engine.auxAvailable[0].load()||!close(engine.auxPeak[0].load(),0.f))return pulse::testFailure(__FILE__,__LINE__);
 // Route master to physical callback slots 15/16 and auxiliary to 31/32.
 engine.masterPair=7;engine.auxPair[0]=15;engine.auxPair[1]=-1;engine.auxPair[2]=-1;
 juce::AudioBuffer<float> wide(32,samples);float* wideOut[32];for(int i=0;i<32;++i)wideOut[i]=wide.getWritePointer(i);
 engine.audioDeviceIOCallbackWithContext(inputs,2,wideOut,32,samples,context);
 if(!close(wide.getSample(14,samples-1),.1f)||!close(wide.getSample(15,samples-1),.2f)||!close(wide.getSample(30,samples-1),.025f)||!close(wide.getSample(31,samples-1),.05f)||!close(wide.getSample(0,samples-1),0.f))return pulse::testFailure(__FILE__,__LINE__);
 engine.auxPair[0]=7;engine.audioDeviceIOCallbackWithContext(inputs,2,wideOut,32,samples,context);
 if(engine.auxAvailable[0].load()||!close(wide.getSample(14,samples-1),.1f))return pulse::testFailure(__FILE__,__LINE__);
 // Dedicated broadcast channel faders must never move the house mix.
 Engine dual;if(!dual.addChannel())return pulse::testFailure(__FILE__,__LINE__);
 dual.playback.setSize(2,samples);for(auto& b:dual.buses)b.setSize(2,samples);
 auto& d=dual.ch[0];d.source=0;d.rightSource=1;d.bus=3;d.gain=1;d.mute=false;d.broadcastGain=.5f;
 dual.master=.5f;dual.enabled=true;dual.broadcastPair=1;dual.broadcastMasterGain=.25f;   // Phase 1: Broadcast Master on Out 3/4 (was AUX 1 at -12 dB)
 dual.auxSend[3*auxMixCount]=.8f; // Direct mode must not double the legacy bus send.
 juce::AudioBuffer<float> separated(defaultOutputChannels,samples);
 float* separateOut[defaultOutputChannels];for(int c=0;c<defaultOutputChannels;++c)separateOut[c]=separated.getWritePointer(c);
 // The unit test drives the callback directly without audioDeviceAboutToStart.
 // Prepare the broadcast true-peak guard as a real device start would do.
 dual.broadcastLimiter.prepare();
 dual.audioDeviceIOCallbackWithContext(inputs,2,separateOut,defaultOutputChannels,samples,context);
 for(int i=0;i<pulse::BroadcastTruePeakLimiter::latencySamples;++i)
  if(!close(separated.getSample(2,i),0.f)||!close(separated.getSample(3,i),0.f))return pulse::testFailure(__FILE__,__LINE__);
 auto settle=[&]{for(int k=0;k<32;++k)dual.audioDeviceIOCallbackWithContext(inputs,2,separateOut,defaultOutputChannels,samples,context);};
 settle();if(!close(separated.getSample(0,samples-1),.1f)||!close(separated.getSample(2,samples-1),.025f))return pulse::testFailure(__FILE__,__LINE__);
 // True peak is held from the physical output, after the master fader and A/V delay.
 dual.broadcastPair=-1;dual.broadcastBoundPair=-1;dual.enabled=false;settle();dual.enabled=true;dual.broadcastPair=1;   // engine stopped: Broadcast idle, meters reset
 if(dual.broadcastTruePeakEstimate.load()!=0.f)return pulse::testFailure(__FILE__,__LINE__);
 dual.broadcastAVDelay.prepare(24001);
 dual.broadcastDelayMs=100;
 dual.audioDeviceIOCallbackWithContext(inputs,2,separateOut,defaultOutputChannels,samples,context);
 if(dual.broadcastTruePeakEstimate.load()!=0.f)return pulse::testFailure(__FILE__,__LINE__);
 settle();
 if(!close(dual.broadcastTruePeakEstimate.load(),.05f))return pulse::testFailure(__FILE__,__LINE__);
 dual.enabled=false;settle();dual.enabled=true;
 dual.broadcastDelayMs=0;
 d.gain=.2f;settle();if(!close(separated.getSample(0,samples-1),.02f)||!close(separated.getSample(2,samples-1),.025f))return pulse::testFailure(__FILE__,__LINE__);
 d.broadcastGain=.2f;settle();if(!close(separated.getSample(0,samples-1),.02f)||!close(separated.getSample(2,samples-1),.01f))return pulse::testFailure(__FILE__,__LINE__);
 d.mute=true;settle();if(!close(separated.getSample(0,samples-1),0.f)||!close(separated.getSample(2,samples-1),.01f))return pulse::testFailure(__FILE__,__LINE__);
 d.broadcastMute=true;settle();if(!close(separated.getSample(2,samples-1),0.f))return pulse::testFailure(__FILE__,__LINE__);
 // The broadcast limiter's gain reduction reaches the Broadcast page: zero while the feed is quiet,
 // above 3 dB when a hot feed drives the limiter, and the output stays under the -1 dBTP ceiling.
 {const float fader=d.broadcastGain.load();dual.broadcastLimiterReductionDb=0.f;d.broadcastMute=false;settle();if(dual.broadcastLimiterReductionDb.exchange(0.f)!=0.f)return pulse::testFailure(__FILE__,__LINE__);
  d.broadcastGain=1.5f;std::vector<float> hotL((size_t)samples),hotR((size_t)samples);const float* hot[2]={hotL.data(),hotR.data()};double phase=0;float outPeak=0.f;
  for(int k=0;k<64;++k){for(int i=0;i<samples;++i){hotL[(size_t)i]=hotR[(size_t)i]=(float)(4.0*std::sin(phase));phase+=2*3.14159265358979323846*100/48000.0;}
   dual.audioDeviceIOCallbackWithContext(hot,2,separateOut,defaultOutputChannels,samples,context);if(k>=8)for(int i=0;i<samples;++i)outPeak=std::max({outPeak,std::abs(separated.getSample(2,i)),std::abs(separated.getSample(3,i))});}
  if(dual.broadcastLimiterReductionDb.load()<3.f||outPeak>juce::Decibels::decibelsToGain(-1.f))return pulse::testFailure(__FILE__,__LINE__);
  pulse::testLogLine("broadcast limiter: "+juce::String(dual.broadcastLimiterReductionDb.load(),1)+" dB reduction reported, output after the broadcast master fader peaks at "+juce::String(juce::Decibels::gainToDecibels(outPeak),2)+" dBFS");
  d.broadcastGain=fader;d.broadcastMute=true;settle();}
 // Independent raw hardware input: select input 2 while FOH remains on 1/2.
 d.broadcastMute=false;d.broadcastSource=1;d.broadcastRightSource=-1;d.broadcastPan=0;d.broadcastGain=1;d.gain=.2f;d.mute=false;settle();
 if(!close(separated.getSample(0,samples-1),.02f)||!close(separated.getSample(1,samples-1),.04f)||!close(separated.getSample(2,samples-1),.4f*std::sqrt(.5f)*.25f)||!close(separated.getSample(3,samples-1),.4f*std::sqrt(.5f)*.25f))return pulse::testFailure(__FILE__,__LINE__);
 // Independent broadcast input must remain audible with no FOH input.
 d.source=-1;settle();if(!close(separated.getSample(0,samples-1),0.f)||!close(separated.getSample(2,samples-1),.4f*std::sqrt(.5f)*.25f))return pulse::testFailure(__FILE__,__LINE__);
 d.broadcastBus=4;dual.broadcastBusGain[4]=.5f;settle();if(!close(separated.getSample(2,samples-1),.4f*std::sqrt(.5f)*.125f)||!close(dual.broadcastBusL[4].load(),.4f*std::sqrt(.5f)*.5f))return pulse::testFailure(__FILE__,__LINE__);dual.broadcastBusMute[4]=true;settle();if(!close(separated.getSample(2,samples-1),0.f))return pulse::testFailure(__FILE__,__LINE__);dual.broadcastBusMute[4]=false;d.broadcastSource=-1;settle();if(!close(separated.getSample(2,samples-1),0.f))return pulse::testFailure(__FILE__,__LINE__);
 // Output availability for an explicitly patched broadcast input is independent of the FOH pair.
 d.broadcastSource=1;d.broadcastBus=9;
 dual.masterMute=true;dual.master=0.f;
 auto* houseL=separateOut[0];
 auto* houseR=separateOut[1];
 separateOut[0]=nullptr;separateOut[1]=nullptr;
 settle();
 const float expectedBroadcast=.4f*std::sqrt(.5f)*.25f;
 if(!dual.broadcastAvailable.load()||!close(separated.getSample(2,samples-1),expectedBroadcast)
    ||!close(separated.getSample(3,samples-1),expectedBroadcast)||dual.masterLeft.load()!=0.f)
  return pulse::testFailure(__FILE__,__LINE__);
 // Master restoration and edits must leave that broadcast signal unchanged.
 separateOut[0]=houseL;separateOut[1]=houseR;
 dual.masterMute=false;dual.master=1.f;d.source=0;d.trimDb=12.f;d.pan=-1.f;
 settle();
 if(!close(separated.getSample(2,samples-1),expectedBroadcast)
    ||!close(separated.getSample(3,samples-1),expectedBroadcast))
  return pulse::testFailure(__FILE__,__LINE__);
 dual.broadcastMasterMute=true;settle();   // Broadcast Master mute: Broadcast silent below, Main untouched
 // Phase 12: no LIVE mode; a Broadcast-only channel can be added and removed while the engine runs.
 if(!close(separated.getSample(2,samples-1),0.f)||!dual.addIndependentBroadcast()||!dual.removeIndependentBroadcast(dual.broadcastChannelCount()-1))
  return pulse::testFailure(__FILE__,__LINE__);

 dual.enabled=false;
 d.broadcastSource=-1;
 if(!dual.addIndependentBroadcast()||dual.channelCount()!=1||dual.broadcastChannelCount()!=2)
  return pulse::testFailure(__FILE__,__LINE__);
 auto& track=dual.broadcastChannel(1);
 if(track.broadcastSource.load()!=-1||track.broadcastMute.load()||track.broadcastGain.load()!=0.f)return pulse::testFailure(__FILE__,__LINE__);   // Phase 1: unmuted, no source, legacy API gain 0
 track.broadcastSource=1;track.broadcastRightSource=0;track.broadcastGain=.5f;
 track.broadcastPan=0;track.broadcastMute=false;track.broadcastBus=4;
 dual.enabled=true;dual.broadcastMasterMute=false;
 settle();
 if(!close(separated.getSample(2,samples-1),.4f*.5f*.5f*.25f)
    ||!close(separated.getSample(3,samples-1),.2f*.5f*.5f*.25f))
  return pulse::testFailure(__FILE__,__LINE__);
 const float houseBeforeBroadcastFx=separated.getSample(0,samples-1);
 dual.enabled=false;
 dual.pluginBuffer.setSize(2,samples);
 track.inserts->slots[0].plugin=std::make_unique<TestDelayEffect>(0,.5f);
 dual.broadcastBusInserts[4].slots[0].plugin=std::make_unique<TestDelayEffect>(0,.5f);
 track.inserts->prepare(48000,samples);
 dual.broadcastBusInserts[4].prepare(48000,samples);
 dual.enabled=true;
 settle();
 if(!close(separated.getSample(2,samples-1),.00625f)
    ||!close(separated.getSample(0,samples-1),houseBeforeBroadcastFx)
    ||track.inserts.get()==&dual.busInserts[4]||track.inserts.get()==&dual.broadcastBusInserts[4])
  return pulse::testFailure(__FILE__,__LINE__);
 dual.enabled=false;
 if(!dual.removeChannel(0)||dual.channelCount()!=0||&dual.broadcastChannel(0)!=&track)
  return pulse::testFailure(__FILE__,__LINE__);
 dual.enabled=true;
 settle();
 if(!close(separated.getSample(0,samples-1),0.f)||!close(separated.getSample(2,samples-1),.00625f))
  return pulse::testFailure(__FILE__,__LINE__);
 dual.broadcastSends.delaySend[4]=.5f;
 dual.broadcastSends.delayMs=20.f;
 dual.broadcastSends.delayReturn=1.f;
 dual.broadcastSends.reverbReturn=0.f;
 dual.broadcastSends.feedback=0.f;
 dual.broadcastSends.prepare(48000,samples);
 dual.broadcastSends.enabled=true;
 settle();
 if(!close(separated.getSample(0,samples-1),0.f)
    ||!close(separated.getSample(2,samples-1),.009375f)
    ||dual.sends.enabled.load()||dual.sends.delaySend[4].load()!=0.f)
  return pulse::testFailure(__FILE__,__LINE__);
 dual.broadcastSends.delaySend[4]=0.f;
 track.broadcastDelaySend=.25f;
 settle();
 // The track send taps before the bus insert and .5 bus fader, so .25 adds one dry-path equivalent.
 if(!close(separated.getSample(0,samples-1),0.f)||!close(separated.getSample(1,samples-1),0.f)
    ||!close(separated.getSample(2,samples-1),.0125f)||!close(separated.getSample(3,samples-1),.00625f))
  return pulse::testFailure(__FILE__,__LINE__);
 dual.broadcastSends.delaySend[4]=.5f;
 juce::XmlElement project("PulseProject");
 project.setAttribute("version",12);
 dual.broadcastAutoCutDb=4.f;dual.broadcastAutoBoostDb=1.5f;
 BroadcastProject::save(dual,project);
 dual.enabled=false;
 if(PluginProject::save(dual,project).isNotEmpty())return pulse::testFailure(__FILE__,__LINE__);
 Engine restored;
 restored.pluginFormats.addFormat(std::make_unique<TestTimelinePluginFormat>());
 BroadcastProject restore;
 if(restore.stage(project).isNotEmpty())return pulse::testFailure(__FILE__,__LINE__);
 if(PluginProject::restore(restored,project,0,[&]{restore.apply(restored);},restore.trackCount()).isNotEmpty())
  return pulse::testFailure(__FILE__,__LINE__);
 if(restored.channelCount()!=0||restored.broadcastChannelCount()!=1||restored.broadcastMasterMute.load())
  return pulse::testFailure(__FILE__,__LINE__);
 const auto& saved=restored.broadcastChannel(0);
 const auto* savedTrackEffect=dynamic_cast<TestDelayEffect*>(saved.inserts->slots[0].plugin.get());
 const auto* savedBusEffect=dynamic_cast<TestDelayEffect*>(restored.broadcastBusInserts[4].slots[0].plugin.get());
 return savedTrackEffect&&savedBusEffect&&close(savedTrackEffect->testGain(),.5f)&&close(savedBusEffect->testGain(),.5f)
     &&restored.broadcastAutoCutDb==4.f&&restored.broadcastAutoBoostDb==1.5f
     &&restored.broadcastSends.enabled.load()&&restored.broadcastSends.delayReturn.load()==1.f
     &&restored.broadcastSends.delaySend[4].load()==.5f&&!restored.sends.enabled.load()
     &&saved.broadcastName==track.broadcastName&&saved.broadcastSource.load()==1
     &&saved.broadcastRightSource.load()==0&&saved.broadcastGain.load()==.5f
     &&saved.broadcastDelaySend.load()==.25f&&saved.broadcastReverbSend.load()==0.f
     &&saved.broadcastBus.load()==4&&!saved.broadcastMute.load();
}
// Optional Broadcast copies (Phase 1): the finished Broadcast Master programme on another output with its own level.
// No arming: an assigned, free copy plays; never Main; refused on a pair already in use; Broadcast Master mute silences it.
inline bool testBroadcastCopies(){
 auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
 Engine engine;if(!engine.addChannel())return fail(__LINE__);
 constexpr int samples=2048,outs=10;
 engine.playback.setSize(2,samples);for(auto& b:engine.buses)b.setSize(2,samples);
 auto& ch=engine.ch[0];ch.source=0;ch.rightSource=1;ch.gain=1;ch.mute=false;ch.bus=3;
 ch.broadcastSource=0;ch.broadcastRightSource=1;ch.broadcastGain=1.f;ch.broadcastMute=false;
 engine.enabled=true;engine.master=.5f;engine.broadcastPair=1;engine.broadcastMasterGain=.25f;engine.broadcastLimiter.prepare();
 engine.broadcastCopyPair[0]=4;engine.broadcastCopyGain[0]=.5f;
 engine.broadcastCopyPair[1]=1;                           // same pair as the Broadcast Master: must stay off
 juce::AudioBuffer<float> input(2,samples),output(outs,samples);
 for(int i=0;i<samples;++i){input.setSample(0,i,.2f);input.setSample(1,i,.4f);}
 const float* inputs[]={input.getReadPointer(0),input.getReadPointer(1)};
 float* outputs[outs];for(int c=0;c<outs;++c)outputs[c]=output.getWritePointer(c);
 juce::AudioIODeviceCallbackContext context{};
 auto close=[](float a,float b){return std::abs(a-b)<.001f;};
 for(int k=0;k<8;++k)engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,outs,samples,context);
 // The copy follows the Broadcast Master output at its own level; Main is unchanged.
 if(output.getSample(2,10)<.01f)return fail(__LINE__);
 for(int i=0;i<samples;i+=97)if(!close(output.getSample(8,i),.5f*output.getSample(2,i))||!close(output.getSample(9,i),.5f*output.getSample(3,i)))return fail(__LINE__);
 if(!close(output.getSample(0,10),.1f))return fail(__LINE__);
 if(!engine.broadcastCopyAvailable[0].load()||engine.broadcastCopyAvailable[1].load()||engine.broadcastCopyPeak[1].load()!=0.f)return fail(__LINE__);
 // Broadcast Master mute silences the copy too (it is the same programme), and never Main.
 engine.broadcastMasterMute=true;for(int k=0;k<2;++k)engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,outs,samples,context);
 if(!close(output.getSample(8,10),0.f)||!close(output.getSample(2,10),0.f)||!close(output.getSample(0,10),.1f))return fail(__LINE__);
 engine.broadcastMasterMute=false;
 // Unassigning the copy silences its output.
 engine.broadcastCopyPair[0]=-1;output.clear();engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,outs,samples,context);if(!close(output.getSample(8,10),0.f))return fail(__LINE__);
 // A pair in use is refused.
 engine.enabled=false;
 if(engine.setBroadcastCopyPair(0,engine.masterPair.load())||engine.setBroadcastCopyPair(0,engine.broadcastPair.load()))return fail(__LINE__);
 return true;
}
}
