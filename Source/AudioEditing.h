#pragma once
// Phase 7 (ED-P7-01) advanced audio editing engine. Offline (never in the audio callback):
//  - elastic time stretch with independent pitch: phase vocoder (2048 / 512, Hann) with identity phase locking,
//    a shared stereo phase (no image drift) and transient phase reset that lands each attack at its exact
//    stretched position; pitch by stretch + band-limited (windowed sinc) resampling;
//  - warp markers and tempo sync (piecewise stretch over the project tempo map);
//  - transient detection (log spectral flux, adaptive threshold, sample-refined onsets);
//  - spectral editing (time/frequency rectangles) and noise reduction (profiled spectral gating with
//    temporal and frequency smoothing);
//  - analysis for normalise, silence removal and audio-to-MIDI (YIN pitch, drum hits);
//  - multi-take / comp, crossfade and clip operations on the arrangement description;
//  - waveform peaks that show the realtime edits (reverse, gain envelope, fades).
// Results are written to a render cache; original files are only ever opened for reading.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_cryptography/juce_cryptography.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <complex>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include "TimelineSource.h"
#include "EditHistory.h"
#include "LaunchQuantize.h"
namespace pulse::edit {
using juce::AudioBuffer;
inline constexpr int fftOrder=11,fftSize=1<<fftOrder,hop=fftSize/4;
inline constexpr Frame maxProcessFrames=(Frame)(20*60*timelineRate);   // 20 minutes per processed clip
inline constexpr int algorithmVersion=1;                                // part of the render cache key

// ---- Job context: cancellation, progress and live-service courtesy -------------------------------------------
struct JobContext {
 std::atomic<bool> cancel{false};
 std::atomic<float> progress{0.f};
 std::function<bool()> live;   // true while live audio runs: the job then works at most half the time
 double busySince=0;
 // Called between work chunks. Returns false when the job was cancelled.
 bool step(float fraction){
  progress.store(std::clamp(fraction,0.f,1.f),std::memory_order_relaxed);
  if(live&&live()){
   const double now=juce::Time::getMillisecondCounterHiRes();
   if(busySince==0)busySince=now;else if(now-busySince>2.0){juce::Thread::sleep(2);busySince=juce::Time::getMillisecondCounterHiRes();}
  }
  return !cancel.load(std::memory_order_relaxed);
 }
};

// ---- Band-limited resampler (Lanczos-windowed sinc, anti-aliased when reading faster) ---------------------------
inline void resample(const float* in,Frame inLength,double ratio,float* out,Frame outLength){
 const double cutoff=std::min(1.0,1.0/ratio);constexpr int lobes=16;const int half=(int)std::ceil(lobes/cutoff);
 for(Frame n=0;n<outLength;++n){
  const double centre=(double)n*ratio;const Frame first=(Frame)std::floor(centre)-half+1,last=(Frame)std::floor(centre)+half;
  double acc=0,weight=0;
  for(Frame k=first;k<=last;++k){
   const double d=(centre-(double)k)*cutoff;double s=1.0;
   if(std::abs(d)>1e-12){const double pd=juce::MathConstants<double>::pi*d;s=std::sin(pd)/pd*(std::abs(d)<lobes?std::sin(pd/lobes)/(pd/lobes):0.0);}
   weight+=s;if(k>=0&&k<inLength)acc+=s*in[k];
  }
  out[n]=(float)(weight>1e-9?acc/weight:0.0);
 }
}

// ---- Audio in / out --------------------------------------------------------------------------------------------
// Whole file at the 48 kHz project clock (band-limited resampling when the file rate differs), 1 or 2 channels.
inline juce::String loadAudio(juce::AudioFormatManager& formats,const juce::File& file,AudioBuffer<float>& out){
 std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(file));
 if(!r||r->numChannels<1||r->numChannels>2||!std::isfinite(r->sampleRate)||r->sampleRate<8000||r->sampleRate>384000||r->lengthInSamples<=0)return "Cannot read "+file.getFileName();
 const Frame frames=TimelineSession::duration(*r);if(frames>maxProcessFrames)return "Processed editing is limited to 20 minutes per clip.";
 const int channels=(int)r->numChannels;
 if(std::abs(r->sampleRate-timelineRate)<1e-6){
  out.setSize(channels,(int)frames);if(!r->read(&out,0,(int)frames,0,true,true))return "Cannot read "+file.getFileName();return {};
 }
 AudioBuffer<float> raw(channels,(int)r->lengthInSamples);if(!r->read(&raw,0,(int)r->lengthInSamples,0,true,true))return "Cannot read "+file.getFileName();
 out.setSize(channels,(int)frames);
 for(int c=0;c<channels;++c)resample(raw.getReadPointer(c),raw.getNumSamples(),r->sampleRate/timelineRate,out.getWritePointer(c),frames);
 return {};
}
inline juce::String writeWav(const juce::File& file,const AudioBuffer<float>& audio){
 file.getParentDirectory().createDirectory();
 juce::TemporaryFile tmp(file);
 {
  auto stream=tmp.getFile().createOutputStream();if(!stream)return "Cannot write "+file.getFileName();
  juce::WavAudioFormat wav;std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(stream.get(),timelineRate,(unsigned)audio.getNumChannels(),32,{},0));
  if(!w)return "Cannot create WAV writer.";stream.release();
  if(!w->writeFromAudioSampleBuffer(audio,0,audio.getNumSamples()))return "Cannot write "+file.getFileName();
 }
 return tmp.overwriteTargetFileWithTemporary()?juce::String():juce::String("Cannot store "+file.getFileName());
}

// ---- STFT helpers ----------------------------------------------------------------------------------------------
struct Stft {
 juce::dsp::FFT fft{fftOrder};std::vector<float> window,buffer;
 Stft():window(fftSize),buffer(2*fftSize){for(int i=0;i<fftSize;++i)window[(size_t)i]=.5f-.5f*std::cos(2.f*juce::MathConstants<float>::pi*(float)i/(float)fftSize);}
 // Windowed frame centred on `centre`, zero outside the signal. Result: bins 0..N/2 as complex.
 void analyse(const float* x,Frame length,Frame centre,std::vector<std::complex<float>>& spectrum){
  std::fill(buffer.begin(),buffer.end(),0.f);
  const Frame first=centre-fftSize/2;
  for(int i=0;i<fftSize;++i){const Frame k=first+i;if(k>=0&&k<length)buffer[(size_t)i]=x[k]*window[(size_t)i];}
  fft.performRealOnlyForwardTransform(buffer.data(),true);
  spectrum.resize(fftSize/2+1);for(int k=0;k<=fftSize/2;++k)spectrum[(size_t)k]={buffer[(size_t)(2*k)],buffer[(size_t)(2*k+1)]};
 }
 // Inverse, synthesis-windowed, overlap-added at `centre` into out (and window power into norm).
 void synthesise(const std::vector<std::complex<float>>& spectrum,float* out,float* norm,Frame length,Frame centre){
  std::fill(buffer.begin(),buffer.end(),0.f);
  for(int k=0;k<=fftSize/2;++k){buffer[(size_t)(2*k)]=spectrum[(size_t)k].real();buffer[(size_t)(2*k+1)]=spectrum[(size_t)k].imag();}
  fft.performRealOnlyInverseTransform(buffer.data());
  const Frame first=centre-fftSize/2;
  for(int i=0;i<fftSize;++i){const Frame k=first+i;if(k<0||k>=length)continue;const float w=window[(size_t)i];out[k]+=buffer[(size_t)i]*w;if(norm)norm[k]+=w*w;}
 }
};
inline void normalise(float* out,const float* norm,Frame length){for(Frame i=0;i<length;++i)out[i]=norm[i]>1e-3f?out[i]/norm[i]:0.f;}
inline float wrapPhase(float p){p=std::fmod(p+juce::MathConstants<float>::pi,juce::MathConstants<float>::twoPi);if(p<0)p+=juce::MathConstants<float>::twoPi;return p-juce::MathConstants<float>::pi;}

