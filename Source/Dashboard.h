#pragma once
#include "AudioEngine.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <psapi.h>
 #ifdef min
  #undef min
 #endif
 #ifdef max
  #undef max
 #endif
#elif JUCE_MAC
 #include <mach/mach.h>
#elif JUCE_LINUX
 #include <fstream>
 #include <unistd.h>
#endif
#include "UI/EnterpriseTheme.h"
class Dashboard : public Component {
 Engine& e;String ram{"--"},project{"Untitled project"},mixMode{"Manual"};std::array<String,B> busNames{};int tick=0;TextButton arrangement{"Open arrangement"},mixer{"Open mixer"};
 juce::Rectangle<int> session,output,bus,markers,diagnostics;
 static uint64 residentBytes(){
#if JUCE_WINDOWS
  PROCESS_MEMORY_COUNTERS m{};m.cb=sizeof(m);
  return K32GetProcessMemoryInfo(GetCurrentProcess(),&m,sizeof(m))?(uint64)m.WorkingSetSize:0;
#elif JUCE_MAC
  mach_task_basic_info_data_t m{};mach_msg_type_number_t n=MACH_TASK_BASIC_INFO_COUNT;
  return task_info(mach_task_self(),MACH_TASK_BASIC_INFO,reinterpret_cast<task_info_t>(&m),&n)==KERN_SUCCESS?(uint64)m.resident_size:0;
#elif JUCE_LINUX
  std::ifstream f("/proc/self/statm");unsigned long total=0,resident=0;
  if(f>>total>>resident){auto page=sysconf(_SC_PAGESIZE);if(page>0)return (uint64)resident*(uint64)page;}return 0;
#else
  return 0;
#endif
 }
 void panel(Graphics& g,juce::Rectangle<int> b,const String& title){g.setColour(PulseTheme::panel);g.fillRoundedRectangle(b.toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(b.toFloat(),5,1);g.drawHorizontalLine(b.getY()+34,(float)b.getX(),(float)b.getRight());g.setFont(PulseTheme::font(13,true));g.setColour(PulseTheme::text);g.drawText(title,b.reduced(10,0).removeFromTop(34),Justification::centredLeft);}
 void kv(Graphics& g,juce::Rectangle<int> b,const String& label,const String& value){g.setColour(PulseTheme::border.withAlpha(.55f));g.drawHorizontalLine(b.getBottom()-1,(float)b.getX(),(float)b.getRight());g.setFont(PulseTheme::font(11));g.setColour(PulseTheme::text);g.drawFittedText(label,b.removeFromLeft(b.getWidth()*42/100),Justification::centredLeft,1);g.setColour(PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::plain));g.drawFittedText(value,b,Justification::centredRight,1);}
 void meter(Graphics& g,juce::Rectangle<int> b,const String& label,float peak){g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::plain));g.setColour(PulseTheme::text);auto value=b.removeFromRight(std::min(76,b.getWidth()/3));g.drawText(String(Decibels::gainToDecibels(peak,-100.f),1)+" dB",value,Justification::centredRight);g.drawFittedText(label,b.removeFromLeft(b.getWidth()*43/100),Justification::centredLeft,1);auto track=b.reduced(5,0).withSizeKeepingCentre(std::max(1,b.getWidth()-10),7).toFloat();g.setColour(PulseTheme::bgPrimary);g.fillRoundedRectangle(track,2);g.setColour(PulseTheme::border);g.drawRoundedRectangle(track,2,1);auto fill=track.reduced(1);fill.setWidth(fill.getWidth()*jlimit(0.f,1.f,(Decibels::gainToDecibels(peak,-60.f)+60.f)/60.f));g.setColour(PulseTheme::cyan);g.fillRect(fill);}
