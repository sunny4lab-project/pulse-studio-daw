#pragma once
// Phase 7 (ED-P7-01) project storage of non-destructive clip edits, takes and comps. Projects without Phase 7
// edits are written exactly as before (format 16). A project that uses them is written as format 17, so an
// earlier Pulse Studio refuses it cleanly instead of playing reversed or processed clips wrongly.
// Processed clips store the original file and the processing parameters; the render cache path is only a hint
// and is re-created on load when missing.
#include "TimelineSource.h"
namespace pulse::editproject {
inline constexpr int formatVersion=17;
inline bool sessionUsesEdits(const TimelineSession& s){for(auto& t:s.tracks)if(t.usesEdits())return true;return false;}
template<class T,class F> juce::String join(const std::vector<T>& v,F f){juce::String s;for(auto& x:v){if(s.isNotEmpty())s<<" ";s<<f(x);}return s;}
inline void saveClip(const AudioClip& c,juce::XmlElement& y){
 if(!c.usesEdits())return;
 if(c.source!=juce::File{})y.setAttribute("source",c.source.getFullPathName());
 if(c.reverse)y.setAttribute("reverse",true);
 if(c.fadeCurve!=fadeLinear)y.setAttribute("fadeCurve",c.fadeCurve);
 if(c.compTake>=0)y.setAttribute("compTake",c.compTake);
 if(!c.gainEnvelope.empty())y.createNewChildElement("GainEnvelope")->setAttribute("data",join(c.gainEnvelope,[](const AutomationPoint& p){return juce::String(p.frame)+":"+juce::String(p.value,7);}));
 if(!c.transients.empty())y.createNewChildElement("Transients")->setAttribute("data",join(c.transients,[](Frame f){return juce::String(f);}));
 const auto& p=c.processing;
 if(p.active()||p.sourceBpm>0){
  auto* x=y.createNewChildElement("Processing");
  x->setAttribute("stretch",juce::String(p.stretch,15));x->setAttribute("pitch",juce::String(p.pitchSemitones,15));x->setAttribute("denoiseDb",(double)p.denoiseDb);
  x->setAttribute("noiseStart",juce::String(p.noiseStart));x->setAttribute("noiseLength",juce::String(p.noiseLength));x->setAttribute("sourceBpm",juce::String(p.sourceBpm,15));
  if(!p.warp.empty())x->setAttribute("warp",join(p.warp,[](const WarpMarker& m){return juce::String(m.source)+":"+juce::String(m.target);}));
  for(auto& cut:p.cuts){auto* z=x->createNewChildElement("SpectralCut");z->setAttribute("start",juce::String(cut.start));z->setAttribute("length",juce::String(cut.length));
   z->setAttribute("lowHz",(double)cut.lowHz);z->setAttribute("highHz",(double)cut.highHz);z->setAttribute("gainDb",(double)cut.gainDb);}
 }
}
inline void saveTrack(const TimelineTrack& t,juce::XmlElement& x){
 if(t.autoCrossfade)x.setAttribute("autoCrossfade",true);
 if(!t.takes.empty()||!t.comp.empty())x.setAttribute("compFade",juce::String(t.compFade));
 for(auto& k:t.takes){auto* y=x.createNewChildElement("Take");y->setAttribute("path",k.file.getFullPathName());y->setAttribute("start",juce::String(k.start));y->setAttribute("offset",juce::String(k.offset));y->setAttribute("length",juce::String(k.length));y->setAttribute("name",k.name);}
 if(!t.comp.empty())x.createNewChildElement("Comp")->setAttribute("data",join(t.comp,[](const CompSegment& s){return juce::String(s.take)+":"+juce::String(s.start)+":"+juce::String(s.end);}));
}
inline bool parsePairs(const juce::String& data,std::vector<std::pair<juce::int64,juce::String>>& out,int limit){
 for(auto& token:juce::StringArray::fromTokens(data," ","")){const int colon=token.indexOfChar(':');if(colon<=0)return false;out.push_back({token.substring(0,colon).getLargeIntValue(),token.substring(colon+1)});if((int)out.size()>limit)return false;}
 return true;
}
// Reads the Phase 7 attributes and children of a <Clip>. `version` is the project format.
inline juce::String loadClip(const juce::XmlElement& y,AudioClip& c,int version){
 const bool any=y.hasAttribute("source")||y.hasAttribute("reverse")||y.hasAttribute("fadeCurve")||y.hasAttribute("compTake")||y.getNumChildElements()>0;
 if(!any)return {};
 if(version<formatVersion)return "Audio editing requires project format 17.";
 if(y.hasAttribute("source")){const auto path=y.getStringAttribute("source");if(!juce::File::isAbsolutePath(path))return "Invalid original clip path.";c.source=juce::File(path);}
 c.reverse=y.getBoolAttribute("reverse",false);c.fadeCurve=y.getIntAttribute("fadeCurve",fadeLinear);c.compTake=y.getIntAttribute("compTake",-1);
 for(auto* z:y.getChildIterator()){
  if(z->hasTagName("GainEnvelope")){std::vector<std::pair<juce::int64,juce::String>> v;if(!parsePairs(z->getStringAttribute("data"),v,100000))return "Invalid clip gain envelope.";for(auto& p:v)c.gainEnvelope.push_back({p.first,p.second.getFloatValue()});continue;}
  if(z->hasTagName("Transients")){auto tokens=juce::StringArray::fromTokens(z->getStringAttribute("data")," ","");if(tokens.size()>100000)return "Invalid transients.";for(auto& t:tokens)c.transients.push_back(t.getLargeIntValue());continue;}
  if(z->hasTagName("Processing")){
   auto& p=c.processing;p.stretch=z->getStringAttribute("stretch","1").getDoubleValue();p.pitchSemitones=z->getStringAttribute("pitch","0").getDoubleValue();p.denoiseDb=(float)z->getDoubleAttribute("denoiseDb",0);
   p.noiseStart=z->getStringAttribute("noiseStart","-1").getLargeIntValue();p.noiseLength=z->getStringAttribute("noiseLength","0").getLargeIntValue();p.sourceBpm=z->getStringAttribute("sourceBpm","0").getDoubleValue();
   std::vector<std::pair<juce::int64,juce::String>> v;if(!parsePairs(z->getStringAttribute("warp"),v,maxWarpMarkers))return "Invalid warp markers.";for(auto& m:v)p.warp.push_back({m.first,m.second.getLargeIntValue()});
   for(auto* q:z->getChildIterator()){if(!q->hasTagName("SpectralCut")||(int)p.cuts.size()>=maxSpectralCuts)return "Invalid spectral edit.";
    p.cuts.push_back({q->getStringAttribute("start").getLargeIntValue(),q->getStringAttribute("length").getLargeIntValue(),(float)q->getDoubleAttribute("lowHz"),(float)q->getDoubleAttribute("highHz"),(float)q->getDoubleAttribute("gainDb")});}
   if(p.active()&&c.source==juce::File{})return "Processed clip without its original file.";
   continue;}
  return "Invalid clip edit data.";
 }
 return {};
}
// Track children <Take> and <Comp>; returns true when the element was one of them.
inline bool loadTrackChild(const juce::XmlElement& y,TimelineTrack& t,int version,juce::String& error){
 if(!y.hasTagName("Take")&&!y.hasTagName("Comp"))return false;
 if(version<formatVersion){error="Takes require project format 17.";return true;}
 if(y.hasTagName("Take")){
  const auto path=y.getStringAttribute("path");if(!juce::File::isAbsolutePath(path)||(int)t.takes.size()>=maxTakes){error="Invalid take.";return true;}
  Take k;k.file=juce::File(path);k.start=y.getStringAttribute("start").getLargeIntValue();k.offset=y.getStringAttribute("offset").getLargeIntValue();k.length=y.getStringAttribute("length").getLargeIntValue();k.name=y.getStringAttribute("name");
  if(k.start<0||k.offset<0||k.length<=0||k.start>timelineLimit-k.length){error="Invalid take.";return true;}
  t.takes.push_back(k);return true;
 }
 for(auto& token:juce::StringArray::fromTokens(y.getStringAttribute("data")," ","")){auto parts=juce::StringArray::fromTokens(token,":","");if(parts.size()!=3||(int)t.comp.size()>=maxCompSegments){error="Invalid comp.";return true;}
  t.comp.push_back({parts[0].getIntValue(),parts[1].getLargeIntValue(),parts[2].getLargeIntValue()});}
 return true;
}
inline void loadTrack(const juce::XmlElement& x,TimelineTrack& t){t.autoCrossfade=x.getBoolAttribute("autoCrossfade",false);t.compFade=std::clamp<Frame>(x.getStringAttribute("compFade","480").getLargeIntValue(),0,48000);}
inline juce::String validateTrack(const TimelineTrack& t){
 for(auto& s:t.comp)if(!juce::isPositiveAndBelow(s.take,(int)t.takes.size())||s.end<=s.start||s.start<0)return "Invalid comp.";
 for(auto& c:t.clips)if(c.compTake>=(int)t.takes.size())return "Invalid comp clip.";
 return {};
}
}