// ---- Transient detection --------------------------------------------------------------------------------------
struct TransientOptions{float sensitivity=.5f;Frame minGap=2400;};   // sensitivity 0..1; 50 ms minimum spacing
inline std::vector<Frame> detectTransients(const AudioBuffer<float>& audio,TransientOptions o={},JobContext* job=nullptr){
 const Frame length=audio.getNumSamples();std::vector<Frame> found;if(length<1024)return found;
 std::vector<float> mono((size_t)length);
 for(Frame i=0;i<length;++i){float v=0;for(int c=0;c<audio.getNumChannels();++c)v+=audio.getSample(c,(int)i);mono[(size_t)i]=v/(float)audio.getNumChannels();}
 constexpr int order=10,n=1<<order,h=256;juce::dsp::FFT fft(order);std::vector<float> win(n),buf(2*n),prev(n/2+1,0.f),mag(n/2+1);
 for(int i=0;i<n;++i)win[(size_t)i]=.5f-.5f*std::cos(2.f*juce::MathConstants<float>::pi*i/n);
 const int frames=(int)(length/h)+1;std::vector<float> flux((size_t)frames,0.f);
 for(int f=0;f<frames;++f){
  if(job&&(f&255)==0&&!job->step((float)f/frames*.5f))return {};
  std::fill(buf.begin(),buf.end(),0.f);const Frame first=(Frame)f*h-n/2;
  for(int i=0;i<n;++i){const Frame k=first+i;if(k>=0&&k<length)buf[(size_t)i]=mono[(size_t)k]*win[(size_t)i];}
  fft.performFrequencyOnlyForwardTransform(buf.data(),true);
  float sum=0;for(int k=1;k<=n/2;++k){mag[(size_t)k]=std::log1p(100.f*buf[(size_t)k]);const float d=mag[(size_t)k]-prev[(size_t)k];if(d>0)sum+=d;}
  std::copy(mag.begin(),mag.end(),prev.begin());flux[(size_t)f]=sum;
 }
 // Adaptive threshold: local median plus a margin that falls with sensitivity, and a floor from the global level.
 float mean=0;for(auto v:flux)mean+=v;mean/=std::max(1,frames);
 const float delta=(1.f-std::clamp(o.sensitivity,0.f,1.f))*1.5f*mean+.05f*mean;
 std::vector<float> window;
 Frame last=-o.minGap;
 for(int f=0;f+1<frames;++f){
  window.clear();for(int k=std::max(0,f-8);k<=std::min(frames-1,f+8);++k)window.push_back(flux[(size_t)k]);
  std::nth_element(window.begin(),window.begin()+(long)window.size()/2,window.end());
  const float threshold=window[window.size()/2]+delta;
  const float previous=f>0?flux[(size_t)f-1]:0.f;   // an attack at the very start counts too
  if(flux[(size_t)f]<threshold||flux[(size_t)f]<previous||flux[(size_t)f]<flux[(size_t)f+1])continue;
  // Refine to the sample: the steepest rise of the 64-sample energy envelope around the frame.
  // The analysis window spans +/- n/2 around the frame, and the flux peaks as the attack enters it: search all of it.
  const Frame from=std::max<Frame>(0,(Frame)f*h-n/2),to=std::min<Frame>(length-64,(Frame)f*h+n/2);
  Frame best=(Frame)f*h;float bestRise=0,before=0;
  for(Frame k=from;k<to;k+=16){float e=0;for(int j=0;j<64;++j){const float x=mono[(size_t)(k+j)];e+=x*x;}const float rise=e-before;if((k>from||from==0)&&rise>bestRise){bestRise=rise;best=k;}before=e;}
  // Onset = first sample in the steepest window that reaches 10 % of the local peak.
  float peak=0;for(Frame k=best;k<std::min(length,best+1024);++k)peak=std::max(peak,std::abs(mono[(size_t)k]));
  Frame onset=best;for(Frame k=std::max<Frame>(0,best-64);k<std::min(length,best+128);++k)if(std::abs(mono[(size_t)k])>=.1f*peak){onset=k;break;}
  if(onset-last<o.minGap)continue;
  // A real attack rises well above what precedes it (12 dB) and above -50 dBFS: rejects noise-floor edges.
  double pre=0;int count=0;for(Frame k=std::max<Frame>(0,onset-1024);k<onset;++k){pre+=(double)mono[(size_t)k]*mono[(size_t)k];++count;}
  const float preRms=count>0?(float)std::sqrt(pre/count):0.f;
  if(peak<.003f||peak<4.f*preRms)continue;
  found.push_back(onset);last=onset;
 }
 if(job)job->step(1.f);
 return found;
}

