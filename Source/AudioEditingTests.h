#pragma once
// Phase 7 advanced audio editing regression tests (ED-P7-01, docs/AUDIO_EDITING.md). Signals are synthetic and
// written to temporary WAV files; every check renders through the real code (TimelineSource for playback, the
// offline editing engine for processed edits) and compares with values computed independently. Engines are
// heap-allocated (Windows 1 MB main-thread stack).
//  testEditStretch       - elastic time stretch and independent pitch: exact length, frequency, level, stereo image,
//                          spectral purity, identity; warp markers place transients exactly; tempo sync to a map
//  testEditTransients    - detection accuracy on irregular hits, split at transients, quantise to the grid
//  testEditClipOps       - non-destructive reverse, clip gain envelope, normalise, silence removal, fade curves,
//                          automatic and manual crossfades (sample-exact), originals unchanged, refusal while LIVE
//  testEditTakes         - cycle recording to takes, comping, equal-power comp seams, takes kept
//  testEditSpectral      - STFT reconstruction, spectral band cut, noise reduction (profiled and automatic)
//  testEditAudioToMidi   - melody pitches and timing, drum hits, new MIDI track through the command path
//  testEditWaveform      - waveform columns match the audio as it plays (reverse, envelope), editor drawing
//  testEditPlaybackSync  - processed clips on the project beat grid in block playback, seek equals continuous render
//  testEditRecall        - project save / reopen in a new instance (format 17), renders re-created bit-identically,
//                          older formats unchanged, originals unchanged
//  testEditUndo          - every edit type undone and redone in order, shared labelled history, limits
//  testEditPerformance   - render speed, playback callback cost of edited clips, memory peak and release
//  testEditIsolation     - background renders and refused edits leave LIVE Main, Broadcast and Control Room
//                          outputs bit-identical; results arriving while LIVE are not applied
#include <thread>
#include "TestDiagnostics.h"
#include "AudioEditCommands.h"
#include "BroadcastPdcTests.h"
#include "Pages/TimelineEditor.h"
namespace pulse {
namespace edittest {
using juce::AudioBuffer;using juce::File;using juce::String;
constexpr double fs=48000.0;
// Every test keeps renders in its own temporary folder (never the user's render cache) and removes it.
struct TempDir{File dir;TempDir(){dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-edit-test","");dir.createDirectory();edit::cacheOverride()=dir.getChildFile("cache");}
 ~TempDir(){edit::cacheOverride()=File{};dir.deleteRecursively();}
 File file(const String& name)const{return dir.getChildFile(name);}};
// Writes 32-bit float WAV (exact sample values).
inline bool writeWav(const File& f,const AudioBuffer<float>& a,double rate=fs){
 f.deleteFile();auto stream=f.createOutputStream();if(!stream)return false;juce::WavAudioFormat wav;
 std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(stream.get(),rate,(unsigned)a.getNumChannels(),32,{},0));if(!w)return false;stream.release();
 return w->writeFromAudioSampleBuffer(a,0,a.getNumSamples());}
template<class F> AudioBuffer<float> make(int channels,int frames,F fn){AudioBuffer<float> a(channels,frames);for(int c=0;c<channels;++c)for(int i=0;i<frames;++i)a.setSample(c,i,fn(i,c));return a;}
inline float sine(double hz,int i,float amp=.5f){return amp*(float)std::sin(2.0*juce::MathConstants<double>::pi*hz*i/fs);}
inline String sha(const File& f){juce::FileInputStream in(f);return in.openedOk()?juce::SHA256(in).toHexString():String();}
// Frequency of a (near) pure tone by interpolated zero crossings over [from, from+n).
inline double frequency(const AudioBuffer<float>& a,int channel,int from,int n){
 const float* x=a.getReadPointer(channel);double first=-1,last=-1;int count=0;
 for(int i=from+1;i<from+n&&i<a.getNumSamples();++i)if(x[i-1]<0.f&&x[i]>=0.f){const double t=(i-1)+(double)(-x[i-1])/(double)(x[i]-x[i-1]);if(first<0)first=t;last=t;++count;}
 return count>1?(count-1)*fs/(last-first):0.0;}
inline double rms(const AudioBuffer<float>& a,int channel,int from,int n){double s=0;for(int i=from;i<from+n;++i){const double v=a.getSample(channel,i);s+=v*v;}return std::sqrt(s/n);}
// Level of one frequency (Goertzel, Hann-windowed) in [from, from+n).
inline double tone(const AudioBuffer<float>& a,int channel,int from,int n,double hz){
 const double w=2*juce::MathConstants<double>::pi*hz/fs;double re=0,im=0,norm=0;
 for(int i=0;i<n;++i){const double win=.5-.5*std::cos(2*juce::MathConstants<double>::pi*i/(n-1));const double v=a.getSample(channel,from+i)*win;re+=v*std::cos(w*i);im-=v*std::sin(w*i);norm+=win;}
 return 2*std::sqrt(re*re+im*im)/norm;}
inline double db(double v){return 20*std::log10(std::max(v,1e-12));}
// Plays a session through TimelineSource in device-sized blocks (as the transport does) from `from` for `frames`.
inline bool play(juce::AudioFormatManager& formats,const TimelineSession& s,Frame from,int frames,AudioBuffer<float>& out,int block=256){
 String error;auto src=TimelineSource::create(formats,s,error);if(!src)return false;out.setSize(2,frames);out.clear();src->prepareToPlay(block,fs);src->setNextReadPosition(from);
 for(int done=0;done<frames;done+=block){const int n=std::min(block,frames-done);src->getNextAudioBlock({&out,done,n});}
 src->releaseResources();return !src->failed();}
inline TimelineSession one(const AudioClip& c){TimelineSession s;TimelineTrack t;t.name="T";t.clips.push_back(c);s.tracks.push_back(std::move(t));return s;}
inline AudioClip clipOf(const File& f,Frame frames,Frame start=0){AudioClip c;c.file=f;c.start=start;c.length=frames;return c;}
// Drum-like hit: instant attack, decaying noise burst plus a low thump.
inline void addHit(AudioBuffer<float>& a,int at,float amp,juce::Random& rnd){
 for(int i=0;i<4800&&at+i<a.getNumSamples();++i){const float env=std::exp(-(float)i/700.f);const float v=amp*env*(.6f*(rnd.nextFloat()*2.f-1.f)+.4f*(float)std::sin(2*juce::MathConstants<double>::pi*80.0*i/fs));
  for(int c=0;c<a.getNumChannels();++c)a.addSample(c,at+i,v);}}
inline AudioBuffer<float> hits(int frames,const std::vector<int>& at,juce::Random& rnd,float floorAmp=.001f){
 auto a=make(2,frames,[&](int,int){return floorAmp*(rnd.nextFloat()*2.f-1.f);});for(auto t:at)addHit(a,t,.7f,rnd);return a;}
// Nearest distance from each expected position to a found one (frames); -1 if counts differ.
inline int worstMatch(const std::vector<Frame>& found,const std::vector<double>& expected){
 if(found.size()!=expected.size())return -1;int worst=0;for(std::size_t i=0;i<found.size();++i)worst=std::max(worst,(int)std::llround(std::abs((double)found[i]-expected[i])));return worst;}
inline String countsLine(const std::vector<Frame>& found){String s;for(auto f:found)s<<String(f)<<" ";return s;}
// Arrangement as text (Phase 7 fields included) for exact comparisons.
inline String describe(const TimelineSession& s){
 String o;for(auto& t:s.tracks){o<<"T|"<<t.name<<"|"<<(int)t.autoCrossfade<<"|"<<String(t.compFade)<<"|n"<<(int)t.notes.size();
  for(auto& n:t.notes)o<<"|"<<String(n.start)<<":"<<String(n.length)<<":"<<n.pitch;
  for(auto& k:t.takes)o<<"|K"<<k.file.getFileName()<<":"<<String(k.start)<<":"<<String(k.offset)<<":"<<String(k.length);
  for(auto& k:t.comp)o<<"|M"<<k.take<<":"<<String(k.start)<<":"<<String(k.end);
  for(auto& c:t.clips){o<<"|C"<<c.file.getFileName()<<":"<<c.source.getFileName()<<":"<<String(c.start)<<":"<<String(c.offset)<<":"<<String(c.length)<<":"<<String(c.fadeIn)<<":"<<String(c.fadeOut)<<":"<<String(c.gain,6)
   <<":"<<String(c.playbackRate,9)<<":"<<(int)c.reverse<<":"<<c.fadeCurve<<":"<<c.compTake<<":"<<edit::describe(c.processing)<<":bpm"<<String(c.processing.sourceBpm,6)<<":e";
   for(auto& p:c.gainEnvelope)o<<String(p.frame)<<"="<<String(p.value,6)<<",";o<<":t";for(auto f:c.transients)o<<String(f)<<",";}
  o<<"\n";}
 return o;}
inline bool waitJobs(Engine& e,edit::Commands& cmd,double seconds=120){const double end=juce::Time::getMillisecondCounterHiRes()+seconds*1000;
 while(cmd.busy()){cmd.poll();if(juce::Time::getMillisecondCounterHiRes()>end)return false;juce::Thread::sleep(2);}juce::ignoreUnused(e);return true;}
}

inline bool testEditStretch(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 // Stereo 440 Hz (right channel at half level), 2 s.
 const auto src=make(2,96000,[](int i,int c){return sine(440,i,c?.25f:.5f);});
 struct Case{double stretch,semis;};
 for(auto k:{Case{1.5,0},Case{.75,0},Case{1.0,3},Case{1.25,-5},Case{2.0,7}}){
  ClipProcessing p;p.stretch=k.stretch;p.pitchSemitones=k.semis;AudioBuffer<float> out;
  if(edit::stretchAudio(src,p,out).isNotEmpty())return fail(__LINE__);
  const auto expectLength=(int)std::llround(96000*k.stretch);
  const double expectHz=440.0*std::exp2(k.semis/12.0);const int from=out.getNumSamples()/4,n=out.getNumSamples()/2;
  const double hz=frequency(out,0,from,n),hzR=frequency(out,1,from,n);
  const double level=db(rms(out,0,from,n))-db(rms(src,0,24000,48000)),image=db(rms(out,0,from,n))-db(rms(out,1,from,n));
  // Spectral purity: energy of the tone vs everything (Hann-windowed 8192 FFT in the middle).
  juce::dsp::FFT fft(13);std::vector<float> buf(2*8192,0.f);for(int i=0;i<8192;++i)buf[(size_t)i]=out.getSample(0,from+i)*(.5f-.5f*std::cos(2.f*juce::MathConstants<float>::pi*i/8191.f));
  fft.performFrequencyOnlyForwardTransform(buf.data(),true);const int peakBin=(int)std::lround(expectHz/fs*8192);double inPeak=0,total=0;
  for(int b=1;b<4096;++b){const double e=(double)buf[(size_t)b]*buf[(size_t)b];total+=e;if(std::abs(b-peakBin)<=4)inPeak+=e;}
  const double purity=db(std::sqrt(std::max(total-inPeak,1e-30)/total));
  testLogLine("stretch "+String(k.stretch*100,0)+" % pitch "+String(k.semis,1)+" st: length "+String(out.getNumSamples())+" (expect "+String(expectLength)+"), "
   +String(hz,2)+" / "+String(hzR,2)+" Hz (expect "+String(expectHz,2)+"), level "+String(level,2)+" dB, image "+String(image,2)+" dB (expect 6.02), residual "+String(purity,1)+" dB");
  if(out.getNumSamples()!=expectLength)return fail(__LINE__);
  if(std::abs(hz/expectHz-1)>.005||std::abs(hzR/expectHz-1)>.005)return fail(__LINE__);
  if(std::abs(level)>1.0||std::abs(image-6.02)>.3)return fail(__LINE__);
  if(purity>-30)return fail(__LINE__);
 }
 // Identity is a copy.
 {ClipProcessing p;AudioBuffer<float> out;if(edit::stretchAudio(src,p,out).isNotEmpty()||out.getNumSamples()!=96000)return fail(__LINE__);
  for(int c=0;c<2;++c)for(int i=0;i<96000;i+=97)if(out.getSample(c,i)!=src.getSample(c,i))return fail(__LINE__);}
 // Warp markers: hits every 0.5 s; markers move 1.0 s -> 1.2 s and 2.0 s -> 2.0 s; each hit lands where the map says.
 juce::Random rnd(7);std::vector<int> at;for(int k=0;k<8;++k)at.push_back(12000+k*24000);
 const auto drums=hits(4*48000,at,rnd);
 {
  ClipProcessing p;p.warp={{48000,57600},{96000,96000}};AudioBuffer<float> out;if(edit::stretchAudio(drums,p,out).isNotEmpty())return fail(__LINE__);
  std::vector<double> expected;for(auto t:at)expected.push_back(warpForward(p,(double)t));
  const auto found=edit::detectTransients(out);const int worst=worstMatch(found,expected);
  testLogLine("warp markers: "+String((int)found.size())+" of "+String((int)expected.size())+" hits, worst placement "+String(worst)+" frames; found "+countsLine(found));
  if(worst<0||worst>96)return fail(__LINE__);    // within 2 ms
 }
 // Tempo sync: 120 BPM source (a hit every beat) to a map of 100 BPM with 140 BPM from bar 3.
 {
  TempDir d;const auto f=d.file("beats120.wav");std::vector<int> beats;for(int k=0;k<16;++k)beats.push_back(k*24000);
  auto a=hits(16*24000,beats,rnd);if(!writeWav(f,a))return fail(__LINE__);
  launch::TempoMap map;map.bpm=100;map.beatsPerBar=4;map.count=1;map.changes[0]={3,140.0,4};
  AudioClip c=clipOf(f,16*24000),synced;if(edit::tempoSync(c,16*24000,120.0,map,synced).isNotEmpty())return fail(__LINE__);
  juce::AudioFormatManager formats;formats.registerBasicFormats();
  if(edit::renderClipProcessing(formats,synced).isNotEmpty()||synced.source!=f||synced.file==f)return fail(__LINE__);
  AudioBuffer<float> out;if(!play(formats,one(synced),0,(int)synced.length,out))return fail(__LINE__);
  std::vector<double> expected;for(int k=0;k<16;++k){const double t=edit::secondsAtBeats(map,(double)k)*fs;if(t<synced.length-2400)expected.push_back(t);}
  auto found=edit::detectTransients(out);while(found.size()>expected.size())found.pop_back();
  const int worst=worstMatch(found,expected);
  String exp;for(auto x:expected)exp<<String((int)x)<<" ";
  testLogLine("tempo sync 120 -> 100/140 BPM: "+String((int)synced.processing.warp.size())+" warp markers, length "+String(synced.length)+", worst beat placement "+String(worst)+" frames; found "+countsLine(found)+"; expected "+exp);
  if(worst<0||worst>96)return fail(__LINE__);
 }
 // Invalid requests are refused with a reason.
 {ClipProcessing p;p.stretch=5;if(processingError(p,1000).isEmpty())return fail(__LINE__);p.stretch=1;p.warp={{100,50},{90,80}};if(processingError(p,1000).isEmpty())return fail(__LINE__);}
 return true;
}

inline bool testEditTransients(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 juce::Random rnd(11);std::vector<int> at{4000,17000,29500,44100,52000,71000,90001,101234,130000,151111};
 const auto a=hits(170000,at,rnd);
 const auto found=edit::detectTransients(a);std::vector<double> expected(at.begin(),at.end());
 const int worst=worstMatch(found,expected);
 testLogLine("transients: "+String((int)found.size())+" of "+String((int)at.size())+", worst error "+String(worst)+" frames; found "+countsLine(found));
 if(worst<0||worst>48)return fail(__LINE__);   // 1 ms
 // Quiet material (noise floor only) produces no transients.
 {auto quiet=make(1,96000,[&](int,int){return .001f*(rnd.nextFloat()*2.f-1.f);});if(!edit::detectTransients(quiet).empty())return fail(__LINE__);}
 // Through the editor commands: detect, then split at transients.
 TempDir d;const auto f=d.file("hits.wav");if(!writeWav(f,a))return fail(__LINE__);const auto before=sha(f);
 auto e=std::make_unique<Engine>();edit::Commands cmd(*e);
 if(e->setTimeline(one(clipOf(f,170000,48000)),0).isNotEmpty())return fail(__LINE__);
 edit::Request r;r.track=0;r.clip=0;
 if(cmd.run(edit::cmdDetectTransients,r).isNotEmpty()||!waitJobs(*e,cmd)||cmd.lastResult.isNotEmpty())return fail(__LINE__);
 auto s=e->timelineSession();if(s.tracks[0].clips[0].transients.size()!=at.size())return fail(__LINE__);
 if(cmd.run(edit::cmdSplitTransients,r).isNotEmpty())return fail(__LINE__);
 s=e->timelineSession();if(s.tracks[0].clips.size()!=at.size()+1)return fail(__LINE__);
 for(std::size_t k=1;k<s.tracks[0].clips.size();++k){const auto& c=s.tracks[0].clips[k];if(c.start!=48000+c.offset||std::abs((double)c.offset-(double)at[k-1])>48)return fail(__LINE__);}
 // Quantise: hits off a 120 BPM 1/16 grid by up to 20 ms move onto it.
 {
  std::vector<int> loose,grid;for(int k=0;k<12;++k){const int g=6000+k*6000*2;grid.push_back(g);loose.push_back(g+(int)((k%2?1:-1)*(240+60*k%960)));}
  auto q=hits(170000,loose,rnd);const auto qf=d.file("loose.wav");if(!writeWav(qf,q))return fail(__LINE__);
  auto e2=std::make_unique<Engine>();e2->projectBpm=120;edit::Commands c2(*e2);if(e2->setTimeline(one(clipOf(qf,170000)),0).isNotEmpty())return fail(__LINE__);
  edit::Request rq;rq.track=0;rq.clip=0;rq.value=.25;if(c2.run(edit::cmdQuantise,rq).isNotEmpty()||!waitJobs(*e2,c2)||c2.lastResult.isNotEmpty())return fail(__LINE__);
  juce::AudioFormatManager formats;formats.registerBasicFormats();AudioBuffer<float> out;if(!play(formats,e2->timelineSession(),0,160000,out))return fail(__LINE__);
  auto qfound=edit::detectTransients(out);std::vector<double> qexp(grid.begin(),grid.end());while(qfound.size()>qexp.size())qfound.pop_back();
  const int qworst=worstMatch(qfound,qexp);testLogLine("quantise 1/16 at 120 BPM: worst "+String(qworst)+" frames after, up to 1000 before");
  if(qworst<0||qworst>96)return fail(__LINE__);
 }
 if(sha(f)!=before)return fail(__LINE__);
 return true;
}

inline bool testEditClipOps(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 TempDir d;juce::AudioFormatManager formats;formats.registerBasicFormats();juce::Random rnd(3);
 const int n=48000;const auto noise=make(2,n,[&](int i,int c){return .25f*(rnd.nextFloat()*2.f-1.f)*(c?.5f:1.f)+(i==0?0.f:0.f);});
 const auto f=d.file("noise.wav");if(!writeWav(f,noise))return fail(__LINE__);const auto original=sha(f);
 // Reverse: sample-exact mirror of the window.
 {AudioClip c=clipOf(f,20000);c.offset=1000;c.reverse=true;AudioBuffer<float> out;if(!play(formats,one(c),0,20000,out))return fail(__LINE__);
  for(int i=0;i<20000;++i)for(int ch=0;ch<2;++ch)if(std::abs(out.getSample(ch,i)-noise.getSample(ch,1000+20000-1-i))>1e-6f)return fail(__LINE__);}
 // Clip gain envelope (times clip gain), sample-exact.
 {AudioClip c=clipOf(f,n);c.gain=.5f;c.gainEnvelope={{0,1.f},{24000,2.f},{47999,0.f}};AudioBuffer<float> out;if(!play(formats,one(c),0,n,out))return fail(__LINE__);
  for(int i=0;i<n;i+=7)for(int ch=0;ch<2;++ch)if(std::abs(out.getSample(ch,i)-noise.getSample(ch,i)*.5f*automationAt(c.gainEnvelope,i,1.f))>1e-6f)return fail(__LINE__);}
 // Equal-power fade: half-way through the fade the gain is sin(pi/4).
 {const auto dc=make(1,n,[](int,int){return .5f;});const auto df=d.file("dc.wav");if(!writeWav(df,dc))return fail(__LINE__);
  AudioClip c=clipOf(df,n);c.fadeIn=4800;c.fadeCurve=fadeEqualPower;AudioBuffer<float> out;if(!play(formats,one(c),0,n,out))return fail(__LINE__);
  if(std::abs(out.getSample(0,2400)-.5f*std::sin(juce::MathConstants<float>::pi/4))>1e-5f||out.getSample(0,0)!=0.f||std::abs(out.getSample(0,10000)-.5f)>1e-6f)return fail(__LINE__);
  c.fadeCurve=fadeSCurve;if(!play(formats,one(c),0,n,out)||std::abs(out.getSample(0,2400)-.25f)>1e-5f)return fail(__LINE__);
  // Automatic crossfade: two overlapping clips of uncorrelated noise keep the level across the overlap (+/-1.5 dB),
  // and the de-click fade starts each clip from silence.
  const auto f2=d.file("noise2.wav");const auto noise2=make(2,n,[&](int,int c){return .25f*(rnd.nextFloat()*2.f-1.f)*(c?.5f:1.f);});if(!writeWav(f2,noise2))return fail(__LINE__);
  TimelineSession s;TimelineTrack t;t.autoCrossfade=true;t.clips.push_back(clipOf(f,30000));t.clips.push_back(clipOf(f2,30000,24000));s.tracks.push_back(t);
  if(!play(formats,s,0,54000,out))return fail(__LINE__);
  const double ref=db(rms(noise,0,0,6000));double worstDev=0;for(int w=24000;w<30000;w+=1500)worstDev=std::max(worstDev,std::abs(db(rms(out,0,w,1500))-ref));
  testLogLine("automatic crossfade: level deviation over the overlap "+String(worstDev,2)+" dB");
  if(worstDev>1.5||out.getSample(0,0)!=0.f||std::abs(out.getSample(0,10))>std::abs(noise.getSample(0,10))*.2f)return fail(__LINE__);
  // Without automatic crossfades (earlier projects) the clips simply sum: unchanged behaviour.
  s.tracks[0].autoCrossfade=false;if(!play(formats,s,0,54000,out))return fail(__LINE__);
  if(std::abs(out.getSample(0,25000)-(noise.getSample(0,25000)+noise2.getSample(0,1000)))>1e-6f)return fail(__LINE__);
  // Manual crossfade between abutting clips: overlap of 4800 created, equal-power curve.
  TimelineSession m;TimelineTrack mt;auto a=clipOf(f,20000);auto b=clipOf(f2,20000,20000);b.offset=10000;mt.clips={a,b};m.tracks.push_back(mt);
  if(edit::crossfade(formats,m,0,0,1,4800,fadeEqualPower).isNotEmpty())return fail(__LINE__);
  const auto& x=m.tracks[0].clips[0];const auto& y=m.tracks[0].clips[1];
  if(x.start+x.length-y.start!=4800||x.fadeOut!=4800||y.fadeIn!=4800||x.fadeCurve!=fadeEqualPower)return fail(__LINE__);
  if(!play(formats,m,0,40000,out))return fail(__LINE__);
  const int mid=(int)(y.start+2400);const float wantA=noise.getSample(0,mid)*fadeShape(fadeEqualPower,(float)(x.length-1-mid)/4800.f),wantB=noise2.getSample(0,(int)(y.offset+(mid-y.start)))*fadeShape(fadeEqualPower,(float)(mid-y.start)/4800.f);
  if(std::abs(out.getSample(0,mid)-(wantA+wantB))>1e-5f)return fail(__LINE__);
 }
 // Normalise (clip gain only) and silence removal through the editor commands.
 auto e=std::make_unique<Engine>();edit::Commands cmd(*e);
 {const auto quiet=make(1,n*3,[n](int i,int){return (i<n||i>=2*n)?sine(330,i,.25f):0.f;});const auto qf=d.file("parts.wav");if(!writeWav(qf,quiet))return fail(__LINE__);
  TimelineSession s=one(clipOf(qf,n*3));if(e->setTimeline(s,0).isNotEmpty())return fail(__LINE__);
  edit::Request r;r.track=0;r.clip=0;r.value=-1;if(cmd.run(edit::cmdNormalise,r).isNotEmpty()||!waitJobs(*e,cmd)||cmd.lastResult.isNotEmpty())return fail(__LINE__);
  auto now=e->timelineSession();AudioBuffer<float> out;if(!play(formats,now,0,n*3,out))return fail(__LINE__);
  const float peak=out.getMagnitude(0,0,n*3);testLogLine("normalise: clip gain "+String(now.tracks[0].clips[0].gain,4)+", peak "+String(db(peak),3)+" dBFS");
  if(std::abs(db(peak)+1.0)>.02)return fail(__LINE__);
  r.value=-50;r.flag=false;if(cmd.run(edit::cmdRemoveSilence,r).isNotEmpty()||!waitJobs(*e,cmd)||cmd.lastResult.isNotEmpty())return fail(__LINE__);
  now=e->timelineSession();const auto& v=now.tracks[0].clips;
  if(v.size()!=2||v[0].start!=0||std::abs((double)(v[0].length-(n+960)))>480||std::abs((double)(v[1].start-(2*n-960)))>480)return fail(__LINE__);
  // Undo restores the single clip; close-gaps variant pulls the second part to the first's end.
  if(e->undoRedo(true).isNotEmpty()||e->timelineSession().tracks[0].clips.size()!=1)return fail(__LINE__);
  r.flag=true;if(cmd.run(edit::cmdRemoveSilence,r).isNotEmpty()||!waitJobs(*e,cmd))return fail(__LINE__);
  now=e->timelineSession();if(now.tracks[0].clips.size()!=2||now.tracks[0].clips[1].start!=now.tracks[0].clips[0].start+now.tracks[0].clips[0].length)return fail(__LINE__);
  if(sha(qf).isEmpty())return fail(__LINE__);
 }
 // Reverse through the command path, then refusal during arrangement playback (nothing changes). Phase 12: not by LIVE.
 {if(e->setTimeline(one(clipOf(f,n)),0).isNotEmpty())return fail(__LINE__);edit::Request r;r.track=0;r.clip=0;
  if(cmd.run(edit::cmdReverse,r).isNotEmpty()||!e->timelineSession().tracks[0].clips[0].reverse)return fail(__LINE__);
  const auto before=describe(e->timelineSession());const auto undoCount=e->editHistory.undoCount();e->transport.start();if(!e->transport.isPlaying())return fail(__LINE__);
  if(cmd.run(edit::cmdReverse,r).isEmpty()||cmd.run(edit::cmdNormalise,r).isEmpty()||e->undoRedo(true).isEmpty())return fail(__LINE__);
  e->transport.stop();if(describe(e->timelineSession())!=before||e->editHistory.undoCount()!=undoCount)return fail(__LINE__);}
 if(sha(f)!=original)return fail(__LINE__);   // the original file was never written
 return true;
}

inline bool testEditTakes(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 TempDir d;juce::AudioFormatManager formats;formats.registerBasicFormats();
 // One cycle recording: 3 passes of a 2 s loop (300, 500, 700 Hz) plus 0.6 s of a fourth (dropped: under half a loop).
 const int loop=96000;const double tones[]{300,500,700,900};
 const auto rec=make(1,loop*3+28800,[&](int i,int){return sine(tones[i/loop],i,.4f);});const auto f=d.file("cycle.wav");if(!writeWav(f,rec))return fail(__LINE__);const auto original=sha(f);
 auto takes=edit::takesFromCycle(f,rec.getNumSamples(),48000,48000,loop,"Vox");
 if(takes.size()!=3||takes[2].offset!=2*loop||takes[0].start!=48000)return fail(__LINE__);
 auto e=std::make_unique<Engine>();edit::Commands cmd(*e);TimelineSession s;TimelineTrack t;t.name="Vox";s.tracks.push_back(t);if(e->setTimeline(s,0).isNotEmpty())return fail(__LINE__);
 edit::Request r;r.track=0;r.file=f;r.at=48000;r.from=48000;r.to=48000+loop;
 if(cmd.run(edit::cmdCycleTakes,r).isNotEmpty())return fail(__LINE__);
 auto now=e->timelineSession();if(now.tracks[0].takes.size()!=3||now.tracks[0].comp.size()!=1||now.tracks[0].comp[0].take!=2)return fail(__LINE__);
 AudioBuffer<float> out;if(!play(formats,now,48000,loop,out))return fail(__LINE__);
 if(std::abs(frequency(out,0,4800,86400)-700)>1)return fail(__LINE__);   // last take wins
 // Comp: take 1 (300 Hz) for 0.5-1.0 s of the loop, take 2 (500 Hz) for 1.5-2.0 s.
 r.take=0;r.from=48000+24000;r.to=48000+48000;if(cmd.run(edit::cmdCompTake,r).isNotEmpty())return fail(__LINE__);
 r.take=1;r.from=48000+72000;r.to=48000+96000;if(cmd.run(edit::cmdCompTake,r).isNotEmpty())return fail(__LINE__);
 now=e->timelineSession();if(now.tracks[0].comp.size()!=4||now.tracks[0].takes.size()!=3)return fail(__LINE__);
 if(!play(formats,now,48000,loop,out))return fail(__LINE__);
 const double a=frequency(out,0,1000,20000),b=frequency(out,0,26000,20000),c=frequency(out,0,50000,20000),dd=frequency(out,0,74000,20000);
 testLogLine("comp: "+String(a,1)+" / "+String(b,1)+" / "+String(c,1)+" / "+String(dd,1)+" Hz (expect 700 / 300 / 700 / 500)");
 if(std::abs(a-700)>1||std::abs(b-300)>1||std::abs(c-700)>1||std::abs(dd-500)>1)return fail(__LINE__);
 // Seams are equal-power crossfades (compFade 480): no step larger than the tones' own slope.
 float worstStep=0;for(int i=1;i<loop;++i)worstStep=std::max(worstStep,std::abs(out.getSample(0,i)-out.getSample(0,i-1)));
 const float maxSlope=(float)(.4*2*juce::MathConstants<double>::pi*700/fs)*1.6f;
 testLogLine("comp seams: largest sample step "+String(worstStep,4)+" (tone slope limit "+String(maxSlope,4)+")");
 if(worstStep>maxSlope)return fail(__LINE__);
 // Undo walks back the comp choices; the takes stay.
 if(e->undoRedo(true).isNotEmpty()||e->timelineSession().tracks[0].comp.size()!=3||e->timelineSession().tracks[0].takes.size()!=3)return fail(__LINE__);
 // Adding a single file as a take keeps every earlier take.
 const auto extra=d.file("extra.wav");if(!writeWav(extra,make(1,48000,[](int i,int){return sine(200,i);})))return fail(__LINE__);
 r.file=extra;r.at=48000;if(cmd.run(edit::cmdAddTake,r).isNotEmpty()||e->timelineSession().tracks[0].takes.size()!=4)return fail(__LINE__);
 if(sha(f)!=original)return fail(__LINE__);
 return true;
}

inline bool testEditSpectral(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 juce::Random rnd(5);
 const auto mix=make(2,144000,[](int i,int c){return sine(500,i,.3f)+sine(3000,i,c?.1f:.2f);});
 // Reconstruction: a 0 dB "edit" goes through the whole STFT path and returns the input.
 {ClipProcessing p;p.cuts={{0,1000,100,200,0.f}};AudioBuffer<float> out;if(edit::spectralProcess(mix,p,out).isNotEmpty())return fail(__LINE__);
  float worst=0;for(int c=0;c<2;++c)for(int i=0;i<144000;++i)worst=std::max(worst,std::abs(out.getSample(c,i)-mix.getSample(c,i)));
  testLogLine("spectral reconstruction error "+String(db(worst),1)+" dBFS");if(worst>1e-4f)return fail(__LINE__);}
 // Band cut 2.5-3.5 kHz at -40 dB between 1.0 and 2.0 s.
 {ClipProcessing p;p.cuts={{48000,48000,2500.f,3500.f,-40.f}};AudioBuffer<float> out;if(edit::spectralProcess(mix,p,out).isNotEmpty())return fail(__LINE__);
  const double cut=db(tone(out,0,60000,24000,3000))-db(tone(mix,0,60000,24000,3000)),keep=db(tone(out,0,60000,24000,500))-db(tone(mix,0,60000,24000,500)),
   outside=db(tone(out,0,4000,24000,3000))-db(tone(mix,0,4000,24000,3000));
  testLogLine("spectral cut: 3 kHz "+String(cut,1)+" dB inside, "+String(outside,2)+" dB outside; 500 Hz "+String(keep,2)+" dB");
  if(cut>-30||std::abs(keep)>.5||std::abs(outside)>.5)return fail(__LINE__);}
 // Noise reduction: white noise everywhere, a 1 kHz tone from 1 to 3 s.
 const auto noisy=make(1,192000,[&](int i,int){return .01f*(rnd.nextFloat()*2.f-1.f)+(i>=48000&&i<144000?sine(1000,i,.3f):0.f);});
 for(const bool automatic:{false,true}){
  ClipProcessing p;p.denoiseDb=20.f;if(!automatic){p.noiseStart=0;p.noiseLength=43200;}AudioBuffer<float> out;if(edit::spectralProcess(noisy,p,out).isNotEmpty())return fail(__LINE__);
  const double reduction=db(rms(out,0,9600,28800))-db(rms(noisy,0,9600,28800)),toneChange=db(tone(out,0,72000,48000,1000))-db(tone(noisy,0,72000,48000,1000));
  testLogLine(String("noise reduction (")+(automatic?"automatic":"profiled")+" profile, 20 dB): noise "+String(reduction,1)+" dB, tone "+String(toneChange,2)+" dB");
  if(reduction>-12||std::abs(toneChange)>1.0)return fail(__LINE__);
 }
 return true;
}

inline bool testEditAudioToMidi(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 TempDir d;
 struct N{int pitch;int start,end;};const std::vector<N> melody{{69,0,24000},{72,24000,48000},{76,48000,72000},{67,96000,124800}};
 auto a=make(1,140000,[&](int i,int){for(auto& n:melody)if(i>=n.start&&i<n.end){const float env=std::min({1.f,(float)(i-n.start)/240.f,(float)(n.end-1-i)/240.f});return env*sine(440.0*std::exp2((n.pitch-69)/12.0),i,.5f);}return 0.f;});
 const auto f=d.file("melody.wav");if(!writeWav(f,a))return fail(__LINE__);
 auto e=std::make_unique<Engine>();edit::Commands cmd(*e);TimelineSession s=one(clipOf(f,140000,48000));s.tracks[0].name="Lead";if(e->setTimeline(s,0).isNotEmpty())return fail(__LINE__);
 edit::Request r;r.track=0;r.clip=0;if(cmd.run(edit::cmdAudioToMidi,r).isNotEmpty()||!waitJobs(*e,cmd)||cmd.lastResult.isNotEmpty())return fail(__LINE__);
 auto now=e->timelineSession();if(now.tracks.size()!=2||now.tracks[1].clips.size()!=0)return fail(__LINE__);
 const auto& notes=now.tracks[1].notes;String line;for(auto& n:notes)line<<n.pitch<<"@"<<String((double)n.start/fs,3)<<"+"<<String((double)n.length/fs,3)<<" ";
 testLogLine("audio to MIDI (melody): "+line);
 if(notes.size()!=melody.size())return fail(__LINE__);
 for(std::size_t k=0;k<notes.size();++k){const auto& n=notes[k];const auto& m=melody[k];
  if(n.pitch!=m.pitch||std::abs((double)(n.start-(48000+m.start)))>1440||std::abs((double)(n.length-(m.end-m.start)))>2880)return fail(__LINE__);}
 // Drums: one note per hit at its position.
 juce::Random rnd(9);std::vector<int> at{6000,30000,51000,77777,99000};auto drums=hits(120000,at,rnd);const auto df=d.file("drums.wav");if(!writeWav(df,drums))return fail(__LINE__);
 s=one(clipOf(df,120000));if(e->setTimeline(s,0).isNotEmpty())return fail(__LINE__);
 if(cmd.run(edit::cmdDrumsToMidi,r).isNotEmpty()||!waitJobs(*e,cmd)||cmd.lastResult.isNotEmpty())return fail(__LINE__);
 now=e->timelineSession();if(now.tracks.size()!=2||now.tracks[1].notes.size()!=at.size())return fail(__LINE__);
 for(std::size_t k=0;k<at.size();++k)if(now.tracks[1].notes[k].pitch!=36||std::abs((double)(now.tracks[1].notes[k].start-at[k]))>240)return fail(__LINE__);
 return true;
}

inline bool testEditWaveform(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 TempDir d;juce::AudioFormatManager formats;formats.registerBasicFormats();
 // Rising-amplitude tone: easy to see a reversal.
 const int n=96000;const auto a=make(1,n,[](int i,int){return (float)i/96000.f*sine(220,i,.9f);});const auto f=d.file("ramp.wav");if(!writeWav(f,a))return fail(__LINE__);
 edit::PeakCache peaks;if(peaks.build(formats,f).isNotEmpty()||peaks.frames!=n)return fail(__LINE__);
 // Columns of the clip as it plays vs min/max of the actually rendered audio, per pixel (bucket-aligned zoom).
 for(const bool reverse:{false,true})for(const bool env:{false,true}){
  AudioClip c=clipOf(f,n);c.reverse=reverse;if(env)c.gainEnvelope={{0,1.f},{48000,.25f},{95999,1.f}};
  AudioBuffer<float> out;if(!play(formats,one(c),0,n,out))return fail(__LINE__);
  const int width=375;const auto cols=edit::clipColumns(c,peaks,0,n,width);if((int)cols.size()!=width)return fail(__LINE__);
  float worst=0;for(int x=0;x<width;++x){const int from=x*256,to=from+256;float lo=0,hi=0;for(int i=from;i<to;++i){lo=std::min(lo,out.getSample(0,i));hi=std::max(hi,out.getSample(0,i));}
   worst=std::max({worst,std::abs(cols[(size_t)x].first-lo),std::abs(cols[(size_t)x].second-hi)});}
  // With an envelope a column scales by the envelope's maximum within it: the error stays within that change.
  testLogLine(String("waveform columns (")+(reverse?"reversed":"forward")+(env?", envelope":"")+"): worst difference to the rendered audio "+String(worst,4));
  if(worst>(env?.02f:1e-5f))return fail(__LINE__);
  if(reverse&&cols.front().second<cols.back().second)return fail(__LINE__);   // loud end drawn first
 }
 // The Timeline editor draws an edited clip (snapshot pixels: waveform colour present, mirrored for reverse).
 auto e=std::make_unique<Engine>();AudioClip c=clipOf(f,n);c.reverse=true;TimelineSession s=one(c);if(e->setTimeline(s,0).isNotEmpty())return fail(__LINE__);
 {
  TimelineEditor ed(*e);ed.setSize(1120,700);ed.syncFromEngineForTest();
  auto img=ed.createComponentSnapshot(ed.getLocalBounds(),true,1.f);
  const juce::Colour wave(0xff9bd5db);int left=0,right=0;
  for(int y=0;y<img.getHeight();++y)for(int x=0;x<img.getWidth();++x)if(img.getPixelAt(x,y)==wave){if(x<300)++left;else if(x<330)++right;}
  testLogLine("editor waveform pixels: "+String(left)+" near the clip start, "+String(right)+" near the end (reversed clip, loud start)");
  if(left==0)return fail(__LINE__);
  // Evidence capture: clip with an envelope and transients next to the reversed one; the Audio edit menu's items.
  AudioClip env=clipOf(f,n,n+24000);env.gainEnvelope={{0,1.f},{30000,.3f},{70000,1.5f},{95999,1.f}};env.transients={12000,40000,70000};env.fadeIn=9600;env.fadeOut=9600;env.fadeCurve=fadeEqualPower;
  auto two=e->timelineSession();two.tracks[0].clips.push_back(env);two.tracks[0].autoCrossfade=true;if(e->setTimeline(two,0).isNotEmpty())return fail(__LINE__);
  ed.syncFromEngineForTest();ed.runEdit(edit::cmdFadeCurve,[]{edit::Request q;q.track=0;q.clip=1;q.value=fadeSCurve;return q;}());
  ed.selectForTest(0,1);img=ed.createComponentSnapshot(ed.getLocalBounds(),true,1.f);
  {juce::PNGImageFormat png;juce::FileOutputStream out(File::getCurrentWorkingDirectory().getChildFile("PulseStudio-UI-AudioEdit.png"));if(out.openedOk()){out.setPosition(0);out.truncate();png.writeImageToStream(img,out);}}
  const auto menu=ed.audioEditMenuForTest();testLogLine("Audio edit menu: "+menu.joinIntoString(" | "));
  for(auto item:{"Reverse","Time & pitch...","Noise reduction...","*Comp: use take for range...","Audio to MIDI (melody)"})if(!menu.contains(item))return fail(__LINE__);   // comp needs takes: disabled here
 }
 // Speed: 2000 columns over a 10-minute file.
 {const int big=48000*600;AudioBuffer<float> longAudio(1,big);for(int i=0;i<big;++i)longAudio.setSample(0,i,sine(100,i,.5f));const auto lf=d.file("long.wav");if(!writeWav(lf,longAudio))return fail(__LINE__);
  edit::PeakCache lp;const double t0=juce::Time::getMillisecondCounterHiRes();if(lp.build(formats,lf).isNotEmpty())return fail(__LINE__);const double t1=juce::Time::getMillisecondCounterHiRes();
  AudioClip lc=clipOf(lf,big);lc.reverse=true;lc.gainEnvelope={{0,1.f},{(Frame)big-1,.5f}};const auto cols=edit::clipColumns(lc,lp,0,big,2000);const double t2=juce::Time::getMillisecondCounterHiRes();
  testLogLine("waveform: peak cache of 10 min "+String(t1-t0,1)+" ms, 2000 columns "+String(t2-t1,2)+" ms, cache "+String((int)(lp.lo.size()*8/1024))+" KB");
  if(cols.size()!=2000||t2-t1>100)return fail(__LINE__);}
 return true;
}

inline bool testEditPlaybackSync(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 TempDir d;juce::AudioFormatManager formats;formats.registerBasicFormats();juce::Random rnd(21);
 // Source at 120 BPM, a hit per beat; project at 96 BPM. Track 1: the synced clip. Track 2: reference hits on the grid.
 std::vector<int> beats;for(int k=0;k<12;++k)beats.push_back(k*24000);const auto src=hits(12*24000,beats,rnd,0.f);const auto f=d.file("loop120.wav");if(!writeWav(f,src))return fail(__LINE__);
 launch::TempoMap map;map.bpm=96;map.beatsPerBar=4;
 AudioClip c=clipOf(f,12*24000,48000),synced;if(edit::tempoSync(c,12*24000,120,map,synced).isNotEmpty()||edit::renderClipProcessing(formats,synced).isNotEmpty())return fail(__LINE__);
 std::vector<int> grid;const double startBeat=edit::beatsAt(map,1.0);for(int k=0;k<12;++k){const double t=edit::secondsAtBeats(map,startBeat+k)*fs;grid.push_back((int)std::llround(t));}
 auto ref=hits(grid.back()+48000,grid,rnd,0.f);const auto rf=d.file("grid.wav");if(!writeWav(rf,ref))return fail(__LINE__);
 // Separate renders of each track, in 256-frame device blocks.
 AudioBuffer<float> a,b;if(!play(formats,one(synced),0,grid.back()+24000,a)||!play(formats,one(clipOf(rf,grid.back()+48000)),0,grid.back()+24000,b))return fail(__LINE__);
 auto fa=edit::detectTransients(a),fb=edit::detectTransients(b);
 int worst=0;if(fa.size()!=fb.size()||fa.size()!=grid.size())return fail(__LINE__);for(std::size_t k=0;k<fa.size();++k)worst=std::max(worst,(int)std::llround(std::abs((double)(fa[k]-fb[k]))));
 testLogLine("playback sync: synced clip vs grid reference, "+String((int)fa.size())+" beats, worst "+String(worst)+" frames ("+String(worst/48.0,2)+" ms)");
 if(worst>96)return fail(__LINE__);
 // Seek: rendering from any position equals the continuous render (processed, reversed and enveloped clips).
 AudioClip edited=synced;edited.reverse=true;edited.gainEnvelope={{0,.2f},{edited.length/2,1.f},{edited.length-1,.6f}};
 TimelineSession s;TimelineTrack t;t.autoCrossfade=true;t.clips={edited};s.tracks.push_back(t);
 AudioBuffer<float> whole,part;if(!play(formats,s,0,200000,whole,512))return fail(__LINE__);
 for(Frame from:{(Frame)48001,(Frame)99999,(Frame)150000}){if(!play(formats,s,from,40000,part,256))return fail(__LINE__);
  for(int i=0;i<40000;++i)for(int ch=0;ch<2;++ch)if(std::abs(part.getSample(ch,i)-whole.getSample(ch,(int)from+i))>1e-6f)return fail(__LINE__);}
 // Clip start is sample-exact: nothing before it, the processed audio from its first frame.
 if(whole.getMagnitude(0,0,48000)!=0.f)return fail(__LINE__);
 return true;
}

struct RecallHost{Engine* e;std::function<juce::String(const juce::File&)> save,load;};
inline bool testEditRecall(const std::function<bool(const std::function<bool(RecallHost&)>&)>& withNewApp){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 TempDir d;juce::AudioFormatManager formats;formats.registerBasicFormats();juce::Random rnd(13);
 edit::cacheOverride()=d.file("cache");struct Reset{~Reset(){edit::cacheOverride()=juce::File{};}}reset;
 const auto f1=d.file("a.wav"),f2=d.file("b.wav"),f3=d.file("take.wav");
 if(!writeWav(f1,make(2,96000,[](int i,int c){return sine(c?330:440,i,.4f);}))||!writeWav(f2,make(1,96000,[&](int,int){return .2f*(rnd.nextFloat()*2.f-1.f);}))||!writeWav(f3,make(1,288000,[](int i,int){return sine(200+100*(i/96000),i,.3f);})))return fail(__LINE__);
 const String h1=sha(f1),h2=sha(f2),h3=sha(f3);
 // Every kind of Phase 7 edit in one arrangement.
 TimelineSession s;
 {TimelineTrack t;t.name="Edited";t.autoCrossfade=true;
  AudioClip a=clipOf(f1,48000);a.reverse=true;a.fadeCurve=fadeSCurve;a.fadeIn=480;a.gainEnvelope={{0,.5f},{24000,1.5f}};a.transients={100,2000};
  ClipProcessing p;p.stretch=1.1;p.pitchSemitones=2;p.cuts={{1000,20000,1000.f,2000.f,-20.f}};p.sourceBpm=118;AudioClip b=edit::withProcessing(clipOf(f1,40000,60000),p);
  if(edit::renderClipProcessing(formats,b).isNotEmpty())return fail(__LINE__);
  ClipProcessing q;q.denoiseDb=12;AudioClip c=edit::withProcessing(clipOf(f2,30000,110000),q);if(edit::renderClipProcessing(formats,c).isNotEmpty())return fail(__LINE__);
  t.clips={a,b,c};s.tracks.push_back(t);}
 {TimelineTrack t;t.name="Takes";if(edit::addTakes(formats,t,edit::takesFromCycle(f3,288000,0,0,96000,"Vox")).isNotEmpty())return fail(__LINE__);edit::setComp(t,0,10000,40000);t.compFade=960;
  if(edit::rebuildComp(formats,t).isNotEmpty())return fail(__LINE__);s.tracks.push_back(t);}
 {TimelineTrack t;t.name="MIDI";t.notes={{1000,2000,60,.5f}};s.tracks.push_back(t);}
 const auto project=d.file("edit.pulse");String savedText;AudioBuffer<float> savedAudio;
 if(!play(formats,s,0,160000,savedAudio))return fail(__LINE__);
 if(!withNewApp([&](RecallHost& h){if(h.e->setTimeline(s,0).isNotEmpty())return fail(__LINE__);savedText=describe(h.e->timelineSession());
   if(h.save(project).isNotEmpty())return fail(__LINE__);
   auto xml=juce::XmlDocument::parse(project);if(!xml||xml->getIntAttribute("version")!=17)return fail(__LINE__);return true;}))return false;
 // Reopen in a new instance with the render cache deleted: renders are re-created, everything matches.
 d.file("cache").deleteRecursively();
 if(!withNewApp([&](RecallHost& h){if(auto error=h.load(project);error.isNotEmpty()){testLogLine("recall load: "+error);return fail(__LINE__);}
   const auto now=h.e->timelineSession();if(describe(now)!=savedText){testLogLine("saved:\n"+savedText+"reopened:\n"+describe(now));return fail(__LINE__);}
   AudioBuffer<float> audio;if(!play(formats,now,0,160000,audio))return fail(__LINE__);
   float worst=0;for(int c=0;c<2;++c)for(int i=0;i<160000;++i)worst=std::max(worst,std::abs(audio.getSample(c,i)-savedAudio.getSample(c,i)));
   testLogLine("recall: arrangement identical, renders re-created, max sample difference "+String(worst,9));
   if(worst>1e-6f||!h.e->timelineSession().tracks[0].clips[1].file.existsAsFile())return fail(__LINE__);
   if(h.e->enabled.load()||h.e->transport.isPlaying())return fail(__LINE__);
   return true;}))return false;
 // Missing original: the project is refused with its name, nothing half-loaded.
 {auto xml=juce::XmlDocument::parse(project);auto text=xml->toString().replace(f2.getFullPathName(),d.file("missing.wav").getFullPathName());const auto broken=d.file("broken.pulse");broken.replaceWithText(text);
  if(!withNewApp([&](RecallHost& h){const auto error=h.load(broken);testLogLine("recall with a missing original: "+error);return error.contains("missing.wav")?true:fail(__LINE__);}))return false;}
 // Format 17 data in a file that claims format 16 is refused (an earlier build's file cannot carry it).
 {auto xml=juce::XmlDocument::parse(project);xml->setAttribute("version",16);const auto old=d.file("old.pulse");if(!xml->writeTo(old))return fail(__LINE__);
  if(!withNewApp([&](RecallHost& h){return h.load(old).isNotEmpty()?true:fail(__LINE__);}))return false;}
 // A project without Phase 7 edits is still written as format 16 (earlier builds open it).
 {TimelineSession plain=one(clipOf(f1,48000));const auto pf=d.file("plain.pulse");
  if(!withNewApp([&](RecallHost& h){if(h.e->setTimeline(plain,0).isNotEmpty()||h.save(pf).isNotEmpty())return fail(__LINE__);auto xml=juce::XmlDocument::parse(pf);return xml&&xml->getIntAttribute("version")==16?true:fail(__LINE__);}))return false;}
 if(sha(f1)!=h1||sha(f2)!=h2||sha(f3)!=h3)return fail(__LINE__);
 return true;
}

inline bool testEditUndo(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 TempDir d;edit::cacheOverride()=d.file("cache");struct Reset{~Reset(){edit::cacheOverride()=juce::File{};}}reset;juce::Random rnd(17);
 std::vector<int> at{4800,30000,60000,90000};auto drums=hits(120000,at,rnd);const auto f=d.file("drums.wav");if(!writeWav(f,drums))return fail(__LINE__);
 const auto f2=d.file("pad.wav");if(!writeWav(f2,make(2,120000,[](int i,int c){return sine(c?261.6:329.6,i,.3f)*((i/24000)%2?1.f:0.f);})))return fail(__LINE__);
 auto e=std::make_unique<Engine>();edit::Commands cmd(*e);
 TimelineSession s;{TimelineTrack t;t.name="Drums";t.clips={clipOf(f,120000)};s.tracks.push_back(t);}{TimelineTrack t;t.name="Pad";t.clips={clipOf(f2,60000),clipOf(f2,60000,60000)};t.clips[1].offset=60000;s.tracks.push_back(t);}
 if(e->setTimeline(s,0).isNotEmpty())return fail(__LINE__);
 std::vector<String> states{describe(e->timelineSession())};std::vector<String> labels;
 auto step=[&](int command,edit::Request r)->bool{if(cmd.run(command,r).isNotEmpty())return false;if(!waitJobs(*e,cmd)||cmd.lastResult.isNotEmpty())return false;
  const auto now=describe(e->timelineSession());if(now==states.back())return false;states.push_back(now);labels.push_back(e->editHistory.undoLabel());return true;};
 edit::Request r;r.track=0;r.clip=0;
 edit::Request pad;pad.track=1;pad.clip=0;
 edit::Request tp=r;tp.processing.stretch=1.2;tp.processing.pitchSemitones=-2;
 edit::Request dn=pad;dn.processing.denoiseDb=10;
 edit::Request sc=pad;sc.processing.cuts={{1000,20000,200.f,400.f,-24.f}};
 edit::Request env=pad;env.at=30000;env.value=.5;
 edit::Request xf=pad;xf.value=4800;xf.value2=fadeSCurve;
 edit::Request comp;comp.track=1;comp.file=f2;comp.at=0;
 const std::vector<std::pair<int,edit::Request>> steps{
  {edit::cmdReverse,pad},{edit::cmdEnvelopePoint,env},{edit::cmdFadeCurve,[&]{auto q=pad;q.value=fadeEqualPower;return q;}()},{edit::cmdAutoCrossfade,pad},{edit::cmdCrossfadeNext,xf},
  {edit::cmdDetectTransients,r},{edit::cmdTimePitch,tp},{edit::cmdNormalise,r},{edit::cmdDenoise,dn},{edit::cmdSpectralCut,sc},{edit::cmdClearProcessing,r},
  {edit::cmdSplitTransients,r},{edit::cmdAudioToMidi,[&]{auto q=pad;q.clip=1;return q;}()},{edit::cmdAddTake,comp},{edit::cmdRemoveSilence,[&]{auto q=r;q.track=1;q.clip=1;q.value=-40;return q;}()}};
 for(std::size_t k=0;k<steps.size();++k)if(!step(steps[k].first,steps[k].second)){testLogLine("undo test: step "+String((int)k)+" ("+edit::commandName(steps[k].first)+") failed: "+cmd.lastResult);return fail(__LINE__);}
 testLogLine("undo test: "+String((int)labels.size())+" edits: "+juce::StringArray([&]{juce::StringArray a;for(auto& l:labels)a.add(l);return a;}()).joinIntoString(", "));
 // Undo walks back every state in order, with the right label; redo walks forward again.
 for(int k=(int)labels.size()-1;k>=0;--k){if(e->editHistory.undoLabel()!=labels[(size_t)k]||e->undoRedo(true).isNotEmpty()||describe(e->timelineSession())!=states[(size_t)k])return fail(__LINE__);}
 if(e->editHistory.canUndo()||!e->editHistory.canRedo())return fail(__LINE__);
 for(std::size_t k=0;k<labels.size();++k){if(e->undoRedo(false).isNotEmpty()||describe(e->timelineSession())!=states[k+1])return fail(__LINE__);}
 // A new edit after undo clears redo.
 if(e->undoRedo(true).isNotEmpty()||!e->editHistory.canRedo())return fail(__LINE__);
 if(cmd.run(edit::cmdReverse,r).isNotEmpty()||e->editHistory.canRedo())return fail(__LINE__);
 // The Timeline editor and the Arrangement page share it: the editor's Undo undoes the command edit.
 {TimelineEditor ed(*e);const auto before=e->editHistory.undoCount();ed.runEdit(edit::cmdReverse,r);if(e->editHistory.undoCount()!=before+1)return fail(__LINE__);}
 // Refused during arrangement playback (no state change; Phase 12: not by LIVE); limits on entries and memory.
 e->transport.start();const auto live=describe(e->timelineSession());if(!e->transport.isPlaying()||e->undoRedo(true).isEmpty()||describe(e->timelineSession())!=live)return fail(__LINE__);e->transport.stop();
 EditHistory h;TimelineSession big;for(int k=0;k<32;++k){TimelineTrack t;for(int c=0;c<200;++c){AudioClip x=clipOf(f,100,c*200);x.gainEnvelope.assign(50,{});for(int p=0;p<50;++p)x.gainEnvelope[(size_t)p]={p,1.f};t.clips.push_back(x);}big.tracks.push_back(t);}
 for(int k=0;k<150;++k)h.push("Edit "+String(k),big);
 testLogLine("history limits: "+String((int)h.undoCount())+" entries, "+String((int)(h.bytes()/1024))+" KB (limit 100 entries / 32 MB)");
 if(h.undoCount()>EditHistory::maxEntries||h.bytes()>EditHistory::maxBytes||h.undoLabel()!="Edit 149")return fail(__LINE__);
 return true;
}

inline bool testEditPerformance(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};
 TempDir d;juce::AudioFormatManager formats;formats.registerBasicFormats();juce::Random rnd(19);
 // Offline render speed and memory: 60 s stereo, stretch 110 % and +2 semitones.
 const int n=48000*60;auto src=make(2,n,[&](int i,int c){return sine(220*(c+1),i,.3f)+.05f*(rnd.nextFloat()*2.f-1.f);});
 const auto f=d.file("minute.wav");if(!writeWav(f,src))return fail(__LINE__);src.setSize(1,1);
 edit::cacheOverride()=d.file("cache");struct Reset{~Reset(){edit::cacheOverride()=juce::File{};}}reset;
 const auto rss0=platform::residentKb();const double cpu0=platform::processCpuSeconds(),wall0=juce::Time::getMillisecondCounterHiRes();
 // Resident memory sampled every 5 ms while the render runs (the process peak may already be higher from earlier tests).
 std::atomic<bool> sampling{true};std::atomic<long long> highest{rss0};
 std::thread sampler([&]{while(sampling.load()){const auto r=platform::residentKb();if(r>highest.load())highest=r;std::this_thread::sleep_for(std::chrono::milliseconds(5));}});
 ClipProcessing p;p.stretch=1.1;p.pitchSemitones=2;juce::File out;const auto error=edit::renderProcessed(formats,f,p,out);
 sampling=false;sampler.join();if(error.isNotEmpty())return fail(__LINE__);
 const double cpu=platform::processCpuSeconds()-cpu0,wall=(juce::Time::getMillisecondCounterHiRes()-wall0)/1000.0;
 const auto rss1=platform::residentKb(),peak0=rss0,peak1=std::max(highest.load(),platform::residentKb());
 const double factor=60.0/std::max(1e-3,wall);
 testLogLine("render 60 s stereo (stretch 110 %, +2 st): "+String(wall,2)+" s wall, "+String(cpu,2)+" s CPU = "+String(factor,1)+"x realtime; RSS "+String(rss0/1024)+" -> "+String(rss1/1024)+" MB, highest during render +"+String(std::max<long long>(0,peak1-peak0)/1024)+" MB");
 if(factor<2.0)return fail(__LINE__);
 if(peak1>0&&peak0>0&&peak1-peak0>400*1024)return fail(__LINE__);   // peak growth under 400 MB for a minute of stereo
 // Leak check: allocators (notably macOS, and glibc thread arenas) keep freed pages resident, so RSS can stay raised
 // after a render. Two more different renders must settle: the last one may not grow RSS further.
 {long long after[3]={rss1,0,0};for(int k=1;k<3;++k){ClipProcessing p2=p;p2.pitchSemitones=2.0+k;juce::File out2;if(edit::renderProcessed(formats,f,p2,out2).isNotEmpty())return fail(__LINE__);after[k]=platform::residentKb();}
  testLogLine("repeat renders: RSS "+String(after[0]/1024)+" -> "+String(after[1]/1024)+" -> "+String(after[2]/1024)+" MB");
  if(rss0>0&&after[2]>0&&std::max(after[1],after[2])-rss0>256*1024)return fail(__LINE__);   // retained across renders stays bounded
  if(after[1]>0&&after[2]>0&&after[2]-after[1]>16*1024)return fail(__LINE__);}             // no steady growth per render (no leak)
 // Playback cost: 8 tracks with reverse, envelopes and automatic crossfades vs the same plain tracks (512-frame blocks).
 auto session=[&](bool edited){TimelineSession s;for(int k=0;k<8;++k){TimelineTrack t;t.autoCrossfade=edited;for(int c=0;c<4;++c){AudioClip x=clipOf(f,48000*10,(Frame)c*48000*9);x.offset=(Frame)k*48000;
   if(edited){x.reverse=(c%2)==1;x.gainEnvelope={{0,.5f},{240000,1.f},{479999,.7f}};x.fadeCurve=fadeEqualPower;x.fadeIn=x.fadeOut=4800;}t.clips.push_back(x);}s.tracks.push_back(t);}return s;};
 auto cost=[&](const TimelineSession& s){String error;auto src2=TimelineSource::create(formats,s,error);if(!src2)return -1.0;AudioBuffer<float> b(2,512);src2->prepareToPlay(512,fs);src2->setNextReadPosition(48000*8);
  for(int k=0;k<50;++k)src2->getNextAudioBlock({&b,0,512});const auto t0=juce::Time::getHighResolutionTicks();for(int k=0;k<400;++k)src2->getNextAudioBlock({&b,0,512});
  return 1e6*juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks()-t0)/400.0;};
 const double plain=cost(session(false)),edited=cost(session(true));
 testLogLine("playback (read-ahead) 8 tracks: "+String(plain,1)+" us/block plain, "+String(edited,1)+" us/block with reverse + envelopes + crossfades; block 10667 us");
 if(plain<0||edited<0||edited>2600)return fail(__LINE__);   // under a quarter of the block period on a CI VM
 return true;
}

