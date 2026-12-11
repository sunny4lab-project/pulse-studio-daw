#pragma once
// Phase 7 (ED-P7-01) comprehensive undo / redo for arrangement and audio edits. One history is shared by the
// Arrangement page and the Timeline editor, so an edit made in one can be undone in the other. Entries are
// labelled ("Undo Reverse"), bounded by count and by an estimate of their memory, and hold arrangement
// descriptions only: audio is never copied (clips refer to files; processed renders are cache files that the
// description can re-create).
#include "TimelineSource.h"
#include <deque>
namespace pulse {
class EditHistory {
public:
 struct Entry{juce::String label;TimelineSession session;};
 static constexpr std::size_t maxEntries=100;
 static constexpr std::size_t maxBytes=32u*1024u*1024u;
 // `before` is the arrangement as it was before the edit called `label`.
 void push(const juce::String& label,TimelineSession before){
  undoStack.push_back({label,std::move(before)});redoStack.clear();trim();++revision;
 }
 bool canUndo()const noexcept{return !undoStack.empty();}
 bool canRedo()const noexcept{return !redoStack.empty();}
 juce::String undoLabel()const{return undoStack.empty()?juce::String():undoStack.back().label;}
 juce::String redoLabel()const{return redoStack.empty()?juce::String():redoStack.back().label;}
 std::size_t undoCount()const noexcept{return undoStack.size();}
 std::size_t redoCount()const noexcept{return redoStack.size();}
 // Step back (or forward): returns the arrangement to apply; `current` is kept for the opposite direction.
 // The caller applies it and calls commitStep(); if applying fails it calls nothing and nothing changes.
 const Entry* peek(bool back)const{auto& from=back?undoStack:redoStack;return from.empty()?nullptr:&from.back();}
 void commitStep(bool back,TimelineSession current){
  auto& from=back?undoStack:redoStack;auto& to=back?redoStack:undoStack;if(from.empty())return;
  auto label=from.back().label;from.pop_back();to.push_back({label,std::move(current)});trim();++revision;
 }
 void clear(){undoStack.clear();redoStack.clear();++revision;}
 std::size_t bytes()const{std::size_t n=0;for(auto& e:undoStack)n+=estimate(e.session);for(auto& e:redoStack)n+=estimate(e.session);return n;}
 std::uint64_t changes()const noexcept{return revision;}
 static std::size_t estimate(const TimelineSession& s){
  std::size_t n=sizeof(TimelineSession);
  for(auto& t:s.tracks){
   n+=sizeof(TimelineTrack)+(std::size_t)t.name.length()+t.notes.size()*sizeof(MidiNote)+t.controls.size()*sizeof(MidiControl)
     +(t.gainAutomation.size()+t.panAutomation.size())*sizeof(AutomationPoint)+t.takes.size()*(sizeof(Take)+256)+t.comp.size()*sizeof(CompSegment);
   for(auto& l:t.pluginAutomation)n+=sizeof(PluginAutomation)+l.points.size()*sizeof(AutomationPoint);
   for(auto& c:t.clips)n+=sizeof(AudioClip)+256+c.gainEnvelope.size()*sizeof(AutomationPoint)+c.transients.size()*sizeof(Frame)
     +c.processing.warp.size()*sizeof(WarpMarker)+c.processing.cuts.size()*sizeof(SpectralCut);
  }
  return n;
 }
private:
 void trim(){
  while(undoStack.size()>maxEntries)undoStack.pop_front();
  while(redoStack.size()>maxEntries)redoStack.pop_front();
  while(undoStack.size()>1&&bytes()>maxBytes)undoStack.pop_front();
 }
 std::deque<Entry> undoStack,redoStack;std::uint64_t revision=0;
};
}
