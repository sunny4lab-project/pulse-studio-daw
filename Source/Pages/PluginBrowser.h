#pragma once
#include "../PluginSafety.h"
#include "../UI/EmptyState.h"
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
#include "../PluginScanHelper.h"
#include <vector>
// The UI polls child processes; third-party plugin discovery never executes in the host.
class PluginBrowser final : public juce::Component, private juce::ListBoxModel, private juce::Timer {
 Engine& e;
 juce::KnownPluginList known;
 juce::Array<juce::PluginDescription> filtered;
 juce::StringArray favorites,failures;
 juce::Label heading,status,columns;
 juce::TextEditor search;
 juce::ComboBox manufacturer,category;
 juce::ListBox list{"Installed effects",this};
 EmptyState emptyList;
 void updateEmpty(){
  bool any=false;for(auto& p:known.getTypes())if(p.isInstrument==instruments){any=true;break;}
  const juce::String kind=instruments?"instruments":"effects";
  if(scanning)emptyList.set("Scanning plugins...","Plugins appear here as the scan finds them.");
  else if(!any)emptyList.set("No plugins scanned yet","Scan your installed "+kind+" to build the library. Each plugin is checked in a separate helper, so a faulty one can't crash the app.","Scan installed");
  else emptyList.set("No matches","Nothing matches the current search or filters.","Clear filters");
  emptyList.setVisible(filtered.isEmpty());emptyList.setBounds(list.getBounds().withTrimmedTop(4));emptyList.toFront(false);
 }
 juce::TextButton scan{"Scan installed"},file{"Scan file"},cancel{"Stop scan"},load{"Load selected"},favorite{"Favorite"},onlyFavorites{"Favorites only"},clearBlacklist{"Retry skipped"};
 std::unique_ptr<juce::FileChooser> chooser;
 struct Candidate{juce::String format,path;};
 std::vector<Candidate> queue;size_t nextCandidate=0;
 std::unique_ptr<juce::ChildProcess> child;juce::File requestDir;
 juce::String currentPath,progressText;double startedAt=0;int shownSeconds=-1;bool discovering=false,scanning=false,instruments=false;
 inline static PluginBrowser* scanOwner=nullptr;
 // A shell bundle can hold hundreds of plugins: on the show PC WaveShell1-VST3 16.7 lists 716 and its helper takes
 // about 253 s (PH11-01), so 90 s timed it out and skipped every plugin in it. A hung helper is still ended at the
 // limit, and Stop scan ends it at once.
 static constexpr double scanTimeoutMs=600000,discoveryTimeoutMs=120000;double scanTimeout=scanTimeoutMs;
 std::function<void(const juce::PluginDescription&)> onLoad;
 static juce::File directory(){return testDirectory!=juce::File{}?testDirectory:Engine::deviceSettingsFile().getParentDirectory();}
 static juce::File cache(){return directory().getChildFile("plugin-library.xml");}
 static juce::File pedal(){return directory().getChildFile("plugin-scan-pending.txt");}
 void persist(){
  if(!directory().createDirectory().wasOk())return;
  juce::XmlElement root("PulsePluginLibrary");root.addChildElement(known.createXml().release());
  for(auto& f:favorites)root.createNewChildElement("Favorite")->setAttribute("id",f);
  juce::TemporaryFile temp(cache());if(root.writeTo(temp.getFile()))temp.overwriteTargetFileWithTemporary();
 }
 void restore(){
  if(cache().existsAsFile()&&cache().getSize()<32*1024*1024)if(auto xml=juce::XmlDocument::parse(cache())){
   if(auto* x=xml->getChildByName("KNOWNPLUGINS"))known.recreateFromXml(*x);
   for(auto* x:xml->getChildWithTagNameIterator("Favorite"))favorites.addIfNotAlreadyThere(x->getStringAttribute("id"));
  }
  if(scanOwner==nullptr){juce::PluginDirectoryScanner::applyBlacklistingsFromDeadMansPedal(known,pedal());persist();pedal().deleteFile();}
 }
 // PH12: plugins report categories like "Fx|Dynamics"; show them as "Fx / Dynamics". When two library rows would
 // look identical (e.g. the same Waves plugin from WaveShell 11.0 and 16.7), the format column names the bundle.
 juce::StringArray ambiguous;
 static juce::String categoryText(const juce::PluginDescription& p){return p.category.replace("|"," / ").trim();}
 static juce::String rowKey(const juce::PluginDescription& p){return p.name+"\n"+p.manufacturerName+"\n"+p.pluginFormatName+"\n"+p.category;}
 juce::String formatText(const juce::PluginDescription& p)const{
  if(!ambiguous.contains(rowKey(p)))return p.pluginFormatName;
  auto bundle=p.fileOrIdentifier.upToFirstOccurrenceOf(".vst3",false,true).fromLastOccurrenceOf("/",false,false).fromLastOccurrenceOf("\\",false,false);
  return p.pluginFormatName+" | "+(bundle.isNotEmpty()?bundle:p.fileOrIdentifier);}
 juce::String getTooltipForRow(int row)override{if(!juce::isPositiveAndBelow(row,filtered.size()))return {};auto& p=filtered.getReference(row);const auto prep=e.pluginPreparation();return p.name+" | "+p.manufacturerName+" | "+p.pluginFormatName+" "+p.version+"\n"+p.fileOrIdentifier+(p.isInstrument?juce::String():"\n"+e.latencyCache.describe(p,prep.sampleRate,prep.blockSize));}   /* P3A-11 */
 static void populate(juce::ComboBox& box,juce::StringArray values,const juce::String& all){
  auto current=box.getText();values.removeEmptyStrings();values.removeDuplicates(true);values.sort(true);
  box.clear(juce::dontSendNotification);box.addItem(all,1);for(int i=0;i<values.size();++i)box.addItem(values[i],i+2);
  int idx=values.indexOf(current);box.setSelectedId(idx>=0?idx+2:1,juce::dontSendNotification);
 }
 void updateList(bool updateFilters=false){
  if(updateFilters){juce::StringArray makers,cats;for(auto& p:known.getTypes())if(p.isInstrument==instruments){makers.add(p.manufacturerName);cats.add(categoryText(p));}populate(manufacturer,makers,"All manufacturers");populate(category,cats,"All categories");}
  filtered.clear();auto term=search.getText().trim();
  auto types=known.getTypes();if(instruments)types.addArray(pulse::native::descriptions());   // Phase 9: built-in instruments are always listed
  for(auto& p:types){
   if(p.isInstrument!=instruments)continue;
   if(manufacturer.getSelectedId()>1&&p.manufacturerName!=manufacturer.getText())continue;
   if(category.getSelectedId()>1&&categoryText(p)!=category.getText())continue;
   if(onlyFavorites.getToggleState()&&!favorites.contains(p.createIdentifierString()))continue;
   if(term.isNotEmpty()&&!(p.name+" "+p.manufacturerName+" "+p.category+" "+p.pluginFormatName).containsIgnoreCase(term))continue;
   filtered.add(p);
  }
  struct Compare{int compareElements(const juce::PluginDescription& a,const juce::PluginDescription& b)const{return (a.manufacturerName+" "+a.name).compareNatural(b.manufacturerName+" "+b.name);}} compare;
  filtered.sort(compare);
  {juce::StringArray seen;ambiguous.clear();for(auto& p:filtered){const auto k=rowKey(p);if(seen.contains(k))ambiguous.addIfNotAlreadyThere(k);else seen.add(k);}}
  list.updateContent();list.repaint();updateButtons();updateEmpty();
 }
 void updateButtons(){bool idle=!scanning&&scanOwner==nullptr&&e.canEditInserts(),selected=juce::isPositiveAndBelow(list.getSelectedRow(),filtered.size());scan.setEnabled(idle);file.setEnabled(idle);clearBlacklist.setEnabled(idle);cancel.setEnabled(scanning);load.setEnabled(idle&&selected);favorite.setEnabled(selected);}
 int getNumRows() override{return filtered.size();}
 void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selected)override{
  if(!juce::isPositiveAndBelow(row,filtered.size()))return;auto& p=filtered.getReference(row);
  g.fillAll(selected?PulseTheme::active:PulseTheme::panel);auto a=juce::Rectangle<int>(8,1,std::max(0,w-16),h-2);int width=a.getWidth();
  g.setColour(PulseTheme::text);g.setFont(12.f);
  g.drawFittedText((favorites.contains(p.createIdentifierString())?juce::String("* "):juce::String())+p.name,a.removeFromLeft(width*29/100).reduced(2,0),juce::Justification::centredLeft,1);
  g.drawFittedText(p.manufacturerName,a.removeFromLeft(width*23/100).reduced(2,0),juce::Justification::centredLeft,1);
  g.drawFittedText(formatText(p),a.removeFromLeft(width*19/100).reduced(2,0),juce::Justification::centredLeft,1);
  g.drawFittedText(categoryText(p),a.reduced(2,0),juce::Justification::centredLeft,1);
  g.setColour(PulseTheme::border.withAlpha(.55f));g.drawHorizontalLine(h-1,0,(float)w);
 }
 void selectedRowsChanged(int)override{updateButtons();}
 void listBoxItemDoubleClicked(int row,const juce::MouseEvent&)override{if(row>=0)loadSelected();}
 void loadSelected(){
  int row=list.getSelectedRow();if(scanning||scanOwner!=nullptr||!e.canEditInserts()||!juce::isPositiveAndBelow(row,filtered.size()))return;
  auto description=filtered[row];if(onLoad)onLoad(description);
 }
 bool launch(const juce::String& action,const Candidate& item){
  using namespace juce;
  requestDir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-plugin-scan","");
  if(!requestDir.createDirectory().wasOk())return false;
  auto request=requestDir.getChildFile("request.xml");XmlElement xml("PluginScan");
  xml.setAttribute("action",action);xml.setAttribute("format",item.format);xml.setAttribute("path",item.path);
  if(!xml.writeTo(request))return false;
  child=std::make_unique<ChildProcess>();
  if(!child->start(StringArray{File::getSpecialLocation(File::currentExecutableFile).getFullPathName(),"--scan-plugin-helper",request.getFullPathName()},0)){child.reset();return false;}
  startedAt=Time::getMillisecondCounterHiRes();return true;
 }
 void cleanupChild(){if(child&&child->isRunning())child->kill();child.reset();if(requestDir!=juce::File{})requestDir.deleteRecursively();requestDir=juce::File{};}
 void markFailed(const juce::String& reason){
  if(currentPath.isNotEmpty()){known.addToBlacklist(currentPath);failures.add(currentPath+" | "+reason);persist();pedal().deleteFile();}
  else failures.add("Discovery | "+reason);
 }
 static juce::String clock(int secs){return juce::String(secs/60)+":"+juce::String(secs%60).paddedLeft('0',2);}
 void finish(bool cancelled=false,bool byOperator=false){
  // PH12: Stop scan while a bundle helper is running skips that bundle, so a genuinely hung plugin is not scanned
  // (and waited on for up to 10 minutes) again by the next scan. Retry skipped brings it back.
  juce::String stoppedPath;
  if(byOperator&&!discovering&&child!=nullptr&&child->isRunning()&&currentPath.isNotEmpty()){
   stoppedPath=currentPath;markFailed("Stopped by operator after "+clock((int)((juce::Time::getMillisecondCounterHiRes()-startedAt)/1000.0))+"; use Retry skipped to scan it again");
  }
  stopTimer();cleanupChild();if(scanOwner==this){pedal().deleteFile();scanOwner=nullptr;}currentPath.clear();scanning=false;discovering=false;known.scanFinished();persist();updateList(true);
  if(!failures.isEmpty())directory().getChildFile("plugin-scan-failures.txt").appendText(failures.joinIntoString("\n")+"\n");
  status.setText((cancelled?juce::String("Stopped")+(stoppedPath.isNotEmpty()?" and skipped "+juce::File::createFileWithoutCheckingPath(stoppedPath).getFileName()+" (Retry skipped scans it again)":juce::String())+". ":juce::String("Finished. "))+juce::String(known.getNumTypes())+" discovered | "+juce::String(known.getBlacklistedFiles().size())+" skipped | "+juce::String(failures.size())+" failures. See plugin-scan-failures.txt.",juce::dontSendNotification);
 }
 void beginNext(){
  int budget=16;while(nextCandidate<queue.size()&&budget-->0){
   auto item=queue[nextCandidate++];if(known.getBlacklistedFiles().contains(item.path))continue;
   // Existing VST3 entries with the same filesystem timestamp need no rescan.
   bool cached=false,changed=false;
   if(item.format=="VST3"&&juce::File::isAbsolutePath(item.path)){
    juce::File f(item.path);if(f.exists())for(auto& d:known.getTypes())if(d.fileOrIdentifier==item.path&&d.pluginFormatName==item.format){cached=true;if(d.lastFileModTime!=f.getLastModificationTime())changed=true;}
   }
   if(cached&&!changed)continue;
   currentPath=item.path;progressText="Scanning "+juce::String((int)nextCandidate)+"/"+juce::String((int)queue.size())+" | "+item.path;shownSeconds=-1;status.setText(progressText,juce::dontSendNotification);
   if(!pedal().replaceWithText(currentPath+"\n")){failures.add("Cannot write scan recovery marker.");finish();return;}
   if(launch("scan",item))return;
   failures.add("Could not launch scan helper: "+currentPath);finish();return;
  }if(nextCandidate>=queue.size())finish();
 }
 void timerCallback() override{
  using namespace juce;
  if(!scanning){stopTimer();return;}if(!e.canEditInserts()){finish(true);return;}
  if(!child){beginNext();return;}
  if(child->isRunning()){
   // PH12: with the 10-minute bundle limit (PH11-01) the operator must see that the helper is still working and how
   // to get past a hung plugin, so the status shows elapsed time, the limit and what Stop scan does.
   if(!discovering){const int secs=(int)((Time::getMillisecondCounterHiRes()-startedAt)/1000.0);
    if(secs!=shownSeconds){shownSeconds=secs;status.setText(progressText+" | "+clock(secs)+" of "+clock((int)(scanTimeout/1000.0))+(secs>=10?" | Stop scan skips this plugin":""),dontSendNotification);}}
   if(Time::getMillisecondCounterHiRes()-startedAt>(discovering?discoveryTimeoutMs:scanTimeout)){
    cleanupChild();markFailed("Timed out");if(discovering){finish();return;}currentPath.clear();updateList(true);
   }return;
  }
  auto code=child->getExitCode();auto resultFile=requestDir.getChildFile("result.xml");
  auto xml=(code==0&&resultFile.existsAsFile()&&resultFile.getSize()<=32*1024*1024)?XmlDocument::parse(resultFile):nullptr;
  bool ok=xml&&xml->hasTagName("PluginScanResult");
  if(discovering){
   if(ok){for(auto* x:xml->getChildWithTagNameIterator("Candidate")){Candidate item{x->getStringAttribute("format"),x->getStringAttribute("path")};if(item.path.isNotEmpty()&&queue.size()<20000)queue.push_back(item);}}
   cleanupChild();discovering=false;if(!ok){markFailed("Discovery helper failed");finish();return;}
   status.setText("Found "+String((int)queue.size())+" candidates. Scanning individually...",dontSendNotification);return;
  }
  Array<PluginDescription> found;
  if(ok){for(auto* x:xml->getChildWithTagNameIterator("PLUGIN")){PluginDescription d;if(d.loadFromXml(*x))found.add(d);}}
  cleanupChild();
  if(!ok||found.isEmpty())markFailed("Plugin failed, crashed, or returned no supported types");
  else{
   for(auto& d:known.getTypes())if(d.fileOrIdentifier==currentPath)known.removeType(d);
   for(auto& d:found)known.addType(d);
   persist();pedal().deleteFile();
  }
  currentPath.clear();updateList(true);
 }
 bool beginScan(){
  if(scanning||scanOwner!=nullptr||!e.canEditInserts())return false;
  if(!directory().createDirectory().wasOk())return false;
  scanOwner=this;scanning=true;discovering=false;nextCandidate=0;queue.clear();failures.clear();currentPath.clear();updateButtons();updateEmpty();startTimer(100);return true;
 }
 void startDefaultScan(){
  if(!beginScan())return;discovering=true;status.setText("Finding installed plugins in isolated helper...",juce::dontSendNotification);
  if(!launch("discover",{})){markFailed("Could not start discovery helper");finish();}
 }
 void chooseFile(){
  if(scanning||scanOwner!=nullptr||!e.canEditInserts())return;
  chooser=std::make_unique<juce::FileChooser>("Scan VST3 or Audio Unit bundle",juce::File{},"*.vst3;*.component");
  juce::Component::SafePointer<PluginBrowser> safe(this);
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::canSelectDirectories,[safe](const juce::FileChooser& f){
   if(!safe||f.getResult()==juce::File{}||!safe->beginScan())return;
   auto path=f.getResult().getFullPathName();safe->known.removeFromBlacklist(path);safe->queue.push_back({"",path});
  });
 }