// ---- Elastic audio: time stretch, pitch, warp -----------------------------------------------------------------
// Renders `in` (48 kHz) through `p` (stretch, pitch, warp markers). Output length = warpForward(source length).
inline juce::String stretchAudio(const AudioBuffer<float>& in,const ClipProcessing& p,AudioBuffer<float>& out,JobContext* job=nullptr){
 const Frame inLength=in.getNumSamples();const int channels=in.getNumChannels();
 const double pitch=std::exp2(p.pitchSemitones/12.0);
 const Frame outLength=std::max<Frame>(1,(Frame)std::llround(warpForward(p,(double)inLength)));
 if(p.stretch==1.0&&p.warp.empty()&&p.pitchSemitones==0.0){out.makeCopyOf(in);return {};}
 if(outLength>maxProcessFrames*2)return "Stretched clip is too long.";
 // Intermediate (before pitch resampling): time u maps to output time u/pitch.
 const Frame midLength=(Frame)std::ceil((double)outLength*pitch)+fftSize;
 auto sourceAt=[&](double u){return warpInverse(p,u/pitch);};
 auto targetOf=[&](double s){return warpForward(p,s)*pitch;};
 // Transients of the source, mapped to the intermediate timeline: each one is placed exactly by a phase reset.
 TransientOptions topt;topt.sensitivity=.6f;
 const auto transients=detectTransients(in,topt);
 std::vector<std::pair<Frame,double>> resets;for(auto t:transients)resets.push_back({t,targetOf((double)t)});
 std::size_t nextReset=0;int locked=-1;
 std::vector<std::vector<float>> mid((size_t)channels,std::vector<float>((size_t)midLength,0.f));std::vector<float> norm((size_t)midLength,0.f);
 Stft stft;std::vector<std::vector<std::complex<float>>> X((size_t)channels);std::vector<std::complex<float>> ref,Y;
 const int bins=fftSize/2+1;std::vector<float> prevPhase((size_t)bins,0.f),synthPhase((size_t)bins,0.f),instFreq((size_t)bins,0.f),mag((size_t)bins);
 std::vector<int> peakOf((size_t)bins,0);
 const int firstFrame=-(fftSize/hop),lastFrame=(int)(midLength/hop)+fftSize/hop;
 Frame prevA=0;bool started=false;
 for(int m=firstFrame;m<=lastFrame;++m){
  if(job&&(m&63)==0&&!job->step(.5f*(float)(m-firstFrame)/(float)(lastFrame-firstFrame+1)))return "Cancelled.";
  const Frame c=(Frame)m*hop;
  Frame A=(Frame)std::llround(sourceAt((double)std::max<Frame>(0,c)));
  if(c<0)A=c;   // before the start: plain copy region
  bool reset=!started;
  // Transient lock: every frame whose window reaches a transient's target position reads the source with the
  // transient exactly there (no stretch inside +/- N/2), so attacks are neither smeared nor pre-echoed and land at
  // their exact stretched time. Phases restart from the source at the first frame of each lock.
  while(nextReset<resets.size()&&resets[nextReset].second<(double)c-fftSize/2)++nextReset;
  int lockNow=-1;
  for(std::size_t k=nextReset;k<resets.size()&&resets[k].second<(double)c+fftSize/2;++k){
   if(lockNow<0||std::abs(resets[k].second-(double)c)<std::abs(resets[(size_t)lockNow].second-(double)c))lockNow=(int)k;}
  if(lockNow>=0){const auto& lk=resets[(size_t)lockNow];A=lk.first+(Frame)std::llround((double)c-lk.second);if(lockNow!=locked)reset=true;}
  locked=lockNow;
  for(int ch=0;ch<channels;++ch)stft.analyse(in.getReadPointer(ch),inLength,A,X[(size_t)ch]);
  // Phase reference: the channel sum (stereo image kept), or the left channel where the sum cancels.
  ref.resize((size_t)bins);
  for(int k=0;k<bins;++k){auto s=X[0][(size_t)k];if(channels>1){const auto sum=X[0][(size_t)k]+X[1][(size_t)k];s=std::abs(sum)>1e-3f*(std::abs(X[0][(size_t)k])+std::abs(X[1][(size_t)k]))?sum:X[0][(size_t)k];}ref[(size_t)k]=s;mag[(size_t)k]=std::abs(s);}
  const double Ha=(double)(A-prevA);
  if(reset){for(int k=0;k<bins;++k){const float ph=std::arg(ref[(size_t)k]);synthPhase[(size_t)k]=ph;prevPhase[(size_t)k]=ph;instFreq[(size_t)k]=juce::MathConstants<float>::twoPi*(float)k/(float)fftSize;}}
  else{
   // Peaks and their regions of influence (identity phase locking).
   std::vector<int> peaks;for(int k=2;k<bins-2;++k)if(mag[(size_t)k]>mag[(size_t)k-1]&&mag[(size_t)k]>=mag[(size_t)k+1]&&mag[(size_t)k]>mag[(size_t)k-2]&&mag[(size_t)k]>=mag[(size_t)k+2])peaks.push_back(k);
   if(peaks.empty())peaks.push_back(1);
   {std::size_t q=0;for(int k=0;k<bins;++k){while(q+1<peaks.size()&&std::abs(peaks[q+1]-k)<std::abs(peaks[q]-k))++q;peakOf[(size_t)k]=peaks[q];}}
   for(int k:peaks){
    const float omega=juce::MathConstants<float>::twoPi*(float)k/(float)fftSize;const float ph=std::arg(ref[(size_t)k]);
    if(Ha>=1.0){const float d=wrapPhase(ph-prevPhase[(size_t)k]-omega*(float)Ha);instFreq[(size_t)k]=omega+d/(float)Ha;}
    synthPhase[(size_t)k]+=instFreq[(size_t)k]*(float)hop;
   }
   std::vector<float> lockedPhase((size_t)bins);
   for(int k=0;k<bins;++k){const int pk=peakOf[(size_t)k];lockedPhase[(size_t)k]=k==pk?synthPhase[(size_t)k]:synthPhase[(size_t)pk]+(std::arg(ref[(size_t)k])-std::arg(ref[(size_t)pk]));}
   for(int k=0;k<bins;++k){synthPhase[(size_t)k]=wrapPhase(lockedPhase[(size_t)k]);prevPhase[(size_t)k]=std::arg(ref[(size_t)k]);}
  }
  for(int ch=0;ch<channels;++ch){
   Y.resize((size_t)bins);
   for(int k=0;k<bins;++k){const float rot=synthPhase[(size_t)k]-std::arg(ref[(size_t)k]);Y[(size_t)k]=X[(size_t)ch][(size_t)k]*std::polar(1.f,rot);}
   stft.synthesise(Y,mid[(size_t)ch].data(),ch==0?norm.data():nullptr,midLength,c);
  }
  prevA=A;started=true;
 }
 out.setSize(channels,(int)outLength);
 for(int ch=0;ch<channels;++ch){
  normalise(mid[(size_t)ch].data(),norm.data(),midLength);
  if(pitch==1.0){std::copy(mid[(size_t)ch].begin(),mid[(size_t)ch].begin()+outLength,out.getWritePointer(ch));}
  else resample(mid[(size_t)ch].data(),midLength,pitch,out.getWritePointer(ch),outLength);
  if(job&&!job->step(.5f+.5f*(float)(ch+1)/(float)channels))return "Cancelled.";
 }
 return {};
}

// ---- Spectral editing and noise reduction ---------------------------------------------------------------------
inline juce::String spectralProcess(const AudioBuffer<float>& in,const ClipProcessing& p,AudioBuffer<float>& out,JobContext* job=nullptr){
 const Frame length=in.getNumSamples();const int channels=in.getNumChannels();
 if(p.denoiseDb<=0.f&&p.cuts.empty()){out.makeCopyOf(in);return {};}
 const int bins=fftSize/2+1;const int firstFrame=-(fftSize/hop),lastFrame=(int)(length/hop)+fftSize/hop;
 Stft stft;std::vector<std::complex<float>> X;
 // Noise profile: mean magnitude per bin over the chosen region, or the quietest 10 % of frames.
 std::vector<float> noise((size_t)bins,0.f);
 if(p.denoiseDb>0.f){
  std::vector<std::pair<float,int>> energy;std::vector<std::vector<float>> mags;
  const int profileFirst=p.noiseStart>=0?(int)(p.noiseStart/hop)+fftSize/hop/2:0,profileLast=p.noiseStart>=0?(int)((p.noiseStart+p.noiseLength)/hop)-fftSize/hop/2:(int)(length/hop);
  for(int m=std::max(0,profileFirst);m<=std::max(profileFirst,profileLast);++m){
   std::vector<float> sum((size_t)bins,0.f);float e=0;
   for(int ch=0;ch<channels;++ch){stft.analyse(in.getReadPointer(ch),length,(Frame)m*hop,X);for(int k=0;k<bins;++k){const float a=std::abs(X[(size_t)k])/(float)channels;sum[(size_t)k]+=a;e+=a*a;}}
   energy.push_back({e,(int)mags.size()});mags.push_back(std::move(sum));
  }
  if(mags.empty())return "Noise profile region is too short.";
  std::sort(energy.begin(),energy.end());
  const std::size_t use=p.noiseStart>=0?energy.size():std::max<std::size_t>(std::min<std::size_t>(8,energy.size()),energy.size()/10);
  for(std::size_t i=0;i<use;++i)for(int k=0;k<bins;++k)noise[(size_t)k]+=mags[(size_t)energy[i].second][(size_t)k]/(float)use;
 }
 const float floorGain=std::pow(10.f,-p.denoiseDb/20.f);
 std::vector<std::vector<float>> acc((size_t)channels,std::vector<float>((size_t)length,0.f));std::vector<float> norm((size_t)length,0.f);
 std::vector<float> gain((size_t)bins,1.f),smooth((size_t)bins,1.f),tmp((size_t)bins);
 std::vector<std::vector<std::complex<float>>> spectra((size_t)channels);
 for(int m=firstFrame;m<=lastFrame;++m){
  if(job&&(m&63)==0&&!job->step((float)(m-firstFrame)/(float)(lastFrame-firstFrame+1)))return "Cancelled.";
  const Frame c=(Frame)m*hop;
  for(int ch=0;ch<channels;++ch)stft.analyse(in.getReadPointer(ch),length,c,spectra[(size_t)ch]);
  std::fill(gain.begin(),gain.end(),1.f);
  if(p.denoiseDb>0.f){
   for(int k=0;k<bins;++k){float a=0;for(int ch=0;ch<channels;++ch)a+=std::abs(spectra[(size_t)ch][(size_t)k])/(float)channels;
    tmp[(size_t)k]=std::max(floorGain,1.f-2.f*noise[(size_t)k]/std::max(a,1e-9f));}
   for(int k=0;k<bins;++k){float s=0;int n=0;for(int j=std::max(0,k-2);j<=std::min(bins-1,k+2);++j){s+=tmp[(size_t)j];++n;}const float g=s/(float)n;
    smooth[(size_t)k]=g>smooth[(size_t)k]?g:smooth[(size_t)k]*.6f+g*.4f;gain[(size_t)k]=smooth[(size_t)k];}
  }
  for(auto& cut:p.cuts){
   // Weight = how much of this frame's hop lies inside the cut (smooth edges, no clicks).
   const double inside=std::clamp(((double)std::min<Frame>(c+hop/2,cut.start+cut.length)-(double)std::max<Frame>(c-hop/2,cut.start))/hop,0.0,1.0);
   if(inside<=0)continue;const float g=std::pow(10.f,cut.gainDb/20.f),w=(float)inside;
   const int lo=(int)std::floor(cut.lowHz/timelineRate*fftSize),hi=(int)std::ceil(cut.highHz/timelineRate*fftSize);
   for(int k=std::max(0,lo);k<=std::min(bins-1,hi);++k)gain[(size_t)k]*=1.f+(g-1.f)*w;
  }
  for(int ch=0;ch<channels;++ch){auto& s=spectra[(size_t)ch];for(int k=0;k<bins;++k)s[(size_t)k]*=gain[(size_t)k];stft.synthesise(s,acc[(size_t)ch].data(),ch==0?norm.data():nullptr,length,c);}
 }
 out.setSize(channels,(int)length);
 for(int ch=0;ch<channels;++ch){normalise(acc[(size_t)ch].data(),norm.data(),length);std::copy(acc[(size_t)ch].begin(),acc[(size_t)ch].end(),out.getWritePointer(ch));}
 return {};
}

