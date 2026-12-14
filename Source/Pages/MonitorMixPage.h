#pragma once
// Phase 2 (P2-IEM-01): Routing > Monitor mixes. Optional musician monitor (IEM / wedge) mixes, kept out of the Main and
// Broadcast workflow: nothing appears on the mixer strips or the output patch until a mix is added here.
// One mix is edited at a time: name, output, tap (channel processing or raw input), pre / post fader, level, mute, and
// a send and pan per Main channel. Every mix adds 0 samples of latency (MonitorMix.h).
#include "OutputTargetPicker.h"
#include "../MixerStrip.h"
#include "../UI/EnterpriseTheme.h"

class MonitorMixPage : public Component {
 Engine& e;OwnedArray<Strip>& strips;
 Label title,note,mixLabel,outLabel,tapLabel,levelLabel,status,empty;
 ComboBox mix,route,tap;TextButton add{"+ Add monitor mix"},remove{"Remove"};ToggleButton post{"Post-fader (follows FOH fader and mute)"},mute{"Mute"};
 TextEditor name;Slider level;StringArray lastOutputs;int lastCount=-1;std::uint64_t lastMixes=~0ull;
 struct Row : Component {
  Label label;Slider send,pan;
  Row(){addAndMakeVisible(label);addAndMakeVisible(send);addAndMakeVisible(pan);PulseTheme::style(label,11,false);
   send.setSliderStyle(Slider::LinearHorizontal);send.setRange(-60,6,.1);send.setSkewFactorFromMidPoint(-12);send.setTextBoxStyle(Slider::TextBoxRight,false,60,18);send.setTextValueSuffix(" dB");
   send.textFromValueFunction=[](double v){return v<=-59.95?String("Off"):String(v,1)+" dB";};
   pan.setSliderStyle(Slider::LinearHorizontal);pan.setRange(-1,1,.01);pan.setTextBoxStyle(Slider::NoTextBox,false,0,0);pan.setDoubleClickReturnValue(true,0.0);pan.setTooltip("Pan in this monitor mix (double-click: centre)");}
  void resized()override{auto r=getLocalBounds().reduced(2,1);label.setBounds(r.removeFromLeft(std::min(170,r.getWidth()/3)));pan.setBounds(r.removeFromRight(std::min(110,r.getWidth()/4)));send.setBounds(r.reduced(4,0));}
 };
 Component rows;Viewport viewport;OwnedArray<Row> rowList;
 int current()const{const int id=mix.getSelectedId();return id>0?id-1:-1;}
 bool exists(int m)const{return m>=0&&m<pulse::iem::maxMixes&&e.iem[(size_t)m].exists.load();}
 static float toGain(double db){return db<=-59.95?0.f:Decibels::decibelsToGain((float)db);}
 static double toDb(float g){return g<=0.f?-60.0:std::max(-60.0,(double)Decibels::gainToDecibels(g));}
 void message(const String& m){if(m.isNotEmpty()&&!quiet)AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Monitor mix",m);lastMessage=m;}
 void rebuildMixList(){const int keep=current();mix.clear(dontSendNotification);int first=-1;
  for(int m=0;m<pulse::iem::maxMixes;++m)if(exists(m)){mix.addItem(e.monitorMixName(m),m+1);if(first<0)first=m;}
  mix.setSelectedId(exists(keep)?keep+1:first>=0?first+1:0,dontSendNotification);}
 void rebuildRows(){rowList.clear();rows.removeAllChildren();
  for(int c=0;c<e.channelCount();++c){auto* r=rowList.add(new Row());rows.addAndMakeVisible(r);
   r->send.onValueChange=[this,c,r]{if(exists(current()))e.setMonitorSend(c,current(),toGain(r->send.getValue()));};
   r->pan.onValueChange=[this,c,r]{if(exists(current()))e.setMonitorPan(c,current(),(float)r->pan.getValue());};}
  layoutRows();}
 void layoutRows(){const int h=26;rows.setSize(std::max(10,viewport.getMaximumVisibleWidth()),h*rowList.size());for(int i=0;i<rowList.size();++i)rowList[i]->setBounds(0,i*h,rows.getWidth(),h);}
 void loadMix(){const int m=current();const bool on=exists(m);
  for(auto* c:std::array<Component*,8>{&remove,&name,&route,&tap,&post,&level,&mute,&viewport})c->setEnabled(on);
  empty.setVisible(!on);viewport.setVisible(on);if(!on){status.setText("",dontSendNotification);return;}
  const auto& x=e.iem[(size_t)m];if(!name.hasKeyboardFocus(true))name.setText(x.name.isNotEmpty()?x.name:e.monitorMixName(m),dontSendNotification);
  tap.setSelectedId(x.tap.load()==pulse::iem::tapInput?2:1,dontSendNotification);post.setToggleState(x.postFader.load(),dontSendNotification);mute.setToggleState(x.mute.load(),dontSendNotification);
  if(!level.isMouseButtonDown())level.setValue(toDb(x.gain.load()),dontSendNotification);
  for(int c=0;c<rowList.size()&&c<e.channelCount();++c){auto* r=rowList[c];r->label.setText(c<strips.size()&&strips[c]->name.getText().isNotEmpty()?strips[c]->name.getText():"Channel "+String(c+1),dontSendNotification);
   if(!r->send.isMouseButtonDown())r->send.setValue(toDb(e.ch[c].iemSend[(size_t)m].load()),dontSendNotification);
   if(!r->pan.isMouseButtonDown())r->pan.setValue(e.ch[c].iemPan[(size_t)m].load(),dontSendNotification);}}
 String lastMessage;bool quiet=false;
public:
 MonitorMixPage(Engine& engine,OwnedArray<Strip>& s):e(engine),strips(s){
  for(auto* c:std::array<Component*,18>{&title,&note,&mixLabel,&outLabel,&tapLabel,&levelLabel,&status,&empty,&mix,&route,&tap,&add,&remove,&post,&mute,&name,&level,&viewport})addAndMakeVisible(c);
  title.setText("MONITOR MIXES (IEM)",dontSendNotification);PulseTheme::style(title,14,true);
  note.setText("Optional mixes for performers' in-ear or wedge monitors. Each has its own output and a send per channel, taken before plug-in inserts, "
               "Main latency compensation and the Broadcast mixer, so it adds 0 samples to the interface round trip. Pre-fader by default: FOH moves do not change a performer's mix.",dontSendNotification);
  PulseTheme::style(note,11,false,PulseTheme::muted);note.setJustificationType(Justification::topLeft);
  empty.setText("No monitor mixes. Add one when a performer needs a personal mix.",dontSendNotification);PulseTheme::style(empty,12,false,PulseTheme::muted);empty.setJustificationType(Justification::centred);
  mixLabel.setText("Mix",dontSendNotification);outLabel.setText("Output",dontSendNotification);tapLabel.setText("Source",dontSendNotification);levelLabel.setText("Level",dontSendNotification);
  for(auto* l:{&mixLabel,&outLabel,&tapLabel,&levelLabel})PulseTheme::style(*l,11,false,PulseTheme::muted);PulseTheme::style(status,11,false,PulseTheme::muted);
  tap.addItem("Channel (after channel EQ and dynamics, before inserts)",1);tap.addItem("Input (trim and polarity only)",2);
  level.setSliderStyle(Slider::LinearHorizontal);level.setRange(-60,6,.1);level.setSkewFactorFromMidPoint(-12);level.setTextBoxStyle(Slider::TextBoxRight,false,60,20);level.setTextValueSuffix(" dB");
  name.setTextToShowWhenEmpty("Name, e.g. Drummer IEM",PulseTheme::muted);name.onReturnKey=name.onFocusLost=[this]{if(exists(current())){e.setMonitorMixName(current(),name.getText());rebuildMixList();}};
  mix.onChange=[this]{loadMix();refresh();};
  add.onClick=[this]{const int m=e.addMonitorMix();if(m<0){message("All "+String(pulse::iem::maxMixes)+" monitor mixes are in use.");return;}rebuildMixList();mix.setSelectedId(m+1,dontSendNotification);loadMix();refresh();};
  remove.onClick=[this]{if(!exists(current()))return;e.removeMonitorMix(current());rebuildMixList();loadMix();refresh();};
  route.onChange=[this]{const int m=current();if(!exists(m))return;int id=route.getSelectedId();if(id<=0)return;
   if(pulse::ioui::isMonoItem(id)){String why;const int p=e.outputTargetPair(pulse::io::Target{id-pulse::ioui::monoBase,-1},&why);if(p<0){message(why.isNotEmpty()?why:String("That output cannot be used."));pulse::ioui::select(route,e,e.iem[(size_t)m].pair.load(),e.activeChannelNames(false));return;}id=p+2;}   /* Phase 3 Mono output item */
   if(id==pulse::ioui::pickerId){pulse::ioui::select(route,e,e.iem[(size_t)m].pair.load(),e.activeChannelNames(false));message("Define custom outputs in Routing > Output patch first; they then appear in this list.");return;}
   if(auto why=e.setMonitorMixPair(m,id-2);why.isNotEmpty()){message(why);pulse::ioui::select(route,e,e.iem[(size_t)m].pair.load(),e.activeChannelNames(false));}refresh();};
  tap.onChange=post.onClick=[this]{if(exists(current()))e.setMonitorMixTap(current(),tap.getSelectedId()==2?pulse::iem::tapInput:pulse::iem::tapChannel,post.getToggleState());};
  level.onValueChange=mute.onClick=[this]{if(exists(current()))e.setMonitorMixLevel(current(),toGain(level.getValue()),mute.getToggleState());};
  viewport.setViewedComponent(&rows,false);viewport.setScrollBarsShown(true,false);
  rebuildMixList();refresh();}
 // Message thread, from the console timer.
 void refresh(){
  std::uint64_t mixes=0;for(int m=0;m<pulse::iem::maxMixes;++m)if(exists(m))mixes|=1ull<<m;
  if(mixes!=lastMixes){lastMixes=mixes;rebuildMixList();}
  if(e.channelCount()!=lastCount){lastCount=e.channelCount();rebuildRows();}
  const auto outputs=e.activeChannelNames(false);const auto k=pulse::ioui::key(outputs,e);
  const int m=current();
  if(k!=lastOutputs||route.getNumItems()==0){lastOutputs=k;pulse::ioui::fill(route,e,outputs,"No output");}
  if(exists(m)&&!route.isPopupActive())pulse::ioui::select(route,e,e.iem[(size_t)m].pair.load(),outputs);
  loadMix();
  if(exists(m)){const auto& x=e.iem[(size_t)m];const int p=x.pair.load();const bool live=e.enabled.load()&&!e.deviceFault.load();
   const String routeState=p<0?"Internal (no output) | ":!x.available.load()?"Internal (output unavailable) | ":"";
   status.setText((!live?String("Engine disconnected"):routeState+(x.mute.load()?String("Muted"):
    String(Decibels::gainToDecibels(std::max(x.peakL.load(),x.peakR.load()),-100.f),1)+" dBFS peak"))+"  |  added latency 0 samples",dontSendNotification);}
 }
 void resized()override{auto r=getLocalBounds().reduced(8);title.setBounds(r.removeFromTop(24));note.setBounds(r.removeFromTop(44));
  auto row=r.removeFromTop(28);mixLabel.setBounds(row.removeFromLeft(56));mix.setBounds(row.removeFromLeft(std::min(220,row.getWidth()/3)).reduced(2));add.setBounds(row.removeFromLeft(150).reduced(2));remove.setBounds(row.removeFromLeft(90).reduced(2));name.setBounds(row.reduced(2));
  row=r.removeFromTop(28);outLabel.setBounds(row.removeFromLeft(56));route.setBounds(row.removeFromLeft(std::min(260,row.getWidth()/2)).reduced(2));tapLabel.setBounds(row.removeFromLeft(56));tap.setBounds(row.reduced(2));
  row=r.removeFromTop(28);levelLabel.setBounds(row.removeFromLeft(56));mute.setBounds(row.removeFromRight(70));post.setBounds(row.removeFromRight(std::min(280,row.getWidth()/2)));level.setBounds(row.reduced(2));
  status.setBounds(r.removeFromTop(22));empty.setBounds(r);viewport.setBounds(r);layoutRows();}
 void paint(Graphics& g)override{g.fillAll(PulseTheme::panel);}
 // Tests.
 void setQuietForTest(bool q){quiet=q;}
 String lastMessageForTest()const{return lastMessage;}
 ComboBox& mixBoxForTest(){return mix;}
 TextButton& addButtonForTest(){return add;}
 ComboBox& routeBoxForTest(){return route;}
 Slider* sendSliderForTest(int channel){return channel>=0&&channel<rowList.size()?&rowList[channel]->send:nullptr;}
};
