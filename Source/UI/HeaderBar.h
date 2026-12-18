#pragma once
#include "EnterpriseTheme.h"
#include "ChromeCache.h"
#include "DesignBridge/FigmaParts.h"
#include <array>
// Approved shell header (design/approved-ui/main-mixer.png): brand, project menu, icon transport, timecode, tempo,
// Sections and Settings in one 54 px row spanning the window. Window controls stay OS-native.
// Controls the image does not show stay reachable: Return to start, loop, click and time signature in the tempo menu,
// the file browser in Sections, the engine status as a status dot (tooltip), bar.beat.tick by clicking the timecode.
class HeaderBar : public juce::Component, public juce::TooltipClient {
 class IconButton final : public juce::Button {
 public:
  enum Kind { logo, reset, stop, play, record, loop, gear, sections, chevron };
  explicit IconButton(Kind k,const juce::String& label):Button(label),kind(k){setTooltip(label);setTitle(label);setWantsKeyboardFocus(true);}
  juce::String caption;   // project name / BPM text drawn before a chevron, or the Sections label
  float textScale=1.f;    // approved header typography grows with the window (design/approved-ui at 1672 px)
  bool figma=false;const pulse::bridge::Text* captionStyle=nullptr;   // Pulse Design Bridge: drawn from the Figma header 4:61
  void paintFigma(juce::Graphics& g,bool hover,bool down){
   namespace B=pulse::bridge;namespace L=pulse::figma::layout::header;auto b=getLocalBounds().toFloat();const bool on=getToggleState();const auto ink=B::iconInk(hover,false);
   auto centred=[&](const B::Box& x){return juce::Rectangle<float>(x.w,x.h).withCentre(b.getCentre());};
   if(kind==sections){B::paintStyle(g,pulse::figma::style::sectionsButton,b,pulse::bridge::resolve(pulse::figma::style::sectionsButton.fills[0]).brighter(down?.08f:hover?.04f:0.f),on?B::token(B::Tok::accent):juce::Colour());
    pulse::figma::icon::sliders(g,L::sectionsIcon.f(),ink);B::drawText(g,caption,pulse::figma::text::sectionsLabel,L::sectionsText.f());
    if(hasKeyboardFocus(false)){g.setColour(B::token(B::Tok::accent));g.drawRoundedRectangle(b.reduced(1.5f),7.f,1.2f);}return;}
   if(kind==chevron){if(hover||down){g.setColour(B::token(B::Tok::selection).withAlpha(down?.9f:.55f));g.fillRoundedRectangle(b.reduced(1.f),6.f);}
    // Figma 4:69/4:70 and 4:79/4:80: text box and chevron at their design offsets from the text's left edge (header
    // coordinates, so relative to this button's top); a longer caption pushes the chevron right, never over the text.
    const bool isTempo=captionStyle==&pulse::figma::text::tempo;const auto& tb=isTempo?L::tempo:L::project;const auto& cb=isTempo?L::tempoChevron:L::projectChevron;
    const auto& style=captionStyle!=nullptr?*captionStyle:pulse::figma::text::project;const float textW=(float)juce::GlyphArrangement::getStringWidth(B::font(style),caption);
    const float chevX=std::min(b.getRight()-cb.w,std::max(cb.x-tb.x,textW+4.f));const auto chev=juce::Rectangle<float>(chevX,cb.y-(float)getY(),cb.w,cb.h);
    B::drawText(g,caption,style,juce::Rectangle<float>(0.f,tb.y-(float)getY(),std::max(chevX-4.f,std::min(tb.w,b.getWidth())),tb.h));pulse::figma::icon::chevron(g,chev,ink);
    if(hasKeyboardFocus(false)){g.setColour(B::token(B::Tok::accent));g.drawRoundedRectangle(b.reduced(1.5f),6.f,1.2f);}return;}
   if(hover||down){g.setColour(B::token(B::Tok::selection).withAlpha(down?.9f:.55f));g.fillRoundedRectangle(b.reduced(1.f),6.f);}
   if(hasKeyboardFocus(false)){g.setColour(B::token(B::Tok::accent));g.drawRoundedRectangle(b.reduced(1.5f),6.f,1.2f);}
   switch(kind){
    case logo:pulse::figma::icon::logo(g,centred(L::logo),ink);break;
    case stop:B::paintStyle(g,pulse::figma::style::stop,centred(L::stop),on?B::token(B::Tok::text):B::resolve(pulse::figma::style::stop.fills[0]).brighter(hover?.15f:0.f));break;
    case play:pulse::figma::icon::play(g,centred(L::play),on?B::token(B::Tok::accent):ink);break;
    case record:{const auto c=centred(L::record);B::paintStyle(g,pulse::figma::style::record,c,on?B::token(B::Tok::red).brighter(.25f):juce::Colour());if(on){g.setColour(B::token(B::Tok::red).withAlpha(.35f));g.drawEllipse(c.expanded(3.f),1.5f);}break;}
    case gear:pulse::figma::icon::gear(g,centred(L::gear),on?B::token(B::Tok::accent):ink);break;
    default:break;
   }
  }
  void paintButton(juce::Graphics& g,bool hover,bool down)override{
   if(figma){paintFigma(g,hover,down);return;}
   auto b=getLocalBounds().toFloat();const bool on=getToggleState();
   const juce::Colour ink=PulseTheme::icon.brighter(hover?.15f:0.f);
   if(kind==sections){auto box=b.reduced(.5f);g.setColour(PulseTheme::panel.brighter(down?.08f:hover?.04f:0.f));g.fillRoundedRectangle(box,6.f);g.setColour(on?PulseTheme::accent:PulseTheme::border.brighter(.15f));g.drawRoundedRectangle(box,6.f,1.f);
    auto r=b.reduced(12.f,0.f);auto ic=r.removeFromLeft(20.f).withSizeKeepingCentre(18.f,16.f);g.setColour(ink);
    for(int i=0;i<3;++i){const float y=ic.getY()+2.f+(float)i*6.f;g.drawLine(ic.getX(),y,ic.getRight(),y,1.3f);const float x=ic.getX()+(i==1?13.f:5.f);g.setColour(PulseTheme::panel);g.fillEllipse(x-2.6f,y-2.6f,5.2f,5.2f);g.setColour(ink);g.drawEllipse(x-2.6f,y-2.6f,5.2f,5.2f,1.2f);}
    r.removeFromLeft(8.f);g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(15.f*textScale));g.drawFittedText(caption,r.toNearestInt(),juce::Justification::centredLeft,1);
    if(hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawRoundedRectangle(b.reduced(1.5f),6.f,1.2f);}return;}
   if(hover||down||(on&&kind==loop)){g.setColour(on&&kind==loop?PulseTheme::selection:PulseTheme::selection.withAlpha(down?.9f:.55f));g.fillRoundedRectangle(b.reduced(1.f),6.f);}
   if(hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawRoundedRectangle(b.reduced(1.5f),6.f,1.2f);}
   auto c=b.getCentre();juce::Path p;
   switch(kind){
    case logo:{g.setColour(PulseTheme::text);const float hs[]={3.f,9.f,15.f,9.f,3.f};for(int i=0;i<5;++i){const float x=c.x-10.f+(float)i*5.f;g.fillRoundedRectangle(x-1.f,c.y-hs[i]*.5f,2.f,hs[i],1.f);}break;}
    case reset:g.setColour(ink);g.fillRect(c.x-6,c.y-6,2.f,12.f);p.addTriangle(c.x+6,c.y-6,c.x-3,c.y,c.x+6,c.y+6);g.fillPath(p);break;
    case stop:g.setColour(on?PulseTheme::text:ink);g.fillRoundedRectangle(c.x-8,c.y-8,16.f,16.f,1.5f);break;
    case play:g.setColour(on?PulseTheme::accent:ink);p.addTriangle(c.x-7,c.y-9,c.x-7,c.y+9,c.x+9,c.y);g.fillPath(p);break;
    case record:g.setColour(PulseTheme::record.brighter(on?.25f:0.f));g.fillEllipse(c.x-9.f,c.y-9.f,18.f,18.f);if(on){g.setColour(PulseTheme::record.withAlpha(.35f));g.drawEllipse(c.x-12.f,c.y-12.f,24.f,24.f,1.5f);}break;
    case loop:{g.setColour(on?PulseTheme::accent:ink);juce::Path a;a.addRoundedRectangle(c.x-9.f,c.y-6.f,18.f,12.f,5.f);g.strokePath(a,juce::PathStrokeType(1.6f));juce::Path h;h.addTriangle(c.x+1.f,c.y-9.f,c.x+5.f,c.y-6.f,c.x+1.f,c.y-3.f);g.fillPath(h);break;}
    case gear:{g.setColour(on?PulseTheme::accent:ink);for(int k=0;k<8;++k){const float a=juce::MathConstants<float>::twoPi*(float)k/8.f;g.drawLine(c.x+std::cos(a)*7.f,c.y+std::sin(a)*7.f,c.x+std::cos(a)*10.5f,c.y+std::sin(a)*10.5f,3.f);}
     g.drawEllipse(c.x-7.5f,c.y-7.5f,15.f,15.f,1.7f);g.drawEllipse(c.x-3.f,c.y-3.f,6.f,6.f,1.5f);break;}
    case chevron:{auto r=b.reduced(4.f,0.f);auto arrow=r.removeFromRight(16.f).getCentre();g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(16.f*textScale));g.drawFittedText(caption,r.toNearestInt(),juce::Justification::centredLeft,1,.8f);
     g.setColour(ink);juce::Path v;v.startNewSubPath(arrow.x-5.f,arrow.y-2.5f);v.lineTo(arrow.x,arrow.y+2.5f);v.lineTo(arrow.x+5.f,arrow.y-2.5f);g.strokePath(v,juce::PathStrokeType(1.6f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));break;}
    case sections:break;
   }
  }
  Kind kind;
 };
 juce::Label *title=nullptr,*subtitle=nullptr,*metrics=nullptr,*time=nullptr;
 std::array<juce::TextButton*,6> controls{};
 IconButton logo{IconButton::logo,"Pulse Studio: application and device menu"},reset{IconButton::reset,"Return to start"},stop{IconButton::stop,"Stop"},play{IconButton::play,"Play"},record{IconButton::record,"Record stereo WAV / stop recording"},
  loopButton{IconButton::loop,"Loop: repeat the loaded arrangement or audio at the end of playback"},
  settings{IconButton::gear,"Settings (Ctrl/Cmd+,): audio devices, inputs, outputs, routing, MIDI, plug-ins, appearance and preferences"},
  sectionsButton{IconButton::sections,"Sections: choose which parts of this workspace are shown (display only, never audio)"},
  project{IconButton::chevron,"Project: save, load, master effect and bypass"},tempoMenu{IconButton::chevron,"Tempo, time signature, metronome and loop"},
  mixerMenu{IconButton::chevron,"Mixer: switch between the Main and Broadcast mixers (each keeps its own processing)"};
 juce::TextButton loop{"Loop"},click{"CLICK"},arr{"Arrangement"},mix{"Mixer"},stage{"Live"},ai{"AI Engineer"},files{"Files"};
 juce::Label engineState; // engine status only: no global LIVE mode (Phase 12). Drawn as a status dot.
 juce::ComboBox meter;juce::TextEditor tempo;juce::Label bpmLabel,tcLabel,beatLabel,beat,sessionName,sessionCaption;
 juce::Rectangle<int> lcd,deck,outputMeter,engineDot,brandText;std::array<int,4> dividers{-1,-1,-1,-1};float outputPeak=0.f;int currentWorkspace=0,sidebarMode=1,monitorMode=1;bool fileOpen=false,showBeats=false;
 juce::Colour engineColour{0xff8a96a2};
 static void invoke(juce::TextButton* b){if(b&&b->onClick)b->onClick();}
 void menu(){
  juce::PopupMenu m;m.addItem(1,"Audio device setup");m.addItem(2,"Import audio");m.addItem(3,"Stop recording");m.addSeparator();m.addItem(4,sidebarMode==2?"Show navigation":"Change navigation size");m.addItem(5,"Change monitor size");m.addItem(6,"Save project");m.addItem(7,"Load project");m.addItem(8,"Master plugin library");
  juce::Component::SafePointer<HeaderBar> self(this);m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&logo),[self](int id){if(!self)return;switch(id){case 1:invoke(self->controls[0]);break;case 2:invoke(self->controls[1]);break;case 3:invoke(self->controls[5]);break;case 4:if(self->onSidebarToggle)self->onSidebarToggle();break;case 5:if(self->onMonitorToggle)self->onMonitorToggle();break;case 6:if(self->onSave)self->onSave();break;case 7:if(self->onLoad)self->onLoad();break;case 8:if(self->onMasterFX)self->onMasterFX();break;}});
 }
 // Project actions (formerly Save / Load / Load FX / Bypass M1 on the rail).
 void projectMenu(){
  juce::PopupMenu m;m.addItem(1,"Save project...");m.addItem(2,"Load project...");m.addSeparator();
  m.addItem(3,"Load master effect...");m.addItem(4,"Bypass master effect",true,isMasterBypassed&&isMasterBypassed());
  m.addSeparator();m.addItem(5,"Export RC2-compatible copy...");m.addItem(6,"Make an RC2-compatible copy of a project file...");
  juce::Component::SafePointer<HeaderBar> self(this);m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&project),[self](int id){if(!self)return;switch(id){case 1:if(self->onSave)self->onSave();break;case 5:if(self->onExportRc2)self->onExportRc2();break;case 6:if(self->onConvertRc2)self->onConvertRc2();break;case 2:if(self->onLoad)self->onLoad();break;case 3:if(self->onMasterFX)self->onMasterFX();break;case 4:if(self->onBypassToggle)self->onBypassToggle();break;}});
 }
 // Tempo menu: the controls the approved header folds behind "120.00 BPM".
 void tempoMenuShow(){
  juce::PopupMenu m,sig;for(int n:{2,3,4,5,6,7})sig.addItem(100+n,juce::String(n)+"/4",true,meter.getSelectedId()==n);
  m.addItem(1,"Edit tempo...");m.addSubMenu("Time signature",sig);m.addSeparator();
  m.addItem(2,"Metronome click (main master, not broadcast)",true,click.getToggleState());m.addItem(3,"Loop playback",true,loop.getToggleState());
  m.addItem(4,"Return to start");m.addItem(5,showBeats?"Show timecode":"Show bar.beat.tick");
  juce::Component::SafePointer<HeaderBar> self(this);m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&tempoMenu),[self](int id){if(self&&id>0)self->tempoAction(id);});
 }
 void setLoop(bool on){loop.setToggleState(on,juce::dontSendNotification);loopButton.setToggleState(on,juce::dontSendNotification);if(onLoop)onLoop(on);}
 void applyTempo(){int n=juce::jlimit(40,240,tempo.getText().getIntValue());tempo.setText(juce::String(n),false);if(onTempo)onTempo(n);}
 int shownBpm=-1;
