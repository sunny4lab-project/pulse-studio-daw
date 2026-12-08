#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "MixIntelligence.h"
#include "ChannelSpectrum.h"
// AI Engineer analysis: rule-based mix suggestions from measurements the audio callback already
// makes (per-channel peak, mean square and three-band energy, master loudness and true peak).
// Runs on the message thread at the UI refresh rate; it never touches audio and changes nothing
// itself. Suggestions are applied only when the operator chooses to, and every action is bounded.
// Standard library only, so the rules are unit-tested in the DSP test suite.
namespace pulse::mixai {

// Mixer strip roles (matching the strip's Role menu ids).
enum Role { general=1, leadVocal=2, speech=3, backingVocal=4, drums=5, bass=6, keysGuitar=7 };
inline bool isVoice(int r){return r==leadVocal||r==speech||r==backingVocal;}

struct ChannelMetrics {
 std::string name;
 int role=general;
 bool muted=false,locked=false,toneBypass=false;
 float peak=0.f;                         // input peak, linear (pre-fader)
 float meanSquare=0.f;                   // input mean square (power)
 std::array<float,3> band{};             // low (<250 Hz), mid (250 Hz-2 kHz), high (>2 kHz) power
 float fader=1.f;                        // linear fader gain
 float highPassHz=0.f,trimDb=0.f,deEssDb=-80.f,presenceGainDb=0.f; // presence = EQ band 7 (2.5 kHz)
 // Optional FFT bands (ChannelSpectrum.h), measured on demand; when present the tone rules use
 // them instead of the three broad bands.
 bool hasSpectrum=false;
 std::array<float,spectrum::bandCount> spectrum{};
 float spectrumShare(int first,int last)const{float t=0,s=0;for(int b=0;b<spectrum::bandCount;++b){t+=spectrum[(size_t)b];if(b>=first&&b<=last)s+=spectrum[(size_t)b];}return t>1e-20f?s/t:0.f;}
};
struct MasterMetrics {
 float shortLufs=-100.f,truePeakDb=-100.f,targetLufs=-18.f;
 bool limiterOn=false,active=false;
};

enum class Action { none, setTrim, setHighPass, setDeEss, setPresenceCut, enableLimiter };
struct Suggestion {
 int channel=-1;                         // -1 = master
 Action action=Action::none;
 float value=0.f,previous=0.f;           // target and current value of the parameter the action sets
 int priority=2;                         // 0 = protect (clipping/peaks), 1 = tone, 2 = level/info
 std::string key,title,detail;
 bool canApply()const{return action!=Action::none;}
};

inline float toDb(float linear){return 20.f*std::log10(std::max(1e-9f,linear));}
inline float powerDb(float power){return 10.f*std::log10(std::max(1e-12f,power));}
inline std::string fmt(const char* f,double v){char b[64];std::snprintf(b,sizeof b,f,v);return b;}
inline float roundHalf(float v){return std::round(v*2.f)/2.f;}

struct Thresholds {
 static constexpr float signalPeak=.0032f;      // -50 dBFS: below this a channel counts as silent
 static constexpr float clipDb=-1.f;            // input peak above this risks clipping
 static constexpr float headroomDb=-6.f;        // trim target for a clipping input
 static constexpr float quietPeakDb=-30.f;      // a present but very low input...
 static constexpr float quietTargetDb=-18.f;    // ...is raised so its peak sits here
 static constexpr float lowShareVoice=.40f;     // low-band share that suggests rumble/proximity on voices
 static constexpr float lowShareKeys=.55f;
 static constexpr float highShareVoice=.45f;    // high-band share that suggests sibilance
 // FFT-based (ChannelSpectrum): finer bands, so lower and more specific shares.
 static constexpr float rumbleShareVoice=.30f;  // below 160 Hz on a voice
 static constexpr float subShare=.12f;          // below 80 Hz on any voice or keys/guitar
 static constexpr float rumbleShareKeys=.40f;   // below 160 Hz on keys/guitar
 static constexpr float sibilanceShare=.20f;    // 5-10 kHz on a voice
 static constexpr float truePeakDb=-1.f;
 static constexpr float loudnessWindowLu=3.f;
 static constexpr double showAfter=1.5;         // condition must hold this long before it is shown
 static constexpr double keepFor=3.0;           // and is kept this long after it clears (no flicker)
};

// Pure rules: what the current measurements suggest, with no smoothing over time.
inline std::vector<Suggestion> evaluate(const std::vector<ChannelMetrics>& channels,const MasterMetrics& master){
 std::vector<Suggestion> out;
 float vocalMid=0.f,vocalPresence=0.f;bool vocalSpectrum=false;
 for(const auto& c:channels)if(!c.muted&&c.peak>Thresholds::signalPeak&&(c.role==leadVocal||c.role==speech)){
  vocalMid+=c.band[1]*c.fader*c.fader;
  if(c.hasSpectrum){vocalPresence+=(c.spectrum[5]+c.spectrum[6])*c.fader*c.fader;vocalSpectrum=true;}}
 for(int i=0;i<(int)channels.size();++i){
  const auto& c=channels[(size_t)i];
  if(c.locked||c.muted||c.peak<=Thresholds::signalPeak)continue;
  const auto id=std::to_string(i)+":";const float peakDb=toDb(c.peak);
  if(peakDb>Thresholds::clipDb){
   const float trim=std::clamp(roundHalf(c.trimDb+(Thresholds::headroomDb-peakDb)),-24.f,24.f);
   if(trim<c.trimDb-.25f)out.push_back({i,Action::setTrim,trim,c.trimDb,0,id+"clip",c.name+": input near clipping",
    "Peak "+fmt("%.1f",peakDb)+" dBFS. Lower trim to "+fmt("%.1f",trim)+" dB for 6 dB headroom."});
  }else if(peakDb<Thresholds::quietPeakDb){
   const float trim=std::clamp(roundHalf(c.trimDb+std::min(12.f,Thresholds::quietTargetDb-peakDb)),-24.f,24.f);
   if(trim>c.trimDb+.25f)out.push_back({i,Action::setTrim,trim,c.trimDb,2,id+"quiet",c.name+": input level low",
    "Peak "+fmt("%.1f",peakDb)+" dBFS. Raise trim to "+fmt("%.1f",trim)+" dB, or check the preamp gain."});
  }
  const float total=c.band[0]+c.band[1]+c.band[2];
  if(total<=1e-12f&&!c.hasSpectrum)continue;
  const bool voice=isVoice(c.role);
  if(c.hasSpectrum){
   // FFT bands: rumble below 80/160 Hz, sibilance at 5-10 kHz, vocal competition at 1.25-5 kHz.
   const float sub=c.spectrumShare(0,0),rumble=c.spectrumShare(0,1),sib=c.spectrumShare(7,7);
   const bool lowEnd=(voice&&(rumble>Thresholds::rumbleShareVoice||sub>Thresholds::subShare))||(c.role==keysGuitar&&(rumble>Thresholds::rumbleShareKeys||sub>Thresholds::subShare));
   if(!c.toneBypass&&c.highPassHz<60.f&&lowEnd){
    const float hz=c.role==speech?120.f:voice?100.f:80.f;
    out.push_back({i,Action::setHighPass,hz,c.highPassHz,1,id+"hpf",c.name+": low-end build-up",
     fmt("%.0f",rumble*100.0)+"% of energy is below 160 Hz ("+fmt("%.0f",sub*100.0)+"% below 80 Hz). High-pass at "+fmt("%.0f",hz)+" Hz to clear rumble and proximity boom."});
   }
   if(!c.toneBypass&&voice&&sib>Thresholds::sibilanceShare&&c.deEssDb<=-79.f)
    out.push_back({i,Action::setDeEss,-30.f,c.deEssDb,1,id+"deess",c.name+": bright or sibilant",
     fmt("%.0f",sib*100.0)+"% of energy is at 5-10 kHz. Enable the de-esser at -30 dB."});
   if(!c.toneBypass&&(c.role==keysGuitar||c.role==bass)&&std::abs(c.presenceGainDb)<.01f){
    const float cut=vocalSpectrum?maskingCut((c.spectrum[5]+c.spectrum[6])*c.fader*c.fader,vocalPresence):maskingCut(c.band[1]*c.fader*c.fader,vocalMid);
    if(cut<-.25f)out.push_back({i,Action::setPresenceCut,roundHalf(cut),c.presenceGainDb,1,id+"mask",c.name+": masking the vocal",
     vocalSpectrum?"Competing energy at 1.25-5 kHz, where the vocal is intelligible. Cut "+fmt("%.1f",roundHalf(cut))+" dB at 2.5 kHz (unused EQ band 7).":"Competing midrange. Cut "+fmt("%.1f",roundHalf(cut))+" dB at 2.5 kHz (unused EQ band 7)."});
   }
   continue;
  }
  const float low=c.band[0]/total,high=c.band[2]/total;
  if(!c.toneBypass&&c.highPassHz<60.f&&((voice&&low>Thresholds::lowShareVoice)||(c.role==keysGuitar&&low>Thresholds::lowShareKeys))){
   const float hz=c.role==speech?120.f:voice?100.f:80.f;
   out.push_back({i,Action::setHighPass,hz,c.highPassHz,1,id+"hpf",c.name+": low-end build-up",
    fmt("%.0f",low*100.0)+"% of energy is below 250 Hz. High-pass at "+fmt("%.0f",hz)+" Hz to clear rumble and proximity boom."});
  }
  if(!c.toneBypass&&voice&&high>Thresholds::highShareVoice&&c.deEssDb<=-79.f)
   out.push_back({i,Action::setDeEss,-30.f,c.deEssDb,1,id+"deess",c.name+": bright or sibilant",
    fmt("%.0f",high*100.0)+"% of energy is above 2 kHz. Enable the de-esser at -30 dB."});
  if(!c.toneBypass&&(c.role==keysGuitar||c.role==bass)&&std::abs(c.presenceGainDb)<.01f){
   const float cut=maskingCut(c.band[1]*c.fader*c.fader,vocalMid);
   if(cut<-.25f)out.push_back({i,Action::setPresenceCut,roundHalf(cut),c.presenceGainDb,1,id+"mask",c.name+": masking the vocal",
    "Competing midrange. Cut "+fmt("%.1f",roundHalf(cut))+" dB at 2.5 kHz (unused EQ band 7)."});
  }
 }
 if(master.active){
  if(master.truePeakDb>Thresholds::truePeakDb&&!master.limiterOn)
   out.push_back({-1,Action::enableLimiter,1.f,0.f,0,"m:tp","Master: true peak over -1 dBTP",
    "Estimated "+fmt("%.1f",master.truePeakDb)+" dBTP. Enable the master limiter (ceiling unchanged)."});
  if(master.shortLufs>-60.f){
   const float err=master.shortLufs-master.targetLufs;
   if(std::abs(err)>Thresholds::loudnessWindowLu)
    out.push_back({-1,Action::none,0.f,0.f,2,"m:lufs",err>0?"Master louder than target":"Master quieter than target",
     fmt("%.1f",std::abs(err))+(err>0?" LU above ":" LU below ")+fmt("%.0f",master.targetLufs)+" LUFS. Adjust the master fader or use Auto master."});
  }
 }
 std::stable_sort(out.begin(),out.end(),[](const Suggestion& a,const Suggestion& b){return a.priority!=b.priority?a.priority<b.priority:a.channel<b.channel;});
 return out;
}

// Adds time behaviour: a condition must persist before it is shown and is held briefly after it
// clears, so suggestions do not flicker with the music. Dismissed keys stay hidden until their
// condition has cleared. Applied suggestions disappear once the measurement no longer triggers them.
class Analyzer {
public:
 const std::vector<Suggestion>& update(const std::vector<ChannelMetrics>& channels,const MasterMetrics& master,double dt){
  dt=std::clamp(dt,0.0,2.0);
  auto now=evaluate(channels,master);
  for(auto& [k,s]:seen)s.present=false;
  for(auto& s:now){auto& st=seen[s.key];st.present=true;st.held+=dt;st.absent=0;st.latest=s;}
  for(auto it=seen.begin();it!=seen.end();){
   auto& st=it->second;
   if(!st.present){st.absent+=dt;st.held=st.shown?st.held:0;
    if(st.absent>=Thresholds::keepFor||!st.shown){dismissed.erase(it->first);it=seen.erase(it);continue;}}
   if(st.held>=Thresholds::showAfter)st.shown=true;
   ++it;
  }
  visible.clear();
  for(auto& [k,st]:seen)if(st.shown&&!dismissed.count(k))visible.push_back(st.latest);
  std::stable_sort(visible.begin(),visible.end(),[](const Suggestion& a,const Suggestion& b){return a.priority!=b.priority?a.priority<b.priority:a.channel<b.channel;});
  return visible;
 }
 void dismiss(const std::string& key){dismissed[key]=true;visible.erase(std::remove_if(visible.begin(),visible.end(),[&](const Suggestion& s){return s.key==key;}),visible.end());}
 // After applying, hide the suggestion at once; it returns only if the condition persists afresh.
 void applied(const std::string& key){seen.erase(key);dismiss(key);dismissed.erase(key);}
 void reset(){seen.clear();dismissed.clear();visible.clear();}
 const std::vector<Suggestion>& current()const{return visible;}
private:
 struct State{Suggestion latest;double held=0,absent=0;bool present=false,shown=false;};
 std::map<std::string,State> seen;std::map<std::string,bool> dismissed;std::vector<Suggestion> visible;
};

} // namespace pulse::mixai
