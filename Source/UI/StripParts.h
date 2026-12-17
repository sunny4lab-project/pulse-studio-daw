#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Appearance.h"
// Shared behaviour for every channel, bus, master and arrangement strip.
namespace pulse::strip {
// Fader readout without the " dB" suffix so it fits narrow strips ("-12.0", "+3.5", "-inf").
// Typing a value still works; any " dB" the operator types is ignored.
inline void styleFader(juce::Slider& s){
 s.getProperties().set("pulseCompactFader",true);s.setTextValueSuffix({});
 auto* p=&s;
 s.textFromValueFunction=[p](double v){if(v<=p->getMinimum()+.005)return juce::String("-inf");const auto t=juce::String(v,1);return v>=.05?"+"+t:t;};
 s.valueFromTextFunction=[p](const juce::String& t){if(t.trim().startsWithIgnoreCase("-inf"))return p->getMinimum();return t.retainCharacters("+-0123456789.").getDoubleValue();};
 s.setTooltip("Fader level in dB. Double-click to reset; click the readout to type a value.");
 s.updateText();
}
inline constexpr int readoutHeight=18;
// PH12 unified mixer (owner spec 2026-12-12): one strip geometry for the Main and Broadcast mixers and every channel
// type (audio, instrument, bus, AUX, FX return). Widths are the bank pitch including the gap between strips.
inline constexpr int pitchCompact=84,pitchStandard=118,pitchExpanded=140,gap=4;   // approved UI: Standard 118 px pitch (114 px strip) as in design/approved-ui/main-mixer.png
inline int pitchFor(int mode){return mode==2?pitchExpanded:mode==1?pitchStandard:pitchCompact;}
inline const char* widthName(int mode){return mode==2?"Expanded":mode==1?"Standard":"Compact";}
// Header block, top to bottom: colour bar, name, source line, insert block; then pan; buttons at the bottom.
inline constexpr int topPad=4,nameHeight=19,sourceHeight=13,panHeight=32,panTextHeight=13,buttonHeight=21,meterColumn=18;
inline constexpr int insertRows=2;   // fixed insert block (header + rows when open), the same on every strip
// Meter beside the fader, identical on every strip: same offset from the fader top and the same length.
inline juce::Rectangle<int> meterFor(juce::Rectangle<int> fader,int stripWidth){return {stripWidth-19,fader.getY()+10,15,std::max(1,fader.getHeight()-37)};}
// Source kinds for the source chip: physical input, instrument (virtual), internal (bus / Main processed), none.
enum class SourceKind{None,Physical,Instrument,Internal,Virtual};
inline const char* sourceKindTag(SourceKind k){switch(k){case SourceKind::Physical:return "HW";case SourceKind::Instrument:return "INST";case SourceKind::Internal:return "INT";case SourceKind::Virtual:return "VIRT";default:return "--";}}
inline juce::Colour sourceKindColour(SourceKind k){switch(k){case SourceKind::Physical:return pulse::look::c(0xff8fb3cf);case SourceKind::Instrument:return pulse::look::c(0xffb59cf0);case SourceKind::Internal:return pulse::look::c(0xffd9c27a);case SourceKind::Virtual:return pulse::look::c(0xff7fd3c0);default:return pulse::look::c(0xff6b7580);}}
inline const char* sourceKindText(SourceKind k){switch(k){case SourceKind::Physical:return "physical input";case SourceKind::Instrument:return "instrument (virtual input)";case SourceKind::Internal:return "internal source";case SourceKind::Virtual:return "virtual source";default:return "no source";}}
// Mono / stereo chip text.
inline const char* channelModeTag(bool stereo){return stereo?"ST":"MO";}
// Chip: rounded outline with a short tag, used for the source kind and mono / stereo on every strip.
inline void paintChip(juce::Graphics& g,juce::Rectangle<float> r,const juce::String& tag,juce::Colour tone){
 g.setColour(pulse::look::c(0xff15181c));g.fillRoundedRectangle(r,2.f);g.setColour(tone.withAlpha(.85f));g.drawRoundedRectangle(r.reduced(.5f),2.f,.8f);
 g.setFont(juce::Font(juce::FontOptions(7.5f,juce::Font::bold)));g.drawText(tag,r,juce::Justification::centred,false);}
}
namespace pulse::strip {
// Approved UI strip geometry (design/approved-ui/main-mixer.png, 114 px strip at the 1672 x 941 design). One layout for
// every Main and Broadcast channel, bus and master strip, so faders, meters and readouts line up across both mixers.
struct Approved {juce::Rectangle<int> name,bar,io,inserts,sends,detail,pan,panLabels,fader,meter,readout,buttons;};
inline int approvedKnob(int width){return juce::jlimit(28,40,width/3);}
inline int approvedPanBlock(int width){return approvedKnob(width)+24;}   // knob + L/R labels + gap
inline bool isWide(juce::Rectangle<int> b){return b.getWidth()>=150&&b.getHeight()<340;}
// Approved compact strip (design/approved-ui/main-mixer.png at 1672 x 941): 483 px from the name to below the buttons,
// with about 225 px of fader travel. Optional sections (Input / Output, Inserts, Sends, detail) add their own height above
// the pan control, so the bank grows upward into the free workspace instead of stretching the fader with the window.
inline constexpr int approvedCompactHeight=483;
inline int approvedStripHeight(bool io,int insertsHeight,bool sends,int detailHeight=0){return approvedCompactHeight+(io?22:0)+(insertsHeight>0?insertsHeight+4:0)+(sends?24:0)+detailHeight;}
// Design font sizes are CSS pixels (em); a JUCE font height is ascent + descent, about 1.2 em for the UI face.
inline float designFont(float px){return px*1.2f;}
// Approved strip typography, measured on design/approved-ui/main-mixer.png: names 17 px, readouts 15.5 px, pan L / R 13 px.
inline juce::Font nameFont(){return juce::Font(juce::FontOptions(designFont(17.f)));}
inline juce::Font readoutFont(){return juce::Font(juce::FontOptions(designFont(15.5f)));}
inline juce::Font panLabelFont(){return juce::Font(juce::FontOptions(designFont(12.5f)));}
inline Approved approvedLayout(juce::Rectangle<int> bounds,bool io,int insertsHeight,bool sends,bool faders,bool meters,int detailHeight=0,bool hasPan=true){
 Approved a;const int w=bounds.getWidth();const bool tall=bounds.getHeight()>=420;auto r=bounds.reduced(7,0);r.removeFromTop(tall?12:10);a.name=r.removeFromTop(24);r.removeFromTop(tall?11:4);
 a.bar=juce::Rectangle<int>(bounds.getX()+8,r.getY(),w-16,4);r.removeFromTop(tall?25:12);
 if(io){a.io=r.removeFromTop(18);r.removeFromTop(4);}
 if(insertsHeight>0){a.inserts=r.removeFromTop(insertsHeight);r.removeFromTop(4);}
 if(detailHeight>0)a.detail=r.removeFromTop(detailHeight);
 if(sends){a.sends=r.removeFromTop(22).reduced(0,1);r.removeFromTop(2);}
 if(isWide(bounds)){// wide, short strip (approved Arrangement mixer, design/approved-ui/arrangement.png): knob | fader | meter
  auto bottom=r.removeFromBottom(36).withTrimmedBottom(8);a.buttons=bottom.removeFromRight(std::min(86,bottom.getWidth()/2)).withTrimmedRight(3);a.readout=bottom;r.removeFromBottom(6);
  const int x0=bounds.getX(),knob=34;
  if(hasPan){a.pan=juce::Rectangle<int>(x0+w*23/100-(knob+4)/2,r.getY()+2,knob+4,knob);a.panLabels=juce::Rectangle<int>(a.pan.getX()-8,a.pan.getBottom()+2,knob+20,16);}
  if(faders)a.fader=juce::Rectangle<int>(x0+w*60/100-22,r.getY(),44,r.getHeight());
  if(meters)a.meter=juce::Rectangle<int>(x0+w*85/100-10,r.getY(),21,r.getHeight());
  return a;}
 const int knob=approvedKnob(w);auto panRow=r.removeFromTop(knob);a.panLabels=r.removeFromTop(16).reduced(w>100?13:6,0);r.removeFromTop(tall?17:8);
 if(hasPan)a.pan=panRow.withSizeKeepingCentre(knob+4,knob);else a.panLabels={};
 if(tall){a.buttons=r.removeFromBottom(45).withTrimmedBottom(17);a.readout=r.removeFromBottom(42).withTrimmedBottom(16);}   // approved compact strip: readout 409, buttons 452 px below the strip top
 else{a.buttons=r.removeFromBottom(38).withTrimmedBottom(10);a.readout=r.removeFromBottom(30).withTrimmedBottom(6);}
 const int meterW=w>=100?21:15;auto meterCol=r.withTrimmedLeft(r.getWidth()-meterW-(w>=100?6:2)).withWidth(meterW);
 if(faders)a.fader=r.withTrimmedRight(meterW+(w>=100?10:4)).withBottom(a.readout.getY()-(tall?14:8));
 if(meters){a.meter=tall?meterCol.withBottom(a.readout.getY()-26).withTrimmedTop(6):meterCol.withBottom(a.readout.getY()-8).withTrimmedTop(4);if(!faders)a.meter=a.meter.withX(bounds.getX()+w/2-meterW/2);}
 return a;}
// Square M / S / R (or M / S / L, M / More) buttons centred in the button row.
inline void placeApprovedButtons(juce::Rectangle<int> row,std::initializer_list<juce::Component*> buttons){
 const int n=(int)buttons.size();if(n<=0)return;const int bw=juce::jlimit(20,26,(row.getWidth()-8)/3),gap=juce::jlimit(2,6,(row.getWidth()-3*bw)/2);
 auto r=row.withSizeKeepingCentre(n*bw+(n-1)*gap,std::min(bw,row.getHeight()));for(auto* b:buttons){if(b)b->setBounds(r.removeFromLeft(bw));r.removeFromLeft(gap);}}
inline juce::String approvedDb(double v,double minimum){if(v<=minimum+.005)return "-inf dB";return (v>=.05?"+":"")+juce::String(v,1)+" dB";}
}
namespace pulse::strip {
// Approved UI reflow (owner amendment: the bank fills instead of leaving unusable space, and every strip of the
// approved Broadcast image fits beside its master): Standard and Expanded strips narrow down to the Compact pitch so
// that `count` strips plus a master of (pitch - gap + masterExtra) and a masterGap fit in `available`; below that the
// bank scrolls. Compact strips keep their pitch.
constexpr int masterExtra=16,masterGap=28;
inline int fitPitch(int mode,int count,int available,bool withMaster=true){
 const int p=pitchFor(mode);if(mode==0||count<=0)return p;
 const int extra=withMaster?masterExtra+masterGap-gap:0,slots=count+(withMaster?1:0);
 if(slots*p+extra<=available)return p;return std::max(pitchFor(0),(available-extra)/slots);}
}
