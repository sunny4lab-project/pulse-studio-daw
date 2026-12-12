#pragma once
#include "TestDiagnostics.h"
#include "AudioEngine.h"
#include <stdexcept>
#include <cstring>
namespace pulse {
// Synthetic stereo effect with known sample delay. No external plugin or hardware.
class TestDelayEffect final : public juce::AudioPluginInstance {
 StereoAlignDelay line;int delay;float gain;bool fail;
public:
 explicit TestDelayEffect(int samples,float multiplier=1.f,bool failRender=false):AudioPluginInstance(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())),delay(samples),gain(multiplier),fail(failRender){setLatencySamples(samples);}
 const juce::String getName()const override{return "Synthetic delay";}
 void prepareToPlay(double,int)override{line.prepare(delay);line.configure(delay);}
 void releaseResources()override{}
 void processBlock(juce::AudioBuffer<float>& block,juce::MidiBuffer&)override{
  line.process(block.getWritePointer(0),block.getWritePointer(1),block.getNumSamples());
  block.applyGain(gain);
  if(fail)throw std::runtime_error("Synthetic plugin error");
 }
 double getTailLengthSeconds()const override{return 0;}
 bool acceptsMidi()const override{return false;}
 bool producesMidi()const override{return false;}
 bool hasEditor()const override{return false;}
 juce::AudioProcessorEditor* createEditor()override{return nullptr;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const juce::String getProgramName(int)override{return "Default";}
 void changeProgramName(int,const juce::String&)override{}
 float testGain()const noexcept{return gain;}
 void getStateInformation(juce::MemoryBlock& state)override{
  state.setSize(sizeof(gain)+sizeof(delay));
  std::memcpy(state.getData(),&gain,sizeof(gain));
  std::memcpy(static_cast<char*>(state.getData())+sizeof(gain),&delay,sizeof(delay));
 }
 void setStateInformation(const void* bytes,int size)override{
  if(size!=(int)(sizeof(gain)+sizeof(delay)))return;
  std::memcpy(&gain,bytes,sizeof(gain));
  std::memcpy(&delay,static_cast<const char*>(bytes)+sizeof(gain),sizeof(delay));
  setLatencySamples(delay);
 }
 void fillInPluginDescription(juce::PluginDescription& d)const override{
  d.name=getName();d.pluginFormatName="Synthetic Timeline Test";d.fileOrIdentifier="pulse-test-delay";
  d.uniqueId=71;d.numInputChannels=2;d.numOutputChannels=2;
 }
};
class TestTimelinePluginFormat final : public juce::AudioPluginFormat {
public:
 juce::String getName()const override{return "Synthetic Timeline Test";}
 void findAllTypesForFile(juce::OwnedArray<juce::PluginDescription>&,const juce::String&)override{}
 bool fileMightContainThisPluginType(const juce::String& id)override{return id=="pulse-test-delay";}
 juce::String getNameOfPluginFromIdentifier(const juce::String&)override{return "Synthetic delay";}
 bool pluginNeedsRescanning(const juce::PluginDescription&)override{return false;}
 bool doesPluginStillExist(const juce::PluginDescription&)override{return true;}
 bool canScanForPlugins()const override{return false;}
 bool isTrivialToScan()const override{return true;}
 juce::StringArray searchPathsForPlugins(const juce::FileSearchPath&,bool,bool)override{return {};}
 juce::FileSearchPath getDefaultLocationsToSearch()override{return {};}
 bool requiresUnblockedMessageThreadDuringCreation(const juce::PluginDescription&)const override{return false;}
private:
 void createPluginInstance(const juce::PluginDescription&,double,int,PluginCreationCallback callback)override{
  callback(std::make_unique<TestDelayEffect>(0),{});
 }
};
inline bool testConsolidated(){
 // Distinct plugin identities sharing a single library file must survive cache serialization.
 juce::KnownPluginList catalog;
 juce::PluginDescription a;a.name="Shell A";a.manufacturerName="Synthetic";a.pluginFormatName="VST3";a.fileOrIdentifier="test-shell.vst3";a.uniqueId=11;a.deprecatedUid=11;a.numInputChannels=a.numOutputChannels=2;
 auto b=a;b.name="Shell B";b.uniqueId=12;b.deprecatedUid=12;
 if(!catalog.addType(a)||!catalog.addType(b)||catalog.getNumTypes()!=2)return pulse::testFailure(__FILE__,__LINE__);
 juce::KnownPluginList restored;restored.recreateFromXml(*catalog.createXml());if(restored.getNumTypes()!=2)return pulse::testFailure(__FILE__,__LINE__);
 Engine e;if(!e.addChannels({0,1,2}))return pulse::testFailure(__FILE__,__LINE__);
 constexpr int block=256;
 e.playback.setSize(2,block);e.pluginBuffer.setSize(2,block);for(auto& bus:e.buses)bus.setSize(2,block);
 e.ch[0].bus=0;e.ch[1].bus=0;e.ch[2].bus=1;
 for(auto& c:e.ch){c.gain=1;c.mute=false;c.pan=0;}
 e.master=1;
 e.channelInserts[0].slots[0].plugin=std::make_unique<TestDelayEffect>(12);
 e.busInserts[0].slots[0].plugin=std::make_unique<TestDelayEffect>(8);
 e.channelInserts[0].prepare(48000,block);e.busInserts[0].prepare(48000,block);
 if(!e.setCompensated(true))return pulse::testFailure(__FILE__,__LINE__);
 juce::AudioBuffer<float> input(3,block),output(2,block);input.clear();
 const float* ins[]={input.getReadPointer(0),input.getReadPointer(1),input.getReadPointer(2)};
 float* outs[]={output.getWritePointer(0),output.getWritePointer(1)};
 if(!e.calculateAlignment(3,ins,1,24)||e.alignmentSamples.load()!=32
    ||e.channelDelay[0]!=12||e.channelDelay[1]!=24||e.arrangementDelay[0]!=0)
  return pulse::testFailure(__FILE__,__LINE__);
 e.enabled=true;
 // Let existing channel gain smoothing settle before testing a common impulse.
 for(int i=0;i<32;++i)e.audioDeviceIOCallbackWithContext(ins,3,outs,2,block,{});
 for(int i=0;i<3;++i)input.setSample(i,0,.1f);
 e.audioDeviceIOCallbackWithContext(ins,3,outs,2,block,{});
 if(e.alignmentSamples.load()!=20||e.alignmentFault.load())return pulse::testFailure(__FILE__,__LINE__);
 for(int k=0;k<2;++k)for(int i=0;i<block;++i){
  float target=i==20?.3f*std::sqrt(.5f):0.f;
  if(std::abs(output.getSample(k,i)-target)>.0005f)return pulse::testFailure(__FILE__,__LINE__);
 }
 // A master effect in a newly added high slot must actually process the mix.
 e.masterInserts.visibleSlots=16;e.masterInserts.slots[15].plugin=std::make_unique<TestDelayEffect>(4);e.masterInserts.prepare(48000,block);
 e.audioDeviceIOCallbackWithContext(ins,3,outs,2,block,{});
 for(int k=0;k<2;++k)for(int i=0;i<block;++i){float target=i==24?.3f*std::sqrt(.5f):0.f;if(std::abs(output.getSample(k,i)-target)>.0005f)return pulse::testFailure(__FILE__,__LINE__);}
 // Runtime excessive latency must fail closed rather than emit misaligned audio.
 e.channelInserts[0].slots[0].plugin->setLatencySamples(maxRackLatency+1);
 e.audioDeviceIOCallbackWithContext(ins,3,outs,2,block,{});
 // Phase 12: no LIVE switch to turn off; the fault is reported, Main is silent and every output is disarmed.
 return e.alignmentFault.load()&&!e.auxArmed[0].load()&&output.getMagnitude(0,block)==0.f;
}
}
