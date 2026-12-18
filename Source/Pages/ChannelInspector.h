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
 }syncSections();syncApproved();}
 void updateGraph(const pulse::ToneSettings& t){double sr=std::max(8000.0,engine.rate.load());if(sr==lastSampleRate&&t.frequency==lastFreq&&t.gain==lastGain&&t.q==lastQ&&t.bypass==lastBypass&&!response.isEmpty())return;if(approved)repaint();lastSampleRate=sr;lastFreq=t.frequency;lastGain=t.gain;lastQ=t.q;lastBypass=t.bypass;response.clear();std::array<pulse::PeakFilter,pulse::eqBandCount> filters;for(int i=0;i<pulse::eqBandCount;++i)filters[i].configure(t.frequency[i],t.gain[i],t.q[i],sr);for(int j=0;j<=160;++j){double x=j/160.0,w=6.283185307179586*std::min(sr*.499,20.0*std::pow(1000.0,x))/sr,db=0;double c=std::cos(w),s=std::sin(w),c2=std::cos(2*w),s2=std::sin(2*w);if(!t.bypass)for(auto& f:filters)if(f.active){double nr=f.b0+f.b1*c+f.b2*c2,ni=-f.b1*s-f.b2*s2,dr=1+f.a1*c+f.a2*c2,di=-f.a1*s-f.a2*s2;db+=10*std::log10(std::max(1e-12,(nr*nr+ni*ni)/std::max(1e-12,dr*dr+di*di)));}float y=(float)(.5-juce::jlimit(-18.0,18.0,db)/36.0);if(j==0)response.startNewSubPath((float)x,y);else response.lineTo((float)x,y);
  const float y12=(float)(.5-juce::jlimit(-12.0,12.0,db)/24.0);if(j==0){response12.clear();response12.startNewSubPath((float)x,y12);}else response12.lineTo((float)x,y12);}repaint(graph);}
 void configure(){configuring=true;
  auto set=[&](int i,const String& name,double min,double max,double step,const String& suffix){labels[i].setText(name,dontSendNotification);knobs[i].setRange(min,max,step);knobs[i].setTextValueSuffix(suffix);knobs[i].setSkewFactor(1);knobs[i].setVisible(true);labels[i].setVisible(true);};
  if(section()==1){set(0,"High-pass",0,250,1," Hz");set(1,"Comp threshold",-60,0,.1," dB");set(2,"Comp ratio",1,8,.1,":1");hint.setText("Existing channel compressor and HPF.",dontSendNotification);}
  else if(section()==2){set(0,"Gate threshold",-80,-10,.1," dB");set(1,"De-ess threshold",-80,-6,.1," dB");knobs[2].setVisible(false);labels[2].setVisible(false);hint.setText("-80 dB = off; de-esser targets high band.",dontSendNotification);}
  else if(section()==11){set(0,"Input trim",-24,24,.1," dB");set(1,"Invert polarity",0,1,1,"");set(2,"Low-pass",0,20000,10," Hz");hint.setText("Polarity 1 = inverted; LPF 0 = off.",dontSendNotification);}
  else if(section()==12){set(0,"Comp attack",.1,100,.1," ms");set(1,"Comp release",10,1000,1," ms");set(2,"Transient attack",-80,100,1," %");hint.setText("Adjust compressor timing and transient emphasis.",dontSendNotification);}
  else if(section()==13){set(0,"Saturation",0,100,1," %");set(1,"Peak ceiling on",0,1,1,"");set(2,"Peak ceiling",-18,0,.1," dB");hint.setText("Soft saturation and sample-peak clip ceiling before fader.",dontSendNotification);}
  else {set(0,"Frequency",20,18000,1," Hz");knobs[0].setSkewFactorFromMidPoint(1000);set(1,"Gain",-12,12,.1," dB");set(2,"Q",.3,8,.1,"");hint.setText("Parametric bell filter; 0 dB = flat.",dontSendNotification);}
  syncValues();configuring=false;
 }
 void change(int i){if(configuring)return;if(auto* s=current()){float v=(float)knobs[i].getValue();if(section()==1){if(i==0)s->hp.setValue(v,sendNotificationSync);else if(i==1)s->c.threshold=v;else s->ratio.setValue(v,sendNotificationSync);}else if(section()==2){if(i==0)s->c.gateThreshold=v;else if(i==1)s->c.deessThreshold=v;}else if(section()<=10){int b=jlimit(0,pulse::eqBandCount-1,section()-3);if(i==0)s->c.eqFreq[b]=v;else if(i==1)s->c.eqGain[b]=v;else s->c.eqQ[b]=v;}else if(section()==11){if(i==0)s->c.trimDb=v;else if(i==1)s->c.polarity=v>.5f;else s->c.lowPass=v;}else if(section()==12){if(i==0)s->c.compAttack=v;else if(i==1)s->c.compRelease=v;else s->c.attackShape=v/100.f;}else{if(i==0)s->c.saturation=v/100.f;else if(i==1)s->c.channelLimit=v>.5f;else s->c.limitDb=v;}}}
 // ---------------- Approved UI (design/approved-ui/inspector.png) ----------------
 // Header (colour, channel name menu, More, tone power), Source / Bus, EQ | Dynamics | Inserts | Sends, the EQ graph
 // with draggable band handles, band 1-4 (+ More for bands 5-8 and the other tone pages), Frequency / Gain / Q knobs
 // with editable values, and the channel's inserts. Every control writes the same channel state as before.
 struct Pill final:Button{int kind;bool on=false;Colour dot;Pill(const String& n,int k):Button(n),kind(k){setWantsKeyboardFocus(true);setTitle(n);}
  void paintButton(Graphics& g,bool hover,bool down)override{auto r=getLocalBounds().toFloat().reduced(.5f);const bool lit=on||getToggleState();const float cr=kind==1?4.f:6.f;
   if(kind==0){g.setColour(lit?PulseTheme::selection.brighter(.12f):PulseTheme::strip);g.fillRoundedRectangle(r,cr);}
   else if(kind==1){g.setColour(lit?PulseTheme::accent.withAlpha(.32f):Colours::transparentBlack);g.fillRoundedRectangle(r,cr);g.setColour(lit?PulseTheme::accent:PulseTheme::border.brighter(.25f));g.drawRoundedRectangle(r,cr,1.f);}
   else if(kind==2||kind==3||kind==4||kind==5){g.setColour(kind==2?PulseTheme::bgPrimary:PulseTheme::strip);g.fillRoundedRectangle(r,cr);g.setColour(PulseTheme::border.brighter(.15f));g.drawRoundedRectangle(r,cr,1.f);}
   if(hover||down){g.setColour(PulseTheme::text.withAlpha(down?.10f:.05f));g.fillRoundedRectangle(r,cr);}
   if(hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawRoundedRectangle(r.expanded(.5f),cr,1.2f);}
   g.setColour(isEnabled()?PulseTheme::text:PulseTheme::muted);
   if(kind==0||kind==1){g.setFont(PulseTheme::font(kind==1?16.5f:19.f));g.drawText(getButtonText(),getLocalBounds(),Justification::centred,false);}
   else if(kind==2){auto t=getLocalBounds().reduced(14,0);auto a=t.removeFromRight(12).toFloat().getCentre();g.setFont(PulseTheme::font(18.5f));g.drawFittedText(getButtonText(),t,Justification::centredLeft,1,.85f);
    Path v;v.startNewSubPath(a.x-5.f,a.y-2.5f);v.lineTo(a.x,a.y+2.5f);v.lineTo(a.x+5.f,a.y-2.5f);g.setColour(PulseTheme::icon);g.strokePath(v,PathStrokeType(1.6f,PathStrokeType::curved,PathStrokeType::rounded));}
   else if(kind==3){const auto c=r.getCentre();g.setColour(on?PulseTheme::muted:PulseTheme::icon);Path p;p.addCentredArc(c.x,c.y+1.f,8.f,8.f,0.f,.75f,MathConstants<float>::twoPi-.75f,true);g.strokePath(p,PathStrokeType(1.7f,PathStrokeType::curved,PathStrokeType::rounded));g.drawLine(c.x,c.y-9.f,c.x,c.y-1.f,1.7f);}
   else if(kind==4){const auto c=r.getCentre();for(int i=-1;i<=1;++i)g.fillEllipse(c.x+i*6.f-1.7f,c.y-1.7f,3.4f,3.4f);}
   else if(kind==5){g.setFont(PulseTheme::font(18.f));g.drawText(getButtonText(),getLocalBounds(),Justification::centred,false);}
   else if(kind==6){g.setFont(PulseTheme::font(27.f));g.drawFittedText(getButtonText(),getLocalBounds(),Justification::centredLeft,1,.8f);}}};
 struct InsertRows final:Component{ChannelInspector& o;std::vector<int> slots;int focusRow=0;explicit InsertRows(ChannelInspector& x):o(x){setWantsKeyboardFocus(true);setTitle("Inserts");setDescription("Space: enable or bypass, Return: open the plug-in editor, M: more");}
  static constexpr int rowH=38,gap=4;
  int preferredHeight()const{return std::max(1,(int)slots.size())*(rowH+gap);}
  bool refreshRows(){std::vector<int> next;if(auto* s=o.current();s&&s->inserts.rack)for(int k=0;k<pulse::insertsPerRack;++k)if(s->inserts.rack->slots[(size_t)k].plugin)next.push_back(k);
   const bool changed=next!=slots;slots=std::move(next);focusRow=jlimit(0,std::max(0,(int)slots.size()-1),focusRow);repaint();return changed;}
  int state(int k)const{auto* s=o.current();if(!s||!s->inserts.rack)return 0;const auto& x=s->inserts.rack->slots[(size_t)k];if(!x.plugin)return 0;auto* r=dynamic_cast<const pulse::sandbox::SandboxedPlugin*>(x.plugin.get());return (r&&r->stopped())||x.fault.load()!=pulse::faultNone?3:x.bypass.load()?2:1;}
  String nameOf(int k)const{auto* s=o.current();return s&&s->inserts.rack&&s->inserts.rack->slots[(size_t)k].plugin?s->inserts.rack->slots[(size_t)k].plugin->getName():String();}
  Rectangle<int> rowArea(int i)const{return {0,i*(rowH+gap),getWidth(),rowH};}
  void paint(Graphics& g)override{if(slots.empty()){g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(17.f));g.drawText("No inserts",getLocalBounds().withHeight(rowH).reduced(14,0),Justification::centredLeft,false);return;}
   for(int i=0;i<(int)slots.size();++i){const int k=slots[(size_t)i],st=state(k);auto r=rowArea(i);g.setColour(PulseTheme::strip);g.fillRoundedRectangle(r.toFloat(),6.f);g.setColour(PulseTheme::border.withAlpha(.9f));g.drawRoundedRectangle(r.toFloat().reduced(.5f),6.f,1.f);
    if(hasKeyboardFocus(false)&&i==focusRow){g.setColour(PulseTheme::accent);g.drawRoundedRectangle(r.toFloat().reduced(.5f),6.f,1.2f);}
    auto box=Rectangle<float>(14.f,r.getCentreY()-9.f,18.f,18.f).translated((float)r.getX(),0.f);if(st==1){g.setColour(PulseTheme::text.withAlpha(.9f));g.fillRoundedRectangle(box,3.f);Path c;c.startNewSubPath(box.getX()+4.f,box.getCentreY());c.lineTo(box.getX()+7.5f,box.getBottom()-4.5f);c.lineTo(box.getRight()-4.f,box.getY()+4.5f);g.setColour(PulseTheme::bgPrimary);g.strokePath(c,PathStrokeType(2.f,PathStrokeType::curved,PathStrokeType::rounded));}
    else{g.setColour(PulseTheme::border.brighter(.35f));g.drawRoundedRectangle(box,3.f,1.3f);}
    g.setColour(st==3?Colour(0xffd34e4b):st==2?PulseTheme::muted:PulseTheme::text);g.setFont(PulseTheme::font(19.5f));g.drawFittedText(nameOf(k)+(st==3?"  (stopped)":""),r.withTrimmedLeft(52).withTrimmedRight(44),Justification::centredLeft,1,.85f);
    g.setColour(PulseTheme::icon);const float cy=(float)r.getCentreY(),cx=(float)r.getRight()-26.f;for(int d=-1;d<=1;++d)g.fillEllipse(cx+d*6.f-1.7f,cy-1.7f,3.4f,3.4f);}}
  void menuFor(int k){juce::PopupMenu m;m.addItem(1,"Open plug-in editor");m.addItem(2,state(k)==2?"Enable":"Bypass");m.addItem(3,String::fromUTF8("Open insert rack\xe2\x80\xa6"));SafePointer<InsertRows> self(this);
   m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[self,k](int id){if(!self)return;auto* s=self->o.current();if(!s)return;if(id==1&&s->onInsertEditor)s->onInsertEditor(*s,k);if(id==2&&s->onInsertBypass)s->onInsertBypass(*s,k);if(id==3){if(s->onInsertOpen)s->onInsertOpen(*s,k);else if(s->onFX)s->onFX(*s);}self->refreshRows();});}
  void act(int i,int what){if(!isPositiveAndBelow(i,(int)slots.size()))return;auto* s=o.current();if(!s)return;const int k=slots[(size_t)i];
   if(what==0){if(s->onInsertBypass)s->onInsertBypass(*s,k);refreshRows();}else if(what==1){if(s->onInsertEditor)s->onInsertEditor(*s,k);}else menuFor(k);}
  void mouseUp(const MouseEvent& ev)override{for(int i=0;i<(int)slots.size();++i)if(rowArea(i).contains(ev.getPosition())){focusRow=i;if(ev.mods.isPopupMenu()||ev.x>=getWidth()-48)act(i,2);else if(ev.x<46)act(i,0);repaint();return;}}
  void mouseDoubleClick(const MouseEvent& ev)override{for(int i=0;i<(int)slots.size();++i)if(rowArea(i).contains(ev.getPosition())&&ev.x>=46&&ev.x<getWidth()-48)act(i,1);}
  bool keyPressed(const KeyPress& k)override{if(k==KeyPress::upKey){focusRow=std::max(0,focusRow-1);repaint();return true;}if(k==KeyPress::downKey){focusRow=std::min((int)slots.size()-1,focusRow+1);repaint();return true;}
   if(k==KeyPress::spaceKey){act(focusRow,0);return true;}if(k==KeyPress::returnKey){act(focusRow,1);return true;}if(k.getTextCharacter()=='m'||k.getTextCharacter()=='M'){act(focusRow,2);return true;}return false;}};
 Pill aName{"Channel",6},aPower{"Tone power",3},aMore{"More channel options",4},aSource{"Source",2},aBus{"Bus",2},aAdd{"+ Add Insert",5},aBandMore{"More",1};
 std::array<Pill,4> aTabs{{Pill{"EQ",0},Pill{"Dynamics",0},Pill{"Inserts",0},Pill{"Sends",0}}};
 std::array<Pill,4> aBands{{Pill{"1",1},Pill{"2",1},Pill{"3",1},Pill{"4",1}}};
 Label aSourceLabel,aBusLabel,aInsertsTitle,aSendsNote;std::array<Label,3> aValues;std::array<Slider,6> aDyn;std::array<Label,6> aDynLabels,aDynValues;std::array<Slider,2> aSends;std::array<Label,2> aSendLabels,aSendValues;
 InsertRows aInserts{*this};TextButton aRack{"Open insert rack"};
 int aTab=0;juce::Rectangle<int> aGraph,aSwatch,aDivider;juce::Path response12;int dragBand=-1;
 static Colour bandColour(int b){static const uint32 c[]={0xffa98ae8,0xff4fd0d8,0xfff0b33b,0xffe76fae,0xff8fb3cf,0xffb3ce9b,0xffe5bd88,0xff9daebd};return Colour(c[jlimit(0,7,b)]);}
 int currentBand()const{const int p=section();return p>=3&&p<=10?p-3:-1;}
 static float graphX(double f){return (float)(std::log(jlimit(20.0,20000.0,f)/20.0)/std::log(1000.0));}
 static double graphFreq(float x){return 20.0*std::pow(1000.0,(double)jlimit(0.f,1.f,x));}
 void styleApprovedKnob(Slider& s){s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(Slider::NoTextBox,false,0,0);s.getProperties().set("pulseApprovedArc",true);s.setRotaryParameters(MathConstants<float>::pi*1.25f,MathConstants<float>::pi*2.75f,true);}
 void styleValue(Label& l,std::function<void(const String&)> commit){PulseTheme::style(l,15.5f,false,PulseTheme::text);l.setJustificationType(Justification::centred);l.setEditable(false,true,false);l.setColour(Label::outlineColourId,PulseTheme::border.brighter(.15f));l.setColour(Label::backgroundColourId,PulseTheme::bgPrimary);
  l.setTooltip("Double-click to type a value");l.onTextChange=[&l,commit]{commit(l.getText());};}
 static double parseValue(const String& t,double scale=1.0){auto v=t.retainCharacters("+-0123456789.").getDoubleValue();if(t.containsIgnoreCase("k"))v*=1000.0;return v*scale;}
 void setupApproved(){
  for(auto* c:std::array<Component*,7>{&aName,&aPower,&aMore,&aSource,&aBus,&aAdd,&aBandMore})addChildComponent(c);for(auto& t:aTabs)addChildComponent(t);for(auto& b:aBands)addChildComponent(b);
  for(auto* l:{&aSourceLabel,&aBusLabel,&aInsertsTitle}){addChildComponent(l);PulseTheme::style(*l,18.f,false,PulseTheme::muted);}aSourceLabel.setText("Source",dontSendNotification);aBusLabel.setText("Bus",dontSendNotification);aInsertsTitle.setText("Inserts",dontSendNotification);
  addChildComponent(aSendsNote);PulseTheme::style(aSendsNote,13.f,false,PulseTheme::muted);aSendsNote.setJustificationType(Justification::topLeft);addChildComponent(aInserts);addChildComponent(aRack);aRack.onClick=[this]{rackButton.onClick();};
  aName.onClick=[this]{PopupMenu m,ch;for(int i=0;i<strips.size();++i)ch.addItem(i+1,strips[i]->name.getText(),true,selected.getSelectedId()==i+1);m.addSubMenu("Channel",ch);m.addSeparator();
   m.addItem(9001,String::fromUTF8("Input, mono / stereo and bus\xe2\x80\xa6"));m.addItem(9002,String::fromUTF8("Open insert rack\xe2\x80\xa6"));m.addItem(9003,String::fromUTF8("Automation\xe2\x80\xa6"));m.addItem(9004,String::fromUTF8("AI Mix options\xe2\x80\xa6"));
   if(current()){m.addSeparator();m.addItem(-1,channelInfo.getText().replace("\n"," | "),false);}SafePointer<ChannelInspector> self(this);
   m.showMenuAsync(PopupMenu::Options().withTargetComponent(&aName),[self](int id){if(!self||id==0)return;if(id==9001)self->aSource.onClick();else if(id==9002)self->rackButton.onClick();else if(id==9003)self->autoButton.onClick();else if(id==9004)self->aiButton.onClick();
    else if(id>0){if(self->onChooseChannel)self->onChooseChannel(id-1);else self->selectChannel(id-1);}});};
  aName.setTooltip("Channel: choose another channel, routing, insert rack, automation and AI Mix options");aPower.setTooltip("Channel EQ and tone on / bypass");aPower.onClick=[this]{if(auto* s=current()){s->c.toneBypass=!s->c.toneBypass.load();syncValues();}};
  aMore.setTooltip("Routing, insert rack, automation and AI Mix options");
  aMore.onClick=[this]{PopupMenu m;m.addItem(1,String::fromUTF8("Input, mono / stereo and bus\xe2\x80\xa6"));m.addItem(2,String::fromUTF8("Open insert rack\xe2\x80\xa6"));m.addItem(3,String::fromUTF8("Automation\xe2\x80\xa6"));m.addItem(4,String::fromUTF8("AI Mix options\xe2\x80\xa6"));
   if(auto* s=current()){m.addSeparator();m.addItem(-1,channelInfo.getText().replace("\n"," | "),false);juce::ignoreUnused(s);}
   SafePointer<ChannelInspector> self(this);m.showMenuAsync(PopupMenu::Options().withTargetComponent(&aMore),[self](int id){if(!self)return;if(id==1)self->aSource.onClick();if(id==2)self->rackButton.onClick();if(id==3)self->autoButton.onClick();if(id==4)self->aiButton.onClick();});};
  aSource.setTooltip("Input source, mono / stereo pair and bus");aSource.onClick=[this]{if(auto* s=current())s->showRouteMenu(&aSource);};
  aBus.setTooltip("Destination bus");aBus.onClick=[this]{auto* s=current();if(!s)return;PopupMenu m;for(int b=0;b<B;++b)m.addItem(b+1,s->busDisplayName(b),true,s->c.bus.load()==b);SafePointer<ChannelInspector> self(this);
   m.showMenuAsync(PopupMenu::Options().withTargetComponent(&aBus),[self](int id){if(!self||id<=0)return;if(auto* x=self->current()){x->chooseBus(id-1);self->syncValues();}});};
  for(int t=0;t<4;++t){aTabs[(size_t)t].setRadioGroupId(7301);aTabs[(size_t)t].onClick=[this,t]{aTab=t;layout(true);if(onLayout)onLayout();repaint();};}
  for(int b=0;b<4;++b){aBands[(size_t)b].setTooltip("EQ band "+String(b+1));aBands[(size_t)b].onClick=[this,b]{page.setSelectedId(3+b,sendNotificationSync);syncApproved();repaint();};}
  aBandMore.setTooltip("EQ bands 5-8, high-pass, gate, input, dynamics timing and saturation");aBandMore.onClick=[this]{PopupMenu m;for(int k=0;k<page.getNumItems();++k)if(k<2||k>=6)m.addItem(page.getItemId(k),page.getItemText(k),true,page.getSelectedId()==page.getItemId(k));SafePointer<ChannelInspector> self(this);
   m.showMenuAsync(PopupMenu::Options().withTargetComponent(&aBandMore),[self](int id){if(!self||id<=0)return;self->page.setSelectedId(id,sendNotificationSync);self->syncApproved();self->repaint();});};
  for(int i=0;i<3;++i)styleValue(aValues[(size_t)i],[this,i](const String& t){const bool khz=section()>=3&&section()<=10&&i==0;knobs[(size_t)i].setValue(parseValue(t,khz&&t.containsIgnoreCase("k")?1.0:1.0),sendNotificationSync);syncApproved();});
  for(auto& v:aValues)addChildComponent(v);
  static const char* dynNames[]={"Threshold","Ratio","Attack","Release","Gate","High-pass"};
  const double lo[]={-60,1,.1,10,-80,0},hi[]={0,8,100,1000,-10,250},st[]={.1,.1,.1,1,.1,1};const char* suf[]={" dB",":1"," ms"," ms"," dB"," Hz"};
  for(int i=0;i<6;++i){auto& s=aDyn[(size_t)i];styleApprovedKnob(s);s.setRange(lo[i],hi[i],st[i]);s.setTextValueSuffix(suf[i]);if(i==2||i==3)s.setSkewFactorFromMidPoint(i==2?10.0:150.0);s.setTitle(dynNames[i]);addChildComponent(s);
   aDynLabels[(size_t)i].setText(dynNames[i],dontSendNotification);PulseTheme::style(aDynLabels[(size_t)i],15.5f,false,PulseTheme::text);aDynLabels[(size_t)i].setJustificationType(Justification::centred);addChildComponent(aDynLabels[(size_t)i]);
   styleValue(aDynValues[(size_t)i],[this,i](const String& t){aDyn[(size_t)i].setValue(parseValue(t),sendNotificationSync);});addChildComponent(aDynValues[(size_t)i]);
   s.onValueChange=[this,i]{auto* x=current();if(!x)return;const float v=(float)aDyn[(size_t)i].getValue();switch(i){case 0:x->c.threshold=v;break;case 1:x->ratio.setValue(v,sendNotificationSync);break;case 2:x->c.compAttack=v;break;case 3:x->c.compRelease=v;break;case 4:x->c.gateThreshold=v;break;default:x->hp.setValue(v,sendNotificationSync);}syncApproved();};}
  static const char* sendNames[]={"Reverb","Delay"};
  for(int i=0;i<2;++i){auto& s=aSends[(size_t)i];styleApprovedKnob(s);s.setRange(0,100,1);s.setTextValueSuffix("%");s.setTitle(String(sendNames[i])+" send");addChildComponent(s);
   aSendLabels[(size_t)i].setText(sendNames[i],dontSendNotification);PulseTheme::style(aSendLabels[(size_t)i],15.5f,false,PulseTheme::text);aSendLabels[(size_t)i].setJustificationType(Justification::centred);addChildComponent(aSendLabels[(size_t)i]);
   styleValue(aSendValues[(size_t)i],[this,i](const String& t){aSends[(size_t)i].setValue(parseValue(t),sendNotificationSync);});addChildComponent(aSendValues[(size_t)i]);
   s.onValueChange=[this,i]{auto* x=current();if(!x)return;const int b=jlimit(0,B-1,x->c.bus.load());const float v=(float)aSends[(size_t)i].getValue()/100.f;if(i==0)engine.sends.reverbSend[b]=v;else engine.sends.delaySend[b]=v;syncApproved();};}
  aAdd.setTooltip("Add a plug-in to the first free insert slot");aAdd.onClick=[this]{auto* s=current();if(!s)return;int k=0;if(s->inserts.rack)for(;k<pulse::insertsPerRack;++k)if(!s->inserts.rack->slots[(size_t)k].plugin)break;if(k>=pulse::insertsPerRack)k=0;if(s->onInsertOpen)s->onInsertOpen(*s,k);else if(s->onFX)s->onFX(*s);};}
 void syncApproved(){if(!approved)return;auto* s=current();
  aName.setButtonText(s?s->name.getText():String("No channel"));aName.repaint();aPower.on=s&&s->c.toneBypass.load();aPower.setTooltip(aPower.on?"Channel EQ and tone bypassed: click to turn on":"Channel EQ and tone on: click to bypass");aPower.repaint();
  if(s){const auto r=s->routeText();const auto arrow=String::fromUTF8(" \xe2\x86\x92 ");aSource.setButtonText(r.upToFirstOccurrenceOf(arrow,false,false).trim()+(s->isInstrument()?" (Instrument)":" (Audio)"));aBus.setButtonText(s->busDisplayName(jlimit(0,B-1,s->c.bus.load())));}
  else{aSource.setButtonText("-");aBus.setButtonText("-");}
  for(auto* c:std::array<Component*,8>{&aName,&aPower,&aMore,&aSource,&aBus,&aAdd,&aBandMore,&aRack})c->setEnabled(s!=nullptr);
  for(int t=0;t<4;++t)aTabs[(size_t)t].setToggleState(aTab==t,dontSendNotification);
  const int band=currentBand();for(int b=0;b<4;++b)aBands[(size_t)b].setToggleState(band==b,dontSendNotification);aBandMore.on=band>=4||band<0;
  for(int i=0;i<3;++i){if(!aValues[(size_t)i].isBeingEdited()){const double v=knobs[(size_t)i].getValue();String t=knobs[(size_t)i].isVisible()||approved?knobs[(size_t)i].getTextFromValue(v):String();
   if(approved&&section()>=3&&section()<=10){if(i==1)t=(v>=.05?"+":"")+String(v,1)+" dB";else if(i==2)t=String(v,2);}   /* design/approved-ui/inspector.png: signed gain, Q to two places */
   aValues[(size_t)i].setText(t,dontSendNotification);}}
  if(s){const float d[]={s->c.threshold.load(),(float)s->ratio.getValue(),s->c.compAttack.load(),s->c.compRelease.load(),s->c.gateThreshold.load(),(float)s->hp.getValue()};
   for(int i=0;i<6;++i){if(!aDyn[(size_t)i].isMouseButtonDown())aDyn[(size_t)i].setValue(d[i],dontSendNotification);if(!aDynValues[(size_t)i].isBeingEdited())aDynValues[(size_t)i].setText(aDyn[(size_t)i].getTextFromValue(aDyn[(size_t)i].getValue()),dontSendNotification);}
   const int b=jlimit(0,B-1,s->c.bus.load());const float sv[]={engine.sends.reverbSend[b].load()*100.f,engine.sends.delaySend[b].load()*100.f};
   for(int i=0;i<2;++i){if(!aSends[(size_t)i].isMouseButtonDown())aSends[(size_t)i].setValue(sv[i],dontSendNotification);if(!aSendValues[(size_t)i].isBeingEdited())aSendValues[(size_t)i].setText(aSends[(size_t)i].getTextFromValue(aSends[(size_t)i].getValue()),dontSendNotification);}
   aSendsNote.setText("Sends of bus "+s->busDisplayName(b)+", shared by every channel on that bus.",dontSendNotification);}
  if(aInserts.refreshRows()){layout(true);if(onLayout)onLayout();}}
 // Approved layout; returns the content height.
 int layoutApproved(bool apply){
  const int W=getWidth(),x=18,w=std::max(1,W-36);int y=16;
  auto put=[&](Component& c,Rectangle<int> r,bool show){c.setVisible(show);if(show&&apply)c.setBounds(r);};
  {auto row=Rectangle<int>(x,y,w,40);put(aPower,row.removeFromRight(40),true);row.removeFromRight(8);aMore.setVisible(false);   /* More's items are on the channel name menu (the design shows only the power button) */aSwatch=Rectangle<int>(x+2,y+9,22,22);row.removeFromLeft(34);put(aName,row,true);y+=40+20;}
  const int col=(w-14)/2;put(aSourceLabel,{x,y,col,20},true);put(aBusLabel,{x+col+14,y,col,20},true);y+=26;put(aSource,{x,y,col,38},true);put(aBus,{x+col+14,y,col,38},true);y+=38+20;
  {const int tw=(w-3*6)/4;for(int t=0;t<4;++t)put(aTabs[(size_t)t],{x+t*(tw+6),y,tw,38},true);y+=38+22;}
  const bool eq=aTab==0,dyn=aTab==1,ins=aTab==2,snd=aTab==3;
  if(eq){aGraph=Rectangle<int>(x+34,y,w-34,std::max(120,std::min(196,w*45/100)));y=aGraph.getBottom()+52;
   {auto bands=Rectangle<int>(x,y,w,28);for(int b=0;b<4;++b){put(aBands[(size_t)b],bands.removeFromLeft(28),true);bands.removeFromLeft(7);}put(aBandMore,Rectangle<int>(x,y+38,63,28),true);}
   const int kw=std::min(90,(w-4*35-12)/3),kx=x+w-3*kw;   /* the knob columns never run into the band buttons */for(int i=0;i<3;++i){const int cx=kx+i*kw;put(labels[(size_t)i],{cx,y,kw,24},true);put(knobs[(size_t)i],{cx+kw/2-28,y+30,56,56},true);put(aValues[(size_t)i],{cx+6,y+92,kw-12,30},true);}
   y+=92+30+20;}
  else{aGraph={};for(auto& b:aBands)b.setVisible(false);aBandMore.setVisible(false);for(int i=0;i<3;++i){knobs[(size_t)i].setVisible(false);labels[(size_t)i].setVisible(false);aValues[(size_t)i].setVisible(false);}}
  auto knobGrid=[&](auto& sliders,auto& names,auto& values,int n,bool show){const int kw=std::min(120,w/3);for(int i=0;i<n;++i){const int cx=x+(i%3)*kw,ry=y+(i/3)*128;put(names[(size_t)i],{cx,ry,kw,20},show);put(sliders[(size_t)i],{cx+kw/2-28,ry+24,56,56},show);put(values[(size_t)i],{cx+(kw-78)/2,ry+88,78,30},show);}
   if(show)y+=((n+2)/3)*128+8;};
  knobGrid(aDyn,aDynLabels,aDynValues,6,dyn);knobGrid(aSends,aSendLabels,aSendValues,2,snd);put(aSendsNote,{x,y,w,36},snd);if(snd)y+=44;
  aDivider=Rectangle<int>(x,y,w,1);y+=20;
  put(aInsertsTitle,{x,y,w,24},true);y+=32;if(apply)aInserts.setBounds(x,y,w,aInserts.preferredHeight());aInserts.setVisible(true);y+=aInserts.preferredHeight()+6;
  put(aAdd,{x,y,124,38},true);put(aRack,{x+w-150,y+4,150,30},ins);y+=38+18;
  // previous layout's controls are not shown in the approved layout
  for(auto& h:heads)h.setVisible(false);for(auto* c:std::array<Component*,16>{&channelInfo,&routeInfo,&autoInfo,&aiInfo,&routeButton,&rackButton,&autoButton,&aiButton,&insertList,&page,&selected,&heading,&hint,&bypass,&eqTitle,&dynamicsTitle})c->setVisible(false);
  sendsTitle.setVisible(false);for(auto& q:quick)q.setVisible(false);for(auto& q:quickLabels)q.setVisible(false);
  graph={};contentHeight=y;return contentHeight;}
 // Pulse Design Bridge: panel, EQ graph and divider chrome from the Figma Inspector 5:3078 (controls keep their approved drawing).
 void paintFigmaChrome(Graphics& g){namespace S=pulse::figma::style;namespace B=pulse::bridge;g.fillAll(B::token(B::Tok::background));B::paintCached(g,S::inspectorPanel,getLocalBounds());
  if(auto* s=current()){g.setColour(getChannelColour(s->c));g.fillRoundedRectangle(aSwatch.toFloat(),4.f);}
  if(!aDivider.isEmpty())B::paintStyle(g,S::insertDivider,aDivider.toFloat());
  if(aGraph.isEmpty())return;auto a=aGraph.toFloat();B::paintStyle(g,S::eqGraph,a);
  for(int k=0;k<=4;++k){const float yy=a.getY()+a.getHeight()*k/4.f;g.setColour(B::token(B::Tok::border).withAlpha(k==2?.9f:.45f));g.drawHorizontalLine((int)yy,a.getX(),a.getRight());
   const int db=12-6*k;B::drawText(g,db>0?"+"+String(db):String(db),pulse::figma::text::gainTick,Rectangle<float>(a.getX()-45.f,yy-9.f,35.f,18.f));}
  const double fs[]={20,50,100,200,500,1000,2000,5000,10000,20000};const char* fl[]={"20","50","100","200","500","1k","2k","5k","10k","20k"};
  for(int k=0;k<10;++k){const float xx=a.getX()+a.getWidth()*graphX(fs[k]);g.setColour(B::token(B::Tok::border).withAlpha(.35f));g.drawVerticalLine((int)xx,a.getY(),a.getBottom());B::drawText(g,fl[k],pulse::figma::text::frequencyLabel,Rectangle<float>(xx-18.f,a.getBottom()+3.f,36.f,22.f));}}
 void paintApproved(Graphics& g){
  if(pulse::bridge::on()){paintFigmaChrome(g);paintResponse(g);return;}
  g.fillAll(PulseTheme::bgPrimary);auto panel=getLocalBounds().toFloat().reduced(.5f);g.setColour(PulseTheme::header);g.fillRoundedRectangle(panel,8.f);g.setColour(PulseTheme::border);g.drawRoundedRectangle(panel,8.f,1.f);
  if(auto* s=current()){g.setColour(getChannelColour(s->c));g.fillRoundedRectangle(aSwatch.toFloat(),4.f);}
  if(!aDivider.isEmpty()){g.setColour(PulseTheme::border);g.fillRect(aDivider);}
  if(aGraph.isEmpty())return;auto a=aGraph.toFloat();g.setColour(PulseTheme::bgPrimary.darker(.15f));g.fillRoundedRectangle(a,4.f);g.setColour(PulseTheme::border);g.drawRoundedRectangle(a.reduced(.5f),4.f,1.f);
  g.setFont(PulseTheme::font(13.5f));
  for(int k=0;k<=4;++k){const float yy=a.getY()+a.getHeight()*k/4.f;g.setColour(PulseTheme::border.withAlpha(k==2?.9f:.45f));g.drawHorizontalLine((int)yy,a.getX(),a.getRight());g.setColour(PulseTheme::muted);
   const int db=12-6*k;g.drawText(db>0?"+"+String(db):String(db),Rectangle<float>(a.getX()-38.f,yy-9.f,32.f,18.f).toNearestInt(),Justification::centredRight,false);}
  const double fs[]={20,50,100,200,500,1000,2000,5000,10000,20000};const char* fl[]={"20","50","100","200","500","1k","2k","5k","10k","20k"};
  for(int k=0;k<10;++k){const float xx=a.getX()+a.getWidth()*graphX(fs[k]);g.setColour(PulseTheme::border.withAlpha(.35f));g.drawVerticalLine((int)xx,a.getY(),a.getBottom());g.setColour(PulseTheme::muted);g.drawText(fl[k],Rectangle<float>(xx-18.f,a.getBottom()+6.f,36.f,18.f).toNearestInt(),Justification::centred,false);}
  paintResponse(g);}
 // EQ response curve and band handles (drawn live from the channel's EQ).
 void paintResponse(Graphics& g){if(aGraph.isEmpty())return;auto a=aGraph.toFloat();
  auto* s=current();if(s&&!response12.isEmpty()){auto t=AffineTransform::scale(a.getWidth(),a.getHeight()).translated(a.getX(),a.getY());auto filled=response12;filled.lineTo(1.f,.5f);filled.lineTo(0.f,.5f);filled.closeSubPath();
   const auto ac=s->c.toneBypass.load()?PulseTheme::muted:getChannelColour(s->c).interpolatedWith(PulseTheme::text,.25f);auto under=response12;under.lineTo(1.f,1.f);under.lineTo(0.f,1.f);under.closeSubPath();
   g.setGradientFill(ColourGradient(ac.withAlpha(.34f),a.getX(),a.getY(),ac.withAlpha(.03f),a.getX(),a.getBottom(),false));g.fillPath(under,t);g.setColour(ac);g.strokePath(response12,PathStrokeType(2.f),t);(void)filled;
   const int sel=currentBand();for(int b=0;b<4;++b){const auto p=bandPoint(b);g.setColour(bandColour(b));g.fillEllipse(p.x-9.f,p.y-9.f,18.f,18.f);if(b==sel){g.setColour(PulseTheme::text);g.drawEllipse(p.x-11.f,p.y-11.f,22.f,22.f,1.4f);}
    g.setColour(Colour(0xff1b1a17));g.setFont(PulseTheme::font(12.f,true));g.drawText(String(b+1),Rectangle<float>(p.x-9.f,p.y-9.f,18.f,18.f).toNearestInt(),Justification::centred,false);}}}
 Point<float> bandPoint(int b)const{auto* s=current();if(!s)return {};auto a=aGraph.toFloat();return {a.getX()+a.getWidth()*graphX(s->c.eqFreq[(size_t)b].load()),a.getY()+a.getHeight()*(.5f-jlimit(-12.f,12.f,s->c.eqGain[(size_t)b].load())/24.f)};}
