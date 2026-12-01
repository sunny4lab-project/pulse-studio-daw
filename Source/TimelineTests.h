#pragma once
#include "TestDiagnostics.h"
#include "ProjectMedia.h"
#include "TimelineExport.h"
#include "ConsolidatedTests.h"
namespace pulse {
inline bool testTimeline(){
 using namespace juce;
 auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-timeline-test","");
 if(!dir.createDirectory().wasOk())return pulse::testFailure(__FILE__,__LINE__);
 struct Cleanup{File f;~Cleanup(){f.deleteRecursively();}} cleanup{dir};
 auto a=dir.getChildFile("mono48.wav"),b=dir.getChildFile("stereo24.wav");
 auto write=[](const File& f,double rate,int channels,int size,float l,float r){
  auto stream=f.createOutputStream();if(!stream)return pulse::testFailure(__FILE__,__LINE__);WavAudioFormat wav;
  std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(stream.get(),rate,(unsigned)channels,24,{},0));if(!w)return pulse::testFailure(__FILE__,__LINE__);stream.release();
  AudioBuffer<float> data(channels,size);for(int i=0;i<size;++i){data.setSample(0,i,l);if(channels>1)data.setSample(1,i,r);}return w->writeFromAudioSampleBuffer(data,0,size);
 };
 if(!write(a,48000,1,128,.2f,0)||!write(b,24000,2,64,.1f,.3f))return pulse::testFailure(__FILE__,__LINE__);
 Engine e;TimelineSession model;TimelineTrack t1,t2;t1.name="Vocal";t2.name="Keys";AudioClip c1,c2;c1.file=a;c1.start=16;c1.offset=8;c1.length=64;c1.fadeIn=8;c1.fadeOut=8;c2.file=b;c2.start=32;c2.length=64;t1.clips.push_back(c1);t2.clips.push_back(c2);model.tracks.push_back(t1);model.tracks.push_back(t2);
 String error;auto source=TimelineSource::create(e.formats,model,error);if(!source||source->getTotalLength()!=96)return pulse::testFailure(__FILE__,__LINE__);
 AudioBuffer<float> data(2,96);AudioSourceChannelInfo info(&data,0,96);source->getNextAudioBlock(info);
 auto close=[](float a,float b){return std::abs(a-b)<.0001f;};
 const auto liveA=dir.getChildFile("live-a.wav"),liveB=dir.getChildFile("live-b.wav");
 if(!write(liveA,48000,2,4096,.2f,.2f)||!write(liveB,48000,2,4096,.1f,.3f))
  return pulse::testFailure(__FILE__,__LINE__);
 TimelineSession liveModel;
 liveModel.tracks.resize(2);
 for(int i=0;i<2;++i){
  AudioClip clip;
  clip.file=i==0?liveA:liveB;
  clip.length=4096;
  liveModel.tracks[i].clips.push_back(clip);
 }
 auto automationModel=liveModel;
 auto insertModel=liveModel;
 insertModel.tracks[1].bus=1;
 auto alignedModel=insertModel;
 auto insertSource=TimelineSource::create(e.formats,std::move(insertModel),error);
 if(!insertSource)return pulse::testFailure(__FILE__,__LINE__);
 insertSource->enableBusOutputs();
 insertSource->enableTrackEffects();
 auto& trackRack=*insertSource->session().tracks[1].inserts;
 auto& otherRack=*insertSource->session().tracks[0].inserts;
 if(&trackRack==&otherRack||&trackRack==&e.busInserts[1]||&trackRack==&e.masterInserts)
  return pulse::testFailure(__FILE__,__LINE__);
 trackRack.slots[0].plugin=std::make_unique<TestDelayEffect>(0,.5f);
 otherRack.slots[0].plugin=std::make_unique<TestDelayEffect>(0,0.f,true);
 insertSource->prepareToPlay(512,48000);
 AudioBuffer<float> routedAudio(insertSource->playbackChannelCount(),512);
 insertSource->getNextAudioBlock({&routedAudio,0,512});
 if(!close(routedAudio.getSample(0,511),.2f)||!otherRack.renderFailed.load()
    ||!close(routedAudio.getSample(4,511),.05f)||!close(routedAudio.getSample(5,511),.15f))
  return pulse::testFailure(__FILE__,__LINE__);
 trackRack.slots[0].bypass=true;
 insertSource->getNextAudioBlock({&routedAudio,0,512});
 if(!close(routedAudio.getSample(0,511),.2f)||!close(routedAudio.getSample(4,511),.1f)
    ||std::abs(routedAudio.getSample(4,0)-.05f)>.001f)
  return pulse::testFailure(__FILE__,__LINE__);
 insertSource->releaseResources();
 auto aligned=TimelineSource::create(e.formats,std::move(alignedModel),error);
 if(!aligned)return pulse::testFailure(__FILE__,__LINE__);
 std::atomic<int> reportedLatency{0};
 aligned->enableBusOutputs();
 aligned->enableTrackEffects(true,&reportedLatency);
 aligned->session().tracks[1].inserts->slots[0].plugin=std::make_unique<TestDelayEffect>(16);
 aligned->prepareToPlay(512,48000);
 aligned->getNextAudioBlock({&routedAudio,0,512});
 if(reportedLatency.load()!=16||aligned->getTotalLength()!=4112
    ||!close(routedAudio.getSample(0,15),0.f)||!close(routedAudio.getSample(4,15),0.f)
    ||!close(routedAudio.getSample(0,16),.2f)||!close(routedAudio.getSample(4,16),.1f))
  return pulse::testFailure(__FILE__,__LINE__);
 aligned->releaseResources();
 if(reportedLatency.load()!=0)return pulse::testFailure(__FILE__,__LINE__);
 automationModel.tracks[0].clips.clear();
 automationModel.tracks[1].gainAutomation={{0,.5f}};
 automationModel.tracks[1].panAutomation={{0,-.5f}};
 auto live=TimelineSource::create(e.formats,std::move(liveModel),error);
 if(!live)return pulse::testFailure(__FILE__,__LINE__);
 live->enableTrackSends();
 AudioBuffer<float> rolling(live->playbackChannelCount(),512);
 AudioSourceChannelInfo rollingInfo(&rolling,0,512);
 live->getNextAudioBlock(rollingInfo);
 if(!close(rolling.getSample(0,511),.3f)||!close(rolling.getSample(1,511),.5f)
    ||!live->setTrackMix(1,{.5f,1.f,false,false,{.5f,.25f}}))
  return pulse::testFailure(__FILE__,__LINE__);
 live->getNextAudioBlock(rollingInfo);
 if(live->getNextReadPosition()!=1024||std::abs(rolling.getSample(1,0)-.5f)>.001f
    ||!close(rolling.getSample(0,511),.2f)||!close(rolling.getSample(1,511),.35f)
    ||!close(rolling.getSample(3,511),.075f)||!close(rolling.getSample(5,511),.0375f))
  return pulse::testFailure(__FILE__,__LINE__);
 for(int frame=1;frame<512;++frame)
  if(std::abs(rolling.getSample(1,frame)-rolling.getSample(1,frame-1))>.001f)
   return pulse::testFailure(__FILE__,__LINE__);
 if(!live->setTrackMix(1,{.5f,1.f,true,false}))return pulse::testFailure(__FILE__,__LINE__);
 live->getNextAudioBlock(rollingInfo);
 if(std::abs(rolling.getSample(1,0)-.35f)>.001f||!close(rolling.getSample(1,511),.2f)
    ||!live->setTrackMix(1,{.5f,1.f,false,true}))
  return pulse::testFailure(__FILE__,__LINE__);
 live->getNextAudioBlock(rollingInfo);
 if(!close(rolling.getSample(0,511),0.f)||!close(rolling.getSample(1,511),.15f)
    ||live->getNextReadPosition()!=2048)
  return pulse::testFailure(__FILE__,__LINE__);
 auto automated=TimelineSource::create(e.formats,std::move(automationModel),error);
 if(!automated)return pulse::testFailure(__FILE__,__LINE__);
 automated->getNextAudioBlock(rollingInfo);
 if(!close(rolling.getSample(0,511),.05f)||!close(rolling.getSample(1,511),.075f)
    ||!automated->setTrackMix(1,{1.f,0.f,false,false,{},.5f,.5f}))
  return pulse::testFailure(__FILE__,__LINE__);
 automated->getNextAudioBlock(rollingInfo);
 if(!close(rolling.getSample(0,511),.025f)||!close(rolling.getSample(1,511),.075f)
    ||std::abs(rolling.getSample(0,0)-.05f)>.001f)
  return pulse::testFailure(__FILE__,__LINE__);
 SendEffects returns;
 returns.prepare(48000,512);
 returns.enabled=true;
 returns.feedback=0.f;
 returns.delayMs=20.f;
 returns.delayReturn=1.f;
 returns.reverbReturn=0.f;
 AudioBuffer<float> wet(2,512);
 rolling.clear();wet.clear();
 rolling.setSample(4,0,.25f);rolling.setSample(5,0,.5f);
 returns.begin(512);
 returns.addTrackSends(rolling,2,512);
 returns.render(wet.getWritePointer(0),wet.getWritePointer(1),512);
 if(wet.getMagnitude(0,512)!=0.f)return pulse::testFailure(__FILE__,__LINE__);
 returns.begin(512);
 returns.render(wet.getWritePointer(0),wet.getWritePointer(1),512);
 if(!close(wet.getSample(0,448),.25f)||!close(wet.getSample(1,448),.5f))
  return pulse::testFailure(__FILE__,__LINE__);
 const auto keysPeak=source->trackPeak(1);
 if(!close(keysPeak[0],.1f)||!close(keysPeak[1],.3f)||source->trackPeak(2)!=std::array<float,2>{})
  return pulse::testFailure(__FILE__,__LINE__);
 auto overlap=model;
 overlap.tracks[1].clips.push_back(c2);
 auto overlapSource=TimelineSource::create(e.formats,std::move(overlap),error);
 if(!overlapSource)return pulse::testFailure(__FILE__,__LINE__);
 AudioBuffer<float> overlapData(2,96);
 overlapSource->getNextAudioBlock({&overlapData,0,96});
 const auto overlapPeak=overlapSource->trackPeak(1);
 if(!close(overlapPeak[0],.2f)||!close(overlapPeak[1],.6f)
    ||!close(overlapData.getSample(0,40),.4f)||!close(overlapData.getSample(1,40),.8f))
  return pulse::testFailure(__FILE__,__LINE__);
 if(!close(data.getSample(0,0),0)||!close(data.getSample(0,16),0)||!close(data.getSample(0,20),.1f)||!close(data.getSample(0,40),.3f)||!close(data.getSample(1,40),.5f)||!close(data.getSample(0,90),.1f))return pulse::testFailure(__FILE__,__LINE__);
 auto faster=model;faster.tracks.resize(1);auto& fc=faster.tracks[0].clips[0];fc.start=0;fc.offset=80;fc.length=24;fc.playbackRate=2;fc.fadeIn=fc.fadeOut=0;auto fast=TimelineSource::create(e.formats,faster,error);if(!fast)return pulse::testFailure(__FILE__,__LINE__);fast->getNextAudioBlock(info);if(fast->failed()||!close(data.getSample(0,0),.2f)||!close(data.getSample(0,23),.2f)||!close(data.getSample(0,24),0))return pulse::testFailure(__FILE__,__LINE__);
 if(!model.split(0,0,48)||model.tracks[0].clips.size()!=2||model.tracks[0].clips[1].offset!=40||model.tracks[0].clips[1].start!=48)return pulse::testFailure(__FILE__,__LINE__);
 auto split=TimelineSource::create(e.formats,model,error);if(!split)return pulse::testFailure(__FILE__,__LINE__);split->getNextAudioBlock(info);if(!close(data.getSample(0,48),.3f))return pulse::testFailure(__FILE__,__LINE__);
 model.tracks[1].solo=true;auto solo=TimelineSource::create(e.formats,model,error);if(!solo)return pulse::testFailure(__FILE__,__LINE__);solo->getNextAudioBlock(info);if(!close(data.getSample(0,24),0)||!close(data.getSample(1,40),.3f))return pulse::testFailure(__FILE__,__LINE__);
 model.tracks[1].solo=false;
 if(e.setTimeline(model,0).isNotEmpty()||!e.timeline)return pulse::testFailure(__FILE__,__LINE__);
 if(!e.timeline->setTrackMix(1,{.7f,.25f,true,true,{.2f,.4f},.5f,.5f}))return pulse::testFailure(__FILE__,__LINE__);
 const int rackIndex=e.timelineRackIndex(1);
 auto& rack=e.rackAt(rackIndex);
 e.pluginFormats.addFormat(std::make_unique<TestTimelinePluginFormat>());
 rack.slots[0].plugin=std::make_unique<TestDelayEffect>(13,.65f);
 rack.slots[0].bypass=true;
 if(!e.reorderInsert(rackIndex,0,4)||!rack.slots[4].bypass.load()||rack.visibleSlots!=5)
  return pulse::testFailure(__FILE__,__LINE__);
 XmlElement root("PulseProject");root.setAttribute("version",10);
 if(ProjectMedia::save(e,root).isNotEmpty())return pulse::testFailure(__FILE__,__LINE__);
 ProjectMedia media;
 if(media.stage(e,root).isNotEmpty())return pulse::testFailure(__FILE__,__LINE__);media.apply(e);
 if(!e.timeline||e.timeline->session().tracks.size()!=2||e.timeline->session().tracks[0].clips.size()!=2
    ||e.rackAt(e.timelineRackIndex(1)).visibleSlots!=5)return pulse::testFailure(__FILE__,__LINE__);
 const auto restoredMix=e.timeline->trackMix(1);
 const auto& restoredSlot=e.rackAt(e.timelineRackIndex(1)).slots[4];
 const auto* restoredPlugin=dynamic_cast<const TestDelayEffect*>(restoredSlot.plugin.get());
 if(!restoredPlugin||!restoredSlot.bypass.load()||restoredPlugin->getLatencySamples()!=13
    ||!close(restoredPlugin->testGain(),.65f)||e.rackAt(e.timelineRackIndex(0)).slots[4].plugin)
  return pulse::testFailure(__FILE__,__LINE__);
 if(!close(restoredMix.gain,.7f)||!close(restoredMix.pan,.25f)||!restoredMix.mute||!restoredMix.solo
    ||!close(restoredMix.sends[0],.2f)||!close(restoredMix.sends[1],.4f)
    ||!close(restoredMix.automationGainTrim,.5f)||!close(restoredMix.automationPanOffset,.5f))
  return pulse::testFailure(__FILE__,__LINE__);
 auto invalid=model;invalid.tracks[0].clips[0].length=10000;if(TimelineSource::create(e.formats,invalid,error))return pulse::testFailure(__FILE__,__LINE__);
 auto render=TimelineSource::create(e.formats,model,error);auto out=dir.getChildFile("render.wav");
 if(!render||!renderTimelineWav(*render,out,{},error)||!out.existsAsFile())return pulse::testFailure(__FILE__,__LINE__);
 std::unique_ptr<AudioFormatReader> rd(e.formats.createReaderFor(out));if(!rd||rd->numChannels!=2||rd->lengthInSamples!=96||rd->sampleRate!=48000)return pulse::testFailure(__FILE__,__LINE__);
 if(!rd->read(&data,0,96,0,true,true)||!close(data.getSample(1,40),.5f))return pulse::testFailure(__FILE__,__LINE__);
 auto cancelled=dir.getChildFile("cancel.wav");if(renderTimelineWav(*render,cancelled,[](double){return false;},error)||cancelled.exists())return pulse::testFailure(__FILE__,__LINE__);
 // Missing clip references must not replace the current valid session.
 auto* clip=root.getChildByName("Timeline")->getChildElement(0)->getChildByName("Clip");
 if(!clip)return pulse::testFailure(__FILE__,__LINE__);
 clip->setAttribute("path",dir.getChildFile("missing.wav").getFullPathName());
 ProjectMedia bad;return bad.stage(e,root).isNotEmpty()&&e.timeline&&e.timeline->session().tracks.size()==2;
}
}