public:
 // Loop playback from another control (Live Performance repeat button): the same path as the header loop button.
 void setLoopFromApp(bool on){setLoop(on);}
 std::function<void()> onSidebarToggle,onMonitorToggle,onFilesToggle,onSave,onLoad,onMasterFX,onReset,onBypassToggle,onExportRc2,onConvertRc2,onSettings;
 std::function<void(juce::Component&)> onSections,onSectionsMenu;   // onSectionsMenu: right-click, the view actions (bridge)   // Main shows the workspace's Sections panel under this button
 std::function<bool()> isMasterBypassed;
 // Tempo menu actions (tests call these with the menu's ids: 1 edit tempo, 2 click, 3 loop, 4 return to start, 5 time display, 10n signature n/4).
 void tempoAction(int id){
  if(id>100){meter.setSelectedId(id-100,juce::sendNotificationSync);return;}
  switch(id){case 1:tempo.setVisible(true);resized();if(isShowing())tempo.grabKeyboardFocus();tempo.selectAll();break;
   case 2:click.setToggleState(!click.getToggleState(),juce::dontSendNotification);if(onClick)onClick(click.getToggleState());break;
   case 3:setLoop(!loop.getToggleState());break;
   case 4:if(onReset)onReset();break;case 5:showBeats=!showBeats;resized();break;default:break;}}
 void setSettingsOpen(bool open){settings.setToggleState(open,juce::dontSendNotification);}
 juce::Button& settingsButtonForTest(){return settings;}
 juce::Button& sectionsButtonForTest(){return sectionsButton;}
 juce::Button& loopButtonForTest(){return loopButton;}
 juce::Button& projectButtonForTest(){return project;}
 juce::Button& mixerMenuForTest(){return mixerMenu;}
 juce::Button& tempoButtonForTest(){return tempoMenu;}
 juce::Rectangle<int> brandTextForTest()const{return brandText;}
 bool showsBeatsForTest()const{return showBeats;}
 void setSectionsTitle(const juce::String& t){if(sectionsButton.caption!=t){sectionsButton.caption=t;sectionsButton.repaint();}}
 std::function<void(int)> onWorkspace,onTempo,onMeter;
 std::function<void(bool)> onLoop,onClick;
 void setFilesOpen(bool open){files.setToggleState(open,juce::dontSendNotification);}
 void setMonitorMode(int m){monitorMode=m;}
 void setSidebarMode(int m){sidebarMode=m;}
 void setWorkspace(int w){if(currentWorkspace!=w){currentWorkspace=w;resized();}arr.setToggleState(w==7,juce::dontSendNotification);mix.setToggleState(w==2,juce::dontSendNotification);stage.setToggleState(w==1,juce::dontSendNotification);ai.setToggleState(w==8,juce::dontSendNotification);}
 void updateTransport(bool playing,bool recording,bool looping,bool clicking,const juce::String& engineStatus,const juce::String& engineDetail,juce::Colour engineColourIn,double seconds,int bpm,int beats,float peak=0.f){
  if(subtitle){const auto n=subtitle->getText().upToFirstOccurrenceOf(" | ",false,false);if(project.caption!=n){project.caption=n;sessionName.setText(n,juce::dontSendNotification);resized();}}
  const float safePeak=std::isfinite(peak)?std::max(0.f,peak):0.f;outputPeak=safePeak;
  play.setToggleState(playing,juce::dontSendNotification);record.setToggleState(recording,juce::dontSendNotification);loop.setToggleState(looping,juce::dontSendNotification);loopButton.setToggleState(looping,juce::dontSendNotification);click.setToggleState(clicking,juce::dontSendNotification);
  if(engineState.getText()!=engineStatus||engineColour!=engineColourIn){engineState.setText(engineStatus,juce::dontSendNotification);engineColour=engineColourIn;repaint(engineDot.expanded(2));}
  engineState.setTooltip(engineStatus+(engineDetail.isNotEmpty()?" - "+engineDetail:juce::String()));engineTip=engineState.getTooltip()+(statusLine?"\n"+statusLine():juce::String());
  if(!tempo.hasKeyboardFocus(true))tempo.setText(juce::String(bpm),false);if(!meter.isPopupActive())meter.setSelectedId(beats,juce::dontSendNotification);
  if(bpm!=shownBpm){shownBpm=bpm;tempoMenu.caption=juce::String(bpm)+".00 BPM";tempoMenu.repaint();}
  auto ms=(juce::int64)std::max(0.0,seconds*1000.0);auto pad=[](juce::int64 v,int n){return juce::String(v).paddedLeft('0',n);};
  // Approved timecode HH:MM:SS:FF (30 frames per second display; the engine position is unchanged).
  if(time)time->setText(pad(ms/3600000,2)+":"+pad(ms/60000%60,2)+":"+pad(ms/1000%60,2)+":"+pad(ms%1000*30/1000,2),juce::dontSendNotification);
  double position=std::max(0.0,seconds)*bpm/60.0;auto whole=(juce::int64)position;beat.setText(juce::String(whole/std::max(1,beats)+1)+"."+juce::String(whole%std::max(1,beats)+1)+"."+juce::String((int)((position-whole)*960)+1),juce::dontSendNotification);
 }
 void bind(juce::Label& t,juce::Label& sub,juce::Label& m,juce::Label& clock,std::array<juce::TextButton*,6> buttons){
  title=&t;subtitle=&sub;metrics=&m;time=&clock;controls=buttons;
  for(auto* label:{&sessionName,&sessionCaption})addChildComponent(*label);
  addChildComponent(t);addChildComponent(sub);t.setVisible(false);sub.setVisible(false);addAndMakeVisible(clock);addChildComponent(*metrics);metrics->setVisible(false);for(auto* b:controls){addChildComponent(*b);b->setVisible(false);}
  for(auto* c:std::array<juce::Component*,9>{&settings,&logo,&stop,&play,&record,&loopButton,&project,&tempoMenu,&sectionsButton})addAndMakeVisible(c);
  addChildComponent(mixerMenu);mixerMenu.caption="Broadcast";
  mixerMenu.onClick=[this]{juce::PopupMenu m;m.addItem(1,"Main Mixer",true,currentWorkspace==2);m.addItem(2,"Broadcast Mixer",true,currentWorkspace==6);juce::Component::SafePointer<HeaderBar> self(this);
   m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&mixerMenu),[self](int id){if(self&&id>0&&self->onWorkspace)self->onWorkspace(id==1?2:6);});};
  addChildComponent(beat);
  // Kept (hidden) so existing callbacks, tests and keyboard paths keep working; reachable from the tempo menu.
  for(auto* c:std::array<juce::Component*,14>{&arr,&mix,&stage,&ai,&reset,&loop,&click,&files,&meter,&tempo,&bpmLabel,&tcLabel,&beatLabel,&engineState})addChildComponent(c);
  sectionsButton.caption="Sections";
  clock.setFont(PulseTheme::font(19.f));clock.setJustificationType(juce::Justification::centred);clock.setColour(juce::Label::textColourId,PulseTheme::text);
  clock.setTooltip("Timecode. Click to show bar.beat.tick.");clock.addMouseListener(this,false);
  beat.setFont(PulseTheme::font(19.f));beat.setJustificationType(juce::Justification::centred);beat.setColour(juce::Label::textColourId,PulseTheme::text);beat.setTooltip("Bar.beat.tick. Click to show timecode.");beat.addMouseListener(this,false);
  tcLabel.setText("TIMECODE",juce::dontSendNotification);beatLabel.setText("BAR.BEAT.TICK",juce::dontSendNotification);bpmLabel.setText("BPM",juce::dontSendNotification);for(auto* l:{&tcLabel,&beatLabel,&bpmLabel})PulseTheme::style(*l,10,false,PulseTheme::muted);
  tempo.setInputRestrictions(3,"0123456789");tempo.setText("120",false);tempo.setJustification(juce::Justification::centred);tempo.setFont(PulseTheme::font(16.f));tempo.setTooltip("Project tempo (40-240 BPM). Enter to apply.");
  tempo.onReturnKey=[this]{applyTempo();tempo.giveAwayKeyboardFocus();};tempo.onFocusLost=[this]{applyTempo();tempo.setVisible(false);};tempo.onEscapeKey=[this]{tempo.giveAwayKeyboardFocus();};
  for(int n:{2,3,4,5,6,7})meter.addItem(juce::String(n)+"/4",n);meter.setSelectedId(4,juce::dontSendNotification);meter.onChange=[this]{if(onMeter)onMeter(meter.getSelectedId());};meter.setTooltip("Project quarter-note beats per bar");
  logo.onClick=[this]{menu();};settings.onClick=[this]{if(onSettings)onSettings();};reset.onClick=[this]{if(onReset)onReset();};stop.onClick=[this]{invoke(controls[3]);};play.onClick=[this]{invoke(controls[2]);};record.onClick=[this]{invoke(record.getToggleState()?controls[5]:controls[4]);};
  loop.setClickingTogglesState(true);loop.setTooltip("Repeat loaded arrangement or audio at end of playback");loop.onClick=[this]{loopButton.setToggleState(loop.getToggleState(),juce::dontSendNotification);if(onLoop)onLoop(loop.getToggleState());};
  loopButton.onClick=[this]{setLoop(!loop.getToggleState());};
  click.setClickingTogglesState(true);click.setTooltip("Playback metronome on main master, not broadcast");click.onClick=[this]{if(onClick)onClick(click.getToggleState());};
  sectionsButton.onClick=[this]{if(juce::ModifierKeys::currentModifiers.isPopupMenu()&&onSectionsMenu)return;if(onSections)onSections(sectionsButton);};sectionsButton.addMouseListener(this,false);tempoMenu.onClick=[this]{tempoMenuShow();};
  arr.onClick=[this]{if(onWorkspace)onWorkspace(7);};mix.onClick=[this]{if(onWorkspace)onWorkspace(2);};stage.onClick=[this]{if(onWorkspace)onWorkspace(1);};ai.onClick=[this]{if(onWorkspace)onWorkspace(8);};files.onClick=[this]{if(onFilesToggle)onFilesToggle();};project.onClick=[this]{projectMenu();};files.setTooltip("Show or hide the file browser");
  engineState.setText("Audio Engine Disconnected",juce::dontSendNotification);
  project.caption="Untitled project";tempoMenu.caption="120.00 BPM";
 }
 std::function<void()> onEngine;std::function<juce::String()> statusLine;   // engine dot: opens Audio Devices (the status bar is optional in the approved shell)
 juce::String engineTip;juce::String getTooltip()override{return engineDot.expanded(6).contains(getMouseXYRelative())?engineTip+"\nClick for audio devices.":juce::String();}
 void mouseUp(const juce::MouseEvent& e)override{if(e.mouseWasClicked()&&e.eventComponent==&sectionsButton){if(e.mods.isPopupMenu()&&onSectionsMenu)onSectionsMenu(sectionsButton);return;}
  if(e.mouseWasClicked()&&(e.eventComponent==time||e.eventComponent==&beat))tempoAction(5);
  else if(e.mouseWasClicked()&&e.eventComponent==this&&engineDot.expanded(6).contains(e.getPosition())&&onEngine)onEngine();}
 float textScale=1.f,brandScale=1.f;   // approved header typography scale for this width
 static constexpr int rowHeight=54;
 static int preferredHeight(int){return rowHeight;}
 bool figmaLayout=false;pulse::bridge::HeaderGeometry figmaHeader;
 void paint(juce::Graphics& g)override{
  if(figmaLayout){pulse::bridge::paintHeader(g,getLocalBounds(),figmaHeader,dividers);if(!engineDot.isEmpty()){g.setColour(engineColour);g.fillEllipse(engineDot.toFloat());}return;}
  g.fillAll(PulseTheme::header);
  g.setColour(PulseTheme::bgPrimary.darker(.35f));g.drawHorizontalLine(getHeight()-1,0,(float)getWidth());
  g.setColour(PulseTheme::border);for(int x:dividers)if(x>=0)g.drawVerticalLine(x,15.f,(float)getHeight()-15.f);
  if(!brandText.isEmpty()){g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(19.f*brandScale,true));g.drawFittedText("Pulse Studio",brandText,juce::Justification::centredLeft,1);}
  if(!engineDot.isEmpty()){g.setColour(engineColour);g.fillEllipse(engineDot.toFloat());}
  pulse::bridge::paintWindowControls(g,figmaHeader);
 }
 juce::String engineTooltipForTest(){return engineState.getTooltip();}
 const pulse::bridge::HeaderGeometry& figmaHeaderForTest()const{return figmaHeader;}
 juce::Component& tempoMenuForTest(){return tempoMenu;}
 // Main window (Figma header, non-native frame): what the OS should do at p (header coordinates). Rectangles only:
 // this is called during system hit-testing (see Component::findControlAtPoint).
 juce::Component::WindowControlKind windowControlAt(juce::Point<int> p)const{
  using K=juce::Component::WindowControlKind;if(!pulse::bridge::on()||!getLocalBounds().contains(p))return K::client;
  auto area=[&](juce::Rectangle<int> g){return figmaLayout||getWidth()>=1000?pulse::bridge::windowControlArea(g,getHeight()):juce::Rectangle<int>(g.getCentreX()-15,0,30,getHeight());};
  if(area(figmaHeader.close).contains(p))return K::close;
  if(area(figmaHeader.maximize).contains(p))return K::maximise;
  if(area(figmaHeader.minimize).contains(p))return K::minimise;
  for(auto* c:getChildren())if(c->isVisible()&&c->getBounds().contains(p))return K::client;
  return K::caption;}
 // Pulse Design Bridge header (Figma 4:61 at 1672 px): left items keep their x, transport keeps its offset from the centre,
 // Sections and Settings their distance from the right edge. Loop and Return to start stay in the tempo menu, as in
 // the approved header; the window controls stay the operating system's.
 void layoutFigma(){
  namespace B=pulse::bridge;namespace T=pulse::figma::text;const int w=getWidth();figmaLayout=true;figmaHeader=B::headerLayout(w);const auto& h=figmaHeader;
  for(auto* b:{&logo,&reset,&stop,&play,&record,&loopButton,&settings,&sectionsButton,&project,&tempoMenu,&mixerMenu})b->figma=true;
  project.captionStyle=&T::project;tempoMenu.captionStyle=&T::tempo;mixerMenu.captionStyle=&T::project;
  for(auto* b:{&arr,&mix,&stage,&ai})b->setBounds(0,0,0,0);
  logo.setBounds(h.logo);brandText=h.brand;dividers[0]=h.separators[0];
  const int projectW=juce::jlimit(110,h.project.getWidth()+120,juce::GlyphArrangement::getStringWidthInt(B::font(T::project),project.caption)+(int)pulse::figma::layout::header::projectChevron.w+8);
  project.setBounds(h.project.withWidth(std::max(h.project.getWidth(),projectW)));
  mixerMenu.setVisible(currentWorkspace==6);dividers[3]=-1;
  if(mixerMenu.isVisible()){dividers[3]=project.getRight()+14;mixerMenu.setBounds(dividers[3]+14,h.project.getY(),150,h.project.getHeight());}
  stop.setBounds(h.stop);play.setBounds(h.play);record.setBounds(h.record);loopButton.setBounds(0,0,0,0);reset.setBounds(0,0,0,0);
  dividers[1]=h.separators[1];dividers[2]=h.separators[2];
  for(auto* l:{time,&beat})if(l){B::markText(*l,true);l->setFont(B::font(T::timecode));l->setJustificationType(juce::Justification::centred);l->setColour(juce::Label::textColourId,B::resolve(T::timecode.c));l->setBounds(h.timecode);}
  time->setVisible(!showBeats);beat.setVisible(showBeats);
  tempoMenu.setBounds(h.tempo);tempo.setFont(B::font(T::tempo));tempo.setBounds(h.tempo.withWidth(std::min(90,h.tempo.getWidth())).withSizeKeepingCentre(std::min(90,h.tempo.getWidth()),30));if(tempo.isVisible())tempo.toFront(false);
  sectionsButton.setBounds(h.sections);settings.setBounds(h.gear);
  engineDot={};engineState.setBounds(0,0,0,0);engineState.setVisible(false);   // not in the Figma header (owner 2026-12-18): engine state stays in the device menu and Settings > Audio Devices
  deck=lcd=outputMeter={};repaint();}
 void resized()override{
  if(!title)return;
  if(pulse::bridge::on()&&pulse::bridge::headerFits(getWidth())){layoutFigma();return;}
  figmaLayout=false;for(auto* b:{&logo,&reset,&stop,&play,&record,&loopButton,&settings,&sectionsButton,&project,&tempoMenu,&mixerMenu})b->figma=false;for(auto* l:{time,&beat})if(l)pulse::bridge::markText(*l,false);
  auto r=getLocalBounds().reduced(14,0);const int w=getWidth();const int H=getHeight();
  // Bridge on, narrower than the Figma header: the window still has no OS title bar, so keep the Figma window buttons
  // at their design distance from the right edge and lay the rest out to their left.
  // Under 1000 px the three buttons sit 30 px apart (Figma: 50 and 43) so the tempo keeps its place; loop stays in the
  // tempo menu, as in the Figma header.
  figmaHeader={};const bool bridgeFrame=pulse::bridge::on();
  if(bridgeFrame){const auto full=pulse::bridge::headerLayout(w);figmaHeader.minimize=full.minimize;figmaHeader.maximize=full.maximize;figmaHeader.close=full.close;
   if(w<1000){figmaHeader.close=full.close.withX(w-8-full.close.getWidth()-6);figmaHeader.maximize=full.maximize.withX(figmaHeader.close.getX()-30);figmaHeader.minimize=full.minimize.withX(figmaHeader.maximize.getCentreX()-30-full.minimize.getWidth()/2);}
   r.setRight(std::min(r.getRight(),figmaHeader.minimize.getX()+(w<1000?2:-8)));}
  // Approved header typography (design/approved-ui, 1672 px wide): about 25 % larger text on wide windows.
  // Figma 02 header at 1672 px: brand 23 px semibold, project 18 px, timecode and tempo 21 px, Sections 16 px (CSS px;
  // a JUCE font height is about 1.2 x the CSS size). Narrower windows scale down in two steps.
  textScale=w>=1500?1.26f:w>=1240?1.12f:1.f;const float sf=textScale/1.26f;brandScale=1.45f*sf;
  for(auto* b:{&mixerMenu,&sectionsButton})b->textScale=textScale;project.textScale=1.35f*sf;tempoMenu.textScale=1.58f*sf;
  if(time)time->setFont(PulseTheme::font(25.f*sf));beat.setFont(PulseTheme::font(25.f*sf));tempo.setFont(PulseTheme::font(21.f*sf));
  auto mid=[](juce::Rectangle<int> a,int h){return a.withSizeKeepingCentre(a.getWidth(),std::min(h,a.getHeight()));};
  for(auto* b:{&arr,&mix,&stage,&ai})b->setBounds(0,0,0,0);
  // Progressive compaction (UI-075/076): the brand text goes first, then gaps shrink; every control stays.
  const bool showBrand=w>=1180,roomy=w>=1000;
  r.removeFromLeft(w>=1500?76:w>=1240?36:0);   /* Figma 02: the logo starts at x 105, past the 63 px rail */
  logo.setBounds(mid(r.removeFromLeft(40),40));
  if(showBrand){r.removeFromLeft(4);const int bt=juce::GlyphArrangement::getStringWidthInt(PulseTheme::font(19.f*brandScale,true),"Pulse Studio")+8;brandText=r.removeFromLeft(bt).withSizeKeepingCentre(bt,30);}else brandText={};
  r.removeFromLeft(roomy?18:8);dividers[0]=r.getX();r.removeFromLeft(roomy?18:8);
  {// project name sized to its text, chevron right after it (design)
   const int textW=juce::GlyphArrangement::getStringWidthInt(PulseTheme::font(16.f*project.textScale),project.caption);project.setBounds(mid(r.removeFromLeft(juce::jlimit(110,roomy?330:200,textW+40)),36));}
  // Broadcast workspace: mixer switcher after the project (design/approved-ui/broadcast-mixer.png).
  mixerMenu.setVisible(currentWorkspace==6);dividers[3]=-1;
  if(mixerMenu.isVisible()){r.removeFromLeft(roomy?14:6);dividers[3]=r.getX();r.removeFromLeft(roomy?14:6);mixerMenu.setBounds(mid(r.removeFromLeft(roomy?(int)(126*textScale):110),36));}
  // Right cluster.
  auto gear=r.removeFromRight(44);settings.setBounds(mid(gear,40));r.removeFromRight(roomy?28:8);
  sectionsButton.setBounds(mid(r.removeFromRight(roomy?(int)(126*std::sqrt(textScale)):112),40));
  if(bridgeFrame){engineDot={};engineState.setBounds(0,0,0,0);engineState.setVisible(false);}   // no engine dot in the Figma header (owner 2026-12-18)
  else{r.removeFromRight(roomy?10:6);engineDot=mid(r.removeFromRight(10),10).withSizeKeepingCentre(8,8);engineState.setBounds(engineDot.expanded(5));engineState.setVisible(true);engineState.setColour(juce::Label::textColourId,juce::Colours::transparentBlack);}
  r.removeFromRight(roomy?14:4);
  // Centre cluster: transport | timecode | tempo, centred on the window where it fits.
  const int bw=roomy?44:38,tW=(bridgeFrame?3:4)*bw,tcW=roomy?(int)(164*std::max(1.f,sf*1.f)*(w>=1500?1.f:w>=1240?.86f:.8f)):112,bpmW=roomy?(int)(176*(w>=1500?1.f:w>=1240?.86f:.8f)):124,gap=roomy?40:12;
  const int clusterW=tW+gap+tcW+gap+bpmW;const int x=juce::jlimit(r.getX(),std::max(r.getX(),r.getRight()-clusterW),w/2-clusterW/2+30);
  auto c=juce::Rectangle<int>(x,0,std::max(0,std::min(clusterW,r.getRight()-x)),H);
  for(auto* b:{&stop,&play,&record,&loopButton}){if(b==&loopButton&&bridgeFrame){b->setBounds(0,0,0,0);continue;}b->setBounds(mid(c.removeFromLeft(bw),40).reduced(2,0));}
  c.removeFromLeft(gap/2);dividers[1]=c.getX();c.removeFromLeft(gap/2);
  auto tc=c.removeFromLeft(std::min(tcW,c.getWidth()));time->setBounds(mid(tc,30));beat.setBounds(mid(tc,30));time->setVisible(!showBeats);beat.setVisible(showBeats);
  c.removeFromLeft(std::min(gap/2,c.getWidth()));dividers[2]=c.getX();c.removeFromLeft(std::min(gap/2,c.getWidth()));
  auto bpm=c.removeFromLeft(std::min(bpmW,c.getWidth()));tempoMenu.setBounds(mid(bpm,36));
  tempo.setBounds(mid(bpm.withWidth(std::min(64,bpm.getWidth())),30));if(tempo.isVisible())tempo.toFront(false);
  reset.setBounds(0,0,0,0);deck=lcd=outputMeter={};
  repaint();
 }
 int divider=-1;
};
