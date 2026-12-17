#pragma once
#include "AudioEngine.h"
#include "SessionMarkers.h"
#include "UI/EnterpriseTheme.h"
#include "UI/RepaintGate.h"
#include "UI/ChromeCache.h"
class Dashboard : public Component {
 Engine& e;String project{"Untitled project"},mixMode{"Manual"};std::array<String,B> busNames{};TextButton arrangement{"Open arrangement"},mixer{"Open mixer"},stepAudio{"Open audio devices"},stepInputs{"Create mixer inputs"},stepMixer{"Open mixer"};
 juce::Rectangle<int> session,output,bus,markers,steps;pulse::RepaintGate gate;
 void panel(Graphics& g,juce::Rectangle<int> b,const String& title){if(!PulseTheme::lowGraphics)pulse::chrome::card(g,b,PulseTheme::panel,pulse::look::c(0xff0f1113),35);else{g.setColour(PulseTheme::panel);g.fillRoundedRectangle(b.toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(b.toFloat(),5,1);g.drawHorizontalLine(b.getY()+34,(float)b.getX(),(float)b.getRight());}g.setFont(PulseTheme::font(13,true));g.setColour(PulseTheme::text);g.drawText(title,b.reduced(10,0).removeFromTop(34),Justification::centredLeft);}
 void kv(Graphics& g,juce::Rectangle<int> b,const String& label,const String& value){g.setColour(pulse::look::c(0xff1a2636));g.drawHorizontalLine(b.getBottom()-1,(float)b.getX(),(float)b.getRight());g.setFont(PulseTheme::font(11));g.setColour(PulseTheme::muted);g.drawFittedText(label,b.removeFromLeft(b.getWidth()*42/100),Justification::centredLeft,1);g.setColour(PulseTheme::text);g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::plain));g.drawFittedText(value,b,Justification::centredRight,1);}
 void meter(Graphics& g,juce::Rectangle<int> b,const String& label,float peak){
  g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::plain));g.setColour(PulseTheme::muted);
  auto value=b.removeFromRight(std::min(72,b.getWidth()/3));g.drawText(String(Decibels::gainToDecibels(peak,-100.f),1)+" dB",value,Justification::centredRight);
  auto name=b.removeFromLeft(std::min(104,b.getWidth()/3));g.setColour(PulseTheme::text);g.drawFittedText(label,name,Justification::centredLeft,1);
  auto track=b.reduced(5,0).withSizeKeepingCentre(std::max(1,b.getWidth()-10),7).toFloat();g.setColour(pulse::look::c(0xff070b0f));g.fillRoundedRectangle(track,2);g.setColour(pulse::look::c(0xff1e2d3f));g.drawRoundedRectangle(track,2,1);
  auto fill=track.reduced(1);fill.setWidth(fill.getWidth()*jlimit(0.f,1.f,(Decibels::gainToDecibels(peak,-60.f)+60.f)/60.f));if(fill.getWidth()>0){g.setGradientFill(ColourGradient(pulse::look::c(0xff0da78b),fill.getX(),fill.getY(),PulseTheme::cyan,fill.getRight(),fill.getY(),false));g.fillRect(fill);}
 }
