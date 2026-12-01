#pragma once
#include "TestDiagnostics.h"
#include "AudioEngine.h"
namespace pulse {
inline bool testOutputMixes(){
 Engine engine;if(!engine.addChannel())return pulse::testFailure(__FILE__,__LINE__);
 constexpr int samples=2048;
 engine.playback.setSize(2,samples);
 for(auto& b:engine.buses)b.setSize(2,samples);
 for(auto& c:engine.ch)c.source=-1;
 auto& ch=engine.ch[0];ch.source=0;ch.rightSource=1;ch.gain=1;ch.mute=false;ch.bus=3;
 engine.enabled=true;engine.master=.5f;
 engine.auxSend[3*auxMixCount]=.5f;engine.auxGain[0]=.25f;engine.auxArmed[0]=true;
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
 engine.disarmAux();engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,defaultOutputChannels,samples,context);
 if(!close(output.getSample(2,samples-1),0.f)||!close(output.getSample(3,samples-1),0.f))return pulse::testFailure(__FILE__,__LINE__);
 engine.auxArmed[0]=true;engine.audioDeviceIOCallbackWithContext(inputs,2,outputs,2,samples,context);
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
 dual.master=.5f;dual.enabled=true;dual.broadcastDirectEnabled=true;dual.auxArmed[0]=true;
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
 d.gain=.2f;settle();if(!close(separated.getSample(0,samples-1),.02f)||!close(separated.getSample(2,samples-1),.025f))return pulse::testFailure(__FILE__,__LINE__);
 d.broadcastGain=.2f;settle();if(!close(separated.getSample(0,samples-1),.02f)||!close(separated.getSample(2,samples-1),.01f))return pulse::testFailure(__FILE__,__LINE__);
 d.mute=true;settle();if(!close(separated.getSample(0,samples-1),0.f)||!close(separated.getSample(2,samples-1),.01f))return pulse::testFailure(__FILE__,__LINE__);
 d.broadcastMute=true;settle();if(!close(separated.getSample(2,samples-1),0.f))return pulse::testFailure(__FILE__,__LINE__);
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
 if(!dual.auxAvailable[0].load()||!close(separated.getSample(2,samples-1),expectedBroadcast)
    ||!close(separated.getSample(3,samples-1),expectedBroadcast)||dual.masterLeft.load()!=0.f)
  return pulse::testFailure(__FILE__,__LINE__);
 // Master restoration and edits must leave that broadcast signal unchanged.
 separateOut[0]=houseL;separateOut[1]=houseR;
 dual.masterMute=false;dual.master=1.f;d.source=0;d.trimDb=12.f;d.pan=-1.f;
 settle();
 if(!close(separated.getSample(2,samples-1),expectedBroadcast)
    ||!close(separated.getSample(3,samples-1),expectedBroadcast))
  return pulse::testFailure(__FILE__,__LINE__);
 dual.disarmAux();settle();return close(separated.getSample(2,samples-1),0.f);
}
}