public:
 std::function<void(int)> onChooseChannel;   // Main: select the channel's strip too
 bool approved=false;
 void setApproved(bool a){if(approved==a)return;approved=a;
  for(int i=0;i<3;++i){if(a)styleApprovedKnob(knobs[(size_t)i]);else{knobs[(size_t)i].getProperties().remove("pulseApprovedArc");knobs[(size_t)i].setSliderStyle(Slider::LinearHorizontal);knobs[(size_t)i].setTextBoxStyle(Slider::TextBoxRight,false,62,20);}
   PulseTheme::style(labels[(size_t)i],a?18.f:11.f,false,a?PulseTheme::text:PulseTheme::muted);labels[(size_t)i].setJustificationType(a?Justification::centred:Justification::centredLeft);}
  if(!a){for(auto* c:std::array<Component*,13>{&aName,&aPower,&aMore,&aSource,&aBus,&aAdd,&aBandMore,&aSourceLabel,&aBusLabel,&aInsertsTitle,&aSendsNote,&aInserts,&aRack})c->setVisible(false);
   for(auto& t:aTabs)t.setVisible(false);for(auto& b:aBands)b.setVisible(false);for(auto& v:aValues)v.setVisible(false);for(auto& s:aDyn)s.setVisible(false);for(auto& l:aDynLabels)l.setVisible(false);for(auto& l:aDynValues)l.setVisible(false);
   for(auto& s:aSends)s.setVisible(false);for(auto& l:aSendLabels)l.setVisible(false);for(auto& l:aSendValues)l.setVisible(false);}
  syncValues();layout(true);repaint();}
 // tests
 void selectTabForTest(int t){aTabs[(size_t)jlimit(0,3,t)].onClick();}
 int approvedTabForTest()const{return aTab;}
 bool dragBandForTest(int b,float x01,float gainDb){auto* s=current();if(!s||aGraph.isEmpty())return false;const auto a=aGraph.toFloat();
  const auto p=Point<float>(a.getX()+a.getWidth()*x01,a.getY()+a.getHeight()*(.5f-gainDb/24.f));const auto start=bandPoint(b);
  mouseDown(MouseEvent(Desktop::getInstance().getMainMouseSource(),start,ModifierKeys(),MouseInputSource::defaultPressure,0,0,0,0,this,this,Time::getCurrentTime(),start,Time::getCurrentTime(),1,false));
  mouseDrag(MouseEvent(Desktop::getInstance().getMainMouseSource(),p,ModifierKeys::leftButtonModifier,MouseInputSource::defaultPressure,0,0,0,0,this,this,Time::getCurrentTime(),start,Time::getCurrentTime(),1,false));dragBand=-1;return true;}
 Pill& bandButtonForTest(int b){return aBands[(size_t)b];}
 Label& valueBoxForTest(int i){return aValues[(size_t)i];}
 Slider& dynamicsKnobForTest(int i){return aDyn[(size_t)i];}
 Slider& sendKnobForTest(int i){return aSends[(size_t)i];}
 int insertRowsForTest()const{return (int)aInserts.slots.size();}
 void mouseDown(const MouseEvent& ev)override{dragBand=-1;if(!approved||aGraph.isEmpty()||!aGraph.expanded(10).contains(ev.getPosition()))return;float best=14.f;
  for(int b=0;b<4;++b){const float d=bandPoint(b).getDistanceFrom(ev.position);if(d<best){best=d;dragBand=b;}}
  if(dragBand>=0){page.setSelectedId(3+dragBand,sendNotificationSync);syncApproved();repaint();}}
 void mouseDrag(const MouseEvent& ev)override{auto* s=current();if(!approved||dragBand<0||!s)return;const auto a=aGraph.toFloat();
  const float fx=(ev.position.x-a.getX())/std::max(1.f,a.getWidth()),gy=(.5f-(ev.position.y-a.getY())/std::max(1.f,a.getHeight()))*24.f;
  s->c.eqFreq[(size_t)dragBand]=(float)jlimit(20.0,18000.0,graphFreq(fx));s->c.eqGain[(size_t)dragBand]=jlimit(-12.f,12.f,std::round(gy*10.f)/10.f);syncValues();repaint(aGraph.expanded(16));}
 void mouseUp(const MouseEvent&)override{dragBand=-1;}
