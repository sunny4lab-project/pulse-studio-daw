#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>
#include "MixAnalysis.h"
// AI Control Room: operator commands for the AI Engineer ("tighten the vocals", "balance the band",
// "fix the muddy keys", "get the stream ready", "master to -14"). A command becomes a plan of
// bounded changes to the built-in processors (trim, fader, high-pass, EQ, de-esser, compressor,
// gate, broadcast send and EQ, broadcast master, master limiter and gain), each with the measured
// reason, plus recommendations for plugins that are actually installed. Planning is pure and runs
// on the message thread; nothing is applied until the operator applies the reviewed plan.
// Rule-based and local: no network, no model download. Standard library only (unit-tested).
namespace pulse::mixai::commands {

enum class Intent { vocal, balance, eq, dynamics, broadcast, mastering };
inline const char* intentName(Intent i){
 switch(i){case Intent::vocal:return "Vocal processing";case Intent::balance:return "Instrument balance";case Intent::eq:return "EQ correction";
  case Intent::dynamics:return "Dynamics";case Intent::broadcast:return "Broadcast mix";case Intent::mastering:return "Mastering";}
 return "";
}
enum class Param { faderDb, trimDb, highPassHz, eqGainDb, deEssDb, compThresholdDb, compRatio, gateDb,
                   broadcastSendDb, broadcastEqDb, broadcastMasterDb, masterDb, limiterOn, limiterCeilingDb };
enum class Scope { channel, broadcastMaster, master };

struct Change {
 Scope scope=Scope::channel;
 int channel=-1;              // mixer channel (Scope::channel)
 Param param=Param::faderDb;
 int band=-1;                 // EQ band (eqGainDb: channel band 0-7, broadcastEqDb: 0-2)
 float previous=0.f,value=0.f;
 std::string target,label,reason;
 bool accepted=true;          // the operator can reject single changes while reviewing
};
struct Processor { std::string name,manufacturer,category; bool instrument=false; };

// Channel state = the AI Engineer's measurements plus the current settings a plan may change.
struct ChannelState : ChannelMetrics {
 float compThresholdDb=-18.f,compRatio=1.f,gateDb=-80.f;
 std::array<float,8> eqGain{};
 bool onBroadcast=false;float broadcastGain=0.f;   // linear 0..1.5
};
struct MixState {
 std::vector<ChannelState> channels;
 MasterMetrics master;float masterDb=-6.f,limiterCeilingDb=-1.f;
 float broadcastShortLufs=-100.f,broadcastTruePeakDb=-100.f,broadcastMasterDb=0.f;bool broadcastActive=false;
 std::array<float,3> broadcastEq{};
 std::vector<Processor> plugins;
};
struct Plan {
 std::string command;
 std::vector<Intent> intents;
 std::vector<Change> changes;
 std::vector<std::string> notes;   // measured findings and plugin recommendations (never applied)
 std::string error;
 bool empty()const{return changes.empty();}
 int acceptedCount()const{return (int)std::count_if(changes.begin(),changes.end(),[](const Change& c){return c.accepted;});}
};

// Built-in processor limits (same bounds as the mixer controls).
struct Bounds {
 static constexpr float faderMin=-60.f,faderMax=3.5f,faderStep=6.f;   // one plan moves a fader by at most 6 dB
 static constexpr float hpMax=250.f,eqMax=3.f,deEssOff=-80.f,ratioMax=8.f;
 static constexpr float broadcastMasterStep=3.f,masterStep=3.f;
};

inline std::string lower(std::string s){for(auto& c:s)c=(char)std::tolower((unsigned char)c);return s;}
inline bool has(const std::string& text,std::initializer_list<const char*> words){for(auto* w:words)if(text.find(w)!=std::string::npos)return true;return false;}
inline bool hasAny(const std::string& text,const std::vector<const char*>& words){for(auto* w:words)if(text.find(w)!=std::string::npos)return true;return false;}
inline float gainDb(float linear){return 20.f*std::log10(std::max(1e-6f,linear));}
inline float fromDb(float db){return std::pow(10.f,db/20.f);}
inline float level(const ChannelState& c){return powerDb(c.meanSquare)+gainDb(c.fader);}   // post-fader loudness estimate
inline bool live(const ChannelState& c){return !c.muted&&c.peak>Thresholds::signalPeak;}
inline float lowShare(const ChannelState& c){if(c.hasSpectrum)return c.spectrumShare(0,1);const float t=c.band[0]+c.band[1]+c.band[2];return t>0?c.band[0]/t:0.f;}
inline float highShare(const ChannelState& c){if(c.hasSpectrum)return c.spectrumShare(7,7);const float t=c.band[0]+c.band[1]+c.band[2];return t>0?c.band[2]/t:0.f;}
inline float muddyShare(const ChannelState& c){if(c.hasSpectrum)return c.spectrumShare(2,2);const float t=c.band[0]+c.band[1]+c.band[2];return t>0?c.band[1]/t*.5f:0.f;}

// Mix level of each role relative to the lead voice, in dB (speech-forward for broadcast).
inline float roleOffset(int role,bool broadcast){
 switch(role){case leadVocal:case speech:return 0.f;case backingVocal:return -6.f;case drums:return broadcast?-6.f:-3.f;case bass:return broadcast?-7.f:-4.f;case keysGuitar:return -6.f;default:return -6.f;}
}

// Which channels a command names: by channel name, then by role words; none = the intent decides.
inline std::vector<int> namedChannels(const std::string& text,const MixState& s){
 std::vector<int> out;
 for(int i=0;i<(int)s.channels.size();++i){const auto n=lower(s.channels[(size_t)i].name);if(n.size()>=3&&text.find(n)!=std::string::npos)out.push_back(i);}
 if(!out.empty())return out;
 auto role=[&](std::initializer_list<int> roles){for(int i=0;i<(int)s.channels.size();++i)if(std::find(roles.begin(),roles.end(),s.channels[(size_t)i].role)!=roles.end())out.push_back(i);};
 if(has(text,{"lead vocal","lead vox","worship leader","singer"}))role({leadVocal});
 else if(has(text,{"backing","bgv","choir","harmony"}))role({backingVocal});
 else if(has(text,{"vocal","vox","voice"}))role({leadVocal,backingVocal,speech});
 if(has(text,{"speech","pastor","sermon","speaker","preacher","talk"}))role({speech});
 if(has(text,{"drum","kick","snare","percussion"}))role({drums});
 if(has(text,{"bass"}))role({bass});
 if(has(text,{"keys","piano","organ","guitar","synth","pad"}))role({keysGuitar});
 std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());
 return out;
}
inline std::vector<Intent> intentsOf(const std::string& t){
 std::vector<Intent> v;auto add=[&](Intent i){if(std::find(v.begin(),v.end(),i)==v.end())v.push_back(i);};
 if(has(t,{"vocal","vox","voice","singer","speech","pastor","sermon","sibilan","de-ess","deess","essy"}))add(Intent::vocal);
 if(has(t,{"balance","level","louder","quieter","softer","turn up","turn down","sit","blend","instrument","band"}))add(Intent::balance);
 if(has(t,{" eq","eq ","equali","muddy","mud","boomy","boom","rumble","harsh","thin","dull","bright","tone","clarity","presence"})||t.rfind("eq",0)==0)add(Intent::eq);
 if(has(t,{"compress","dynamic","control","even out","punch","gate","peaks","squash"}))add(Intent::dynamics);
 if(has(t,{"broadcast","stream","livestream","online","feed"}))add(Intent::broadcast);
 if(has(t,{"master","lufs","loudness","limiter","finali"}))add(Intent::mastering);
 return v;
}