// ---- Render cache ---------------------------------------------------------------------------------------------
inline juce::File& cacheOverride(){static juce::File f;return f;}
inline juce::File cacheDirectory(){
 if(cacheOverride()!=juce::File{})return cacheOverride();
 return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Pulse Studio").getChildFile("Edit Renders");
}
inline juce::String describe(const ClipProcessing& p){
 juce::String s;s<<"v"<<algorithmVersion<<"|st"<<juce::String(p.stretch,12)<<"|pi"<<juce::String(p.pitchSemitones,12)<<"|dn"<<juce::String(p.denoiseDb,6)<<"|ns"<<juce::String(p.noiseStart)<<":"<<juce::String(p.noiseLength);
 for(auto& m:p.warp)s<<"|w"<<juce::String(m.source)<<":"<<juce::String(m.target);
 for(auto& c:p.cuts)s<<"|c"<<juce::String(c.start)<<":"<<juce::String(c.length)<<":"<<juce::String(c.lowHz,3)<<":"<<juce::String(c.highHz,3)<<":"<<juce::String(c.gainDb,3);
 return s;
}
// Cache file for a source and its processing: changes when either changes (path, size, modification time).
inline juce::File renderFileFor(const juce::File& source,const ClipProcessing& p){
 const auto key=source.getFullPathName()+"|"+juce::String(source.getSize())+"|"+juce::String(source.getLastModificationTime().toMilliseconds())+"|"+describe(p);
 return cacheDirectory().getChildFile(source.getFileNameWithoutExtension().substring(0,40)+"-"+juce::SHA256(key.toUTF8()).toHexString().substring(0,24)+".wav");
}
// Renders the processed version of `source` (spectral edits, then stretch / pitch / warp). Reuses a cached render.
inline juce::String renderProcessed(juce::AudioFormatManager& formats,const juce::File& source,const ClipProcessing& p,juce::File& result,JobContext* job=nullptr){
 result=renderFileFor(source,p);
 if(result.existsAsFile()){std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(result));if(r&&r->lengthInSamples>0)return {};}
 AudioBuffer<float> audio;if(auto e=loadAudio(formats,source,audio);e.isNotEmpty())return e;
 if(auto e=processingError(p,audio.getNumSamples());e.isNotEmpty())return e;
 AudioBuffer<float> spectral,stretched;
 if(auto e=spectralProcess(audio,p,spectral,job);e.isNotEmpty())return e;
 audio.setSize(1,1);
 if(auto e=stretchAudio(spectral,p,stretched,job);e.isNotEmpty())return e;
 if(job&&job->cancel.load())return "Cancelled.";
 return writeWav(result,stretched);
}

// ---- Clip helpers ---------------------------------------------------------------------------------------------
// Frames of the file a clip plays (at the 48 kHz clock).
inline Frame fileFrames(juce::AudioFormatManager& formats,const juce::File& f){
 std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(f));return r?TimelineSession::duration(*r):0;
}
// The part [from, to) (clip-relative frames) of a clip as a clip of its own at its timeline position.
inline AudioClip subClip(const AudioClip& c,Frame from,Frame to){
 AudioClip r=c;from=std::clamp<Frame>(from,0,c.length);to=std::clamp<Frame>(to,from,c.length);
 r.start=c.start+from;r.length=to-from;
 r.offset=c.reverse?c.offset+(Frame)std::llround((c.length-to)*c.playbackRate):c.offset+(Frame)std::llround(from*c.playbackRate);
 if(!c.gainEnvelope.empty()){
  std::vector<AutomationPoint> env;env.push_back({0,automationAt(c.gainEnvelope,from,1.f)});
  for(auto& p:c.gainEnvelope)if(p.frame>from&&p.frame<to)env.push_back({p.frame-from,p.value});
  if(to-from>1)env.push_back({to-from-1,automationAt(c.gainEnvelope,to-1,1.f)});
  r.gainEnvelope.clear();for(auto& p:env)if(r.gainEnvelope.empty()||p.frame>r.gainEnvelope.back().frame)r.gainEnvelope.push_back(p);
 }
 r.fadeIn=from==0?std::min(c.fadeIn,r.length):0;r.fadeOut=to==c.length?std::min(c.fadeOut,r.length):0;
 return r;
}
// Render of one clip as it plays (reverse, rate, processed file, optionally clip gain / envelope / fades) at 48 kHz.
inline juce::String clipAudio(juce::AudioFormatManager& formats,const AudioClip& clip,bool withGain,AudioBuffer<float>& out){
 TimelineSession s;TimelineTrack t;AudioClip c=clip;c.start=0;
 if(!withGain){c.gain=1.f;c.gainEnvelope.clear();c.fadeIn=c.fadeOut=0;}
 t.clips.push_back(c);s.tracks.push_back(std::move(t));
 juce::String error;auto src=TimelineSource::create(formats,std::move(s),error);if(!src)return error;
 out.setSize(2,(int)c.length);out.clear();src->prepareToPlay(512,timelineRate);src->setNextReadPosition(0);
 for(int done=0;done<(int)c.length;done+=4096){const int n=std::min(4096,(int)c.length-done);src->getNextAudioBlock({&out,done,n});}
 src->releaseResources();return {};
}
inline AudioBuffer<float> mono(const AudioBuffer<float>& a){AudioBuffer<float> m(1,a.getNumSamples());m.clear();for(int c=0;c<a.getNumChannels();++c)m.addFrom(0,0,a,c,0,a.getNumSamples(),1.f/(float)a.getNumChannels());return m;}

