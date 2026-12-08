#pragma once
#include "ConsolidatedTests.h"
#include "PluginSafety.h"
#include <thread>
namespace pulse {
// Synthetic misbehaving effect: writes NaN (all or one sample) or burns CPU time per block.
class TestFaultyEffect final : public juce::AudioPluginInstance {
public:
 enum Mode { allNaN, oneNaN, slow };
 TestFaultyEffect(Mode m,double busySeconds=0):AudioPluginInstance(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())),mode(m),busy(busySeconds){}
 const juce::String getName()const override{return "Synthetic faulty effect";}
 void prepareToPlay(double,int)override{}
 void releaseResources()override{}
 void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{
  if(mode==allNaN)for(int c=0;c<2;++c)juce::FloatVectorOperations::fill(b.getWritePointer(c),std::numeric_limits<float>::quiet_NaN(),b.getNumSamples());
  if(mode==oneNaN)b.setSample(0,0,std::numeric_limits<float>::quiet_NaN());
  if(mode==slow){const auto until=juce::Time::getMillisecondCounterHiRes()+busy*1000.0;while(juce::Time::getMillisecondCounterHiRes()<until){}}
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
 void getStateInformation(juce::MemoryBlock&)override{}
 void setStateInformation(const void*,int)override{}
 void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=getName();d.pluginFormatName="Synthetic Safety Test";d.fileOrIdentifier="pulse-test-faulty";d.numInputChannels=2;d.numOutputChannels=2;}
private:
 Mode mode;double busy;
};

// Preserves the user's plugin-safety files around the test.
struct SafetyFileBackup {
 struct Item{juce::File file;bool existed;juce::String text;};std::vector<Item> items;
 SafetyFileBackup(){for(auto f:{pluginsafety::loadMarker(),pluginsafety::quarantineFile(),pluginsafety::runMarker()})items.push_back({f,f.existsAsFile(),f.loadFileAsString()});}
 ~SafetyFileBackup(){for(auto& i:items){if(i.existed)i.file.replaceWithText(i.text);else i.file.deleteFile();}
  pluginsafety::quarantineCache().clear();pluginsafety::quarantineCache().addLines(pluginsafety::quarantineFile().loadFileAsString());pluginsafety::quarantineCache().removeEmptyStrings();
  pluginsafety::bypassOnNextLoad()=false;pluginsafety::notices().clear();}
};

