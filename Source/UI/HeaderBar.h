#pragma once
#include "EnterpriseTheme.h"
#include <array>
class HeaderBar : public juce::Component {
 class IconButton final : public juce::Button {
 public:
  enum Kind { home, reset, stop, play, record };
  explicit IconButton(Kind k,const juce::String& label):Button(label),kind(k){setTooltip(label);}
  void paintButton(juce::Graphics& g,bool hover,bool down)override{
   auto b=getLocalBounds().toFloat().reduced(.7f);bool on=getToggleState();g.setColour((on&&kind==play?juce::Colour(0xffc4f58a):on?PulseTheme::active:juce::Colour(0xff202328)).brighter(down?.15f:hover?.07f:0.f));g.fillRoundedRectangle(b,kind==home?7.f:4.f);g.setColour(on||hover||kind==home?PulseTheme::cyan:PulseTheme::border);g.drawRoundedRectangle(b,kind==home?7.f:4.f,.8f);
   auto c=b.getCentre();g.setColour(kind==record?juce::Colour(0xfffb7185):on&&kind==play?juce::Colour(0xff20271b):on||kind==home?juce::Colour(0xffc4f58a):PulseTheme::text);
   juce::Path p;if(kind==home){p.startNewSubPath(c.x-10,c.y);p.lineTo(c.x-5,c.y);p.lineTo(c.x-2,c.y-7);p.lineTo(c.x+1,c.y+7);p.lineTo(c.x+5,c.y-4);p.lineTo(c.x+7,c.y);p.lineTo(c.x+11,c.y);g.strokePath(p,juce::PathStrokeType(1.7f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));}
   else if(kind==reset){g.fillRect(c.x-6,c.y-5,1.5f,10.f);p.addTriangle(c.x+5,c.y-5,c.x-3,c.y,c.x+5,c.y+5);g.fillPath(p);}
   else if(kind==stop)g.fillRect(c.x-4,c.y-4,8.f,8.f);
   else if(kind==play){p.addTriangle(c.x-4,c.y-6,c.x-4,c.y+6,c.x+6,c.y);g.fillPath(p);}
   else g.fillEllipse(c.x-3.7f,c.y-3.7f,7.4f,7.4f);
  }
 private: Kind kind;
 };
 juce::Label *title=nullptr,*subtitle=nullptr,*metrics=nullptr,*time=nullptr;
 std::array<juce::TextButton*,7> controls{};
 IconButton logo{IconButton::home,"Application and device menu"},reset{IconButton::reset,"Return to start"},stop{IconButton::stop,"Stop"},play{IconButton::play,"Play"},record{IconButton::record,"Record stereo WAV / stop recording"};
 juce::TextButton loop{"Loop"},click{"CLICK"},arr{"Arrangement"},mix{"Mixer"},stage{"Live"},ai{"AI Engineer"},files{"Files"},liveState{"LIVE OFF"};
 juce::ComboBox meter;juce::TextEditor tempo;juce::Label bpmLabel,tcLabel,beatLabel,beat,sessionName,sessionCaption;
 juce::Rectangle<int> lcd,deck,outputMeter;float outputPeak=0.f;int currentWorkspace=0,sidebarMode=1,monitorMode=1;bool fileOpen=false;
 static void invoke(juce::TextButton* b){if(b&&b->onClick)b->onClick();}
 void menu(){
  juce::PopupMenu m;m.addItem(1,"Audio device setup");m.addItem(2,"Import audio");m.addItem(3,"Stop recording");m.addSeparator();m.addItem(4,sidebarMode==2?"Show navigation":"Change navigation size");m.addItem(5,"Change monitor size");m.addItem(6,"Save project");m.addItem(7,"Load project");m.addItem(8,"Master plugin library");
  juce::Component::SafePointer<HeaderBar> self(this);m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&logo),[self](int id){if(!self)return;switch(id){case 1:invoke(self->controls[0]);break;case 2:invoke(self->controls[1]);break;case 3:invoke(self->controls[5]);break;case 4:if(self->onSidebarToggle)self->onSidebarToggle();break;case 5:if(self->onMonitorToggle)self->onMonitorToggle();break;case 6:if(self->onSave)self->onSave();break;case 7:if(self->onLoad)self->onLoad();break;case 8:if(self->onMasterFX)self->onMasterFX();break;}});
 }
 void applyTempo(){int n=juce::jlimit(40,240,tempo.getText().getIntValue());tempo.setText(juce::String(n),false);if(onTempo)onTempo(n);}
