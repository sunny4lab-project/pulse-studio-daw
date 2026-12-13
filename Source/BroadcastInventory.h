#pragma once
// Phase 12: independent Broadcast channel inventory (docs/BROADCAST_CHANNEL_SYNC.md).
//
// The Broadcast mixer holds two kinds of channels:
//  * Main counterparts: the Broadcast state embedded in each Main Mixer channel (BroadcastChannel base of Channel).
//    `broadcastPresent` says whether the counterpart is in the Broadcast mixer. Its fader, pan, mute, solo, bus,
//    sends and source tap are its own; Main's are never written by any sync operation.
//  * Broadcast-only channels: entries in Engine::independentBroadcast, created in Broadcast, or unlinked / retained
//    from a Main channel. They own an insert rack.
// Every channel carries a stable id (BroadcastChannel::uid). Display order, links and dedupe use ids, never
// positions or names.
//
// Live safety: Broadcast-only channels live in a PublishedList. The message thread edits its own vector and publishes
// an immutable view; the audio callback reads one view per block (enter/leave). Removed entries and old views are
// freed on the message thread only after the callback has moved past them, so the callback is never removed,
// restarted or blocked. Channels are added unmuted at -12 dB and fade in through the gain smoothing, and are removed
// after a gain fade, so neither clicks.
#include "MixerTopology.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>
#include <algorithm>

