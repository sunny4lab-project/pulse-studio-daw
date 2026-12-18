#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "UI/EnterpriseTheme.h"
#include "UI/ChromeCache.h"
#include "UI/AppFonts.h"
#include "UI/DesignBridge/FigmaParts.h"
using namespace juce;
class ConsoleLook : public LookAndFeel_V4 {
public:
 // Default-family fonts use the bundled Inter / JetBrains Mono (see UI/AppFonts.h).
 Typeface::Ptr getTypefaceForFont(const Font& f) override {if(auto t=pulse::fonts::resolve(f))return t;return LookAndFeel_V4::getTypefaceForFont(f);}
 // Labels nobody styled keep JUCE's 15px default, larger than the app's 10-12px text. Draw those at
 // the app's body size; labels styled to any explicit size are unchanged.
 static constexpr float bodyTextSize=12.5f;
 Font getLabelFont(Label& label) override {auto f=label.getFont();return std::abs(f.getHeight()-15.f)<.01f?f.withHeight(bodyTextSize):f;}
 // Dropdowns use the app's text size (JUCE's default scales up to 16px with box height).
 // In the 3D console they sit in a recessed well with a chevron; Flat keeps JUCE's drawing.
 Font getComboBoxFont(ComboBox& box) override {return PulseTheme::font(box.getProperties().contains("pulseApprovedCombo")?jlimit(12.5f,16.5f,box.getHeight()*.6f):12.5f);}
 // Approved search fields (Plugin Manager, Input / Output): rounded field with a magnifier at the left.
 void fillTextEditorBackground(Graphics& g,int w,int h,TextEditor& t) override {
  if(t.getProperties().contains("pulseApprovedField")){g.setColour(PulseTheme::bgPrimary.brighter(.03f));g.fillRoundedRectangle(Rectangle<float>(0,0,(float)w,(float)h).reduced(.5f),6.f);return;}
  if(!t.getProperties().contains("pulseApprovedSearch")){LookAndFeel_V4::fillTextEditorBackground(g,w,h,t);return;}
  auto r=Rectangle<float>(0,0,(float)w,(float)h).reduced(.5f);g.setColour(PulseTheme::bgPrimary.brighter(.03f));g.fillRoundedRectangle(r,6.f);
  g.setColour(PulseTheme::icon);const float cx=20.f,cy=h*.5f;g.drawEllipse(cx-7.f,cy-7.f,12.f,12.f,1.6f);g.drawLine(cx+3.5f,cy+3.5f,cx+8.f,cy+8.f,1.7f);}
 void drawTextEditorOutline(Graphics& g,int w,int h,TextEditor& t) override {if(!t.getProperties().contains("pulseApprovedSearch")&&!t.getProperties().contains("pulseApprovedField")){LookAndFeel_V4::drawTextEditorOutline(g,w,h,t);return;}
  g.setColour(t.hasKeyboardFocus(true)?PulseTheme::accent:PulseTheme::border.brighter(.2f));g.drawRoundedRectangle(Rectangle<float>(0,0,(float)w,(float)h).reduced(.5f),6.f,1.f);}
 Font getPopupMenuFont() override {return PulseTheme::font(13.f);}
 void positionComboBoxText(ComboBox& box,Label& label) override {const bool a=box.getProperties().contains("pulseApprovedCombo");label.setBounds(a?10:4,1,box.getWidth()-(a?40:26),box.getHeight()-2);label.setFont(getComboBoxFont(box));}
 void drawComboBox(Graphics& g,int width,int height,bool down,int bx,int by,int bw,int bh,ComboBox& box) override {
  if(box.getProperties().contains("pulseApprovedCombo")){auto r=Rectangle<float>(0,0,(float)width,(float)height).reduced(.5f);g.setColour(PulseTheme::bgPrimary.brighter(.03f));g.fillRoundedRectangle(r,6.f);
   g.setColour(box.hasKeyboardFocus(true)?PulseTheme::accent:PulseTheme::border.brighter(.2f));g.drawRoundedRectangle(r,6.f,1.f);const float cx=(float)width-20.f,cy=height*.5f;Path v;v.startNewSubPath(cx-5.f,cy-2.5f);v.lineTo(cx,cy+2.5f);v.lineTo(cx+5.f,cy-2.5f);
   g.setColour(PulseTheme::icon);g.strokePath(v,PathStrokeType(1.6f,PathStrokeType::curved,PathStrokeType::rounded));juce::ignoreUnused(down,bx,by,bw,bh);return;}
  if(PulseTheme::lowGraphics){LookAndFeel_V4::drawComboBox(g,width,height,down,bx,by,bw,bh,box);return;}
  pulse::chrome::well(g,{0,0,width,height},pulse::look::c(0xff0e1114),4.f);
  if(box.hasKeyboardFocus(true)){g.setColour(PulseTheme::accent.withAlpha(.55f));g.drawRoundedRectangle(Rectangle<float>(.5f,.5f,(float)width-1.f,(float)height-1.f),4.f,1.f);}
  const float cx=(float)width-13.f,cy=(float)height*.5f;Path p;p.startNewSubPath(cx-3.5f,cy-1.5f);p.lineTo(cx,cy+2.f);p.lineTo(cx+3.5f,cy-1.5f);
  g.setColour(box.isEnabled()?PulseTheme::muted:PulseTheme::muted.withAlpha(.4f));g.strokePath(p,PathStrokeType(1.4f,PathStrokeType::curved,PathStrokeType::rounded));
 }
 // Channel-strip fader readout: a small recessed mono display that fits "-12.0" in narrow strips.
 Label* createSliderTextBox(Slider& slider) override {
  auto* l=LookAndFeel_V4::createSliderTextBox(slider);
  if(slider.getProperties().getWithDefault("pulseCompactFader",false)){
   l->setFont(Font(Font::getDefaultMonospacedFontName(),10.5f,Font::plain));l->setMinimumHorizontalScale(.7f);
   l->setColour(Label::backgroundColourId,pulse::look::c(0xff0b0e11));l->setColour(Label::outlineColourId,pulse::look::c(0xff2b3138));
   l->setColour(Label::textColourId,pulse::look::c(0xffd8f2b8));l->setJustificationType(Justification::centred);}
  return l;
 }
 Font getTextButtonFont(TextButton& button,int height) override {if(button.getProperties().contains("pulseApprovedPill"))return PulseTheme::font(jlimit(11.f,15.5f,height*.56f));return button.getProperties().contains("timelineHeaderAction")?Font(10.5f,Font::bold):Font(jlimit(10.f,12.f,height*0.43f));}
 // Pulse Design Bridge labels: Figma-placed outline text (fractional position, exact coverage), as pulse::bridge::drawText.
 void drawLabel(Graphics& g,Label& l) override {
  if(!l.getProperties().contains("pulseFigmaText")){LookAndFeel_V4::drawLabel(g,l);return;}
  g.fillAll(l.findColour(Label::backgroundColourId));
  if(!l.isBeingEdited()){const float alpha=l.isEnabled()?1.f:.5f;g.setColour(l.findColour(Label::textColourId).withMultipliedAlpha(alpha));
   pulse::bridge::fillText(g,l.getText(),getLabelFont(l),l.getBorderSize().subtractedFrom(l.getLocalBounds()).toFloat(),l.getJustificationType(),l.getMinimumHorizontalScale()>0.f?l.getMinimumHorizontalScale():.8f);}
  g.setColour(l.findColour(Label::outlineColourId));g.drawRect(l.getLocalBounds());}
 void drawButtonText(Graphics& g,TextButton& b,bool over,bool down) override {
  // Approved control style on existing pages (pulse::approvedui::styleTree): rounded outline button, larger text.
  if(b.getProperties().contains("pulseApprovedPill")&&!b.getButtonText().containsChar('\n')){g.setColour(PulseTheme::text.withAlpha(b.isEnabled()?1.f:.45f));g.setFont(getTextButtonFont(b,b.getHeight()));
   g.drawFittedText(b.getButtonText(),b.getLocalBounds().reduced(6,0),Justification::centred,1,.8f);return;}
  if(const auto* st=b.getProperties().getVarPointer("insertState")){const int state=(int)*st;
   g.setColour(state==0?pulse::look::c(0xff7b858f):state==1?pulse::look::c(0xffe8f5d8):pulse::look::c(0xff8a939c));g.setFont(Font(jlimit(9.f,11.f,b.getHeight()*.55f),state==1?Font::bold:Font::plain));
   g.drawFittedText(state==0?String("+ Insert"):b.getButtonText(),b.getLocalBounds().reduced(state==1?6:4,0),Justification::centred,1,.8f);return;}
  auto text=b.getButtonText();
  if(b.getProperties().contains("pulseFigma")){pulse::bridge::paintStripButtonText(g,pulse::bridge::exactRect(b),text,b.getToggleState(),b.isEnabled());return;}
  if(b.getProperties().contains("pulseApproved")){const bool on=b.getToggleState();g.setColour(on&&(text=="S"||text=="R")?Colour(0xff1b1a17):on?PulseTheme::bgPrimary:PulseTheme::text.withAlpha(b.isEnabled()?.92f:.4f));
   g.setFont(PulseTheme::font(jlimit(11.f,17.5f,b.getHeight()*.68f)));g.drawText(text,b.getLocalBounds(),Justification::centred,false);return;}
  // One- or two-letter buttons (M / S / R) in narrow strips: draw centred without JUCE's side indents, which truncate them.
  if(text.length()<=2&&b.getWidth()<30&&!text.containsChar('\n')){g.setColour(b.findColour(b.getToggleState()?TextButton::textColourOnId:TextButton::textColourOffId).withMultipliedAlpha(b.isEnabled()?1.f:.5f));
   g.setFont(getTextButtonFont(b,b.getHeight()));g.drawText(text,b.getLocalBounds(),Justification::centred,false);return;}
  if(!text.containsChar('\n')){LookAndFeel_V4::drawButtonText(g,b,over,down);return;}auto a=b.getLocalBounds().reduced(1,3);g.setColour(b.getToggleState()?PulseTheme::cyan:PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::bold));g.drawFittedText(text.upToFirstOccurrenceOf("\n",false,false),a.removeFromTop(a.getHeight()/2),Justification::centred,1);g.setFont(10.f);g.drawFittedText(text.fromFirstOccurrenceOf("\n",false,false),a,Justification::centred,1);}
 // Flat studio controls use the same surface as the workspace chrome.
 void drawButtonBackground(Graphics& g,Button& b,const Colour& base,bool over,bool down) override {
  if(b.getProperties().contains("pulseApprovedPill")){auto r=b.getLocalBounds().toFloat().reduced(.5f);const bool on=b.getToggleState();
   Colour fill=on?PulseTheme::selection.brighter(.08f):PulseTheme::strip;const int cid=on?TextButton::buttonOnColourId:TextButton::buttonColourId;
   if(b.isColourSpecified(cid)&&b.findColour(cid).getSaturation()>.3f)fill=b.findColour(cid).withMultipliedSaturation(.85f);   /* status colours (record, stop, warning) keep their meaning */
   g.setColour(fill.brighter(b.isEnabled()&&over?(down?.1f:.05f):0.f).withMultipliedAlpha(b.isEnabled()?1.f:.6f));g.fillRoundedRectangle(r,6.f);
   g.setColour(b.hasKeyboardFocus(false)?PulseTheme::accent.brighter(.3f):on?PulseTheme::text.withAlpha(.5f):PulseTheme::border.brighter(.2f));g.drawRoundedRectangle(r,6.f,b.hasKeyboardFocus(false)?1.4f:1.f);return;}
  // Insert slots: empty = dashed outline; active = lit; bypassed = dark with an amber edge.
  if(const auto* st=b.getProperties().getVarPointer("insertState")){
   const int state=(int)*st;auto r=b.getLocalBounds().toFloat().reduced(.7f);
   if(state==0){if(over||down){g.setColour(pulse::look::c(0xff252a30));g.fillRoundedRectangle(r,4.f);}
    Path p;p.addRoundedRectangle(r,4.f);Path d;const float dash[]={3.f,2.f};PathStrokeType(1.f).createDashedStroke(d,p,dash,2);g.setColour(pulse::look::c(0xff4a525b));g.fillPath(d);return;}
   if(state==1){g.setColour(pulse::look::c(0xff2c3a22).brighter(over?.08f:0.f));g.fillRoundedRectangle(r,4.f);g.setColour(PulseTheme::cyan.withAlpha(.8f));g.drawRoundedRectangle(r,4.f,1.f);g.fillRoundedRectangle(r.getX()+2.f,r.getCentreY()-3.f,2.f,6.f,1.f);return;}
   g.setColour(pulse::look::c(0xff1a1d21).brighter(over?.06f:0.f));g.fillRoundedRectangle(r,4.f);g.setColour(state==3?pulse::look::c(0xfffb7185):pulse::look::c(0xffb7791f));g.drawRoundedRectangle(r,4.f,state==3?1.4f:1.f);return;
  }
  if(b.getProperties().contains("pulseFigma")){pulse::bridge::paintStripButton(g,pulse::bridge::exactRect(b),b.getButtonText(),b.getToggleState(),over,down,b.hasKeyboardFocus(false));return;}   // Pulse Design Bridge (Figma 4:185 / 4:261 / 4:485)
  // Approved strip buttons (M / S / R): square, flat; state colours keep their meaning (solo amber, record red).
  if(b.getProperties().contains("pulseApproved")){auto r=b.getLocalBounds().toFloat().reduced(.5f);const bool on=b.getToggleState();const auto t=b.getButtonText();
   const Colour fill=on?(t=="S"?PulseTheme::solo:t=="R"?PulseTheme::record:PulseTheme::text.withAlpha(.85f)):PulseTheme::selection;
   g.setColour(fill.brighter(down?.12f:over?.07f:0.f));g.fillRoundedRectangle(r,4.f);if(!on){g.setColour(PulseTheme::border.brighter(.1f));g.drawRoundedRectangle(r,4.f,1.f);}
   if(b.hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawRoundedRectangle(r,4.f,1.2f);}return;}
  // PH12 Mixer layout alternatives: flat toolbar buttons (no raised chrome).
  if(b.getProperties().contains("pulseFlat")){auto r=b.getLocalBounds().toFloat().reduced(.5f);const bool on=b.getToggleState();
   g.setColour((on?PulseTheme::active:pulse::look::c(0xff1c2025)).brighter(down?.12f:over?.06f:0.f));g.fillRoundedRectangle(r,3.f);g.setColour(on?PulseTheme::cyan.withAlpha(.55f):PulseTheme::border.withAlpha(.8f));g.drawRoundedRectangle(r,3.f,1.f);return;}
  const float radius=b.getProperties().contains("timelineHeaderAction")?3.f:5.f;
  // 3D console: raised button from cached chrome (pressed state inverts the shading).
  if(!PulseTheme::lowGraphics){pulse::chrome::button(g,b.getLocalBounds(),base.brighter(over?.06f:0.f),down,over||b.hasKeyboardFocus(false),PulseTheme::border,radius);return;}
  const auto fill=base.brighter(down?.12f:over?.06f:0.f);
  PulseTheme::controlSurface(g,b.getLocalBounds().toFloat().reduced(.7f),fill,over||b.hasKeyboardFocus(false),b.getProperties().contains("timelineHeaderAction")?3.f:5.f);
 }
 void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float minPos,float maxPos,const Slider::SliderStyle style,Slider& slider) override {
  // 3D console horizontal slider: recessed track and metal thumb from cached chrome; the value fill is drawn live.
  // Bipolar ranges (e.g. pan, gain around 0) fill from zero rather than from the left end.
  if(style==Slider::LinearHorizontal&&!PulseTheme::lowGraphics&&w>=16&&h>=8){
   const float cy=(float)y+(float)h*.5f;const int th=6;
   pulse::chrome::well(g,Rectangle<int>(x,(int)std::lround(cy)-th/2,w,th),pulse::look::c(0xff05080d),3.f);
   const auto range=slider.getRange();float from=(float)x;
   if(range.getStart()<0.0&&range.getEnd()>0.0)from=(float)x+(float)w*(float)slider.valueToProportionOfLength(0.0);
   const float a=std::min(from,pos),b=std::max(from,pos);
   if(b-a>.5f){g.setColour(slider.findColour(Slider::trackColourId));g.fillRoundedRectangle(a,cy-1.5f,b-a,3.f,1.5f);}
   pulse::chrome::faderCap(g,Rectangle<float>(pos-6.f,cy-8.f,12.f,16.f),false);
   return;
  }
  if(style!=Slider::LinearVertical){LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,minPos,maxPos,style,slider);return;}
  if(h<12||w<12)return;const float cx=x+w*0.5f;
  if(slider.getProperties().contains("pulseFigma")){pulse::bridge::paintFader(g,x,y,w,h,pos,slider.hasKeyboardFocus(false));return;}   // Pulse Design Bridge (Figma 4:126 / 4:135)
  if(slider.getProperties().contains("pulseApproved")){drawApprovedFader(g,x,y,w,h,pos,slider);return;}
  if(!PulseTheme::lowGraphics)pulse::chrome::well(g,Rectangle<int>((int)std::lround(cx)-4,y,8,h),pulse::look::c(0xff05080d),3.f);
  else{g.setColour(pulse::look::c(0xff05080d));g.fillRoundedRectangle(cx-4,y,8,(float)h,3);
  g.setColour(PulseTheme::border);g.drawRoundedRectangle(cx-4,y,8,(float)h,3,1);}
  // Channel-strip faders: dB scale between the track and the meter. Labels need ~18 px; narrow strips get ticks only.
  if(slider.getProperties().getWithDefault("pulseCompactFader",false)&&h>=60){
   const float right=(float)(x+w),lx=cx+12.f;const bool labels=right-lx>=13.f;float last=-1000.f;
   g.setFont(PulseTheme::font(8.5f));   // 4A.1: the monospaced face drew a slashed 0, so 0 / 20 / 30 / 40 read as 9 / 28 / 38 / 48
   for(float db:{6.f,0.f,-6.f,-12.f,-20.f,-30.f,-40.f,-60.f}){
    if(db<slider.getMinimum()-.01||db>slider.getMaximum()+.01)continue;
    const float yy=(float)slider.getPositionOfValue(db);if(std::abs(yy-last)<10.f)continue;last=yy;
    g.setColour(db==0.f?pulse::look::c(0xffe0e6e9):pulse::look::c(0xff6d7882));g.fillRect(cx+5.f,yy-.5f,db==0.f?4.f:3.f,1.f);
    if(labels){const auto t=db<=slider.getMinimum()+.01?String("inf"):db>0?"+"+String((int)db):String((int)std::abs(db));
     g.setColour(db==0.f?pulse::look::c(0xffe0e6e9):pulse::look::c(0xff8995a0));g.drawText(t,Rectangle<float>(lx,yy-5.f,right-lx,10.f),Justification::centredLeft,false);}
   }
  }
  if(!slider.getProperties().getWithDefault("pulseCompactFader",false)){g.setColour(pulse::look::c(0xff56616a));g.drawVerticalLine((int)cx,y,y+h);g.setColour(pulse::look::c(0xff26b9ad));g.drawVerticalLine((int)cx,pos,y+h);float last=-1000.f;
  for(float db: {3.f,0.f,-5.f,-10.f,-20.f,-30.f,-40.f,-60.f}){
   if(db<slider.getMinimum() || db>slider.getMaximum())continue;
   float yy=(float)slider.getPositionOfValue(db);
   if(std::abs(yy-last)<12.f)continue;last=yy;g.setColour(db==0?pulse::look::c(0xffe0e6e9):pulse::look::c(0xff87939d));
   g.drawHorizontalLine((int)yy,cx+7,cx+12);
   g.setFont(9.f);g.drawText(String((int)db),(int)cx+10,(int)yy-6,18,12,Justification::centredLeft,false);
  }
  }
  float cw=std::min(21.f,w*0.72f),ch=15.f;
  Rectangle<float> cap(cx-cw/2,pos-ch/2,cw,ch);
  // 3D console: cached metallic cap (shading, shadow and grips pre-rendered).
  if(!PulseTheme::lowGraphics){pulse::chrome::faderCap(g,cap,!slider.getProperties().getWithDefault("pulseCompactFader",false));return;}
  if(!PulseTheme::lowGraphics){g.setColour(pulse::look::c(0xff080b0e));g.fillRoundedRectangle(cap.translated(1,2),3);}
  if(PulseTheme::lowGraphics)g.setColour(pulse::look::c(0xff8394a5));
  else g.setGradientFill(ColourGradient(pulse::look::c(0xfff8fafc),cap.getX(),cap.getY(),pulse::look::c(0xff334155),cap.getX(),cap.getBottom(),false));
  g.fillRoundedRectangle(cap,3);
  g.setColour(pulse::look::c(0xff424b54));g.drawRoundedRectangle(cap,3,1);
  if(!PulseTheme::lowGraphics){g.setColour(Colours::white.withAlpha(0.35f));g.drawHorizontalLine((int)(cap.getY()+2),cap.getX()+3,cap.getRight()-3);}
  if(!slider.getProperties().getWithDefault("pulseCompactFader",false))for(int i=-2;i<=2;++i){g.setColour(pulse::look::c(0xff56616a));g.drawHorizontalLine((int)pos+i*2,cap.getX()+4,cap.getRight()-4);}
  g.setColour(pulse::look::c(0xfff6f8fa));g.drawHorizontalLine((int)pos,cap.getX()+2,cap.getRight()-2);
 }
 // Approved fader (design/approved-ui/main-mixer.png): narrow dark track, tick marks to its left, neutral grey cap.
 void drawApprovedFader(Graphics& g,int x,int y,int w,int h,float pos,Slider& slider){
  const float cx=(float)x+(float)w*.5f+(w>40?6.f:2.f);g.setColour(PulseTheme::faderTrack);g.fillRoundedRectangle(cx-3.f,(float)y,6.f,(float)h,3.f);
  g.setColour(PulseTheme::muted.withAlpha(.55f));float last=-1000.f;
  for(float db:{6.f,0.f,-6.f,-12.f,-20.f,-30.f,-40.f,-60.f}){if(db<slider.getMinimum()-.01||db>slider.getMaximum()+.01)continue;const float yy=(float)slider.getPositionOfValue(db);if(std::abs(yy-last)<14.f)continue;last=yy;
   g.fillRect(cx-(w>40?22.f:13.f),yy-.5f,w>40?8.f:6.f,1.f);}
  const float cw=std::min(26.f,(float)w*.62f),ch=36.f;Rectangle<float> cap(cx-cw/2.f,pos-ch/2.f,cw,ch);
  g.setColour(Colours::black.withAlpha(.35f));g.fillRoundedRectangle(cap.translated(0,2.f),4.f);
  g.setGradientFill(ColourGradient(PulseTheme::faderCap.brighter(.25f),cap.getX(),cap.getY(),PulseTheme::faderCap.darker(.25f),cap.getX(),cap.getBottom(),false));g.fillRoundedRectangle(cap,4.f);
  g.setColour(PulseTheme::faderCap.darker(.55f));g.fillRect(cap.getX()+1.f,pos-1.f,cap.getWidth()-2.f,2.f);g.drawRoundedRectangle(cap,4.f,.8f);
  if(slider.hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawRoundedRectangle(cap.expanded(2.f),5.f,1.2f);}}
 void drawCallOutBoxBackground(CallOutBox& box,Graphics& g,const Path&,Image&) override {
  if(box.getNumChildComponents()>0&&box.getChildComponent(0)->getProperties().contains("pulseFigmaMenu")){pulse::bridge::paintMenuPanel(g,box.getChildComponent(0)->getBounds());return;}   // Pulse Design Bridge (Figma 4:1075)
  auto b=box.getLocalBounds().toFloat().reduced((float)getCallOutBoxBorderSize(box)-2.f);g.setColour(Colours::black.withAlpha(.35f));g.fillRoundedRectangle(b.translated(0,3.f),9.f);
  g.setColour(PulseTheme::popup);g.fillRoundedRectangle(b,8.f);g.setColour(PulseTheme::border.brighter(.12f));g.drawRoundedRectangle(b,8.f,1.f);}
 int getCallOutBoxBorderSize(const CallOutBox&) override {return 6;}
 float getCallOutBoxCornerSize(const CallOutBox&) override {return 8.f;}
 void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float start,float end,Slider& slider) override {
  if(slider.getProperties().contains("pulseApprovedArc")){// approved Inspector knob: value arc in the accent colour around a dark knob
   const float d=std::max(8.f,std::min((float)w,(float)h)-4.f);auto b=Rectangle<float>(0,0,d,d).withCentre(Point<float>(x+w*.5f,y+h*.5f));const float ang=start+pos*(end-start);
   Path track;track.addCentredArc(b.getCentreX(),b.getCentreY(),d*.5f-1.5f,d*.5f-1.5f,0.f,start,end,true);g.setColour(PulseTheme::border.brighter(.1f));g.strokePath(track,PathStrokeType(3.f,PathStrokeType::curved,PathStrokeType::rounded));
   Path val;val.addCentredArc(b.getCentreX(),b.getCentreY(),d*.5f-1.5f,d*.5f-1.5f,0.f,start,ang,true);g.setColour(slider.isEnabled()?PulseTheme::accent:PulseTheme::muted);g.strokePath(val,PathStrokeType(3.f,PathStrokeType::curved,PathStrokeType::rounded));
   auto k=b.reduced(d*.14f);g.setGradientFill(ColourGradient(PulseTheme::knob.brighter(.18f),k.getX(),k.getY(),PulseTheme::knob.darker(.25f),k.getX(),k.getBottom(),false));g.fillEllipse(k);g.setColour(PulseTheme::border.brighter(.2f));g.drawEllipse(k.reduced(.5f),1.f);
   Path p;p.addRoundedRectangle(-1.2f,-k.getHeight()*.46f,2.4f,k.getHeight()*.28f,1.2f);g.setColour(PulseTheme::text);g.fillPath(p,AffineTransform::rotation(ang).translated(k.getCentreX(),k.getCentreY()));
   if(slider.hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawEllipse(b.expanded(1.f),1.f);}return;}
  if(slider.getProperties().contains("pulseFigma")){pulse::bridge::paintKnob(g,Rectangle<float>((float)x,(float)y,(float)w,(float)h),start+pos*(end-start),slider.hasKeyboardFocus(false),slider.isEnabled());return;}   // Pulse Design Bridge (Figma 4:121)
  if(slider.getProperties().contains("pulseApproved")){// approved pan knob: dark body, thin rim, light pointer
   const float d=std::max(2.f,std::min((float)w,(float)h)-2.f);auto b=Rectangle<float>(0,0,d,d).withCentre(Point<float>(x+w*.5f,y+h*.5f));
   g.setColour(Colours::black.withAlpha(.3f));g.fillEllipse(b.translated(0,1.5f));g.setGradientFill(ColourGradient(PulseTheme::knob.brighter(.18f),b.getX(),b.getY(),PulseTheme::knob.darker(.2f),b.getX(),b.getBottom(),false));g.fillEllipse(b);
   g.setColour(PulseTheme::border.brighter(.2f));g.drawEllipse(b.reduced(.5f),1.f);
   Path p;p.addRoundedRectangle(-1.2f,-d*.46f,2.4f,d*.30f,1.2f);g.setColour(PulseTheme::text);g.fillPath(p,AffineTransform::rotation(start+pos*(end-start)).translated(b.getCentreX(),b.getCentreY()));
   if(slider.hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawEllipse(b.expanded(2.f),1.2f);}return;}
  const float d=std::max(2.f,std::min((float)w,(float)h)-4.f);auto b=Rectangle<float>(0,0,d,d).withCentre(Point<float>(x+w*.5f,y+h*.5f));
  // 3D console: cached knob body; only the value pointer is drawn live.
  if(!PulseTheme::lowGraphics){pulse::chrome::knob(g,b);Path p;p.addRoundedRectangle(-1.f,-d*.36f,2.f,d*.30f,1.f);g.setColour(PulseTheme::cyan);g.fillPath(p,AffineTransform::rotation(start+pos*(end-start)).translated(b.getCentreX(),b.getCentreY()));return;}
  if(PulseTheme::lowGraphics)g.setColour(pulse::look::c(0xff26384b));
  else g.setGradientFill(ColourGradient(pulse::look::c(0xff415467),b.getX()+d*.25f,b.getY()+d*.20f,pulse::look::c(0xff090d12),b.getRight(),b.getBottom(),true));
  g.fillEllipse(b);
  g.setColour(pulse::look::c(0xff32475e));g.drawEllipse(b,1.5f);
  if(!PulseTheme::lowGraphics){g.setColour(Colours::white.withAlpha(0.18f));g.drawEllipse(b.reduced(2.f),0.65f);}
  Path pointer;pointer.addRoundedRectangle(-1.f,-d*.36f,2.f,d*.30f,1.f);g.setColour(PulseTheme::cyan);g.fillPath(pointer,AffineTransform::rotation(start+pos*(end-start)).translated(b.getCentreX(),b.getCentreY()));
 }
 int getSliderThumbRadius(Slider& s) override {if(s.getSliderStyle()==Slider::LinearVertical&&s.getProperties().contains("pulseFigma"))return pulse::bridge::faderThumbRadius();return s.getSliderStyle()==Slider::LinearVertical?10:LookAndFeel_V4::getSliderThumbRadius(s);}
};
// Text boxes left at JUCE's 14px default use the app's body size, like labels in ConsoleLook.
// Run once over a window's children after construction; text boxes styled explicitly are unchanged.
inline void normaliseDefaultTextEditors(Component& root){
 for(auto* child:root.getChildren()){
  if(auto* ed=dynamic_cast<TextEditor*>(child)){const auto f=ed->getFont();
   if(std::abs(f.getHeight()-14.f)<.01f&&!f.isBold()&&f.getTypefaceName()==Font::getDefaultSansSerifFontName()){ed->setFont(f.withHeight(ConsoleLook::bodyTextSize));ed->applyFontToAllText(f.withHeight(ConsoleLook::bodyTextSize));}}
  normaliseDefaultTextEditors(*child);
 }
}
