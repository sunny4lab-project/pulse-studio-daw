#pragma once
// Phase 8 (MIDI-P8-01) project storage, format 18. A project is written as format 18 only when a track uses Phase 8
// MIDI data (MidiData.h) or notes / controllers on MIDI channels 2-16 or the new controller types; otherwise it is
// written exactly as before (format 16, or 17 with Phase 7 edits), so earlier versions keep opening it. Loading is
// strict like the rest of the project: malformed MIDI data rejects the project.
//   <Track ...><Midi quantize="1" qDiv="4" ... activeTake="-1">
//     <Effect type="3" bypass="0" p="12 0 0 0 0 0 0 0"/>
//     <Chord start="0" length="96000" root="60" quality="0" inversion="0" velocity="0.8"/>
//     <Pattern name="Beat" steps="16" division="4" gate="0.5" accent="30"><Lane name="Kick" pitch="36" mute="0" steps="1:100:0:100 0:100:0:100 ..."/></Pattern>
//     <PatternClip pattern="0" start="0" repeats="4" seed="1"/>
//     <Take name="Take 1" start="0" end="192000" notes="start:length:pitch:velocity:channel ..." controls="frame:type:number:value:channel ..."/>
//   </Midi></Track>
// Notes carry channel="n" and controller tokens a fifth ":channel" field only when they use one.
#include "TimelineSource.h"