inline bool testEditIsolation(){
 using namespace edittest;auto fail=[](int line){return testFailure(__FILE__,line);};using namespace pdctest;
 TempDir d;edit::cacheOverride()=d.file("cache");struct Reset{~Reset(){edit::cacheOverride()=juce::File{};}}reset;
 auto tB=std::make_unique<Bench>(3),uB=std::make_unique<Bench>(3);if(!tB->ready||!uB->ready)return fail(__LINE__);
 for(auto* b:{tB.get(),uB.get()}){Engine& x=b->e;broadcastOn(x,0);x.ch[1].bus=1;if(!x.setControlRoomPair(cr::speakerA,7))return fail(__LINE__);x.monitorSource=Engine::monitorMain;
  if(addTrack(x,3,1)<0)return fail(__LINE__);b->amp[0]=.2f;b->amp[1]=.15f;b->amp[2]=.1f;b->amp[3]=.12f;}
 Engine& u=uB->e;
 const auto f=d.file("long.wav");if(!writeWav(f,make(2,48000*20,[](int i,int c){return sine(c?300:200,i,.3f);})))return fail(__LINE__);
 if(u.setTimeline(one(clipOf(f,48000*20)),0).isNotEmpty())return fail(__LINE__);
 edit::Commands cmd(u);edit::Request r;r.track=0;r.clip=0;r.processing.stretch=1.3;r.processing.pitchSemitones=3;
 // Start a heavy render while LIVE is off, then go LIVE on both engines while it runs.
 if(cmd.run(edit::cmdTimePitch,r).isNotEmpty()||!cmd.busy())return fail(__LINE__);
 const auto before=describe(u.timelineSession());const auto history=u.editHistory.undoCount();
 for(auto* b:{tB.get(),uB.get()})b->e.enabled=true;
 int blocks=0;bool same=true;
 while(cmd.busy()&&blocks<20000){tB->run();uB->run();++blocks;for(int o:{0,1,2,3,14,15})same=same&&routetest::same(tB->out,uB->out,o);
  // Phase 12: no LIVE mode. The refusal of edits during arrangement playback is covered by testEditClipOps / testEditUndo;
  // starting the transport here would play the arrangement into this engine's outputs.
  cmd.poll();}
 for(int k=0;k<50;++k){tB->run();uB->run();for(int o:{0,1,2,3,14,15})same=same&&routetest::same(tB->out,uB->out,o);}
 testLogLine("isolation: "+String(blocks)+" running-engine blocks while rendering, outputs (Main, Broadcast, Control Room) "+(same?"bit-identical":"DIFFERENT")+"; result: "+cmd.lastResult);
 if(!same||blocks>=20000)return fail(__LINE__);
 // Phase 12: with no LIVE mode the finished render is applied while audio runs; live outputs stayed bit-identical above.
 if(describe(u.timelineSession())==before||u.editHistory.undoCount()!=history+1||cmd.lastResult.contains("nothing was applied"))return fail(__LINE__);
 // Nothing armed or switched by editing.
 if(!u.enabled.load()||u.transport.isPlaying()||u.auxPair[1].load()!=2||u.busDirect[0].first.load()!=-1)return fail(__LINE__);
 // Job throttling while live: a job does at most ~2 ms of work between 2 ms pauses.
 {edit::JobContext ctx;ctx.live=[]{return true;};const double t0=juce::Time::getMillisecondCounterHiRes();int pauses=0;
  for(int k=0;k<200;++k){const double a=juce::Time::getMillisecondCounterHiRes();while(juce::Time::getMillisecondCounterHiRes()-a<.1){}const double b=juce::Time::getMillisecondCounterHiRes();ctx.step(0.f);if(juce::Time::getMillisecondCounterHiRes()-b>1.0)++pauses;}
  const double total=juce::Time::getMillisecondCounterHiRes()-t0;testLogLine("job courtesy while live: "+String(pauses)+" pauses in "+String(total,1)+" ms of 20 ms work");if(pauses<3)return fail(__LINE__);}
 return true;
}
}