public:
 PluginBrowser(Engine& engine,std::function<void(const juce::PluginDescription&)> callback,bool showInstruments=false):e(engine),instruments(showInstruments),onLoad(std::move(callback)){
  for(auto* c:std::array<juce::Component*,14>{&heading,&status,&search,&manufacturer,&category,&list,&scan,&file,&cancel,&load,&favorite,&onlyFavorites,&clearBlacklist,&columns})addAndMakeVisible(c);
  heading.setText(instruments?"Instrument library":"Plugin library",juce::dontSendNotification);PulseTheme::style(heading,14,true);columns.setInterceptsMouseClicks(false,false);PulseTheme::style(status,11,false,PulseTheme::muted);
  search.setTextToShowWhenEmpty("Search plugin, manufacturer, category...",PulseTheme::muted);search.onTextChange=[this]{updateList();};
  manufacturer.onChange=[this]{updateList();};category.onChange=[this]{updateList();};
  list.setRowHeight(29);scan.setColour(juce::TextButton::buttonColourId,PulseTheme::active);list.setMultipleSelectionEnabled(false);list.setColour(juce::ListBox::backgroundColourId,PulseTheme::panel);
  scan.onClick=[this]{startDefaultScan();};file.onClick=[this]{chooseFile();};cancel.onClick=[this]{finish(true,true);};load.onClick=[this]{loadSelected();};
  favorite.onClick=[this]{int row=list.getSelectedRow();if(!juce::isPositiveAndBelow(row,filtered.size()))return;auto id=filtered[row].createIdentifierString();if(favorites.contains(id))favorites.removeString(id);else favorites.add(id);persist();updateList();};
  onlyFavorites.setClickingTogglesState(true);onlyFavorites.onClick=[this]{updateList();};
  clearBlacklist.onClick=[this]{if(scanning||scanOwner!=nullptr||!e.canEditInserts())return;known.clearBlacklistedFiles();pulse::pluginsafety::clearQuarantine();pedal().deleteFile();persist();startDefaultScan();};clearBlacklist.setTooltip("Allow plugins that were skipped after a failed scan or a crash while loading, and scan again");
  restore();updateList(true);status.setText(juce::String(known.getNumTypes())+" cached plugins. Scan installed effects or a specific bundle. Double-click to load.",juce::dontSendNotification);addChildComponent(emptyList);emptyList.onAction=[this]{bool any=false;for(auto& p:known.getTypes())if(p.isInstrument==instruments){any=true;break;}if(!any){if(scan.onClick&&scan.isEnabled())scan.onClick();}else{search.clear();manufacturer.setSelectedId(1,juce::dontSendNotification);category.setSelectedId(1,juce::dontSendNotification);onlyFavorites.setToggleState(false,juce::dontSendNotification);updateList();}};setSize(740,520);
 }
 inline static juce::File testDirectory;   // tests only: keeps the user's library untouched
 void refreshAvailability(){updateButtons();}
 // Test hooks: scan these files (no discovery) with a short per-plugin timeout, and drive the
 // scan state machine without the message-loop timer.
 bool scanFilesForTest(const juce::StringArray& paths,double timeoutMs){if(!beginScan())return false;stopTimer();scanTimeout=timeoutMs;for(auto& p:paths){known.removeFromBlacklist(p);queue.push_back({"",p});}return true;}
 void pumpForTest(){timerCallback();}
 bool scanningForTest()const{return scanning;}
 bool childRunningForTest()const{return child!=nullptr&&child->isRunning();}
 juce::File requestDirForTest()const{return requestDir;}
 const juce::KnownPluginList& libraryForTest()const{return known;}
 const juce::StringArray& failuresForTest()const{return failures;}
 juce::String formatTextForTest(const juce::PluginDescription& p)const{return formatText(p);}
 void addTypesForTest(const juce::Array<juce::PluginDescription>& types){for(auto& d:types)known.addType(d);updateList(true);}
 int rowsForTest()const{return filtered.size();}
 juce::StringArray categoriesForTest()const{juce::StringArray c;for(int i=0;i<category.getNumItems();++i)c.add(category.getItemText(i));return c;}
 void cancelForTest(){finish(true,true);}
 void shutdownForTest(){shutdown();}
 static juce::File pendingMarkerForTest(){return pedal();}
 void focusLibrary(){search.grabKeyboardFocus();}
 void reloadLibrary(){if(!scanning&&scanOwner==nullptr){favorites.clear();restore();updateList(true);}}
 void shutdown(){if(scanning)finish(true);else stopTimer();}
 ~PluginBrowser()override{shutdown();list.setModel(nullptr);}
 void paint(juce::Graphics& g)override{
  g.setColour(PulseTheme::panel);g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),5,1);g.drawHorizontalLine(34,0,(float)getWidth());
  auto a=columns.getBounds().reduced(8,0);int w=a.getWidth();g.setColour(PulseTheme::header);g.fillRect(columns.getBounds());g.setColour(PulseTheme::muted);g.setFont(11.f);
  g.drawText("Plugin",a.removeFromLeft(w*29/100).reduced(2,0),juce::Justification::centredLeft);g.drawText("Vendor",a.removeFromLeft(w*23/100).reduced(2,0),juce::Justification::centredLeft);g.drawText("Format",a.removeFromLeft(w*19/100).reduced(2,0),juce::Justification::centredLeft);g.drawText("Category",a.reduced(2,0),juce::Justification::centredLeft);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(8);heading.setBounds(r.removeFromTop(26));r.removeFromTop(6);auto row=r.removeFromTop(30);int n=4;for(auto* b:{&scan,&file,&cancel,&clearBlacklist})b->setBounds(row.removeFromLeft(std::min(96,row.getWidth()/n--)).reduced(2));
  search.setBounds(r.removeFromTop(31).reduced(2));row=r.removeFromTop(27);manufacturer.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));category.setBounds(row.reduced(2));r.removeFromTop(4);
  status.setBounds(r.removeFromBottom(36));row=r.removeFromBottom(28);n=3;for(auto* b:{&onlyFavorites,&favorite,&load})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));columns.setBounds(r.removeFromTop(27));list.setBounds(r);updateEmpty();repaint();
 }
};
