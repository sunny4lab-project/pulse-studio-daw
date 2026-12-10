#pragma once
// Native checks for the Broadcast Program Master, Output Manager and Control Room at engine level:
// routing, independent destination levels, stereo integrity, destination mute / mono, monitoring isolation,
// PFL / AFL, limiter protection with input gain and ceiling, feedback refusal, disarm on device restart,
// and the processed-programme recording.
#include "TestDiagnostics.h"
#include "AudioEngine.h"

namespace pulse {
inline bool testBroadcastProgramEngine(){
 auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
 constexpr int samples=256,outs=32;constexpr double fs=48000.0,pi=3.14159265358979323846;
 Engine e;if(!e.addChannel())return fail(__LINE__);
 e.playback.setSize(2,samples);for(auto& b:e.buses)b.setSize(2,samples);
 auto& c=e.ch[0];c.source=0;c.rightSource=1;c.gain=1;c.mute=false;c.bus=3;c.broadcastGain=1.f;   // stereo channel, followed by broadcast
 e.enabled=true;e.master=.5f;e.broadcastDirectEnabled=true;e.auxArmed[0]=true;e.auxGain[0]=1.f;e.broadcastLimiter.prepare();
 e.broadcastCopyPair[0]=5;e.broadcastCopyPair[1]=6;e.broadcastCopyArmed[0]=true;e.broadcastCopyArmed[1]=true;
 // Asymmetric stereo: 100 Hz at 0.2 on the left, 300 Hz at 0.1 on the right.
 std::vector<float> inL(samples),inR(samples);const float* ins[2]={inL.data(),inR.data()};
 juce::AudioBuffer<float> out(outs,samples);float* o[outs];for(int k=0;k<outs;++k)o[k]=out.getWritePointer(k);
 juce::AudioIODeviceCallbackContext ctx{};double phase=0;float amp=1.f;
 auto block=[&]{for(int i=0;i<samples;++i){inL[(size_t)i]=amp*.2f*(float)std::sin(2*pi*100*(phase+i)/fs);inR[(size_t)i]=amp*.1f*(float)std::sin(2*pi*300*(phase+i)/fs);}phase+=samples;out.clear();e.audioDeviceIOCallbackWithContext(ins,2,o,outs,samples,ctx);};
 auto run=[&](int n){for(int k=0;k<n;++k)block();};
 auto peak=[&](int ch){float p=0.f;for(int i=0;i<samples;++i)p=std::max(p,std::abs(out.getSample(ch,i)));return p;};
 auto corr=[&](int a,int b){double ab=0,aa=0,bb=0;for(int i=0;i<samples;++i){const double x=out.getSample(a,i),y=out.getSample(b,i);ab+=x*y;aa+=x*x;bb+=y*y;}return aa>0&&bb>0?ab/std::sqrt(aa*bb):0.0;};
 const int b1=2*e.auxPair[0].load(),b2=2*5,b3=2*6,mon=2*7;
 run(40);
 // Routing and stereo integrity: every destination carries the programme with left and right kept apart.
 if(peak(b1)<.01f||peak(b1+1)<.01f||peak(b2)<.01f||peak(b3)<.01f)return fail(__LINE__);
 if(std::abs(corr(b1,b1+1))>.2||corr(b1,b2)<.999||corr(b1+1,b2+1)<.999)return fail(__LINE__);
 if(peak(b1)<peak(b1+1)*1.5f)return fail(__LINE__);   // the louder left input stays on the left
 const float ref1=peak(b1);
 // Independent levels: trimming Broadcast 1 by 6 dB leaves Broadcast 2 untouched; trims never boost.
 e.destinations[0].trim=.5f;e.broadcastCopyGain[0]=1.f;run(3);
 if(std::abs(peak(b1)-ref1*.5f)>.01f||std::abs(peak(b2)-ref1)>.01f)return fail(__LINE__);
 e.destinations[0].trim=4.f;run(3);if(peak(b1)>ref1*1.001f)return fail(__LINE__);
 e.destinations[0].trim=1.f;
 // Destination mute and mono act on that destination only.
 e.destinations[1].mute=true;run(3);if(peak(b2)!=0.f||peak(b2+1)!=0.f||std::abs(peak(b1)-ref1)>.01f||peak(b3)<.01f)return fail(__LINE__);
 e.destinations[1].mute=false;e.destinations[2].mono=true;run(3);
 for(int i=0;i<samples;++i)if(out.getSample(b3,i)!=out.getSample(b3+1,i))return fail(__LINE__);
 if(std::abs(corr(b1,b1+1))>.2)return fail(__LINE__);
 e.destinations[2].mono=false;run(3);
 // Monitoring isolation: a twin engine in lockstep with every Control Room setting exercised; all other outputs stay bit-identical.
 {Engine t;if(!t.addChannel())return fail(__LINE__);t.playback.setSize(2,samples);for(auto& b:t.buses)b.setSize(2,samples);
  auto setup=[&](Engine& x){auto& y=x.ch[0];y.source=0;y.rightSource=1;y.gain=1;y.mute=false;y.bus=3;y.broadcastGain=1.f;x.enabled=true;x.master=.5f;x.broadcastDirectEnabled=true;x.auxArmed[0]=true;x.auxGain[0]=1.f;x.broadcastLimiter.prepare();
   x.broadcastCopyPair[0]=5;x.broadcastCopyPair[1]=6;x.broadcastCopyArmed[0]=true;x.broadcastCopyArmed[1]=true;};
  Engine u;if(!u.addChannel())return fail(__LINE__);u.playback.setSize(2,samples);for(auto& b:u.buses)b.setSize(2,samples);setup(t);setup(u);
  juce::AudioBuffer<float> ot(outs,samples),ou(outs,samples);float* pt[outs];float* pu[outs];for(int k=0;k<outs;++k){pt[k]=ot.getWritePointer(k);pu[k]=ou.getWritePointer(k);}
  u.monitorPair=7;u.monitorLevel=1.f;
  for(int k=0;k<64;++k){
   u.monitorSource=k%4;u.monitorDim=(k/4)%2;u.monitorMono=(k/8)%2;u.monitorMute=(k/16)%2;u.monitorDestinationIndex=k%3;u.cueTarget=(k/32)%2?0:-1;u.cueAfl=k%2;u.monitorLevel=(k%5)/4.f;
   for(int i=0;i<samples;++i){inL[(size_t)i]=.2f*(float)std::sin(2*pi*100*(k*samples+i)/fs);inR[(size_t)i]=.1f*(float)std::sin(2*pi*300*(k*samples+i)/fs);}
   ot.clear();ou.clear();t.audioDeviceIOCallbackWithContext(ins,2,pt,outs,samples,ctx);u.audioDeviceIOCallbackWithContext(ins,2,pu,outs,samples,ctx);
   for(int ch=0;ch<outs;++ch){if(ch==mon||ch==mon+1)continue;for(int i=0;i<samples;++i)if(ot.getSample(ch,i)!=ou.getSample(ch,i))return fail(__LINE__);}}
  pulse::testLogLine("broadcast control room: 64 monitor settings, all transmitted and FOH outputs bit-identical");}
 e.monitorPair=7;e.monitorLevel=1.f;
 // Monitor content: Program = after the limiter; dim = -20 dB; mono folds; mute silences.
 e.monitorDim=false;e.monitorMono=false;e.monitorMute=false;e.monitorSource=Engine::monitorProgram;run(3);
 if(!e.monitorAvailable.load()||std::abs(peak(mon)-ref1)>.02f||std::abs(corr(mon,b1))<.999)return fail(__LINE__);
 e.monitorDim=true;run(3);if(std::abs(peak(mon)-ref1*.1f)>.01f)return fail(__LINE__);e.monitorDim=false;
 e.monitorMute=true;run(3);if(peak(mon)!=0.f)return fail(__LINE__);e.monitorMute=false;
 // PFL hears the channel before its broadcast fader, AFL after it.
 c.broadcastGain=.25f;run(20);const float afterFader=peak(b1);
 e.cueTarget=0;e.cueAfl=false;run(3);const float pfl=peak(mon);e.cueAfl=true;run(3);const float afl=peak(mon);
 if(pfl<afl*2.5f||std::abs(afl-afterFader)>.02f)return fail(__LINE__);
 pulse::testLogLine("broadcast control room: PFL "+juce::String(pfl,3)+", AFL "+juce::String(afl,3)+", programme "+juce::String(afterFader,3));
 e.cueTarget=-1;c.broadcastGain=1.f;
 // A monitor pair that collides with a transmitted pair is never written.
 run(30);e.monitorDim=true;e.monitorPair=e.auxPair[0].load();run(3);if(e.monitorAvailable.load()||std::abs(peak(b1)-ref1)>.01f)return fail(__LINE__);e.monitorPair=7;e.monitorDim=false;
 // Limiter protection: +12 dB input gain and a hot feed stay under the ceiling; a lower ceiling is honoured.
 for(float ceiling:{-1.f,-3.f}){e.broadcastCeilingDb=ceiling;e.broadcastInputGainDb=12.f;amp=4.f;run(60);
  float p=0.f;for(int k=0;k<10;++k){block();for(int ch:{b1,b1+1,b2,b2+1,b3,b3+1})p=std::max(p,peak(ch));}
  if(p>juce::Decibels::decibelsToGain(ceiling)||e.broadcastLimiterCurrentDb.load()<3.f)return fail(__LINE__);
  pulse::testLogLine("broadcast program master: ceiling "+juce::String(ceiling,1)+" dBTP, +12 dB input, sample peak "+juce::String(juce::Decibels::gainToDecibels(p),2)+" dBFS");}
 e.broadcastCeilingDb=-1.f;e.broadcastInputGainDb=0.f;amp=1.f;run(60);
 // External return: refused when the input already feeds the broadcast mix (would loop the programme).
 if(e.setReturnInputs(0,1).isEmpty()||e.returnLeft.load()!=-1)return fail(__LINE__);
 c.broadcastSource=4;if(e.setReturnInputs(0,1).isNotEmpty())return fail(__LINE__);   // channel now takes its own patch (input 5)
 if(e.setReturnInputs(4,5).isEmpty())return fail(__LINE__);
 c.broadcastSource=-2;e.setReturnInputs(-1,-1);
 // Processed-programme recording: stereo WAV of the programme after the limiter.
 const auto file=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pulse-broadcast-programme.wav");file.deleteFile();
 if(!e.broadcastRecorder.start(file,fs,2,samples))return fail(__LINE__);
 run(40);e.stopBroadcastRecording();
 {juce::WavAudioFormat wav;std::unique_ptr<juce::AudioFormatReader> r(wav.createReaderFor(file.createInputStream().release(),true));
  if(!r||r->numChannels!=2||r->lengthInSamples<samples*30||e.broadcastRecorder.missedBlocks.load()!=0)return fail(__LINE__);
  juce::AudioBuffer<float> rec(2,(int)r->lengthInSamples);r->read(&rec,0,(int)r->lengthInSamples,0,true,true);
  if(rec.getMagnitude(0,0,rec.getNumSamples())<.05f||rec.getMagnitude(1,0,rec.getNumSamples())<.02f)return fail(__LINE__);}
 file.deleteFile();
 // Cost of the new stages (log only): broadcast with monitoring off vs Control Room on with an AFL cue.
 {auto time=[&](bool monitoring){e.monitorPair=monitoring?7:-1;e.cueTarget=monitoring?0:-1;e.cueAfl=true;run(50);const auto t0=juce::Time::getHighResolutionTicks();run(2000);
   return 1.0e6*(double)(juce::Time::getHighResolutionTicks()-t0)/(double)juce::Time::getHighResolutionTicksPerSecond()/2000.0;};
  double off=0,on=0;for(int k=0;k<3;++k){off+=time(false);on+=time(true);}
  pulse::testLogLine("broadcast callback, 256 samples, 1 channel, 3 destinations: monitoring off "+juce::String(off/3,1)+" us, monitor + AFL cue "+juce::String(on/3,1)+" us per block (5333 us deadline)");
  e.monitorPair=-1;e.cueTarget=-1;}
 // Device restart (disconnect / reconnect): every destination is disarmed; nothing comes back on air by itself.
 e.audioDeviceStopped();
 if(e.auxArmed[0].load()||e.broadcastCopyArmed[0].load()||e.broadcastCopyArmed[1].load())return fail(__LINE__);
 return true;
}
}
