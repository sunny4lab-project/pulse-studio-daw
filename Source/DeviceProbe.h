#pragma once
// --probe-channels: what each real driver accepts (DEV-02b). For every backend and device, the
// channel configurations 0/2, 2/0, 1/0, 0/1, 2/2 and all/all are opened directly on the driver and
// closed again. The device is never started, so no audio callback runs and nothing is played.
// The report lists, per configuration, the driver's error text or the channels it actually enabled.
// It is rewritten after every step, and each driver call has a time limit: a driver that hangs
// (seen with Realtek ASIO on repeated open/close) is reported as HUNG and the rest of that device
// is skipped, so one bad driver cannot stop the probe.
#include "AudioChannelConfig.h"
#include <future>
#include <thread>
namespace pulse {
struct ProbeOutcome{bool hung=false;juce::String text;};
// Runs a driver call on its own thread. On timeout the thread is abandoned (a hung driver cannot be
// interrupted); the caller must not touch that device again and should end the process when done.
template<class F> ProbeOutcome probeWithTimeout(F fn,int timeoutMs){
 auto task=std::make_shared<std::packaged_task<juce::String()>>(std::move(fn));auto result=task->get_future();
 std::thread([task]{(*task)();}).detach();
 if(result.wait_for(std::chrono::milliseconds(timeoutMs))!=std::future_status::ready)return {true,{}};
 return {false,result.get()};
}
// Returns true if any driver hung (the process should then exit without normal shutdown).
inline bool probeChannelConfigurations(juce::OwnedArray<juce::AudioIODeviceType>& types,const juce::File& file,const juce::String& only={},int timeoutMs=15000){
 juce::String report="Pulse Studio - driver channel configuration probe\n";
 report<<"OS: "<<juce::SystemStats::getOperatingSystemName()<<"\nGenerated: "<<juce::Time::getCurrentTime().toString(true,true)<<"\n";
 report<<"Each configuration is opened and closed without starting audio. 'enabled' is what the driver actually opened.\n";
 report<<"A driver call that takes longer than "<<timeoutMs/1000<<" s is reported as HUNG and the rest of that device is skipped.\n";
 auto save=[&](const juce::String& pending){file.replaceWithText(report+(pending.isNotEmpty()?"  [in progress: "+pending+"]\n":juce::String()));};
 int devicesProbed=0,hungDevices=0;bool anyHung=false;
 for(auto* t:types){
  if(only.isNotEmpty()&&t->getTypeName()!=only)continue;
  t->scanForDevices();const bool shared=!t->hasSeparateInputsAndOutputs();
  report<<"\n["<<t->getTypeName()<<"] "<<(shared?"one driver for inputs and outputs":"separate input and output devices")<<"\n";save({});
  juce::StringArray names=t->getDeviceNames(false);for(auto& n:t->getDeviceNames(true))names.addIfNotAlreadyThere(n);
  if(names.isEmpty()){report<<"  no devices\n";continue;}
  for(auto& name:names){
   const bool hasOut=t->getDeviceNames(false).contains(name),hasIn=t->getDeviceNames(true).contains(name);
   save("creating "+name);
   auto holder=std::make_shared<std::shared_ptr<juce::AudioIODevice>>(); // outlives a hung driver thread
   auto created=probeWithTimeout([holder,t,name,hasOut,hasIn,shared]{holder->reset(t->createDevice(hasOut||shared?name:juce::String(),hasIn||shared?name:juce::String()));return juce::String();},timeoutMs);
   std::shared_ptr<juce::AudioIODevice> dev=created.hung?nullptr:*holder;
   if(created.hung){report<<"  "<<name<<": HUNG while loading the driver; device skipped\n";anyHung=true;++hungDevices;save({});continue;}
   if(!dev){report<<"  "<<name<<": could not create the device\n";continue;}
   ++devicesProbed;
   const int ti=dev->getInputChannelNames().size(),to=dev->getOutputChannelNames().size();
   report<<"  "<<name<<": "<<ti<<" inputs, "<<to<<" outputs";
   if(auto e=dev->getLastError();e.isNotEmpty())report<<" (driver: "<<e.trim()<<")";
   report<<"\n";
   if(ti==0&&to==0){report<<"    no channels reported: nothing to open (interface not connected or driver not running)\n";save({});continue;}
   const std::pair<int,int> configs[]={{0,2},{2,0},{1,0},{0,1},{2,2},{ti,to}};
   juce::StringArray done;bool deviceHung=false;
   for(auto [ni,no]:configs){
    ni=juce::jmin(ni,ti);no=juce::jmin(no,to);
    const auto key=juce::String(ni)+"/"+juce::String(no);
    if(done.contains(key))continue;done.add(key);
    if(ni==0&&no==0)continue;
    save("opening "+name+" "+key);
    auto opened=probeWithTimeout([dev,ni,no]{
     auto error=dev->open(devcfg::firstChannels(ni),devcfg::firstChannels(no),0,0);
     juce::String line;
     if(error.isNotEmpty())line="REFUSED by driver: "+error.trim();
     else{const auto ai=dev->getActiveInputChannels(),ao=dev->getActiveOutputChannels();
      line="opened, enabled inputs "+devcfg::channelList(ai)+", outputs "+devcfg::channelList(ao)+" at "+juce::String(dev->getCurrentSampleRate(),0)+" Hz / "+juce::String(dev->getCurrentBufferSizeSamples());
      if(ai!=devcfg::firstChannels(ni)||ao!=devcfg::firstChannels(no))line<<"  (DIFFERS from request: driver limitation)";}
     dev->close();return line;},timeoutMs);
    report<<"    "<<ni<<" in / "<<no<<" out: ";
    if(opened.hung){report<<"HUNG inside the driver (no answer in "<<timeoutMs/1000<<" s); remaining configurations of this device skipped\n";anyHung=true;deviceHung=true;++hungDevices;save({});break;}
    report<<opened.text<<"\n";save({});}
   if(!deviceHung){holder->reset();if(probeWithTimeout([d=std::move(dev)]()mutable{d.reset();return juce::String();},timeoutMs).hung){report<<"    HUNG while unloading the driver\n";anyHung=true;save({});}}
  }
 }
 report<<"\nDevices probed: "<<devicesProbed<<", hung: "<<hungDevices<<"\n";save({});
 return anyHung;
}
}