// ---- Normalise, reverse, silence removal -----------------------------------------------------------------------
// Non-destructive: the clip gain that brings the clip's peak (before clip gain) to `targetDb` (max x4 = +12 dB).
inline juce::String normaliseGain(juce::AudioFormatManager& formats,const AudioClip& clip,float targetDb,float& gain){
 AudioBuffer<float> a;if(auto e=clipAudio(formats,clip,false,a);e.isNotEmpty())return e;
 const float peak=a.getMagnitude(0,a.getNumSamples());if(peak<1e-6f)return "The clip is silent.";
 gain=std::min(4.f,std::pow(10.f,targetDb/20.f)/peak);return {};
}
struct SilenceOptions{float thresholdDb=-50.f;Frame minSilence=9600,padding=960;bool closeGaps=false;};
// Clip-relative ranges that keep sound.
inline std::vector<std::pair<Frame,Frame>> soundRanges(const AudioBuffer<float>& a,SilenceOptions o){
 const Frame length=a.getNumSamples();constexpr int w=480;const float threshold=std::pow(10.f,o.thresholdDb/20.f);
 std::vector<std::pair<Frame,Frame>> silent;Frame runStart=-1;
 for(Frame f=0;f<length;f+=w){const int n=(int)std::min<Frame>(w,length-f);float e=0;for(int c=0;c<a.getNumChannels();++c)e=std::max(e,a.getRMSLevel(c,(int)f,n));
  const bool quiet=e<threshold;if(quiet&&runStart<0)runStart=f;if((!quiet||f+w>=length)&&runStart>=0){const Frame end=quiet?length:f;if(end-runStart>=o.minSilence)silent.push_back({runStart,end});runStart=-1;}}
 std::vector<std::pair<Frame,Frame>> keep;Frame at=0;
 for(auto& s:silent){const Frame a0=s.first==0?0:s.first+o.padding,b0=s.second==length?length:s.second-o.padding;if(b0<=a0)continue;if(a0>at)keep.push_back({at,a0});at=b0;}
 if(at<length)keep.push_back({at,length});
 return keep;
}
inline juce::String removeSilence(juce::AudioFormatManager& formats,TimelineSession& s,int track,int clip,SilenceOptions o,int& pieces){
 if(!juce::isPositiveAndBelow(track,(int)s.tracks.size())||!juce::isPositiveAndBelow(clip,(int)s.tracks[(size_t)track].clips.size()))return "Select a clip.";
 const auto c=s.tracks[(size_t)track].clips[(size_t)clip];
 AudioBuffer<float> a;if(auto e=clipAudio(formats,c,false,a);e.isNotEmpty())return e;
 const auto keep=soundRanges(a,o);if(keep.empty())return "The clip is silent.";
 if(keep.size()==1&&keep[0].first==0&&keep[0].second==c.length)return "No silence found.";
 std::vector<AudioClip> parts;Frame shift=0,last=0;
 for(auto& r:keep){auto p=subClip(c,r.first,r.second);if(o.closeGaps){shift+=r.first-last;p.start-=shift;last=r.second;}else last=r.second;
  p.fadeIn=std::max<Frame>(p.fadeIn,std::min<Frame>(240,p.length/2));p.fadeOut=std::max<Frame>(p.fadeOut,std::min<Frame>(240,p.length/2));parts.push_back(p);}
 auto& v=s.tracks[(size_t)track].clips;v.erase(v.begin()+clip);v.insert(v.begin()+clip,parts.begin(),parts.end());pieces=(int)parts.size();return {};
}

// ---- Crossfades -----------------------------------------------------------------------------------------------
// Manual crossfade between clip a and the following clip b on a track: they overlap by `length` frames (b moves
// earlier into its own source, or a extends into its source) and fade across it with `curve`.
inline juce::String crossfade(juce::AudioFormatManager& formats,TimelineSession& s,int track,int a,int b,Frame length,int curve){
 if(!juce::isPositiveAndBelow(track,(int)s.tracks.size()))return "Select a track.";auto& v=s.tracks[(size_t)track].clips;
 if(!juce::isPositiveAndBelow(a,(int)v.size())||!juce::isPositiveAndBelow(b,(int)v.size())||a==b)return "Select two clips.";
 auto& x=v[(size_t)a];auto& y=v[(size_t)b];if(y.start<x.start)return "The second clip must start later.";
 if(length<=0||curve<fadeLinear||curve>fadeSCurve)return "Invalid crossfade.";
 Frame overlap=x.start+x.length-y.start;
 if(overlap<length){
  const Frame need=length-std::max<Frame>(0,overlap),gap=std::max<Frame>(0,y.start-(x.start+x.length));
  // Prefer extending the earlier clip's tail; otherwise move the later clip's head earlier.
  const Frame tail=fileFrames(formats,x.file)-(x.offset+(Frame)std::ceil((x.length)*x.playbackRate));
  if(!x.reverse&&(Frame)std::floor(tail/x.playbackRate)>=need+gap){x.length+=need+gap;if(!x.gainEnvelope.empty())x.gainEnvelope.push_back({x.length-1,x.gainEnvelope.back().value});}
  else if(!y.reverse&&(Frame)std::floor(y.offset/y.playbackRate)>=need+gap&&y.start>=need+gap){const Frame d=need+gap;y.start-=d;y.offset-=(Frame)std::llround(d*y.playbackRate);y.length+=d;for(auto& p:y.gainEnvelope)p.frame+=d;if(!y.gainEnvelope.empty())y.gainEnvelope.insert(y.gainEnvelope.begin(),{0,y.gainEnvelope.front().value});}
  else return "Not enough audio beyond the clip edges for this crossfade.";
  overlap=x.start+x.length-y.start;
 }
 length=std::min({length,overlap,x.length,y.length});
 x.fadeOut=length;y.fadeIn=length;x.fadeCurve=y.fadeCurve=curve;return {};
}

