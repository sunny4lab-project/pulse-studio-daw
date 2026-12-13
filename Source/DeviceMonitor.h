#pragma once
#include "AudioEngine.h"
namespace pulse {
inline bool sameDeviceRouting(const juce::String& aType,const juce::AudioDeviceManager::AudioDeviceSetup& a,const juce::String& bType,const juce::AudioDeviceManager::AudioDeviceSetup& b){return aType==bType&&a.inputDeviceName==b.inputDeviceName&&a.outputDeviceName==b.outputDeviceName&&a.inputChannels==b.inputChannels&&a.outputChannels==b.outputChannels;}
// Message-thread observer. Driver enumeration and opening devices never occur
// on the audio callback. OS notification callbacks only set an atomic flag.
class DeviceMonitor final : private juce::AudioIODeviceType::Listener {
 Engine& e;
 std::vector<juce::AudioIODeviceType*> watched;
 std::atomic<bool> dirty{true};
 juce::StringArray inventory;
 juce::String preferredType,notice{"Automatic device discovery is ready."};
 juce::AudioDeviceManager::AudioDeviceSetup preferred;
 bool havePreferred=false,pending=false,review=false,configured=false,observed=false;
 bool automatic=true;
 juce::uint32 lastScan=0,lastAttempt=0;
 unsigned lastStop=0;
 void audioDeviceListChanged() override {dirty.store(true);}
 void subscribe(){
  for(auto* t:e.devices.getAvailableDeviceTypes())if(std::find(watched.begin(),watched.end(),t)==watched.end()){t->addListener(this);watched.push_back(t);}
 }
 bool active()const{auto* d=e.devices.getCurrentAudioDevice();return d&&d->isPlaying()&&!e.deviceFault.load();}
 bool exactDevicePresent(){
  for(auto* t:watched)if(t->getTypeName()==preferredType){
   auto ins=t->getDeviceNames(true),outs=t->getDeviceNames(false);
   return (preferred.inputDeviceName.isEmpty()||ins.contains(preferred.inputDeviceName))
       && (preferred.outputDeviceName.isEmpty()||outs.contains(preferred.outputDeviceName))
       && (preferred.inputDeviceName.isNotEmpty()||preferred.outputDeviceName.isNotEmpty());
  }return false;
 }
 bool sameEndpoints()const{
  auto now=e.devices.getAudioDeviceSetup();
  return e.devices.getCurrentAudioDeviceType()==preferredType&&now.inputDeviceName==preferred.inputDeviceName&&now.outputDeviceName==preferred.outputDeviceName;
 }
 bool sameRouting()const{return sameDeviceRouting(preferredType,preferred,e.devices.getCurrentAudioDeviceType(),e.devices.getAudioDeviceSetup());}
 void remember(){
  preferredType=e.devices.getCurrentAudioDeviceType();preferred=e.devices.getAudioDeviceSetup();
  preferred.useDefaultInputChannels=false;preferred.useDefaultOutputChannels=false;havePreferred=true;
 }
 void disarm(){   // stops transport and recording only (Phase 1 corrective: there is no output arming)
  e.transport.stop();e.stopRecord();e.multitrack.stop();e.trackRecorder.stop();
 }
 void reconnect(){
  lastAttempt=juce::Time::getMillisecondCounter();
  if(!havePreferred||!exactDevicePresent()||!e.canEditInserts())return;
  juce::XmlElement xml("DEVICESETUP");
  xml.setAttribute("deviceType",preferredType);xml.setAttribute("audioInputDeviceName",preferred.inputDeviceName);xml.setAttribute("audioOutputDeviceName",preferred.outputDeviceName);
  xml.setAttribute("audioDeviceRate",preferred.sampleRate);xml.setAttribute("audioDeviceBufferSize",preferred.bufferSize);
  xml.setAttribute("audioDeviceInChans",preferred.inputChannels.toString(2));xml.setAttribute("audioDeviceOutChans",preferred.outputChannels.toString(2));
  disarm();e.devices.closeAudioDevice();
  auto error=e.devices.initialise(0,2,&xml,false);
  e.deviceError=error;
  if(error.isEmpty()&&active()&&sameRouting()){
   pending=false;review=false;remember();notice="Previous interface reconnected. Audio Engine Connected; Main and Broadcast resume on their saved outputs.";
  }else{
   review=true;notice=error.isEmpty()?juce::String("Interface reopened with different channels. Configure and verify routing."):juce::String("Reconnect failed: ")+error;
   if(active())pending=false;
  }
  dirty=true;
 }
public:
 explicit DeviceMonitor(Engine& engine):e(engine){}
 ~DeviceMonitor() override {for(auto* t:watched)t->removeListener(this);}
 const juce::StringArray& devices()const{return inventory;}
 juce::String status()const{return notice;}
 void beginConfiguration(){configured=true;pending=false;review=true;}
 bool requiresReview()const{return review;}
 bool canArm()const{return active()&&havePreferred&&!configured&&!pending&&!review&&sameRouting();}
 bool autoEnabled()const{return automatic;}
 void setAutoEnabled(bool enabled){automatic=enabled;dirty=true;}
 bool scanNow(){
  if(!e.canEditInserts())return false;
  subscribe();dirty=false;inventory=e.discoverAudioDevices(true);lastScan=juce::Time::getMillisecondCounter();
  return true;
 }
 void tick(bool configOpen){
  const auto now=juce::Time::getMillisecondCounter();
  const bool ready=active();auto stopped=e.deviceStopSerial.load();
  bool lostEvent=e.deviceFaultNotice.exchange(false);
  if(observed&&stopped!=lastStop){disarm();if(!configOpen)notice="Audio engine restarted. Playback and recording were stopped; output assignments are unchanged.";}
  observed=true;lastStop=stopped;
  if(configOpen){
   configured=true;pending=false;review=true;
  }else if(configured){
   configured=false;pending=false;review=!ready;havePreferred=false;
   if(ready){remember();notice="Device configured. Audio Engine Connected; check the Main and Broadcast Master outputs.";}else notice="No active device. Configure an interface.";
   dirty=true;
  }else if(pending&&ready&&sameRouting()&&!lostEvent){pending=false;review=false;remember();notice="Previous interface available again. Audio Engine Connected; Main and Broadcast resume on their saved outputs.";
  }else if(havePreferred&&(lostEvent||!ready||!sameRouting())){
   if(!pending){disarm();pending=true;review=true;dirty=true;notice="Audio Engine Disconnected: previous interface lost or routing changed. Playback and recording stopped.";}
   if(ready&&sameRouting()&&!lostEvent){pending=false;review=false;remember();notice="Previous interface available again. Audio Engine Connected; Main and Broadcast resume on their saved outputs.";}
  }else if(ready&&!havePreferred){remember();review=false;notice="Audio Engine Connected. Check the Main and Broadcast Master outputs.";}
  if(lostEvent){disarm();review=true;if(havePreferred)pending=true;}
  // Never probe vendor drivers while processing a live mix or recording.
  if(!configOpen&&e.canEditInserts()&&(watched.empty()||(dirty.load()&&now-lastScan>=1000)||now-lastScan>=10000)){
   scanNow();
  }
  if(!configOpen&&automatic&&pending&&e.started&&e.canEditInserts()&&(lastAttempt==0||now-lastAttempt>=10000))reconnect();
 }
};
}
