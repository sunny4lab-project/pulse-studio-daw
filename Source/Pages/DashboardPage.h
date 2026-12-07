#pragma once
#include "../Dashboard.h"
class DashboardPage : public juce::Component {
 Dashboard content;juce::Viewport viewport;
public:
 explicit DashboardPage(Engine& e):content(e){viewport.setViewedComponent(&content,false);viewport.setScrollBarsShown(true,false);addAndMakeVisible(viewport);}
 void setSession(const juce::String& project,const juce::String& mode,const std::array<juce::String,B>& names){content.setSession(project,mode,names);}
 void setActions(std::function<void()> arrangement,std::function<void()> mixer){content.onArrangement=std::move(arrangement);content.onMixer=std::move(mixer);}
 void setOpenAudio(std::function<void()> f){content.onOpenAudio=std::move(f);}
 void setLocate(std::function<void(double)> f){content.onLocate=std::move(f);}
 void refresh(){content.refresh();}
 void resized() override {viewport.setBounds(getLocalBounds());int w=std::max(1,getWidth()-12);content.setSize(w,std::max(getHeight(),Dashboard::contentHeight(w)));}
};