namespace pulse::bcinv {
inline constexpr int poolCapacity=256;   // Broadcast-only channels (Engine::maxIndependentBroadcastTracks)

enum class Mode:int {Independent=0,AutoSync=1,CopyFromMixer=2,Selective=3};
inline const char* modeName(Mode m){switch(m){case Mode::Independent:return "Independent";case Mode::AutoSync:return "Auto Sync";case Mode::CopyFromMixer:return "Copy from Mixer";case Mode::Selective:return "Selective Sync";}return "Auto Sync";}
inline Mode modeFromInt(int v){return v>=0&&v<=3?(Mode)v:Mode::AutoSync;}

// Channel status shown on each Broadcast strip.
enum class Status:int {Synced=0,Linked=1,BroadcastOnly=2,Unlinked=3,SourceMissing=4};
inline const char* statusTag(Status s){switch(s){case Status::Synced:return "SYNC";case Status::Linked:return "LINKED";case Status::BroadcastOnly:return "BC ONLY";case Status::Unlinked:return "UNLINKED";case Status::SourceMissing:return "NO SOURCE";}return "";}
inline const char* statusText(Status s){
 switch(s){
  case Status::Synced:return "Synchronized with its Main Mixer channel (name, colour, order as set in Sync Settings). Faders, processing and routing are independent.";
  case Status::Linked:return "Created from a Main Mixer channel; not synchronized. Settings are independent.";
  case Status::BroadcastOnly:return "Created in Broadcast. Not part of the Main Mixer.";
  case Status::Unlinked:return "Disconnected from its Main Mixer channel; kept as an independent Broadcast channel.";
  case Status::SourceMissing:return "Source missing: the input is not available, so the channel is silent until it is re-patched.";
 }
 return "";
}

// What a sync operation may copy from Main. Never: faders, pan, mute/solo, EQ/dynamics, inserts, sends/returns,
// bus assignments, automation, AI Auto Mix, master processing or output routing.
struct Settings {
 Mode mode=Mode::AutoSync;
 bool names=true,colours=true,order=true,inputs=true;
 bool keepOnMainDelete=false;   // retain the Broadcast counterpart when its Main channel is deleted
 bool managed=false;            // false: legacy project, counterparts keep pre-Phase-12 defaults
 float newGain=0.2511886f;      // -12 dB, the approved initial gain; new channels start unmuted (Phase 1 corrective)
 bool operator==(const Settings& o)const{return mode==o.mode&&names==o.names&&colours==o.colours&&order==o.order&&inputs==o.inputs&&keepOnMainDelete==o.keepOnMainDelete&&managed==o.managed&&newGain==o.newGain;}
};

// Heap-owned list with a lock-free, published read view for the audio callback.
template<class T,int Capacity> class PublishedList {
public:
 struct View {int count=0;std::uint64_t epoch=0;std::array<T*,Capacity> items{};};
private:
 std::vector<std::unique_ptr<T>> data;
 std::unique_ptr<View> live=std::make_unique<View>();
 std::atomic<View*> current{live.get()};
 std::atomic<int> readers{0};
 std::atomic<std::uint64_t> seen{0};
 std::uint64_t epoch=0;
 struct Retired {std::uint64_t epoch;std::unique_ptr<View> view;std::vector<std::unique_ptr<T>> items;};
 std::vector<Retired> retired;
 struct Iterator {
  typename std::vector<std::unique_ptr<T>>::iterator it;
  T& operator*()const{return **it;}
  Iterator& operator++(){++it;return *this;}
  bool operator!=(const Iterator& o)const{return it!=o.it;}
 };
 struct ConstIterator {
  typename std::vector<std::unique_ptr<T>>::const_iterator it;
  const T& operator*()const{return **it;}
  ConstIterator& operator++(){++it;return *this;}
  bool operator!=(const ConstIterator& o)const{return it!=o.it;}
 };
 void retire(std::vector<std::unique_ptr<T>> items){
  auto next=std::make_unique<View>();next->epoch=++epoch;next->count=std::min((int)data.size(),Capacity);
  for(int i=0;i<next->count;++i)next->items[(size_t)i]=data[(size_t)i].get();
  auto old=std::move(live);live=std::move(next);
  current.store(live.get(),std::memory_order_seq_cst);
  retired.push_back({epoch,std::move(old),std::move(items)});
  collect();
 }
public:
 PublishedList()=default;
 PublishedList(const PublishedList&)=delete;PublishedList& operator=(const PublishedList&)=delete;
 // ---- message thread ----
 int size()const{return (int)data.size();}
 T& operator[](int i){return *data[(size_t)i];}
 const T& operator[](int i)const{return *data[(size_t)i];}
 Iterator begin(){return {data.begin()};}Iterator end(){return {data.end()};}
 ConstIterator begin()const{return {data.begin()};}ConstIterator end()const{return {data.end()};}
 // Creates an entry the callback cannot see yet; call publish() once it is initialised.
 T& stage(){if((int)data.size()>=Capacity)throw std::bad_alloc();data.push_back(std::make_unique<T>());return *data.back();}
 void publish(){retire({});}
 // Legacy interface: append and publish at once (fields default to a silent channel).
 T& append(){auto& t=stage();publish();return t;}
 void erase(int i){std::vector<std::unique_ptr<T>> gone;gone.push_back(std::move(data[(size_t)i]));data.erase(data.begin()+i);retire(std::move(gone));}
 void move(int from,int to){if(from==to||from<0||to<0||from>=size()||to>=size())return;auto item=std::move(data[(size_t)from]);data.erase(data.begin()+from);data.insert(data.begin()+to,std::move(item));publish();}
 void swap(StableList<T>& other){auto& raw=other.raw();std::vector<std::unique_ptr<T>> old;old.swap(data);data.swap(raw);if((int)data.size()>Capacity)data.resize((size_t)Capacity);retire(std::move(old));}
 // Frees retired views and entries the callback can no longer reach. Message thread.
 void collect(){
  if(retired.empty())return;
  const bool idle=readers.load(std::memory_order_seq_cst)==0;const std::uint64_t audio=seen.load(std::memory_order_seq_cst);
  std::vector<Retired> keep;
  for(auto& r:retired)if(!(idle||audio>=r.epoch))keep.push_back(std::move(r));
  retired.swap(keep);
 }
 int pendingFrees()const{return (int)retired.size();}
 // ---- audio thread: one view per block ----
 const View& enter()noexcept{readers.store(1,std::memory_order_seq_cst);const View* v=current.load(std::memory_order_seq_cst);seen.store(v->epoch,std::memory_order_seq_cst);return *v;}
 void leave()noexcept{readers.store(0,std::memory_order_seq_cst);}
};
}
