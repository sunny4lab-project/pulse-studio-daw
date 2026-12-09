#pragma once
#include "LaunchQuantize.h"
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <vector>
// Session markers: named positions on the project timeline (verse, chorus, sermon...).
// Markers carry no audio; they are kept sorted by time and used for navigation, the
// Dashboard section list and song-section launching. Message thread only.
// Positions are in seconds on the transport clock, the same unit as AudioTransportSource.
namespace pulse {

struct SessionMarker {
 juce::String name;
 double seconds=0.0;
 bool operator==(const SessionMarker& o)const{return name==o.name&&seconds==o.seconds;}
};

class SessionMarkers {
public:
 static constexpr int maxMarkers=256;
 static constexpr int maxNameLength=64;
 static constexpr double maxSeconds=48.0*60.0*60.0;   // same 48 h limit as the timeline
 static constexpr double sameSpot=0.001;              // markers closer than 1 ms are the same marker
 static constexpr double navigationSlack=0.25;        // "previous" during playback skips the marker just passed

 const std::vector<SessionMarker>& all()const{return list;}
 int size()const{return (int)list.size();}
 bool empty()const{return list.empty();}
 const SessionMarker* at(int i)const{return juce::isPositiveAndBelow(i,size())?&list[(size_t)i]:nullptr;}
 // Increments on every change, so views can repaint only when markers actually change.
 juce::uint32 revision()const{return changes;}

 static bool validPosition(double s){return std::isfinite(s)&&s>=0.0&&s<=maxSeconds;}
 static juce::String cleanName(const juce::String& raw){
  auto n=raw.removeCharacters("\r\n\t").trim();
  return n.length()>maxNameLength?n.substring(0,maxNameLength).trimEnd():n;
 }

 // Adds a marker and returns its index. An existing marker at the same spot is returned instead
 // of creating a duplicate. Returns -1 for an invalid position or when the list is full.
 int add(double seconds,const juce::String& name={}){
  if(!validPosition(seconds))return -1;
  if(const int same=indexNear(seconds);same>=0)return same;
  if(size()>=maxMarkers)return -1;
  auto n=cleanName(name);if(n.isEmpty())n=defaultName();
  const auto it=std::upper_bound(list.begin(),list.end(),seconds,[](double s,const SessionMarker& m){return s<m.seconds;});
  const int index=(int)(it-list.begin());list.insert(it,{n,seconds});++changes;return index;
 }
 bool rename(int i,const juce::String& name){
  const auto n=cleanName(name);if(!juce::isPositiveAndBelow(i,size())||n.isEmpty())return false;
  if(list[(size_t)i].name==n)return true;
  list[(size_t)i].name=n;++changes;return true;
 }
 // Moves a marker and returns its new index (the list stays sorted), or -1 if refused.
 int move(int i,double seconds){
  if(!juce::isPositiveAndBelow(i,size())||!validPosition(seconds))return -1;
  if(const int same=indexNear(seconds);same>=0&&same!=i)return -1;
  auto m=list[(size_t)i];m.seconds=seconds;list.erase(list.begin()+i);
  const auto it=std::upper_bound(list.begin(),list.end(),seconds,[](double s,const SessionMarker& x){return s<x.seconds;});
  const int index=(int)(it-list.begin());list.insert(it,m);++changes;return index;
 }
 bool remove(int i){if(!juce::isPositiveAndBelow(i,size()))return false;list.erase(list.begin()+i);++changes;return true;}
 void clear(){if(!list.empty()){list.clear();++changes;}}
 // Replaces the contents (e.g. after loading a project); views see a new revision.
 void adopt(SessionMarkers&& other){list=std::move(other.list);++changes;}

