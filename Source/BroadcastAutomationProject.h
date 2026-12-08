#pragma once
// Project format 15: <BroadcastAutomation mode="1"><Lane channel="0" name="Pastor" points="t:db:m ..."/></BroadcastAutomation>
#include <juce_core/juce_core.h>
#include "BroadcastAutomation.h"

namespace pulse::bcauto {

inline void saveProject(juce::XmlElement& root, const Lanes& lanes, int mode) {
  if (lanes.pointCount() == 0 && mode == 0) return;
  auto* x = root.createNewChildElement("BroadcastAutomation");
  x->setAttribute("mode", mode);
  for (int i = 0; i < lanes.size(); ++i) {
    auto* l = lanes.lane(i);
    if (!l || l->points.empty()) continue;
    auto* y = x->createNewChildElement("Lane");
    y->setAttribute("channel", i);
    y->setAttribute("name", juce::String(l->name));
    y->setAttribute("points", juce::String(Lanes::encode(l->points)));
  }
}

// Validates the whole section into `out` / `mode`; returns an error message or {}.
inline juce::String stageProject(const juce::XmlElement& root, int version, Lanes& out, int& mode) {
  out = Lanes();
  mode = 0;
  auto* x = root.getChildByName("BroadcastAutomation");
  if (!x) return {};
  if (version < 15) return "Invalid broadcast automation section.";
  const int m = x->getIntAttribute("mode", -1);
  if (m < 0 || m >= modeCount) return "Invalid broadcast automation mode.";
  if (x->getNumChildElements() > maxLanes) return "Too many broadcast automation lanes.";
  int highest = -1;
  for (auto* y : x->getChildIterator()) highest = std::max(highest, y->getIntAttribute("channel", -1));
  if (highest >= maxLanes) return "Invalid broadcast automation lane.";
  out.resize(highest + 1);
  std::vector<bool> seen((std::size_t)std::max(0, highest + 1), false);
  for (auto* y : x->getChildIterator()) {
    const int ch = y->getIntAttribute("channel", -1);
    std::vector<Point> points;
    if (!y->hasTagName("Lane") || ch < 0 || seen[(std::size_t)ch] || !Lanes::decode(y->getStringAttribute("points").toStdString(), points))
      return "Invalid broadcast automation lane.";
    seen[(std::size_t)ch] = true;
    out.setLane(ch, y->getStringAttribute("name").substring(0, 128).toStdString(), std::move(points));
  }
  mode = m;
  return {};
}

}  // namespace pulse::bcauto
