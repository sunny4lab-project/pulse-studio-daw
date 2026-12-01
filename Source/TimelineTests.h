#pragma once
#include "TestDiagnostics.h"
#include "ProjectMedia.h"
#include "TimelineExport.h"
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
 XmlElement root("PulseProject");root.setAttribute("version",6);ProjectMedia::save(e,root);ProjectMedia media;
 if(media.stage(e,root).isNotEmpty())return pulse::testFailure(__FILE__,__LINE__);media.apply(e);
 if(!e.timeline||e.timeline->session().tracks.size()!=2||e.timeline->session().tracks[0].clips.size()!=2)return pulse::testFailure(__FILE__,__LINE__);
 auto invalid=model;invalid.tracks[0].clips[0].length=10000;if(TimelineSource::create(e.formats,invalid,error))return pulse::testFailure(__FILE__,__LINE__);
 auto render=TimelineSource::create(e.formats,model,error);auto out=dir.getChildFile("render.wav");
 if(!render||!renderTimelineWav(*render,out,{},error)||!out.existsAsFile())return pulse::testFailure(__FILE__,__LINE__);
 std::unique_ptr<AudioFormatReader> rd(e.formats.createReaderFor(out));if(!rd||rd->numChannels!=2||rd->lengthInSamples!=96||rd->sampleRate!=48000)return pulse::testFailure(__FILE__,__LINE__);
 if(!rd->read(&data,0,96,0,true,true)||!close(data.getSample(1,40),.5f))return pulse::testFailure(__FILE__,__LINE__);
 auto cancelled=dir.getChildFile("cancel.wav");if(renderTimelineWav(*render,cancelled,[](double){return false;},error)||cancelled.exists())return pulse::testFailure(__FILE__,__LINE__);
 // Missing clip references must not replace the current valid session.
 auto* clip=root.getChildByName("Timeline")->getChildElement(0)->getChildElement(0);clip->setAttribute("path",dir.getChildFile("missing.wav").getFullPathName());
 ProjectMedia bad;return bad.stage(e,root).isNotEmpty()&&e.timeline&&e.timeline->session().tracks.size()==2;
}
}