 int indexNear(double seconds,double tolerance=sameSpot)const{
  for(int i=0;i<size();++i)if(std::abs(list[(size_t)i].seconds-seconds)<=tolerance)return i;
  return -1;
 }
 // Marker to jump back to from `seconds`: the last one before it. While playing, a marker passed
 // less than `navigationSlack` ago is skipped so repeated presses keep moving backwards.
 int previous(double seconds,bool playing=false)const{
  const double limit=seconds-(playing?navigationSlack:sameSpot);
  for(int i=size()-1;i>=0;--i)if(list[(size_t)i].seconds<limit)return i;
  return -1;
 }
 int next(double seconds)const{
  for(int i=0;i<size();++i)if(list[(size_t)i].seconds>seconds+sameSpot)return i;
  return -1;
 }
 // Section containing `seconds`: the last marker at or before it (-1 before the first marker).
 int sectionAt(double seconds)const{
  int found=-1;for(int i=0;i<size();++i){if(list[(size_t)i].seconds<=seconds+sameSpot)found=i;else break;}
  return found;
 }
 // Length of section i: up to the next marker, or to `end` for the last one (0 if end is earlier).
 double sectionLength(int i,double end)const{
  if(!juce::isPositiveAndBelow(i,size()))return 0.0;
  const double stop=i+1<size()?list[(size_t)i+1].seconds:end;
  return std::max(0.0,stop-list[(size_t)i].seconds);
 }

 // Project format 13: <Markers><Marker name="Verse" seconds="12.5"/></Markers>
 void save(juce::XmlElement& root)const{
  if(list.empty())return;
  auto* x=root.createNewChildElement("Markers");
  for(const auto& m:list){auto* y=x->createNewChildElement("Marker");y->setAttribute("name",m.name);y->setAttribute("seconds",juce::String(m.seconds,6));}
 }
 // Validates the whole section before touching this list. On error the list is unchanged.
 juce::String load(const juce::XmlElement& root){
  SessionMarkers staged;
  if(auto* x=root.getChildByName("Markers")){
   if(x->getNumChildElements()>maxMarkers)return "Too many session markers.";
   for(auto* y:x->getChildIterator()){
    if(!y->hasTagName("Marker"))return "Invalid session marker.";
    const double s=y->getDoubleAttribute("seconds",-1.0);
    const auto n=cleanName(y->getStringAttribute("name"));
    if(!validPosition(s)||n.isEmpty())return "Invalid session marker.";
    if(staged.indexNear(s)>=0)return "Duplicate session marker position.";
    staged.add(s,n);
   }
  }
  list=std::move(staged.list);++changes;return {};
 }
 bool hasSection(const juce::XmlElement& root)const{return root.getChildByName("Markers")!=nullptr;}

private:
 std::vector<SessionMarker> list;
 juce::uint32 changes=0;
 juce::String defaultName()const{
  for(int n=size()+1;;++n){const auto candidate="Marker "+juce::String(n);
   if(std::none_of(list.begin(),list.end(),[&](const SessionMarker& m){return m.name==candidate;}))return candidate;}
 }
};

// Bar.beat position for display, using the project tempo and meter (1-based, like the ruler).
inline juce::String barBeatAt(double seconds,int bpm,int beatsPerBar){
 const double beat=60.0/std::max(1,bpm);const int perBar=std::max(1,beatsPerBar);
 const auto total=(juce::int64)std::floor(std::max(0.0,seconds)/beat+1e-6);
 return juce::String(total/perBar+1)+"."+juce::String(total%perBar+1);
}
inline double barsIn(double seconds,int bpm,int beatsPerBar){
 return std::max(0.0,seconds)/(60.0/std::max(1,bpm)*std::max(1,beatsPerBar));
}

// The same with a tempo map (tempo changes): bar.beat, and bars between two times.
inline juce::String barBeatAt(double seconds,const pulse::launch::TempoMap& map){
 int bar=1,beat=1;map.barBeatAt(seconds,bar,beat);return juce::String(bar)+"."+juce::String(beat);
}
inline double barsBetween(double from,double to,const pulse::launch::TempoMap& map){return std::max(0.0,map.barPosition(to)-map.barPosition(from));}

} // namespace pulse
