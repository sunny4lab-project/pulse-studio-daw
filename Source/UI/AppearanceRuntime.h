#pragma once
// Applies an appearance palette to the running UI without a restart (design/approved-ui/README.md). Visual only:
// it rewrites colour tokens, the look-and-feel colours and colours already set on components, then repaints.
// Message thread only; the audio callback never reads any of this.
#include "EnterpriseTheme.h"
#include "ChromeCache.h"
namespace pulse::look {
// Components keep colours they were given in their constructors (JUCE "jcclr_" properties). The first time a
// colour is retinted its design value is kept beside it, so every later palette maps from the same original.
inline void retint(juce::Component& root){
 const int gen=state().generation;
 std::function<void(juce::Component&)> walk=[&](juce::Component& c){
  auto& props=c.getProperties();
  if((int)props.getWithDefault("pulseLookGen",-1)!=gen){
   juce::Array<juce::Identifier> ids;for(int i=0;i<props.size();++i){const auto n=props.getName(i);if(n.toString().startsWith("jcclr_"))ids.add(n);}
   for(auto& n:ids){const juce::Identifier orig("pulseOrig_"+n.toString());
    if(!props.contains(orig))props.set(orig,props[n]);
    const auto legacy=juce::Colour((juce::uint32)(juce::int64)props[orig]);const int id=n.toString().substring(6).getHexValue32();
    c.setColour(id,remap(legacy));}
   props.set("pulseLookGen",gen);}
  for(auto* child:c.getChildren())walk(*child);};
 walk(root);}
inline std::function<void()>& onChanged(){static std::function<void()> f;return f;}
// Windows on the desktop, plus roots registered here that may not be on the desktop (the main component in capture
// and test modes, which run without a window).
inline std::vector<juce::Component::SafePointer<juce::Component>>& roots(){static std::vector<juce::Component::SafePointer<juce::Component>> r;return r;}
inline void addRoot(juce::Component& c){roots().emplace_back(&c);}
inline void retintAll(){juce::Array<juce::Component*> done;
 for(int i=0;i<juce::Desktop::getInstance().getNumComponents();++i)if(auto* top=juce::Desktop::getInstance().getComponent(i))done.add(top);
 for(auto& r:roots())if(r!=nullptr&&r->getTopLevelComponent()!=nullptr&&!done.contains(r->getTopLevelComponent()))done.add(r->getTopLevelComponent());
 for(auto* top:done){retint(*top);top->sendLookAndFeelChange();top->repaint();}}
inline Palette resolve(int mode,bool systemDark,const Palette& custom){
 if(mode==MidnightMode)return midnight();if(mode==SilverMode)return silver();if(mode==CustomMode)return custom;
 return systemDark?midnight():silver();}
inline void activate(juce::LookAndFeel* laf){
 auto& s=state();s.legacy=false;s.active=resolve(s.mode,s.systemDark,s.custom);s.cache.clear();++s.generation;PulseTheme::refresh();
 if(laf)PulseTheme::apply(*laf);pulse::chrome::cache().clear();
 retintAll();
 if(onChanged())onChanged()();}
inline void setMode(int mode,juce::LookAndFeel* laf){state().mode=juce::jlimit(0,3,mode);activate(laf);}
inline void setCustom(const Palette& p,juce::LookAndFeel* laf){state().custom=p;if(state().mode==CustomMode)activate(laf);}
// Preferences: mode, the editable custom palette and saved custom themes (names and colours only).
inline juce::var savedThemes(){const auto v=juce::JSON::parse(file().loadFileAsString());if(auto* o=v.getDynamicObject())return o->getProperty("themes");return {};}
inline bool save(const juce::Array<Palette>& themes={}){
 auto* o=new juce::DynamicObject();o->setProperty("mode",state().mode);o->setProperty("custom",juce::JSON::parse(toJson(state().custom)));
 juce::Array<juce::var> list;const auto existing=savedThemes();if(themes.isEmpty()&&existing.isArray())for(auto& t:*existing.getArray())list.add(t);for(auto& t:themes)list.add(juce::JSON::parse(toJson(t)));
 o->setProperty("themes",list);auto f=file();return f.getParentDirectory().createDirectory().wasOk()&&f.replaceWithText(juce::JSON::toString(juce::var(o)));}
inline void load(){
 const auto v=juce::JSON::parse(file().loadFileAsString());auto* o=v.getDynamicObject();state().mode=System;state().custom=graphite();
 if(o==nullptr)return;state().mode=juce::jlimit(0,3,(int)o->getProperty("mode"));
 juce::String why;Palette p;if(fromJson(juce::JSON::toString(o->getProperty("custom")),p,why))state().custom=p;}
// Replaces the saved custom themes (rename / delete / import from the Appearance page). Graphite is a built-in preset
// and is never stored in the list.
inline bool saveThemes(const juce::Array<Palette>& themes){
 auto* o=new juce::DynamicObject();o->setProperty("mode",state().mode);o->setProperty("custom",juce::JSON::parse(toJson(state().custom)));
 juce::Array<juce::var> list;for(auto& t:themes)if(t.name!="Graphite")list.add(juce::JSON::parse(toJson(t)));o->setProperty("themes",list);
 auto f=file();return f.getParentDirectory().createDirectory().wasOk()&&f.replaceWithText(juce::JSON::toString(juce::var(o)));}
// Regression modes run with the original design colours; a test that activates a palette restores them with this.
inline void restoreLegacy(juce::LookAndFeel* laf){auto& s=state();s.legacy=true;s.cache.clear();++s.generation;PulseTheme::refresh();if(laf)PulseTheme::apply(*laf);pulse::chrome::cache().clear();
 retintAll();
 if(onChanged())onChanged()();}
juce::Array<Palette> inline themeList(){juce::Array<Palette> r;r.add(graphite());const auto t=savedThemes();if(t.isArray())for(auto& v:*t.getArray()){Palette p;juce::String why;if(fromJson(juce::JSON::toString(v),p,why))r.add(p);}return r;}
}
namespace pulse::look {
// System mode follows the operating system while the app runs (Silver light, Midnight dark).
struct SystemFollower final : juce::DarkModeSettingListener {
 juce::LookAndFeel* laf=nullptr;
 void darkModeSettingChanged()override{auto& s=state();const bool dark=juce::Desktop::getInstance().isDarkModeActive();if(dark==s.systemDark)return;s.systemDark=dark;if(s.mode==System&&!s.legacy)activate(laf);}
};
inline SystemFollower& follower(){static SystemFollower f;return f;}
// App start: saved preferences, or the --appearance <system|midnight|silver|graphite> override used by captures.
// Regression modes (--test-*) keep the original design colours unless --appearance is given, so their results do
// not depend on the user's saved theme.
inline void startup(juce::LookAndFeel* laf,const juce::String& args){
 auto& s=state();s.systemDark=juce::Desktop::getInstance().isDarkModeActive();follower().laf=laf;
 juce::Desktop::getInstance().addDarkModeSettingListener(&follower());
 const auto forced=args.fromFirstOccurrenceOf("--appearance ",false,false).upToFirstOccurrenceOf(" ",false,false).trim().toLowerCase();
 if(forced.isEmpty()&&args.contains("--test-"))return;
 load();
 if(forced=="midnight")s.mode=MidnightMode;else if(forced=="silver")s.mode=SilverMode;else if(forced=="system")s.mode=System;
 else if(forced=="graphite"){s.mode=CustomMode;s.custom=graphite();}
 activate(laf);}
inline void shutdown(){juce::Desktop::getInstance().removeDarkModeSettingListener(&follower());}
}
