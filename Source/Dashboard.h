#pragma once
#include "AudioEngine.h"
#include "UI/EnterpriseTheme.h"
class Dashboard : public Component {
 Engine& e;String project{"Untitled project"},mixMode{"Manual"};std::array<String,B> busNames{};TextButton arrangement{"Open arrangement"},mixer{"Open mixer"};
 juce::Rectangle<int> session,output,bus,markers;
 void panel(Graphics& g,juce::Rectangle<int> b,const String& title){g.setColour(PulseTheme::panel);g.fillRoundedRectangle(b.toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(b.toFloat(),5,1);g.drawHorizontalLine(b.getY()+34,(float)b.getX(),(float)b.getRight());g.setFont(PulseTheme::font(13,true));g.setColour(PulseTheme::text);g.drawText(title,b.reduced(10,0).removeFromTop(34),Justification::centredLeft);}
 void kv(Graphics& g,juce::Rectangle<int> b,const String& label,const String& value){g.setColour(juce::Colour(0xff1a2636));g.drawHorizontalLine(b.getBottom()-1,(float)b.getX(),(float)b.getRight());g.setFont(PulseTheme::font(11));g.setColour(PulseTheme::muted);g.drawFittedText(label,b.removeFromLeft(b.getWidth()*42/100),Justification::centredLeft,1);g.setColour(PulseTheme::text);g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::plain));g.drawFittedText(value,b,Justification::centredRight,1);}
 void meter(Graphics& g,juce::Rectangle<int> b,const String& label,float peak){
  g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::plain));g.setColour(PulseTheme::muted);
  auto value=b.removeFromRight(std::min(72,b.getWidth()/3));g.drawText(String(Decibels::gainToDecibels(peak,-100.f),1)+" dB",value,Justification::centredRight);
  auto name=b.removeFromLeft(std::min(104,b.getWidth()/3));g.setColour(PulseTheme::text);g.drawFittedText(label,name,Justification::centredLeft,1);
  auto track=b.reduced(5,0).withSizeKeepingCentre(std::max(1,b.getWidth()-10),7).toFloat();g.setColour(juce::Colour(0xff070b0f));g.fillRoundedRectangle(track,2);g.setColour(juce::Colour(0xff1e2d3f));g.drawRoundedRectangle(track,2,1);
  auto fill=track.reduced(1);fill.setWidth(fill.getWidth()*jlimit(0.f,1.f,(Decibels::gainToDecibels(peak,-60.f)+60.f)/60.f));if(fill.getWidth()>0){g.setGradientFill(ColourGradient(juce::Colour(0xff0da78b),fill.getX(),fill.getY(),PulseTheme::cyan,fill.getRight(),fill.getY(),false));g.fillRect(fill);}
 }
public:
 std::function<void()> onArrangement,onMixer;
 explicit Dashboard(Engine& engine):e(engine){addAndMakeVisible(arrangement);addAndMakeVisible(mixer);arrangement.setColour(TextButton::buttonColourId,PulseTheme::active);arrangement.onClick=[this]{if(onArrangement)onArrangement();};mixer.onClick=[this]{if(onMixer)onMixer();};}
 void setSession(const String& name,const String& mode,const std::array<String,B>& names){project=name;mixMode=mode;busNames=names;}
 void refresh(){repaint();}
 static int contentHeight(int width){return width<540?1130:610;}
 void resized()override{
  auto r=getLocalBounds().reduced(2);constexpr int gap=10;
  if(getWidth()<540){session=r.removeFromTop(220);r.removeFromTop(gap);output=r.removeFromTop(220);r.removeFromTop(gap);bus=r.removeFromTop(350);r.removeFromTop(gap);markers=r.removeFromTop(240);}
  else{auto top=r.removeFromTop(220);session=top.removeFromLeft((top.getWidth()-gap)/2);top.removeFromLeft(gap);output=top;r.removeFromTop(gap);auto row=r.removeFromTop(350);bus=row.removeFromLeft((row.getWidth()-gap)/2);row.removeFromLeft(gap);markers=row;}
  auto buttons=session.reduced(10).removeFromBottom(32);arrangement.setBounds(buttons.removeFromLeft(std::min(132,buttons.getWidth()/2)).reduced(1));mixer.setBounds(buttons.removeFromLeft(std::min(95,buttons.getWidth())).reduced(1));
 }
 void paint(Graphics& g) override {
  g.fillAll(PulseTheme::bgPrimary);auto* d=e.devices.getCurrentAudioDevice();bool ready=d&&d->isPlaying();
  panel(g,session,"Session overview");auto a=session.reduced(10).withTrimmedTop(31);kv(g,a.removeFromTop(27),"Project",project);kv(g,a.removeFromTop(27),"Workspace","Dashboard");kv(g,a.removeFromTop(27),"Audio engine",ready?"Connected":"Offline");kv(g,a.removeFromTop(27),"Tempo",String(e.projectBpm.load())+" BPM");
  panel(g,output,"Output & live state");a=output.reduced(10).withTrimmedTop(32);float loud=e.shortLufs.load();g.setFont(Font(Font::getDefaultMonospacedFontName(),24.f,Font::bold));g.setColour(PulseTheme::cyan);g.drawText(ready&&loud>-99?String(loud,1)+" LUFS":"-- LUFS",a.removeFromTop(38),Justification::centredLeft);meter(g,a.removeFromTop(24),"Left",ready?e.masterLeft.load():0.f);meter(g,a.removeFromTop(24),"Right",ready?e.masterRight.load():0.f);kv(g,a.removeFromTop(27),"Live inputs",e.enabled.load()?"On":"Off");kv(g,a.removeFromTop(27),"Mix mode",mixMode);
  panel(g,bus,"Bus overview");a=bus.reduced(10).withTrimmedTop(32);for(int b=0;b<B;++b)meter(g,a.removeFromTop(29),busNames[b].isNotEmpty()?busNames[b]:"Bus "+String(b+1),ready?e.busPeak[b].load():0.f);
  panel(g,markers,"Session markers");a=markers.reduced(10).withTrimmedTop(32);auto hdr=a.removeFromTop(29);g.setColour(PulseTheme::header);g.fillRect(hdr);g.setColour(PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),10.f,Font::plain));auto section=hdr.removeFromLeft(hdr.getWidth()/2);auto start=hdr.removeFromLeft(hdr.getWidth()*2/3);g.drawText("Section",section.reduced(6,0),Justification::centredLeft);g.drawText("Start",start.reduced(6,0),Justification::centredLeft);g.drawText("Bars",hdr.reduced(6,0),Justification::centredLeft);
  g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(11));g.drawFittedText("No session markers yet. Song sections can be added when the arrangement marker editor is available.",a.removeFromTop(45).reduced(6,3),Justification::centredLeft,2);
 }
};
