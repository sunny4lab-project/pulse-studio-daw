#pragma once
// --probe-channels: what each real driver accepts (DEV-02b). For every backend and device, the
// channel configurations 0/2, 2/0, 1/0, 0/1, 2/2 and all/all are opened directly on the driver and
// closed again. The device is never started, so no audio callback runs and nothing is played.
// The report lists, per configuration, the driver's error text or the channels it actually enabled.
#include "AudioChannelConfig.h"
namespace pulse {
inline juce::String probeChannelConfigurations(juce::OwnedArray<juce::AudioIODeviceType>& types,const juce::String& only={}){
 juce::String report="Pulse Studio - driver channel configuration probe\n";
 report<<"OS: "<<juce::SystemStats::getOperatingSystemName()<<"\nGenerated: "<<juce::Time::getCurrentTime().toString(true,true)<<"\n";
 report<<"Each configuration is opened and closed without starting audio. 'enabled' is what the driver actually opened.\n";
 int devicesProbed=0;
 for(auto* t:types){
  if(only.isNotEmpty()&&t->getTypeName()!=only)continue;
  t->scanForDevices();const bool shared=!t->hasSeparateInputsAndOutputs();
  report<<"\n["<<t->getTypeName()<<"] "<<(shared?"one driver for inputs and outputs":"separate input and output devices")<<"\n";
  juce::StringArray names=t->getDeviceNames(false);for(auto& n:t->getDeviceNames(true))names.addIfNotAlreadyThere(n);
  if(names.isEmpty()){report<<"  no devices\n";continue;}
  for(auto& name:names){
   const bool hasOut=t->getDeviceNames(false).contains(name),hasIn=t->getDeviceNames(true).contains(name);
   std::unique_ptr<juce::AudioIODevice> dev(t->createDevice(hasOut||shared?name:juce::String(),hasIn||shared?name:juce::String()));
   if(!dev){report<<"  "<<name<<": could not create the device\n";continue;}
   ++devicesProbed;
   const int ti=dev->getInputChannelNames().size(),to=dev->getOutputChannelNames().size();
   report<<"  "<<name<<": "<<ti<<" inputs, "<<to<<" outputs";
   if(auto e=dev->getLastError();e.isNotEmpty())report<<" (driver: "<<e<<")";
   report<<"\n";
   const std::pair<int,int> configs[]={{0,2},{2,0},{1,0},{0,1},{2,2},{ti,to}};
   for(auto [ni,no]:configs){
    ni=juce::jmin(ni,ti);no=juce::jmin(no,to);
    if(ni==0&&no==0){report<<"    "<<ni<<" in / "<<no<<" out: skipped (interface has no such channels)\n";continue;}
    const auto error=dev->open(devcfg::firstChannels(ni),devcfg::firstChannels(no),0,0);
    report<<"    "<<ni<<" in / "<<no<<" out: ";
    if(error.isNotEmpty())report<<"REFUSED by driver: "<<error<<"\n";
    else{const auto ai=dev->getActiveInputChannels(),ao=dev->getActiveOutputChannels();
     report<<"opened, enabled inputs "<<devcfg::channelList(ai)<<", outputs "<<devcfg::channelList(ao)<<" at "<<juce::String(dev->getCurrentSampleRate(),0)<<" Hz / "<<dev->getCurrentBufferSizeSamples();
     if(ai!=devcfg::firstChannels(ni)||ao!=devcfg::firstChannels(no))report<<"  (DIFFERS from request: driver limitation)";
     report<<"\n";}
    dev->close();}
  }
 }
 report<<"\nDevices probed: "<<devicesProbed<<"\n";
 return report;
}
}
