#pragma once
// Project format 15: <BroadcastAutomation mode="1"><Lane channel="0" name="Pastor" points="t:db:m ..."/></BroadcastAutomation>
// Format 16 adds an optional pan field to points ("t:db:m:pan") and bus / master lanes:
//   <MixLane bus="3" points="..."/>  <MixLane master="1" points="..."/>
// and tempo="1" on Lane / MixLane: tempo-relative lane, point times in bars from the start (0 = bar 1).
#include <juce_core/juce_core.h>
#include <algorithm>
#include "BroadcastAutomation.h"

namespace pulse::bcauto {

inline void saveProject(juce::XmlElement& root, const Lanes& lanes, int mode, const Lanes* mix = nullptr) {
  auto anyTempo = [](const Lanes* l) { if (l) for (int i = 0; i < l->size(); ++i) if (l->tempoRelative(i)) return true; return false; };
  if (lanes.pointCount() == 0 && mode == 0 && (!mix || mix->pointCount() == 0) && !anyTempo(&lanes) && !anyTempo(mix)) return;
  auto* x = root.createNewChildElement("BroadcastAutomation");
  x->setAttribute("mode", mode);
  for (int i = 0; i < lanes.size(); ++i) {
    auto* l = lanes.lane(i);
    if (!l || (l->points.empty() && !l->tempoRelative)) continue;
    auto* y = x->createNewChildElement("Lane");
    y->setAttribute("channel", i);
    y->setAttribute("name", juce::String(l->name));
    y->setAttribute("points", juce::String(Lanes::encode(l->points)));
    if (l->panAutomated) y->setAttribute("pan", 1);
    if (l->tempoRelative) y->setAttribute("tempo", 1);
  }
  if (mix)
    for (int i = 0; i < mix->size(); ++i) {
      auto* l = mix->lane(i);
      if (!l || (l->points.empty() && !l->tempoRelative)) continue;
      auto* y = x->createNewChildElement("MixLane");
      if (i == mix->size() - 1) y->setAttribute("master", 1); else y->setAttribute("bus", i);
      y->setAttribute("points", juce::String(Lanes::encode(l->points)));
      if (l->tempoRelative) y->setAttribute("tempo", 1);
    }
}

inline bool validTempoFlag(const juce::XmlElement& y) {
  if (!y.hasAttribute("tempo")) return true;
  const auto v = y.getStringAttribute("tempo");
  return v == "1" || v == "0";
}

// Validates the whole section into `out` / `mode`; returns an error message or {}.
// mix: broadcast bus lanes and the master (busCount + 1 lanes), format 16.
inline juce::String stageProject(const juce::XmlElement& root, int version, Lanes& out, int& mode, Lanes* mix = nullptr, int busCount = 10) {
  out = Lanes();
  mode = 0;
  if (mix) { *mix = Lanes(); mix->resize(busCount + 1); }
  auto* x = root.getChildByName("BroadcastAutomation");
  if (!x) return {};
  if (version < 15) return "Invalid broadcast automation section.";
  const int m = x->getIntAttribute("mode", -1);
  if (m < 0 || m >= modeCount) return "Invalid broadcast automation mode.";
  if (x->getNumChildElements() > maxLanes) return "Too many broadcast automation lanes.";
  int highest = -1;
  for (auto* y : x->getChildIterator()) if (!y->hasTagName("MixLane")) highest = std::max(highest, y->getIntAttribute("channel", -1));
  if (highest >= maxLanes) return "Invalid broadcast automation lane.";
  out.resize(highest + 1);
  std::vector<bool> seen((std::size_t)std::max(0, highest + 1), false);
  std::vector<bool> mixSeen((std::size_t)busCount + 1, false);
  for (auto* y : x->getChildIterator()) {
    if (y->hasTagName("MixLane")) {
      const int lane = y->getBoolAttribute("master") ? busCount : y->getIntAttribute("bus", -1);
      std::vector<Point> points;
      if (version < 16 || !mix || lane < 0 || lane > busCount || (y->hasAttribute("master") && y->hasAttribute("bus")) || mixSeen[(std::size_t)lane]
          || !Lanes::decode(y->getStringAttribute("points").toStdString(), points))
        return "Invalid broadcast automation lane.";
      for (auto& q : points) if (q.pan != 0.0f) return "Invalid broadcast automation lane.";
      if (!validTempoFlag(*y)) return "Invalid broadcast automation lane.";
      mixSeen[(std::size_t)lane] = true;
      mix->setLane(lane, lane == busCount ? "Master" : "Bus " + std::to_string(lane + 1), std::move(points), false, y->getBoolAttribute("tempo"));
      continue;
    }
    const int ch = y->getIntAttribute("channel", -1);
    std::vector<Point> points;
    if (!y->hasTagName("Lane") || ch < 0 || seen[(std::size_t)ch] || !Lanes::decode(y->getStringAttribute("points").toStdString(), points))
      return "Invalid broadcast automation lane.";
    if (!validTempoFlag(*y) || (version < 16 && y->hasAttribute("tempo"))) return "Invalid broadcast automation lane.";
    if (version < 16 && (y->hasAttribute("pan") || std::any_of(points.begin(), points.end(), [](const Point& q) { return q.pan != 0.0f; }))) return "Invalid broadcast automation lane.";
    seen[(std::size_t)ch] = true;
    out.setLane(ch, y->getStringAttribute("name").substring(0, 128).toStdString(), std::move(points), y->getBoolAttribute("pan"), y->getBoolAttribute("tempo"));
  }
  mode = m;
  return {};
}

}  // namespace pulse::bcauto
