#pragma once
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"

// A lightweight view of the actual timeline instruments and MIDI notes.
// Editing remains in TimelineEditor so both workspaces share one session.
class InstrumentsPage final : public juce::Component {
 Engine& e;
 std::array<juce::TextButton,4> select{{juce::TextButton{"Edit Sine"},juce::TextButton{"Edit Keys"},juce::TextButton{"Edit Organ"},juce::TextButton{"Edit Pluck"}}};
 juce::TextButton edit{"Open MIDI / Automation"},import{"Import MIDI / edit notes"};
 juce::Label status,midiInput,grid,voice;
 struct Note {float start=0,length=0;int pitch=60;};
 std::vector<Note> notes;
 int trackCount=0;
 float span=1;
 juce::Rectangle<int> libraryRect,controlRect,rollRect;
 static void card(juce::Graphics& g,juce::Rectangle<int> area,const juce::String& caption){
  g.setColour(PulseTheme::panel);g.fillRoundedRectangle(area.toFloat(),5);
  g.setColour(PulseTheme::border);g.drawRoundedRectangle(area.toFloat().reduced(.5f),5,1);
  g.drawLine((float)area.getX(),(float)area.getY()+34,(float)area.getRight(),(float)area.getY()+34,1);
  g.setColour(PulseTheme::text);g.setFont(juce::Font(13.f,juce::Font::bold));g.drawText(caption,area.withHeight(34).reduced(12,0),juce::Justification::centredLeft);
 }
public:
 std::function<void()> onEdit;
 explicit InstrumentsPage(Engine& engine):e(engine){
  for(auto& b:select){addAndMakeVisible(b);b.onClick=[this]{if(onEdit)onEdit();};}
  for(auto* b:{&edit,&import}){addAndMakeVisible(b);b->onClick=[this]{if(onEdit)onEdit();};}
  addAndMakeVisible(status);PulseTheme::style(status,11,false,PulseTheme::muted);status.setJustificationType(juce::Justification::centredLeft);
  for(auto* field:{&midiInput,&grid,&voice}){addAndMakeVisible(field);PulseTheme::style(*field,12);field->setColour(juce::Label::backgroundColourId,PulseTheme::header);field->setColour(juce::Label::outlineColourId,PulseTheme::border);}
  midiInput.setText("MIDI editor / imported notes",juce::dontSendNotification);grid.setText("1/4 - timeline grid",juce::dontSendNotification);voice.setText("Choose a voice in the timeline editor",juce::dontSendNotification);
  refresh();
 }
 void refresh(){
  auto session=e.timelineSession();notes.clear();trackCount=0;span=1;
  for(const auto& t:session.tracks)if(!t.notes.empty()){
   ++trackCount;
   for(const auto& n:t.notes)if(notes.size()<4000){notes.push_back({(float)n.start,(float)n.length,n.pitch});span=std::max(span,(float)(n.start+n.length));}
  }
  status.setText(trackCount==0?"No MIDI notes in the current arrangement. Open the timeline to create or import notes.":juce::String(trackCount)+" MIDI tracks | "+juce::String(notes.size())+" notes in the arrangement",juce::dontSendNotification);
  repaint();
 }
 void paint(juce::Graphics& g)override{
  g.fillAll(PulseTheme::bgPrimary);card(g,libraryRect,"Instrument library");card(g,controlRect,"MIDI controls");card(g,rollRect,"Piano roll - current arrangement");
  auto table=libraryRect.reduced(12);table.removeFromTop(45);auto head=table.removeFromTop(26);
  g.setColour(PulseTheme::muted);g.setFont(11.f);g.drawText("Instrument",head.removeFromLeft(head.getWidth()/2),juce::Justification::centredLeft);g.drawText("Engine",head,juce::Justification::centredLeft);
  constexpr const char* names[]={"Sine Synth","Electric Keys","Organ","Pluck"};
  for(int i=0;i<4;++i){auto row=table.removeFromTop(37);g.setColour(i%2?PulseTheme::panel:PulseTheme::header);g.fillRect(row);g.setColour(PulseTheme::text);g.setFont(12.f);g.drawText(names[i],row.removeFromLeft(row.getWidth()/2).reduced(5,0),juce::Justification::centredLeft);g.setColour(PulseTheme::muted);g.drawText("Native synth",row.reduced(5,0),juce::Justification::centredLeft);}
  auto message=libraryRect.reduced(12);message.removeFromTop(45+26+4*37+12);auto banner=message.removeFromTop(32);g.setColour(PulseTheme::cyan.withAlpha(.15f));g.fillRoundedRectangle(banner.toFloat(),3);g.setColour(PulseTheme::cyan);g.setFont(11.f);g.drawFittedText("Built-in synths render timeline MIDI. VSTi bounce runs in an isolated helper.",banner.reduced(7,0),juce::Justification::centredLeft,2);
  auto control=controlRect.reduced(12);control.removeFromTop(45);g.setColour(PulseTheme::muted);g.setFont(11.f);
  for(auto label:{"MIDI input","Grid","Instrument output"}){g.drawText(label,control.removeFromTop(25),juce::Justification::centredLeft);control.removeFromTop(31);}
  auto area=rollRect.reduced(12);area.removeFromTop(43);area.removeFromBottom(36);
  g.setColour(PulseTheme::bgPrimary);g.fillRect(area);
  g.setColour(PulseTheme::border.withAlpha(.65f));
  for(int i=0;i<=12;++i){float y=(float)area.getY()+area.getHeight()*i/12.f;g.drawHorizontalLine((int)y,(float)area.getX(),(float)area.getRight());}
  for(int i=0;i<=16;++i){float x=(float)area.getX()+area.getWidth()*i/16.f;g.drawVerticalLine((int)x,(float)area.getY(),(float)area.getBottom());}
  if(notes.empty()){
   g.setColour(PulseTheme::muted);g.setFont(13.f);g.drawFittedText("No MIDI notes yet - use Open MIDI / Automation to create a part.",area.reduced(15),juce::Justification::centred,2);
  }else{
   const float bar=area.getHeight()/12.f;
   for(const auto& n:notes){float x=area.getX()+area.getWidth()*n.start/span,w=std::max(3.f,area.getWidth()*n.length/span);int folded=(n.pitch-48)%12;if(folded<0)folded+=12;float y=area.getBottom()-(folded+1)*bar;
    g.setColour(PulseTheme::cyan);g.fillRoundedRectangle(x,y+2,std::min(w,(float)area.getRight()-x),std::max(2.f,bar-4),2);
   }
  }
 }
 void resized()override{
  auto r=getLocalBounds().reduced(4);auto top=r.removeFromTop(std::min(285,std::max(200,r.getHeight()*46/100)));auto left=top.removeFromLeft(top.getWidth()*51/100);libraryRect=left.reduced(2);controlRect=top.reduced(2);rollRect=r.reduced(2);
  auto rows=libraryRect.reduced(12);rows.removeFromTop(45+26);
  for(auto& button:select){auto line=rows.removeFromTop(37);button.setBounds(line.removeFromRight(86).reduced(3,5));}
  auto controls=controlRect.reduced(12);controls.removeFromTop(45);for(auto* field:{&midiInput,&grid,&voice}){controls.removeFromTop(25);field->setBounds(controls.removeFromTop(29));controls.removeFromTop(2);}edit.setBounds(controls.removeFromTop(28));
  auto bottom=rollRect.reduced(12).removeFromBottom(31);import.setBounds(bottom.removeFromLeft(std::min(190,bottom.getWidth())));status.setBounds(bottom.reduced(8,0));
 }
};