private:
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
  bypass.setClickingTogglesState(true);bypass.setColour(TextButton::buttonOnColourId,pulse::look::c(0xff967322));bypass.onClick=[this]{if(auto* s=current())s->c.toneBypass=bypass.getToggleState();};
  for(int i=0;i<3;++i){addAndMakeVisible(knobs[i]);addAndMakeVisible(labels[i]);PulseTheme::style(labels[i],11,false,PulseTheme::muted);knobs[i].setSliderStyle(Slider::LinearHorizontal);knobs[i].setTextBoxStyle(Slider::TextBoxRight,false,62,20);knobs[i].onValueChange=[this,i]{change(i);};}
  dynamicsTitle.setText("DYNAMICS",dontSendNotification);sendsTitle.setText("FX SENDS - SELECTED BUS",dontSendNotification);for(auto* l:{&dynamicsTitle,&sendsTitle}){PulseTheme::style(*l,10,true,PulseTheme::muted);addAndMakeVisible(l);}const char* qnames[]={"Low","Mid","High","Threshold","Ratio","Reverb","Delay"};for(int j=0;j<7;++j){addAndMakeVisible(quickLabels[j]);addAndMakeVisible(quick[j]);quickLabels[j].setText(qnames[j],dontSendNotification);PulseTheme::style(quickLabels[j],11);quick[j].setSliderStyle(Slider::LinearHorizontal);quick[j].setRange(j<3?-12:j==3?-60:j==4?1:0,j<3?12:j==3?0:j==4?8:100,.1);quick[j].setTextBoxStyle(Slider::TextBoxRight,false,48,18);quick[j].setTextValueSuffix(j<4?" dB":j==4?":1":"%");quick[j].onValueChange=[this,j]{if(auto* s=current()){float v=(float)quick[j].getValue();if(j<3)s->c.eqGain[j]=v;else if(j==3)s->c.threshold=v;else if(j==4)s->ratio.setValue(v,sendNotificationSync);else{int b=jlimit(0,B-1,s->c.bus.load());if(j==5)engine.sends.reverbSend[b]=v/100;else engine.sends.delaySend[b]=v/100;}syncValues();}};}selected.onChange=[this]{syncValues();};page.onChange=[this]{configure();};configure();setupApproved();
 }
 void selectChannel(int index){refresh();if(index>=0&&index<strips.size()){selected.setSelectedId(index+1,dontSendNotification);syncValues();}}
 void refresh(){if(selected.getNumItems()!=strips.size()){int id=selected.getSelectedId();selected.clear(dontSendNotification);for(int i=0;i<strips.size();++i)selected.addItem(strips[i]->name.getText(),i+1);selected.setSelectedId(strips.isEmpty()?0:jlimit(1,strips.size(),id),dontSendNotification);}selected.setEnabled(!strips.isEmpty());for(auto& k:knobs)k.setEnabled(!strips.isEmpty());bypass.setEnabled(!strips.isEmpty());for(auto& k:quick)k.setEnabled(!strips.isEmpty());for(int i=0;i<strips.size();++i){auto n=strips[i]->name.getText();if(selected.getItemText(i)!=n)selected.changeItemText(i+1,n);}syncValues();}
 void paint(Graphics& g) override {if(approved){paintApproved(g);return;}g.fillAll(pulse::look::c(0xff202328));g.setColour(pulse::look::c(0xff373e46));g.drawVerticalLine(0,0,(float)getHeight());if(graph.isEmpty())return;g.setColour(PulseTheme::bgPrimary);g.fillRoundedRectangle(graph.toFloat(),4);g.setColour(PulseTheme::border);g.drawRoundedRectangle(graph.toFloat(),4,1);auto a=graph.reduced(6,6).withTrimmedBottom(12);for(int i=1;i<7;++i)g.drawVerticalLine(a.getX()+a.getWidth()*i/7,(float)a.getY(),(float)a.getBottom());for(int i=1;i<6;++i)g.drawHorizontalLine(a.getY()+a.getHeight()*i/6,(float)a.getX(),(float)a.getRight());if(current()&&!response.isEmpty()){auto t=juce::AffineTransform::scale((float)a.getWidth(),(float)a.getHeight()).translated((float)a.getX(),(float)a.getY());auto filled=response;filled.lineTo(1,1);filled.lineTo(0,1);filled.closeSubPath();g.setColour(PulseTheme::cyan.withAlpha(.10f));g.fillPath(filled,t);g.setColour(PulseTheme::cyan);g.strokePath(response,juce::PathStrokeType(1.5f),t);}g.setFont(10.f);g.setColour(PulseTheme::muted);g.drawText("20 Hz",graph.reduced(5).removeFromBottom(11),juce::Justification::centredLeft);g.drawText("20 kHz",graph.reduced(5).removeFromBottom(11),juce::Justification::centredRight);}
 void resized() override {layout(true);}
 // Lays out the open sections top to bottom and returns the height they need (the Inspector scrolls if taller).
 int layout(bool apply){
  if(approved)return layoutApproved(apply);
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
