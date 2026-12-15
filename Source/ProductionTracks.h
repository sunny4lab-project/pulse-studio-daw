#pragma once
#include "TimelineSource.h"
#include <map>
#include <set>
// Phase 4A unified production tracks (docs/PHASE4A_TRACKS.md).
//
// One production track = one Main Mixer channel plus its Arrangement track. Its identity is the channel's stable uid
// (Engine::issueUid, saved with the project and never reused); the Arrangement track stores it as channelUid. Names,
// colours, positions and indexes are never used to pair a channel with a track.
//
// Shared (one value, edited from either view): name, colour, order, record arm, fader, pan, mute, solo, input, bus,
// inserts. They live on the Main channel; a linked track keeps a neutral mix of its own (unity, centre, unmuted) and its
// clips play into the channel strip, so gain, pan and plugins apply once.
// Independent on purpose: the Broadcast mixer (its own gain, pan, mute, solo, processing and routing; Broadcast-only
// channels have no Main channel and no Arrangement track), monitor mixes, buses, FX returns, DCAs and the masters,
// none of which is a recording track.
//
// Everything here is pure (message thread, no engine access) so the rules can be tested directly.
namespace pulse::ptrack {
struct ChannelInfo {
 std::uint32_t uid=0;
 juce::String name;
 std::uint32_t colour=0;   // ARGB shown on the strip
 int instrumentSlot=-1;    // >= 0: the channel plays live instrument slot k (an instrument track)
};
struct Report {
 int created=0,renamed=0,recoloured=0,reordered=0,removedEmpty=0,unlinked=0,legacy=0;
 juce::StringArray notes;   // ambiguities and preserved data, worded for the operator
 bool changed()const{return created||renamed||recoloured||reordered||removedEmpty||unlinked;}
 juce::String summary()const{
  juce::StringArray parts;
  if(created)parts.add(juce::String(created)+" track"+(created==1?"":"s")+" created");
  if(removedEmpty)parts.add(juce::String(removedEmpty)+" empty track"+(removedEmpty==1?"":"s")+" without a channel removed");
  if(unlinked)parts.add(juce::String(unlinked)+" track"+(unlinked==1?"":"s")+" kept as Arrangement-only");
  if(legacy)parts.add(juce::String(legacy)+" Arrangement-only track"+(legacy==1?"":"s")+" from an earlier project");
  return parts.joinIntoString(", ");
 }
};
inline bool contentWorthKeeping(const TimelineTrack& t){
 if(t.hasMedia()||!t.gainAutomation.empty()||!t.panAutomation.empty()||!t.pluginAutomation.empty()||!t.controls.empty())return true;
 if(t.inserts)for(const auto& slot:t.inserts->slots)if(slot.plugin)return true;
 return false;
}
// Mix a linked track carries itself: neutral, because its channel applies the real one.
inline void neutralise(TimelineTrack& t){t.gain=1.f;t.pan=0.f;t.mute=false;t.solo=false;t.sends={};t.automationGainTrim=1.f;t.automationPanOffset=0.f;t.bus=-1;}
inline TimelineTrack newTrackFor(const ChannelInfo& c){
 TimelineTrack t;t.name=c.name;t.channelUid=c.uid;t.colour=c.colour;neutralise(t);
 if(c.instrumentSlot>=0&&c.instrumentSlot<instrumentSlots)t.instrument=liveInstrumentVoice+c.instrumentSlot;   // MIDI track for that instrument
 return t;
}
// Reconciles `s` with the Main channels (in Mixer order). Deterministic for the same inputs.
//  * Every linked track whose channel exists takes the channel's name and colour.
//  * A channel without a track gets an empty linked track, when `createFor` is null (full sync: project load, new
//    project, the original 28-channel case) or lists its uid (incremental: a channel just added).
//  * A second track that claims the same channel is ambiguous: it is unlinked and kept, never merged.
//  * A track whose channel is gone is removed when it holds nothing, otherwise unlinked and kept (no recording is lost).
//  * Linked tracks follow Mixer order: the positions linked tracks occupy are refilled in channel order, and a new track
//    goes after the track of the nearest earlier channel (else before the nearest later one, else at the end), so
//    Arrangement-only tracks keep their positions.
//  * Arrangement-only tracks (channelUid 0) are left exactly as they are; they are counted, never matched by name.
inline Report reconcile(const std::vector<ChannelInfo>& channels,TimelineSession& s,const std::vector<std::uint32_t>* createFor=nullptr){
 Report r;
 std::map<std::uint32_t,int> order;for(int i=0;i<(int)channels.size();++i)if(channels[(size_t)i].uid)order.emplace(channels[(size_t)i].uid,i);
 std::set<std::uint32_t> seen;
 for(std::size_t i=0;i<s.tracks.size();){
  auto& t=s.tracks[i];
  if(!t.linked()){++r.legacy;++i;continue;}
  const auto at=order.find(t.channelUid);
  if(at==order.end()||!seen.insert(t.channelUid).second){
   const bool duplicate=at!=order.end();
   if(!duplicate&&!contentWorthKeeping(t)){++r.removedEmpty;s.tracks.erase(s.tracks.begin()+(std::ptrdiff_t)i);continue;}
   r.notes.add("\""+t.name+"\" "+(duplicate?"claimed a Mixer channel that another track already uses":"lost its Mixer channel")+"; it was kept as an Arrangement-only track with its clips and automation.");
   t.channelUid=0;++r.unlinked;++r.legacy;++i;continue;}
  const auto& c=channels[(size_t)at->second];
  if(t.name!=c.name){t.name=c.name;++r.renamed;}
  if(t.colour!=c.colour){t.colour=c.colour;++r.recoloured;}
  neutralise(t);++i;
 }
 // Create missing tracks, each placed by its neighbours in Mixer order.
 for(int k=0;k<(int)channels.size();++k){
  const auto& c=channels[(size_t)k];
  if(!c.uid||seen.count(c.uid))continue;
  if(createFor&&std::find(createFor->begin(),createFor->end(),c.uid)==createFor->end())continue;
  auto indexOfChannel=[&](int channel){if(channel<0||channel>=(int)channels.size())return -1;for(int i=0;i<(int)s.tracks.size();++i)if(s.tracks[(size_t)i].channelUid==channels[(size_t)channel].uid)return i;return -1;};
  int at=-1;for(int p=k-1;p>=0&&at<0;--p){const int i=indexOfChannel(p);if(i>=0)at=i+1;}
  if(at<0)for(int q=k+1;q<(int)channels.size()&&at<0;++q){const int i=indexOfChannel(q);if(i>=0)at=i;}
  if(at<0)at=(int)s.tracks.size();
  s.tracks.insert(s.tracks.begin()+at,newTrackFor(c));seen.insert(c.uid);++r.created;
 }
 // Linked tracks follow Mixer order in the slots they occupy.
 std::vector<std::size_t> slots;for(std::size_t i=0;i<s.tracks.size();++i)if(s.tracks[i].linked())slots.push_back(i);
 std::vector<TimelineTrack> linked;linked.reserve(slots.size());for(auto i:slots)linked.push_back(std::move(s.tracks[i]));
 std::vector<std::size_t> sorted(linked.size());for(std::size_t i=0;i<sorted.size();++i)sorted[i]=i;
 std::stable_sort(sorted.begin(),sorted.end(),[&](std::size_t a,std::size_t b){return order.at(linked[a].channelUid)<order.at(linked[b].channelUid);});
 for(std::size_t k=0;k<slots.size();++k){if(sorted[k]!=k)++r.reordered;s.tracks[slots[k]]=std::move(linked[sorted[k]]);}
 return r;
}
// Index of the track linked to `uid`, or -1.
inline int trackOf(const TimelineSession& s,std::uint32_t uid){if(!uid)return -1;for(int i=0;i<(int)s.tracks.size();++i)if(s.tracks[(size_t)i].channelUid==uid)return i;return -1;}
inline std::set<std::uint32_t> linkedUids(const TimelineSession& s){std::set<std::uint32_t> u;for(auto& t:s.tracks)if(t.linked())u.insert(t.channelUid);return u;}
// For offline rendering (arrangement WAV export): each linked track gets its channel's fader, pan, mute and solo and
// plays as an ordinary track, because there is no live channel strip offline. Channel EQ, dynamics and inserts are not
// part of the arrangement export (they never were for Arrangement-only tracks either).
struct ChannelMix {float gain=1.f,pan=0.f;bool mute=false,solo=false;bool found=false;};
inline TimelineSession offlineSession(TimelineSession s,const std::function<ChannelMix(std::uint32_t)>& mixOf){
 for(auto& t:s.tracks){if(!t.linked())continue;const auto m=mixOf(t.channelUid);
  t.gain=juce::jlimit(0.f,4.f,m.gain);t.pan=juce::jlimit(-1.f,1.f,m.pan);t.mute=m.mute||!m.found;t.solo=m.solo;t.channelUid=0;}
 return s;
}
}
