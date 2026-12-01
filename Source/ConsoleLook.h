#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "UI/EnterpriseTheme.h"
using namespace juce;
class ConsoleLook : public LookAndFeel_V4 {
public:
 Font getTextButtonFont(TextButton& button,int height) override {return Font(button.getProperties().contains("timelineHeaderAction")?8.f:jlimit(10.f,12.f,height*0.43f));}
 void drawButtonText(Graphics& g,TextButton& b,bool over,bool down) override {auto text=b.getButtonText();if(!text.containsChar('\n')){LookAndFeel_V4::drawButtonText(g,b,over,down);return;}auto a=b.getLocalBounds().reduced(1,3);g.setColour(b.getToggleState()?PulseTheme::cyan:PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::bold));g.drawFittedText(text.upToFirstOccurrenceOf("\n",false,false),a.removeFromTop(a.getHeight()/2),Justification::centred,1);g.setFont(9.f);g.drawFittedText(text.fromFirstOccurrenceOf("\n",false,false),a,Justification::centred,1);}
 // Flat studio controls use the same surface as the workspace chrome.
 void drawButtonBackground(Graphics& g,Button& b,const Colour& base,bool over,bool down) override {
  const auto fill=base.brighter(down?.12f:over?.06f:0.f);
  PulseTheme::controlSurface(g,b.getLocalBounds().toFloat().reduced(.7f),fill,over||b.hasKeyboardFocus(false),b.getProperties().contains("timelineHeaderAction")?3.f:5.f);
 }
 void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float minPos,float maxPos,const Slider::SliderStyle style,Slider& slider) override {
  if(style!=Slider::LinearVertical){LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,minPos,maxPos,style,slider);return;}
  if(h<12||w<12)return;const float cx=x+w*0.5f;
  g.setColour(Colour(0xff05080d));g.fillRoundedRectangle(cx-4,y,8,(float)h,3);
  g.setColour(PulseTheme::border);g.drawRoundedRectangle(cx-4,y,8,(float)h,3,1);
  if(!PulseTheme::lowGraphics){g.setColour(Colours::white.withAlpha(0.09f));g.drawVerticalLine((int)(cx-2.f),(float)y+3,(float)(y+h)-3);}
  if(!slider.getProperties().getWithDefault("pulseCompactFader",false)){g.setColour(Colour(0xff56616a));g.drawVerticalLine((int)cx,y,y+h);g.setColour(Colour(0xff26b9ad));g.drawVerticalLine((int)cx,pos,y+h);float last=-1000.f;
  for(float db: {3.f,0.f,-5.f,-10.f,-20.f,-30.f,-40.f,-60.f}){
   if(db<slider.getMinimum() || db>slider.getMaximum())continue;
   float yy=(float)slider.getPositionOfValue(db);
   if(std::abs(yy-last)<12.f)continue;last=yy;g.setColour(db==0?Colour(0xffe0e6e9):Colour(0xff87939d));
   g.drawHorizontalLine((int)yy,cx+7,cx+12);
   g.setFont(9.f);g.drawText(String((int)db),(int)cx+10,(int)yy-6,18,12,Justification::centredLeft,false);
  }
  }
  float cw=std::min(21.f,w*0.72f),ch=15.f;
  Rectangle<float> cap(cx-cw/2,pos-ch/2,cw,ch);
  if(!PulseTheme::lowGraphics){g.setColour(Colour(0xff080b0e));g.fillRoundedRectangle(cap.translated(1,2),3);}
  if(PulseTheme::lowGraphics)g.setColour(Colour(0xff8394a5));
  else g.setGradientFill(ColourGradient(Colour(0xfff8fafc),cap.getX(),cap.getY(),Colour(0xff334155),cap.getX(),cap.getBottom(),false));
  g.fillRoundedRectangle(cap,3);
  g.setColour(Colour(0xff424b54));g.drawRoundedRectangle(cap,3,1);
  if(!PulseTheme::lowGraphics){g.setColour(Colours::white.withAlpha(0.35f));g.drawHorizontalLine((int)(cap.getY()+2),cap.getX()+3,cap.getRight()-3);}
  if(!slider.getProperties().getWithDefault("pulseCompactFader",false))for(int i=-2;i<=2;++i){g.setColour(Colour(0xff56616a));g.drawHorizontalLine((int)pos+i*2,cap.getX()+4,cap.getRight()-4);}
  g.setColour(Colour(0xfff6f8fa));g.drawHorizontalLine((int)pos,cap.getX()+2,cap.getRight()-2);
 }
 void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float start,float end,Slider&) override {
  const float d=std::max(2.f,std::min((float)w,(float)h)-4.f);auto b=Rectangle<float>(0,0,d,d).withCentre(Point<float>(x+w*.5f,y+h*.5f));
  if(!PulseTheme::lowGraphics){g.setColour(Colour(0xff030609));g.fillEllipse(b.expanded(1.1f));}
  if(PulseTheme::lowGraphics)g.setColour(Colour(0xff26384b));
  else g.setGradientFill(ColourGradient(Colour(0xff415467),b.getX()+d*.25f,b.getY()+d*.20f,Colour(0xff090d12),b.getRight(),b.getBottom(),true));
  g.fillEllipse(b);
  g.setColour(Colour(0xff32475e));g.drawEllipse(b,1.5f);
  if(!PulseTheme::lowGraphics){g.setColour(Colours::white.withAlpha(0.18f));g.drawEllipse(b.reduced(2.f),0.65f);}
  Path pointer;pointer.addRoundedRectangle(-1.f,-d*.36f,2.f,d*.30f,1.f);g.setColour(PulseTheme::cyan);g.fillPath(pointer,AffineTransform::rotation(start+pos*(end-start)).translated(b.getCentreX(),b.getCentreY()));
 }
 int getSliderThumbRadius(Slider& s) override {return s.getSliderStyle()==Slider::LinearVertical?10:LookAndFeel_V4::getSliderThumbRadius(s);}
};
