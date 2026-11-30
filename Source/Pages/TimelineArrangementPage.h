#pragma once
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"

// A native, read-only-at-audio-rate arrangement surface. Clips and notes come
// from the real TimelineSession; no sample tracks, waveforms or meters are drawn.
class TimelineArrangementPage final : public juce::Component, private juce::Timer {
 Engine& e;
 pulse::TimelineSession model;
 const pulse::TimelineSource* lastSource=nullptr;
 juce::Array<juce::File> lastStems;
 juce::TextButton add{"+ Add clip"},split{"Split"},erase{"Delete"},edit{"Open editor"},snapButton{"SNAP ON"},zoomIn{"+"},zoomOut{"-"};
 bool snap=true;int zoom=1,selectedTrack=-1,selectedClip=-1,firstVisibleTrack=0;
 double seconds=120;
 juce::Rectangle<int> lanes;
 const std::array<juce::Colour,8> palette{{juce::Colour(0xfff59e0b),juce::Colour(0xff3b82f6),juce::Colour(0xff14e8c6),juce::Colour(0xff38bdf8),juce::Colour(0xffa855f7),juce::Colour(0xffd946ef),juce::Colour(0xff10b981),juce::Colour(0xff94a3b8)}};
 int headingWidth()const{return getWidth()>560?154:getWidth()>360?126:92;}
 juce::Rectangle<int> clipRegion()const{return lanes.withTrimmedTop(38).withTrimmedLeft(headingWidth());}
 int visibleRows()const{return std::max(4,std::min(9,std::max(4,clipRegion().getHeight()/42)));}
 int laneHeight()const{return std::max(23,clipRegion().getHeight()/visibleRows());}
 double extent()const{return std::max(30.0,std::min(1800.0,model.length()/pulse::timelineRate+8.0));}
 float xAt(pulse::Frame frames,juce::Rectangle<int> lane)const{return lane.getX()+lane.getWidth()*(float)((frames/pulse::timelineRate)/seconds);}
 bool editable()const{return e.canEditInserts();}
 void warn(const juce::String& title,const juce::String& message){juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,title,message);}
 void updateActions(){const bool hasClip=selectedTrack>=0&&selectedTrack<(int)model.tracks.size()&&selectedClip>=0&&selectedClip<(int)model.tracks[(size_t)selectedTrack].clips.size();split.setEnabled(hasClip&&editable());erase.setEnabled(hasClip&&editable());snapButton.setButtonText(snap?"SNAP ON":"SNAP OFF");}
 void timerCallback()override{if(isShowing())refresh();}
 void splitAtPlayhead(){
  if(!editable()||selectedTrack<0||selectedClip<0)return;
  auto next=model;auto frame=(pulse::Frame)std::llround(e.transport.getCurrentPosition()*pulse::timelineRate);
  if(!next.split(selectedTrack,selectedClip,frame)){warn("Position the playhead","Select a clip and set the playhead inside it before splitting.");return;}
  auto error=e.setTimeline(std::move(next),e.transport.getCurrentPosition());if(error.isNotEmpty())warn("Split failed",error);else refresh(true);
 }
 void deleteSelected(){
  if(!editable()||selectedTrack<0||selectedClip<0)return;
  juce::Component::SafePointer<TimelineArrangementPage> safe(this);
  juce::AlertWindow::showOkCancelBox(juce::AlertWindow::QuestionIcon,"Delete audio clip?","Remove this clip from the current arrangement? Save your project first if you need to keep it.","Delete","Cancel",this,juce::ModalCallbackFunction::create([safe](int answer){
   if(!safe||!answer||!safe->editable())return;
   auto next=safe->model;
   if(!juce::isPositiveAndBelow(safe->selectedTrack,(int)next.tracks.size())||!juce::isPositiveAndBelow(safe->selectedClip,(int)next.tracks[(size_t)safe->selectedTrack].clips.size()))return;
   auto& clips=next.tracks[(size_t)safe->selectedTrack].clips;clips.erase(clips.begin()+safe->selectedClip);
   auto error=safe->e.setTimeline(std::move(next),safe->e.transport.getCurrentPosition());if(error.isNotEmpty())safe->warn("Delete failed",error);else safe->refresh(true);
  }));
 }