namespace pulse::midiproject {

inline constexpr int formatVersion = 18;

inline bool trackNeedsFormat(const TimelineTrack& t) {
  if (t.midi.used()) return true;
  for (auto& n : t.notes) if (n.channel != 0) return true;
  for (auto& c : t.controls) if (c.channel != 0 || c.type >= 2) return true;
  return false;
}
inline bool sessionNeedsFormat(const TimelineSession& s) { for (auto& t : s.tracks) if (trackNeedsFormat(t)) return true; return false; }

inline juce::String controlToken(const MidiControl& c) {
  juce::String s = juce::String(c.frame) + ":" + juce::String(c.type) + ":" + juce::String(c.number) + ":" + juce::String(c.value);
  if (c.channel != 0) s << ":" << c.channel;
  return s;
}
// One controller token (4 fields, or 5 with a channel from format 18).
inline bool parseControl(const juce::String& token, int version, MidiControl& c) {
  auto parts = juce::StringArray::fromTokens(token, ":", "");
  if (parts.size() != 4 && !(parts.size() == 5 && version >= formatVersion)) return false;
  c = {parts[0].getLargeIntValue(), parts[1].getIntValue(), parts[2].getIntValue(), parts[3].getIntValue(), parts.size() == 5 ? parts[4].getIntValue() : 0};
  if (c.type >= 2 && version < formatVersion) return false;
  return true;
}
inline juce::String notesData(const std::vector<MidiNote>& v) {
  juce::String s;
  for (auto& n : v) { if (s.isNotEmpty()) s << " "; s << juce::String(n.start) << ":" << juce::String(n.length) << ":" << n.pitch << ":" << juce::String(n.velocity, 6) << ":" << n.channel; }
  return s;
}
inline bool parseNotes(const juce::String& data, std::vector<MidiNote>& out) {
  for (auto& token : juce::StringArray::fromTokens(data, " ", "")) {
    auto p = juce::StringArray::fromTokens(token, ":", ""); if (p.size() != 5) return false;
    out.push_back({p[0].getLargeIntValue(), p[1].getLargeIntValue(), p[2].getIntValue(), p[3].getFloatValue(), p[4].getIntValue()});
    if ((int)out.size() > midi::maxNotes) return false;
  }
  return true;
}
inline juce::String controlsData(const std::vector<MidiControl>& v) { juce::String s; for (auto& c : v) { if (s.isNotEmpty()) s << " "; s << controlToken(c); } return s; }

inline void save(const midi::TrackData& d, juce::XmlElement& track) {
  if (!d.used()) return;
  auto* x = track.createNewChildElement("Midi");
  const auto& q = d.quantize;
  x->setAttribute("quantize", q.enabled); x->setAttribute("qDiv", q.division); x->setAttribute("qTriplet", q.triplet); x->setAttribute("qSwing", (double)q.swing);
  x->setAttribute("qStrength", (double)q.strength); x->setAttribute("qStarts", q.starts); x->setAttribute("qEnds", q.ends); x->setAttribute("qGroove", q.groove); x->setAttribute("qWindow", (double)q.window);
  x->setAttribute("scaleRoot", d.scale.root); x->setAttribute("scaleType", d.scale.type); x->setAttribute("scaleHighlight", d.scale.highlight); x->setAttribute("scaleLock", d.scale.lock);
  x->setAttribute("channel", d.routing.channel); x->setAttribute("layers", (int)d.routing.layers); x->setAttribute("mpe", d.routing.mpe); x->setAttribute("bendRange", d.routing.bendRange);
  x->setAttribute("activeTake", d.activeTake);
  for (auto& f : d.effects) {
    auto* y = x->createNewChildElement("Effect"); y->setAttribute("type", f.type); y->setAttribute("bypass", f.bypass);
    juce::String p; for (float v : f.p) { if (p.isNotEmpty()) p << " "; p << juce::String(v, 6); } y->setAttribute("p", p);
  }
  for (auto& c : d.chords) {
    auto* y = x->createNewChildElement("Chord"); y->setAttribute("start", juce::String(c.start)); y->setAttribute("length", juce::String(c.length));
    y->setAttribute("root", c.root); y->setAttribute("quality", c.quality); y->setAttribute("inversion", c.inversion); y->setAttribute("velocity", (double)c.velocity);
  }
  for (auto& p : d.patterns) {
    auto* y = x->createNewChildElement("Pattern"); y->setAttribute("name", p.name); y->setAttribute("steps", p.steps); y->setAttribute("division", p.division); y->setAttribute("gate", (double)p.gate); y->setAttribute("accent", p.accentBoost);
    for (auto& l : p.lanes) {
      auto* z = y->createNewChildElement("Lane"); z->setAttribute("name", l.name); z->setAttribute("pitch", l.pitch); z->setAttribute("mute", l.mute);
      juce::String s; for (auto& st : l.steps) { if (s.isNotEmpty()) s << " "; s << (int)st.on << ":" << (int)st.velocity << ":" << (int)st.accent << ":" << (int)st.probability; }
      z->setAttribute("steps", s);
    }
  }
  for (auto& c : d.patternClips) { auto* y = x->createNewChildElement("PatternClip"); y->setAttribute("pattern", c.pattern); y->setAttribute("start", juce::String(c.start)); y->setAttribute("repeats", c.repeats); y->setAttribute("seed", juce::String((juce::int64)c.seed)); }
  for (auto& t : d.takes) {
    auto* y = x->createNewChildElement("Take"); y->setAttribute("name", t.name); y->setAttribute("start", juce::String(t.start)); y->setAttribute("end", juce::String(t.end));
    y->setAttribute("notes", notesData(t.notes)); y->setAttribute("controls", controlsData(t.controls));
  }
}

inline juce::String load(const juce::XmlElement& x, int version, midi::TrackData& d) {
  if (version < formatVersion) return "MIDI production data requires project format 18.";
  if (x.getNumChildElements() > 100000) return "Invalid MIDI data.";
  d = {};
  auto& q = d.quantize;
  q.enabled = x.getBoolAttribute("quantize", false); q.division = x.getIntAttribute("qDiv", 4); q.triplet = x.getBoolAttribute("qTriplet", false); q.swing = (float)x.getDoubleAttribute("qSwing", 0);
  q.strength = (float)x.getDoubleAttribute("qStrength", 1); q.starts = x.getBoolAttribute("qStarts", true); q.ends = x.getBoolAttribute("qEnds", false); q.groove = x.getIntAttribute("qGroove", 0); q.window = (float)x.getDoubleAttribute("qWindow", 1);
  d.scale.root = x.getIntAttribute("scaleRoot", 0); d.scale.type = x.getIntAttribute("scaleType", 0); d.scale.highlight = x.getBoolAttribute("scaleHighlight", true); d.scale.lock = x.getBoolAttribute("scaleLock", false);
  d.routing.channel = x.getIntAttribute("channel", 0); const int layers = x.getIntAttribute("layers", 0); if (layers < 0 || layers > 255) return "Invalid MIDI routing.";
  d.routing.layers = (std::uint8_t)layers; d.routing.mpe = x.getBoolAttribute("mpe", false); d.routing.bendRange = x.getIntAttribute("bendRange", 48);
  d.activeTake = x.getIntAttribute("activeTake", -1);
  for (auto* y : x.getChildIterator()) {
    if (y->hasTagName("Effect")) {
      midi::Effect f; f.type = y->getIntAttribute("type", -1); f.bypass = y->getBoolAttribute("bypass", false);
      auto p = juce::StringArray::fromTokens(y->getStringAttribute("p"), " ", ""); if (p.size() != 8) return "Invalid MIDI effect.";
      for (int i = 0; i < 8; ++i) f.p[(std::size_t)i] = p[i].getFloatValue();
      d.effects.push_back(f);
    } else if (y->hasTagName("Chord")) {
      midi::ChordEvent c; c.start = y->getStringAttribute("start").getLargeIntValue(); c.length = y->getStringAttribute("length").getLargeIntValue();
      c.root = y->getIntAttribute("root", -1); c.quality = y->getIntAttribute("quality", -1); c.inversion = y->getIntAttribute("inversion", -1); c.velocity = (float)y->getDoubleAttribute("velocity", -1);
      d.chords.push_back(c);
    } else if (y->hasTagName("Pattern")) {
      midi::Pattern p; p.name = y->getStringAttribute("name"); p.steps = y->getIntAttribute("steps", 0); p.division = y->getIntAttribute("division", 0); p.gate = (float)y->getDoubleAttribute("gate", 0); p.accentBoost = y->getIntAttribute("accent", -1);
      if (y->getNumChildElements() > midi::maxLanes) return "Invalid step pattern.";
      for (auto* z : y->getChildIterator()) {
        if (!z->hasTagName("Lane")) return "Invalid step pattern.";
        midi::DrumLane l; l.name = z->getStringAttribute("name"); l.pitch = z->getIntAttribute("pitch", -1); l.mute = z->getBoolAttribute("mute", false);
        for (auto& token : juce::StringArray::fromTokens(z->getStringAttribute("steps"), " ", "")) {
          auto s = juce::StringArray::fromTokens(token, ":", ""); if (s.size() != 4 || (int)l.steps.size() >= midi::maxSteps) return "Invalid step pattern.";
          const int vel = s[1].getIntValue(), prob = s[3].getIntValue(); if (vel < 1 || vel > 127 || prob < 0 || prob > 100) return "Invalid step pattern.";
          l.steps.push_back({s[0].getIntValue() != 0, s[2].getIntValue() != 0, (std::uint8_t)vel, (std::uint8_t)prob});
        }
        p.lanes.push_back(std::move(l));
      }
      d.patterns.push_back(std::move(p));
    } else if (y->hasTagName("PatternClip")) {
      midi::PatternClip c; c.pattern = y->getIntAttribute("pattern", -1); c.start = y->getStringAttribute("start").getLargeIntValue(); c.repeats = y->getIntAttribute("repeats", 0);
      const auto seed = y->getStringAttribute("seed", "1").getLargeIntValue(); if (seed < 0 || seed > 0xFFFFFFFFLL) return "Invalid pattern clip.";
      c.seed = (std::uint32_t)seed; d.patternClips.push_back(c);
    } else if (y->hasTagName("Take")) {
      midi::MidiTake t; t.name = y->getStringAttribute("name"); t.start = y->getStringAttribute("start").getLargeIntValue(); t.end = y->getStringAttribute("end").getLargeIntValue();
      if (!parseNotes(y->getStringAttribute("notes"), t.notes)) return "Invalid MIDI take.";
      for (auto& token : juce::StringArray::fromTokens(y->getStringAttribute("controls"), " ", "")) { MidiControl c; if (!parseControl(token, version, c)) return "Invalid MIDI take."; t.controls.push_back(c); if (t.controls.size() > 200000) return "Invalid MIDI take."; }
      d.takes.push_back(std::move(t));
    } else return "Invalid MIDI data.";
  }
  return midi::validate(d);
}

}  // namespace pulse::midiproject