// ---- Multi-take recording and comping -------------------------------------------------------------------------
// Cycle (loop) recording: one recorded file covering several passes of [loopStart, loopStart+loopLength) becomes
// one take per pass. `recordStart` is where the recording began on the timeline (at or before loopStart).
inline std::vector<Take> takesFromCycle(const juce::File& file,Frame fileLength,Frame recordStart,Frame loopStart,Frame loopLength,const juce::String& name){
 std::vector<Take> takes;if(loopLength<=0||recordStart>loopStart)return takes;
 const Frame first=loopStart-recordStart;
 for(int k=0;first+(Frame)(k+1)*loopLength<=fileLength&&k<maxTakes;++k){Take t;t.file=file;t.start=loopStart;t.offset=first+(Frame)k*loopLength;t.length=loopLength;t.name=name+" take "+juce::String(k+1);takes.push_back(t);}
 // A final pass longer than half the loop is kept as a shorter take.
 const Frame rest=fileLength-(first+(Frame)takes.size()*loopLength);
 if(rest>=loopLength/2&&(int)takes.size()<maxTakes){Take t;t.file=file;t.start=loopStart;t.offset=first+(Frame)takes.size()*loopLength;t.length=rest;t.name=name+" take "+juce::String((int)takes.size()+1);takes.push_back(t);}
 return takes;
}
// Comp: take `take` plays in [from, to); earlier choices there are replaced.
inline void setComp(TimelineTrack& t,int take,Frame from,Frame to){
 if(to<=from)return;std::vector<CompSegment> next;
 for(auto& s:t.comp){if(s.end<=from||s.start>=to){next.push_back(s);continue;}if(s.start<from)next.push_back({s.take,s.start,from});if(s.end>to)next.push_back({s.take,to,s.end});}
 next.push_back({take,from,to});std::sort(next.begin(),next.end(),[](auto& a,auto& b){return a.start<b.start;});
 // Merge neighbours using the same take.
 std::vector<CompSegment> merged;for(auto& s:next){if(!merged.empty()&&merged.back().take==s.take&&merged.back().end==s.start)merged.back().end=s.end;else merged.push_back(s);}
 t.comp=std::move(merged);
}
// Regenerates the track's comp clips from its takes and comp (equal-power crossfades of compFade at each seam).
inline juce::String rebuildComp(juce::AudioFormatManager& formats,TimelineTrack& t){
 if((int)t.takes.size()>maxTakes||(int)t.comp.size()>maxCompSegments)return "Too many takes.";
 t.clips.erase(std::remove_if(t.clips.begin(),t.clips.end(),[](const AudioClip& c){return c.compTake>=0;}),t.clips.end());
 const Frame half=std::max<Frame>(0,t.compFade/2);
 for(std::size_t i=0;i<t.comp.size();++i){
  const auto& s=t.comp[i];if(!juce::isPositiveAndBelow(s.take,(int)t.takes.size()))return "Comp refers to a missing take.";
  const auto& take=t.takes[(size_t)s.take];
  const Frame takeEnd=take.start+take.length;Frame a=std::max(s.start,take.start),b=std::min(s.end,takeEnd);if(b<=a)continue;
  const bool joinBefore=i>0&&t.comp[i-1].end==s.start,joinAfter=i+1<t.comp.size()&&t.comp[i+1].start==s.end;
  const Frame available=fileFrames(formats,take.file);
  if(joinBefore)a=std::max({take.start,a-half,take.start-take.offset});
  if(joinAfter)b=std::min({takeEnd,b+half,take.start-take.offset+available});
  AudioClip c;c.file=take.file;c.start=a;c.offset=take.offset+(a-take.start);c.length=b-a;c.compTake=s.take;c.fadeCurve=fadeEqualPower;
  if(joinBefore)c.fadeIn=std::min(c.length,s.start-a+half);
  if(joinAfter)c.fadeOut=std::min(c.length,b-s.end+half);
  if(c.offset<0||c.length<=0)continue;
  t.clips.push_back(c);
 }
 return {};
}
// Adds takes to a track: all are kept; the comp plays the newest take where it was recorded ("last take wins").
inline juce::String addTakes(juce::AudioFormatManager& formats,TimelineTrack& t,const std::vector<Take>& takes){
 if((int)(t.takes.size()+takes.size())>maxTakes)return "A track holds at most 128 takes.";
 for(auto& k:takes){t.takes.push_back(k);setComp(t,(int)t.takes.size()-1,k.start,k.start+k.length);}
 return rebuildComp(formats,t);
}

// ---- Tempo sync and quantise ----------------------------------------------------------------------------------
inline double beatsAt(const launch::TempoMap& map,double seconds){
 double beats=0;for(int k=0;k<map.segments();++k){const auto s=map.segment(k);const double end=k+1<map.segments()?map.segment(k+1).start:1e300;
  if(seconds<end){beats+=(seconds-s.start)*s.bpm/60.0;return beats;}beats+=(end-s.start)*s.bpm/60.0;}
 return beats;
}
inline double secondsAtBeats(const launch::TempoMap& map,double beats){
 double at=0;for(int k=0;k<map.segments();++k){const auto s=map.segment(k);const double end=k+1<map.segments()?map.segment(k+1).start:1e300;const double segBeats=(end-s.start)*s.bpm/60.0;
  if(beats<=at+segBeats)return s.start+(beats-at)*60.0/s.bpm;at+=segBeats;}
 return 0;
}
// Processing that plays the clip's source material (recorded at `sourceBpm`) in time with the project tempo map
// from the clip's start: one warp marker per source beat. Returns the processing and the clip's new window.
inline juce::String tempoSync(const AudioClip& clip,Frame sourceFrames,double sourceBpm,const launch::TempoMap& map,AudioClip& out){
 if(!std::isfinite(sourceBpm)||sourceBpm<20||sourceBpm>400)return "Enter the source tempo (20-400 BPM).";
 if(clip.reverse)return "Tempo sync needs a forward clip.";
 // Source position of the clip window (undo an earlier processing first).
 const ClipProcessing& old=clip.processing;
 const double srcStart=old.active()?warpInverse(old,(double)clip.offset):(double)clip.offset*1.0;
 const double srcEnd=old.active()?warpInverse(old,(double)(clip.offset+clip.length)):(double)clip.offset+(double)clip.length*clip.playbackRate;
 const double beatFrames=60.0/sourceBpm*timelineRate;const double startBeat=beatsAt(map,(double)clip.start/timelineRate);
 ClipProcessing p=old;p.warp.clear();p.sourceBpm=sourceBpm;
 // First segment ratio anchors the render origin.
 auto target=[&](double b){return secondsAtBeats(map,startBeat+b)*timelineRate-(double)clip.start;};
 const double r0=(target(1.0)-target(0.0))/beatFrames;
 const double origin=srcStart*r0;
 Frame lastS=0,lastT=0;
 auto add=[&](double s,double t){const Frame fs=(Frame)std::llround(s),ft=(Frame)std::llround(t);if(fs<=lastS||ft<=lastT)return;p.warp.push_back({fs,ft});lastS=fs;lastT=ft;};
 if(srcStart>=1)add(srcStart,origin);
 double ratio=r0;
 for(int b=1;;++b){const double s=srcStart+b*beatFrames;if(s>std::min<double>((double)sourceFrames,srcEnd+beatFrames)||(int)p.warp.size()>=maxWarpMarkers)break;
  const double t=origin+target((double)b);ratio=(target((double)b)-target((double)b-1))/beatFrames;add(s,t);}
 p.stretch=std::clamp(ratio,minStretch,maxStretch);
 if(auto e=processingError(p,sourceFrames);e.isNotEmpty())return e;
 out=clip;out.processing=p;out.playbackRate=1.0;
 out.offset=(Frame)std::llround(warpForward(p,srcStart));out.length=std::max<Frame>(1,(Frame)std::llround(warpForward(p,srcEnd))-out.offset);
 return {};
}
// Quantise: warp markers that move each transient (source frames) to the nearest grid line (in beats).
inline juce::String quantiseTransients(const AudioClip& clip,Frame sourceFrames,const std::vector<Frame>& sourceTransients,double gridBeats,const launch::TempoMap& map,AudioClip& out){
 if(clip.reverse||clip.processing.active()||clip.playbackRate!=1.0)return "Quantise needs an unprocessed forward clip.";
 if(gridBeats<=0)return "Invalid grid.";
 ClipProcessing p;Frame lastS=0,lastT=0;
 for(auto t:sourceTransients){
  if(t<=clip.offset||t>=clip.offset+clip.length)continue;
  const double timeline=(double)(clip.start+(t-clip.offset))/timelineRate;const double beat=beatsAt(map,timeline);const double snapped=std::round(beat/gridBeats)*gridBeats;
  const Frame target=clip.offset+(Frame)std::llround(secondsAtBeats(map,snapped)*timelineRate)-clip.start;
  if(t<=lastS||target<=lastT)continue;const double slope=(double)(target-lastT)/(double)(t-lastS);if(slope<minStretch||slope>maxStretch)continue;
  p.warp.push_back({t,target});lastS=t;lastT=target;
 }
 if(p.warp.empty())return "No transients inside the clip.";
 if(auto e=processingError(p,sourceFrames);e.isNotEmpty())return e;
 out=clip;out.processing=p;out.offset=(Frame)std::llround(warpForward(p,(double)clip.offset));
 out.length=std::max<Frame>(1,(Frame)std::llround(warpForward(p,(double)(clip.offset+clip.length)))-out.offset);return {};
}
// Splits a clip at its transients (clip-relative frames of the played file).
inline int splitAtTransients(TimelineSession& s,int track,int clip){
 if(!juce::isPositiveAndBelow(track,(int)s.tracks.size())||!juce::isPositiveAndBelow(clip,(int)s.tracks[(size_t)track].clips.size()))return 0;
 const auto c=s.tracks[(size_t)track].clips[(size_t)clip];if(c.reverse||c.playbackRate!=1.0)return 0;
 int made=0;for(auto it=c.transients.rbegin();it!=c.transients.rend();++it){const Frame at=c.start+(*it-c.offset);if(s.split(track,clip,at))++made;}
 return made;
}

