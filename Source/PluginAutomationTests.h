#pragma once
#include "TestDiagnostics.h"
#include "AudioEngine.h"
#include "ProjectMedia.h"
#include "PluginSandbox.h"
namespace pulse {
// Plugin parameter automation on Arrangement tracks: validation, render-time application, project round trip.
inline bool testPluginAutomation(){
 using namespace juce;auto fail=[](int line){return testFailure(__FILE__,line);};
 Engine e;String error;
 auto makeModel=[]{TimelineSession m;TimelineTrack t;t.name="Synth";t.notes.push_back({0,96000,69,.8f});
  PluginAutomation lane;lane.slot=0;lane.parameter=0;lane.name="Gain";lane.points={{0,0.f},{48000,.5f}};t.pluginAutomation.push_back(lane);m.tracks.push_back(t);return m;};
 // Validation.
 {auto bad=makeModel();bad.tracks[0].pluginAutomation[0].slot=insertsPerRack;if(TimelineSource::create(e.formats,bad,error))return fail(__LINE__);}
 {auto bad=makeModel();bad.tracks[0].pluginAutomation[0].points.push_back({1000,2.f});if(TimelineSource::create(e.formats,bad,error))return fail(__LINE__);}
 {auto bad=makeModel();bad.tracks[0].pluginAutomation.push_back(bad.tracks[0].pluginAutomation[0]);if(TimelineSource::create(e.formats,bad,error))return fail(__LINE__);}
 {auto bad=makeModel();bad.tracks[0].pluginAutomation[0].points.clear();if(TimelineSource::create(e.formats,bad,error))return fail(__LINE__);}
 // Rendering: the lane drives the effect's gain (0 at the start, 0.5 = unity at 1 s).
 auto source=TimelineSource::create(e.formats,makeModel(),error);if(!source)return fail(__LINE__);
 source->enableTrackEffects();
 auto& rack=*source->session().tracks[0].inserts;rack.slots[0].plugin=std::make_unique<sandbox::TestSandboxEffect>("gain");
 auto* param=rack.slots[0].plugin->getParameters()[0];
 source->prepareToPlay(512,timelineRate);AudioBuffer<float> out(source->playbackChannelCount(),512);
 // A lane moving inside the block is applied every 64 frames: after the block the parameter
 // holds the value at the last sub-block (frame 448), not the block start.
 source->setNextReadPosition(0);out.clear();source->getNextAudioBlock({&out,0,512});
 if(std::abs(param->getValue()-.5f*448/48000.f)>1e-5f||out.getMagnitude(0,0,64)>1e-4f)return fail(__LINE__);
 if(out.getMagnitude(0,448,64)<=out.getMagnitude(0,64,64))return fail(__LINE__);   // rises within the block
 source->setNextReadPosition(48000);out.clear();source->getNextAudioBlock({&out,0,512});
 if(std::abs(param->getValue()-.5f)>1e-4f||out.getMagnitude(0,0,512)<.01f)return fail(__LINE__);
 source->setNextReadPosition(24000);out.clear();source->getNextAudioBlock({&out,0,512});
 if(std::abs(param->getValue()-.5f*(24000+448)/48000.f)>1e-5f)return fail(__LINE__);   // linear between points
 source->releaseResources();
 // Project round trip (format 14) and refusal in older formats.
 if(e.setTimeline(makeModel(),0).isNotEmpty()||!e.timeline)return fail(__LINE__);
 XmlElement root("PulseProject");root.setAttribute("version",14);
 if(ProjectMedia::save(e,root).isNotEmpty())return fail(__LINE__);
 {ProjectMedia media;if(media.stage(e,root).isNotEmpty())return fail(__LINE__);media.apply(e);}
 if(!e.timeline)return fail(__LINE__);
 {const auto& lanes=e.timeline->session().tracks[0].pluginAutomation;
  if(lanes.size()!=1||lanes[0].name!="Gain"||lanes[0].points.size()!=2||lanes[0].points[1].frame!=48000||std::abs(lanes[0].points[1].value-.5f)>1e-6f)return fail(__LINE__);}
 root.setAttribute("version",13);{ProjectMedia media;if(media.stage(e,root).isEmpty())return fail(__LINE__);}
 // Name check: a renamed parameter is re-matched; a missing one is dropped with a notice.
 {TimelineTrack t;t.name="Synth";t.inserts=std::make_shared<InsertRack>();t.inserts->slots[0].plugin=std::make_unique<sandbox::TestSandboxEffect>("gain");
  PluginAutomation ok;ok.slot=0;ok.parameter=3;ok.name="Gain";ok.points={{0,.5f}};
  PluginAutomation gone;gone.slot=0;gone.parameter=0;gone.name="Drive";gone.points={{0,.5f}};
  t.pluginAutomation={ok,gone};pluginsafety::notices().clear();
  XmlElement doc("PulseProject");doc.setAttribute("version",14);
  ProjectMedia::reconcileForTest(t);
  if(t.pluginAutomation.size()!=1||t.pluginAutomation[0].parameter!=0||pluginsafety::notices().size()!=1)return fail(__LINE__);
  pluginsafety::notices().clear();}
 return true;
}
}
