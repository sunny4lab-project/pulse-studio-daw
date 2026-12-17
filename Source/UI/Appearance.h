#pragma once
// Owner-approved appearance modes (design/approved-ui/README.md, "Appearance final decision", 2026-12-17).
// System follows the operating system (Silver when light, Midnight when dark); Silver and Midnight override it;
// Custom is an editable palette with Graphite as a preset. Obsidian is excluded.
// A palette changes visual tokens only: never geometry, DSP, routing or engine state. Message thread only.
#include <juce_gui_basics/juce_gui_basics.h>
#include <unordered_map>
namespace pulse::look {
struct Palette {
 juce::String name;
 juce::Colour background,panel,toolbar,text,icon,muted,accent,border,fader,knob,selection;
 bool customMeter=false;juce::Colour meterLow{0xff3fbf4f},meterMid{0xffe0b43a},meterHigh{0xffe04848};
 bool light()const{return background.getPerceivedBrightness()>.5f;}
};
inline Palette graphite(){Palette p;p.name="Graphite";p.background=juce::Colour(0xff17191e);p.panel=juce::Colour(0xff24262b);p.toolbar=juce::Colour(0xff1d1f24);
 p.text=juce::Colour(0xfff2f3f5);p.icon=juce::Colour(0xffc9cbcf);p.muted=juce::Colour(0xffa6a9ae);p.accent=juce::Colour(0xff4c8ff0);p.border=juce::Colour(0xff2e3136);
 p.fader=juce::Colour(0xffa5a5a7);p.knob=juce::Colour(0xff303135);p.selection=juce::Colour(0xff36383d);return p;}
inline Palette midnight(){Palette p;p.name="Midnight";p.background=juce::Colour(0xff0f1b2e);p.panel=juce::Colour(0xff1a273d);p.toolbar=juce::Colour(0xff131f34);
 p.text=juce::Colour(0xfff2f5fa);p.icon=juce::Colour(0xffc5cfdf);p.muted=juce::Colour(0xff9fb0c8);p.accent=juce::Colour(0xff5b8ff9);p.border=juce::Colour(0xff24344f);
 p.fader=juce::Colour(0xffa0a1a3);p.knob=juce::Colour(0xff2e3f5a);p.selection=juce::Colour(0xff263651);return p;}
inline Palette silver(){Palette p;p.name="Silver";p.background=juce::Colour(0xffd9dde4);p.panel=juce::Colour(0xffe4e7ec);p.toolbar=juce::Colour(0xffedeff3);
 p.text=juce::Colour(0xff1d2026);p.icon=juce::Colour(0xff3a3f47);p.muted=juce::Colour(0xff5c636e);p.accent=juce::Colour(0xff2f6fdb);p.border=juce::Colour(0xffc2c7cf);
 p.fader=juce::Colour(0xff8f9196);p.knob=juce::Colour(0xff58585b);p.selection=juce::Colour(0xffc9ced7);return p;}
enum Mode{System=0,MidnightMode=1,SilverMode=2,CustomMode=3};
inline const char* modeName(int m){return m==MidnightMode?"Midnight":m==SilverMode?"Silver":m==CustomMode?"Custom":"System";}

// WCAG 2.x relative-luminance contrast ratio.
inline float luminance(juce::Colour c){auto ch=[](float v){return v<=.03928f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);};return .2126f*ch(c.getFloatRed())+.7152f*ch(c.getFloatGreen())+.0722f*ch(c.getFloatBlue());}
inline float contrast(juce::Colour a,juce::Colour b){const float x=luminance(a),y=luminance(b);return (std::max(x,y)+.05f)/(std::min(x,y)+.05f);}
// Safe contrast: body text needs 4.5:1 on the background and panels, secondary text and icons 3:1. A colour that
// fails is moved toward black or white until it passes; each correction is reported.
inline juce::StringArray makeReadable(Palette& p){
 juce::StringArray notes;
 auto fix=[&](juce::Colour& c,float need,const char* what){
  const juce::Colour against=contrast(c,p.background)<contrast(c,p.panel)?p.background:p.panel;
  if(contrast(c,p.background)>=need&&contrast(c,p.panel)>=need)return;
  const juce::Colour target=luminance(p.panel)>.18f?juce::Colours::black:juce::Colours::white;juce::Colour v=c;
  for(int i=1;i<=20&&(contrast(v,p.background)<need||contrast(v,p.panel)<need);++i)v=c.interpolatedWith(target,(float)i/20.f);
  c=v;notes.add(juce::String(what)+" adjusted for readable contrast");(void)against;};
 fix(p.text,4.5f,"Text");fix(p.muted,3.f,"Secondary text");fix(p.icon,3.f,"Icons");
 return notes;}

struct State {
 bool legacy=true;   // until the app activates a palette (tests keep the design colours exactly)
 int mode=System;bool systemDark=true;Palette custom=graphite();Palette active=midnight();juce::String customName="Graphite";
 std::unordered_map<juce::uint32,juce::uint32> cache;int generation=0;
};
inline State& state(){static State s;return s;}
inline const Palette& active(){return state().active;}