public:
 std::function<void()> onArrangement,onMixer;
 explicit Dashboard(Engine& engine):e(engine){addAndMakeVisible(arrangement);addAndMakeVisible(mixer);arrangement.setColour(TextButton::buttonColourId,PulseTheme::active);arrangement.onClick=[this]{if(onArrangement)onArrangement();};mixer.onClick=[this]{if(onMixer)onMixer();};}
 void setSession(const String& name,const String& mode,const std::array<String,B>& names){project=name;mixMode=mode;busNames=names;}
 void refresh(){if(tick++%15==0){auto bytes=residentBytes();ram=bytes?String((double)bytes/(1024.0*1024.0),1)+" MB":"Unavailable";}repaint();}
 static int contentHeight(int width){return width<540?1090:690;}
 void resized()override{auto r=getLocalBounds().reduced(8);if(getWidth()<540){session=r.removeFromTop(190);r.removeFromTop(8);output=r.removeFromTop(190);r.removeFromTop(8);bus=r.removeFromTop(336);r.removeFromTop(8);markers=r.removeFromTop(160);}else{auto top=r.removeFromTop(190);session=top.removeFromLeft((top.getWidth()-8)/2);top.removeFromLeft(8);output=top;r.removeFromTop(8);auto row=r.removeFromTop(336);bus=row.removeFromLeft((row.getWidth()-8)/2);row.removeFromLeft(8);markers=row;}r.removeFromTop(8);diagnostics=r;auto buttons=session.reduced(10).removeFromBottom(29);arrangement.setBounds(buttons.removeFromLeft(std::min(132,buttons.getWidth()/2)).reduced(1));mixer.setBounds(buttons.removeFromLeft(std::min(95,buttons.getWidth())).reduced(1));}
 void paint(Graphics& g) override {
  g.fillAll(PulseTheme::bgPrimary);auto* d=e.devices.getCurrentAudioDevice();bool ready=d&&d->isPlaying();double rate=ready?d->getCurrentSampleRate():0;int block=ready?d->getCurrentBufferSizeSamples():0;
  panel(g,session,"Session overview");auto a=session.reduced(10).withTrimmedTop(30);kv(g,a.removeFromTop(25),"Project",project);kv(g,a.removeFromTop(25),"Workspace","Dashboard");kv(g,a.removeFromTop(25),"Audio engine",ready?"Connected":"Offline");kv(g,a.removeFromTop(25),"Tempo",String(e.projectBpm.load())+" BPM");
  panel(g,output,"Output & live state");a=output.reduced(10).withTrimmedTop(29);float loud=e.shortLufs.load();g.setFont(Font(Font::getDefaultMonospacedFontName(),22.f,Font::bold));g.setColour(PulseTheme::cyan);g.drawText(ready&&loud>-99?String(loud,1)+" LUFS":"-- LUFS",a.removeFromTop(29),Justification::centredLeft);meter(g,a.removeFromTop(22),"Left",ready?e.masterLeft.load():0.f);meter(g,a.removeFromTop(22),"Right",ready?e.masterRight.load():0.f);kv(g,a.removeFromTop(23),"Live inputs",e.enabled.load()?"On":"Off");kv(g,a.removeFromTop(23),"Mix mode",mixMode);
  panel(g,bus,"Bus overview");a=bus.reduced(10).withTrimmedTop(30);for(int b=0;b<B;++b)meter(g,a.removeFromTop(28),busNames[b].isNotEmpty()?busNames[b]:"Bus "+String(b+1),ready?e.busPeak[b].load():0.f);
  panel(g,markers,"Session markers");a=markers.reduced(10).withTrimmedTop(30);auto hdr=a.removeFromTop(26);g.setColour(PulseTheme::header);g.fillRect(hdr);g.setColour(PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),10.f,Font::plain));g.drawText("Section",hdr.removeFromLeft(hdr.getWidth()/2).reduced(4),Justification::centredLeft);g.drawText("Start",hdr.removeFromLeft(hdr.getWidth()/2),Justification::centredLeft);g.drawText("Bars",hdr,Justification::centredLeft);g.setFont(PulseTheme::font(11));g.drawFittedText("No session markers available. Marker editing is not implemented in the timeline yet.",a.removeFromTop(62).reduced(5),Justification::topLeft,3);
  panel(g,diagnostics,"Engine diagnostics");a=diagnostics.reduced(10).withTrimmedTop(30);auto row=a.removeFromTop(23);kv(g,row.removeFromLeft(row.getWidth()/2),"CPU",ready?String(e.devices.getCpuUsage()*100,1)+"%":"--");kv(g,row,"RAM",ram);row=a.removeFromTop(23);kv(g,row.removeFromLeft(row.getWidth()/2),"Sample rate",rate>0?String(rate/1000,1)+" kHz":"--");kv(g,row,"Buffer",rate>0?String(block*1000.0/rate,2)+" ms":"--");row=a.removeFromTop(23);kv(g,row.removeFromLeft(row.getWidth()/2),"FOH",e.enabled.load()?"Live":"Off");kv(g,row,"Broadcast",e.auxArmed[0].load()?"Armed":"Disarmed");kv(g,a.removeFromTop(23),"Audio device",ready?d->getName():String("Offline"));
 }
};
