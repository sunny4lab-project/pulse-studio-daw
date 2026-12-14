#pragma once
// Phase 2 (P2-IEM-01): musician monitor (IEM / wedge) mixes.
//
// Optional and off by default: a new project has no monitor mix and no extra output. The operator adds a mix only when a
// performer needs one, gives it a name and an output pair, and sets a send per Main channel.
//
// Latency by design: a monitor mix is fed inside the same audio callback, from a tap that sits before every plug-in insert,
// before Main plug-in delay compensation, and outside the Broadcast mixer. It therefore adds 0 samples to the hardware
// round trip, whatever Main PDC or Broadcast processing (limiter / dynamics look-ahead, Quality mode plug-ins) does.
//   Tap "channel" (default): after the Main channel's trim, polarity, gate, EQ, de-esser, HPF and compressor (all zero
//                            latency, no look-ahead), before the fader. What the FOH engineer shapes, the musician hears.
//   Tap "input":             the raw input after trim and polarity only. Independent of every Main processor.
// Pre-fader by default (a FOH fader or mute move never changes a musician's mix); "post-fader" follows the Main fader,
// mute, solo, DCA and AI gain instead.
//
// Hardware direct monitoring (the interface mixing inputs to outputs without the computer) is a device feature that the
// cross-platform driver APIs used here (ASIO / WASAPI / CoreAudio / ALSA / JACK through JUCE) do not expose in a uniform
// way, so Pulse Studio does not switch it. directMonitoringNote() says so in the latency report; the operator uses the
// interface's own control. No manufacturer-specific code.
//
// Threading: every field the audio thread reads is atomic. Names are message-thread only. Nothing here allocates.
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <juce_core/juce_core.h>

namespace pulse::iem {
inline constexpr int maxMixes=8;                 // fixed bank: adding a mix never allocates or reallocates
enum Tap:int{tapChannel=0,tapInput=1};
inline const char* tapName(int t){return t==tapInput?"Input (trim and polarity only)":"Channel (after channel EQ and dynamics, before inserts)";}

struct Mix {
 std::atomic<bool> exists{false},mute{false},postFader{false};
 std::atomic<int> pair{-1},tap{tapChannel};
 std::atomic<float> gain{1.f};
 std::atomic<float> peakL{0.f},peakR{0.f};
 std::atomic<bool> available{false};             // audio thread: the assigned output exists on the device this block
 juce::String name;                              // message thread
 float applied=0.f;                              // audio thread: ramped master gain
 void clear(){exists=false;mute=false;postFader=false;pair=-1;tap=(int)tapChannel;gain=1.f;peakL=0.f;peakR=0.f;available=false;name.clear();applied=0.f;}
};

// Constant-power pan law for a mono source, linear balance for a stereo source (same laws as the Main strips).
inline void panGains(float pan,bool stereo,float& l,float& r){
 pan=std::clamp(pan,-1.f,1.f);
 if(stereo){l=std::min(1.f,1.f-pan);r=std::min(1.f,1.f+pan);}
 else{l=std::sqrt((1.f-pan)*.5f);r=std::sqrt((1.f+pan)*.5f);}
}
// dest += src * gain, the gain moving linearly from 'from' to 'to' across the block (no zipper noise, no clicks).
inline void addRamped(float* dest,const float* src,int n,float from,float to)noexcept{
 if(!dest||!src||n<=0)return;
 if(from==to){if(to==0.f)return;for(int i=0;i<n;++i)dest[i]+=src[i]*to;return;}
 const float step=(to-from)/(float)n;float g=from;
 for(int i=0;i<n;++i){g+=step;dest[i]+=src[i]*g;}
}
inline juce::String directMonitoringNote(){
 return "Hardware direct monitoring is controlled on the interface (its own mixer or control panel): the driver interface "
        "does not expose it in a uniform way, so Pulse Studio neither switches it nor counts it. It is the lowest-latency "
        "path where the interface offers it; Pulse Studio monitor mixes add 0 samples on top of the driver round trip.";
}
}
