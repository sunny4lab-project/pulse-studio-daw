#pragma once
#include "AudioEngine.h"
#include "AutoMixControl.h"
#include "ChannelColourUI.h"
#include "UI/VerticalStereoMeter.h"
#include "UI/InsertButton.h"
struct ColourNameLabel : juce::Label {
 std::function<void()> openColours,onSelect;
 void mouseDown(const juce::MouseEvent& ev) override {
  if(ev.mods.isPopupMenu()){if(openColours)openColours();return;}
  if(onSelect)onSelect();juce::Label::mouseDown(ev);
 }
};
class Strip : public Component {
public:
 bool detailed=false,selected=false; std::function<void(Strip&)> onContext,onSelect; Channel& c; ColourNameLabel name;Label panText; ComboBox group, input, rightInput, role; Slider gain,pan,hp,ratio; TextButton lock{"Lock"}, apply{"Apply"}; Label advice; float anchor=0.25f, envelope=0; int currentMode=1,currentProfile=1;bool speechPresent=false,manualOverride=false; TextButton mute{"M"},solo{"S"},fx{"+ Insert"},fx2{"+ Insert"};const pulse::InsertRack* displayRack=nullptr;std::function<void(Strip&)> onFX;
 Strip(Channel& s,int i):c(s){name.openColours=[this]{if(onContext)onContext(*this);else openChannelColourMenu(name,c);};name.onSelect=[this]{if(onSelect)onSelect(*this);};name.setText("IN "+String(i+1),dontSendNotification); name.setEditable(false,true,false); for(int b=0;b<B;++b)group.addItem(busName(b),b+1);group.setSelectedId(4);group.onChange=[this]{c.bus=group.getSelectedId()-1;};addAndMakeVisible(group);input.addItem("None",1);input.setSelectedId(1,dontSendNotification);input.onChange=[this]{c.source=input.getSelectedId()-2;};addAndMakeVisible(input);rightInput.addItem("Mono",1);rightInput.setSelectedId(1);rightInput.onChange=[this]{c.rightSource=rightInput.getSelectedId()-2;};addAndMakeVisible(rightInput);for(auto label:{"General","Lead vocal","Speech","Backing vocal","Drums","Bass","Keys / guitar"})role.addItem(label,role.getNumItems()+1);role.setSelectedId(1);role.onChange=[this]{c.mixRole=role.getSelectedId();repaint();};addAndMakeVisible(role); name.setFont(Font(10.f,Font::bold));name.setColour(Label::textColourId,Colour(0xffd9e0e7));name.setTooltip("Right-click for track actions and routing; double-click to rename");name.setJustificationType(Justification::centred);panText.setFont(Font(10.f));panText.setJustificationType(Justification::centred);panText.setColour(Label::textColourId,Colour(0xff94a3b8));addAndMakeVisible(panText); addAndMakeVisible(name);for(auto* button:{&fx,&fx2}){addAndMakeVisible(button);button->setTooltip("Open this channel insert rack");button->onClick=[this]{if(onFX)onFX(*this);};} for(auto* b:{&mute,&solo}){addAndMakeVisible(b);b->setClickingTogglesState(true);} mute.setColour(TextButton::buttonOnColourId,Colour(0xffa83240)); solo.setColour(TextButton::buttonOnColourId,Colour(0xff967322)); mute.setToggleState(true,dontSendNotification); mute.onClick=[this]{c.mute=mute.getToggleState();}; solo.onClick=[this]{c.solo=solo.getToggleState();}; gain.setSliderStyle(Slider::LinearVertical); gain.setRange(-60,3.52,0.01);gain.setSkewFactorFromMidPoint(-12);gain.setValue(Decibels::gainToDecibels(c.gain.load()));gain.setNumDecimalPlacesToDisplay(1);gain.setTextValueSuffix(" dB");gain.setTextBoxStyle(Slider::TextBoxBelow,false,54,18);gain.setDoubleClickReturnValue(true,0.0);gain.getProperties().set("pulseCompactFader",true);gain.onValueChange=[this]{c.gain=Decibels::decibelsToGain((float)gain.getValue(),-60.f);anchor=c.gain.load();if(currentMode==3||currentMode==4){manualOverride=true;lock.setToggleState(true,dontSendNotification);}}; lock.setClickingTogglesState(true);lock.onClick=[this]{if(!lock.getToggleState())manualOverride=false;}; lock.setColour(TextButton::buttonOnColourId,Colour(0xff967322)); addAndMakeVisible(lock); addAndMakeVisible(apply); addAndMakeVisible(advice); advice.setFont(Font(11.f)); advice.setJustificationType(Justification::centred); apply.onClick=[this]{if(apply.isEnabled() && anchor>=0.001f) setAuto(suggest());}; pan.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);pan.setRange(-1,1,0.01);pan.setValue(0);pan.setTextBoxStyle(Slider::NoTextBox,false,0,0);pan.onValueChange=[this]{c.pan=(float)pan.getValue();};addAndMakeVisible(gain);addAndMakeVisible(pan); for(auto* k:{&hp,&ratio}){k->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);k->setTextBoxStyle(Slider::TextBoxBelow,false,65,16);addAndMakeVisible(k);} hp.setRange(0,250,1);hp.setTextValueSuffix(" Hz");hp.onValueChange=[this]{c.hp=(float)hp.getValue();};ratio.setRange(1,8,0.1);ratio.setValue(1);ratio.setTextValueSuffix(":1");ratio.onValueChange=[this]{c.ratio=(float)ratio.getValue();};}
 float suggest() const {return pulse::AutoMixControl::propose(anchor,envelope,role.getSelectedId(),currentProfile,speechPresent);}
 void setAuto(float v){c.gain=v; gain.setValue(Decibels::gainToDecibels(v,-60.f),dontSendNotification);}
 void updateAuto(int mode,bool active,int profile,bool speechActive){
  currentMode=mode;currentProfile=profile;speechPresent=speechActive;
  float p=c.pan.load();panText.setText(std::abs(p)<0.01f?String("C"):(p<0?String("L "):String("R "))+String((int)std::round(std::abs(p)*100)),dontSendNotification);
  envelope=.85f*envelope+.15f*c.peak.load();
  bool eligible=active&&!c.mute.load()&&!lock.getToggleState()&&anchor>=.001f&&envelope>.0032f&&c.peak.load()>.0032f;
  apply.setEnabled((mode==2||mode==4)&&eligible);
  if(!eligible||mode==1){advice.setText(manualOverride?"Manual hold":lock.getToggleState()?"Locked":c.mute.load()?"Muted":!active?"Paused":mode==1?"Manual":anchor<.001f?"Fader off":"No signal",dontSendNotification);return;}
  float target=suggest(),current=std::max(.001f,c.gain.load());
  float delta=20.f*std::log10(target/current);
  advice.setText((mode==3?String("Auto "):String())+String(delta,1)+" dB",dontSendNotification);
  if((mode==3||mode==4)&&!gain.isMouseButtonDown()){
   auto next=pulse::AutoMixControl::ride(current,target,mode==4);
   if(std::abs(next-current)>.000001f)setAuto(next);
  }
 }
 StringArray displayedInputs;
 bool inputsInitialised=false;
 void refreshInputs(const StringArray& names,bool force=false){
  if(!force&&inputsInitialised&&names==displayedInputs)return;
  inputsInitialised=true;displayedInputs=names;int count=names.size(),l=c.source.load(),r=c.rightSource.load();
  input.clear(dontSendNotification);rightInput.clear(dontSendNotification);
  input.addItem("None",1);rightInput.addItem("Mono",1);
  for(int j=0;j<count;++j){input.addItem(names[j],j+2);rightInput.addItem("R: "+names[j],j+2);}
  if(l>=count)input.addItem("Input slot "+String(l+1)+" (inactive)",l+2);
  if(r>=count)rightInput.addItem("Input slot "+String(r+1)+" (inactive)",r+2);
  input.setSelectedId(l+2,dontSendNotification);rightInput.setSelectedId(r+2,dontSendNotification);
 }
 void refreshInserts(){if(displayRack){pulseRefreshInsertButton(fx,*displayRack,0);pulseRefreshInsertButton(fx2,*displayRack,1);}}
 void setDetailed(bool v){detailed=v;for(auto* x:std::array<Component*,6>{&input,&rightInput,&role,&group,&hp,&ratio})x->setVisible(v);lock.setVisible(v);apply.setVisible(v);advice.setVisible(v);resized();repaint();}
 void mouseDown(const MouseEvent& ev) override {if(ev.mods.isPopupMenu()){if(onContext)onContext(*this);}else if(onSelect)onSelect(*this);}
 void paint(Graphics& g) override {
  auto bounds=getLocalBounds().toFloat().reduced(1);
  auto top=selected?Colour(0xff353e39):Colour(0xff2b3036);
  auto bottom=selected?Colour(0xff222b28):Colour(0xff1e2227);
  if(PulseTheme::lowGraphics)g.setColour(selected?Colour(0xff29332b):Colour(0xff262a30));
  else g.setGradientFill(ColourGradient(top,bounds.getCentreX(),bounds.getY(),bottom,bounds.getCentreX(),bounds.getBottom(),false));
  g.fillRoundedRectangle(bounds,5);
  g.setColour(selected?Colour(0xffc4f58a):Colour(0xff373e46));g.drawRoundedRectangle(bounds,5,selected?1.5f:1.f);
  auto inner=bounds.reduced(2.f);
  if(!PulseTheme::lowGraphics&&inner.getWidth()>8){
   g.setColour(Colours::white.withAlpha(0.09f));g.drawHorizontalLine((int)inner.getY(),inner.getX()+4,inner.getRight()-4);
   g.setColour(Colours::black.withAlpha(0.4f));g.drawHorizontalLine((int)inner.getBottom(),inner.getX()+4,inner.getRight()-4);
  }
  g.setColour(getChannelColour(c));g.fillRoundedRectangle(name.getBounds().toFloat().withHeight(3),1);if(c.recordArm.load()){g.setColour(Colour(0xfff35d67));g.fillEllipse(5.f,7.f,7.f,7.f);}
  PulseMeter::drawStereo(g,{getWidth()-19,gain.getY()+10,15,std::max(1,gain.getHeight()-37)},c.postL.load(),c.postR.load());
 }
 void resized() override {
  auto r=getLocalBounds().reduced(4);r.removeFromTop(1);name.setBounds(r.removeFromTop(25));r.removeFromTop(4);
  if(detailed){input.setBounds(r.removeFromTop(22));rightInput.setBounds(r.removeFromTop(22));role.setBounds(r.removeFromTop(22));group.setBounds(r.removeFromTop(22));}
  fx.setBounds(r.removeFromTop(20).reduced(2,1));fx2.setVisible(!detailed&&getHeight()>=250);if(fx2.isVisible())fx2.setBounds(r.removeFromTop(20).reduced(2,1));else fx2.setBounds(0,0,0,0);
  pan.setBounds(r.removeFromTop(detailed?30:32));panText.setBounds(r.removeFromTop(13));
  if(detailed){auto knobs=r.removeFromTop(48);hp.setBounds(knobs.removeFromLeft(knobs.getWidth()/2));ratio.setBounds(knobs);}
  auto buttons=r.removeFromBottom(21);mute.setBounds(buttons.removeFromLeft(buttons.getWidth()/2).reduced(1));solo.setBounds(buttons.reduced(1));
  if(detailed){auto tools=r.removeFromBottom(19);lock.setBounds(tools.removeFromLeft(tools.getWidth()/2).reduced(1));apply.setBounds(tools.reduced(1));advice.setBounds(r.removeFromBottom(15));}
  r.removeFromRight(18);gain.setBounds(r);
 }
};
