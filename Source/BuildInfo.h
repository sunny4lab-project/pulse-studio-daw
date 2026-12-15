#pragma once
// Build identification: which commit an executable was compiled from, when, and
// at which version. The values come from PulseBuildInfo.cpp, which
// cmake/PulseBuildInfo.cmake regenerates before every build (see CMakeLists.txt).
// Reported by --build-info, in the native test log header and on the Settings page.
#include <juce_core/juce_core.h>
#ifndef PULSE_VERSION
 #define PULSE_VERSION "0.0.0"
#endif
namespace pulse::buildinfo {
const char* sourceSha();       // full 40-character commit id, or "unknown"
const char* sourceBranch();    // branch at build time, or "unknown"
const char* commitDate();      // ISO 8601 committer date of sourceSha()
const char* buildTimestamp();  // ISO 8601 UTC time the executable was built
bool sourceModified();         // tracked files differed from sourceSha() at build time

inline juce::String version() { return PULSE_VERSION; }
inline juce::String shortSha() { const juce::String s(sourceSha()); return s == "unknown" ? s : s.substring(0, 10); }
inline juce::String platform() {
#if JUCE_WINDOWS
 return "Windows";
#elif JUCE_MAC
 return "macOS";
#elif JUCE_LINUX
 return "Linux";
#else
 return "other";
#endif
}
// "0.29.0-rc2, source 1f423ad660 (modified), built 2026-12-15T17:02:11Z"
inline juce::String describe() {
 return version() + ", source " + shortSha() + (sourceModified() ? " (modified)" : "") + ", built " + buildTimestamp();
}
inline juce::String toJson() {
 auto* o = new juce::DynamicObject();
 o->setProperty("product", "Pulse Studio");
 o->setProperty("version", version());
 o->setProperty("source_sha", juce::String(sourceSha()));
 o->setProperty("source_branch", juce::String(sourceBranch()));
 o->setProperty("source_modified", sourceModified());
 o->setProperty("commit_date", juce::String(commitDate()));
 o->setProperty("build_date", juce::String(buildTimestamp()));
 o->setProperty("platform", platform());
#if defined(_MSC_VER)
 o->setProperty("compiler", "MSVC " + juce::String(_MSC_FULL_VER));
#elif defined(__clang__)
 o->setProperty("compiler", "clang " + juce::String(__clang_version__));
#elif defined(__GNUC__)
 o->setProperty("compiler", "gcc " + juce::String(__VERSION__));
#endif
 return juce::JSON::toString(juce::var(o));
}
}
