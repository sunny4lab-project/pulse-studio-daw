#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdlib>
#include "TestDiagnostics.h"
namespace pulse {
// Each request is handled by a short-lived process, on that process's
// message thread (some VST3/AU implementations require it).
inline bool runPluginScanRequest(const juce::File& request){
 using namespace juce;
 if(!request.existsAsFile()||request.getSize()>65536)return false;
 auto xml=XmlDocument::parse(request);if(!xml||!xml->hasTagName("PluginScan"))return false;
 const auto action=xml->getStringAttribute("action"),format=xml->getStringAttribute("format"),path=xml->getStringAttribute("path");
 if(action!="discover"&&action!="scan")return false;
 XmlElement result("PluginScanResult");bool matched=false;
 // Test hooks (native test testPluginScanning only): enabled by an environment variable the test
 // sets for its own helper processes; the file names cannot come from a real plugin search path.
 if(action=="scan"&&SystemStats::getEnvironmentVariable("PULSE_SCAN_TEST_HOOKS",{})=="1"){
  if(path.endsWith(".pulse-crash"))std::abort();
  if(path.endsWith(".pulse-hang"))for(;;)Thread::sleep(1000);
  if(path.endsWith(".pulse-ok")){PluginDescription d;d.name=File(path).getFileNameWithoutExtension();d.pluginFormatName="VST3";d.fileOrIdentifier=path;d.manufacturerName="Pulse test";d.category="Fx";d.uniqueId=d.deprecatedUid=path.hashCode();
   result.addChildElement(d.createXml().release());auto dest=request.getSiblingFile("result.xml");TemporaryFile tmp(dest);return result.writeTo(tmp.getFile())&&tmp.overwriteTargetFileWithTemporary();}
 }
 AudioPluginFormatManager manager;juce::addDefaultFormatsToManager(manager);
 for(auto* f:manager.getFormats()){
  if(format.isNotEmpty()&&format!=f->getName())continue;
  if(action=="discover"){
   matched=true;
   for(auto& candidate:f->searchPathsForPlugins(f->getDefaultLocationsToSearch(),true,false)){
    auto* x=result.createNewChildElement("Candidate");x->setAttribute("format",f->getName());x->setAttribute("path",candidate);
   }
  }else if(path.isNotEmpty()&&f->fileMightContainThisPluginType(path)){
   matched=true;OwnedArray<PluginDescription> descriptions;f->findAllTypesForFile(descriptions,path);
   for(auto* d:descriptions)result.addChildElement(d->createXml().release());
  }
 }
 if(!matched)return false;
 auto dest=request.getSiblingFile("result.xml");TemporaryFile tmp(dest);
 return result.writeTo(tmp.getFile())&&tmp.getFile().getSize()<=32*1024*1024&&tmp.overwriteTargetFileWithTemporary();
}
inline bool testPluginScanHelper(){
 using namespace juce;
 auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-scan-test","");
 if(!dir.createDirectory().wasOk())return false;
 struct Cleanup{File folder;~Cleanup(){folder.deleteRecursively();}} cleanup{dir};
 auto req=dir.getChildFile("request.xml");auto result=dir.getChildFile("result.xml");
 if(runPluginScanRequest(req))return false;
 auto invoke=[&](const String& format,bool expectSuccess){
  XmlElement xml("PluginScan");xml.setAttribute("action","discover");xml.setAttribute("format",format);
  result.deleteFile();if(!xml.writeTo(req))return false;
  ChildProcess child;if(!child.start(StringArray{File::getSpecialLocation(File::currentExecutableFile).getFullPathName(),"--scan-plugin-helper",req.getFullPathName()},0))return false;
  if(!child.waitForProcessToFinish(30000)){child.kill();return false;}
  if(!expectSuccess)return child.getExitCode()!=0&&!result.exists();
  if(child.getExitCode()!=0)return false;
  auto out=XmlDocument::parse(result);return out&&out->hasTagName("PluginScanResult");
 };
 if(!invoke("NoSuchPluginFormat",false)||!invoke("VST3",true))return false;
 // A plugin that crashes the helper must end it at once with a failure code, well inside the scan
 // timeout: no operating-system crash reporter may hold the dying process (Windows Error Reporting
 // kept it ~2 s, so the Plugin Manager reported a crash as "Timed out").
 {
  XmlElement xml("PluginScan");xml.setAttribute("action","scan");xml.setAttribute("format","VST3");xml.setAttribute("path",dir.getChildFile("Crash.pulse-crash").getFullPathName());
  result.deleteFile();if(!xml.writeTo(req))return false;
#if JUCE_WINDOWS
  _putenv_s("PULSE_SCAN_TEST_HOOKS","1");
#else
  setenv("PULSE_SCAN_TEST_HOOKS","1",1);
#endif
  ChildProcess child;const bool started=child.start(StringArray{File::getSpecialLocation(File::currentExecutableFile).getFullPathName(),"--scan-plugin-helper",req.getFullPathName()},0);
#if JUCE_WINDOWS
  _putenv_s("PULSE_SCAN_TEST_HOOKS","");
#else
  unsetenv("PULSE_SCAN_TEST_HOOKS");
#endif
  if(!started)return false;
  const double t0=Time::getMillisecondCounterHiRes();const bool ended=child.waitForProcessToFinish(10000);const double ms=Time::getMillisecondCounterHiRes()-t0;
  if(!ended)child.kill();
  testLogLine("scan helper crash: ended "+String(ended?"yes":"no")+" after "+String((int)std::lround(ms))+" ms, exit code "+String((int)child.getExitCode()));
  // Process start-up is included (about 0.2-0.6 s on CI); the Plugin Manager's scan timeout is 1.5 s.
  if(!ended||child.getExitCode()==0||result.exists()||ms>1200)return false;
 }
 return true;
}
}
