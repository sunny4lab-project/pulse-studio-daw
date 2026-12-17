#pragma once
#include "../AudioEngine.h"
#include "../ChannelColourUI.h"
#include "../ProductionTracks.h"
#include "../CueLauncher.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/RepaintGate.h"
#include "../UI/StripParts.h"
#include "../UI/SectionsPanel.h"

// Native arrangement: real session data and background-built waveform thumbnails.
// All layout, thumbnail management and painting happen on the message thread.
class TimelineArrangementPage final : public juce::Component, private juce::Timer {
 Engine& e;
 pulse::TimelineSession model;
 std::size_t modelRevision=0;
 const pulse::TimelineSource* lastSource=nullptr;std::uint64_t lastGeneration=~std::uint64_t{0};
 juce::Array<juce::File> lastStems;
 juce::TextButton add{"+ Add clip"},split{"Split"},erase{"Delete"},edit{"Open editor"},snapButton{"SNAP ON"},zoomIn{"+"},zoomOut{"-"},rowSize{"Height: 55"};
 juce::TextButton markerAdd{"+ Marker"},markerPrev,markerNext;
 int dragMarker=-1;bool markerMoved=false;pulse::launch::CueLauncher* launcher=nullptr;
 static constexpr int markerBand=13; // top strip of the ruler where marker flags sit
 bool snap=true;int zoom=1,selectedTrack=-1,selectedClip=-1,firstVisibleTrack=0;
 double seconds=120;
 int rowPixels=55; // zero means fit tracks to available height
 std::vector<int> individualHeights;int dragTrack=-1,dragHeight=55;
 juce::AudioThumbnailCache waveCache{4};
 struct WaveEntry {juce::File file;std::unique_ptr<juce::AudioThumbnail> thumbnail;};
 std::vector<WaveEntry> waves;
 static constexpr int maxVisibleWaveFiles=12;
 static constexpr int rulerHeight=37;
 juce::Rectangle<int> lanes;
 struct TrackActions {
  juce::TextButton mute{"M"},solo{"S"},arm{"R"};   // arm: Phase 4A, linked tracks only (the channel's record arm)
  juce::Slider pan{juce::Slider::RotaryHorizontalVerticalDrag,juce::Slider::NoTextBox};   // approved header: the track's timeline pan
  int track=-1;
  std::size_t revision=0;
 };
 std::vector<std::unique_ptr<TrackActions>> trackActions;
 static constexpr int actionWidth=22,actionHeight=20,actionSpacing=3;
 void updateTrackActions(){
  auto rows=lanes.withTrimmedTop(rulerHeight);
  const int width=headingWidth();
  std::size_t used=0;
  for(int i=firstVisibleTrack;i<(int)model.tracks.size()&&rows.getHeight()>=actionHeight;++i){
   auto row=rows.removeFromTop(heightFor(i)).withWidth(width);
   if(row.getHeight()<actionHeight)break;
   if(used==trackActions.size()){
    auto entry=std::make_unique<TrackActions>();
    auto* action=entry.get();
    for(auto* button:{&action->mute,&action->solo,&action->arm}){
     button->setColour(juce::TextButton::buttonColourId,pulse::look::c(0xff292d34));
     button->setColour(juce::TextButton::textColourOffId,pulse::look::c(0xff919aa7));
     button->setWantsKeyboardFocus(true);
     button->getProperties().set("timelineHeaderAction",true);
     button->setColour(juce::TextButton::buttonOnColourId,button==&action->mute?pulse::look::c(0xffa83240):button==&action->arm?pulse::look::c(0xffc2323f):pulse::look::c(0xff967322));// same colours as mixer strips
     button->setColour(juce::TextButton::textColourOnId,juce::Colours::white);
     addChildComponent(*button);
    }
    action->mute.onClick=[this,action]{toggleHeaderMix(*action,true);};
    action->solo.onClick=[this,action]{toggleHeaderMix(*action,false);};
    action->arm.onClick=[this,action]{toggleHeaderArm(*action);};
    action->pan.setRange(-1.0,1.0,.01);action->pan.setDoubleClickReturnValue(true,0.0);action->pan.getProperties().set("pulseApproved",true);addChildComponent(action->pan);
    action->pan.onValueChange=[this,action]{if(action->revision!=modelRevision||lastSource!=e.timeline.get())return;const float v=(float)action->pan.getValue();updateTrackMix(lastSource,action->track,[v](auto& mix){mix.pan=v;});};
    trackActions.push_back(std::move(entry));
   }
   auto& entry=*trackActions[used++];
   const auto& track=model.tracks[(std::size_t)i];
   if(entry.track!=i||entry.revision!=modelRevision){
    entry.mute.setTitle("Mute "+track.name);
    entry.solo.setTitle("Solo "+track.name);
    entry.arm.setTitle("Arm "+track.name+" for recording");
    entry.mute.setTooltip(entry.mute.getTitle());
    entry.solo.setTooltip(entry.solo.getTitle());
    entry.arm.setTooltip(entry.arm.getTitle()+" (the Mixer channel's record arm)");
   }
   entry.track=i;
   entry.revision=modelRevision;
   entry.mute.setToggleState(track.mute,juce::dontSendNotification);
   entry.solo.setToggleState(track.solo,juce::dontSendNotification);
   const int x=row.getRight()-(width>=220?(actionWidth*2+actionSpacing+22):(actionWidth*2+actionSpacing+4));
   const int y=row.getY()+std::min(16,std::max(0,(row.getHeight()-actionHeight)/2));
   entry.mute.setBounds(x,y,actionWidth,actionHeight);
   entry.solo.setBounds(x+actionWidth+actionSpacing,y,actionWidth,actionHeight);
   entry.pan.setVisible(approved);if(!entry.pan.isMouseButtonDown())entry.pan.setValue(track.pan,juce::dontSendNotification);entry.pan.setTooltip("Pan "+track.name+" (timeline track)");
   if(approved){const auto parts=approvedHeader(row);entry.mute.setBounds(parts.m);entry.solo.setBounds(parts.s);entry.arm.setBounds(parts.r);entry.pan.setBounds(parts.knob);
    for(auto* b:{&entry.mute,&entry.solo,&entry.arm})b->getProperties().set("pulseApproved",true);}
   else for(auto* b:{&entry.mute,&entry.solo,&entry.arm})b->getProperties().remove("pulseApproved");
   for(auto* button:{&entry.mute,&entry.solo}){
    button->setVisible(true);
    button->setEnabled(e.timeline!=nullptr);
   }
   {const int c=channelOf(i);entry.arm.setVisible(c>=0);entry.arm.setBounds(x-actionWidth-actionSpacing,y,actionWidth,actionHeight);
    entry.arm.setEnabled(c>=0&&e.canEditInserts());entry.arm.setToggleState(c>=0&&e.ch[c].recordArm.load(),juce::dontSendNotification);
    if(approved)entry.arm.setBounds(approvedHeader(row).r);}
  }
  for(;used<trackActions.size();++used){trackActions[used]->arm.setVisible(false);
   trackActions[used]->track=-1;
   trackActions[used]->mute.setVisible(false);
   trackActions[used]->solo.setVisible(false);trackActions[used]->pan.setVisible(false);
  }
 }
 void toggleHeaderArm(const TrackActions& entry){
  if(entry.revision!=modelRevision)return;const int c=channelOf(entry.track);if(c<0)return;
  setTrackArm(entry.track,!e.ch[c].recordArm.load());
 }
 void toggleHeaderMix(const TrackActions& entry,bool mute){
  if(entry.revision!=modelRevision||lastSource!=e.timeline.get()||lastGeneration!=e.timelineGeneration)return;
  updateTrackMix(lastSource,entry.track,[mute](auto& mix){
   if(mute)mix.mute=!mix.mute;
   else mix.solo=!mix.solo;
  });
  refresh();
 }
 const std::array<juce::Colour,8> palette{{pulse::look::c(0xffb3ce9b),pulse::look::c(0xffe5bd88),pulse::look::c(0xffd8ce88),pulse::look::c(0xffb7a9e5),pulse::look::c(0xff9acdd2),pulse::look::c(0xffc5a2bb),pulse::look::c(0xff9fc4a9),pulse::look::c(0xff9daebd)}};
 int headingWidth()const{if(approved)return juce::jlimit(250,372,getWidth()*24/100);return std::min(getWidth()/3,getWidth()>950?230:getWidth()>560?170:126);}
 // ---- Approved UI (design/approved-ui/arrangement.png) ----
 // Toolbar: Pointer (the selection / move mode, always active) and Split (splits the selected clip at the playhead),
 // Snap Bar menu, zoom out / slider / zoom in. Add clip, Delete, Open editor, Track height and the marker buttons are in
 // Sections > View options and the existing right-click menus. Track headers: colour bar, name, M S R, gain, pan.
 // The design's marquee (range) tool has no engine function yet, so it is not drawn (README: do not fake).
 public:
 bool approved=false;
 struct ToolIcon final:juce::Button{int kind;ToolIcon(int k,const juce::String& n):Button(n),kind(k){setTooltip(n);setTitle(n);setWantsKeyboardFocus(true);}
  void paintButton(juce::Graphics& g,bool hover,bool down)override{auto b=getLocalBounds().toFloat();
   if(getToggleState()||hover||down){g.setColour(PulseTheme::selection.withAlpha(getToggleState()?1.f:.55f));g.fillRoundedRectangle(b.reduced(1.f),6.f);}
   if(hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawRoundedRectangle(b.reduced(1.5f),6.f,1.2f);}
   g.setColour(PulseTheme::icon);const auto c=b.getCentre();juce::Path p;const juce::PathStrokeType st(1.6f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded);
   if(kind==0){p.startNewSubPath(c.x-5.f,c.y-9.f);p.lineTo(c.x-5.f,c.y+6.f);p.lineTo(c.x-1.f,c.y+2.5f);p.lineTo(c.x+2.f,c.y+9.f);p.lineTo(c.x+4.5f,c.y+8.f);p.lineTo(c.x+1.5f,c.y+1.5f);p.lineTo(c.x+6.f,c.y+1.5f);p.closeSubPath();g.strokePath(p,st);}
   else if(kind==1){g.drawEllipse(c.x-9.f,c.y+1.f,7.f,7.f,1.6f);g.drawEllipse(c.x+2.f,c.y+1.f,7.f,7.f,1.6f);g.drawLine(c.x-3.f,c.y+2.f,c.x+6.f,c.y-9.f,1.6f);g.drawLine(c.x+3.f,c.y+2.f,c.x-6.f,c.y-9.f,1.6f);}
   else{g.drawEllipse(c.x-9.f,c.y-9.f,15.f,15.f,1.6f);g.drawLine(c.x+3.5f,c.y+3.5f,c.x+9.f,c.y+9.f,1.8f);g.drawLine(c.x-5.f,c.y-1.5f,c.x+2.f,c.y-1.5f,1.6f);if(kind==3)g.drawLine(c.x-1.5f,c.y-5.f,c.x-1.5f,c.y+2.f,1.6f);}}};
 ToolIcon pointerTool{0,"Pointer: select and move clips (the arrangement's edit mode)"},splitTool{1,"Split the selected clip at the playhead"},zoomOutIcon{2,"Zoom out"},zoomInIcon{3,"Zoom in"};
 struct MenuChip final:juce::Button{juce::String caption;explicit MenuChip(const juce::String& n):Button(n){setTooltip(n);setWantsKeyboardFocus(true);}
  void paintButton(juce::Graphics& g,bool hover,bool)override{auto r=getLocalBounds().toFloat();if(hover){g.setColour(PulseTheme::selection.withAlpha(.5f));g.fillRoundedRectangle(r,6.f);}
   auto t=r.reduced(8.f,0.f);auto a=t.removeFromRight(14.f).getCentre();g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(19.5f));g.drawFittedText(caption,t.toNearestInt(),juce::Justification::centredLeft,1);
   juce::Path v;v.startNewSubPath(a.x-5.f,a.y-2.5f);v.lineTo(a.x,a.y+2.5f);v.lineTo(a.x+5.f,a.y-2.5f);g.setColour(PulseTheme::icon);g.strokePath(v,juce::PathStrokeType(1.6f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));}};
 MenuChip snapMenu{"Snap: bar grid or off"};juce::Slider zoomSlider{juce::Slider::LinearHorizontal,juce::Slider::NoTextBox};juce::Rectangle<int> snapCaption;int toolDivider=-1;
 struct HeaderParts{juce::Rectangle<int> bar,name,m,s,r,db,knob;};
 HeaderParts approvedHeader(juce::Rectangle<int> row)const{HeaderParts p;auto h=row.withWidth(headingWidth()).reduced(16,0);
  p.bar=h.removeFromLeft(5).withSizeKeepingCentre(5,std::min(30,std::max(8,row.getHeight()-14)));h.removeFromLeft(14);
  const int cy=row.getCentreY();auto sq=[cy](int x,int s){return juce::Rectangle<int>(x,cy-s/2,s,s);};const int bs=juce::jlimit(18,26,row.getHeight()-14);
  auto right=h.removeFromRight(std::min(h.getWidth()*2/3,3*bs+2*5+10+62+8+34));p.knob=sq(right.getRight()-34,34);
  p.db=juce::Rectangle<int>(p.knob.getX()-8-62,cy-10,62,20);const int x0=p.db.getX()-10-3*bs-2*5;p.m=sq(x0,bs);p.s=sq(x0+bs+5,bs);p.r=sq(x0+2*(bs+5),bs);p.name=h.withY(row.getY()).withHeight(row.getHeight());return p;}
 int approvedBarInterval(int rulerWidth,int bars)const{for(int n:{1,2,4,8,16,32,64})if(rulerWidth*(double)n/std::max(1,bars)>=70.0)return n;return 128;}
 void setApproved(bool a){if(approved==a)return;approved=a;if(a&&rowPixels==55)rowPixels=46;else if(!a&&rowPixels==46)rowPixels=55;
  for(auto* c:std::array<juce::Component*,6>{&pointerTool,&splitTool,&zoomOutIcon,&zoomInIcon,&snapMenu,&zoomSlider})c->setVisible(a);
  for(auto* b:{&add,&split,&erase,&edit,&snapButton,&zoomIn,&zoomOut,&rowSize,&markerAdd,&markerPrev,&markerNext})b->setVisible(!a);resized();repaint();}
 void setupApprovedTools(){for(auto* c:std::array<juce::Component*,6>{&pointerTool,&splitTool,&zoomOutIcon,&zoomInIcon,&snapMenu,&zoomSlider})addChildComponent(c);
  pointerTool.setToggleState(true,juce::dontSendNotification);pointerTool.onClick=[this]{pointerTool.setToggleState(true,juce::dontSendNotification);};splitTool.onClick=[this]{split.onClick();};
  zoomInIcon.onClick=[this]{zoomIn.onClick();zoomSlider.setValue(std::log2((double)zoom),juce::dontSendNotification);};zoomOutIcon.onClick=[this]{zoomOut.onClick();zoomSlider.setValue(std::log2((double)zoom),juce::dontSendNotification);};
  zoomSlider.setRange(0.0,3.0,1.0);zoomSlider.setTooltip("Zoom: whole arrangement to 8x");zoomSlider.getProperties().set("pulseApproved",true);
  zoomSlider.onValueChange=[this]{zoom=1<<juce::jlimit(0,3,(int)std::lround(zoomSlider.getValue()));seconds=extent()/zoom;repaint();};
  snapMenu.onClick=[this]{juce::PopupMenu m;m.addItem(1,"Bar",true,snap);m.addItem(2,"Off",true,!snap);juce::Component::SafePointer<TimelineArrangementPage> safe(this);
   m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&snapMenu),[safe](int id){if(safe==nullptr||id<=0)return;if((id==1)!=safe->snap)safe->snapButton.onClick();safe->snapMenu.caption=safe->snap?"Bar":"Off";safe->snapMenu.repaint();});};
  snapMenu.caption="Bar";}
 void resizedApproved(){auto bounds=getLocalBounds();auto top=bounds.removeFromTop(52);
  auto t=top.reduced(16,7);pointerTool.setBounds(t.removeFromLeft(58));t.removeFromLeft(4);splitTool.setBounds(t.removeFromLeft(58));t.removeFromLeft(14);toolDivider=t.getX();t.removeFromLeft(16);
  snapCaption=t.removeFromLeft(50);snapMenu.setBounds(t.removeFromLeft(92));snapMenu.caption=snap?"Bar":"Off";
  auto z=top.reduced(14,7);zoomInIcon.setBounds(z.removeFromRight(40));z.removeFromRight(4);zoomSlider.setBounds(z.removeFromRight(160));z.removeFromRight(4);zoomOutIcon.setBounds(z.removeFromRight(40));
  zoomSlider.setValue(std::log2((double)std::max(1,zoom)),juce::dontSendNotification);
  lanes=bounds;clampScroll();updateTrackActions();}
 // Capture only (--capture-approved): loads the visible waveforms before the snapshot (thumbnails load on JUCE's thread).
 bool loadWaveformsForCapture(int timeoutMs){const auto until=juce::Time::getMillisecondCounter()+(juce::uint32)timeoutMs;
  refresh(true);while(juce::Time::getMillisecondCounter()<until){refresh();prepareVisibleWaveforms();bool all=!waves.empty();for(const auto& w:waves)all=all&&w.thumbnail->isFullyLoaded();
   int wanted=0;for(int i=firstVisibleTrack;i<std::min((int)model.tracks.size(),firstVisibleTrack+visibleRows());++i)wanted+=(int)!model.tracks[(size_t)i].clips.empty();
   if(all&&(int)waves.size()>=std::min(wanted,maxVisibleWaveFiles)){repaint();return true;}juce::Thread::sleep(20);}return false;}
 // View actions the toolbar no longer shows; Main lists them under Sections > View options.
 std::vector<pulse::ui::SectionAction> sectionActions(){using A=pulse::ui::SectionAction;std::vector<A> a;
  a.push_back(A{"Add clip / Open editor",[this]{add.onClick();},{},"Timeline editor: add audio clips and MIDI parts"});
  a.push_back(A{"Delete selected clip",[this]{erase.onClick();},{},""});
  a.push_back(A{"Track height...",[this]{chooseTrackHeight();},{},"Compact, standard, expanded, large or fit"});
  a.push_back(A{"Add marker at playhead",[this]{markerAdd.onClick();},{},""});
  a.push_back(A{"Previous marker",[this]{markerPrev.onClick();},{},""});
  a.push_back(A{"Next marker",[this]{markerNext.onClick();},{},""});
  return a;}
 juce::Rectangle<int> clipRegion()const{return lanes.withTrimmedTop(rulerHeight).withTrimmedLeft(headingWidth());}
 int laneHeight()const{return rowPixels>0?rowPixels:juce::jlimit(30,130,clipRegion().getHeight()/std::max(1,(int)model.tracks.size()));}
 int heightFor(int index)const{return index>=0&&index<(int)individualHeights.size()&&individualHeights[(size_t)index]>0?individualHeights[(size_t)index]:laneHeight();}
 int visibleRows()const{int y=0,n=0;while(y<clipRegion().getHeight()){y+=heightFor(firstVisibleTrack+n);++n;}return std::max(1,n);}
 int maxFirstTrack()const{int n=(int)model.tracks.size(),i=n,used=0;while(i>0){int h=heightFor(i-1);if(used+h>clipRegion().getHeight()&&i<n)break;used+=h;--i;if(used>=clipRegion().getHeight())break;}return std::max(0,i);}
 int trackAt(int y,bool edge=false)const{int at=clipRegion().getY();for(int i=firstVisibleTrack;i<(int)model.tracks.size()&&at<clipRegion().getBottom();++i){int bottom=at+heightFor(i);if(edge){if(bottom<=clipRegion().getBottom()&&std::abs(y-bottom)<=4)return i;}else if(y>=at&&y<bottom)return i;at=bottom;}return -1;}
 void clampScroll(){firstVisibleTrack=juce::jlimit(0,maxFirstTrack(),firstVisibleTrack);}
 void chooseTrackHeight(){juce::PopupMenu menu;int id=1;for(int h:{30,55,90,130,0}){menu.addItem(id++,h==0?juce::String("Fit all tracks"):juce::String(h)+" px",true,rowPixels==h);}juce::Component::SafePointer<TimelineArrangementPage> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&rowSize),[safe](int choice){if(!safe||choice<1||choice>5)return;const int heights[]={30,55,90,130,0};safe->rowPixels=heights[choice-1];safe->individualHeights.assign(safe->model.tracks.size(),0);safe->dragTrack=-1;safe->rowSize.setButtonText(safe->rowPixels?"Height: "+juce::String(safe->rowPixels):juce::String("Fit tracks"));safe->clampScroll();safe->updateTrackActions();safe->repaint();});}
 // Short label of a clip's Phase 7 edits, after its name.
 static juce::String editTag(const pulse::AudioClip& c){
  juce::StringArray t;if(c.reverse)t.add("REV");const auto& p=c.processing;
  if(!p.warp.empty())t.add("WARP");else if(p.stretch!=1.0)t.add(juce::String(p.stretch*100.0,0)+"%");
  if(p.pitchSemitones!=0.0)t.add((p.pitchSemitones>0?"+":"")+juce::String(p.pitchSemitones,1)+" st");if(p.denoiseDb>0)t.add("NR");if(!p.cuts.empty())t.add("SPEC");
  if(!c.gainEnvelope.empty())t.add("ENV");if(c.compTake>=0)t.add("TAKE "+juce::String(c.compTake+1));
  return t.isEmpty()?juce::String():"  ["+t.joinIntoString(" ")+"]";}
 juce::AudioThumbnail* waveFor(const juce::File& file)const{for(const auto& w:waves)if(w.file==file)return w.thumbnail.get();return nullptr;}
 void prepareVisibleWaveforms(){
  if(clipRegion().isEmpty())return;juce::Array<juce::File> wanted;
  for(int i=firstVisibleTrack;i<std::min((int)model.tracks.size(),firstVisibleTrack+visibleRows());++i)for(const auto& c:model.tracks[(size_t)i].clips){if(c.start/pulse::timelineRate<seconds&&wanted.size()<maxVisibleWaveFiles&&!wanted.contains(c.file))wanted.add(c.file);}
  waves.erase(std::remove_if(waves.begin(),waves.end(),[&](const WaveEntry& w){return !wanted.contains(w.file);}),waves.end());
  // Only open one new source per UI tick. JUCE scans audio on its thumbnail thread.
  for(const auto& f:wanted)if(!waveFor(f)){auto thumbnail=std::make_unique<juce::AudioThumbnail>(2048,e.formats,waveCache);thumbnail->setSource(new juce::FileInputSource(f));waves.push_back({f,std::move(thumbnail)});break;}
 }
 double extent()const{return std::max(30.0,std::min(1800.0,model.length()/pulse::timelineRate+8.0));}
 float xAt(pulse::Frame frames,juce::Rectangle<int> lane)const{return lane.getX()+lane.getWidth()*(float)((frames/pulse::timelineRate)/seconds);}
 bool editable()const{return e.canEditInserts();}
 void warn(const juce::String& title,const juce::String& message){juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,title,message);}
 void updateActions(){if(selectedTrack!=lastReportedSelection){lastReportedSelection=selectedTrack;if(const int c=channelOf(selectedTrack);c>=0&&production.select)production.select(e.ch[c].uid);}const bool hasClip=selectedTrack>=0&&selectedTrack<(int)model.tracks.size()&&selectedClip>=0&&selectedClip<(int)model.tracks[(size_t)selectedTrack].clips.size();split.setEnabled(hasClip&&editable());erase.setEnabled(hasClip&&editable());snapButton.setButtonText(snap?"SNAP ON":"SNAP OFF");updateTrackActions();}
 void timerCallback()override{if(isShowing()){refresh();prepareVisibleWaveforms();}else if(!waves.empty())waves.clear();}
 void splitAtPlayhead(){
  if(!editable()||selectedTrack<0||selectedClip<0)return;
  auto next=e.timelineSession();auto frame=(pulse::Frame)std::llround(e.transport.getCurrentPosition()*pulse::timelineRate);
  if(!next.split(selectedTrack,selectedClip,frame)){warn("Position the playhead","Select a clip and set the playhead inside it before splitting.");return;}
  auto error=e.setTimeline(std::move(next),e.transport.getCurrentPosition());if(error.isNotEmpty())warn("Split failed",error);else refresh(true);
 }
 void deleteSelected(){
  if(!editable()||selectedTrack<0||selectedClip<0)return;
  const auto revision=modelRevision;
  const int track=selectedTrack,clip=selectedClip;
  juce::Component::SafePointer<TimelineArrangementPage> safe(this);
  juce::AlertWindow::showOkCancelBox(juce::AlertWindow::QuestionIcon,"Delete audio clip?","Remove this clip from the current arrangement? Save your project first if you need to keep it.","Delete","Cancel",this,juce::ModalCallbackFunction::create([safe,revision,track,clip](int answer){
   if(safe&&answer)safe->confirmDelete(track,clip,revision);
  }));
 }
