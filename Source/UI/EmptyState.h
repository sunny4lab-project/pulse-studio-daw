#pragma once
#include "EnterpriseTheme.h"
// Shared empty state: a short title, one or two lines of guidance and an optional next-step button.
// Paints only on change; no timers. Used wherever a page or list has nothing to show yet.
class EmptyState final : public juce::Component {
 juce::String title,body;juce::TextButton action;
public:
 std::function<void()> onAction;
 EmptyState(){setInterceptsMouseClicks(false,true);action.onClick=[this]{if(onAction)onAction();};addChildComponent(action);}
 void set(const juce::String& t,const juce::String& b,const juce::String& actionText={}){
  if(t==title&&b==body&&action.getButtonText()==actionText)return;
  title=t;body=b;action.setButtonText(actionText);action.setVisible(actionText.isNotEmpty());resized();repaint();}
 juce::TextButton& button(){return action;}
 void paint(juce::Graphics& g)override{
  auto r=textArea();g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(14.f,true));
  g.drawFittedText(title,r.removeFromTop(22),juce::Justification::centred,1);
  g.setColour(pulse::look::c(0xffa3aeb8));g.setFont(PulseTheme::font(12.f));
  g.drawFittedText(body,r.removeFromTop(36),juce::Justification::centredTop,2);
 }
 void resized()override{auto r=textArea();r.removeFromTop(64);action.setBounds(r.removeFromTop(30).withSizeKeepingCentre(std::min(r.getWidth(),std::max(150,action.getBestWidthForHeight(30)+32)),30));}
private:
 juce::Rectangle<int> textArea()const{const int h=action.isVisible()?102:62;return getLocalBounds().withSizeKeepingCentre(std::min(getWidth()-16,520),std::min(getHeight(),h));}
};
