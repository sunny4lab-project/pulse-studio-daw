#pragma once
#include "../AudioEngine.h"
#include "../UI/WorkspaceCards.h"

// Read-only engine telemetry. Offline devices never display invented activity.
class AnalyticsPage : public juce::Component {
 Engine& e;
 std::array<float,120> cpuHistory{};
 int next=0,count=0,ticks=0;
 juce::Rectangle<int> performancePanel,audioPanel,busPanel;
 static juce::String db(float peak){return juce::String(juce::Decibels::gainToDecibels(peak,-100.f),1)+" dBFS";}
 bool connected()const{auto* d=e.devices.getCurrentAudioDevice();return d&&d->isPlaying();}
 void drawHistory(juce::Graphics& g,juce::Rectangle<int> area){
  if(area.isEmpty())return;
  g.setColour(PulseTheme::bgPrimary);g.fillRect(area);
  for(int i=0;i<=4;++i){int y=area.getY()+area.getHeight()*i/4;g.setColour(PulseTheme::border);g.drawHorizontalLine(y,(float)area.getX(),(float)area.getRight());}
  juce::Path line;bool begun=false;
  for(int i=0;i<count;++i){
   float sample=cpuHistory[(next-count+i+120)%120];if(sample<0){begun=false;continue;}
   float x=area.getX()+area.getWidth()*(120-count+i)/119.f;
   float y=area.getBottom()-area.getHeight()*juce::jlimit(0.f,1.f,sample/100.f);
   if(!begun)line.startNewSubPath(x,y);else line.lineTo(x,y);begun=true;
  }
  g.setColour(PulseTheme::cyan);g.strokePath(line,juce::PathStrokeType(1.7f));
  if(!connected()||count==0){g.setFont(PulseTheme::font(11));g.setColour(PulseTheme::muted);g.drawFittedText("Waiting for an active audio device",area.reduced(10),juce::Justification::centred,1);}
 }
public:
 std::function<juce::String(int)> busName;
 explicit AnalyticsPage(Engine& engine):e(engine){}
 void refresh(){
  if(ticks++%15!=0)return;
  cpuHistory[next]=connected()?(float)e.devices.getCpuUsage()*100.f:-1.f;
  next=(next+1)%(int)cpuHistory.size();count=std::min((int)cpuHistory.size(),count+1);repaint();
 }
 void resized()override{
  auto r=getLocalBounds().reduced(4);const int gap=6;
  const int topHeight=std::min(330,std::max(225,r.getHeight()*49/100));
  auto top=r.removeFromTop(std::min(topHeight,r.getHeight()));
  performancePanel=top.removeFromLeft((top.getWidth()-gap)/2);top.removeFromLeft(gap);audioPanel=top;
  r.removeFromTop(std::min(gap,r.getHeight()));busPanel=r;
 }
 void paint(juce::Graphics& g)override{
  g.fillAll(PulseTheme::bgPrimary);
  pulseui::card(g,performancePanel,"Performance telemetry");
  pulseui::card(g,audioPanel,"Audio metrics");
  pulseui::card(g,busPanel,"Bus meter overview");
  const bool active=connected();
  auto p=performancePanel.reduced(9).withTrimmedTop(33);
  pulseui::kv(g,p.removeFromTop(24),"Audio CPU",active?juce::String(e.devices.getCpuUsage()*100.f,1)+"%":"Offline");
  pulseui::kv(g,p.removeFromTop(24),"Worst callback load",active?juce::String(e.callbackDeadline.peakPermille.load()/10.f,1)+"%":"--");
  pulseui::kv(g,p.removeFromTop(24),"Deadline misses",juce::String(e.callbackDeadline.missedDeadlines.load()));
  pulseui::kv(g,p.removeFromTop(24),"Recording write errors",juce::String(e.missedWrites.load()));
  pulseui::kv(g,p.removeFromTop(24),"Resident memory","Not tracked");
  auto graph=p.reduced(3,6);if(graph.getHeight()>35)drawHistory(g,graph);
  auto a=audioPanel.reduced(9).withTrimmedTop(33);
  pulseui::kv(g,a.removeFromTop(26),"Peak",active?db(e.peak.load()):"-- dBFS");
  pulseui::kv(g,a.removeFromTop(26),"Short-term loudness",active&&e.shortLufs.load()>-99?juce::String(e.shortLufs.load(),1)+" LUFS":"-- LUFS");
  pulseui::kv(g,a.removeFromTop(26),"Integrated loudness",active&&e.integratedLufs.load()>-99?juce::String(e.integratedLufs.load(),1)+" LUFS":"-- LUFS");
  pulseui::kv(g,a.removeFromTop(26),"True peak estimate",active?db(e.estimatedTruePeak.load()):"-- dBTP");
  auto* dev=e.devices.getCurrentAudioDevice();
  pulseui::kv(g,a.removeFromTop(26),"Active hardware",active?dev->getName():"None connected");
  pulseui::kv(g,a.removeFromTop(26),"Sample rate",active?juce::String(dev->getCurrentSampleRate(),0)+" Hz":"--");
  auto b=busPanel.reduced(9).withTrimmedTop(35);
  const int rowHeight=std::min(31,std::max(12,b.getHeight()/B));
  for(int i=0;i<B&&b.getHeight()>=rowHeight;++i){
   auto row=b.removeFromTop(rowHeight);
   const auto name=busName?busName(i):juce::String("Bus ")+juce::String(i+1);
   g.setFont(PulseTheme::font(11));g.setColour(PulseTheme::text);
   g.drawFittedText(name,row.removeFromLeft(std::min(110,row.getWidth()/4)).reduced(2),juce::Justification::centredLeft,1);
   auto value=row.removeFromRight(std::min(84,row.getWidth()/3));
   g.setColour(PulseTheme::muted);g.drawFittedText(active?db(e.busPeak[i].load()):"-- dBFS",value.reduced(2),juce::Justification::centredRight,1);
   pulseui::meter(g,row.reduced(4,std::max(1,rowHeight/3)),active?e.busPeak[i].load():0.f);
  }
 }
};
