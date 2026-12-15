#pragma once
#include <juce_core/juce_core.h>
#include "BuildInfo.h"
namespace pulse {
inline juce::File testLog(){return juce::File::getCurrentWorkingDirectory().getChildFile("PulseStudio-native-tests.log");}
inline void testLogLine(const juce::String& line){testLog().appendText(line+"\n");}
inline bool testFailure(const char* file,int line){testLogLine("Assertion failed: "+juce::File::createFileWithoutCheckingPath(file).getFileName()+":"+juce::String(line));return false;}
// PULSE_TEST_ONLY=name1,name2 runs only those groups (local iteration; CI runs all).
// The first line of every report names the build it came from (no PASS/FAIL words: parsers count those).
inline void testLogBuildHeader(){if(!testLog().existsAsFile())testLogLine("BUILD Pulse Studio "+buildinfo::describe()+" sha "+buildinfo::sourceSha()+" platform "+buildinfo::platform());}
template<class F> bool runNativeTest(const char* name,F fn){testLogBuildHeader();if(const auto only=juce::SystemStats::getEnvironmentVariable("PULSE_TEST_ONLY",{});only.isNotEmpty()&&!juce::StringArray::fromTokens(only,",",{}).contains(name))return true;testLogLine("RUN "+juce::String(name));bool ok=fn();testLogLine((ok?"PASS ":"FAIL ")+juce::String(name));return ok;}
}