public:
 // The confirmed Delete (from the dialog): only if the arrangement did not change meanwhile.
 bool confirmDelete(int track,int clip,std::size_t revision){
  if(!editable())return false;
  refresh();
  if(modelRevision!=revision)return false;
  auto next=e.timelineSession();
  if(!juce::isPositiveAndBelow(track,(int)next.tracks.size()))return false;
  auto& clips=next.tracks[(size_t)track].clips;
  if(!juce::isPositiveAndBelow(clip,(int)clips.size()))return false;
  clips.erase(clips.begin()+clip);
  auto error=e.setTimeline(std::move(next),e.transport.getCurrentPosition());if(error.isNotEmpty()){warn("Delete failed",error);return false;}
  refresh(true);return true;
 }
 std::size_t revisionForTest()const{return modelRevision;}
 juce::Point<int> clipCentreForTest(int track,int clip){refresh();resized();if(!clipValid(track,clip))return {};
  const auto& c=model.tracks[(size_t)track].clips[(size_t)clip];const double mid=(c.start+c.length/2)/pulse::timelineRate;
  auto area=clipRegion();int y=area.getY();for(int i=firstVisibleTrack;i<track;++i)y+=heightFor(i);
  return {area.getX()+(int)std::lround(mid/std::max(1e-9,seconds)*area.getWidth()),y+heightFor(track)/2};}
 juce::Point<int> rulerPointForTest(double s)const{return {xAtSeconds(s),rulerArea().getY()+rulerHeight-6};}
 void clickForTest(juce::Point<int> p,bool right=false){
  auto source=juce::Desktop::getInstance().getMainMouseSource();const auto now=juce::Time::getCurrentTime();
  juce::MouseEvent ev(source,p.toFloat(),right?juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier):juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),
   juce::MouseInputSource::defaultPressure,0,0,0,0,this,this,now,p.toFloat(),now,1,false);
  mouseDown(ev);mouseUp(ev);}
 bool splitEnabledForTest()const{return split.isEnabled();}
 bool deleteEnabledForTest()const{return erase.isEnabled();}
 bool snapForTest()const{return snap;}
 double visibleSecondsForTest()const{return seconds;}
 void pressForTest(int which){juce::TextButton* b[]={&split,&erase,&snapButton,&zoomIn,&zoomOut,&markerAdd,&markerPrev,&markerNext};if(which>=0&&which<8&&b[which]->onClick)b[which]->onClick();}
