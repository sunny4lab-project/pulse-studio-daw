#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "UI/EnterpriseTheme.h"
using namespace juce;
class ConsoleLook : public LookAndFeel_V4 {
public:
 Font getTextButtonFont(TextButton&,int height) override {return Font(jlimit(10.f,12.f,height*0.43f));}
 void drawButtonText(Graphics& g,TextButton& b,bool over,bool down) override {auto text=b.getButtonText();if(!text.containsChar('\n')){LookAndFeel_V4::drawButtonText(g,b,over,down);return;}auto a=b.getLocalBounds().reduced(1,3);g.setColour(b.getToggleState()?PulseTheme::cyan:PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),11.f,Font::bold));g.drawFittedText(text.upToFirstOccurrenceOf("\n",false,false),a.removeFromTop(a.getHeight()/2),Justification::centred,1);g.setFont(9.f);g.drawFittedText(text.fromFirstOccurrenceOf("\n",false,false),a,Justification::centred,1);}
 void drawButtonBackground(Graphics& g,Button& b,const Colour& base,bool over,bool down) override {auto q=b.getLocalBounds().toFloat().reduced(0.8f);auto col=down?base.brighter(0.18f):over?base.brighter(0.09f):base;g.setColour(col);g.fillRoundedRectangle(q,4);g.setColour(over||b.getToggleState()?PulseTheme::cyan:PulseTheme::border);g.drawRoundedRectangle(q,4,0.8f);}
 void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float minPos,float maxPos,const Slider::SliderStyle style,Slider& slider) override {
  if(style!=Slider::LinearVertical){LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,minPos,maxPos,style,slider);return;}
  if(h<12||w<12)return;const float cx=x+w*0.5f;
  g.setColour(PulseTheme::bgPrimary);g.fillRoundedRectangle(cx-3,y,6,(float)h,3);g.setColour(PulseTheme::border);g.drawRoundedRectangle(cx-3,y,6,(float)h,3,1);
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
  g.setColour(Colour(0xff080b0e));g.fillRoundedRectangle(cap.translated(1,2),3);
  g.setGradientFill(ColourGradient(Colour(0xfff8fafc),cap.getX(),cap.getY(),Colour(0xff334155),cap.getX(),cap.getBottom(),false));
  g.fillRoundedRectangle(cap,3);
  g.setColour(Colour(0xff424b54));g.drawRoundedRectangle(cap,3,1);
  if(!slider.getProperties().getWithDefault("pulseCompactFader",false))for(int i=-2;i<=2;++i){g.setColour(Colour(0xff56616a));g.drawHorizontalLine((int)pos+i*2,cap.getX()+4,cap.getRight()-4);}
  g.setColour(Colour(0xfff6f8fa));g.drawHorizontalLine((int)pos,cap.getX()+2,cap.getRight()-2);
 }
 void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float start,float end,Slider&) override {
  const float d=std::max(2.f,std::min((float)w,(float)h)-4.f);auto b=Rectangle<float>(0,0,d,d).withCentre(Point<float>(x+w*.5f,y+h*.5f));
  g.setGradientFill(ColourGradient(Colour(0xff2a3b4e),b.getX()+d*.25f,b.getY()+d*.25f,Colour(0xff090d12),b.getRight(),b.getBottom(),true));g.fillEllipse(b);g.setColour(Colour(0xff32475e));g.drawEllipse(b,1.5f);
  Path pointer;pointer.addRoundedRectangle(-1.f,-d*.36f,2.f,d*.30f,1.f);g.setColour(PulseTheme::cyan);g.fillPath(pointer,AffineTransform::rotation(start+pos*(end-start)).translated(b.getCentreX(),b.getCentreY()));
 }
 int getSliderThumbRadius(Slider& s) override {return s.getSliderStyle()==Slider::LinearVertical?10:LookAndFeel_V4::getSliderThumbRadius(s);}
};
