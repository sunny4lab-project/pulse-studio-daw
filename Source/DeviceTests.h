#pragma once
#include "TestDiagnostics.h"
#include "DeviceMonitor.h"
namespace pulse {
inline bool testDevicePolicy(){
 juce::AudioDeviceManager::AudioDeviceSetup a,b;
 a.inputDeviceName=a.outputDeviceName="Test interface";a.inputChannels.setRange(0,64,true);a.outputChannels.setRange(0,2,true);b=a;
 if(!sameDeviceRouting("ASIO",a,"ASIO",b)||sameDeviceRouting("ASIO",a,"Windows Audio",b))return pulse::testFailure(__FILE__,__LINE__);
 b.inputChannels.clearBit(32);if(sameDeviceRouting("ASIO",a,"ASIO",b))return pulse::testFailure(__FILE__,__LINE__);
 b=a;b.outputDeviceName="Other interface";if(sameDeviceRouting("ASIO",a,"ASIO",b))return pulse::testFailure(__FILE__,__LINE__);
 Engine e;if(e.openSelectedDevice("ASIO","","",48000,256,2,2).isEmpty()||e.openSelectedDevice("ASIO","test","test",48000,256,2,1).isEmpty())return pulse::testFailure(__FILE__,__LINE__);if(!e.addChannel())return pulse::testFailure(__FILE__,__LINE__);auto* first=&e.ch[0];std::vector<int> inputs;
 for(int i=0;i<64;++i)inputs.push_back(i);
 if(!e.addChannels(inputs)||e.channelCount()!=65||&e.ch[0]!=first||e.rackCount()!=75)return pulse::testFailure(__FILE__,__LINE__);
 for(int i=0;i<64;++i)if(e.ch[i+1].source.load()!=i||!e.ch[i+1].mute.load()||e.ch[i+1].rightSource.load()!=-1)return pulse::testFailure(__FILE__,__LINE__);
 e.enabled=true;{const int before=e.channelCount();if(!e.addChannels({0})||e.channelCount()!=before+1||!e.removeChannel(before)||e.channelCount()!=before)return pulse::testFailure(__FILE__,__LINE__);}   // Phase 12: live channel edits
 e.audioDeviceError("Simulated driver fault");if(e.enabled.load()||!e.deviceFault.load()||!e.deviceFaultNotice.load())return pulse::testFailure(__FILE__,__LINE__);
 constexpr int n=16;juce::AudioBuffer<float> out(2,n);for(int k=0;k<2;++k)for(int i=0;i<n;++i)out.setSample(k,i,1.f);
 float* outputs[]={out.getWritePointer(0),out.getWritePointer(1)};
 e.audioDeviceIOCallbackWithContext(nullptr,0,outputs,2,n,{});
 return out.getMagnitude(0,n)==0.f;
}
}