private:
 // ---- Ableton-style context menus: clips, track headers and empty lane space ----
 // Every choice goes through perform(), so menus, keyboard shortcuts and tests share one path.
 // Edits are committed to the engine as a new arrangement (stopped transport only) and can be
 // undone (Cmd/Ctrl+Z) and redone (Cmd/Ctrl+Shift+Z); mute and solo work while playing.
 enum ContextAction{ctxMute=1,ctxSolo,ctxOpenEditor,ctxCut,ctxCopy,ctxPaste,ctxDuplicateClip,ctxSplitHere,ctxSplitPlayhead,ctxDeleteClip,
  ctxRenameTrack,ctxDuplicateTrack,ctxDeleteTrack,ctxInsertAudio,ctxAddMarker,ctxUndo,ctxRedo,ctxSelectAll,ctxInsertMidi=100,
  ctxArm=200,ctxMoveUp,ctxMoveDown,ctxCreateChannel,ctxColour=220};   /* Phase 4A; ctxColour+k: automatic (k = 0) or palette colour k */   /* ctxInsertMidi+voice */
 std::optional<pulse::AudioClip> clipClipboard;
 bool clipValid(int track,int clip)const{return juce::isPositiveAndBelow(track,(int)model.tracks.size())&&juce::isPositiveAndBelow(clip,(int)model.tracks[(size_t)track].clips.size());}
 pulse::Frame frameOf(double s)const{return juce::jlimit<pulse::Frame>(0,pulse::timelineLimit,(pulse::Frame)std::llround(std::max(0.0,s)*pulse::timelineRate));}
 // Applies one edit to the engine's arrangement; on success the previous arrangement is kept for undo.
 bool applyEdit(const juce::String& what,const std::function<bool(pulse::TimelineSession&)>& change,int selectTrack=-1,int selectClip=-1){
  if(!editable()){warn(what,"Stop playback, live audio and recording before editing the arrangement.");return false;}
  auto before=e.timelineSession();auto next=before;if(!change(next))return false;
  const double cursor=e.transport.getCurrentPosition();
  if(auto error=e.setTimeline(std::move(next),cursor);error.isNotEmpty()){warn(what+" failed",error);return false;}
  e.editHistory.push(what,std::move(before));   // shared, labelled history (Phase 7)
  refresh(true);selectedTrack=juce::isPositiveAndBelow(selectTrack,(int)model.tracks.size())?selectTrack:-1;selectedClip=clipValid(selectedTrack,selectClip)?selectClip:-1;updateActions();repaint();return true;
 }
 bool history(bool back){
  if(!(back?e.editHistory.canUndo():e.editHistory.canRedo())||!editable())return false;
  if(auto error=e.undoRedo(back);error.isNotEmpty()){warn(back?"Undo failed":"Redo failed",error);return false;}
  refresh(true);return true;
 }
 static juce::String voiceName(int voice){
  static const char* builtIn[]={"Sine","Electric keys","Organ","Pluck"};
  return pulse::isInstrumentVoice(voice)?"Instrument "+juce::String(pulse::slotForVoice(voice)+1):juce::String(builtIn[juce::jlimit(0,3,voice)]);
 }
 juce::PopupMenu insertMidiMenu()const{
  juce::PopupMenu m;const bool ok=editable();
  for(int v=0;v<4;++v)m.addItem(ctxInsertMidi+v,voiceName(v),ok);
  m.addSeparator();
  for(int k=0;k<pulse::instrumentSlots;++k){auto& slot=e.instruments[(size_t)k];const auto plugin=slot->loaded()?slot->name():juce::String();
   m.addItem(ctxInsertMidi+pulse::liveInstrumentVoice+k,voiceName(pulse::liveInstrumentVoice+k)+(plugin.isNotEmpty()?" ("+plugin+")":juce::String()),ok);}
  return m;
 }
 void addEditItems(juce::PopupMenu& m)const{
  m.addItem(ctxUndo,"Undo",e.editHistory.canUndo()&&editable());m.addItem(ctxRedo,"Redo",e.editHistory.canRedo()&&editable());
 }
 // The menu for a right-click: on a clip, on a track header, or on empty lane space (track may be -1).
 juce::PopupMenu contextMenu(int track,int clip,bool header)const{
  juce::PopupMenu m;const bool ok=editable();const bool hasTrack=juce::isPositiveAndBelow(track,(int)model.tracks.size());
  if(clipValid(track,clip)){
   m.addSectionHeader("Clip");
   m.addItem(ctxCut,"Cut",ok);m.addItem(ctxCopy,"Copy");m.addItem(ctxPaste,"Paste",ok&&clipClipboard.has_value());m.addItem(ctxDuplicateClip,"Duplicate",ok);m.addItem(ctxDeleteClip,"Delete",ok);
   m.addSeparator();m.addItem(ctxSplitHere,"Split here",ok);m.addItem(ctxSplitPlayhead,"Split at playhead",ok);
   m.addSeparator();m.addItem(ctxOpenEditor,"Open in Timeline editor",onOpenEditor!=nullptr);
   m.addSeparator();addEditItems(m);
   return m;
  }
  if(hasTrack){
   const auto& t=model.tracks[(size_t)track];
   m.addSectionHeader(t.name.isNotEmpty()?t.name:juce::String("Track ")+juce::String(track+1));
   m.addItem(ctxMute,"Mute track",e.timeline!=nullptr,t.mute);m.addItem(ctxSolo,"Solo track",e.timeline!=nullptr,t.solo);
   const int channel=channelOf(track);
   if(channel>=0)m.addItem(ctxArm,"Arm recording",ok,e.ch[channel].recordArm.load());
   m.addSeparator();
   m.addItem(ctxRenameTrack,"Rename...",ok);m.addItem(ctxDuplicateTrack,"Duplicate track",ok);m.addItem(ctxDeleteTrack,"Delete track",ok);
   if(production.active()){
    m.addItem(ctxMoveUp,"Move track up",ok&&track>0);m.addItem(ctxMoveDown,"Move track down",ok&&track+1<(int)model.tracks.size());
    if(channel>=0){juce::PopupMenu colours;appendTrackColours(colours,e.ch[channel],ctxColour);m.addSubMenu("Track colour",colours);}
    else m.addItem(ctxCreateChannel,"Create Mixer channel for this track",ok);}
   m.addSeparator();
   if(!header)m.addItem(ctxPaste,"Paste here",ok&&clipClipboard.has_value());
  }
  m.addItem(ctxInsertAudio,"Insert audio track",ok);m.addSubMenu("Insert MIDI track",insertMidiMenu(),ok);
  if(!header)m.addItem(ctxAddMarker,"Add marker here");
  m.addSeparator();m.addItem(ctxOpenEditor,"Open Timeline editor",onOpenEditor!=nullptr);
  m.addSeparator();addEditItems(m);
  return m;
 }
 void showContextMenu(int track,int clip,bool header,double at){
  refresh();
  juce::Component::SafePointer<TimelineArrangementPage> safe(this);const auto revision=modelRevision;
  contextMenu(track,clip,header).showMenuAsync({},[safe,revision,track,clip,at](int id){
   if(!safe||id<=0)return;safe->refresh();
   if(safe->modelRevision!=revision&&id!=ctxUndo&&id!=ctxRedo)return;   // the arrangement changed while the menu was open
   safe->perform(id,track,clip,at);});
 }
 void showTrackMenu(int track){showContextMenu(track,-1,true,e.transport.getCurrentPosition());}
 void renameTrack(int track){
  if(!juce::isPositiveAndBelow(track,(int)model.tracks.size()))return;
  auto* w=new juce::AlertWindow("Rename track","Track name",juce::MessageBoxIconType::NoIcon,this);
  w->addTextEditor("name",model.tracks[(size_t)track].name);w->addButton("Rename",1,juce::KeyPress(juce::KeyPress::returnKey));w->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<TimelineArrangementPage> self(this);const auto revision=modelRevision;
  w->enterModalState(true,juce::ModalCallbackFunction::create([self,w,track,revision](int result){
   if(!self||result!=1)return;self->refresh();if(self->modelRevision!=revision)return;
   self->setTrackName(track,w->getTextEditorContents("name"));}),true);
 }
