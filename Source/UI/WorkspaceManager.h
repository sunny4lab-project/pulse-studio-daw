#pragma once
#include <array>
#include <algorithm>
enum class Workspace { Dashboard, Live, Mixer, Routing, AudioDevices, SoundGrid, Broadcast, Recording, AI, Setlist, Snapshots, Settings, Analytics, Plugins, Instruments, Mastering };
class WorkspaceManager {
 Workspace active=Workspace::Dashboard;
public:
 static constexpr int count=16;
 inline static constexpr std::array<const char*,count> names{"Dashboard","Live Performance","Mixer","Routing Matrix","Audio Devices","External Audio","Broadcast Control","Arrangement","AI Engineer","Setlist Manager","Snapshots & Scenes","Settings","Analytics","Plugin Manager","Instruments","Mastering"};
 inline static constexpr std::array<const char*,count> descriptions{
  "Session overview, readiness and engine health",
  "Run the service: setlist, cues, stage outputs and DCA control",
  "Channel and bus mixing with inserts, sends and scenes",
  "Assign channels and buses to outputs, checked for conflicts",
  "Discover and configure any audio interface, rate and buffer",
  "Route audio to and from external processors",
  "An independent broadcast mix: channels, buses, processing and stream checks",
  "Audio playback and recording",
  "Measured mix guidance and operator requests, with every change under your control",
  "Songs, sections and running order for the service",
  "Store and recall mix snapshots and scenes",
  "Audio devices, inputs, outputs, routing, MIDI, plug-ins and preferences",
  "Live engine metrics: CPU, dropouts, loudness and latency",
  "Scan, organise and load plugins; crash-safe insert racks",
  "Virtual instruments, MIDI inputs and overdub",
  "Master chain, loudness and true peak, with approved assistance"};
 // Audio Devices, External Audio and (Phase 3) Routing are set-up pages: they are categories of the Settings window
 // rather than entries on the navigation rail. Their workspace IDs and callbacks are unchanged.
 static constexpr bool isOffRail(int i){return i==static_cast<int>(Workspace::AudioDevices)||i==static_cast<int>(Workspace::SoundGrid)||i==static_cast<int>(Workspace::Routing);}
 static constexpr bool isSettingsSection(int i){return i==static_cast<int>(Workspace::Settings)||isOffRail(i);}
 // The rail entry that represents workspace `i` (Settings for the set-up pages).
 static constexpr int railEntry(int i){return isOffRail(i)?static_cast<int>(Workspace::Settings):i;}
 void select(int i){active=static_cast<Workspace>(std::clamp(i,0,count-1));}
 void select(Workspace workspace){active=workspace;}
 int index() const{return static_cast<int>(active);}
 Workspace current() const{return active;}
 bool is(Workspace w) const{return active==w;}
};