public:
 std::function<void()> onArrangement,onMixer,onOpenAudio;
 std::function<void(double)> onLocate; // jump the transport to a session marker
 explicit Dashboard(Engine& engine):e(engine){setOpaque(true);addAndMakeVisible(arrangement);addAndMakeVisible(mixer);arrangement.setColour(TextButton::buttonColourId,PulseTheme::active);arrangement.onClick=[this]{if(onArrangement)onArrangement();};mixer.onClick=[this]{if(onMixer)onMixer();};
  // Getting started: connect -> create inputs -> mix. Both set-up steps live in Settings > Audio devices.
  for(auto* b:{&stepAudio,&stepInputs,&stepMixer})addAndMakeVisible(b);stepAudio.onClick=[this]{if(onOpenAudio)onOpenAudio();};stepInputs.onClick=stepAudio.onClick;stepMixer.onClick=[this]{if(onMixer)onMixer();};}
 void setSession(const String& name,const String& mode,const std::array<String,B>& names){project=name;mixMode=mode;busNames=names;}
 void refresh(){
  // Lean UI: repaint only when a displayed value changes.
  // Layout and labels repaint the page; live levels repaint only the output card or the bus row that changed.
  auto* d=e.devices.getCurrentAudioDevice();const bool ready=d&&d->isPlaying();pulse::DisplaySignature s;
  s.flag(ready).integer(e.channelCount()).integer((long long)e.markers.revision()).integer((long long)e.tempoRevision).integer(e.markers.sectionAt(e.transport.getCurrentPosition())).num(e.transport.getLengthInSeconds(),.5).text(project).text(mixMode).integer(e.projectBpm.load()).flag(e.enabled.load()).integer(getWidth()).integer(getHeight());
  for(auto& n:busNames)s.text(n);
  if(gate.changed(s)){repaint();outputGate.invalidate();for(auto& g:busGates)g.invalidate();outputGate.changed(outputSignature(ready));for(int b=0;b<B;++b)busGates[(size_t)b].changed(busSignature(ready,b));return;}
  outputGate.repaintIfChanged(*this,outputSignature(ready),output);
  for(int b=0;b<B;++b)busGates[(size_t)b].repaintIfChanged(*this,busSignature(ready,b),busRow(b));
 }
 pulse::DisplaySignature outputSignature(bool ready)const{pulse::DisplaySignature s;s.num(e.shortLufs.load(),.1);if(ready)s.db(e.masterLeft.load()).db(e.masterRight.load());return s;}
 pulse::DisplaySignature busSignature(bool ready,int b)const{pulse::DisplaySignature s;s.db(ready?e.busPeak[b].load():0.f);return s;}
 juce::Rectangle<int> busRow(int b)const{return bus.reduced(10).withTrimmedTop(32).withTrimmedTop(29*b).withHeight(29);}
 pulse::RepaintGate outputGate;std::array<pulse::RepaintGate,B> busGates;
 public:
 static int contentHeight(int width){return width<540?1290:744;}
 void resized()override{
  auto r=getLocalBounds().reduced(2);constexpr int gap=10;
  // Operator-approved (2026-12-10, design/UI_PARITY.md): Getting started is the first card, full width, above every other panel.
  steps=r.removeFromTop(getWidth()<540?150:124);r.removeFromTop(gap);
  if(getWidth()<540){session=r.removeFromTop(220);r.removeFromTop(gap);output=r.removeFromTop(220);r.removeFromTop(gap);bus=r.removeFromTop(350);r.removeFromTop(gap);markers=r.removeFromTop(240);}
  else{auto top=r.removeFromTop(220);session=top.removeFromLeft((top.getWidth()-gap)/2);top.removeFromLeft(gap);output=top;r.removeFromTop(gap);auto row=r.removeFromTop(350);bus=row.removeFromLeft((row.getWidth()-gap)/2);row.removeFromLeft(gap);markers=row;}
  {auto a=steps.reduced(10).withTrimmedTop(34);const int w=a.getWidth()/3;for(auto* b:{&stepAudio,&stepInputs,&stepMixer}){auto c=a.removeFromLeft(w).reduced(6,0);b->setBounds(c.removeFromBottom(30).removeFromLeft(std::min(170,c.getWidth())));}}
  auto buttons=session.reduced(10).removeFromBottom(32);arrangement.setBounds(buttons.removeFromLeft(std::min(132,buttons.getWidth()/2)).reduced(1));mixer.setBounds(buttons.removeFromLeft(std::min(95,buttons.getWidth())).reduced(1));
 }
 static constexpr int markerRowHeight=26;
 juce::Rectangle<int> markerRows()const{return markers.reduced(10).withTrimmedTop(32).withTrimmedTop(29);}
 void mouseUp(const MouseEvent& ev)override{
  if(!markerRows().contains(ev.getPosition())||!onLocate)return;
  const int i=(ev.y-markerRows().getY())/markerRowHeight;if(const auto* m=e.markers.at(i))onLocate(m->seconds);
 }
 void mouseMove(const MouseEvent& ev)override{const auto r=markerRows();const bool over=r.contains(ev.getPosition())&&e.markers.at((ev.y-r.getY())/markerRowHeight)!=nullptr;setMouseCursor(over?MouseCursor::PointingHandCursor:MouseCursor::NormalCursor);}
 void paint(Graphics& g) override {
  g.fillAll(PulseTheme::bgPrimary);auto* d=e.devices.getCurrentAudioDevice();bool ready=d&&d->isPlaying();
  panel(g,session,"Session overview");auto a=session.reduced(10).withTrimmedTop(31);kv(g,a.removeFromTop(27),"Project",project);kv(g,a.removeFromTop(27),"Workspace","Dashboard");kv(g,a.removeFromTop(27),"Audio engine",ready?"Connected":"Offline");kv(g,a.removeFromTop(27),"Tempo",String(e.projectBpm.load())+" BPM");
  panel(g,output,"Output & live state");a=output.reduced(10).withTrimmedTop(32);float loud=e.shortLufs.load();g.setFont(Font(Font::getDefaultMonospacedFontName(),24.f,Font::bold));g.setColour(PulseTheme::cyan);g.drawText(ready&&loud>-99?String(loud,1)+" LUFS":"-- LUFS",a.removeFromTop(38),Justification::centredLeft);meter(g,a.removeFromTop(24),"Left",ready?e.masterLeft.load():0.f);meter(g,a.removeFromTop(24),"Right",ready?e.masterRight.load():0.f);kv(g,a.removeFromTop(27),"Live inputs",e.enabled.load()?"On":"Off");kv(g,a.removeFromTop(27),"Mix mode",mixMode);
  panel(g,bus,"Bus overview");a=bus.reduced(10).withTrimmedTop(32);for(int b=0;b<B;++b)meter(g,a.removeFromTop(29),busNames[b].isNotEmpty()?busNames[b]:"Bus "+String(b+1),ready?e.busPeak[b].load():0.f);
  panel(g,markers,"Session markers");a=markers.reduced(10).withTrimmedTop(32);auto hdr=a.removeFromTop(29);g.setColour(PulseTheme::header);g.fillRect(hdr);g.setColour(PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),10.f,Font::plain));auto section=hdr.removeFromLeft(hdr.getWidth()/2);auto start=hdr.removeFromLeft(hdr.getWidth()*2/3);g.drawText("Section",section.reduced(6,0),Justification::centredLeft);g.drawText("Start",start.reduced(6,0),Justification::centredLeft);g.drawText("Bars",hdr.reduced(6,0),Justification::centredLeft);
  {panel(g,steps,"Getting started");auto sa=steps.reduced(10).withTrimmedTop(34);const int w=sa.getWidth()/3;const int inputs=e.channelCount();
   const bool done[]={ready,inputs>0,false};const char* titles[]={"1  Connect an audio interface","2  Create mixer inputs","3  Mix or arrange"};
   const String notes[]={ready?String("Audio engine connected"):String("Settings > Audio devices: pick backend, input and output, then Connect"),inputs>0?String(inputs)+" input channel"+(inputs==1?"":"s")+" on the mixer":String("Turns the interface's inputs into mixer channels"),"Open the Mixer for live sound or the Arrangement to record and edit"};
   for(int i=0;i<3;++i){auto c=sa.removeFromLeft(w).reduced(6,0);auto top=c.removeFromTop(20);
    if(done[i]){g.setColour(PulseTheme::cyan);g.fillEllipse(top.removeFromLeft(14).toFloat().withSizeKeepingCentre(10.f,10.f));top.removeFromLeft(4);}
    g.setColour(done[i]?PulseTheme::cyan:PulseTheme::text);g.setFont(PulseTheme::font(12.5f,true));g.drawFittedText(titles[i],top,Justification::centredLeft,1);
    g.setColour(pulse::look::c(0xffa3aeb8));g.setFont(PulseTheme::font(11.f));g.drawFittedText(notes[i],c.removeFromTop(32),Justification::topLeft,2);}}
  if(e.markers.empty()){g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(11));g.drawFittedText("No session markers yet. In the Arrangement, press M or double-click the ruler to mark song sections.",a.removeFromTop(45).reduced(6,3),Justification::centredLeft,2);}
  else{const int current=e.markers.sectionAt(e.transport.getCurrentPosition());const double end=e.transport.getLengthInSeconds();const auto tempoMap=e.tempo();
   const int rows=std::max(0,a.getHeight()/markerRowHeight);const int shown=std::min(e.markers.size(),rows-(e.markers.size()>rows?1:0));
   for(int i=0;i<shown;++i){auto row=a.removeFromTop(markerRowHeight);const auto& m=*e.markers.at(i);
    if(i==current){g.setColour(PulseTheme::active);g.fillRect(row);g.setColour(PulseTheme::cyan);g.fillRect(row.withWidth(2));}
    g.setColour(pulse::look::c(0xff1a2636));g.drawHorizontalLine(row.getBottom()-1,(float)row.getX(),(float)row.getRight());
    auto c1=row.removeFromLeft(row.getWidth()/2),c2=row.removeFromLeft(row.getWidth()*2/3);
    g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(11.5f,i==current));g.drawFittedText(m.name,c1.reduced(8,0),Justification::centredLeft,1);
    g.setColour(PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::plain));g.drawText(pulse::barBeatAt(m.seconds,tempoMap),c2.reduced(6,0),Justification::centredLeft);
    const double len=e.markers.sectionLength(i,end);g.drawText(len>0?String(pulse::barsBetween(m.seconds,m.seconds+len,tempoMap),1):String("--"),row.reduced(6,0),Justification::centredLeft);}
   if(shown<e.markers.size()){g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(10.5f));g.drawText("+ "+String(e.markers.size()-shown)+" more in the Arrangement",a.removeFromTop(markerRowHeight).reduced(8,0),Justification::centredLeft);}}
 }
};
