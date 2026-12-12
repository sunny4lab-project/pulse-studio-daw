#pragma once
#include <cstdlib>
#include "TestDiagnostics.h"
#include "Pages/PluginBrowser.h"
namespace pulse {
// Plugin scanning (PLUG-01) end to end through the Plugin Manager's scan state machine and real
// helper processes: a plugin that scans, one that crashes the helper, one that hangs until the
// timeout, cancellation of a running helper, the crash-recovery marker and clean-up.
inline void setScanTestHooks(bool on){
#if JUCE_WINDOWS
 _putenv_s("PULSE_SCAN_TEST_HOOKS",on?"1":"");
#else
 if(on)setenv("PULSE_SCAN_TEST_HOOKS","1",1);else unsetenv("PULSE_SCAN_TEST_HOOKS");
#endif
}
inline bool testPluginScanning(Engine& e){
 using namespace juce;auto fail=[](int line){return testFailure(__FILE__,line);};
 auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-scan-library","");
 if(!dir.createDirectory().wasOk())return fail(__LINE__);
 PluginBrowser::testDirectory=dir;setScanTestHooks(true);
 struct Restore{File d;~Restore(){setScanTestHooks(false);PluginBrowser::testDirectory=File{};d.deleteRecursively();}} restore{dir};
 auto good=dir.getChildFile("Good Reverb.pulse-ok").getFullPathName(),crash=dir.getChildFile("Bad Crash.pulse-crash").getFullPathName(),
      hang=dir.getChildFile("Bad Hang.pulse-hang").getFullPathName(),second=dir.getChildFile("Second Delay.pulse-ok").getFullPathName();
 auto tempScans=[]{return File::getSpecialLocation(File::tempDirectory).findChildFiles(File::findDirectories,false,"pulse-plugin-scan*").size();};
 const int scansBefore=tempScans();
 auto run=[&](PluginBrowser& b,double limitSeconds){const double end=Time::getMillisecondCounterHiRes()+limitSeconds*1000;
  while(b.scanningForTest()&&Time::getMillisecondCounterHiRes()<end){b.pumpForTest();Thread::sleep(20);}return !b.scanningForTest();};
 {
  PluginBrowser browser(e,[](const PluginDescription&){});
  if(!browser.scanFilesForTest({good,crash,hang,second},1500))return fail(__LINE__);
  if(!run(browser,60))return fail(__LINE__);
  const auto& lib=browser.libraryForTest();
  testLogLine("plugin scan: "+String(lib.getNumTypes())+" found, "+String(lib.getBlacklistedFiles().size())+" skipped, failures: "+browser.failuresForTest().joinIntoString(" ; "));
  if(lib.getNumTypes()!=2)return fail(__LINE__);
  if(!lib.getBlacklistedFiles().contains(crash)||!lib.getBlacklistedFiles().contains(hang)||lib.getBlacklistedFiles().contains(good))return fail(__LINE__);
  bool crashed=false,timedOut=false;for(auto& f:browser.failuresForTest()){crashed|=f.startsWith(crash)&&f.contains("crashed");timedOut|=f.startsWith(hang)&&f.contains("Timed out");}
  if(!crashed||!timedOut)return fail(__LINE__);
  if(PluginBrowser::pendingMarkerForTest().exists()||browser.requestDirForTest()!=File{})return fail(__LINE__);
  if(!dir.getChildFile("plugin-library.xml").existsAsFile()||!dir.getChildFile("plugin-scan-failures.txt").existsAsFile())return fail(__LINE__);
 }
 // The library is persisted: a new browser sees both plugins and keeps the skipped ones skipped.
 {
  PluginBrowser browser(e,[](const PluginDescription&){});
  if(browser.libraryForTest().getNumTypes()!=2||browser.libraryForTest().getBlacklistedFiles().size()!=2)return fail(__LINE__);
  // Cancellation while a helper is running: the helper is killed and its request folder removed.
  if(!browser.scanFilesForTest({hang},30000))return fail(__LINE__);
  for(int k=0;k<100&&!browser.childRunningForTest();++k){browser.pumpForTest();Thread::sleep(10);}
  if(!browser.childRunningForTest())return fail(__LINE__);
  const auto request=browser.requestDirForTest();if(!request.isDirectory()||!PluginBrowser::pendingMarkerForTest().exists())return fail(__LINE__);
  browser.cancelForTest();
  if(browser.scanningForTest()||browser.childRunningForTest()||request.exists()||PluginBrowser::pendingMarkerForTest().exists())return fail(__LINE__);
  // PH12: Stop scan skips the bundle it interrupted, so the next scan does not wait on a hung plugin again.
  {bool stopped=false;for(auto& f:browser.failuresForTest())stopped|=f.startsWith(hang)&&f.contains("Stopped by operator");
   if(!stopped||!browser.libraryForTest().getBlacklistedFiles().contains(hang))return fail(__LINE__);}
  // Closing the window or losing insert access mid-scan stops without skipping the plugin.
  if(!browser.scanFilesForTest({hang},30000))return fail(__LINE__);
  for(int k=0;k<100&&!browser.childRunningForTest();++k){browser.pumpForTest();Thread::sleep(10);}
  if(!browser.childRunningForTest())return fail(__LINE__);
  browser.shutdownForTest();
  if(browser.scanningForTest()||browser.childRunningForTest()||browser.libraryForTest().getBlacklistedFiles().contains(hang))return fail(__LINE__);
  // A scan could start again at once (no stale owner).
  if(!browser.scanFilesForTest({good},5000)||!run(browser,30))return fail(__LINE__);
 }
 // Crash recovery: a marker left by a scan that took the host down blacklists that plugin at the next start.
 {
  PluginBrowser::pendingMarkerForTest().replaceWithText(second+"\n");
  PluginBrowser browser(e,[](const PluginDescription&){});
  if(!browser.libraryForTest().getBlacklistedFiles().contains(second)||PluginBrowser::pendingMarkerForTest().exists())return fail(__LINE__);
 }
 // PH12: readable categories, and identical-looking rows from two shell bundles name their bundle.
 {
  PluginBrowser browser(e,[](const PluginDescription&){});
  PluginDescription a;a.name="C1 comp";a.manufacturerName="Waves";a.pluginFormatName="VST3";a.category="Fx|Dynamics";a.uniqueId=7;a.isInstrument=false;
  a.fileOrIdentifier="C:\\Program Files\\Common Files\\VST3\\WaveShell1-VST3 11.0_x64.vst3";
  auto b=a;b.fileOrIdentifier="C:\\Program Files\\Common Files\\VST3\\WaveShell1-VST3 16.7_x64.vst3";
  auto c=a;c.name="Only once";c.fileOrIdentifier="/plugins/Other.vst3";
  browser.addTypesForTest({a,b,c});
  if(!browser.categoriesForTest().contains("Fx / Dynamics")||browser.categoriesForTest().contains("Fx|Dynamics"))return fail(__LINE__);
  if(browser.formatTextForTest(a)!="VST3 | WaveShell1-VST3 11.0_x64"||browser.formatTextForTest(b)!="VST3 | WaveShell1-VST3 16.7_x64"||browser.formatTextForTest(c)!="VST3")return fail(__LINE__);
 }
 if(tempScans()!=scansBefore)return fail(__LINE__);   // no request folders left behind
 return true;
}
}