public:
 std::function<void()> onOpenEditor;
 explicit TimelineArrangementPage(Engine& engine):e(engine){
  for(auto* b:{&add,&split,&erase,&edit,&snapButton,&zoomIn,&zoomOut})addAndMakeVisible(b);
  add.onClick=[this]{if(onOpenEditor)onOpenEditor();};edit.onClick=add.onClick;
  split.onClick=[this]{splitAtPlayhead();};erase.onClick=[this]{deleteSelected();};
  snapButton.onClick=[this]{snap=!snap;updateActions();};zoomIn.onClick=[this]{zoom=std::min(8,zoom*2);seconds=extent()/zoom;repaint();};zoomOut.onClick=[this]{zoom=std::max(1,zoom/2);seconds=extent()/zoom;repaint();};
  add.setTooltip("Open the Timeline editor to import and arrange audio or MIDI clips");split.setTooltip("Split the selected audio clip at the playhead while transport is stopped");erase.setTooltip("Delete the selected audio clip after confirmation");
  refresh(true);startTimerHz(5);
 }
 void refresh(bool force=false){
  if(force||lastSource!=e.timeline.get()||lastStems!=e.stemFiles){
   lastSource=e.timeline.get();lastStems=e.stemFiles;model=e.timelineSession();selectedTrack=-1;selectedClip=-1;firstVisibleTrack=0;seconds=extent()/zoom;updateActions();repaint();
  }else repaint();
 }
 void resized()override{
  auto top=getLocalBounds().reduced(3).removeFromTop(30);
  add.setBounds(top.removeFromLeft(82).reduced(1));split.setBounds(top.removeFromLeft(52).reduced(1));erase.setBounds(top.removeFromLeft(57).reduced(1));edit.setBounds(top.removeFromLeft(94).reduced(1));
  zoomIn.setBounds(top.removeFromRight(25).reduced(1));zoomOut.setBounds(top.removeFromRight(25).reduced(1));snapButton.setBounds(top.removeFromRight(90).reduced(1));
  lanes=getLocalBounds().reduced(3).withTrimmedTop(32);
 }
 void paint(juce::Graphics& g)override{
  g.fillAll(PulseTheme::bgPrimary);auto body=lanes;if(body.isEmpty())return;
  auto ruler=body.removeFromTop(38);auto label=ruler.removeFromLeft(headingWidth());
  g.setColour(juce::Colour(0xff0c131c));g.fillRect(label);g.setColour(PulseTheme::border);g.drawRect(label);
  g.setColour(PulseTheme::muted);g.setFont(10.f);g.drawFittedText(juce::String(model.tracks.size())+" AUDIO / MIDI TRACKS",label.reduced(7,0),juce::Justification::centredLeft,1);
  g.setColour(juce::Colour(0xff0c131c));g.fillRect(ruler);
  const double barSeconds=60.0/std::max(1,e.projectBpm.load())*std::max(1,e.projectBeats.load());
  const int bars=std::max(1,(int)std::ceil(seconds/barSeconds));const int interval=std::max(1,bars/23);
  for(int i=0;i<=bars;i+=interval){int x=ruler.getX()+(int)std::lround(ruler.getWidth()*i*barSeconds/seconds);if(x>ruler.getRight())break;g.setColour(PulseTheme::border);g.drawVerticalLine(x,(float)ruler.getY(),(float)lanes.getBottom());g.setColour(PulseTheme::muted);g.setFont(10.f);g.drawText(juce::String(i+1),x+3,ruler.getY()+12,40,15,juce::Justification::centredLeft);}
  const int visible=visibleRows();const int rowHeight=laneHeight();
  for(int slot=0;slot<visible;++slot){int index=slot+firstVisibleTrack;auto row=body.removeFromTop(rowHeight);if(row.isEmpty())break;
   auto head=row.removeFromLeft(headingWidth());g.setColour(juce::Colour(0xff0c131c));g.fillRect(head);g.setColour(PulseTheme::border);g.drawRect(head);
   g.setColour(index<(int)model.tracks.size()?palette[(size_t)index%palette.size()]:PulseTheme::border);g.fillRect(head.removeFromLeft(3));
   if(index<(int)model.tracks.size()){
    const auto& t=model.tracks[(size_t)index];auto content=head.reduced(6,1);g.setFont(11.f);g.setColour(PulseTheme::text);g.drawFittedText(t.name.isNotEmpty()?t.name:"Track "+juce::String(index+1),content.removeFromTop(rowHeight/2),juce::Justification::centredLeft,1);
    g.setColour(PulseTheme::muted);g.setFont(10.f);g.drawText((t.mute?"MUTED ":t.solo?"SOLO ":"")+juce::String(juce::Decibels::gainToDecibels(t.gain,-60.f),1)+" dB",content,juce::Justification::centredLeft);
   }
   g.setColour(index%2?juce::Colour(0xff0a1119):juce::Colour(0xff0b151e));g.fillRect(row);g.setColour(PulseTheme::border);g.drawHorizontalLine(row.getBottom()-1,(float)row.getX(),(float)row.getRight());
   if(index>=(int)model.tracks.size())continue;
   const auto& t=model.tracks[(size_t)index];auto colour=palette[(size_t)index%palette.size()];
   for(int c=0;c<(int)t.clips.size();++c){const auto& clip=t.clips[(size_t)c];int left=(int)xAt(clip.start,row),right=(int)xAt(clip.start+clip.length,row);if(right<=row.getX()||left>=row.getRight())continue;
    auto box=juce::Rectangle<int>(left,row.getY()+3,std::max(4,right-left),std::max(3,rowHeight-7)).getIntersection(row);
    g.setColour(colour.withAlpha(selectedTrack==index&&selectedClip==c?.5f:.23f));g.fillRoundedRectangle(box.toFloat(),3);g.setColour(colour);g.drawRoundedRectangle(box.toFloat().reduced(.5f),3,1);
    g.setColour(PulseTheme::text);g.setFont(10.f);g.drawFittedText(clip.file.getFileNameWithoutExtension(),box.reduced(5,1),juce::Justification::centredLeft,1);
   }
   for(const auto& note:t.notes){int left=(int)xAt(note.start,row),right=(int)xAt(note.start+note.length,row);if(right<=row.getX()||left>=row.getRight())continue;int noteY=row.getY()+3+(127-note.pitch)*std::max(1,rowHeight-7)/128;
    g.setColour(colour);g.fillRoundedRectangle(juce::Rectangle<float>((float)left,(float)noteY,(float)std::max(3,right-left),4.f).getIntersection(row.toFloat()),1);
   }
  }
  const int playhead=ruler.getX()+(int)std::lround(ruler.getWidth()*e.transport.getCurrentPosition()/seconds);
  if(playhead>=ruler.getX()&&playhead<=ruler.getRight()){g.setColour(PulseTheme::cyan);g.drawVerticalLine(playhead,(float)lanes.getY(),(float)lanes.getBottom());}
  if(model.tracks.empty()){g.setColour(PulseTheme::muted);g.setFont(12.f);g.drawFittedText("No arrangement tracks yet. Open the editor to add audio clips or MIDI parts.",clipRegion().reduced(12),juce::Justification::centred,2);}
 }
 void mouseDown(const juce::MouseEvent& ev)override{
  auto area=clipRegion();if(!area.contains(ev.getPosition()))return;
  int row=(ev.y-area.getY())/laneHeight()+firstVisibleTrack;selectedTrack=juce::isPositiveAndBelow(row,(int)model.tracks.size())?row:-1;selectedClip=-1;
  double sec=(double)(ev.x-area.getX())/std::max(1,area.getWidth())*seconds;
  if(selectedTrack>=0){const auto& clips=model.tracks[(size_t)selectedTrack].clips;for(int c=0;c<(int)clips.size();++c){if(sec>=clips[(size_t)c].start/pulse::timelineRate&&sec<=(clips[(size_t)c].start+clips[(size_t)c].length)/pulse::timelineRate){selectedClip=c;break;}}}
  if(e.transport.getLengthInSeconds()>0){if(snap){double bar=60.0/std::max(1,e.projectBpm.load())*std::max(1,e.projectBeats.load());sec=std::floor(sec/bar+.5)*bar;}e.transport.setPosition(juce::jlimit(0.0,e.transport.getLengthInSeconds(),sec));}
  updateActions();repaint();
 }
 void mouseWheelMove(const juce::MouseEvent& ev,const juce::MouseWheelDetails& wheel)override{
  if(!clipRegion().contains(ev.getPosition())||model.tracks.size()<=((size_t)visibleRows()))return;
  int maximum=std::max(0,(int)model.tracks.size()-visibleRows());firstVisibleTrack=juce::jlimit(0,maximum,firstVisibleTrack+(wheel.deltaY<0?3:-3));repaint();
 }
};
