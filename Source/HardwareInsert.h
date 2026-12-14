#pragma once
// Phase 6 external hardware inserts (docs/BROADCAST_PDC.md).
//  - LoopMeasure: measures the round trip of an outboard device (output pair -> gear -> input pair) with a fixed
//    pseudo-random burst and cross-correlation. The audio thread only plays the burst and captures the return into
//    preallocated buffers; the correlation runs on the message thread. Refused while LIVE.
//  - ExternalInsert: an insert-slot effect that sends the rack's signal to an output pair and returns an input pair,
//    reporting the measured round trip as its latency so Main / Broadcast compensation aligns it like a plug-in.
//    It sends only while LIVE; otherwise, and when the return is missing or invalid, it passes the input through
//    delayed by the reported latency (the path stays aligned and nothing is sent to the gear).
// Measurements in the native tests use a synthetic loopback (output copied back to an input after N samples). Real
// gear, converters and cabling need the hardware acceptance run (HARDWARE_ACCEPTANCE.md section 8).
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
namespace pulse::hwinsert {

// Device I/O of the current callback block, published by the engine before any rack runs (audio thread only).
struct DeviceIo { const float* const* in=nullptr; int ni=0; float* const* out=nullptr; int no=0; bool live=false; };

constexpr int maxInsertLatency=4096;   // same budget as one insert rack (InsertRack.h maxRackLatency)

// Input history for a latency-preserving pass-through (allocated once, audio thread after construction).
struct LatentDry {
 static constexpr int maxBlock=8192,size=maxBlock+maxInsertLatency+1;
 std::array<std::vector<float>,2> ring{{std::vector<float>((size_t)size,0.f),std::vector<float>((size_t)size,0.f)}};int cursor=0;
 int write(const float* const* x,int n)noexcept{const int start=cursor;for(int c=0;c<2;++c){auto& r=ring[(size_t)c];int w=cursor;for(int i=0;i<n;++i){r[(size_t)w]=std::isfinite(x[c][i])?x[c][i]:0.f;if(++w==size)w=0;}}cursor=(cursor+n)%size;return start;}
 void read(float* const* y,int n,int start,int latency)const noexcept{
  for(int c=0;c<2;++c){const auto& r=ring[(size_t)c];int k=((start-latency)%size+size)%size;for(int i=0;i<n;++i){y[c][i]=r[(size_t)k];if(++k==size)k=0;}}}
};

class LoopMeasure {
public:
 static constexpr int burstLength=4096,captureLength=burstLength+48000;   // up to 1 s of round trip at 48 kHz
 static constexpr float burstLevel=.1f;                                    // -20 dBFS
 enum State:int{idle=0,armed=1,running=2,done=3,aborted=4};
 struct Result{bool ok=false;int samples=0;double ms=0;float confidence=0.f,returnLevelDb=-120.f;juce::String error;};
 LoopMeasure(){
  burst.resize((size_t)burstLength);std::uint32_t x=0x1234567u;
  for(auto& v:burst){x=x*1664525u+1013904223u;v=(x>>31)?burstLevel:-burstLevel;}   // fixed +/- sequence (white, flat spectrum)
  capture.assign((size_t)captureLength,0.f);}
 // Message thread.
 bool start(int sendFirst,int returnFirst,double sampleRate){
  if(state.load()==running||state.load()==armed)return false;send=sendFirst;ret=returnFirst;rate=sampleRate>0?sampleRate:48000.0;position=0;
  std::fill(capture.begin(),capture.end(),0.f);state=armed;return true;}
 void cancel(){state=idle;}
 bool busy()const{const auto st=status();return st==armed||st==running;}
 int sendChannel()const{return send;}
 State status()const{return (State)state.load();}
 // Audio thread: plays the burst on both send channels and captures the left return. Outputs were cleared by the engine.
 void process(const float* const* in,int ni,float* const* out,int no,int n,bool live)noexcept{
  const int st=state.load(std::memory_order_acquire);if(st!=armed&&st!=running)return;
  if(live){state.store(aborted,std::memory_order_release);return;}
  if(st==armed)state.store(running,std::memory_order_relaxed);
  const bool outOk=out&&send>=0&&send+1<no&&out[send]&&out[send+1];const bool inOk=in&&ret>=0&&ret<ni&&in[ret];
  if(!outOk||!inOk){state.store(aborted,std::memory_order_release);return;}
  for(int i=0;i<n&&position<captureLength;++i,++position){
   const float v=position<burstLength?burst[(size_t)position]:0.f;out[send][i]=v;out[send+1][i]=v;
   const float r=in[ret][i];capture[(size_t)position]=std::isfinite(r)?r:0.f;}
  if(position>=captureLength)state.store(done,std::memory_order_release);}
 // Message thread, after done: lag of the strongest correlation, confidence = peak / next-best peak away from it.
 Result result(bool forInsert=true)const{
  Result r;const int st=state.load(std::memory_order_acquire);
  if(st==aborted){r.error="Measurement stopped: routing or device changed, recording started, or the send or return is unavailable.";return r;}
  if(st!=done){r.error="Measurement not finished.";return r;}
  const int lags=captureLength-burstLength;std::vector<double> c((size_t)lags,0.0);double best=0;int at=-1;
  for(int lag=0;lag<lags;++lag){double sum=0;const float* x=capture.data()+lag;for(int i=0;i<burstLength;++i)sum+=(double)x[i]*burst[(size_t)i];c[(size_t)lag]=sum;if(std::abs(sum)>best){best=std::abs(sum);at=lag;}}
  double second=0;for(int lag=0;lag<lags;++lag)if(std::abs(lag-at)>32)second=std::max(second,std::abs(c[(size_t)lag]));
  const double energy=(double)burstLevel*burstLevel*burstLength;const double gain=best/energy;
  r.returnLevelDb=(float)juce::Decibels::gainToDecibels(gain,-120.0);r.confidence=(float)(second>0?best/second:1000.0);
  if(at<0||gain<.003){r.error="No return signal: check the cable, the device and the return input.";return r;}   // below -50 dB
  if(r.confidence<4.f){r.error="The return is too noisy or distorted for a reliable measurement (confidence "+juce::String(r.confidence,1)+").";return r;}
  if(forInsert&&at>maxInsertLatency){r.error="Round trip of "+juce::String(at)+" samples exceeds the "+juce::String(maxInsertLatency)+"-sample insert budget.";return r;}
  r.ok=true;r.samples=at;r.ms=1000.0*at/rate;return r;}
private:
 std::vector<float> burst,capture;std::atomic<int> state{idle};int send=-1,ret=-1,position=0;double rate=48000.0;
};

class ExternalInsert final : public juce::AudioPluginInstance {
public:
 static juce::String formatName(){return "Pulse External Insert";}
 ExternalInsert(const DeviceIo& deviceIo,int sendFirst,int returnFirst,int latency)
  :AudioPluginInstance(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())),io(deviceIo),send(sendFirst),ret(returnFirst){
  setLatencySamples(std::clamp(latency,0,maxInsertLatency));}
 int sendChannel()const{return send;}
 int returnChannel()const{return ret;}
 std::atomic<bool> sending{false},returnFault{false};std::atomic<float> returnPeak{0.f};
 // Ports confirmed by the engine's conflict and feedback checks. A restored insert starts unconfirmed: it passes audio
 // through (aligned) and sends nothing until the operator confirms its ports (Engine::confirmExternalInsert).
 std::atomic<bool> portsConfirmed{false};
 const juce::String getName()const override{return "External insert (out "+juce::String(send+1)+"/"+juce::String(send+2)+", in "+juce::String(ret+1)+"/"+juce::String(ret+2)+")";}
 void prepareToPlay(double,int)override{}
 void releaseResources()override{}
 void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{
  const int n=b.getNumSamples();if(b.getNumChannels()<2||n>LatentDry::maxBlock)return;
  float* y[2]={b.getWritePointer(0),b.getWritePointer(1)};const float* x[2]={y[0],y[1]};const int start=dry.write(x,n);
  const bool outOk=io.out&&send>=0&&send+1<io.no&&io.out[send]&&io.out[send+1];const bool inOk=io.in&&ret>=0&&ret+1<io.ni&&io.in[ret]&&io.in[ret+1];
  if(!io.live||!outOk||!inOk||!portsConfirmed.load(std::memory_order_relaxed)){sending=false;returnPeak=0.f;dry.read(y,n,start,getLatencySamples());return;}
  for(int c=0;c<2;++c){float* o=io.out[send+c];for(int i=0;i<n;++i)o[i]=juce::jlimit(-1.f,1.f,std::isfinite(y[c][i])?y[c][i]:0.f);}
  float peak=0.f;bool bad=false;
  for(int c=0;c<2;++c){const float* r=io.in[ret+c];for(int i=0;i<n;++i){const float v=r[i];if(!std::isfinite(v)){bad=true;break;}peak=std::max(peak,std::abs(v));}}
  if(bad||peak>15.85f){returnFault=true;sending=true;returnPeak=peak;dry.read(y,n,start,getLatencySamples());return;}   // runaway return: aligned dry
  for(int c=0;c<2;++c)juce::FloatVectorOperations::copy(y[c],io.in[ret+c],n);
  sending=true;returnPeak=peak;}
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
 void getStateInformation(juce::MemoryBlock& m)override{const juce::String t=identifier(send,ret,getLatencySamples());m.replaceAll(t.toRawUTF8(),t.getNumBytesAsUTF8());}
 void setStateInformation(const void*,int)override{}   // routing lives in the identifier; fixed for the instance's life
 void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=getName();d.pluginFormatName=formatName();d.fileOrIdentifier=identifier(send,ret,getLatencySamples());d.numInputChannels=2;d.numOutputChannels=2;d.uniqueId=0x50484957;}
 static juce::String identifier(int s,int r,int latency){return "hwinsert:"+juce::String(s)+":"+juce::String(r)+":"+juce::String(latency);}
 static bool parse(const juce::String& id,int& s,int& r,int& latency){
  auto parts=juce::StringArray::fromTokens(id,":","");if(parts.size()!=4||parts[0]!="hwinsert")return false;
  s=parts[1].getIntValue();r=parts[2].getIntValue();latency=parts[3].getIntValue();return s>=0&&r>=0&&latency>=0&&latency<=maxInsertLatency;}
private:
 const DeviceIo& io;int send,ret;LatentDry dry;
};
}
