#pragma once
#include "../MixerStrip.h"
#include "../UI/EnterpriseTheme.h"
class ChannelInspector : public Component {
 OwnedArray<Strip>& strips;ComboBox selected,page;std::array<Slider,3> knobs;std::array<Label,3> labels;Label heading,hint,eqTitle;juce::Rectangle<int> graph;juce::Path response;std::array<float,pulse::eqBandCount> lastFreq{},lastGain{},lastQ{};bool lastBypass=false;TextButton bypass{"Tone bypass"};bool configuring=false;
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
  bypass.setToggleState(s->c.toneBypass.load(),dontSendNotification);
 }}
 void updateGraph(const pulse::ToneSettings& t){if(t.frequency==lastFreq&&t.gain==lastGain&&t.q==lastQ&&t.bypass==lastBypass&&!response.isEmpty())return;lastFreq=t.frequency;lastGain=t.gain;lastQ=t.q;lastBypass=t.bypass;response.clear();std::array<pulse::PeakFilter,pulse::eqBandCount> filters;for(int i=0;i<pulse::eqBandCount;++i)filters[i].configure(t.frequency[i],t.gain[i],t.q[i],48000);for(int j=0;j<=160;++j){double x=j/160.0,w=6.283185307179586*20.0*std::pow(1000.0,x)/48000.0,db=0;double c=std::cos(w),s=std::sin(w),c2=std::cos(2*w),s2=std::sin(2*w);if(!t.bypass)for(auto& f:filters)if(f.active){double nr=f.b0+f.b1*c+f.b2*c2,ni=-f.b1*s-f.b2*s2,dr=1+f.a1*c+f.a2*c2,di=-f.a1*s-f.a2*s2;db+=10*std::log10(std::max(1e-12,(nr*nr+ni*ni)/std::max(1e-12,dr*dr+di*di)));}float y=(float)(.5-juce::jlimit(-18.0,18.0,db)/36.0);if(j==0)response.startNewSubPath((float)x,y);else response.lineTo((float)x,y);}repaint(graph);}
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
 explicit ChannelInspector(OwnedArray<Strip>& s):strips(s){
  
  for(auto name:{"HPF / Compressor","Gate / De-esser","EQ 1 (low)","EQ 2 (mid)","EQ 3 (high)","EQ 4","EQ 5","EQ 6","EQ 7","EQ 8","Input / Polarity / LPF","Dynamics / Transient","Saturation / Peak ceiling"})page.addItem(name,page.getNumItems()+1);page.setSelectedId(3,dontSendNotification);
  for(auto* c:std::array<Component*,6>{&selected,&page,&heading,&hint,&bypass,&eqTitle})addAndMakeVisible(c);
  heading.setText("CHANNEL INSPECTOR",dontSendNotification);eqTitle.setText("8-BAND PARAMETRIC EQ",dontSendNotification);PulseTheme::style(eqTitle,10,true,PulseTheme::muted);PulseTheme::style(heading,12,true);PulseTheme::style(hint,10,false,PulseTheme::muted);
  bypass.setClickingTogglesState(true);bypass.setColour(TextButton::buttonOnColourId,Colour(0xff967322));bypass.onClick=[this]{if(auto* s=current())s->c.toneBypass=bypass.getToggleState();};
  for(int i=0;i<3;++i){addAndMakeVisible(knobs[i]);addAndMakeVisible(labels[i]);PulseTheme::style(labels[i],11,false,PulseTheme::muted);knobs[i].setSliderStyle(Slider::LinearHorizontal);knobs[i].setTextBoxStyle(Slider::TextBoxRight,false,62,20);knobs[i].onValueChange=[this,i]{change(i);};}
  selected.onChange=[this]{syncValues();};page.onChange=[this]{configure();};configure();
 }
 void selectChannel(int index){refresh();if(index>=0&&index<strips.size()){selected.setSelectedId(index+1,dontSendNotification);syncValues();}}
 void refresh(){if(selected.getNumItems()!=strips.size()){int id=selected.getSelectedId();selected.clear(dontSendNotification);for(int i=0;i<strips.size();++i)selected.addItem(strips[i]->name.getText(),i+1);selected.setSelectedId(strips.isEmpty()?0:jlimit(1,strips.size(),id),dontSendNotification);}selected.setEnabled(!strips.isEmpty());for(auto& k:knobs)k.setEnabled(!strips.isEmpty());bypass.setEnabled(!strips.isEmpty());for(int i=0;i<strips.size();++i){auto n=strips[i]->name.getText();if(selected.getItemText(i)!=n)selected.changeItemText(i+1,n);}syncValues();}
 void paint(Graphics& g) override {g.fillAll(PulseTheme::panel);g.setColour(PulseTheme::border);g.drawVerticalLine(0,0,(float)getHeight());g.setColour(PulseTheme::bgPrimary);g.fillRoundedRectangle(graph.toFloat(),4);g.setColour(PulseTheme::border);g.drawRoundedRectangle(graph.toFloat(),4,1);auto a=graph.reduced(6,6).withTrimmedBottom(12);for(int i=1;i<7;++i)g.drawVerticalLine(a.getX()+a.getWidth()*i/7,(float)a.getY(),(float)a.getBottom());for(int i=1;i<6;++i)g.drawHorizontalLine(a.getY()+a.getHeight()*i/6,(float)a.getX(),(float)a.getRight());if(current()&&!response.isEmpty()){auto t=juce::AffineTransform::scale((float)a.getWidth(),(float)a.getHeight()).translated((float)a.getX(),(float)a.getY());auto filled=response;filled.lineTo(1,1);filled.lineTo(0,1);filled.closeSubPath();g.setColour(PulseTheme::cyan.withAlpha(.10f));g.fillPath(filled,t);g.setColour(PulseTheme::cyan);g.strokePath(response,juce::PathStrokeType(1.5f),t);}g.setFont(9.f);g.setColour(PulseTheme::muted);g.drawText("20 Hz",graph.reduced(5).removeFromBottom(11),juce::Justification::centredLeft);g.drawText("20 kHz",graph.reduced(5).removeFromBottom(11),juce::Justification::centredRight);}
 void resized() override {auto r=getLocalBounds().reduced(6);auto row=r.removeFromTop(24);bypass.setBounds(row.removeFromRight(std::min(105,row.getWidth()/2)).reduced(1));heading.setBounds(row);row=r.removeFromTop(27);selected.setBounds(row.reduced(1));eqTitle.setBounds(r.removeFromTop(23));graph=r.removeFromTop(std::min(174,std::max(80,r.getHeight()/2))).reduced(1);r.removeFromTop(5);page.setBounds(r.removeFromTop(25).reduced(1));for(int i=0;i<3;++i){auto line=r.removeFromTop(25);labels[i].setBounds(line.removeFromLeft(std::min(100,line.getWidth()/2)));knobs[i].setBounds(line);}hint.setBounds(r.removeFromTop(20));}
};