public:
 std::function<void()> onSidebarToggle,onMonitorToggle,onFilesToggle,onSave,onLoad,onMasterFX,onReset;
 std::function<void(int)> onWorkspace,onTempo,onMeter;
 std::function<void(bool)> onLoop,onClick;
 void setFilesOpen(bool open){files.setToggleState(open,juce::dontSendNotification);}
 void setMonitorMode(int m){monitorMode=m;}
 void setSidebarMode(int m){sidebarMode=m;}
 void setWorkspace(int w){currentWorkspace=w;arr.setToggleState(w==7,juce::dontSendNotification);mix.setToggleState(w==2,juce::dontSendNotification);stage.setToggleState(w==1,juce::dontSendNotification);ai.setToggleState(w==8,juce::dontSendNotification);}
 void updateTransport(bool playing,bool recording,bool looping,bool clicking,bool live,double seconds,int bpm,int beats,float peak=0.f){
  if(subtitle)sessionName.setText(subtitle->getText().upToFirstOccurrenceOf(" | ",false,false),juce::dontSendNotification);
  const float safePeak=std::isfinite(peak)?std::max(0.f,peak):0.f;if(std::abs(safePeak-outputPeak)>.001f){outputPeak=safePeak;repaint(outputMeter);}
  play.setToggleState(playing,juce::dontSendNotification);record.setToggleState(recording,juce::dontSendNotification);loop.setToggleState(looping,juce::dontSendNotification);click.setToggleState(clicking,juce::dontSendNotification);liveState.setToggleState(live,juce::dontSendNotification);liveState.setButtonText(live?"LIVE ON":"LIVE OFF");
  if(!tempo.hasKeyboardFocus(true))tempo.setText(juce::String(bpm),false);if(!meter.isPopupActive())meter.setSelectedId(beats,juce::dontSendNotification);
  auto ms=(juce::int64)std::max(0.0,seconds*1000.0);auto pad=[](juce::int64 v,int n){return juce::String(v).paddedLeft('0',n);};
  if(time)time->setText(pad(ms/3600000,2)+":"+pad(ms/60000%60,2)+":"+pad(ms/1000%60,2)+"."+pad(ms%1000,3),juce::dontSendNotification);
  double position=std::max(0.0,seconds)*bpm/60.0;auto whole=(juce::int64)position;beat.setText(juce::String(whole/std::max(1,beats)+1)+"."+juce::String(whole%std::max(1,beats)+1)+"."+juce::String((int)((position-whole)*960)+1),juce::dontSendNotification);
 }
 void bind(juce::Label& t,juce::Label& sub,juce::Label& m,juce::Label& clock,std::array<juce::TextButton*,7> buttons){
  title=&t;subtitle=&sub;metrics=&m;time=&clock;controls=buttons;
  for(auto* label:{&sessionName,&sessionCaption})addChildComponent(*label);
  PulseTheme::style(sessionName,17,true);
  PulseTheme::style(sessionCaption,9,false,PulseTheme::railCaption);
  sessionCaption.setText("PROJECT",juce::dontSendNotification);
  for(auto* l:{title,subtitle,time})addAndMakeVisible(l);addChildComponent(*metrics);metrics->setVisible(false);for(auto* b:controls){addChildComponent(*b);b->setVisible(false);}
  for(auto* c:std::array<juce::Component*,20>{&logo,&reset,&stop,&play,&record,&loop,&click,&arr,&mix,&stage,&ai,&files,&liveState,&meter,&tempo,&bpmLabel,&tcLabel,&beatLabel,&beat,metrics})addAndMakeVisible(c);metrics->setVisible(false);
  PulseTheme::style(t,16,true);PulseTheme::style(sub,10,false,PulseTheme::muted);PulseTheme::style(clock,14,true);
  clock.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(),14.f,juce::Font::bold));beat.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(),14.f,juce::Font::bold));beat.setColour(juce::Label::textColourId,PulseTheme::cyan);
  tcLabel.setText("TIMECODE",juce::dontSendNotification);beatLabel.setText("BAR.BEAT.TICK",juce::dontSendNotification);bpmLabel.setText("BPM",juce::dontSendNotification);for(auto* l:{&tcLabel,&beatLabel,&bpmLabel})PulseTheme::style(*l,10,false,PulseTheme::muted);
  tempo.setInputRestrictions(3,"0123456789");tempo.setText("120",false);tempo.setJustification(juce::Justification::centred);tempo.onReturnKey=[this]{applyTempo();tempo.giveAwayKeyboardFocus();};tempo.onFocusLost=[this]{applyTempo();};
  for(int n:{2,3,4,5,6,7})meter.addItem(juce::String(n)+"/4",n);meter.setSelectedId(4,juce::dontSendNotification);meter.onChange=[this]{if(onMeter)onMeter(meter.getSelectedId());};meter.setTooltip("Project quarter-note beats per bar");
  logo.onClick=[this]{menu();};reset.onClick=[this]{if(onReset)onReset();};stop.onClick=[this]{invoke(controls[3]);};play.onClick=[this]{invoke(controls[2]);};record.onClick=[this]{invoke(record.getToggleState()?controls[5]:controls[4]);};
  loop.setClickingTogglesState(true);loop.setTooltip("Repeat loaded arrangement or audio at end of playback");loop.onClick=[this]{if(onLoop)onLoop(loop.getToggleState());};click.setClickingTogglesState(true);click.setTooltip("Playback metronome on main master, not broadcast");click.onClick=[this]{if(onClick)onClick(click.getToggleState());};
  arr.onClick=[this]{if(onWorkspace)onWorkspace(7);};mix.onClick=[this]{if(onWorkspace)onWorkspace(2);};stage.onClick=[this]{if(onWorkspace)onWorkspace(1);};ai.onClick=[this]{if(onWorkspace)onWorkspace(8);};files.onClick=[this]{if(onFilesToggle)onFilesToggle();};liveState.onClick=[this]{if(controls[6]){controls[6]->setToggleState(!controls[6]->getToggleState(),juce::dontSendNotification);invoke(controls[6]);}};liveState.setTooltip("Enable or disable live hardware input monitoring");
 }
 static int preferredHeight(int width){return width<1000?92:PulseTheme::studioBarHeight+PulseTheme::transportHeight;}
 void paint(juce::Graphics& g)override{
  const int split=getWidth()<1000?43:PulseTheme::studioBarHeight;
  g.fillAll(PulseTheme::bgPrimary);g.setColour(PulseTheme::header);g.fillRect(0,0,getWidth(),split);
  g.setColour(juce::Colour(0xff34383f));g.drawHorizontalLine(split-1,0,(float)getWidth());g.drawHorizontalLine(getHeight()-1,0,(float)getWidth());
  g.setColour(PulseTheme::transportDeck);g.fillRoundedRectangle(deck.toFloat(),7);
  if(getWidth()<1000)g.fillRoundedRectangle(lcd.toFloat(),5);
  if(!outputMeter.isEmpty()){auto a=outputMeter.reduced(3,5);auto label=a.removeFromRight(std::min(56,a.getWidth()/2));g.setFont(10.f);g.setColour(PulseTheme::text);g.drawFittedText(juce::String(juce::Decibels::gainToDecibels(outputPeak,-60.f),1)+" dBFS",label,juce::Justification::centredRight,1);const float db=juce::Decibels::gainToDecibels(outputPeak,-60.f);int count=std::min(28,a.getWidth()/4);for(int i=0;i<count;++i){float threshold=-60.f+60.f*(i+1)/std::max(1,count);g.setColour(db>=threshold?juce::Colour(i>=count-2?0xffefb379:0xffc4f58a):juce::Colour(0xff343a36));g.fillRoundedRectangle((float)a.getX()+i*4,(float)a.getCentreY()-6,3.f,12.f,1.f);}}
 }
 void resized()override{
  if(!title)return;
  const bool wide=getWidth()>=1000;
  auto r=getLocalBounds();
  auto first=r.removeFromTop(wide?PulseTheme::studioBarHeight:43).reduced(wide?24:8,4);
  r=r.reduced(wide?24:8,wide?16:4);
  auto place=[&](juce::Component& c,juce::Rectangle<int>& a,int w,int h=28){auto q=a.removeFromLeft(std::min(w,a.getWidth()));if(q.getWidth()<5||q.getHeight()<5){c.setBounds(0,0,0,0);return;}c.setBounds(q.reduced(2,0).withSizeKeepingCentre(q.getWidth()-4,std::min(h,q.getHeight())));};
  auto brand=first.removeFromLeft(std::min(218,first.getWidth()/3));logo.setBounds(brand.removeFromLeft(35).withSizeKeepingCentre(32,32));brand.removeFromLeft(7);title->setBounds(brand.withSizeKeepingCentre(brand.getWidth(),30));
  auto shortcuts=first.removeFromRight(std::min(398,first.getWidth()));place(liveState,shortcuts,82);place(files,shortcuts,42);place(arr,shortcuts,86);place(mix,shortcuts,48);place(stage,shortcuts,43);place(ai,shortcuts,76);
  subtitle->setBounds(first.reduced(4,0));
  auto second=r;
  sessionName.setVisible(wide);sessionCaption.setVisible(wide);
  if(wide){
   auto project=second.removeFromLeft(194).reduced(0,3);
   sessionCaption.setBounds(project.removeFromTop(14));
   sessionName.setBounds(project.removeFromTop(24));
  }
  beat.setFont(PulseTheme::font(wide?29.f:14.f));
  deck=second.removeFromLeft(std::min(wide?216:184,second.getWidth()/3)).reduced(1,2);auto controlsArea=deck.reduced(5,1);for(auto* b:{&reset,&stop,&play,&record})place(*b,controlsArea,wide?36:30,wide?34:28);place(loop,controlsArea,wide?60:48);
  second.removeFromLeft(8);lcd=second.removeFromLeft(std::min(218,second.getWidth()/3)).reduced(1,1);auto inner=lcd.reduced(6,3);auto tc=inner.removeFromLeft(std::min(112,inner.getWidth()*3/5));tcLabel.setBounds(tc.removeFromTop(12));time->setBounds(tc);beatLabel.setBounds(inner.removeFromTop(12));beat.setBounds(inner);
  second.removeFromLeft(8);place(tempo,second,50);place(bpmLabel,second,30);place(meter,second,68);place(click,second,52);outputMeter=second.reduced(2,0);
  repaint();
 }
};