class Planner {
public:
 Plan plan(const std::string& command,const MixState& s){
  Plan p;p.command=command;const auto text=" "+lower(command)+" ";
  p.intents=intentsOf(text);
  if(p.intents.empty()){p.error="Say what to work on: vocals, balance, EQ, dynamics, broadcast mix or mastering.";return p;}
  const auto named=namedChannels(text,s);
  for(auto intent:p.intents){
   switch(intent){
    case Intent::vocal:vocal(p,s,text,named);break;
    case Intent::balance:balance(p,s,text,named);break;
    case Intent::eq:eq(p,s,text,named);break;
    case Intent::dynamics:dynamics(p,s,text,named);break;
    case Intent::broadcast:broadcast(p,s,text,named);break;
    case Intent::mastering:mastering(p,s,text);break;
   }
   recommendPlugins(p,s,intent);
  }
  dedupe(p);
  if(p.changes.empty()&&p.notes.empty())p.notes.push_back("Nothing to change: the measured channels are already within the targets for this request.");
  return p;
 }
private:
 // Several intents may touch one parameter: the last wins, keeping the first previous value.
 static void dedupe(Plan& p){
  std::vector<Change> out;
  for(auto& c:p.changes){
   auto it=std::find_if(out.begin(),out.end(),[&](const Change& o){return o.scope==c.scope&&o.channel==c.channel&&o.param==c.param&&o.band==c.band;});
   if(it==out.end()){if(std::abs(c.value-c.previous)>1e-3f)out.push_back(c);}
   else{const float prev=it->previous;*it=c;it->previous=prev;}
  }
  out.erase(std::remove_if(out.begin(),out.end(),[](const Change& c){return std::abs(c.value-c.previous)<=1e-3f;}),out.end());
  p.changes=std::move(out);
 }
 static void add(Plan& p,const ChannelState& c,int index,Param param,int band,float previous,float value,const std::string& label,const std::string& reason){
  if(c.locked){p.notes.push_back(c.name+" is locked: "+label+" not planned.");return;}
  Change x;x.scope=Scope::channel;x.channel=index;x.param=param;x.band=band;x.previous=previous;x.value=value;x.target=c.name;x.label=label;x.reason=reason;p.changes.push_back(x);
 }
 static std::vector<int> pick(const MixState& s,const std::vector<int>& named,bool voicesOnly){
  if(!named.empty())return named;
  std::vector<int> v;for(int i=0;i<(int)s.channels.size();++i){const auto& c=s.channels[(size_t)i];if(live(c)&&(!voicesOnly||isVoice(c.role)))v.push_back(i);}
  return v;
 }
 void vocal(Plan& p,const MixState& s,const std::string& t,const std::vector<int>& named){
  auto list=pick(s,named,true);
  if(list.empty()){p.notes.push_back("No vocal or speech channel with signal: set a channel's role to Lead vocal, Backing vocal or Speech.");return;}
  for(int i:list){const auto& c=s.channels[(size_t)i];if(!live(c)){p.notes.push_back(c.name+": no signal measured; vocal processing skipped.");continue;}
   const float hpTarget=c.role==speech?100.f:c.role==backingVocal?120.f:90.f;
   if(c.highPassHz<hpTarget-1)add(p,c,i,Param::highPassHz,-1,c.highPassHz,hpTarget,"High-pass "+mixai::fmt("%.0f Hz",hpTarget),"Removes rumble and handling noise below the voice"+(lowShare(c)>.25f?mixai::fmt(" (low share %.0f%%)",lowShare(c)*100):std::string()));
   const float pk=toDb(c.peak);
   const float ratio=c.role==speech?2.5f:3.f,threshold=std::clamp(roundHalf(pk-10.f),-40.f,-6.f);
   if(c.compRatio<ratio-.05f||std::abs(c.compThresholdDb-threshold)>2.f){
    add(p,c,i,Param::compRatio,-1,c.compRatio,std::max(c.compRatio,ratio),mixai::fmt("Compressor ratio %.1f:1",std::max(c.compRatio,ratio)),"Evens out the vocal level");
    add(p,c,i,Param::compThresholdDb,-1,c.compThresholdDb,threshold,mixai::fmt("Compressor threshold %.1f dB",threshold),mixai::fmt("10 dB under the measured peak (%.1f dBFS)",pk));}
   const bool sibilant=highShare(c)>(c.hasSpectrum?Thresholds::sibilanceShare:Thresholds::highShareVoice)||has(t,{"sibilan","de-ess","deess","essy","harsh"});
   if(sibilant&&c.deEssDb<=-60.f){const float th=std::clamp(roundHalf(pk-18.f),-50.f,-12.f);
    add(p,c,i,Param::deEssDb,-1,c.deEssDb,th,mixai::fmt("De-esser threshold %.1f dB",th),highShare(c)>0?mixai::fmt("High-frequency share %.0f%%",highShare(c)*100):"Requested by the operator");}
   if(has(t,{"clarity","presence","clear","cut through","intelligib"})){const float g=std::min(c.eqGain[6]+2.f,Bounds::eqMax);
    add(p,c,i,Param::eqGainDb,6,c.eqGain[6],g,mixai::fmt("Presence EQ (2.5 kHz) %+.1f dB",g),"Lifts intelligibility");}
  }
 }
 void balance(Plan& p,const MixState& s,const std::string& t,const std::vector<int>& named){
  // Explicit "louder"/"quieter" on named channels: 3 dB per request.
  const bool up=has(t,{"louder","turn up","bring up","more "}),down=has(t,{"quieter","softer","turn down","bring down","less "});
  if(!named.empty()&&(up||down)){
   for(int i:named){const auto& c=s.channels[(size_t)i];const float now=gainDb(c.fader),next=std::clamp(now+(up?3.f:-3.f),Bounds::faderMin,Bounds::faderMax);
    add(p,c,i,Param::faderDb,-1,now,next,mixai::fmt("Fader %+.1f dB",next),up?"Requested louder":"Requested quieter");}
   return;}
  // Role-based balance against the loudest voice (or the loudest channel).
  std::vector<int> list;for(int i=0;i<(int)s.channels.size();++i)if(live(s.channels[(size_t)i]))list.push_back(i);
  if(list.size()<2){p.notes.push_back("Balance needs at least two channels with signal.");return;}
  float ref=-200.f;int refRole=general;
  for(int i:list){const auto& c=s.channels[(size_t)i];if(isVoice(c.role)&&c.role!=backingVocal&&level(c)>ref){ref=level(c);refRole=c.role;}}
  if(ref<-150.f){for(int i:list)ref=std::max(ref,level(s.channels[(size_t)i])-roleOffset(s.channels[(size_t)i].role,false));refRole=general;}
  p.notes.push_back(refRole==general?"Balance reference: loudest channel (no lead voice with signal).":"Balance reference: the lead voice.");
  const auto& subset=named.empty()?list:named;
  for(int i:subset){const auto& c=s.channels[(size_t)i];if(!live(c))continue;if(refRole!=general&&isVoice(c.role)&&c.role!=backingVocal)continue;
   const float want=ref+roleOffset(c.role,false),error=want-level(c);if(std::abs(error)<1.5f)continue;
   const float now=gainDb(c.fader),next=std::clamp(roundHalf(now+std::clamp(error,-Bounds::faderStep,Bounds::faderStep)),Bounds::faderMin,Bounds::faderMax);
   add(p,c,i,Param::faderDb,-1,now,next,mixai::fmt("Fader %+.1f dB",next),mixai::fmt("%.1f dB from its target level",error));}
 }
 void eq(Plan& p,const MixState& s,const std::string& t,const std::vector<int>& named){
  auto list=pick(s,named,false);
  if(list.empty()){p.notes.push_back("No channel with signal to correct.");return;}
  for(int i:list){const auto& c=s.channels[(size_t)i];if(!live(c))continue;
   const bool keys=c.role==keysGuitar,voice=isVoice(c.role);
   if((voice||keys||has(t,{"rumble","boom"}))&&(has(t,{"rumble","boomy","boom"})||lowShare(c)>(voice?Thresholds::rumbleShareVoice:Thresholds::rumbleShareKeys))&&c.role!=bass&&c.role!=drums){
    const float hp=std::min(Bounds::hpMax,voice?100.f:80.f);if(c.highPassHz<hp-1)add(p,c,i,Param::highPassHz,-1,c.highPassHz,hp,mixai::fmt("High-pass %.0f Hz",hp),mixai::fmt("Low-frequency build-up (%.0f%% below 160 Hz)",lowShare(c)*100));}
   if(has(t,{"muddy","mud","boxy","cloudy"})||(has(t,{" eq","eq "})&&muddyShare(c)>.3f)){const float g=std::max(c.eqGain[4]-2.5f,-Bounds::eqMax);
    add(p,c,i,Param::eqGainDb,4,c.eqGain[4],g,mixai::fmt("EQ 250 Hz %+.1f dB",g),"Reduces low-mid mud");}
   if(has(t,{"harsh","brittle","piercing"})){const float g=std::max(c.eqGain[6]-2.f,-Bounds::eqMax);
    add(p,c,i,Param::eqGainDb,6,c.eqGain[6],g,mixai::fmt("EQ 2.5 kHz %+.1f dB",g),"Softens harshness");}
   if(has(t,{"dull","dark","air"})){const float g=std::min(c.eqGain[2]+2.f,Bounds::eqMax);
    add(p,c,i,Param::eqGainDb,2,c.eqGain[2],g,mixai::fmt("EQ 6.5 kHz %+.1f dB",g),"Adds air");}
   if(has(t,{"thin","weak","body"})){const float g=std::min(c.eqGain[0]+2.f,Bounds::eqMax);
    add(p,c,i,Param::eqGainDb,0,c.eqGain[0],g,mixai::fmt("EQ 120 Hz %+.1f dB",g),"Adds body");}
  }
 }
 void dynamics(Plan& p,const MixState& s,const std::string& t,const std::vector<int>& named){
  auto list=pick(s,named,false);
  for(int i:list){const auto& c=s.channels[(size_t)i];if(!live(c))continue;
   const float pk=toDb(c.peak);
   const float ratio=c.role==bass?4.f:c.role==drums?2.5f:isVoice(c.role)?3.f:2.f;const float threshold=std::clamp(roundHalf(pk-(c.role==drums?6.f:10.f)),-40.f,-6.f);
   if(c.compRatio<ratio-.05f)add(p,c,i,Param::compRatio,-1,c.compRatio,ratio,mixai::fmt("Compressor ratio %.1f:1",ratio),"Role default for "+std::string(c.role==bass?"bass":c.role==drums?"drums":isVoice(c.role)?"voices":"instruments"));
   if(std::abs(c.compThresholdDb-threshold)>2.f)add(p,c,i,Param::compThresholdDb,-1,c.compThresholdDb,threshold,mixai::fmt("Compressor threshold %.1f dB",threshold),mixai::fmt("Under the measured peak (%.1f dBFS)",pk));
   if(has(t,{"gate"})&&c.role==drums&&c.gateDb<=-79.f){const float g=std::clamp(roundHalf(pk-30.f),-70.f,-20.f);
    add(p,c,i,Param::gateDb,-1,c.gateDb,g,mixai::fmt("Gate threshold %.1f dB",g),"Removes spill between hits");}
  }
 }
 void broadcast(Plan& p,const MixState& s,const std::string&,const std::vector<int>& named){
  if(!s.broadcastActive)p.notes.push_back("Broadcast output is not running: levels are planned from the FOH measurements.");
  std::vector<int> list;for(int i=0;i<(int)s.channels.size();++i){const auto& c=s.channels[(size_t)i];if(live(c)&&c.onBroadcast)list.push_back(i);}
  if(!named.empty()){std::vector<int> v;for(int i:list)if(std::find(named.begin(),named.end(),i)!=named.end())v.push_back(i);list=v;}
  if(list.empty())p.notes.push_back("No channel with signal is sent to Broadcast.");
  float ref=-200.f;for(int i:list){const auto& c=s.channels[(size_t)i];if(isVoice(c.role)&&c.role!=backingVocal)ref=std::max(ref,powerDb(c.meanSquare)+gainDb(c.broadcastGain));}
  if(ref<-150.f)for(int i:list){const auto& c=s.channels[(size_t)i];ref=std::max(ref,powerDb(c.meanSquare)+gainDb(c.broadcastGain)-roleOffset(c.role,true));}
  for(int i:list){const auto& c=s.channels[(size_t)i];if(isVoice(c.role)&&c.role!=backingVocal)continue;
   const float error=ref+roleOffset(c.role,true)-(powerDb(c.meanSquare)+gainDb(c.broadcastGain));if(std::abs(error)<1.5f)continue;
   const float now=gainDb(c.broadcastGain),next=std::clamp(roundHalf(now+std::clamp(error,-Bounds::faderStep,Bounds::faderStep)),-60.f,3.5f);
   add(p,c,i,Param::broadcastSendDb,-1,now,next,mixai::fmt("Broadcast level %+.1f dB",next),mixai::fmt("Speech-forward broadcast balance (%.1f dB off)",error));}
  // Broadcast master EQ: tame low end that small speakers and codecs cannot carry.
  float low=0,total=0;for(int i:list){const auto& c=s.channels[(size_t)i];low+=c.band[0];total+=c.band[0]+c.band[1]+c.band[2];}
  if(total>0&&low/total>.45f&&s.broadcastEq[0]>-2.f){Change x;x.scope=Scope::broadcastMaster;x.param=Param::broadcastEqDb;x.band=0;x.previous=s.broadcastEq[0];x.value=std::max(-6.f,s.broadcastEq[0]-2.f);
   x.target="Broadcast master";x.label=mixai::fmt("Broadcast EQ 120 Hz %+.1f dB",x.value);x.reason=mixai::fmt("Low end is %.0f%% of the broadcast mix",low/total*100);p.changes.push_back(x);}
  // Broadcast master level toward -16 LUFS (stream platforms normalise near there).
  if(s.broadcastActive&&s.broadcastShortLufs>-60.f){const float error=-16.f-s.broadcastShortLufs;
   if(std::abs(error)>1.f){float step=std::clamp(error,-Bounds::broadcastMasterStep,Bounds::broadcastMasterStep);if(step>0)step=std::min(step,std::max(0.f,-1.f-s.broadcastTruePeakDb));
    if(std::abs(step)>.25f){Change x;x.scope=Scope::broadcastMaster;x.param=Param::broadcastMasterDb;x.previous=s.broadcastMasterDb;x.value=std::clamp(roundHalf(s.broadcastMasterDb+step),-60.f,6.f);
     x.target="Broadcast master";x.label=mixai::fmt("Broadcast master %+.1f dB",x.value);x.reason=mixai::fmt("Broadcast at %.1f LUFS, target -16",s.broadcastShortLufs);p.changes.push_back(x);}}}
 }
 void mastering(Plan& p,const MixState& s,const std::string& t){
  float target=s.master.targetLufs;
  if(t.find("-14")!=std::string::npos)target=-14.f;else if(t.find("-16")!=std::string::npos)target=-16.f;else if(t.find("-18")!=std::string::npos)target=-18.f;else if(t.find("-23")!=std::string::npos)target=-23.f;
  if(!s.master.limiterOn){Change x;x.scope=Scope::master;x.param=Param::limiterOn;x.previous=0;x.value=1;x.target="Master";x.label="Master limiter on";x.reason="Protects against overs before raising level";p.changes.push_back(x);}
  if(std::abs(s.limiterCeilingDb-(-1.f))>.05f){Change x;x.scope=Scope::master;x.param=Param::limiterCeilingDb;x.previous=s.limiterCeilingDb;x.value=-1.f;x.target="Master";x.label="Limiter ceiling -1.0 dB";x.reason="Leaves room for inter-sample peaks";p.changes.push_back(x);}
  if(s.master.shortLufs>-60.f){
   const float error=target-s.master.shortLufs;
   p.notes.push_back(mixai::fmt("Master is at %.1f LUFS short-term",s.master.shortLufs)+mixai::fmt(", target %.0f LUFS",target)+mixai::fmt(", true peak %.1f dBTP.",s.master.truePeakDb));
   if(std::abs(error)>1.f){float step=std::clamp(error,-Bounds::masterStep,Bounds::masterStep);
    if(step>0&&!s.master.limiterOn)step=std::min(step,std::max(0.f,-1.f-s.master.truePeakDb));
    if(std::abs(step)>.25f){Change x;x.scope=Scope::master;x.param=Param::masterDb;x.previous=s.masterDb;x.value=std::clamp(roundHalf(s.masterDb+step),-60.f,0.f);
     x.target="Master";x.label=mixai::fmt("Master fader %+.1f dB",x.value);x.reason=mixai::fmt("%.1f LU from the target",error);p.changes.push_back(x);}
    if(std::abs(error)>Bounds::masterStep)p.notes.push_back(mixai::fmt("The remaining %.1f LU should come from the mix itself or a mastering processor, not a larger fader move.",std::abs(error)-Bounds::masterStep));}
  }else p.notes.push_back("Play the programme with the engine live to measure master loudness; only protection changes are planned.");
 }
 static void recommendPlugins(Plan& p,const MixState& s,Intent intent){
  std::vector<const char*> words;
  switch(intent){
   case Intent::vocal:words={"vocal","voice","de-ess","deess","channel strip","nectar"};break;
   case Intent::eq:words={"eq","equal","filter"};break;
   case Intent::dynamics:words={"comp","dynamic","gate","leveler"};break;
   case Intent::mastering:words={"master","limit","maxim","ozone","loud"};break;
   case Intent::broadcast:words={"loud","broadcast","limit","leveler"};break;
   case Intent::balance:return;
  }
  int n=0;
  for(auto& pl:s.plugins){if(pl.instrument)continue;const auto key=lower(pl.name+" "+pl.category);if(!hasAny(key,words))continue;
   p.notes.push_back(std::string("Installed plugin for ")+intentName(intent)+": "+pl.name+(pl.manufacturer.empty()?std::string():" ("+pl.manufacturer+")")+" - load it from Plugin Manager if the built-in processing is not enough.");
   if(++n==3)break;}
 }
};

} // namespace pulse::mixai::commands