// ---- Audio to MIDI --------------------------------------------------------------------------------------------
struct MidiOptions{bool drums=false;int drumPitch=36;float minDb=-45.f;Frame minNote=2400;};
// YIN fundamental (Hz) of a window, or 0 when unvoiced.
inline float yinPitch(const float* x,int n,double rate,float threshold=.15f){
 const int maxLag=std::min(n/2,(int)(rate/50.0)),minLag=(int)(rate/1500.0);std::vector<float> d((size_t)maxLag+1,0.f);
 for(int tau=1;tau<=maxLag;++tau){double s=0;for(int i=0;i<n/2;++i){const double diff=x[i]-x[i+tau];s+=diff*diff;}d[(size_t)tau]=(float)s;}
 double running=0;std::vector<float> cm((size_t)maxLag+1,1.f);for(int tau=1;tau<=maxLag;++tau){running+=d[(size_t)tau];cm[(size_t)tau]=running>0?(float)(d[(size_t)tau]*tau/running):1.f;}
 for(int tau=std::max(2,minLag);tau<maxLag;++tau)if(cm[(size_t)tau]<threshold){while(tau+1<maxLag&&cm[(size_t)tau+1]<cm[(size_t)tau])++tau;
  const float a=cm[(size_t)tau-1],b=cm[(size_t)tau],c=cm[(size_t)tau+1];const float den=a+c-2*b;const float shift=std::abs(den)>1e-12f?.5f*(a-c)/den:0.f;return (float)(rate/(tau+shift));}
 return 0.f;
}
inline juce::String audioToMidi(juce::AudioFormatManager& formats,const AudioClip& clip,MidiOptions o,std::vector<MidiNote>& notes,JobContext* job=nullptr){
 AudioBuffer<float> a;if(auto e=clipAudio(formats,clip,true,a);e.isNotEmpty())return e;const auto m=mono(a);const float* x=m.getReadPointer(0);const Frame length=m.getNumSamples();
 notes.clear();
 if(o.drums){
  AudioBuffer<float> one(1,(int)length);one.copyFrom(0,0,m,0,0,(int)length);
  for(auto t:detectTransients(one,{},job)){float peak=0;for(Frame k=t;k<std::min(length,t+2400);++k)peak=std::max(peak,std::abs(x[k]));
   const float db=juce::Decibels::gainToDecibels(peak,-100.f);if(db<o.minDb)continue;
   notes.push_back({clip.start+t,4800,o.drumPitch,std::clamp(.2f+.8f*(db+40.f)/40.f,.05f,1.f)});}
  return {};
 }
 constexpr int win=2048,step=240;const float gate=std::pow(10.f,o.minDb/20.f);
 struct F{float midi;float rms;};std::vector<F> frames;
 for(Frame f=0;f+win<=length;f+=step){
  if(job&&(frames.size()&127)==0&&!job->step((float)f/(float)length))return "Cancelled.";
  double e=0;for(int i=0;i<win;++i)e+=x[f+i]*x[f+i];const float rms=(float)std::sqrt(e/win);
  float midi=-1;if(rms>=gate){const float hz=yinPitch(x+f,win,timelineRate);if(hz>40.f)midi=69.f+12.f*std::log2(hz/440.f);}
  frames.push_back({midi,rms});
 }
 // Segment: a note is a run of voiced frames within half a semitone of its running median.
 std::size_t i=0;
 while(i<frames.size()){
  if(frames[i].midi<0){++i;continue;}
  std::vector<float> run{frames[i].midi};float peak=frames[i].rms;std::size_t j=i+1;
  for(;j<frames.size()&&frames[j].midi>=0;++j){auto sorted=run;std::nth_element(sorted.begin(),sorted.begin()+(long)sorted.size()/2,sorted.end());if(std::abs(frames[j].midi-sorted[sorted.size()/2])>.6f)break;run.push_back(frames[j].midi);peak=std::max(peak,frames[j].rms);}
  const Frame start=(Frame)i*step+win/2-step/2,len=(Frame)(j-i)*step;
  if(len>=o.minNote){std::nth_element(run.begin(),run.begin()+(long)run.size()/2,run.end());const int pitch=std::clamp((int)std::lround(run[run.size()/2]),0,127);
   const float db=juce::Decibels::gainToDecibels(peak,-100.f);notes.push_back({std::max<Frame>(0,start),len,pitch,std::clamp(.2f+.8f*(db+40.f)/40.f,.05f,1.f)});}
  i=j;
 }
 // Note starts snap to a detected onset (attack or pitch change) within 40 ms: YIN needs most of its window on the
 // new note, so its own estimate lags. The note end stays where pitch tracking put it.
 {AudioBuffer<float> one(1,(int)length);one.copyFrom(0,0,m,0,0,(int)length);TransientOptions t;t.sensitivity=.7f;t.minGap=2400;const auto onsets=detectTransients(one,t);
  for(auto& n:notes){Frame best=-1;for(auto o:onsets)if(std::abs(o-n.start)<=1920&&(best<0||std::abs(o-n.start)<std::abs(best-n.start)))best=o;
   if(best>=0){const Frame end=n.start+n.length;n.start=best;n.length=std::max<Frame>(1,end-best);}}}
 for(auto& n:notes)n.start+=clip.start;
 return {};
}