public:
 bool setTrackName(int track,const juce::String& name){
  const auto clean=name.trim().substring(0,64);if(clean.isEmpty())return false;
  if(const int c=channelOf(track);c>=0&&production.rename){const bool ok=production.rename(e.ch[c].uid,clean);refresh(true);return ok;}   /* Phase 4A: the channel's name */
  return applyEdit("Rename track",[&](pulse::TimelineSession& s){if(!juce::isPositiveAndBelow(track,(int)s.tracks.size()))return false;s.tracks[(size_t)track].name=clean;return true;},track);
 }
 // Item labels of a context menu with their enabled state ("*" prefix = disabled), for tests.
 juce::StringArray contextMenuLabels(int track,int clip,bool header){refresh();juce::StringArray out;auto m=contextMenu(track,clip,header);
  for(juce::PopupMenu::MenuItemIterator it(m,true);it.next();){auto& i=it.getItem();if(i.isSeparator||i.isSectionHeader)continue;out.add((i.isEnabled?"":"*")+i.text);}return out;}
 bool canUndo()const{return e.editHistory.canUndo();}
 bool canRedo()const{return e.editHistory.canRedo();}
 bool hasClipboard()const{return clipClipboard.has_value();}
 int selectedTrackIndex()const{return selectedTrack;}
 int selectedClipIndex()const{return selectedClip;}
 void selectClip(int track,int clip){refresh();selectedTrack=juce::isPositiveAndBelow(track,(int)model.tracks.size())?track:-1;selectedClip=clipValid(selectedTrack,clip)?clip:-1;updateActions();repaint();}
 // Keyboard shortcuts (Ableton Live conventions), routed from the main window while the Arrangement shows.
 bool handleEditKey(const juce::KeyPress& key){
  const bool cmd=key.getModifiers().isCommandDown(),shift=key.getModifiers().isShiftDown();const int k=key.getKeyCode();
  const int c=juce::CharacterFunctions::toLowerCase((juce::juce_wchar)k);
  const double at=e.transport.getCurrentPosition();
  if(cmd&&c=='z')return perform(shift?ctxRedo:ctxUndo,selectedTrack,selectedClip,at);
  if(cmd&&c=='y')return perform(ctxRedo,selectedTrack,selectedClip,at);
  if(cmd&&!shift&&c=='c')return perform(ctxCopy,selectedTrack,selectedClip,at);
  if(cmd&&!shift&&c=='x')return perform(ctxCut,selectedTrack,selectedClip,at);
  if(cmd&&!shift&&c=='v')return perform(ctxPaste,selectedTrack,-1,at);
  if(cmd&&!shift&&c=='d')return perform(clipValid(selectedTrack,selectedClip)?ctxDuplicateClip:ctxDuplicateTrack,selectedTrack,selectedClip,at);
  if(cmd&&!shift&&c=='e')return perform(ctxSplitPlayhead,selectedTrack,selectedClip,at);
  if(cmd&&!shift&&c=='r')return perform(ctxRenameTrack,selectedTrack,-1,at);
  if(cmd&&!shift&&c=='t')return perform(ctxInsertAudio,selectedTrack,-1,at);
  if(cmd&&shift&&c=='t')return perform(ctxInsertMidi,selectedTrack,-1,at);
  // Ruler from the keyboard: Left/Right move the playhead one bar (Shift: to the previous/next
  // marker), Home/End go to the start/end, Alt+Left/Right move the marker at the playhead one bar,
  // F2 renames it, Shift+F10 opens the ruler menu (marker, tempo change) at the playhead.
  if(!cmd&&(k==juce::KeyPress::leftKey||k==juce::KeyPress::rightKey)){
   const int dir=k==juce::KeyPress::rightKey?1:-1;
   if(key.getModifiers().isAltDown())return moveMarkerAtPlayhead(dir);
   if(shift){if(dir>0)gotoNextMarker();else gotoPreviousMarker();return true;}
   return stepBars(dir);
  }
  if(!cmd&&k==juce::KeyPress::homeKey){locate(0);return true;}
  if(!cmd&&k==juce::KeyPress::endKey){locate(e.transport.getLengthInSeconds());return true;}
  if(!cmd&&k==juce::KeyPress::F2Key){const int m=markerAtPlayhead();if(m<0)return false;renameMarker(m);return true;}
  if(!cmd&&shift&&k==juce::KeyPress::F10Key){showMarkerMenu(markerAtPlayhead(),e.transport.getCurrentPosition());return true;}
  if(!cmd&&(k==juce::KeyPress::deleteKey||k==juce::KeyPress::backspaceKey))
   return perform(clipValid(selectedTrack,selectedClip)?ctxDeleteClip:ctxDeleteTrack,selectedTrack,selectedClip,at);
  return false;
 }
 int markerAtPlayhead()const{const double now=e.transport.getCurrentPosition();for(int i=0;i<e.markers.size();++i)if(std::abs(e.markers.at(i)->seconds-now)<1e-3)return i;return -1;}
 // Playhead to the previous/next bar line (tempo changes respected); from inside a bar, Left goes to its start.
 bool stepBars(int dir){
  if(e.transport.getLengthInSeconds()<=0)return false;
  const auto& map=e.tempo();const double now=e.transport.getCurrentPosition(),p=map.barPosition(now);
  int bar=dir>0?(int)std::floor(p+1e-6)+2:(int)std::ceil(p-1e-6);   /* 1-based target bar */
  bar=std::max(1,bar);locate(map.secondsAtBar(bar));return true;
 }
 // Moves the marker at the playhead one bar (keyboard alternative to dragging it).
 bool moveMarkerAtPlayhead(int dir){
  const int m=markerAtPlayhead();if(m<0)return false;
  const auto& map=e.tempo();const int bar=(int)std::lround(map.barPosition(e.markers.at(m)->seconds))+1+dir;if(bar<1)return false;
  const int moved=e.markers.move(m,map.secondsAtBar(bar));if(moved<0)return false;
  locate(e.markers.at(moved)->seconds);return true;
 }
 // Carries out one context-menu choice. `at` is the timeline position that was right-clicked.
 bool perform(int id,int track,int clip,double at){
  refresh();
  const bool hasTrack=juce::isPositiveAndBelow(track,(int)model.tracks.size());const bool hasClip=clipValid(track,clip);
  const auto here=frameOf(snapped(at));
  switch(id){
   case ctxMute:case ctxSolo:{
    if(!hasTrack||!e.timeline)return false;
    updateTrackMix(e.timeline.get(),track,[id](auto& mix){if(id==ctxMute)mix.mute=!mix.mute;else mix.solo=!mix.solo;});return true;}
   case ctxOpenEditor:if(onOpenEditor){if(hasTrack)selectClip(track,clip);onOpenEditor();}return onOpenEditor!=nullptr;
   case ctxUndo:return history(true);
   case ctxRedo:return history(false);
   case ctxCopy:if(!hasClip)return false;clipClipboard=model.tracks[(size_t)track].clips[(size_t)clip];return true;
   case ctxCut:{
    if(!hasClip)return false;const auto copy=model.tracks[(size_t)track].clips[(size_t)clip];
    if(!applyEdit("Cut",[&](pulse::TimelineSession& s){auto& v=s.tracks[(size_t)track].clips;v.erase(v.begin()+clip);return true;},track))return false;
    clipClipboard=copy;return true;}
   case ctxPaste:{
    if(!clipClipboard||!hasTrack)return false;auto c=*clipClipboard;c.start=std::min(here,pulse::timelineLimit-c.length);
    return applyEdit("Paste",[&](pulse::TimelineSession& s){auto& v=s.tracks[(size_t)track].clips;v.push_back(c);return true;},track,(int)model.tracks[(size_t)track].clips.size());}
   case ctxDuplicateClip:{
    if(!hasClip)return false;auto c=model.tracks[(size_t)track].clips[(size_t)clip];
    if(c.start+2*c.length>pulse::timelineLimit){warn("Duplicate","There is no room after this clip.");return false;}
    c.start+=c.length;   // directly after the original, like Live's Duplicate
    return applyEdit("Duplicate",[&](pulse::TimelineSession& s){s.tracks[(size_t)track].clips.insert(s.tracks[(size_t)track].clips.begin()+clip+1,c);return true;},track,clip+1);}
   case ctxDeleteClip:
    if(!hasClip)return false;
    return applyEdit("Delete clip",[&](pulse::TimelineSession& s){auto& v=s.tracks[(size_t)track].clips;v.erase(v.begin()+clip);return true;},track);
   case ctxSplitHere:case ctxSplitPlayhead:{
    if(!hasClip)return false;const auto at2=id==ctxSplitHere?here:frameOf(e.transport.getCurrentPosition());
    const auto& c=model.tracks[(size_t)track].clips[(size_t)clip];
    if(at2<=c.start||at2>=c.start+c.length){warn("Split","Choose a position inside the clip.");return false;}
    return applyEdit("Split",[&](pulse::TimelineSession& s){return s.split(track,clip,at2);},track,clip+1);}
   case ctxRenameTrack:if(!hasTrack)return false;renameTrack(track);return true;
   case ctxArm:{const int c=channelOf(track);if(c<0)return false;return setTrackArm(track,!e.ch[c].recordArm.load());}
   case ctxMoveUp:case ctxMoveDown:{if(!hasTrack||!production.move)return false;const bool ok=production.move(track,id==ctxMoveUp?-1:1);refresh(true);
    if(ok)selectFromMixer(juce::jlimit(0,(int)model.tracks.size()-1,track+(id==ctxMoveUp?-1:1)));return ok;}
   case ctxCreateChannel:{if(!hasTrack||!production.createChannel||trackLinked(track))return false;const bool ok=production.createChannel(track);refresh(true);return ok;}
   case ctxDuplicateTrack:{
    if(!hasTrack)return false;
    if(trackLinked(track)&&production.duplicate){const bool ok=production.duplicate(track);refresh(true);if(ok)selectFromMixer(track+1);return ok;}   /* Phase 4A: channel and track together */
    return applyEdit("Duplicate track",[&](pulse::TimelineSession& s){auto t=s.tracks[(size_t)track];t.name=(t.name.isNotEmpty()?t.name:juce::String("Track"))+" Copy";t.solo=false;
     t.inserts.reset();   // effects belong to one track; the copy starts without them
     t.pluginAutomation.erase(std::remove_if(t.pluginAutomation.begin(),t.pluginAutomation.end(),[](const pulse::PluginAutomation& l){return l.slot!=pulse::instrumentAutomationSlot;}),t.pluginAutomation.end());
     s.tracks.insert(s.tracks.begin()+track+1,std::move(t));return true;},track+1);}
   case ctxDeleteTrack:
    if(!hasTrack)return false;
    if(trackLinked(track)&&production.remove){const bool ok=production.remove(track);refresh(true);if(ok&&!model.tracks.empty())selectFromMixer(std::min(track,(int)model.tracks.size()-1));return ok;}   /* Phase 4A: the track and its Mixer channel; Undo restores both */
    return applyEdit("Delete track",[&](pulse::TimelineSession& s){s.tracks.erase(s.tracks.begin()+track);return true;},std::min(track,(int)model.tracks.size()-2));
   case ctxInsertAudio:{
    const int at3=hasTrack?track+1:(int)model.tracks.size();
    if(production.insert){if(!editable()){warn("Insert track","Stop playback, live audio and recording before editing the arrangement.");return false;}   /* Phase 4A: with its Mixer channel */
     const int r=production.insert(at3,-1,"Audio "+juce::String((int)model.tracks.size()+1));if(r>=0){refresh(true);if(r>0)selectFromMixer(at3);return r>0;}}
    return applyEdit("Insert track",[&](pulse::TimelineSession& s){pulse::TimelineTrack t;t.name="Audio "+juce::String((int)s.tracks.size()+1);s.tracks.insert(s.tracks.begin()+at3,std::move(t));return true;},at3);}
   case ctxAddMarker:addMarkerAt(at);return true;
   default:break;
  }
  if(id>=ctxColour&&id<=ctxColour+pulse::channelPaletteSize){const int c=channelOf(track);if(c<0||!applyTrackColour(e.ch[c],id,ctxColour))return false;if(production.changed)production.changed();refresh();repaint();return true;}
  if(id>=ctxInsertMidi&&id<ctxInsertMidi+pulse::liveInstrumentVoice+pulse::instrumentSlots){
   const int voice=id-ctxInsertMidi;const int at3=hasTrack?track+1:(int)model.tracks.size();
   if(production.insert){if(!editable()){warn("Insert MIDI track","Stop playback, live audio and recording before editing the arrangement.");return false;}
    const int r=production.insert(at3,voice,(pulse::isInstrumentVoice(voice)?voiceName(voice):juce::String("MIDI"))+" "+juce::String((int)model.tracks.size()+1));if(r>=0){refresh(true);if(r>0)selectFromMixer(at3);return r>0;}}
   return applyEdit("Insert MIDI track",[&](pulse::TimelineSession& s){pulse::TimelineTrack t;t.instrument=voice;t.name=(pulse::isInstrumentVoice(voice)?voiceName(voice):juce::String("MIDI"))+" "+juce::String((int)s.tracks.size()+1);s.tracks.insert(s.tracks.begin()+at3,std::move(t));return true;},at3);
  }
  return false;
 }
