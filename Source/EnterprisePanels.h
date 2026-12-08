#pragma once
#include "MixerStrip.h"
#include "UI/WorkspaceCards.h"
#include "UI/RepaintGate.h"
// Compact crosspoint table, one summing bus per input. Page only the inputs.
class RoutingMatrix : public Component {
 Engine& e;OwnedArray<Strip>& strips;std::array<String,B>& names;int page=0;TextButton prev{"<"},next{">"},openAudio{"Open audio devices"};Label range;pulse::RepaintGate gate;
 juce::Rectangle<int> grid()const{return getLocalBounds().reduced(8).withTrimmedTop(82).withTrimmedLeft(std::min(150,getWidth()/5));}
 int rows()const{return std::max(1,std::min(12,grid().getHeight()/24));}
 int rowHeight()const{return std::max(1,std::min(29,grid().getHeight()/rows()));}
public:
 RoutingMatrix(Engine& eng,OwnedArray<Strip>& s,std::array<String,B>& n):e(eng),strips(s),names(n){setOpaque(true);for(auto* c:std::array<Component*,3>{&prev,&next,&range})addAndMakeVisible(c);addChildComponent(openAudio);openAudio.onClick=[this]{if(onOpenAudio)onOpenAudio();};prev.onClick=[this]{page=std::max(0,page-1);repaint();};next.onClick=[this]{page=std::min(std::max(0,(strips.size()-1)/rows()),page+1);repaint();};PulseTheme::style(range,10,false,PulseTheme::muted);}
 // Lean UI: periodic refresh repaints only when the drawn routes, names or edit state change.
 std::function<void()> onOpenAudio; // empty state: jump to Settings > Audio devices
 void refreshDisplay(){openAudio.setVisible(strips.isEmpty());pulse::DisplaySignature s;s.flag(e.canEditInserts()).integer(page).integer(strips.size());for(auto& n:names)s.text(n);
  for(auto* x:strips)s.text(x->name.getText()).integer(x->c.bus.load());gate.repaintIfChanged(*this,s);}
 void resized()override{auto r=getLocalBounds().reduced(7).removeFromTop(29);next.setBounds(r.removeFromRight(30).reduced(1));prev.setBounds(r.removeFromRight(30).reduced(1));range.setBounds(r.removeFromRight(105));auto q=grid();openAudio.setBounds(q.withSizeKeepingCentre(std::min(q.getWidth(),170),28).translated(0,36));}
 void paint(Graphics& g)override{g.fillAll(PulseTheme::bgPrimary);pulseui::card(g,getLocalBounds(),"Input to 10 summing buses");page=std::min(page,std::max(0,(strips.size()-1)/rows()));range.setText(strips.isEmpty()?String("No channels"):String(page*rows()+1)+" - "+String(std::min(strips.size(),(page+1)*rows())),dontSendNotification);prev.setEnabled(page>0);next.setEnabled((page+1)*rows()<strips.size());auto q=grid();if(q.getWidth()<B||q.getHeight()<1)return;auto tip=getLocalBounds().reduced(8).withTrimmedTop(34).removeFromTop(24);g.setColour(PulseTheme::active);g.fillRect(tip);g.setColour(PulseTheme::cyan);g.setFont(11.f);g.drawFittedText(e.canEditInserts()?"Click a crosspoint to assign a channel to its summing bus.":"Stop LIVE, playback and recording to change routes.",tip.reduced(5),Justification::centredLeft,1);g.setColour(PulseTheme::muted);g.drawText("Input",8,q.getY()-20,100,20,Justification::centredLeft);for(int b=0;b<B;++b){auto cell=juce::Rectangle<int>(q.getX()+q.getWidth()*b/B,q.getY()-22,q.getWidth()*(b+1)/B-q.getWidth()*b/B,22);g.drawFittedText(names[b],cell.reduced(1),Justification::centred,1);}if(strips.isEmpty()){auto m=q.withSizeKeepingCentre(std::min(q.getWidth(),520),70).translated(0,-30);g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(14.f,true));g.drawFittedText("No input channels yet",m.removeFromTop(24),Justification::centred,1);g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(12.f));g.drawFittedText("Connect an interface and create mixer inputs, then assign each channel to a summing bus here.",m,Justification::centredTop,2);}for(int j=0;j<rows()&&page*rows()+j<strips.size();++j){auto* s=strips[page*rows()+j];int y=q.getY()+j*rowHeight();g.setColour(PulseTheme::border);g.drawHorizontalLine(y+rowHeight()-1,8,(float)q.getRight());g.setColour(PulseTheme::text);g.drawFittedText(s->name.getText(),8,y,q.getX()-10,rowHeight(),Justification::centredLeft,1);for(int b=0;b<B;++b){auto cell=juce::Rectangle<int>(q.getX()+q.getWidth()*b/B,y,q.getWidth()*(b+1)/B-q.getWidth()*b/B,rowHeight()).withSizeKeepingCentre(19,18).toFloat();bool on=s->c.bus.load()==b;g.setColour(on?PulseTheme::active:PulseTheme::button);g.fillRoundedRectangle(cell,3);g.setColour(on?PulseTheme::cyan:PulseTheme::border);g.drawRoundedRectangle(cell,3,1);g.setColour(on?PulseTheme::cyan:PulseTheme::muted);g.fillEllipse(cell.getCentreX()-1.5f,cell.getCentreY()-1.5f,3,3);}}}
 void mouseDown(const MouseEvent& ev)override{auto q=grid();if(!e.canEditInserts()||!q.contains(ev.getPosition())||q.isEmpty())return;int row=(ev.y-q.getY())/rowHeight(),b=(ev.x-q.getX())*B/q.getWidth(),j=page*rows()+row;if(row<rows()&&isPositiveAndBelow(j,strips.size())&&isPositiveAndBelow(b,B)){strips[j]->group.setSelectedId(b+1,sendNotificationSync);repaint();}}
};
class ScenePanel : public Component {
 // Scene snapshots are project XML (Main::captureSceneXml) and are saved with the project.
 struct Scene {bool valid=false;std::unique_ptr<XmlElement> data;};
 std::array<Scene,4> scenes;std::array<TextButton,4> captures,recalls;std::array<Label,4> sceneNames;Label info;TextButton autosave{"Enable autosave"},recover{"Recover last snapshot"};juce::Rectangle<int> table,safety,recovery;int current=-1;bool live=false;String recoveryText;pulse::RepaintGate gate;
public:
 std::function<void(int)> onCapture,onRecall;
 std::function<void()> onAutosave,onRecover;
 ScenePanel(){setOpaque(true);for(int i=0;i<4;++i){sceneNames[i].setText("Scene "+String(i+1),dontSendNotification);sceneNames[i].setEditable(false,true,false);captures[i].setButtonText("Capture");recalls[i].setButtonText("Recall");recalls[i].setColour(TextButton::buttonColourId,PulseTheme::active);for(auto* c:std::array<Component*,3>{&sceneNames[i],&captures[i],&recalls[i]})addAndMakeVisible(c);captures[i].onClick=[this,i]{if(onCapture)onCapture(i);repaint();};recalls[i].onClick=[this,i]{if(onRecall)onRecall(i);repaint();};}for(auto* c:std::array<Component*,3>{&info,&autosave,&recover})addAndMakeVisible(c);PulseTheme::style(info,11,false,PulseTheme::muted);autosave.onClick=[this]{if(onAutosave)onAutosave();};recover.onClick=[this]{if(onRecover)onRecover();};info.setText("Scenes are saved with the project. Recall keeps LIVE off.",dontSendNotification);}
 void refresh(bool isLive,bool autoOn,const String& status){live=isLive;recoveryText=status;autosave.setButtonText(autoOn?"Disable autosave":"Enable autosave");for(int i=0;i<4;++i)recalls[i].setEnabled(scenes[i].valid&&!live);
  // Lean UI: repaint only when a value drawn by paint() changes.
  pulse::DisplaySignature s;s.flag(live).text(recoveryText).integer(current).text(current>=0?sceneNames[current].getText():String());
  for(auto& x:scenes)s.flag(x.valid);
  gate.repaintIfChanged(*this,s);}
 void invalidate(){for(auto& s:scenes){s.valid=false;s.data.reset();}current=-1;info.setText("Channel layout changed; capture new scenes.",dontSendNotification);}
 void store(int i,std::unique_ptr<XmlElement> data){if(i<0||i>=4||!data)return;scenes[i].data=std::move(data);scenes[i].valid=true;info.setText("Captured Scene "+String(i+1),dontSendNotification);}
 const XmlElement* sceneData(int i)const{return i>=0&&i<4&&scenes[i].valid?scenes[i].data.get():nullptr;}
 void recalled(int i,bool ok){if(ok)current=i;info.setText(ok?String("Scene recalled; live inputs remain off."):scenes[i].valid?String("Channel layout changed; capture a new scene."):String("Capture a scene first."),dontSendNotification);}
 String sceneName(int i)const{return sceneNames[i].getText();}
 // Project: <Scenes><Slot index name><Scene .../></Slot></Scenes>
 void save(XmlElement& root)const{auto* x=root.createNewChildElement("Scenes");for(int i=0;i<4;++i){auto* slot=x->createNewChildElement("Slot");slot->setAttribute("index",i);slot->setAttribute("name",sceneNames[i].getText());if(scenes[i].valid&&scenes[i].data)slot->addChildElement(new XmlElement(*scenes[i].data));}}
 static String validate(const XmlElement& root,int channels){
  auto* x=root.getChildByName("Scenes");if(!x)return {};
  if(x->getNumChildElements()>4)return "Invalid scene section.";
  for(auto* slot:x->getChildIterator()){const int i=slot->getIntAttribute("index",-1);
   if(!slot->hasTagName("Slot")||i<0||i>=4||slot->getNumChildElements()>1||slot->getStringAttribute("name").length()>64)return "Invalid scene section.";
   if(auto* sc=slot->getChildElement(0)){if(!sc->hasTagName("Scene")||sc->getNumChildElements()!=channels)return "A saved scene does not match the project's channels.";
    for(auto* c:sc->getChildIterator())if(!c->hasTagName("Channel"))return "Invalid scene section.";}}
  return {};}
 void restore(const XmlElement& root){
  for(int i=0;i<4;++i){scenes[i]={};sceneNames[i].setText("Scene "+String(i+1),dontSendNotification);}current=-1;
  if(auto* x=root.getChildByName("Scenes"))for(auto* slot:x->getChildIterator()){const int i=slot->getIntAttribute("index",-1);if(i<0||i>=4)continue;
   if(slot->getStringAttribute("name").isNotEmpty())sceneNames[i].setText(slot->getStringAttribute("name"),dontSendNotification);
   if(auto* sc=slot->getChildElement(0)){scenes[i].data=std::make_unique<XmlElement>(*sc);scenes[i].valid=true;}}
  info.setText("Scenes are saved with the project. Recall keeps LIVE off.",dontSendNotification);repaint();}
 void paint(Graphics& g)override{g.fillAll(PulseTheme::bgPrimary);pulseui::card(g,table,"Snapshots & scenes");pulseui::card(g,safety,"Recall safety");pulseui::card(g,recovery,"Project recovery");auto a=table.reduced(8).withTrimmedTop(32);g.setFont(11.f);g.setColour(PulseTheme::muted);g.drawText("Slot",a.getX(),a.getY(),35,24,Justification::centredLeft);g.drawText("Scene",a.getX()+40,a.getY(),100,24,Justification::centredLeft);g.drawText("Contents",a.getX()+a.getWidth()/3,a.getY(),130,24,Justification::centredLeft);for(int i=0;i<4;++i){auto row=a.withTrimmedTop(24+i*38).removeFromTop(38);g.setColour(PulseTheme::border);g.drawHorizontalLine(row.getBottom()-1,(float)row.getX(),(float)row.getRight());g.setColour(PulseTheme::text);g.drawText(String(i+1),row.removeFromLeft(38),Justification::centredLeft);g.drawFittedText(scenes[i].valid?"Mix, processing, routes":"Empty",a.getX()+a.getWidth()/3,row.getY(),a.getWidth()/3,38,Justification::centredLeft,1);}a=safety.reduced(8).withTrimmedTop(64);pulseui::kv(g,a.removeFromTop(28),"Live state",live?"ON":"OFF");pulseui::kv(g,a.removeFromTop(28),"Current scene",current>=0?sceneNames[current].getText():"None");a=recovery.reduced(8).withTrimmedTop(32);g.setColour(PulseTheme::muted);g.drawFittedText(recoveryText,a.removeFromTop(28),Justification::centredLeft,1);}
 void resized()override{auto a=getLocalBounds().reduced(6);table=a.removeFromTop(222);a.removeFromTop(8);auto row=a.removeFromTop(std::min(160,a.getHeight()));safety=row.removeFromLeft((row.getWidth()-8)/2);row.removeFromLeft(8);recovery=row;auto b=table.reduced(8).withTrimmedTop(56);for(int i=0;i<4;++i){auto q=b.removeFromTop(38);q.removeFromLeft(40);sceneNames[i].setBounds(q.removeFromLeft(std::max(30,b.getWidth()/3-45)).reduced(1));recalls[i].setBounds(q.removeFromRight(65).reduced(2,6));captures[i].setBounds(q.removeFromRight(72).reduced(2,6));}info.setBounds(safety.reduced(8).withTrimmedTop(32).removeFromTop(31));auto c=recovery.reduced(8).withTrimmedTop(64);autosave.setBounds(c.removeFromTop(27).reduced(1));recover.setBounds(c.removeFromTop(27).reduced(1));}
};