// ---- Waveform peaks -------------------------------------------------------------------------------------------
// Min/max per 256 frames of a file at the 48 kHz clock (channels summed to their extremes).
struct PeakCache {
 static constexpr int bucket=256;juce::File file;std::vector<float> lo,hi;Frame frames=0;
 juce::String build(juce::AudioFormatManager& formats,const juce::File& f){
  file=f;std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(f));if(!r)return "Cannot read "+f.getFileName();
  frames=TimelineSession::duration(*r);const double scale=r->sampleRate/timelineRate;const auto n=(std::size_t)((frames+bucket-1)/bucket);lo.assign(n,0.f);hi.assign(n,0.f);
  AudioBuffer<float> buf((int)r->numChannels,65536);
  for(juce::int64 at=0;at<r->lengthInSamples;at+=65536){const int count=(int)std::min<juce::int64>(65536,r->lengthInSamples-at);if(!r->read(&buf,0,count,at,true,true))return "Cannot read "+f.getFileName();
   for(int i=0;i<count;++i){const auto b=(std::size_t)((double)(at+i)/scale/bucket);if(b>=n)break;for(int c=0;c<buf.getNumChannels();++c){const float v=buf.getSample(c,i);lo[b]=std::min(lo[b],v);hi[b]=std::max(hi[b],v);}}}
  return {};
 }
 // Extremes of file frames [a, b).
 std::pair<float,float> range(double a,double b)const{
  if(lo.empty())return {0.f,0.f};auto i0=(std::size_t)std::clamp(std::floor(a/bucket),0.0,(double)lo.size()-1),i1=(std::size_t)std::clamp(std::ceil(b/bucket),(double)i0+1,(double)lo.size());
  float l=0,h=0;for(auto i=i0;i<i1;++i){l=std::min(l,lo[i]);h=std::max(h,hi[i]);}return {l,h};
 }
};
// Waveform columns of a clip as it sounds (reverse, rate, clip gain, envelope, fades) for `width` pixels covering
// clip-relative frames [from, to). Used by the Timeline editor, so what is drawn is what plays.
inline std::vector<std::pair<float,float>> clipColumns(const AudioClip& c,const PeakCache& peaks,Frame from,Frame to,int width){
 std::vector<std::pair<float,float>> cols;if(width<=0||to<=from)return cols;cols.reserve((std::size_t)width);
 const double perPixel=(double)(to-from)/width;
 for(int x=0;x<width;++x){
  const Frame a=from+(Frame)std::floor(x*perPixel),b=std::max<Frame>(a+1,from+(Frame)std::floor((x+1)*perPixel));
  auto fileAt=[&](Frame local){const double p=c.reverse?(double)(c.length-1-local):(double)local;return (double)c.offset+p*c.playbackRate;};
  const double fa=fileAt(a),fb=fileAt(b-1);auto r=peaks.range(std::min(fa,fb),std::max(fa,fb)+1);
  float g=c.gain;const Frame mid=(a+b)/2;
  if(c.fadeIn>0)g*=fadeShape(c.fadeCurve,(float)mid/(float)c.fadeIn);
  if(c.fadeOut>0)g*=fadeShape(c.fadeCurve,(float)(c.length-1-mid)/(float)c.fadeOut);
  if(!c.gainEnvelope.empty()){float e=0;for(Frame k:{a,mid,b-1})e=std::max(e,automationAt(c.gainEnvelope,k,1.f));g*=e;}
  cols.push_back({r.first*g,r.second*g});
 }
 return cols;
}

// ---- Background jobs ------------------------------------------------------------------------------------------
// One low-priority worker thread runs editing jobs in order; results are collected on the message thread by
// poll(). Nothing here is touched by the audio callback.
class Jobs : private juce::Thread {
public:
 struct Job{juce::String label;std::function<juce::String(JobContext&)> work;std::function<void(const juce::String&)> done;};
 explicit Jobs(std::function<bool()> liveCheck={}):juce::Thread("Pulse edit jobs"),live(std::move(liveCheck)){}
 ~Jobs()override{cancelAll();signalThreadShouldExit();wake.signal();stopThread(-1);}
 void add(Job j){{std::lock_guard<std::mutex> l(lock);queue.push_back(std::move(j));}if(!isThreadRunning())startThread(juce::Thread::Priority::low);wake.signal();}
 bool busy()const{std::lock_guard<std::mutex> l(lock);return running||!queue.empty();}
 juce::String currentLabel()const{std::lock_guard<std::mutex> l(lock);return running?runningLabel:juce::String();}
 float progress()const{return context.progress.load();}
 void cancelAll(){{std::lock_guard<std::mutex> l(lock);queue.clear();}context.cancel=true;}
 // Message thread: completion callbacks of finished jobs. Returns how many finished.
 int poll(){std::vector<std::pair<std::function<void(const juce::String&)>,juce::String>> ready;{std::lock_guard<std::mutex> l(lock);ready.swap(finished);}
  for(auto& r:ready)if(r.first)r.first(r.second);return (int)ready.size();}
 // Tests: wait until idle, then deliver completions. Returns false on timeout.
 bool waitIdle(double seconds){const double end=juce::Time::getMillisecondCounterHiRes()+seconds*1000;while(busy()){if(juce::Time::getMillisecondCounterHiRes()>end)return false;juce::Thread::sleep(2);}poll();return true;}
private:
 void run()override{
  while(!threadShouldExit()){
   Job j;bool have=false;
   {std::lock_guard<std::mutex> l(lock);if(!queue.empty()){j=std::move(queue.front());queue.pop_front();running=true;runningLabel=j.label;have=true;}}
   if(!have){wake.wait(50);continue;}
   context.cancel=false;context.progress=0.f;context.live=live;context.busySince=0;
   juce::String result;
   try{result=j.work?j.work(context):juce::String();}catch(const std::exception& e){result=juce::String("Edit failed: ")+e.what();}catch(...){result="Edit failed.";}
   std::lock_guard<std::mutex> l(lock);finished.push_back({std::move(j.done),result});running=false;runningLabel.clear();
  }
 }
 std::function<bool()> live;JobContext context;juce::WaitableEvent wake;
 mutable std::mutex lock;std::deque<Job> queue;std::vector<std::pair<std::function<void(const juce::String&)>,juce::String>> finished;
 bool running=false;juce::String runningLabel;
};

// ---- Applying processed edits ---------------------------------------------------------------------------------
// The clip with new processing, keeping the same material in its window: the window is mapped back to the source
// through the old processing and forward through the new one; envelope, fades and transients follow.
inline AudioClip withProcessing(const AudioClip& c,const ClipProcessing& p){
 const auto& old=c.processing;
 const double s0=old.active()?warpInverse(old,(double)c.offset):(double)c.offset;
 const double s1=old.active()?warpInverse(old,(double)(c.offset+c.length)):(double)c.offset+(double)c.length*c.playbackRate;
 AudioClip r=c;r.processing=p;
 if(p.active()){r.playbackRate=1.0;r.offset=(Frame)std::llround(warpForward(p,s0));r.length=std::max<Frame>(1,(Frame)std::llround(warpForward(p,s1))-r.offset);}
 else if(old.active()){r.playbackRate=1.0;r.offset=(Frame)std::llround(s0);r.length=std::max<Frame>(1,(Frame)std::llround(s1-s0));}
 const double k=(double)r.length/(double)std::max<Frame>(1,c.length);
 for(auto& q:r.gainEnvelope)q.frame=std::min<Frame>(r.length,(Frame)std::llround(q.frame*k));
 r.gainEnvelope.erase(std::unique(r.gainEnvelope.begin(),r.gainEnvelope.end(),[](auto& a,auto& b){return a.frame==b.frame;}),r.gainEnvelope.end());
 r.fadeIn=std::min(r.length,(Frame)std::llround(c.fadeIn*k));r.fadeOut=std::min(r.length,(Frame)std::llround(c.fadeOut*k));
 r.transients.clear();
 for(auto t:c.transients){const double src=old.active()?warpInverse(old,(double)t):(double)t;const Frame m=(Frame)std::llround(p.active()?warpForward(p,src):src);if(r.transients.empty()||m>r.transients.back())r.transients.push_back(m);}
 if(!p.active()){r.file=c.original();r.source=juce::File{};}
 return r;
}
// Job body: renders the clip's processing (if any) and points the clip at the render; the original stays in `source`.
inline juce::String renderClipProcessing(juce::AudioFormatManager& formats,AudioClip& clip,JobContext* job=nullptr){
 const auto original=clip.original();
 if(!clip.processing.active()){clip.file=original;clip.source=juce::File{};return {};}
 juce::File out;if(auto e=renderProcessed(formats,original,clip.processing,out,job);e.isNotEmpty())return e;
 clip.source=original;clip.file=out;return {};
}
// Project load: re-creates missing renders of processed clips (not in the audio callback).
inline juce::String restoreRenders(juce::AudioFormatManager& formats,TimelineSession& s){
 for(auto& t:s.tracks)for(auto& c:t.clips)if(c.processing.active()){
  if(c.source==juce::File{}||!c.source.existsAsFile())return "Missing original audio: "+c.source.getFileName();
  if(auto e=renderClipProcessing(formats,c);e.isNotEmpty())return e;
 }
 return {};
}
}