private:
// ---- Session markers (see SessionMarkers.h) ----
 juce::Rectangle<int> rulerArea()const{return lanes.withHeight(rulerHeight).withTrimmedLeft(headingWidth());}
 double secondsAtX(int x)const{auto r=rulerArea();return juce::jlimit(0.0,std::max(0.0,seconds),(double)(x-r.getX())/std::max(1,r.getWidth())*seconds);}
 int xAtSeconds(double s)const{auto r=rulerArea();return r.getX()+(int)std::lround(r.getWidth()*s/std::max(1e-9,seconds));}
 double barSeconds()const{return 60.0/std::max(1,e.projectBpm.load())*std::max(1,e.projectBeats.load());}
 double snapped(double s)const{return snap?e.tempo().nearestBar(s):s;}   /* nearest bar line, following tempo changes */
 juce::Rectangle<int> markerFlag(int i)const{
  const auto* m=e.markers.at(i);if(!m)return {};auto r=rulerArea();const int x=xAtSeconds(m->seconds);
  const int w=juce::jlimit(18,120,juce::GlyphArrangement::getStringWidthInt(juce::Font(10.f,juce::Font::bold),m->name)+12);
  return {x,r.getY()+1,w,markerBand};
 }
 int markerAt(juce::Point<int> p)const{
  for(int i=e.markers.size()-1;i>=0;--i){auto f=markerFlag(i);if(f.expanded(3,1).contains(p)||(std::abs(p.x-f.getX())<=4&&rulerArea().contains(p)))return i;}
  return -1;
 }
 // Marker jumps: quantized to the next beat/bar/section while playing (Setlist and
 // marker menus choose the timing); otherwise the same as locate().
 void jumpTo(double s,const juce::String& label){
  if(launcher&&e.transport.isPlaying()&&launcher->quantize()!=pulse::launch::Quantize::Immediate){
   const int n=e.markers.next(e.transport.getCurrentPosition());
   launcher->launch({label,s,n>=0?e.markers.at(n)->seconds:-1.0,nullptr});repaint();return;}
  locate(s);}
 void locate(double s){if(e.transport.getLengthInSeconds()>0)e.transport.setPosition(juce::jlimit(0.0,e.transport.getLengthInSeconds(),s));repaint();}
 void renameMarker(int i){
  const auto* m=e.markers.at(i);if(!m)return;
  auto* w=new juce::AlertWindow("Rename marker","Marker name",juce::MessageBoxIconType::NoIcon,this);
  w->addTextEditor("name",m->name);w->addButton("Rename",1,juce::KeyPress(juce::KeyPress::returnKey));w->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<TimelineArrangementPage> self(this);const auto original=*m;
  w->enterModalState(true,juce::ModalCallbackFunction::create([self,w,original](int result){
   if(!self||result!=1)return;
   // The list may have changed while the dialog was open: rename the marker that is still at that spot.
   const int now=self->e.markers.indexNear(original.seconds);
   if(now>=0)self->e.markers.rename(now,w->getTextEditorContents("name"));self->repaint();}),true);
 }
 static juce::String trackKind(const pulse::TimelineTrack& t){
  static const char* voices[]={"Sine","Electric keys","Organ","Pluck","Live instrument"};
  if(!t.clips.empty())return t.notes.empty()?"Audio":"Audio + MIDI";
  return t.notes.empty()?juce::String("Empty"):pulse::isInstrumentVoice(t.instrument)?(t.instrument==pulse::liveInstrumentVoice?juce::String("Live instrument"):"Instrument "+juce::String(pulse::slotForVoice(t.instrument)+1)):juce::String(voices[juce::jlimit(0,3,t.instrument)]);}
 struct MidiPart{pulse::Frame start,end;std::size_t first,last;int low,high;};
 std::vector<std::size_t> order;   // note indices sorted by start (paint only)
 std::vector<MidiPart> midiParts(const pulse::TimelineTrack& t,pulse::Frame gap){
  std::vector<MidiPart> parts;order.resize(t.notes.size());for(std::size_t i=0;i<order.size();++i)order[i]=i;
  std::sort(order.begin(),order.end(),[&](std::size_t a,std::size_t b){return t.notes[a].start<t.notes[b].start;});
  for(std::size_t k=0;k<order.size();++k){const auto& n=t.notes[order[k]];
   if(parts.empty()||n.start>parts.back().end+gap)parts.push_back({n.start,n.start+n.length,k,k+1,n.pitch,n.pitch});
   else{auto& p=parts.back();p.end=std::max(p.end,n.start+n.length);p.last=k+1;p.low=std::min(p.low,n.pitch);p.high=std::max(p.high,n.pitch);}}
  for(auto& p:parts){p.low-=2;p.high+=2;}
  return parts;}
 void addTimingMenu(juce::PopupMenu& m){
  if(!launcher)return;juce::PopupMenu t;const auto q=launcher->quantize();
  for(int k=0;k<pulse::launch::quantizeCount;++k){auto v=pulse::launch::quantizeFromInt(k);t.addItem(20+k,pulse::launch::quantizeName(v),true,v==q);}
  m.addSeparator();m.addSubMenu("Jump while playing",t);
  if(launcher->isPending())m.addItem(4,"Cancel queued jump ("+launcher->pendingText()+")");}
 // Tempo / meter change starting at `bar` (> 1). Not while LIVE, playing or recording.
 void editTempoChange(int bar){
  if(bar<=1||!e.canEditInserts())return;const auto map=e.tempo();const auto here=map.segment(map.segmentContainingBar(bar));
  auto* w=new juce::AlertWindow("Tempo change","From bar "+juce::String(bar)+". Cues, scenes and marker jumps follow it; earlier bars keep their timing.",juce::MessageBoxIconType::NoIcon,this);
  w->addTextEditor("bpm",juce::String(here.bpm,here.bpm==std::floor(here.bpm)?0:2),"Tempo (BPM, 20-400)");w->addTextEditor("beats",juce::String(here.beats),"Beats per bar (1-16)");
  w->addButton("Set",1,juce::KeyPress(juce::KeyPress::returnKey));w->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<TimelineArrangementPage> self(this);
  w->enterModalState(true,juce::ModalCallbackFunction::create([self,w,bar](int r){
   if(!self||r!=1)return;const double bpm=w->getTextEditorContents("bpm").getDoubleValue();const int beats=w->getTextEditorContents("beats").getIntValue();
   if(!self->e.canEditInserts()||!self->e.setTempoChange(bar,bpm,beats))juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Tempo change","Use 20-400 BPM and 1-16 beats, with audio stopped.");
   self->repaint();}),true);
 }
 void showMarkerMenu(int i,double at){
  juce::PopupMenu m;juce::Component::SafePointer<TimelineArrangementPage> self(this);
  if(const auto* marker=e.markers.at(i)){
   m.addSectionHeader(marker->name);m.addItem(1,"Go to marker");m.addItem(2,"Rename...");m.addItem(3,"Delete marker");addTimingMenu(m);
   const double spot=marker->seconds;
   m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),[self,spot](int id){if(!self)return;if(id==4){if(self->launcher)self->launcher->cancel();return;}    if(id>=20&&id<20+pulse::launch::quantizeCount){if(self->launcher)self->launcher->setQuantize(pulse::launch::quantizeFromInt(id-20));return;}const int now=self->e.markers.indexNear(spot);if(now<0)return;
    if(id==1)self->jumpTo(spot,self->e.markers.at(now)->name);else if(id==2)self->renameMarker(now);else if(id==3){self->e.markers.remove(now);self->repaint();}});
  }else{
   m.addItem(1,"Add marker here");m.addItem(2,"Add marker at playhead");
   /* tempo and meter changes, at the nearest bar line (bar 1 is the project tempo) */
   const auto map=e.tempo();const int bar=(int)std::floor(map.barPosition(map.nearestBar(at))+1e-6)+1;bool exists=false;for(int k=0;k<map.count;++k)exists|=map.changes[k].bar==bar;
   m.addSeparator();m.addItem(5,bar>1?(exists?"Edit tempo change at bar ":"Tempo change at bar ")+juce::String(bar)+"...":juce::String("Tempo change (from bar 2 onwards)"),bar>1&&e.canEditInserts());
   if(exists)m.addItem(6,"Remove tempo change at bar "+juce::String(bar),e.canEditInserts());
   addTimingMenu(m);
   m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),[self,at,bar](int id){if(!self)return;if(id==4){if(self->launcher)self->launcher->cancel();return;}if(id>=20&&id<20+pulse::launch::quantizeCount){if(self->launcher)self->launcher->setQuantize(pulse::launch::quantizeFromInt(id-20));}else if(id==1)self->addMarkerAt(at);else if(id==2)self->addMarkerAtPlayhead();else if(id==5)self->editTempoChange(bar);else if(id==6&&self->e.canEditInserts()){self->e.removeTempoChange(bar);self->repaint();}});
  }
 }