inline bool testPluginSafety(){
 auto fail=[](int line){return testFailure(__FILE__,line);};
 constexpr int n=256;constexpr double rate=48000;
 std::array<float,n> left{},right{};juce::MidiBuffer midi;
 auto fill=[&](float v){left.fill(v);right.fill(-v);};
 auto rackWith=[&](std::unique_ptr<juce::AudioPluginInstance> p,InsertRack& rack){rack.slots[0].plugin=std::move(p);rack.prepare(rate,n);};
 // Output check: one stray NaN is repaired; mostly-NaN or > +24 dBFS output is unusable.
 {std::array<float,n> a{},b{};float* ch[]={a.data(),b.data()};a[3]=std::numeric_limits<float>::quiet_NaN();
  if(invalidPluginOutput(ch,n)||a[3]!=0.f)return fail(__LINE__);
  a.fill(std::numeric_limits<float>::infinity());if(!invalidPluginOutput(ch,n))return fail(__LINE__);
  a.fill(0.f);b[9]=20.f;if(!invalidPluginOutput(ch,n))return fail(__LINE__);}
 // Runaway plugin (x100 gain): this block gets the dry input back; the slot is bypassed and flagged.
 {InsertRack rack;rackWith(std::make_unique<TestDelayEffect>(0,100.f),rack);fill(.5f);
  rack.process(left.data(),right.data(),n,midi,false);
  if(left[10]!=.5f||right[10]!=-.5f||!rack.slots[0].bypass.load()||rack.slots[0].fault.load()!=faultInvalidOutput)return fail(__LINE__);
  fill(.25f);rack.process(left.data(),right.data(),n,midi,false);if(left[0]!=.25f)return fail(__LINE__);}
 // NaN-producing plugin is taken out; a single stray NaN is only repaired.
 {InsertRack rack;rackWith(std::make_unique<TestFaultyEffect>(TestFaultyEffect::allNaN),rack);fill(.3f);
  rack.process(left.data(),right.data(),n,midi,false);
  if(left[5]!=.3f||rack.slots[0].fault.load()!=faultInvalidOutput)return fail(__LINE__);}
 {InsertRack rack;rackWith(std::make_unique<TestFaultyEffect>(TestFaultyEffect::oneNaN),rack);fill(.3f);
  rack.process(left.data(),right.data(),n,midi,false);
  if(left[0]!=0.f||left[1]!=.3f||rack.slots[0].bypass.load()||rack.slots[0].fault.load()!=faultNone)return fail(__LINE__);}
 // CPU overload: a plugin using ~120% of the block for 32 blocks is bypassed; not with the guard off.
 const double block=n/rate;
 {InsertRack rack;rackWith(std::make_unique<TestFaultyEffect>(TestFaultyEffect::slow,block*1.2),rack);fill(.1f);
  for(int i=0;i<PluginGuardLimits::overloadBlocks-1;++i)rack.process(left.data(),right.data(),n,midi,false);
  if(rack.slots[0].bypass.load())return fail(__LINE__);
  rack.process(left.data(),right.data(),n,midi,false);
  if(!rack.slots[0].bypass.load()||rack.slots[0].fault.load()!=faultOverload||rack.slots[0].load.load()<.3f)return fail(__LINE__);}
 {pluginOverloadGuard()=false;InsertRack rack;rackWith(std::make_unique<TestFaultyEffect>(TestFaultyEffect::slow,block*1.2),rack);fill(.1f);
  for(int i=0;i<PluginGuardLimits::overloadBlocks+4;++i)rack.process(left.data(),right.data(),n,midi,false);
  pluginOverloadGuard()=true;if(rack.slots[0].bypass.load())return fail(__LINE__);}
 // A well-behaved plugin is never touched and reports a small CPU share.
 {InsertRack rack;rackWith(std::make_unique<TestDelayEffect>(0,.5f),rack);fill(.4f);
  for(int i=0;i<40;++i)rack.process(left.data(),right.data(),n,midi,false);
  if(rack.slots[0].bypass.load()||rack.slots[0].fault.load()!=faultNone||std::abs(left[0]-.4f*std::pow(.5f,40.f))>1e-6f)return fail(__LINE__);}
 // Crash recovery: a load marker left behind quarantines that plugin; a run marker means safe mode.
 {SafetyFileBackup backup;
  pluginsafety::clearQuarantine();pluginsafety::loadMarker().deleteFile();pluginsafety::runMarker().deleteFile();pluginsafety::bypassOnNextLoad()=false;
  juce::PluginDescription d;TestFaultyEffect(TestFaultyEffect::slow).fillInPluginDescription(d);
  {pluginsafety::LoadGuard g(d);if(!pluginsafety::loadMarker().existsAsFile())return fail(__LINE__);}
  if(pluginsafety::loadMarker().existsAsFile())return fail(__LINE__);                       // clean load leaves nothing behind
  auto clean=pluginsafety::beginSession();if(clean.previousRunEnded||clean.crashedPlugin.isNotEmpty()||pluginsafety::bypassOnNextLoad().load())return fail(__LINE__);
  // Simulate dying mid-load (marker written, no destructor) while the run marker is still present.
  pluginsafety::loadMarker().replaceWithText(pluginsafety::keyOf(d)+"\n"+d.name);
  auto crashed=pluginsafety::beginSession();
  if(!crashed.previousRunEnded||crashed.crashedPlugin!=d.name||!pluginsafety::isQuarantined(d)||!pluginsafety::bypassOnNextLoad().load()||pluginsafety::loadMarker().existsAsFile())return fail(__LINE__);
  pluginsafety::endSession();if(pluginsafety::runMarker().existsAsFile())return fail(__LINE__);
  if(pluginsafety::quarantineMessage(d).isEmpty()||pluginsafety::quarantinedCount()!=1)return fail(__LINE__);
  // The engine refuses to instantiate a quarantined plugin into a live rack.
  {pluginsafety::quarantine(pluginsafety::keyOf(d));Engine e;const auto msg=e.changeInsertDescription(e.rackCount(),0,&d);
   if(msg!=pluginsafety::quarantineMessage(d)||pluginsafety::loadMarker().existsAsFile())return fail(__LINE__);}
  pluginsafety::clearQuarantine();if(pluginsafety::isQuarantined(d))return fail(__LINE__);}
 return true;
}
}
