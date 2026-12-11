#pragma once
// Phase 7 (ED-P7-01) non-destructive clip edit data. Everything here is a description of an edit; the
// original audio file is never written. Two kinds of edit exist:
//  - realtime edits, applied by TimelineSource while it renders (clip gain envelope, reverse, fade curves,
//    automatic crossfades): cheap, sample-exact, no extra files;
//  - processed edits (elastic time stretch, independent pitch, warp markers / tempo sync, noise reduction,
//    spectral cuts), rendered by a background job (AudioEditing.h) into a cache file that the clip then
//    plays. The clip keeps the original file in `source` and the parameters, so a project re-creates the
//    render when the cache is missing. No processed edit ever runs in the audio callback.
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "TimelineMusic.h"
namespace pulse {
// Warp marker: a position in the source (48 kHz frames from the start of the source file) and the position
// it plays at in the rendered (stretched) audio. Between markers the stretch is constant; after the last
// marker the clip's `stretch` applies. (0,0) is always the first anchor.
struct WarpMarker{Frame source=0,target=0;bool operator==(const WarpMarker& o)const{return source==o.source&&target==o.target;}};
// Spectral edit: attenuate (or boost) a time/frequency rectangle of the source.
struct SpectralCut{
 Frame start=0,length=0;float lowHz=0.f,highHz=0.f,gainDb=-60.f;
 bool operator==(const SpectralCut& o)const{return start==o.start&&length==o.length&&lowHz==o.lowHz&&highHz==o.highHz&&gainDb==o.gainDb;}
};
inline constexpr double minStretch=.25,maxStretch=4.0,maxPitchSemitones=24.0;
inline constexpr int maxWarpMarkers=8192,maxSpectralCuts=256;
struct ClipProcessing{
 double stretch=1.0;          // rendered length / source length; pitch is kept (elastic audio)
 double pitchSemitones=0.0;   // pitch shift, independent of stretch (formant not preserved)
 std::vector<WarpMarker> warp;
 float denoiseDb=0.f;         // noise reduction depth in dB, 0 = off
 Frame noiseStart=-1,noiseLength=0;   // noise profile region in source frames; -1 = quietest parts, found automatically
 std::vector<SpectralCut> cuts;
 double sourceBpm=0.0;        // tempo of the source material for tempo sync (0 = not set)
 bool active()const{return stretch!=1.0||pitchSemitones!=0.0||!warp.empty()||denoiseDb>0.f||!cuts.empty();}
 bool operator==(const ClipProcessing& o)const{return stretch==o.stretch&&pitchSemitones==o.pitchSemitones&&warp==o.warp&&denoiseDb==o.denoiseDb&&noiseStart==o.noiseStart&&noiseLength==o.noiseLength&&cuts==o.cuts&&sourceBpm==o.sourceBpm;}
 bool operator!=(const ClipProcessing& o)const{return !(*this==o);}
};
inline juce::String processingError(const ClipProcessing& p,Frame sourceLength){
 if(!std::isfinite(p.stretch)||p.stretch<minStretch||p.stretch>maxStretch)return "Stretch must be 25-400 %.";
 if(!std::isfinite(p.pitchSemitones)||std::abs(p.pitchSemitones)>maxPitchSemitones)return "Pitch must be within +/-24 semitones.";
 if(!std::isfinite(p.denoiseDb)||p.denoiseDb<0.f||p.denoiseDb>40.f)return "Noise reduction must be 0-40 dB.";
 if(!std::isfinite(p.sourceBpm)||p.sourceBpm<0||p.sourceBpm>400)return "Invalid source tempo.";
 if(p.noiseStart<-1||p.noiseLength<0||(p.noiseStart>=0&&(p.noiseLength<2048||p.noiseStart+p.noiseLength>sourceLength)))return "Invalid noise profile region.";
 if((int)p.warp.size()>maxWarpMarkers)return "Too many warp markers.";
 Frame s=0,t=0;
 for(auto& m:p.warp){
  if(m.source<=s||m.target<=t||m.source>sourceLength)return "Warp markers must increase.";
  const double slope=(double)(m.target-t)/(double)(m.source-s);if(slope<minStretch||slope>maxStretch)return "Warp segment outside 25-400 %.";
  s=m.source;t=m.target;}
 if((int)p.cuts.size()>maxSpectralCuts)return "Too many spectral edits.";
 for(auto& c:p.cuts)if(c.start<0||c.length<=0||c.start+c.length>sourceLength||!std::isfinite(c.lowHz)||!std::isfinite(c.highHz)||c.lowHz<0||c.highHz<=c.lowHz||c.highHz>24000.f||!std::isfinite(c.gainDb)||c.gainDb<-96.f||c.gainDb>12.f)return "Invalid spectral edit.";
 return {};
}
// Source position (48 kHz frames, fractional) -> rendered position, and its inverse. Piecewise linear.
inline double warpForward(const ClipProcessing& p,double source){
 double s=0,t=0;for(auto& m:p.warp){if(source<=(double)m.source){const double k=(double)(m.target-t)/(double)(m.source-s);return t+(source-s)*k;}s=(double)m.source;t=(double)m.target;}
 return t+(source-s)*p.stretch;
}
inline double warpInverse(const ClipProcessing& p,double target){
 double s=0,t=0;for(auto& m:p.warp){if(target<=(double)m.target){const double k=(double)(m.source-s)/(double)(m.target-t);return s+(target-t)*k;}s=(double)m.source;t=(double)m.target;}
 return s+(target-t)/p.stretch;
}
// Fade curves. Linear is the pre-Phase 7 behaviour (projects keep it); equal power keeps the summed level of
// a crossfade between uncorrelated material constant; S-curve is smooth at both ends.
enum FadeCurve{fadeLinear=0,fadeEqualPower=1,fadeSCurve=2};
inline float fadeShape(int curve,float x){
 x=std::clamp(x,0.f,1.f);
 switch(curve){case fadeEqualPower:return std::sin(x*1.5707963267948966f);case fadeSCurve:return .5f-.5f*std::cos(x*3.141592653589793f);default:return x;}
}
inline constexpr Frame declickFrames=96;   // 2 ms edge fade on tracks with automatic crossfades
// Multi-take recording: every recorded pass (or a file added as a take) is kept on the track as a take.
// The comp lists which take plays in which range; the track's comp clips are generated from it.
struct Take{
 juce::File file;Frame start=0,offset=0,length=0;juce::String name;
 bool operator==(const Take& o)const{return file==o.file&&start==o.start&&offset==o.offset&&length==o.length&&name==o.name;}
};
struct CompSegment{int take=0;Frame start=0,end=0;bool operator==(const CompSegment& o)const{return take==o.take&&start==o.start&&end==o.end;}};
inline constexpr int maxTakes=128,maxCompSegments=4096;
}
