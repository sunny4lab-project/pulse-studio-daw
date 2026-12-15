#pragma once
// Phase 4 advanced routing: pure, JUCE-light helpers shared by the engine, the Routing page and the tests.
//  - Bus graph: every Main bus feeds the Main mix (toMain), another bus (0..busCount-1) or nothing (toNone, direct out only).
//    Cycles are refused on the message thread; the audio thread re-checks its own snapshot and breaks any cycle to Main.
//  - Alignment: plugin delay compensation over that graph (generalises DelayAlignment.h's two-stage plan).
//  - Signal graph: inputs, channels, buses, Main, AUX mixes, Broadcast and physical outputs, with operator-declared
//    loopback inputs (an output that comes back on an input). Used for feedback detection and signal-flow inspection.
// Everything marked noexcept is allocation-free and safe on the audio thread.
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <string>
#include "MixerTopology.h"
#include "SourceIdCore.h"

namespace pulse::routing {
constexpr int toMain=-1,toNone=-2;
constexpr int activityInputs=256;   // physical / virtual inputs with an activity indicator
constexpr int presetCount=8;

// ---- Bus graph ----
template<std::size_t N> bool validTarget(const std::array<int,N>& target,int bus) noexcept {
 const int t=target[(std::size_t)bus];return t==toMain||t==toNone||(t>=0&&t<(int)N&&t!=bus);
}
// Sources first: every bus appears before the bus it feeds. Returns how many buses were placed (N when acyclic).
template<std::size_t N> std::size_t sortBuses(const std::array<int,N>& target,std::array<int,N>& order) noexcept {
 std::array<int,N> pending{};for(std::size_t b=0;b<N;++b){const int t=target[b];if(t>=0&&t<(int)N&&t!=(int)b)++pending[(std::size_t)t];}
 std::size_t head=0,tail=0;
 for(std::size_t b=0;b<N;++b)if(pending[b]==0)order[tail++]=(int)b;
 while(head<tail){const int b=order[head++];const int t=target[(std::size_t)b];if(t>=0&&t<(int)N&&t!=b&&--pending[(std::size_t)t]==0)order[tail++]=t;}
 return tail;
}
template<std::size_t N> bool busOrder(const std::array<int,N>& target,std::array<int,N>& order) noexcept {return sortBuses(target,order)==N;}
// Sanitises a snapshot in place: invalid targets and buses on a cycle go to Main, until the graph is acyclic.
// Returns how many targets were changed. Allocation-free (audio thread).
template<std::size_t N> int breakCycles(std::array<int,N>& target) noexcept {
 int changed=0;
 for(std::size_t b=0;b<N;++b)if(!validTarget(target,(int)b)){target[b]=toMain;++changed;}
 std::array<int,N> order{};
 for(std::size_t count=sortBuses(target,order);count<N;count=sortBuses(target,order)){
  std::array<bool,N> placed{};for(std::size_t k=0;k<count;++k)placed[(std::size_t)order[k]]=true;
  bool broke=false;for(std::size_t b=0;b<N&&!broke;++b)if(!placed[b]&&target[b]>=0){target[b]=toMain;++changed;broke=true;}
  if(!broke)break;
 }
 return changed;
}
template<std::size_t N> bool wouldCycle(std::array<int,N> target,int bus,int next) noexcept {
 if(bus<0||bus>=(int)N)return true;target[(std::size_t)bus]=next;if(!validTarget(target,bus))return true;std::array<int,N> order{};return !busOrder(target,order);
}
// Buses that reach `bus` (directly or through other buses), excluding itself.
template<std::size_t N> std::array<bool,N> feeders(const std::array<int,N>& target,int bus){
 std::array<bool,N> f{};bool grew=true;while(grew){grew=false;for(std::size_t b=0;b<N;++b){if(f[b]||(int)b==bus)continue;const int t=target[b];if(t==bus||(t>=0&&f[(std::size_t)t])){f[b]=true;grew=true;}}}return f;
}
// The bus chain from `bus` to its end (Main or none), bounded by N steps.
template<std::size_t N> std::vector<int> chain(const std::array<int,N>& target,int bus){
 std::vector<int> c;for(std::size_t step=0;step<=N&&bus>=0&&bus<(int)N;++step){c.push_back(bus);bus=target[(std::size_t)bus];}c.push_back(bus);return c;
}

// ---- Plugin delay compensation over the bus graph ----
// channelLatency[c] < 0 means "not processed this block". group[c] is the channel's bus.
// timelineLatency is the Arrangement path; routed marks buses that receive Arrangement playback.
// Outputs: channelDelay (per channel), busDelay (delay applied after a bus's own inserts, so its output lines up
// with the other inputs of its destination), arrangementDelay, arrival (when each bus's input is complete) and total.
template<std::size_t N> struct BusAlignment {
 std::array<int,N> busDelay{},arrival{},arrangementDelay{};std::array<bool,N> used{};int total=0;bool valid=false;
 // Phase 6: extra delay for a bus's AUX / FX sends so every send leaves at `total`, like the buses that feed Main.
 // Non-zero for a subgroup feeding another bus (its output lines up with that bus's input, earlier than Main) and for a
 // bus that feeds nothing but sends.
 std::array<int,N> sendDelay{};
};
template<std::size_t N> BusAlignment<N> planBusAlignment(const std::array<int,N>& target,const std::array<int,N>& order,
  const std::array<int,N>& channelMax,const std::array<bool,N>& channelUsed,const std::array<int,N>& busLatency,unsigned routed,int timelineLatency,int cap) noexcept {
 BusAlignment<N> p;p.total=timelineLatency;std::array<int,N> outTime{};
 for(std::size_t b=0;b<N;++b){p.used[b]=channelUsed[b];p.arrival[b]=channelUsed[b]?channelMax[b]:0;if(routed&(1u<<b)){p.used[b]=true;p.arrival[b]=std::max(p.arrival[b],timelineLatency);}}
 for(std::size_t k=0;k<N;++k){const int b=order[k];const auto ub=(std::size_t)b;
  if(!p.used[ub])continue;if(busLatency[ub]<0||busLatency[ub]>cap)return p;
  outTime[ub]=p.arrival[ub]+busLatency[ub];if(outTime[ub]>cap)return p;
  const int t=target[ub];
  if(t>=0&&t<(int)N){const auto ut=(std::size_t)t;p.arrival[ut]=p.used[ut]?std::max(p.arrival[ut],outTime[ub]):outTime[ub];p.used[ut]=true;}
  else if(t==toMain)p.total=std::max(p.total,outTime[ub]);}
 for(std::size_t b=0;b<N;++b){
  p.arrangementDelay[b]=(routed&(1u<<b))?p.arrival[b]-timelineLatency:0;
  if(!p.used[b]){p.busDelay[b]=0;continue;}
  const int t=target[b];
  p.busDelay[b]=t==toMain?p.total-outTime[b]:(t>=0&&t<(int)N)?p.arrival[(std::size_t)t]-outTime[b]:0;
  if(p.busDelay[b]<0)p.busDelay[b]=0;
  p.sendDelay[b]=std::max(0,p.total-(outTime[b]+p.busDelay[b]));}
 p.valid=p.total<=cap;return p;
}

// ---- Signal graph: feedback detection and signal-flow inspection ----
enum class Node:int{input=0,channel,bus,main,aux,broadcast,output};
struct NodeId{Node kind=Node::input;int index=0;bool operator==(const NodeId& o)const{return kind==o.kind&&index==o.index;}};
struct SignalGraph {
 std::vector<NodeId> nodes;std::vector<std::vector<int>> edges;
 int find(NodeId n)const{for(std::size_t i=0;i<nodes.size();++i)if(nodes[i]==n)return (int)i;return -1;}
 int node(NodeId n){if(const int i=find(n);i>=0)return i;nodes.push_back(n);edges.emplace_back();return (int)nodes.size()-1;}
 void link(NodeId a,NodeId b){const int i=node(a),j=node(b);auto& e=edges[(std::size_t)i];if(std::find(e.begin(),e.end(),j)==e.end())e.push_back(j);}
 // First directed cycle found, as node indices (empty when there is none).
 std::vector<int> cycle()const{
  const std::size_t n=nodes.size();std::vector<int> state(n,0),parent(n,-1);
  for(std::size_t root=0;root<n;++root){if(state[root])continue;
   std::vector<std::pair<int,std::size_t>> stack{{(int)root,0}};state[root]=1;
   while(!stack.empty()){auto& [v,next]=stack.back();const auto& out=edges[(std::size_t)v];
    if(next<out.size()){const int w=out[next++];
     if(state[(std::size_t)w]==1){std::vector<int> c{w};for(int x=v;x!=w&&x>=0;x=parent[(std::size_t)x])c.push_back(x);c.push_back(w);std::reverse(c.begin(),c.end());return c;}
     if(!state[(std::size_t)w]){state[(std::size_t)w]=1;parent[(std::size_t)w]=v;stack.push_back({w,0});}}
    else{state[(std::size_t)v]=2;stack.pop_back();}}}
  return {};}
 // Every path from `from` to an output node (or a dead end), depth-first, at most `limit` paths.
 std::vector<std::vector<int>> paths(NodeId from,std::size_t limit=64)const{
  std::vector<std::vector<int>> result;const int start=find(from);if(start<0)return result;
  std::vector<int> path{start};std::vector<std::size_t> cursor{0};
  while(!path.empty()&&result.size()<limit){const int v=path.back();const auto& out=edges[(std::size_t)v];std::size_t& c=cursor.back();
   if(out.empty()&&c==0){result.push_back(path);++c;}
   if(c<out.size()){const int w=out[c++];if(std::find(path.begin(),path.end(),w)==path.end()){path.push_back(w);cursor.push_back(0);}}
   else{path.pop_back();cursor.pop_back();}}
  return result;}
};

// ---- Plain-data routing snapshot (presets and project) ----
struct ChannelRoute{int source=-1,rightSource=-1,bus=3,broadcastSource=-2,broadcastRightSource=-1,broadcastBus=9,key=-1;};
struct BusRoute{int output=toMain,directFirst=-1;bool directMono=false,fxPre=false;std::array<bool,8> auxPre{};};
struct Snapshot {
 std::vector<ChannelRoute> channels;std::array<BusRoute,busCount> buses{};
 int masterPair=0,broadcastPair=-1;std::array<int,8> auxPair{{-1,-1,-1,-1,-1,-1,-1,-1}};   /* Phase 1: Broadcast Master has its own pair; AUX unassigned by default */std::array<int,8> copyPair{{-1,-1,-1,-1,-1,-1,-1,-1}};
 bool operator==(const Snapshot& o)const{
  if(channels.size()!=o.channels.size()||masterPair!=o.masterPair||broadcastPair!=o.broadcastPair||auxPair!=o.auxPair||copyPair!=o.copyPair)return false;
  for(std::size_t i=0;i<channels.size();++i){const auto& a=channels[i];const auto& b=o.channels[i];
   if(a.source!=b.source||a.rightSource!=b.rightSource||a.bus!=b.bus||a.broadcastSource!=b.broadcastSource||a.broadcastRightSource!=b.broadcastRightSource||a.broadcastBus!=b.broadcastBus||a.key!=b.key)return false;}
  for(std::size_t b=0;b<buses.size();++b){const auto& x=buses[b];const auto& y=o.buses[b];
   if(x.output!=y.output||x.directFirst!=y.directFirst||x.directMono!=y.directMono||x.fxPre!=y.fxPre||x.auxPre!=y.auxPre)return false;}
  return true;}
};
// Compact text form: "v2|m,a0,a1,a2,c0,c1,b|bus;bus;...|ch;ch;..." with comma-separated integers per item (b = Broadcast
// Master pair). "v1" (no b) is the pre-Phase-1 form, where AUX 1 carried the Broadcast output: decode migrates it.
// P3A-01: "v2t" (v2 layout) carries packed typed source ids (SourceIdCore.h). A snapshot is still written as "v2" (legacy integers,
// readable by older builds) whenever every source has an unambiguous legacy form, i.e. no hardware input 256..271.
inline bool legacySourcesSafe(const Snapshot& s){
 auto ok=[](int v){return !(v>=src::legacyInstrumentBase&&v<src::legacyInstrumentEnd);};
 for(const auto& c:s.channels)if(!ok(c.source)||!ok(c.rightSource)||!ok(c.broadcastSource)||!ok(c.broadcastRightSource)||!ok(c.key))return false;
 return true;}
inline std::string encode(const Snapshot& s,int auxCount,int copyCount){
 const bool legacy=legacySourcesSafe(s);auto out=[legacy](int v){return std::to_string(legacy?src::packedToLegacy(v):src::presetWireSwap(v));};
 std::string t=std::string(legacy?"v2|":"v2t|")+std::to_string(s.masterPair);
 for(int a=0;a<auxCount;++a)t+=","+std::to_string(s.auxPair[(std::size_t)a]);
 for(int c=0;c<copyCount;++c)t+=","+std::to_string(s.copyPair[(std::size_t)c]);
 t+=","+std::to_string(s.broadcastPair);
 t+="|";
 for(std::size_t b=0;b<s.buses.size();++b){const auto& x=s.buses[b];if(b)t+=";";
  int pre=0;for(int a=0;a<auxCount;++a)if(x.auxPre[(std::size_t)a])pre|=1<<a;
  t+=std::to_string(x.output)+","+std::to_string(x.directFirst)+","+std::to_string((int)x.directMono)+","+std::to_string((int)x.fxPre)+","+std::to_string(pre);}
 t+="|";
 for(std::size_t i=0;i<s.channels.size();++i){const auto& c=s.channels[i];if(i)t+=";";
  t+=out(c.source)+","+out(c.rightSource)+","+std::to_string(c.bus)+","+out(c.broadcastSource)+","+out(c.broadcastRightSource)+","+std::to_string(c.broadcastBus)+","+out(c.key);}
 return t;
}
inline std::vector<long long> numbers(const std::string& text,char sep=','){
 std::vector<long long> v;std::size_t i=0;
 while(i<=text.size()){const auto j=std::min(text.find(sep,i),text.size());const std::string part=text.substr(i,j-i);
  if(part.empty()||part.size()>12)return {};std::size_t k=part[0]=='-'?1:0;if(k==part.size())return {};
  for(std::size_t q=k;q<part.size();++q)if(part[q]<'0'||part[q]>'9')return {};
  v.push_back(std::stoll(part));i=j+1;}
 return v;
}
inline std::vector<std::string> split(const std::string& text,char sep){std::vector<std::string> v;std::size_t i=0;while(true){const auto j=text.find(sep,i);v.push_back(text.substr(i,j==std::string::npos?std::string::npos:j-i));if(j==std::string::npos)break;i=j+1;}return v;}
// Strict decode: any malformed or out-of-range value rejects the whole snapshot (false).
inline bool decode(const std::string& text,int auxCount,int copyCount,int maxChannels,Snapshot& out){
 if(text.size()>1<<20)return false;const auto part=split(text,'|');if(part.size()!=4||(part[0]!="v1"&&part[0]!="v2"&&part[0]!="v2t"))return false;const bool v1=part[0]=="v1",typed=part[0]=="v2t";
 Snapshot s;const int pairLimit=4096/2;
 auto inRange=[](long long v,long long lo,long long hi){return v>=lo&&v<=hi;};
 {const auto p=numbers(part[1]);if((int)p.size()!=1+auxCount+copyCount+(v1?0:1)||!inRange(p[0],-1,pairLimit-1))return false;s.masterPair=(int)p[0];
  for(int a=0;a<auxCount;++a){if(!inRange(p[(std::size_t)(1+a)],-1,pairLimit-1))return false;s.auxPair[(std::size_t)a]=(int)p[(std::size_t)(1+a)];}
  for(int c=0;c<copyCount;++c){const auto v=p[(std::size_t)(1+auxCount+c)];if(!inRange(v,-1,pairLimit-1))return false;s.copyPair[(std::size_t)c]=(int)v;}
  if(v1){if(auxCount>0){s.broadcastPair=s.auxPair[0];s.auxPair[0]=-1;}}   // pre-Phase-1: AUX 1 was the Broadcast output
  else{const auto v=p[(std::size_t)(1+auxCount+copyCount)];if(!inRange(v,-1,pairLimit-1))return false;s.broadcastPair=(int)v;}}
 {const auto b=split(part[2],';');if(b.size()!=s.buses.size())return false;
  for(std::size_t i=0;i<b.size();++i){const auto v=numbers(b[i]);if(v.size()!=5||!inRange(v[0],toNone,busCount-1)||v[0]==(long long)i||!inRange(v[1],-1,4095)||!inRange(v[2],0,1)||!inRange(v[3],0,1)||!inRange(v[4],0,(1<<auxCount)-1))return false;
   auto& x=s.buses[i];x.output=(int)v[0];x.directFirst=(int)v[1];x.directMono=v[2]!=0;x.fxPre=v[3]!=0;for(int a=0;a<auxCount;++a)x.auxPre[(std::size_t)a]=(v[4]>>a)&1;}}
 if(!part[3].empty()){const auto c=split(part[3],';');if((int)c.size()>maxChannels)return false;
  for(const auto& item:c){const auto v=numbers(item);if(v.size()!=7)return false;ChannelRoute r;
   const int maxSource=typed?src::resolvedInputs-1:src::hardwareLimit-1;
   if(!inRange(v[0],-1,maxSource)||!inRange(v[1],-1,maxSource)||!inRange(v[2],0,busCount-1)||!inRange(v[3],-2,maxSource)||!inRange(v[4],-1,maxSource)||!inRange(v[5],0,busCount-1)||!inRange(v[6],-1,maxSource))return false;
   r.source=(int)v[0];r.rightSource=(int)v[1];r.bus=(int)v[2];r.broadcastSource=(int)v[3];r.broadcastRightSource=(int)v[4];r.broadcastBus=(int)v[5];r.key=(int)v[6];
   if(typed){
    for(int* id:{&r.source,&r.rightSource,&r.broadcastSource,&r.broadcastRightSource,&r.key})*id=src::presetWireSwap(*id);
    if(!src::packedValid(r.source)||!src::packedValid(r.rightSource)||!src::packedValid(r.broadcastSource,true)||!src::packedValid(r.broadcastRightSource)||!src::packedValid(r.key))return false;}
   else{r.source=src::legacyToPacked(r.source);r.rightSource=src::legacyToPacked(r.rightSource);r.broadcastSource=src::legacyToPacked(r.broadcastSource,true);r.broadcastRightSource=src::legacyToPacked(r.broadcastRightSource);r.key=src::legacyToPacked(r.key);}
   s.channels.push_back(r);}}
 {std::array<int,busCount> t{};for(std::size_t i=0;i<t.size();++i)t[i]=s.buses[i].output;std::array<int,busCount> o{};if(!busOrder(t,o))return false;}
 out=std::move(s);return true;
}

// Sidechain key sample: a finite magnitude, or 0.
inline float keyLevel(const float* key,int i) noexcept {if(!key)return -1.f;const float v=key[i];return std::isfinite(v)?std::abs(v):0.f;}
}
