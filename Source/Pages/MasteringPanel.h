#pragma once
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/RepaintGate.h"
#include "../UI/ChromeCache.h"
class MasteringPanel : public Component {
 Engine& e;std::array<String,B>& names;ComboBox bus;TextButton fx{"Enable sends"},limit{"Enable limiter"},reset{"Reset loudness"},apply{"Apply level suggestion"};
 std::array<Slider,8> controls;std::array<Label,8> labels;Label title,metrics,advice;
 juce::Rectangle<int> chainRect,outputRect,effectsRect,assistanceRect;
 bool syncing=false;float suggested=0;pulse::RepaintGate gate;
 int selectedBus()const{return jlimit(0,B-1,bus.getSelectedId()-1);}
 static float db(float gain){return Decibels::gainToDecibels(gain,-60.f);}
 void sync(){syncing=true;std::array<float,8> v={db(e.sends.reverbSend[selectedBus()].load()),db(e.sends.delaySend[selectedBus()].load()),db(e.sends.reverbReturn.load()),db(e.sends.delayReturn.load()),e.sends.delayMs.load(),e.sends.feedback.load()*100,e.limiterCeiling.load(),e.limiterRelease.load()};for(int i=0;i<8;++i)if(!controls[i].isMouseButtonDown())controls[i].setValue(v[i],dontSendNotification);fx.setToggleState(e.sends.enabled.load(),dontSendNotification);limit.setToggleState(e.limiterEnabled.load(),dontSendNotification);syncing=false;
  // Lean UI: repaint only when a value drawn by paint() changes.
  const bool online=e.devices.getCurrentAudioDevice()!=nullptr&&e.enabled.load();pulse::DisplaySignature s;
  s.flag(online).flag(e.sends.enabled.load()).flag(e.limiterEnabled.load()).integer(getWidth()).integer(getHeight());
  // Live levels repaint only the output card.
  pulse::DisplaySignature levels;if(online)levels.num(e.integratedLufs.load(),.1).db(e.masterLeft.load()).db(e.masterRight.load()).db(e.estimatedTruePeak.load());
  if(gate.changed(s)){repaint();levelGate.invalidate();levelGate.changed(levels);}
  else levelGate.repaintIfChanged(*this,levels,outputRect);}
 pulse::RepaintGate levelGate;
 void change(int i){if(syncing)return;float v=(float)controls[i].getValue();switch(i){case 0:e.sends.reverbSend[selectedBus()]=Decibels::decibelsToGain(v,-60.f);break;case 1:e.sends.delaySend[selectedBus()]=Decibels::decibelsToGain(v,-60.f);break;case 2:e.sends.reverbReturn=Decibels::decibelsToGain(v,-60.f);break;case 3:e.sends.delayReturn=Decibels::decibelsToGain(v,-60.f);break;case 4:e.sends.delayMs=v;break;case 5:e.sends.feedback=v/100;break;case 6:e.limiterCeiling=v;break;case 7:e.limiterRelease=v;break;}}
public:
 std::function<void(float)> onApplyMaster;
 MasteringPanel(Engine& engine,std::array<String,B>& n):e(engine),names(n){setOpaque(true);
  for(auto* c:std::array<Component*,8>{&bus,&fx,&limit,&reset,&title,&metrics,&advice,&apply})addAndMakeVisible(c);
  title.setText("MASTERING / SHARED SEND EFFECTS",dontSendNotification);PulseTheme::style(title,16,true);PulseTheme::style(metrics,13,true,PulseTheme::cyan);PulseTheme::style(advice,11,false,PulseTheme::muted);
  for(int b=0;b<B;++b)bus.addItem(busName(b),b+1);bus.setSelectedId(1,dontSendNotification);bus.onChange=[this]{sync();};
  fx.setClickingTogglesState(true);limit.setClickingTogglesState(true);fx.onClick=[this]{e.sends.enabled=fx.getToggleState();};limit.onClick=[this]{e.limiterEnabled=limit.getToggleState();};reset.onClick=[this]{e.resetLoudness=true;};apply.onClick=[this]{if(onApplyMaster&&std::abs(suggested)>=.1f){onApplyMaster(suggested);e.resetLoudness=true;suggested=0;apply.setEnabled(false);}};
  const char* text[]={"Bus reverb send","Bus delay send","Reverb return","Delay return","Delay time","Feedback","Limiter ceiling","Limiter release"};
  for(int i=0;i<8;++i){addAndMakeVisible(controls[i]);addAndMakeVisible(labels[i]);labels[i].setText(text[i],dontSendNotification);PulseTheme::style(labels[i],12,false,PulseTheme::muted);auto& k=controls[i];k.setSliderStyle(Slider::LinearHorizontal);k.setTextBoxStyle(Slider::TextBoxRight,false,65,20);k.setRange(i<4?-60:i==4?20:i==5?0:i==6?-12:10,i<4?0:i==4?1000:i==5?65:i==6?0:500,i==4||i==7?1:.1);k.setTextValueSuffix(i==4||i==7?" ms":i==5?" %":" dB");k.onValueChange=[this,i]{change(i);};}sync();
 }
 void refresh(){for(int i=0;i<B;++i){auto n=names[i].isEmpty()?busName(i):names[i];if(bus.getItemText(i)!=n)bus.changeItemText(i+1,n);}sync();auto fmt=[](float v){return v<=-99?String("--"):String(v,1);};float i=e.integratedLufs.load();metrics.setText("I "+fmt(i)+" LUFS | M "+fmt(e.momentaryLufs.load())+" | S "+fmt(e.shortLufs.load())+" | GR "+String(e.limiterReduction.load(),1)+" dB",dontSendNotification);float held=e.estimatedTruePeak.load();float headroom=-1.f-Decibels::gainToDecibels(held,-100.f);suggested=i<=-99?0.f:jlimit(-3.f,3.f,-18.f-i);if(suggested>0)suggested=std::max(0.f,std::min(suggested,headroom));apply.setEnabled(i>-99&&e.shortLufs.load()>-99&&std::abs(suggested)>=.1f);apply.setButtonText("Apply "+String(suggested,1)+" dB (master)");advice.setText(i<=-99?"Waiting for measured audio.":i>-16?"Level above -18 LUFS reference; consider reducing master gain.":i<-20?"Below -18 LUFS reference; check headroom before raising gain.":"Near -18 LUFS reference. Check speech and music balance.",dontSendNotification);}
 void paint(Graphics& g) override{
  g.fillAll(PulseTheme::bgPrimary);
  auto card=[&](juce::Rectangle<int> area,const String& heading){if(!PulseTheme::lowGraphics)pulse::chrome::card(g,area,PulseTheme::panel,pulse::look::c(0xff0f1113),35);else{g.setColour(PulseTheme::panel);g.fillRoundedRectangle(area.toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(area.toFloat().reduced(.5f),5,1);g.drawLine((float)area.getX(),(float)area.getY()+34,(float)area.getRight(),(float)area.getY()+34);}g.setColour(PulseTheme::text);g.setFont(Font(13.f,Font::bold));g.drawText(heading,area.withHeight(34).reduced(12,0),Justification::centredLeft);};
  card(chainRect,"Mastering chain");card(outputRect,"Master output");card(effectsRect,"Send effects and limiter");card(assistanceRect,"Mastering assistance");
  auto chain=chainRect.reduced(12);chain.removeFromTop(32);g.setFont(11.f);g.setColour(PulseTheme::muted);g.drawText("Processor",chain.removeFromTop(18).removeFromLeft(chain.getWidth()*70/100),Justification::centredLeft);
  const char* processors[]={"Master input","Shared reverb / delay","Peak limiter","Loudness metering"};
  for(int i=0;i<4;++i){auto row=chain.removeFromTop(24);g.setColour(PulseTheme::border.withAlpha(.65f));g.drawHorizontalLine(row.getBottom()-1,(float)row.getX(),(float)row.getRight());g.setFont(12.f);g.setColour(PulseTheme::text);g.drawText(processors[i],row.removeFromLeft(row.getWidth()*68/100),Justification::centredLeft);g.setColour(i==1?(e.sends.enabled.load()?PulseTheme::cyan:PulseTheme::muted):i==2?(e.limiterEnabled.load()?PulseTheme::cyan:PulseTheme::muted):PulseTheme::cyan);g.drawText(i==0?"Ready":i==1?(e.sends.enabled.load()?"Enabled":"Bypassed"):i==2?(e.limiterEnabled.load()?"Enabled":"Bypassed"):"Ready",row,Justification::centredLeft);}
  auto out=outputRect.reduced(14);out.removeFromTop(42);
  const bool online=e.devices.getCurrentAudioDevice()!=nullptr&&e.enabled.load();
  const float lufs=e.integratedLufs.load();g.setColour(PulseTheme::cyan);g.setFont(Font(23.f,Font::bold));g.drawText(online&&lufs>-99?String(lufs,1)+" LUFS":"-- LUFS",out.removeFromTop(37),Justification::centredLeft);
  auto meter=[&](const char* name,float gain){auto row=out.removeFromTop(37);g.setFont(11.f);g.setColour(PulseTheme::muted);g.drawText(name,row.removeFromLeft(52),Justification::centredLeft);auto dbVal=Decibels::gainToDecibels(gain,-100.f);auto value=row.removeFromRight(58);g.drawText(online?String(dbVal,1)+" dB":"--",value,Justification::centredRight);auto bar=row.reduced(6,13);g.setColour(PulseTheme::border);g.fillRoundedRectangle(bar.toFloat(),2);if(online){g.setColour(PulseTheme::cyan);g.fillRoundedRectangle(bar.withWidth(jlimit(0,bar.getWidth(),roundToInt((dbVal+60.f)/60.f*bar.getWidth()))).toFloat(),2);}};
  meter("Left",e.masterLeft.load());meter("Right",e.masterRight.load());
  auto peakRow=out.removeFromTop(24);g.setFont(11.f);g.setColour(PulseTheme::muted);g.drawText("True peak estimate",peakRow.removeFromLeft(peakRow.getWidth()*70/100),Justification::centredLeft);g.setColour(PulseTheme::text);g.drawText(online?String(Decibels::gainToDecibels(e.estimatedTruePeak.load(),-100.f),1)+" dBTP":"--",peakRow,Justification::centredRight);
  auto help=assistanceRect.reduced(12);help.removeFromTop(48);g.setColour(PulseTheme::cyan.withAlpha(.14f));g.fillRoundedRectangle(help.removeFromTop(32).toFloat(),3);g.setColour(PulseTheme::cyan);g.setFont(11.f);g.drawText("Manual approval for suggested changes",assistanceRect.reduced(22).withY(assistanceRect.getY()+48).withHeight(30),Justification::centredLeft);
  help.removeFromTop(70);g.setColour(PulseTheme::muted);
  auto autoLine=help.removeFromTop(20);g.drawText("Automatic master",autoLine.removeFromLeft(autoLine.getWidth()*70/100),Justification::centredLeft);g.drawText("Manual",autoLine,Justification::centredRight);
  auto safetyLine=help.removeFromTop(20);g.drawText("Peak safety",safetyLine.removeFromLeft(safetyLine.getWidth()*70/100),Justification::centredLeft);g.setColour(e.limiterEnabled.load()?PulseTheme::cyan:PulseTheme::muted);g.drawText(e.limiterEnabled.load()?"Limiter enabled":"Limiter bypassed",safetyLine,Justification::centredRight);
 }
 void resized() override{
  auto r=getLocalBounds().reduced(4);auto upper=r.removeFromTop(std::min(270,std::max(200,r.getHeight()*42/100)));auto upperLeft=upper.removeFromLeft(upper.getWidth()*51/100);chainRect=upperLeft.reduced(2);outputRect=upper.reduced(2);auto lowerLeft=r.removeFromLeft(r.getWidth()*51/100);effectsRect=lowerLeft.reduced(2);assistanceRect=r.reduced(2);
  title.setVisible(false);auto actions=chainRect.reduced(10).removeFromBottom(34);fx.setBounds(actions.removeFromLeft(actions.getWidth()/3).reduced(2));limit.setBounds(actions.removeFromLeft(actions.getWidth()/2).reduced(2));reset.setBounds(actions.reduced(2));
  auto effects=effectsRect.reduced(12);effects.removeFromTop(35);bus.setBounds(effects.removeFromTop(28));effects.removeFromTop(4);for(int i=0;i<8;++i){auto line=effects.removeFromTop(std::max(18,std::min(30,effects.getHeight()/(8-i))));labels[i].setBounds(line.removeFromLeft(std::min(145,line.getWidth()/2)));controls[i].setBounds(line);}
  auto assist=assistanceRect.reduced(12);assist.removeFromTop(88);metrics.setBounds(assist.removeFromTop(28));advice.setBounds(assist.removeFromTop(33));assist.removeFromTop(42);apply.setBounds(assist.removeFromTop(29));
 }
};
