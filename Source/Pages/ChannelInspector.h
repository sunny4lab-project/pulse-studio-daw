#pragma once
#include "../MixerStrip.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/StripInserts.h"
class ChannelInspector : public Component {
 OwnedArray<Strip>& strips;Engine& engine;double lastSampleRate=0;ComboBox selected,page;std::array<Slider,3> knobs;std::array<Label,3> labels;Label heading,hint,eqTitle,dynamicsTitle,sendsTitle;std::array<Label,7> quickLabels;std::array<Slider,7> quick;juce::Rectangle<int> graph;juce::Path response;std::array<float,pulse::eqBandCount> lastFreq{},lastGain{},lastQ{};bool lastBypass=false;TextButton bypass{"Tone bypass"};bool configuring=false;
 // PH12 unified mixer: individually collapsible sections, so the Inspector only takes the height it needs.
 enum Section{Info,Routing,Eq,Dynamics,Inserts,Sends,Automation,Ai,SectionCount};
 std::array<TextButton,SectionCount> heads;std::array<bool,SectionCount> open{true,true,true,true,false,true,false,false};
 Label channelInfo,routeInfo,autoInfo,aiInfo;TextButton routeButton{"Input, mono / stereo and bus..."},rackButton{"Open insert rack"},autoButton{"Open automation"},aiButton{"AI Mix options..."};pulse::strip::InsertList insertList;
 int contentHeight=570;
 static const char* sectionName(int k){static const char* n[]={"CHANNEL","INPUT & OUTPUT ROUTING","EQ","DYNAMICS","PLUGIN INSERTS","FX SENDS","AUTOMATION","AI PROCESSING"};return n[k];}
 void setOpen(int k,bool o){open[(size_t)k]=o;heads[(size_t)k].setButtonText(String::fromUTF8(o?"\xe2\x96\xbe  ":"\xe2\x96\xb8  ")+sectionName(k));layout(true);if(onLayout)onLayout();repaint();}
 void syncSections(){auto* s=current();
  if(s==nullptr){channelInfo.setText("No channel selected",dontSendNotification);routeInfo.setText({},dontSendNotification);insertList.rack=nullptr;insertList.refresh();aiInfo.setText({},dontSendNotification);return;}
  const String info=s->name.getText()+"\n"+String(s->isInstrument()?"Instrument":"Audio")+" channel, "+(s->isStereo()?"stereo":"mono")+"\nSource: "+pulse::strip::sourceKindText(s->sourceKind());
  if(channelInfo.getText()!=info)channelInfo.setText(info,dontSendNotification);
  const String route=s->routeText();if(routeInfo.getText()!=route)routeInfo.setText(route,dontSendNotification);
  insertList.rack=s->inserts.rack;insertList.refresh();
  const int st=s->c.aiState.load();const String ai=st==0?String("AI Mix off for this channel"):Strip::aiStateText(st)+" | offset "+String(Decibels::gainToDecibels(s->c.aiGain.load(),-60.f),1)+" dB";
  if(aiInfo.getText()!=ai)aiInfo.setText(ai,dontSendNotification);}
 Strip* current() const {int i=selected.getSelectedId()-1;return i>=0&&i<strips.size()?strips[i]:nullptr;}
 int section() const {return page.getSelectedId();}
 void syncValues(){if(auto* s=current()){updateGraph(s->c.toneSettings());
  std::array<float,3> v{};if(section()==1)v={s->c.hp.load(),s->c.threshold.load(),s->c.ratio.load()};
  else if(section()==2)v={s->c.gateThreshold.load(),s->c.deessThreshold.load(),0};
  else if(section()<=10){int b=jlimit(0,pulse::eqBandCount-1,section()-3);v={s->c.eqFreq[b].load(),s->c.eqGain[b].load(),s->c.eqQ[b].load()};}
  else if(section()==11)v={s->c.trimDb.load(),s->c.polarity.load()?1.f:0.f,s->c.lowPass.load()};
  else if(section()==12)v={s->c.compAttack.load(),s->c.compRelease.load(),s->c.attackShape.load()*100};
  else v={s->c.saturation.load()*100,s->c.channelLimit.load()?1.f:0.f,s->c.limitDb.load()};
  for(int i=0;i<3;++i)if(!knobs[i].isMouseButtonDown())knobs[i].setValue(v[i],dontSendNotification);
  bypass.setToggleState(s->c.toneBypass.load(),dontSendNotification);int b=jlimit(0,B-1,s->c.bus.load());std::array<float,7> vals{s->c.eqGain[0].load(),s->c.eqGain[1].load(),s->c.eqGain[2].load(),s->c.threshold.load(),s->c.ratio.load(),engine.sends.reverbSend[b].load()*100,engine.sends.delaySend[b].load()*100};for(int j=0;j<7;++j)if(!quick[j].isMouseButtonDown())quick[j].setValue(vals[j],dontSendNotification);
 }syncSections();}
 void updateGraph(const pulse::ToneSettings& t){double sr=std::max(8000.0,engine.rate.load());if(sr==lastSampleRate&&t.frequency==lastFreq&&t.gain==lastGain&&t.q==lastQ&&t.bypass==lastBypass&&!response.isEmpty())return;lastSampleRate=sr;lastFreq=t.frequency;lastGain=t.gain;lastQ=t.q;lastBypass=t.bypass;response.clear();std::array<pulse::PeakFilter,pulse::eqBandCount> filters;for(int i=0;i<pulse::eqBandCount;++i)filters[i].configure(t.frequency[i],t.gain[i],t.q[i],sr);for(int j=0;j<=160;++j){double x=j/160.0,w=6.283185307179586*std::min(sr*.499,20.0*std::pow(1000.0,x))/sr,db=0;double c=std::cos(w),s=std::sin(w),c2=std::cos(2*w),s2=std::sin(2*w);if(!t.bypass)for(auto& f:filters)if(f.active){double nr=f.b0+f.b1*c+f.b2*c2,ni=-f.b1*s-f.b2*s2,dr=1+f.a1*c+f.a2*c2,di=-f.a1*s-f.a2*s2;db+=10*std::log10(std::max(1e-12,(nr*nr+ni*ni)/std::max(1e-12,dr*dr+di*di)));}float y=(float)(.5-juce::jlimit(-18.0,18.0,db)/36.0);if(j==0)response.startNewSubPath((float)x,y);else response.lineTo((float)x,y);}repaint(graph);}
 void configure(){configuring=true;
  auto set=[&](int i,const String& name,double min,double max,double step,const String& suffix){labels[i].setText(name,dontSendNotification);knobs[i].setRange(min,max,step);knobs[i].setTextValueSuffix(suffix);knobs[i].setSkewFactor(1);knobs[i].setVisible(true);labels[i].setVisible(true);};
  if(section()==1){set(0,"High-pass",0,250,1," Hz");set(1,"Comp threshold",-60,0,.1," dB");set(2,"Comp ratio",1,8,.1,":1");hint.setText("Existing channel compressor and HPF.",dontSendNotification);}
  else if(section()==2){set(0,"Gate threshold",-80,-10,.1," dB");set(1,"De-ess threshold",-80,-6,.1," dB");knobs[2].setVisible(false);labels[2].setVisible(false);hint.setText("-80 dB = off; de-esser targets high band.",dontSendNotification);}
  else if(section()==11){set(0,"Input trim",-24,24,.1," dB");set(1,"Invert polarity",0,1,1,"");set(2,"Low-pass",0,20000,10," Hz");hint.setText("Polarity 1 = inverted; LPF 0 = off.",dontSendNotification);}
  else if(section()==12){set(0,"Comp attack",.1,100,.1," ms");set(1,"Comp release",10,1000,1," ms");set(2,"Transient attack",-80,100,1," %");hint.setText("Adjust compressor timing and transient emphasis.",dontSendNotification);}
  else if(section()==13){set(0,"Saturation",0,100,1," %");set(1,"Peak ceiling on",0,1,1,"");set(2,"Peak ceiling",-18,0,.1," dB");hint.setText("Soft saturation and sample-peak clip ceiling before fader.",dontSendNotification);}
  else {set(0,"Frequency",20,18000,1," Hz");knobs[0].setSkewFactorFromMidPoint(1000);set(1,"EQ gain",-12,12,.1," dB");set(2,"Q",.3,8,.1,"");hint.setText("Parametric bell filter; 0 dB = flat.",dontSendNotification);}
  syncValues();configuring=false;
 }
 void change(int i){if(configuring)return;if(auto* s=current()){float v=(float)knobs[i].getValue();if(section()==1){if(i==0)s->hp.setValue(v,sendNotificationSync);else if(i==1)s->c.threshold=v;else s->ratio.setValue(v,sendNotificationSync);}else if(section()==2){if(i==0)s->c.gateThreshold=v;else if(i==1)s->c.deessThreshold=v;}else if(section()<=10){int b=jlimit(0,pulse::eqBandCount-1,section()-3);if(i==0)s->c.eqFreq[b]=v;else if(i==1)s->c.eqGain[b]=v;else s->c.eqQ[b]=v;}else if(section()==11){if(i==0)s->c.trimDb=v;else if(i==1)s->c.polarity=v>.5f;else s->c.lowPass=v;}else if(section()==12){if(i==0)s->c.compAttack=v;else if(i==1)s->c.compRelease=v;else s->c.attackShape=v/100.f;}else{if(i==0)s->c.saturation=v/100.f;else if(i==1)s->c.channelLimit=v>.5f;else s->c.limitDb=v;}}}
public:
 std::function<void()> onLayout,onAutomation;   // Main: section height changed; open the automation editor
 int preferredHeight()const{return contentHeight;}
 void setSectionOpenForTest(int k,bool o){setOpen(k,o);}
 explicit ChannelInspector(OwnedArray<Strip>& s,Engine& e):strips(s),engine(e){
  for(int k=0;k<SectionCount;++k){auto& h=heads[(size_t)k];addAndMakeVisible(h);h.getProperties().set("pulseFlat",true);h.setColour(TextButton::textColourOffId,PulseTheme::muted);h.onClick=[this,k]{setOpen(k,!open[(size_t)k]);};
   h.setButtonText(String::fromUTF8(open[(size_t)k]?"\xe2\x96\xbe  ":"\xe2\x96\xb8  ")+sectionName(k));h.setTooltip("Show or hide this section");}
  for(auto* l:{&channelInfo,&routeInfo,&autoInfo,&aiInfo}){addAndMakeVisible(l);PulseTheme::style(*l,11,false,PulseTheme::text);l->setJustificationType(Justification::topLeft);}
  autoInfo.setText("Fader, mute and pan automation is written and edited in the Arrangement timeline lanes.",dontSendNotification);PulseTheme::style(autoInfo,10,false,PulseTheme::muted);
  for(auto* b:{&routeButton,&rackButton,&autoButton,&aiButton})addAndMakeVisible(b);
  routeButton.onClick=[this]{if(auto* s=current())s->showRouteMenu();};
  rackButton.onClick=[this]{if(auto* s=current()){if(s->onInsertOpen)s->onInsertOpen(*s,0);else if(s->onFX)s->onFX(*s);}};
  autoButton.onClick=[this]{if(onAutomation)onAutomation();};
  aiButton.onClick=[this]{if(auto* s=current())if(s->onAiMenu)s->onAiMenu(*s);};
  addAndMakeVisible(insertList);insertList.style=1;insertList.open=true;insertList.fixedRows=4;
  insertList.onOpenRack=[this](int k){if(auto* s=current()){if(s->onInsertOpen)s->onInsertOpen(*s,k);else if(s->onFX)s->onFX(*s);}};
  insertList.onBypass=[this](int k){if(auto* s=current())if(s->onInsertBypass)s->onInsertBypass(*s,k);insertList.refresh();};
  insertList.onEditor=[this](int k){if(auto* s=current())if(s->onInsertEditor)s->onInsertEditor(*s,k);};
  insertList.onToggleAll=[](bool){};
  
  for(auto name:{"HPF / Compressor","Gate / De-esser","EQ 1 (low)","EQ 2 (mid)","EQ 3 (high)","EQ 4","EQ 5","EQ 6","EQ 7","EQ 8","Input / Polarity / LPF","Dynamics / Transient","Saturation / Peak ceiling"})page.addItem(name,page.getNumItems()+1);page.setSelectedId(3,dontSendNotification);
  for(auto* c:std::array<Component*,6>{&selected,&page,&heading,&hint,&bypass,&eqTitle})addAndMakeVisible(c);
  heading.setText("CHANNEL INSPECTOR",dontSendNotification);eqTitle.setText("EQ CURVE",dontSendNotification);PulseTheme::style(eqTitle,10,true,PulseTheme::muted);PulseTheme::style(heading,12,true);PulseTheme::style(hint,10,false,PulseTheme::muted);
  bypass.setClickingTogglesState(true);bypass.setColour(TextButton::buttonOnColourId,Colour(0xff967322));bypass.onClick=[this]{if(auto* s=current())s->c.toneBypass=bypass.getToggleState();};
  for(int i=0;i<3;++i){addAndMakeVisible(knobs[i]);addAndMakeVisible(labels[i]);PulseTheme::style(labels[i],11,false,PulseTheme::muted);knobs[i].setSliderStyle(Slider::LinearHorizontal);knobs[i].setTextBoxStyle(Slider::TextBoxRight,false,62,20);knobs[i].onValueChange=[this,i]{change(i);};}
  dynamicsTitle.setText("DYNAMICS",dontSendNotification);sendsTitle.setText("FX SENDS - SELECTED BUS",dontSendNotification);for(auto* l:{&dynamicsTitle,&sendsTitle}){PulseTheme::style(*l,10,true,PulseTheme::muted);addAndMakeVisible(l);}const char* qnames[]={"Low","Mid","High","Threshold","Ratio","Reverb","Delay"};for(int j=0;j<7;++j){addAndMakeVisible(quickLabels[j]);addAndMakeVisible(quick[j]);quickLabels[j].setText(qnames[j],dontSendNotification);PulseTheme::style(quickLabels[j],11);quick[j].setSliderStyle(Slider::LinearHorizontal);quick[j].setRange(j<3?-12:j==3?-60:j==4?1:0,j<3?12:j==3?0:j==4?8:100,.1);quick[j].setTextBoxStyle(Slider::TextBoxRight,false,48,18);quick[j].setTextValueSuffix(j<4?" dB":j==4?":1":"%");quick[j].onValueChange=[this,j]{if(auto* s=current()){float v=(float)quick[j].getValue();if(j<3)s->c.eqGain[j]=v;else if(j==3)s->c.threshold=v;else if(j==4)s->ratio.setValue(v,sendNotificationSync);else{int b=jlimit(0,B-1,s->c.bus.load());if(j==5)engine.sends.reverbSend[b]=v/100;else engine.sends.delaySend[b]=v/100;}syncValues();}};}selected.onChange=[this]{syncValues();};page.onChange=[this]{configure();};configure();
 }
 void selectChannel(int index){refresh();if(index>=0&&index<strips.size()){selected.setSelectedId(index+1,dontSendNotification);syncValues();}}
 void refresh(){if(selected.getNumItems()!=strips.size()){int id=selected.getSelectedId();selected.clear(dontSendNotification);for(int i=0;i<strips.size();++i)selected.addItem(strips[i]->name.getText(),i+1);selected.setSelectedId(strips.isEmpty()?0:jlimit(1,strips.size(),id),dontSendNotification);}selected.setEnabled(!strips.isEmpty());for(auto& k:knobs)k.setEnabled(!strips.isEmpty());bypass.setEnabled(!strips.isEmpty());for(auto& k:quick)k.setEnabled(!strips.isEmpty());for(int i=0;i<strips.size();++i){auto n=strips[i]->name.getText();if(selected.getItemText(i)!=n)selected.changeItemText(i+1,n);}syncValues();}
 void paint(Graphics& g) override {g.fillAll(Colour(0xff202328));g.setColour(Colour(0xff373e46));g.drawVerticalLine(0,0,(float)getHeight());if(graph.isEmpty())return;g.setColour(PulseTheme::bgPrimary);g.fillRoundedRectangle(graph.toFloat(),4);g.setColour(PulseTheme::border);g.drawRoundedRectangle(graph.toFloat(),4,1);auto a=graph.reduced(6,6).withTrimmedBottom(12);for(int i=1;i<7;++i)g.drawVerticalLine(a.getX()+a.getWidth()*i/7,(float)a.getY(),(float)a.getBottom());for(int i=1;i<6;++i)g.drawHorizontalLine(a.getY()+a.getHeight()*i/6,(float)a.getX(),(float)a.getRight());if(current()&&!response.isEmpty()){auto t=juce::AffineTransform::scale((float)a.getWidth(),(float)a.getHeight()).translated((float)a.getX(),(float)a.getY());auto filled=response;filled.lineTo(1,1);filled.lineTo(0,1);filled.closeSubPath();g.setColour(PulseTheme::cyan.withAlpha(.10f));g.fillPath(filled,t);g.setColour(PulseTheme::cyan);g.strokePath(response,juce::PathStrokeType(1.5f),t);}g.setFont(10.f);g.setColour(PulseTheme::muted);g.drawText("20 Hz",graph.reduced(5).removeFromBottom(11),juce::Justification::centredLeft);g.drawText("20 kHz",graph.reduced(5).removeFromBottom(11),juce::Justification::centredRight);}
 void resized() override {layout(true);}
 // Lays out the open sections top to bottom and returns the height they need (the Inspector scrolls if taller).
 int layout(bool apply){
  int y=6;const int w=std::max(1,getWidth()-12),x=6;
  auto place=[&](Component& c,int h,bool show){c.setVisible(show);if(show&&apply)c.setBounds(x,y,w,h);if(show)y+=h;};
  auto row=[&](Component& left,Component& right,int h,int leftW,bool show){left.setVisible(show);right.setVisible(show);if(!show)return;if(apply){left.setBounds(x,y,leftW,h);right.setBounds(x+leftW,y,w-leftW,h);}y+=h;};
  heading.setVisible(true);bypass.setVisible(true);if(apply){heading.setBounds(x,y,w-std::min(105,w/2),24);bypass.setBounds(x+w-std::min(105,w/2),y+1,std::min(105,w/2),22);}y+=24;
  place(selected,27,true);eqTitle.setVisible(false);
  for(int k=0;k<SectionCount;++k){y+=4;place(heads[(size_t)k],20,true);const bool o=open[(size_t)k];
   switch(k){
    case Info:place(channelInfo,46,o);break;
    case Routing:place(routeInfo,18,o);place(routeButton,24,o);break;
    case Eq:{if(o){graph=juce::Rectangle<int>(x,y,w,std::min(130,std::max(65,w/3))).reduced(1);y+=graph.getHeight()+5;}else graph={};
     for(int j=0;j<3;++j)row(quickLabels[j],quick[j],23,std::min(75,w/3),o);place(page,25,o);for(int i=0;i<3;++i)row(labels[i],knobs[i],25,std::min(100,w/2),o);place(hint,20,o);break;}
    case Dynamics:for(int j=3;j<5;++j)row(quickLabels[j],quick[j],23,std::min(75,w/3),o);break;
    case Inserts:place(insertList,insertList.preferredHeight(),o);place(rackButton,24,o);break;
    case Sends:for(int j=5;j<7;++j)row(quickLabels[j],quick[j],23,std::min(75,w/3),o);break;
    case Automation:place(autoInfo,30,o);place(autoButton,24,o);break;
    case Ai:place(aiInfo,18,o);place(aiButton,24,o);break;}}
  dynamicsTitle.setVisible(false);sendsTitle.setVisible(false);
  contentHeight=y+8;return contentHeight;}
};