public:
 // Adds a marker (snapped to the bar grid when Snap is on) and returns its index, or -1.
 int addMarkerAt(double s){const int i=e.markers.add(snapped(s));repaint();return i;}
 int addMarkerAtPlayhead(){const int i=e.markers.add(e.transport.getCurrentPosition());repaint();return i;}
 bool gotoPreviousMarker(){const int i=e.markers.previous(e.transport.getCurrentPosition(),e.transport.isPlaying());if(i<0)return false;jumpTo(e.markers.at(i)->seconds,e.markers.at(i)->name);return true;}
 bool gotoNextMarker(){const int i=e.markers.next(e.transport.getCurrentPosition());if(i<0)return false;jumpTo(e.markers.at(i)->seconds,e.markers.at(i)->name);return true;}
 void setLauncher(pulse::launch::CueLauncher* l){launcher=l;}
 std::function<void()> onOpenEditor;
 bool exerciseHeaderActions(){
  if(!e.timeline||trackActions.empty())return false;
  auto& actions=*trackActions.front();
  const int track=actions.track;
  if(track<0||!actions.mute.isVisible()||!actions.solo.isVisible())return false;
  const auto before=e.timeline->trackMix((std::size_t)track);
  actions.mute.onClick();
  actions.solo.onClick();
  const auto after=e.timeline->trackMix((std::size_t)track);
  const bool updated=before.mute!=after.mute&&before.solo!=after.solo
      &&actions.mute.getToggleState()==after.mute&&actions.solo.getToggleState()==after.solo;
  actions.mute.onClick();
  actions.solo.onClick();
  return updated;
 }
 int mixerSelection()const{return selectedTrack;}
 juce::Colour mixerTrackColour(std::size_t track)const{return trackColour((int)track);}
 // ---- Phase 4A unified production tracks (ProductionTracks.h) ----
 // The main window owns Mixer channels and sets these. A linked track's mix, arm, name, creation, duplication and
 // order go through them; without them (the page on its own) the page edits the arrangement only, as before.
 struct ProductionHooks{
  std::function<bool(std::uint32_t,const pulse::TimelineTrackMix&)> setMix;   // fader, pan, mute, solo of the channel
  std::function<bool(std::uint32_t,bool)> setArm;
  std::function<bool(std::uint32_t,const juce::String&)> rename;
  std::function<void()> changed;                                             // a channel colour changed here
  std::function<int(int at,int voice,const juce::String& name)> insert;      // voice -1: audio track; -1 = not handled (plain track)
  std::function<bool(int track)> duplicate,createChannel,remove;
  std::function<bool(int track,int delta)> move;
  std::function<void(std::uint32_t)> select;
  bool active()const{return insert!=nullptr;}
 } production;
 // Main channel index of a linked track (-1: Arrangement-only, or the channel is gone).
 int channelOf(int track)const{return juce::isPositiveAndBelow(track,(int)model.tracks.size())?e.channelIndexOf(model.tracks[(size_t)track].channelUid):-1;}
 juce::Colour trackColour(int track)const{
  if(const int c=channelOf(track);c>=0)return getChannelColour(e.ch[c]);
  if(juce::isPositiveAndBelow(track,(int)model.tracks.size())&&model.tracks[(size_t)track].colour)return juce::Colour(model.tracks[(size_t)track].colour);
  return palette[(size_t)std::max(0,track)%palette.size()];}
 // The mix the Arrangement shows and edits: the channel's for a linked track, the track's own otherwise.
 pulse::TimelineTrackMix displayMix(int track)const{
  if(const int c=channelOf(track);c>=0){pulse::TimelineTrackMix m;m.gain=e.ch[c].gain.load();m.pan=e.ch[c].pan.load();m.mute=e.ch[c].mute.load();m.solo=e.ch[c].solo.load();return m;}
  return e.timeline?e.timeline->trackMix((std::size_t)track):pulse::TimelineTrackMix{};}
 bool trackLinked(int track)const{return channelOf(track)>=0;}
 bool setTrackArm(int track,bool on){const int c=channelOf(track);if(c<0||!production.setArm)return false;const bool ok=production.setArm(e.ch[c].uid,on);refresh();return ok;}
 int lastReportedSelection=-1;
 int trackCountForTest(){refresh();return (int)model.tracks.size();}
 juce::String trackKindForTest(int track){refresh();return juce::isPositiveAndBelow(track,(int)model.tracks.size())?trackKind(model.tracks[(size_t)track]):juce::String();}
 // The R button of a visible track header: shown, and its state.
 int armButtonForTest(int track){refresh();resized();for(auto& a:trackActions)if(a->track==track)return a->arm.isVisible()?(a->arm.getToggleState()?1:0):-1;return -2;}
 bool pressArmForTest(int track){refresh();resized();for(auto& a:trackActions)if(a->track==track&&a->arm.isVisible()){a->arm.onClick();return true;}return false;}
 bool pressMuteForTest(int track,bool mute){refresh();resized();for(auto& a:trackActions)if(a->track==track){(mute?a->mute:a->solo).onClick();return true;}return false;}
 void overlayChannels(){for(int i=0;i<(int)model.tracks.size();++i)if(const int c=channelOf(i);c>=0){auto& t=model.tracks[(size_t)i];t.gain=e.ch[c].gain.load();t.pan=e.ch[c].pan.load();t.mute=e.ch[c].mute.load();t.solo=e.ch[c].solo.load();}}
 void selectFromMixer(int track){
  refresh();
  if(!juce::isPositiveAndBelow(track,(int)model.tracks.size()))return;
  if(selectedTrack!=track){selectedTrack=track;selectedClip=-1;}
  if(track<firstVisibleTrack||track>=firstVisibleTrack+visibleRows()){
   firstVisibleTrack=track;
   clampScroll();
  }
  updateActions();
  repaint();
 }
 bool updateTrackMix(const pulse::TimelineSource* source,int track,
                     const std::function<void(pulse::TimelineTrackMix&)>& update){
  if(!source||source!=e.timeline.get()||track<0)return false;
  if(const int c=channelOf(track);c>=0&&production.setMix){   /* Phase 4A: one mix, on the Main channel */
   auto mix=displayMix(track);update(mix);if(!production.setMix(e.ch[c].uid,mix))return false;
   overlayChannels();selectFromMixer(track);return true;}
  auto mix=source->trackMix((std::size_t)track);
  update(mix);
  if(!e.timeline->setTrackMix((std::size_t)track,mix))return false;
  e.refreshInstrumentMix();   /* instrument tracks follow their gain, pan, mute and solo live */
  selectFromMixer(track);
  return true;
 }
 explicit TimelineArrangementPage(Engine& engine):e(engine){setOpaque(true);
  for(auto* b:{&add,&split,&erase,&edit,&snapButton,&zoomIn,&zoomOut,&rowSize,&markerAdd,&markerPrev,&markerNext})addAndMakeVisible(b);setupApprovedTools();
  markerPrev.setButtonText(juce::String::fromUTF8("\xe2\x97\x80"));markerNext.setButtonText(juce::String::fromUTF8("\xe2\x96\xb6"));
  markerAdd.setTooltip("Add a session marker at the playhead (M). Double-click the ruler to add one there; drag a marker to move it; right-click to rename or delete.");
  markerPrev.setTooltip("Go to the previous marker ([)");markerNext.setTooltip("Go to the next marker (])");
  markerAdd.onClick=[this]{addMarkerAtPlayhead();};markerPrev.onClick=[this]{gotoPreviousMarker();};markerNext.onClick=[this]{gotoNextMarker();};
  rowSize.setTooltip("Set arrangement track height: compact, standard, expanded, large or fit");rowSize.onClick=[this]{chooseTrackHeight();};
  add.onClick=[this]{if(onOpenEditor)onOpenEditor();};edit.onClick=add.onClick;
  split.onClick=[this]{splitAtPlayhead();};erase.onClick=[this]{deleteSelected();};
  snapButton.onClick=[this]{snap=!snap;updateActions();};zoomIn.onClick=[this]{zoom=std::min(8,zoom*2);seconds=extent()/zoom;repaint();};zoomOut.onClick=[this]{zoom=std::max(1,zoom/2);seconds=extent()/zoom;repaint();};
  add.setTooltip("Open the Timeline editor to import and arrange audio or MIDI clips");split.setTooltip("Split the selected audio clip at the playhead while transport is stopped");erase.setTooltip("Delete the selected audio clip after confirmation");
  refresh(true);startTimerHz(5);
 }
 void refresh(bool force=false){
  if(force||lastSource!=e.timeline.get()||lastGeneration!=e.timelineGeneration||lastStems!=e.stemFiles){
   ++modelRevision;
   lastSource=e.timeline.get();lastGeneration=e.timelineGeneration;lastStems=e.stemFiles;model=e.timelineSession();overlayChannels();individualHeights.assign(model.tracks.size(),0);dragTrack=-1;selectedTrack=-1;selectedClip=-1;firstVisibleTrack=0;seconds=extent()/zoom;waves.clear();clampScroll();updateActions();repaint();
  }else{
   if(e.timeline)for(std::size_t i=0;i<model.tracks.size();++i)e.timeline->trackMix(i).applyTo(model.tracks[i]);
   overlayChannels();updateActions();repaintChanged();
  }
 }
 // Lean UI: a periodic refresh repaints the timeline only when something it draws changed.
 // When only the playhead moved, just the old and new playhead columns are repainted.
 int playheadX()const{auto ruler=lanes.withTrimmedLeft(headingWidth());return ruler.getX()+(int)std::lround(ruler.getWidth()*e.transport.getCurrentPosition()/std::max(1e-9,seconds));}
 juce::Rectangle<int> playheadColumn(int x)const{return {x-1,lanes.getY(),3,lanes.getHeight()};}
 void repaintChanged(){
  pulse::DisplaySignature s;
  s.integer((long long)modelRevision).integer((long long)e.tempoRevision).integer(e.projectBpm.load()).integer(e.projectBeats.load()).num(seconds,1e-6).integer(zoom)
   .integer(firstVisibleTrack).integer(rowPixels).integer(selectedTrack).integer(selectedClip).integer(dragTrack).flag(snap)
   .integer(lanes.getWidth()).integer(lanes.getHeight()).integer((long long)e.markers.revision()).integer(dragMarker)
   .flag(launcher&&launcher->isPending()).num(launcher?launcher->pendingTime():0.0,1e-6);
  for(int h:individualHeights)s.integer(h);
  for(const auto& t:model.tracks)s.text(t.name).db(t.gain,.1f,-60.f).flag(t.mute).flag(t.solo);
  for(int i=0;i<(int)model.tracks.size();++i)s.integer((long long)trackColour(i).getARGB());   /* Phase 4A: channel colours */
  for(const auto& w:waves)s.integer((long long)w.thumbnail->getNumSamplesFinished()).flag(w.thumbnail->isFullyLoaded());
  const int head=playheadX();
  if(contentGate.changed(s)){repaint();lastPlayhead=head;return;}
  if(head!=lastPlayhead){repaint(playheadColumn(lastPlayhead));repaint(playheadColumn(head));lastPlayhead=head;}
 }
 pulse::RepaintGate contentGate;int lastPlayhead=-1;
 void resized()override{
  if(approved){resizedApproved();return;}
  auto bounds=getLocalBounds().reduced(3);bool narrow=bounds.getWidth()<540;auto top=bounds.removeFromTop(30);
  auto place=[](juce::TextButton& b,juce::Rectangle<int>& r,int width){b.setBounds(r.removeFromLeft(std::min(width,r.getWidth())).reduced(1));};
  place(add,top,82);place(split,top,52);place(erase,top,57);place(edit,top,94);
  auto options=narrow?bounds.removeFromTop(30):top;
  place(rowSize,options,88);place(snapButton,options,83);place(zoomOut,options,27);place(zoomIn,options,27);options.removeFromLeft(8);place(markerAdd,options,82);place(markerPrev,options,27);place(markerNext,options,27);
  bounds.removeFromTop(2);lanes=bounds;clampScroll();updateTrackActions();
 }
 // Clips (waveforms) and MIDI parts of one lane; shared by the approved and the previous layouts.
 void paintLaneContent(juce::Graphics& g,int index,juce::Rectangle<int> row,double barSeconds){
   const auto& t=model.tracks[(size_t)index];auto colour=trackColour(index);
   for(int c=0;c<(int)t.clips.size();++c){const auto& clip=t.clips[(size_t)c];int left=(int)xAt(clip.start,row),right=(int)xAt(clip.start+clip.length,row);if(right<=row.getX()||left>=row.getRight())continue;
    auto box=juce::Rectangle<int>(left,row.getY()+4,std::max(4,right-left-2),std::max(1,row.getHeight()-8)).getIntersection(row);
    if(box.isEmpty())continue;
    const bool selected=selectedTrack==index&&selectedClip==c;
    g.setColour(PulseTheme::trackSurface.interpolatedWith(colour,selected?.48f:.30f));g.fillRoundedRectangle(box.toFloat(),4);
    g.setColour(colour);g.fillRect(box.getX()+2,box.getY(),std::max(0,box.getWidth()-4),2);
    if(selected)g.drawRoundedRectangle(box.toFloat().reduced(.5f),4,1);
    auto content=box.reduced(5,2);g.setFont(10.f);g.drawFittedText(clip.original().getFileNameWithoutExtension()+editTag(clip),content.removeFromTop(std::min(14,content.getHeight())),juce::Justification::centredLeft,1);
    if(auto* w=waveFor(clip.file);w&&w->getTotalLength()>0&&content.getHeight()>3&&content.getWidth()>3){
     const double timelineLeft=(double)(content.getX()-row.getX())/std::max(1,row.getWidth())*seconds;
     const double timelineRight=(double)(content.getRight()-row.getX())/std::max(1,row.getWidth())*seconds;
     const double clipStart=clip.start/pulse::timelineRate,offset=clip.offset/pulse::timelineRate;
     const double clipSeconds=clip.length/pulse::timelineRate;
     const double localLeft=juce::jlimit(0.0,clipSeconds,timelineLeft-clipStart),localRight=juce::jlimit(0.0,clipSeconds,timelineRight-clipStart);
     // Reversed clips (Phase 7) show the source mirrored, as they play.
     const double a=clip.reverse?clipSeconds-localRight:localLeft,b=clip.reverse?clipSeconds-localLeft:localRight;
     const double sourceStart=juce::jlimit(0.0,w->getTotalLength(),offset+a*clip.playbackRate);
     const double sourceEnd=juce::jlimit(sourceStart,w->getTotalLength(),offset+b*clip.playbackRate);
     if(sourceEnd>sourceStart){g.setColour(colour.withAlpha(.85f));juce::Graphics::ScopedSaveState state(g);
      if(clip.reverse)g.addTransform(juce::AffineTransform::scale(-1.f,1.f,(float)content.getCentreX(),0.f));
      w->drawChannels(g,content,sourceStart,sourceEnd,1.f);}
    }
   }
   // MIDI parts (as in the approved frame): notes grouped into regions separated by a gap of
   // more than one bar, each drawn like a clip with its label and the notes scaled to its range.
   for(const auto& part:midiParts(t,(pulse::Frame)std::llround(barSeconds*pulse::timelineRate))){
    int left=(int)xAt(part.start,row),right=(int)xAt(part.end,row);if(right<=row.getX()||left>=row.getRight())continue;
    auto box=juce::Rectangle<int>(left,row.getY()+4,std::max(4,right-left-2),std::max(1,row.getHeight()-8)).getIntersection(row);if(box.isEmpty())continue;
    g.setColour(PulseTheme::trackSurface.interpolatedWith(colour,.30f));g.fillRoundedRectangle(box.toFloat(),4);
    g.setColour(colour);g.fillRect(box.getX()+2,box.getY(),std::max(0,box.getWidth()-4),2);
    auto content=box.reduced(5,2);
    if(content.getHeight()>=24){g.setFont(10.f);g.setColour(PulseTheme::text);g.drawFittedText(t.name.isNotEmpty()?t.name:juce::String("MIDI"),content.removeFromTop(14),juce::Justification::centredLeft,1);}
    const int span=std::max(1,part.high-part.low);
    for(std::size_t k=part.first;k<part.last;++k){const auto& note=t.notes[order[k]];
     int nl=(int)xAt(note.start,row),nr=(int)xAt(note.start+note.length,row);if(nr<=content.getX()||nl>=content.getRight())continue;
     const int noteY=content.getY()+(part.high-note.pitch)*std::max(1,content.getHeight()-3)/span;
     g.setColour(colour.brighter(.25f));g.fillRoundedRectangle(juce::Rectangle<float>((float)nl,(float)noteY,(float)std::max(3,nr-nl-1),3.f).getIntersection(content.toFloat()),1);}
   }
 }
 void paint(juce::Graphics& g)override{
  g.fillAll(approved?PulseTheme::bgPrimary:pulse::look::c(0xff191b1f));auto body=lanes;if(body.isEmpty())return;
  if(approved){g.setColour(PulseTheme::border);if(toolDivider>=0)g.drawVerticalLine(toolDivider,12.f,(float)lanes.getY()-12.f);g.drawHorizontalLine(lanes.getY()-1,0.f,(float)getWidth());
   g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(19.5f));g.drawText("Snap",snapCaption,juce::Justification::centredLeft,false);}
  else{g.setColour(PulseTheme::arrangementToolbar);g.fillRect(0,0,getWidth(),lanes.getY());}
  auto ruler=body.removeFromTop(rulerHeight);auto label=ruler.removeFromLeft(headingWidth());
  if(!approved){g.setColour(PulseTheme::trackHeading);g.fillRect(label);g.setColour(pulse::look::c(0xff373e46));g.drawRect(label);
  g.setColour(PulseTheme::muted);g.setFont(10.f);g.drawFittedText(juce::String(model.tracks.size())+" AUDIO / MIDI TRACKS",label.reduced(7,0),juce::Justification::centredLeft,1);
  g.setColour(PulseTheme::trackHeading);g.fillRect(ruler);}
  /* Bar lines follow the tempo map (tempo and meter changes); with no changes they are evenly spaced as before. */
  const auto tempoMap=e.tempo();const double barSeconds=tempoMap.segment(0).beats*60.0/tempoMap.segment(0).bpm;
  const int bars=std::max(1,(int)std::ceil(tempoMap.barPosition(seconds)-1e-9));const int interval=approved?approvedBarInterval(ruler.getWidth(),bars):std::max(1,bars/23);
  std::vector<double> barStart;barStart.reserve((size_t)bars+2);for(int i=0;i<=bars+1;++i)barStart.push_back(tempoMap.secondsAtBar(i+1));
  for(int i=0;i<=bars;i+=interval){int x=ruler.getX()+(int)std::lround(ruler.getWidth()*barStart[(size_t)i]/seconds);if(x>ruler.getRight())break;if(approved){g.setColour(PulseTheme::text.withAlpha(.85f));g.setFont(PulseTheme::font(17.5f));g.drawText(juce::String(i+1),x-20,ruler.getY()+8,40,20,juce::Justification::centred);g.setColour(PulseTheme::border);g.drawVerticalLine(x,(float)ruler.getBottom()-6,(float)ruler.getBottom());continue;}
   g.setColour(pulse::look::c(0xff373e46));g.drawVerticalLine(x,(float)ruler.getY(),(float)ruler.getBottom());g.setColour(PulseTheme::muted);g.setFont(10.f);g.drawText(juce::String(i+1),x+3,ruler.getY()+12,40,15,juce::Justification::centredLeft);}
  for(int k=0;k<tempoMap.count;++k){const auto& c=tempoMap.changes[k];const double at=tempoMap.secondsAtBar(c.bar);if(at>seconds)break;   /* tempo change flags under the bar numbers */
   const int x=ruler.getX()+(int)std::lround(ruler.getWidth()*at/seconds);g.setColour(pulse::look::c(0xffe0a84a));g.fillRect(x,ruler.getBottom()-4,2,4);g.setFont(9.f);g.drawText(juce::String(c.bpm,c.bpm==std::floor(c.bpm)?0:1)+" | "+juce::String(c.beatsPerBar)+"/4",x+3,ruler.getBottom()-13,70,11,juce::Justification::centredLeft);}
  const int visible=visibleRows();
  for(int slot=0;slot<visible;++slot){int index=slot+firstVisibleTrack;const int rowHeight=heightFor(index);auto row=body.removeFromTop(rowHeight);if(row.isEmpty())break;
   if(approved){const auto parts=approvedHeader(row);auto head=row.removeFromLeft(headingWidth());g.setColour(selectedTrack==index?PulseTheme::selection.withAlpha(.6f):PulseTheme::bgPrimary);g.fillRect(head);
    g.setColour(PulseTheme::border.withAlpha(.6f));g.drawHorizontalLine(head.getBottom()-1,(float)head.getX(),(float)head.getRight());g.drawVerticalLine(head.getRight()-1,(float)head.getY(),(float)head.getBottom());
    if(index<(int)model.tracks.size()){const auto& t=model.tracks[(size_t)index];g.setColour(trackColour(index));g.fillRoundedRectangle(parts.bar.toFloat(),2.5f);
     g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(pulse::strip::designFont(17.f)));g.drawFittedText(t.name.isNotEmpty()?t.name:"Track "+juce::String(index+1),parts.name.withRight(parts.m.getX()-6),juce::Justification::centredLeft,1,.8f);
     g.setColour(PulseTheme::text.withAlpha(.82f));g.setFont(pulse::strip::readoutFont());g.drawText(pulse::strip::approvedDb(juce::Decibels::gainToDecibels(t.gain,-60.f),-60.0),parts.db,juce::Justification::centredRight,false);}
    g.setColour(index%2?PulseTheme::bgPrimary.brighter(.03f):PulseTheme::bgPrimary);g.fillRect(row);
    {const bool showBeats=false;juce::ignoreUnused(showBeats);for(int i=0;i<=bars;i+=interval){const int x=row.getX()+(int)std::lround(row.getWidth()*barStart[(size_t)i]/seconds);if(x>row.getRight())break;g.setColour(PulseTheme::border.withAlpha(.35f));g.drawVerticalLine(x,(float)row.getY(),(float)row.getBottom());}}
    g.setColour(PulseTheme::border.withAlpha(.5f));g.drawHorizontalLine(row.getBottom()-1,(float)row.getX(),(float)row.getRight());
    if(index>=(int)model.tracks.size())continue;
    paintLaneContent(g,index,row,barSeconds);continue;}
   auto head=row.removeFromLeft(headingWidth());g.setColour(selectedTrack==index?PulseTheme::selectedTrack:PulseTheme::trackSurface);g.fillRect(head);g.setColour(pulse::look::c(0xff373e46));g.drawRect(head);
   g.setColour(index<(int)model.tracks.size()?trackColour(index):PulseTheme::border);g.fillRect(head.removeFromLeft(3));
   if(index<(int)model.tracks.size()){
    const auto& t=model.tracks[(size_t)index];auto content=head.reduced(9,1).withTrimmedRight((headingWidth()>=220?66:40)+(channelOf(index)>=0?actionWidth+actionSpacing:0));
    auto number=content.removeFromLeft(27);
    auto title=content.removeFromTop(std::min(content.getHeight(),std::max(14,rowHeight/2)));
    g.setFont(9.f);g.setColour(PulseTheme::railCaption);
    g.drawFittedText(juce::String(index+1).paddedLeft('0',2),number.withHeight(title.getHeight()),juce::Justification::centredLeft,1);
    g.setFont(11.f);g.setColour(PulseTheme::text);
    g.drawFittedText(t.name.isNotEmpty()?t.name:"Track "+juce::String(index+1),title,juce::Justification::centredLeft,1);
    g.setColour(PulseTheme::muted);g.setFont(10.f);g.drawFittedText((t.mute?"MUTED ":t.solo?"SOLO ":"")+trackKind(t)+(production.active()&&!t.linked()?juce::String(" | Arrangement only"):juce::String())+" | "+juce::String(juce::Decibels::gainToDecibels(t.gain,-60.f),1)+" dB",content,juce::Justification::centredLeft,1);
   }
   g.setColour(index%2?pulse::look::c(0xff1a1d21):pulse::look::c(0xff181a1e));g.fillRect(row);
   // Draw the beat grid after filling each lane, before painting any clips.
   const bool showBeats=row.getWidth()*barSeconds/seconds>=40;
   for(int i=0;i<=bars;i+=interval){const double a=barStart[(size_t)i],b=barStart[(size_t)std::min(i+1,bars+1)];const int subdivisions=showBeats?std::max(1,tempoMap.beatsAt(a+1e-9)):1;
    for(int beat=0;beat<subdivisions;++beat){double at=a+(b-a)*beat/subdivisions;if(at>=seconds)break;int x=row.getX()+(int)std::lround(row.getWidth()*at/seconds);g.setColour(juce::Colour(beat==0?0xff30353b:0xff23272c));g.drawVerticalLine(x,(float)row.getY(),(float)row.getBottom());}}
   g.setColour(pulse::look::c(0xff373e46));g.drawHorizontalLine(row.getBottom()-1,(float)row.getX(),(float)row.getRight());
   if(index>=(int)model.tracks.size())continue;
   paintLaneContent(g,index,row,barSeconds);
  }
  for(int i=0;i<e.markers.size();++i){// session markers: flag in the ruler, faint line through the lanes
   const int x=xAtSeconds(e.markers.at(i)->seconds);if(x<ruler.getX()||x>ruler.getRight())continue;
   const bool active=i==dragMarker;const auto colour=juce::Colour(active?0xfff6c98d:0xffefb379);
   g.setColour(colour.withAlpha(.30f));g.drawVerticalLine(x,(float)ruler.getBottom(),(float)lanes.getBottom());
   auto flag=markerFlag(i).getIntersection(ruler);if(flag.isEmpty())continue;
   g.setColour(pulse::look::c(0xff2a2318));g.fillRect(flag);g.setColour(colour);g.fillRect(flag.removeFromLeft(2));g.drawVerticalLine(x,(float)ruler.getY(),(float)ruler.getBottom());
   g.setFont(juce::Font(10.f,juce::Font::bold));g.drawFittedText(e.markers.at(i)->name,flag.reduced(3,0),juce::Justification::centredLeft,1);
  }
  if(launcher&&launcher->isPending()){// queued jump: dashed line at the boundary where it will happen
   const int x=xAtSeconds(launcher->pendingTime());
   if(x>=ruler.getX()&&x<=ruler.getRight()){g.setColour(PulseTheme::cyan);const float dash[]={4.f,3.f};
    g.drawDashedLine(juce::Line<float>((float)x,(float)ruler.getY(),(float)x,(float)lanes.getBottom()),dash,2,1.5f);}}
  const int playhead=ruler.getX()+(int)std::lround(ruler.getWidth()*e.transport.getCurrentPosition()/seconds);
  if(playhead>=ruler.getX()&&playhead<=ruler.getRight()){g.setColour(approved?PulseTheme::text:PulseTheme::playhead);g.drawVerticalLine(playhead,(float)(approved?ruler.getBottom()-10:lanes.getY()),(float)lanes.getBottom());
   if(approved){juce::Path tri;const float y=(float)ruler.getBottom()-12.f;tri.addTriangle((float)playhead-8.f,y,(float)playhead+8.f,y,(float)playhead,y+12.f);g.fillPath(tri);}}
  if(model.tracks.empty()){g.setColour(PulseTheme::muted);g.setFont(12.f);g.drawFittedText("No arrangement tracks yet. Open the editor to add audio clips or MIDI parts.",clipRegion().reduced(12),juce::Justification::centred,2);}
 }
 void mouseDown(const juce::MouseEvent& ev)override{
  if(rulerArea().contains(ev.getPosition())){// ruler: markers and click-to-locate
   const int hit=markerAt(ev.getPosition());
   if(ev.mods.isPopupMenu()){showMarkerMenu(hit,snapped(secondsAtX(ev.x)));return;}
   if(hit>=0){dragMarker=hit;markerMoved=false;if(e.transport.isPlaying())jumpTo(e.markers.at(hit)->seconds,e.markers.at(hit)->name);else locate(e.markers.at(hit)->seconds);return;}
   locate(snapped(secondsAtX(ev.x)));return;
  }
  if(ev.mods.isPopupMenu()){
   if(lanes.withTrimmedTop(rulerHeight).withWidth(headingWidth()).contains(ev.getPosition())){showTrackMenu(trackAt(ev.y));return;}
   if(clipRegion().contains(ev.getPosition())){   // a clip (selects it first) or empty lane space
    const int row=trackAt(ev.y);const double at=secondsAtX(ev.x);int hit=-1;
    if(juce::isPositiveAndBelow(row,(int)model.tracks.size())){const auto& clips=model.tracks[(size_t)row].clips;const auto f=frameOf(at);
     for(int c=0;c<(int)clips.size();++c)if(f>=clips[(size_t)c].start&&f<=clips[(size_t)c].start+clips[(size_t)c].length){hit=c;break;}}
    selectedTrack=juce::isPositiveAndBelow(row,(int)model.tracks.size())?row:-1;selectedClip=hit;updateActions();repaint();
    showContextMenu(selectedTrack,hit,false,at);
   }
   return;
  }
  auto area=clipRegion();auto header=lanes.withTrimmedTop(rulerHeight).withWidth(headingWidth());dragTrack=-1;if(header.contains(ev.getPosition())){int i=trackAt(ev.y,true);if(i>=0){dragTrack=i;dragHeight=heightFor(i);return;}selectedTrack=trackAt(ev.y);selectedClip=-1;updateActions();repaint();return;}if(!area.contains(ev.getPosition()))return;
  int row=trackAt(ev.y);selectedTrack=juce::isPositiveAndBelow(row,(int)model.tracks.size())?row:-1;selectedClip=-1;
  double sec=(double)(ev.x-area.getX())/std::max(1,area.getWidth())*seconds;
  if(selectedTrack>=0){const auto& clips=model.tracks[(size_t)selectedTrack].clips;for(int c=0;c<(int)clips.size();++c){if(sec>=clips[(size_t)c].start/pulse::timelineRate&&sec<=(clips[(size_t)c].start+clips[(size_t)c].length)/pulse::timelineRate){selectedClip=c;break;}}}
  if(e.transport.getLengthInSeconds()>0){if(snap)sec=e.tempo().nearestBar(sec);e.transport.setPosition(juce::jlimit(0.0,e.transport.getLengthInSeconds(),sec));}
  updateActions();repaint();
 }
 void mouseMove(const juce::MouseEvent& ev)override{const auto header=lanes.withTrimmedTop(rulerHeight).withWidth(headingWidth());setMouseCursor(header.contains(ev.getPosition())&&trackAt(ev.y,true)>=0?juce::MouseCursor::UpDownResizeCursor:juce::MouseCursor::NormalCursor);}
 void mouseDoubleClick(const juce::MouseEvent& ev)override{
  if(rulerArea().contains(ev.getPosition())&&markerAt(ev.getPosition())<0)addMarkerAt(secondsAtX(ev.x));
  else if(const int hit=markerAt(ev.getPosition());hit>=0)renameMarker(hit);
 }
 void mouseDrag(const juce::MouseEvent& ev)override{
  if(dragMarker>=0){if(ev.getDistanceFromDragStart()<3&&!markerMoved)return;
   const int moved=e.markers.move(dragMarker,snapped(secondsAtX(ev.x)));if(moved>=0){dragMarker=moved;markerMoved=true;}repaint();return;}
  if(juce::isPositiveAndBelow(dragTrack,(int)individualHeights.size())){individualHeights[(size_t)dragTrack]=juce::jlimit(30,180,dragHeight+ev.getDistanceFromDragStartY());updateTrackActions();repaint();}}
 void mouseUp(const juce::MouseEvent&)override{if(dragMarker>=0){if(markerMoved)if(const auto* m=e.markers.at(dragMarker))locate(m->seconds);dragMarker=-1;repaint();return;}if(dragTrack>=0){dragTrack=-1;clampScroll();updateTrackActions();repaint();}}
 void mouseWheelMove(const juce::MouseEvent& ev,const juce::MouseWheelDetails& wheel)override{
  if(!lanes.withTrimmedTop(rulerHeight).contains(ev.getPosition())||maxFirstTrack()==0)return;
  int maximum=maxFirstTrack();firstVisibleTrack=juce::jlimit(0,maximum,firstVisibleTrack+(wheel.deltaY<0?3:-3));updateTrackActions();repaint();
 }
};
