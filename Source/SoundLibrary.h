#pragma once
// Phase 9 (INST-P9-01) sound library: factory presets for the native instruments (voiced for contemporary worship,
// gospel and live services), user presets, favorites, search and library import. Message thread only.
//
// Library folder (default: <user app data>/Pulse Studio/Sound Library):
//   User/*.pulsepreset            user presets (PulsePreset XML, NativeInstrument.h)
//   User/Imported/<name>/...      presets brought in with Import
//   Samples/<name>/...            sample files copied in by Import (multisample / drum presets point here)
//   favorites.xml                 favorite preset ids
// Factory sounds are defined in code and synthesized by Pulse Studio: no third-party samples are shipped.
#include "NativeInstrumentPlugin.h"

namespace pulse::native {

struct LibraryEntry {
  juce::String id;     // "factory:<name>" or "user:<file name relative to the library>"
  Preset preset;
  bool user = false;
  juce::File file;
};

inline std::vector<Preset> factoryPresets() {
  std::vector<Preset> out;
  auto add = [&](Type t, const char* name, const char* category, const char* tags, std::initializer_list<std::pair<int, float>> values) {
    Preset p; p.type = t; p.name = name; p.category = category; p.tags = tags; p.values = typeDefaults(t); p.factory = true;
    for (auto& [i, v] : values) p.values[(size_t)i] = clampParam(i, v);
    out.push_back(std::move(p));
  };
  auto bars = [](const char* reg) { std::vector<std::pair<int, float>> v; for (int i = 0; i < 9; ++i) v.push_back({P::Draw16 + i, (float)(reg[i] - '0')}); return v; };
  auto organ = [&](const char* name, const char* tags, const char* reg, std::initializer_list<std::pair<int, float>> extra) {
    Preset p; p.type = Type::Organ; p.name = name; p.category = "Organ"; p.tags = tags; p.values = typeDefaults(Type::Organ); p.factory = true;
    for (auto& [i, v] : bars(reg)) p.values[(size_t)i] = v; for (auto& [i, v] : extra) p.values[(size_t)i] = clampParam(i, v);
    out.push_back(std::move(p));
  };
  using namespace P;
  // Pianos
  add(Type::Piano, "Sunday Grand", "Piano", "worship ballad grand concert default", {{ReverbMix, .2f}});
  add(Type::Piano, "Bright Worship Grand", "Piano", "worship band bright cut through mix", {{Character, .78f}, {Tone, .35f}, {ReverbMix, .14f}});
  add(Type::Piano, "Intimate Felt Grand", "Piano", "soft prayer ambient communion quiet", {{Character, .22f}, {Tone, -.4f}, {Release, .32f}, {ReverbMix, .32f}, {ReverbSize, .8f}});
  add(Type::Piano, "Gospel Grand", "Piano", "gospel choir praise bright", {{Character, .7f}, {Tone, .22f}, {Velocity, .92f}, {ReverbMix, .16f}});
  // Electric pianos
  add(Type::ElectricPiano, "Warm Worship Keys", "Electric Piano", "worship soft tine pad ballad", {{Character, .25f}, {Drive, .15f}, {Tremolo, .2f}, {ChorusMix, .2f}, {ReverbMix, .22f}});
  add(Type::ElectricPiano, "Gospel Tine EP", "Electric Piano", "gospel bark funk church", {{Character, .45f}, {Drive, .5f}, {Tremolo, 0}, {ChorusMix, 0}, {ReverbMix, .12f}, {Velocity, .95f}});
  add(Type::ElectricPiano, "Dreamy Suitcase", "Electric Piano", "ambient tremolo worship dreamy", {{Tremolo, .55f}, {TremoloRate, 3.2f}, {ChorusMix, .35f}, {ReverbMix, .38f}, {DelayMix, .2f}});
  // Organs
  organ("Gospel B3 Full", "gospel praise shout full drawbars", "888888888", {{Drive, .38f}, {RotarySpeed, 2}, {ReverbMix, .1f}});
  organ("Gospel Ballad Organ", "gospel ballad worship soft", "888000000", {{VibChorus, 6}, {RotarySpeed, 1}, {Drive, .1f}, {ReverbMix, .16f}});
  organ("Praise Organ Percussion", "gospel praise percussion jazz", "888000000", {{PercOn, 1}, {PercThird, 1}, {PercFast, 1}, {Click, .6f}, {Drive, .3f}});
  organ("Soft Worship Organ", "worship pad soft ambient", "008600000", {{VibChorus, 6}, {RotarySpeed, 1}, {ReverbMix, .25f}, {Click, .1f}});
  organ("Hymn Organ", "hymn traditional church service", "868604000", {{VibChorus, 0}, {RotaryMix, 0}, {ReverbMix, .38f}, {ReverbSize, .9f}, {Click, .15f}});
  // Synths
  add(Type::PolySynth, "Worship Synth Lead", "Synth", "lead worship saw melody", {{Unison, 3}, {Spread, .35f}, {Cutoff, 4200}, {FilterEnv, .2f}, {DelayMix, .25f}, {ReverbMix, .25f}, {Mono, 1}, {Glide, .05f}, {Polyphony, 1}});
  add(Type::PolySynth, "Bright Poly Brass", "Synth", "brass stabs praise band", {{Cutoff, 1400}, {FilterEnv, .55f}, {FilterDecay, .35f}, {Attack, .03f}, {Release, .2f}, {ChorusMix, .2f}});
  add(Type::PolySynth, "Ambient Pluck", "Synth", "pluck ambient arpeggio worship", {{Osc1Wave, 1}, {Cutoff, 900}, {FilterEnv, .6f}, {FilterDecay, .25f}, {Decay, .6f}, {Sustain, 0}, {Release, .6f}, {DelayMix, .45f}, {DelayTime, .375f}, {ReverbMix, .35f}});
  // Bass
  add(Type::Bass, "Sub Bass", "Bass", "sub sine worship low end", {{Osc1Wave, 3}, {OscMix, 0}, {Sub, .25f}, {Cutoff, 500}, {FilterEnv, 0}, {Drive, 0}});
  add(Type::Bass, "Gospel Synth Bass", "Bass", "gospel synth bass punchy", {{Cutoff, 700}, {FilterEnv, .45f}, {Glide, .03f}});
  add(Type::Bass, "Round Analog Bass", "Bass", "analog round warm", {{Osc1Wave, 1}, {Osc2Wave, 0}, {Cutoff, 1100}, {Resonance, .35f}, {FilterEnv, .3f}});
  // Strings and pads
  add(Type::StringsPads, "Ambient Swell Pad", "Pads", "worship ambient swell pad transition prayer", {{Attack, 1.5f}, {Release, 4}, {ReverbMix, .6f}, {ReverbSize, .95f}, {ChorusMix, .5f}, {Cutoff, 1800}, {Character, .5f}});
  add(Type::StringsPads, "Warm Worship Pad", "Pads", "worship warm pad bed", {{Attack, .9f}, {Release, 3}, {Cutoff, 1400}, {ReverbMix, .55f}});
  add(Type::StringsPads, "Shimmer Pad", "Pads", "shimmer ambient bright worship", {{Osc2Semi, 12}, {Cutoff, 5200}, {ReverbMix, .7f}, {DelayMix, .25f}, {DelayTime, .5f}});
  add(Type::StringsPads, "Prayer Drone", "Pads", "drone prayer meditation transition", {{Osc1Wave, 2}, {Osc2Semi, 7}, {Attack, 3}, {Release, 6}, {ReverbMix, .8f}, {Cutoff, 1200}});
  add(Type::StringsPads, "Lush Strings", "Strings", "strings orchestral worship swell", {{Osc2Detune, 6}, {Attack, .35f}, {Release, 1.2f}, {Cutoff, 3800}, {Vibrato, .35f}, {ChorusMix, .4f}, {ReverbMix, .35f}});
  add(Type::StringsPads, "Cinematic Low Strings", "Strings", "strings low cinematic", {{Attack, .5f}, {Cutoff, 1500}, {Release, 1.5f}, {ReverbMix, .4f}});
  // Drums and multisample (generated content)
  add(Type::Drums, "Worship Kit", "Drums", "drums kit worship band default", {{ReverbMix, .12f}});
  add(Type::Drums, "Room Kit", "Drums", "drums room live", {{ReverbMix, .3f}, {ReverbSize, .5f}});
  add(Type::Drums, "Tight Practice Kit", "Drums", "drums dry tight rehearsal", {{ReverbMix, 0}, {Decay, .5f}});
  add(Type::Multisample, "Felt Keys", "Multisample", "felt keys soft multisample layers", {});
  add(Type::Multisample, "Felt Keys Ambient", "Multisample", "felt keys ambient worship", {{ReverbMix, .5f}, {DelayMix, .2f}, {Release, 1.2f}});
  return out;
}

class SoundLibrary {
 public:
  static juce::File defaultRoot() { return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Pulse Studio").getChildFile("Sound Library"); }
  explicit SoundLibrary(juce::File folder = defaultRoot()) : root(std::move(folder)) { reload(); }

  const juce::File& folder() const { return root; }
  const std::vector<LibraryEntry>& entries() const { return all; }
  void reload() {
    all.clear();
    for (auto& p : factoryPresets()) all.push_back({"factory:" + p.name, p, false, {}});
    for (auto& f : root.getChildFile("User").findChildFiles(juce::File::findFiles, true, "*.pulsepreset")) {
      if (f.getSize() > 4 * 1024 * 1024) continue;
      auto x = juce::XmlDocument::parse(f); Preset p; juce::String e;
      if (x && Preset::fromXml(*x, p, e)) all.push_back({"user:" + f.getRelativePathFrom(root).replaceCharacter('\\', '/'), std::move(p), true, f});
    }
    favorites.clear();
    if (auto x = juce::XmlDocument::parse(root.getChildFile("favorites.xml"))) for (auto* f : x->getChildWithTagNameIterator("Favorite")) favorites.addIfNotAlreadyThere(f->getStringAttribute("id"));
  }
  const LibraryEntry* find(const juce::String& id) const { for (auto& e : all) if (e.id == id) return &e; return nullptr; }
  const LibraryEntry* findByName(const juce::String& name) const { for (auto& e : all) if (e.preset.name == name) return &e; return nullptr; }

  juce::StringArray categories() const { juce::StringArray c; for (auto& e : all) c.addIfNotAlreadyThere(e.preset.category.isNotEmpty() ? e.preset.category : juce::String(typeName(e.preset.type))); return c; }
  // Every word must appear in the name, category, tags, instrument type or author (case-insensitive).
  std::vector<int> search(const juce::String& text, const juce::String& category = {}, bool favoritesOnly = false) const {
    std::vector<int> out; auto words = juce::StringArray::fromTokens(text.toLowerCase(), " ,", ""); words.removeEmptyStrings();
    for (int i = 0; i < (int)all.size(); ++i) {
      const auto& e = all[(size_t)i]; const auto cat = e.preset.category.isNotEmpty() ? e.preset.category : juce::String(typeName(e.preset.type));
      if (category.isNotEmpty() && category != "All" && cat != category && !(category == "User" && e.user) && !(category == "Favorites" && isFavorite(e.id))) continue;
      if (favoritesOnly && !isFavorite(e.id)) continue;
      const auto hay = (e.preset.name + " " + cat + " " + e.preset.tags + " " + typeName(e.preset.type) + " " + e.preset.author + (e.user ? " user" : "")).toLowerCase();
      bool ok = true; for (auto& w : words) ok = ok && hay.contains(w);
      if (ok) out.push_back(i);
    }
    return out;
  }

  bool isFavorite(const juce::String& id) const { return favorites.contains(id); }
  bool setFavorite(const juce::String& id, bool on) {
    if (on) favorites.addIfNotAlreadyThere(id); else favorites.removeString(id);
    juce::XmlElement x("PulseFavorites"); for (auto& f : favorites) x.createNewChildElement("Favorite")->setAttribute("id", f);
    return root.createDirectory().wasOk() && x.writeTo(root.getChildFile("favorites.xml"));
  }

  // Saves a user preset (replaces one with the same name). Returns an error or empty; `id` receives the entry id.
  juce::String saveUserPreset(const Preset& p, juce::String* id = nullptr) {
    if (p.name.trim().isEmpty()) return "Give the preset a name.";
    auto dir = root.getChildFile("User"); if (!dir.createDirectory().wasOk()) return "Cannot create the user preset folder.";
    Preset copy = p; copy.factory = false; if (copy.author.isEmpty() || copy.author == "Pulse Studio") copy.author = "User";
    const auto file = dir.getChildFile(juce::File::createLegalFileName(copy.name.trim()) + ".pulsepreset");
    if (!copy.toXml()->writeTo(file)) return "Cannot write the preset file.";
    reload(); if (id) *id = "user:" + file.getRelativePathFrom(root).replaceCharacter('\\', '/');
    return {};
  }
  juce::String deleteUserPreset(const juce::String& id) {
    auto* e = find(id); if (!e || !e->user) return "Only user presets can be deleted.";
    if (!e->file.deleteFile()) return "Cannot delete the preset file.";
    setFavorite(id, false); reload(); return {};
  }

  // Imports a .pulsepreset file, or a folder: its presets are copied into User/Imported/<folder>, and its WAV / AIFF /
  // FLAC files are copied into Samples/<folder> and turned into a multisample (or drum, if the folder name says so)
  // preset mapped from the file names. `count` receives the number of presets added.
  juce::String importLibrary(const juce::File& source, int& count) {
    count = 0;
    if (source.existsAsFile()) {
      if (!source.hasFileExtension("pulsepreset")) return "Choose a .pulsepreset file or a folder.";
      auto x = juce::XmlDocument::parse(source); Preset p; juce::String e; if (!x || !Preset::fromXml(*x, p, e)) return e.isEmpty() ? "Invalid preset file." : e;
      auto dir = root.getChildFile("User").getChildFile("Imported"); if (!dir.createDirectory().wasOk() || !source.copyFileTo(dir.getChildFile(source.getFileName()))) return "Cannot copy the preset.";
      count = 1; reload(); return {};
    }
    if (!source.isDirectory()) return "Nothing to import.";
    const auto name = juce::File::createLegalFileName(source.getFileName());
    auto presetDir = root.getChildFile("User").getChildFile("Imported").getChildFile(name);
    for (auto& f : source.findChildFiles(juce::File::findFiles, true, "*.pulsepreset")) {
      auto x = juce::XmlDocument::parse(f); Preset p; juce::String e; if (!x || !Preset::fromXml(*x, p, e)) continue;
      if (presetDir.createDirectory().wasOk() && f.copyFileTo(presetDir.getChildFile(f.getFileName()))) ++count;
    }
    juce::Array<juce::File> audio; for (auto& f : source.findChildFiles(juce::File::findFiles, true)) if (isSupportedSampleFile(f)) audio.add(f);
    if (!audio.isEmpty()) {
      auto sampleDir = root.getChildFile("Samples").getChildFile(name); if (!sampleDir.createDirectory().wasOk()) return "Cannot create the sample folder.";
      juce::Array<juce::File> copied;
      for (auto& f : audio) { auto to = sampleDir.getChildFile(f.getFileName()); if (to.existsAsFile() || f.copyFileTo(to)) copied.add(to); }
      const bool drums = name.toLowerCase().contains("drum") || name.toLowerCase().contains("kit") || name.toLowerCase().contains("perc");
      juce::String error; auto map = mapFromFiles(copied, drums, error, source.getFileName());
      if (!map) return error;
      Preset p; p.type = drums ? Type::Drums : Type::Multisample; p.values = typeDefaults(p.type); p.name = source.getFileName(); p.category = drums ? "Drums" : "Multisample"; p.tags = "imported"; p.author = "Imported";
      p.samples = mapToXml(*map)->toString(juce::XmlElement::TextFormat().singleLine().withoutHeader());
      if (!presetDir.createDirectory().wasOk() || !p.toXml()->writeTo(presetDir.getChildFile(juce::File::createLegalFileName(p.name) + ".pulsepreset"))) return "Cannot write the imported preset.";
      ++count;
    }
    reload();
    return count == 0 ? juce::String("No presets or samples found in that folder.") : juce::String();
  }

 private:
  juce::File root; std::vector<LibraryEntry> all; juce::StringArray favorites;
};

}  // namespace pulse::native
