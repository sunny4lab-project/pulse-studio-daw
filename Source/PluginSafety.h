#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
// Plugin safety outside the audio callback (message thread only):
//  - Load guard: a marker file names the plugin being instantiated. If Pulse Studio dies while the
//    plugin loads, the next launch finds the marker and quarantines that plugin, so projects that
//    use it still open (the slot is left empty and the operator is told).
//  - Run sentinel: a marker exists while the app runs and is removed on a clean exit. If it is
//    found at launch, the previous session ended unexpectedly; the next project opened loads with
//    every plugin bypassed ("safe mode") so a faulty plugin cannot take the show down again.
// Third-party plugins still run inside the process: these guards limit the damage after a crash,
// they cannot prevent one. Out-of-process hosting is a separate, larger change.
namespace pulse::pluginsafety {

inline juce::File folder(){return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("PulseStudio");}
inline juce::File loadMarker(){return folder().getChildFile("plugin-load-pending.txt");}
inline juce::File quarantineFile(){return folder().getChildFile("plugin-quarantine.txt");}
inline juce::File runMarker(){return folder().getChildFile("session-running.state");}

inline juce::String keyOf(const juce::PluginDescription& d){return d.pluginFormatName+"|"+d.fileOrIdentifier;}

inline juce::StringArray& quarantineCache(){static juce::StringArray list;static bool loaded=false;
 if(!loaded){loaded=true;list.addLines(quarantineFile().loadFileAsString());list.removeEmptyStrings();}return list;}
inline bool isQuarantined(const juce::PluginDescription& d){return quarantineCache().contains(keyOf(d));}
inline void quarantine(const juce::String& key){auto& q=quarantineCache();if(key.isNotEmpty()&&!q.contains(key)){q.add(key);folder().createDirectory();quarantineFile().replaceWithText(q.joinIntoString("\n"));}}
inline int quarantinedCount(){return quarantineCache().size();}
inline void clearQuarantine(){quarantineCache().clear();quarantineFile().deleteFile();}
inline juce::String quarantineMessage(const juce::PluginDescription& d){
 return d.name+" was skipped: it stopped Pulse Studio while loading. Use Retry skipped in Plugin Manager to allow it again.";}

// Wrap every createPluginInstance call. The marker stays only if the process dies inside the scope.
struct LoadGuard {
 explicit LoadGuard(const juce::PluginDescription& d){folder().createDirectory();armed=loadMarker().replaceWithText(keyOf(d)+"\n"+d.name);}
 ~LoadGuard(){if(armed)loadMarker().deleteFile();}
 LoadGuard(const LoadGuard&)=delete;LoadGuard& operator=(const LoadGuard&)=delete;
private:bool armed=false;
};

// Messages for the operator about the last project load (skipped plugins, safe mode).
inline juce::StringArray& notices(){static juce::StringArray n;return n;}
// When set, the next project load bypasses every plugin it restores, then clears the flag.
inline std::atomic<bool>& bypassOnNextLoad(){static std::atomic<bool> b{false};return b;}

struct LaunchReport {juce::String crashedPlugin;bool previousRunEnded=false;};
// Call once at launch of the real app (not in tests or capture runs).
inline LaunchReport beginSession(){
 LaunchReport r;folder().createDirectory();
 if(loadMarker().existsAsFile()){
  juce::StringArray lines;lines.addLines(loadMarker().loadFileAsString());
  if(lines.size()>0)quarantine(lines[0].trim());
  r.crashedPlugin=lines.size()>1?lines[1].trim():lines.size()>0?lines[0].trim():juce::String("a plugin");
  loadMarker().deleteFile();
 }
 r.previousRunEnded=runMarker().existsAsFile();
 if(r.previousRunEnded)bypassOnNextLoad()=true;
 runMarker().replaceWithText(juce::Time::getCurrentTime().toISO8601(true));
 return r;
}
inline void endSession(){runMarker().deleteFile();}

}
