#pragma once
#include "AudioEngine.h"
#include "UI/EnterpriseTheme.h"
class BrowserPanel : public Component, private ChangeListener, private ListBoxModel {
 WildcardFileFilter filter{"*.wav;*.aiff;*.aif;*.flac;*.mp3;*.pulse;*.mid;*.midi;*.pulsefx;*.vst3;*.component","*","Assets"};
 TimeSliceThread thread{"Browser scan"};DirectoryContentsList directory{&filter,thread};
 Label title,location,footer;TextEditor search;TextButton up{"Up"},home{"Home"},projects{"Projects"},close{"x"};
 std::array<TextButton,5> categories;ListBox list{"Assets",nullptr};Array<File> rows;int category=0;
 static int kind(const File& f){if(f.hasFileExtension("pulse"))return 1;if(f.hasFileExtension("wav;aiff;aif;flac;mp3"))return 2;if(f.hasFileExtension("mid;midi"))return 3;if(f.hasFileExtension("vst3;component;pulsefx"))return 4;return 0;}
 void rebuild(){rows.clear();auto term=search.getText().trim();for(int i=0;i<directory.getNumFiles();++i){auto f=directory.getFile(i);auto k=kind(f);if(k==0) {if(!f.isDirectory())continue;}else if(category!=0&&category!=k)continue;if(term.isNotEmpty()&&!f.getFileName().containsIgnoreCase(term))continue;rows.add(f);}list.updateContent();list.repaint();footer.setText(directory.isStillLoading()?"Reading folder...":rows.isEmpty()?"No matching assets in this folder.":String(rows.size())+" assets | local files",dontSendNotification);}
 void changeListenerCallback(ChangeBroadcaster*)override{rebuild();}
 int getNumRows()override{return rows.size();}
 void activate(int row){if(!isPositiveAndBelow(row,rows.size()))return;auto f=rows[row];auto k=kind(f);if(k==0&&f.isDirectory()){setFolder(f);return;}if(k==1||k==2){if(onOpen)onOpen(f);return;}footer.setText(k==3?"MIDI file import is not wired yet.":"Manage effects in Plugin Manager.",dontSendNotification);if(k==4&&onPlugin)onPlugin();}
 void listBoxItemDoubleClicked(int row,const MouseEvent&)override{activate(row);}
 void listBoxItemClicked(int row,const MouseEvent& ev)override{if(ev.x>=ev.eventComponent->getWidth()-48)activate(row);}
 void paintListBoxItem(int row,Graphics& g,int w,int h,bool selected)override{
  if(!isPositiveAndBelow(row,rows.size()))return;auto f=rows[row];auto b=juce::Rectangle<int>(2,2,std::max(1,w-4),h-4);g.setColour(selected?PulseTheme::active:Colour(0xff121b26));g.fillRoundedRectangle(b.toFloat(),4);g.setColour(PulseTheme::border);g.drawRoundedRectangle(b.toFloat(),4,1);auto a=b.reduced(6);auto btn=a.removeFromRight(40).withSizeKeepingCentre(40,22);g.setColour(PulseTheme::button);g.fillRoundedRectangle(btn.toFloat(),4);g.setColour(PulseTheme::border);g.drawRoundedRectangle(btn.toFloat(),4,1);g.setColour(PulseTheme::cyan);g.setFont(10.f);int k=kind(f);g.drawText(k==0?"Open":k==3?"Info":k==4?"FX":"+ Add",btn,Justification::centred);
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(11,true));g.drawFittedText(f.getFileName(),a.removeFromTop(18),Justification::centredLeft,1);g.setColour(PulseTheme::muted);g.setFont(Font(Font::getDefaultMonospacedFontName(),10.f,Font::plain));g.drawFittedText(k==0?"Folder":k==1?"Pulse project":k==2?"Audio stem":k==3?"MIDI file":"Plugin / preset",a,Justification::centredLeft,1);
 }
public:
 std::function<void(const File&)> onOpen;std::function<void()> onClose,onPlugin,onInstrument;
 BrowserPanel(){
  title.setText("SOUND & ASSET BROWSER",dontSendNotification);PulseTheme::style(title,11,true);PulseTheme::style(location,10,false,PulseTheme::muted);PulseTheme::style(footer,10,false,PulseTheme::muted);
  for(auto* c:std::array<Component*,9>{&title,&location,&footer,&search,&up,&home,&projects,&close,&list})addAndMakeVisible(c);
  const char* labels[]={"All","Stems","MIDI","Inst","FX"};const int kinds[]={0,2,3,0,4};for(int i=0;i<5;++i){categories[i].setButtonText(labels[i]);addAndMakeVisible(categories[i]);categories[i].onClick=[this,i,kind=kinds[i]]{if(i==3){if(onInstrument)onInstrument();return;}category=kind;for(int j=0;j<5;++j)categories[j].setToggleState(j==i,dontSendNotification);rebuild();};}categories[0].setToggleState(true,dontSendNotification);
  search.setTextToShowWhenEmpty("Search stems, loops, presets...",PulseTheme::muted);search.onTextChange=[this]{rebuild();};list.setModel(this);list.setRowHeight(47);list.setColour(ListBox::backgroundColourId,Colour(0xff0c131c));directory.addChangeListener(this);thread.startThread();
  setFolder(File::getSpecialLocation(File::userMusicDirectory));up.onClick=[this]{setFolder(directory.getDirectory().getParentDirectory());};home.onClick=[this]{setFolder(File::getSpecialLocation(File::userHomeDirectory));};projects.onClick=[this]{setFolder(File::getSpecialLocation(File::userDocumentsDirectory));};close.onClick=[this]{if(onClose)onClose();};
 }
 ~BrowserPanel()override{directory.removeChangeListener(this);list.setModel(nullptr);directory.clear();thread.stopThread(2000);}
 void setFolder(File f){if(!f.isDirectory())f=File::getSpecialLocation(File::userHomeDirectory);directory.setDirectory(f,true,true);location.setText(f.getFileName().isEmpty()?f.getFullPathName():f.getFileName(),dontSendNotification);location.setTooltip(f.getFullPathName());rebuild();}
 void paint(Graphics& g)override{g.fillAll(Colour(0xff0c131c));g.setColour(PulseTheme::panel);g.fillRect(0,0,getWidth(),35);g.setColour(PulseTheme::border);g.drawHorizontalLine(34,0,(float)getWidth());g.drawVerticalLine(getWidth()-1,0,(float)getHeight());}
 void resized()override{auto r=getLocalBounds().reduced(7);auto top=r.removeFromTop(27);close.setBounds(top.removeFromRight(23).reduced(1));title.setBounds(top);r.removeFromTop(4);search.setBounds(r.removeFromTop(29));r.removeFromTop(3);auto a=r.removeFromTop(26);int n=5;for(auto& b:categories)b.setBounds(a.removeFromLeft(a.getWidth()/n--).reduced(1));location.setBounds(r.removeFromTop(19));a=r.removeFromTop(23);n=3;for(auto* b:{&up,&home,&projects})b->setBounds(a.removeFromLeft(a.getWidth()/n--).reduced(1));r.removeFromTop(4);footer.setBounds(r.removeFromBottom(24));list.setBounds(r);}
};