// Legacy design colours (the dark console the app was drawn with) are mapped into the active palette:
// neutral greys follow the palette's surfaces and text; the former decorative green becomes the neutral accent;
// saturated colours (channel colours, meters, status, record, solo) keep their meaning and hue.
inline juce::Colour remap(juce::Colour legacy){
 auto& s=state();if(s.legacy)return legacy;const auto key=legacy.getARGB();if(auto it=s.cache.find(key);it!=s.cache.end())return juce::Colour(it->second);
 const auto& p=s.active;juce::Colour out=legacy;
 const float h=legacy.getHue(),sat=legacy.getSaturation(),b=legacy.getBrightness();
 const bool legacyGreen=h>.20f&&h<.30f&&sat>.25f&&b>.55f;   // c4f58a family: decorative highlight
 const bool legacyGreenSurface=h>.20f&&h<.36f&&sat>.12f&&b<.30f;   // 2b3828 family: "active" fill
 if(legacyGreen)out=p.accent.withAlpha(legacy.getFloatAlpha());
 else if(legacyGreenSurface)out=p.selection.withAlpha(legacy.getFloatAlpha());
 else if(sat<.22f||b<.16f){
  // Piecewise-linear lightness ramp: legacy grey level -> palette surface / text.
  const float l=(legacy.getFloatRed()+legacy.getFloatGreen()+legacy.getFloatBlue())/3.f;
  struct Stop{float at;juce::Colour c;};
  const juce::Colour deepest=p.light()?p.background.darker(.25f):p.background.darker(.45f);
  const Stop stops[]={{0.f,deepest},{.085f,p.background.darker(p.light()?.08f:.2f)},{.105f,p.background},{.125f,p.toolbar},{.16f,p.panel},{.21f,p.selection},{.30f,p.border.brighter(p.light()?0.f:.25f)},{.55f,p.muted.interpolatedWith(p.border,.35f)},{.65f,p.muted},{.80f,p.icon},{.92f,p.text},{1.f,p.light()?p.text.darker(.3f):juce::Colours::white}};
  out=stops[0].c;for(size_t i=1;i<std::size(stops);++i)if(l<=stops[i].at){const float t=(l-stops[i-1].at)/std::max(1e-4f,stops[i].at-stops[i-1].at);out=stops[i-1].c.interpolatedWith(stops[i].c,juce::jlimit(0.f,1.f,t));break;}
  else out=stops[i].c;
  out=out.withAlpha(legacy.getFloatAlpha());}
 s.cache.emplace(key,out.getARGB());return out;}
inline juce::Colour c(juce::uint32 legacyArgb){return remap(juce::Colour(legacyArgb));}

// Meter segment colours: the optional custom meter palette; clip red and status meaning are preserved.
inline juce::Colour meterColour(float level01,bool clip){const auto& p=active();if(clip)return juce::Colour(0xffe04848);
 // -60..0 dBFS scale: green to about -12, yellow to -5, amber to -2, red above (approved meter).
 if(!p.customMeter)return level01>.965f?juce::Colour(0xffe04848):level01>.915f?juce::Colour(0xffefa53a):level01>.80f?juce::Colour(0xffd6cf3c):juce::Colour(0xff5bbd4c);
 return level01>.965f?p.meterHigh:level01>.80f?p.meterMid:p.meterLow;}

// Theme files: JSON with known colour keys only (#RRGGBB). Anything else is ignored; nothing is executed.
inline const juce::StringArray& keys(){static const juce::StringArray k{"background","panels","toolbar","text","icons","accent","borders","fader","knob","selection","meterLow","meterMid","meterHigh"};return k;}
inline juce::Colour* field(Palette& p,const juce::String& k){
 if(k=="background")return &p.background;if(k=="panels")return &p.panel;if(k=="toolbar")return &p.toolbar;if(k=="text")return &p.text;if(k=="icons")return &p.icon;
 if(k=="accent")return &p.accent;if(k=="borders")return &p.border;if(k=="fader")return &p.fader;if(k=="knob")return &p.knob;if(k=="selection")return &p.selection;
 if(k=="meterLow")return &p.meterLow;if(k=="meterMid")return &p.meterMid;if(k=="meterHigh")return &p.meterHigh;return nullptr;}
inline juce::String hex(juce::Colour c){return "#"+c.toDisplayString(false);}
inline bool parseHex(const juce::String& t,juce::Colour& out){auto s=t.trim();if(!s.startsWithChar('#')||s.length()!=7||!s.substring(1).containsOnly("0123456789abcdefABCDEF"))return false;out=juce::Colour((juce::uint32)(0xff000000u|(juce::uint32)s.substring(1).getHexValue32()));return true;}
inline juce::String toJson(const Palette& p){auto* o=new juce::DynamicObject();o->setProperty("format","pulse-studio-theme-1");o->setProperty("name",p.name);
 Palette q=p;for(auto& k:keys())if(auto* f=field(q,k))o->setProperty(k,hex(*f));o->setProperty("customMeter",p.customMeter);return juce::JSON::toString(juce::var(o),false);}
// Validated import: returns false (and why) for anything that is not a Pulse Studio theme.
inline bool fromJson(const juce::String& text,Palette& out,juce::String& why){
 if(text.length()>65536){why="Theme file is too large";return false;}
 const auto v=juce::JSON::parse(text);auto* o=v.getDynamicObject();if(o==nullptr){why="Not a theme file";return false;}
 if(o->getProperty("format").toString()!="pulse-studio-theme-1"){why="Unknown theme format";return false;}
 Palette p=graphite();p.name=o->getProperty("name").toString().substring(0,48).trim();if(p.name.isEmpty())p.name="Custom";
 for(auto& k:keys()){const auto t=o->getProperty(k).toString();if(t.isEmpty())continue;juce::Colour c;if(!parseHex(t,c)){why="Invalid colour for "+k;return false;}*field(p,k)=c;}
 p.customMeter=(bool)o->getProperty("customMeter");makeReadable(p);out=p;return true;}

inline juce::File settingsFile(){return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Pulse Studio").getChildFile("appearance.json");}
inline juce::File& fileOverride(){static juce::File f;return f;}   // tests: a temporary file
inline juce::File file(){return fileOverride()==juce::File()?settingsFile():fileOverride();}
}
