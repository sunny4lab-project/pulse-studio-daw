#pragma once
#include "../PluginSafety.h"
#include "../UI/EmptyState.h"
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
#include "../PluginScanHelper.h"
#include <vector>
#include <map>
#include <set>
// The UI polls child processes; third-party plugin discovery never executes in the host.
class PluginBrowser final : public juce::Component, private juce::ListBoxModel, private juce::Timer {
 Engine& e;
 juce::KnownPluginList known;
 juce::Array<juce::PluginDescription> filtered;
 // Approved list: list rows map to filtered items; -1 / -2 are the "Native Stock Plugins" / "Third-Party Plugins"
 // section rows. Outside the approved style the mapping is the identity.
 std::vector<int> rowMap;int stockShown=0,thirdShown=0;
 int itemAt(int row)const{if(!approved)return juce::isPositiveAndBelow(row,filtered.size())?row:-1;return juce::isPositiveAndBelow(row,(int)rowMap.size())?rowMap[(size_t)row]:-1;}
 int listRowOf(int item)const{if(!approved)return item;for(size_t i=0;i<rowMap.size();++i)if(rowMap[i]==item)return (int)i;return -1;}
 int selectedItem()const{return itemAt(list.getSelectedRow());}
 static bool isStock(const juce::PluginDescription& p){return p.pluginFormatName==pulse::native::formatName;}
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
 juce::String getTooltipForRow(int listRow)override{const int row=itemAt(listRow);if(row<0)return {};auto& p=filtered.getReference(row);const auto prep=e.pluginPreparation();return p.name+" | "+p.manufacturerName+" | "+p.pluginFormatName+" "+p.version+"\n"+p.fileOrIdentifier+(p.isInstrument?juce::String():"\n"+e.latencyCache.describe(p,prep.sampleRate,prep.blockSize));}   /* P3A-11 */
 static void populate(juce::ComboBox& box,juce::StringArray values,const juce::String& all){
  auto current=box.getText();values.removeEmptyStrings();values.removeDuplicates(true);values.sort(true);
  box.clear(juce::dontSendNotification);box.addItem(all,1);for(int i=0;i<values.size();++i)box.addItem(values[i],i+2);
  int idx=values.indexOf(current);box.setSelectedId(idx>=0?idx+2:1,juce::dontSendNotification);
 }
 void updateList(bool updateFilters=false){
  if(updateFilters){juce::StringArray makers,cats;for(auto& p:known.getTypes())if(p.isInstrument==instruments){makers.add(p.manufacturerName);cats.add(categoryText(p));}populate(manufacturer,makers,"All manufacturers");populate(category,cats,"All categories");}
  filtered.clear();auto term=search.getText().trim();
  auto types=known.getTypes();if(instruments||approved)types.addArray(pulse::native::descriptions());   // Phase 9: built-in instruments are always listed
  for(auto& p:types){
   if(approved?!passesNav(p):p.isInstrument!=instruments)continue;
   if(manufacturer.getSelectedId()>1&&p.manufacturerName!=manufacturer.getText())continue;
   if(category.getSelectedId()>1&&categoryText(p)!=category.getText())continue;
   if(onlyFavorites.getToggleState()&&!favorites.contains(p.createIdentifierString()))continue;
   if(term.isNotEmpty()&&!(p.name+" "+p.manufacturerName+" "+p.category+" "+p.pluginFormatName).containsIgnoreCase(term))continue;
   filtered.add(p);
  }
  struct Compare{int compareElements(const juce::PluginDescription& a,const juce::PluginDescription& b)const{return (a.manufacturerName+" "+a.name).compareNatural(b.manufacturerName+" "+b.name);}} compare;
  if(approved){const int col=sortColumn;const bool up=sortUp;auto key=[col](const juce::PluginDescription& d){return col==1?d.pluginFormatName+" "+d.name:col==2?vendorOf(d)+" "+d.name:col==3?typeOf(d)+" "+d.name:d.name+" "+vendorOf(d);};
   std::stable_sort(filtered.begin(),filtered.end(),[&](const juce::PluginDescription& a,const juce::PluginDescription& b){const int c=key(a).compareNatural(key(b));return up?c<0:c>0;});
   std::stable_partition(filtered.begin(),filtered.end(),[](const juce::PluginDescription& d){return isStock(d);});   // Native Stock first, then Third-Party
   rowMap.clear();stockShown=thirdShown=0;for(auto& d:filtered)(isStock(d)?stockShown:thirdShown)++;
   if(stockShown>0){rowMap.push_back(-1);for(int i=0;i<stockShown;++i)rowMap.push_back(i);}
   if(thirdShown>0){rowMap.push_back(-2);for(int i=stockShown;i<filtered.size();++i)rowMap.push_back(i);}}
  else filtered.sort(compare);
  {juce::StringArray seen;ambiguous.clear();for(auto& p:filtered){const auto k=rowKey(p);if(seen.contains(k))ambiguous.addIfNotAlreadyThere(k);else seen.add(k);}}
  list.updateContent();list.repaint();updateButtons();updateEmpty();
  if(approved){if(updateFilters)nav.rebuild();else nav.repaint();if(onSummaryChanged)onSummaryChanged();}
 }
 void updateButtons(){bool idle=!scanning&&scanOwner==nullptr&&e.canEditInserts(),selected=selectedItem()>=0;scan.setEnabled(idle);file.setEnabled(idle);clearBlacklist.setEnabled(idle);cancel.setEnabled(scanning);load.setEnabled(idle&&selected);favorite.setEnabled(selected);scanMenu.repaint();}
 int getNumRows() override{return approved?(int)rowMap.size():filtered.size();}
 void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selected)override{
  if(approved){paintApprovedRow(row,g,w,h,selected);return;}if(!juce::isPositiveAndBelow(row,filtered.size()))return;auto& p=filtered.getReference(row);
  g.fillAll(selected?PulseTheme::active:PulseTheme::panel);auto a=juce::Rectangle<int>(8,1,std::max(0,w-16),h-2);int width=a.getWidth();
  g.setColour(PulseTheme::text);g.setFont(12.f);
  g.drawFittedText((favorites.contains(p.createIdentifierString())?juce::String("* "):juce::String())+p.name,a.removeFromLeft(width*29/100).reduced(2,0),juce::Justification::centredLeft,1);
  g.drawFittedText(p.manufacturerName,a.removeFromLeft(width*23/100).reduced(2,0),juce::Justification::centredLeft,1);
  g.drawFittedText(formatText(p),a.removeFromLeft(width*19/100).reduced(2,0),juce::Justification::centredLeft,1);
  g.drawFittedText(categoryText(p),a.reduced(2,0),juce::Justification::centredLeft,1);
  g.setColour(PulseTheme::border.withAlpha(.55f));g.drawHorizontalLine(h-1,0,(float)w);
 }
 void selectedRowsChanged(int r)override{if(approved&&r>=0&&itemAt(r)<0){list.deselectAllRows();return;}updateButtons();}
 void listBoxItemDoubleClicked(int row,const juce::MouseEvent&)override{if(itemAt(row)>=0)loadSelected();}
 void loadSelected(){
  int row=selectedItem();if(scanning||scanOwner!=nullptr||!e.canEditInserts()||!juce::isPositiveAndBelow(row,filtered.size()))return;
  auto description=filtered[row];if(approved&&description.isInstrument&&!instruments){notice=description.name+" is an instrument: load it on an instrument channel (Instruments workspace), not in an effect slot.";if(onSummaryChanged)onSummaryChanged();return;}notice.clear();if(onLoad)onLoad(description);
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
    if(secs!=shownSeconds){shownSeconds=secs;status.setText(progressText+" | "+clock(secs)+" of "+clock((int)(scanTimeout/1000.0))+(secs>=10?" | Stop scan skips this plugin":""),dontSendNotification);if(approved&&onSummaryChanged)onSummaryChanged();}}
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
 // ---------------- Approved UI (design/approved-ui/plugin-manager.png) ----------------
 // Left: plug-in search, All / Effects / Instruments / Favorites, the automatically generated "Plugins" group (types of
 // every detected plug-in) and one group per detected manufacturer. Middle: search, Scan menu, sortable table with
 // favourite stars, format, vendor, type and status. Only detected plug-ins and formats this build hosts are listed.
public:
 bool approved=false;std::function<void()> onSummaryChanged;
 void setApproved(bool a){if(approved==a)return;approved=a;for(auto* c:std::array<juce::Component*,10>{&heading,&manufacturer,&category,&scan,&file,&cancel,&load,&favorite,&onlyFavorites,&clearBlacklist})c->setVisible(!a);columns.setVisible(!a);
  for(auto* c:std::array<juce::Component*,4>{&navView,&navSearch,&scanMenu,&header})c->setVisible(a);status.setVisible(!a);list.setRowHeight(a?44:29);search.setTextToShowWhenEmpty(a?"Search installed plugins...":"Search plugin, manufacturer, category...",PulseTheme::muted);
  if(a){search.getProperties().set("pulseApprovedSearch",true);search.setIndents(40,0);search.applyFontToAllText(PulseTheme::font(19.5f));search.setFont(PulseTheme::font(19.5f));search.setJustification(juce::Justification::centredLeft);}
  else{search.getProperties().remove("pulseApprovedSearch");search.setIndents(4,4);search.setJustification(juce::Justification::topLeft);}
  list.setColour(juce::ListBox::backgroundColourId,a?juce::Colours::transparentBlack:PulseTheme::panel);
  updateList(true);resized();repaint();}
 juce::String summaryLeft()const{if(scanning)return status.getText();const auto f=cache();return "Stock: "+juce::String(pulse::native::descriptions().size())+" built-in  |  Third-party: "+juce::String(known.getNumTypes())+" installed"+(f.existsAsFile()?"  |  Last scan: "+f.getLastModificationTime().formatted("%d %b %Y %H:%M"):juce::String("  |  Not scanned yet"));}
 juce::String summaryRight()const{std::map<juce::String,int> n;n["VST3"]=0;
  #if JUCE_PLUGINHOST_AU
  n["AU"]=0;
  #endif
  for(auto& p:known.getTypes())++n[p.pluginFormatName];juce::StringArray s;for(auto& [k,v]:n)s.add(k+": "+juce::String(v));return s.joinIntoString("  |  ");}
 bool scanningNow()const{return scanning;}
 int navRowsForTest()const{return (int)nav.rows.size();}
 juce::String navLabelForTest(int i)const{return juce::isPositiveAndBelow(i,(int)nav.rows.size())?nav.rows[(size_t)i].label:juce::String();}
 bool selectNavForTest(int i){if(!juce::isPositiveAndBelow(i,(int)nav.rows.size()))return false;nav.activate(i);return true;}
 int navIndexForTest(const juce::String& label,int from=0)const{for(int i=from;i<(int)nav.rows.size();++i)if(nav.rows[(size_t)i].label==label)return i;return -1;}
 int navCountForTest(int i)const{return juce::isPositiveAndBelow(i,(int)nav.rows.size())?nav.rows[(size_t)i].count:-1;}
 bool navExpandedForTest(int i)const{return juce::isPositiveAndBelow(i,(int)nav.rows.size())&&nav.rows[(size_t)i].expanded;}
 void toggleNavForTest(int i){nav.activate(i,true);}
 bool toggleFavoriteForTest(int row){if(!juce::isPositiveAndBelow(row,filtered.size()))return false;toggleFavorite(row);return true;}
 bool isFavoriteForTest(int row)const{return juce::isPositiveAndBelow(row,filtered.size())&&favorites.contains(filtered.getReference(row).createIdentifierString());}
 juce::String rowNameForTest(int row)const{return juce::isPositiveAndBelow(row,filtered.size())?filtered.getReference(row).name:juce::String();}
 void sortForTest(int column){header.click(column);}
 void loadRowForTest(int row){list.selectRow(listRowOf(row));loadSelected();}
 juce::String listRowTextForTest(int listRow)const{const int i=itemAt(listRow);return i==-1?juce::String("Native Stock Plugins"):i==-2?juce::String("Third-Party Plugins"):i>=0?filtered.getReference(i).name:juce::String();}
 int listRowsForTest()const{return approved?(int)rowMap.size():filtered.size();}
 juce::String noticeForTest()const{return notice;}
 // Capture / tests: a synthetic library in its own folder, so the user's plug-in cache and favourites are untouched.
 void useLibraryForCapture(const juce::File& dir,const juce::Array<juce::PluginDescription>& types,const juce::StringArray& favs){if(scanning)return;testDirectory=dir;dir.createDirectory();known.clear();for(auto& d:types)known.addType(d);favorites=favs;persist();updateList(true);}
 void restoreUserLibrary(){if(scanning)return;testDirectory=juce::File{};known.clear();favorites.clear();restore();updateList(true);}
private:
 juce::String notice;   // e.g. why an instrument cannot go in an effect slot
 int navKind=0,navOrigin=0;juce::String navVendor,navType;int sortColumn=0;bool sortUp=true;   /* navOrigin: 0 all, 1 Native Stock, 2 Third-Party */
 static juce::String typeOf(const juce::PluginDescription& p){if(p.isInstrument)return "Instrument";auto c=p.category.fromFirstOccurrenceOf("|",false,false).trim();if(c.isEmpty())c=p.category.trim();if(c.isEmpty()||c.equalsIgnoreCase("Fx"))c="Effect";return c.replace("|"," / ");}
 static juce::String vendorOf(const juce::PluginDescription& p){return p.manufacturerName.trim().isNotEmpty()?p.manufacturerName.trim():juce::String("Unknown vendor");}
 juce::Array<juce::PluginDescription> universe()const{auto t=known.getTypes();t.addArray(pulse::native::descriptions());return t;}
 bool passesNav(const juce::PluginDescription& p)const{
  if(navKind==1&&p.isInstrument)return false;if(navKind==2&&!p.isInstrument)return false;if(navKind==3&&!favorites.contains(p.createIdentifierString()))return false;
  if(navOrigin==1&&!isStock(p))return false;if(navOrigin==2&&isStock(p))return false;
  if(navVendor.isNotEmpty()&&vendorOf(p)!=navVendor)return false;if(navType.isNotEmpty()&&typeOf(p)!=navType)return false;return true;}
 void toggleFavorite(int row){auto id=filtered[row].createIdentifierString();if(favorites.contains(id))favorites.removeString(id);else favorites.add(id);persist();updateList(true);}
 static juce::Colour typeColour(const juce::String& t){const auto l=t.toLowerCase();
  if(l.contains("eq"))return juce::Colour(0xffa98ae8);if(l.contains("reverb")||l.contains("delay")||l.contains("spatial"))return juce::Colour(0xff4fd0d8);if(l.contains("dynamic")||l.contains("compress"))return juce::Colour(0xfff0b33b);
  if(l.contains("pitch")||l.contains("vocal"))return juce::Colour(0xffa98ae8);if(l.contains("master"))return juce::Colour(0xff8d6ee0);if(l.contains("instrument")||l.contains("synth"))return PulseTheme::icon;return PulseTheme::icon.withAlpha(.85f);}
 static void drawTypeGlyph(juce::Graphics& g,juce::Rectangle<float> r,const juce::String& t){const auto l=t.toLowerCase();g.setColour(typeColour(t));juce::Path p;const juce::PathStrokeType st(1.6f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded);
  if(l.contains("eq")){p.startNewSubPath(r.getX(),r.getBottom()-4.f);p.cubicTo(r.getX()+r.getWidth()*.35f,r.getBottom()-4.f,r.getX()+r.getWidth()*.45f,r.getY()+4.f,r.getCentreX(),r.getY()+5.f);p.cubicTo(r.getRight()-r.getWidth()*.3f,r.getY()+6.f,r.getRight()-6.f,r.getCentreY(),r.getRight(),r.getCentreY()-2.f);g.strokePath(p,st);}
  else if(l.contains("reverb")||l.contains("delay")||l.contains("spatial")){for(int i=1;i<=3;++i){juce::Path a;a.addCentredArc(r.getCentreX(),r.getCentreY(),3.f*i+1.f,3.f*i+1.f,0.f,-1.1f,1.1f,true);g.strokePath(a,st);juce::Path b;b.addCentredArc(r.getCentreX(),r.getCentreY(),3.f*i+1.f,3.f*i+1.f,0.f,2.04f,4.24f,true);g.strokePath(b,st);}}
  else if(l.contains("dynamic")||l.contains("compress")||l.contains("master")){for(int i=0;i<6;++i){const float h=r.getHeight()*(.35f+.11f*(float)((i*37)%6));g.fillRect(r.getX()+2.f+i*(r.getWidth()-4.f)/6.f,r.getBottom()-h,2.4f,h);}}
  else if(l.contains("instrument")||l.contains("synth")){auto k=r.reduced(1.f,3.f);g.drawRoundedRectangle(k,2.f,1.4f);for(int i=1;i<5;++i)g.drawVerticalLine((int)(k.getX()+k.getWidth()*i/5.f),k.getY(),k.getBottom());}
  else{p.startNewSubPath(r.getX(),r.getCentreY());for(int i=0;i<=16;++i){const float x=r.getX()+r.getWidth()*i/16.f;p.lineTo(x,r.getCentreY()+std::sin(i*1.1f)*r.getHeight()*.3f*(i%3?1.f:.4f));}g.strokePath(p,st);}}
 // Figma "06 Plugin Manager": All Plugins and Favorites, then two collapsible origin groups. Native Stock Plugins is the
 // built-in registry (Pulse Native), by Effects / Instruments and processing type; Third-Party Plugins is the scanned
 // registry (every VST3 / AU, including Pulse Audio VST3s installed separately), by Effects / Instruments and by
 // manufacturer and type. Every name and count comes from the detected library.
 struct Nav final:juce::Component{PluginBrowser& o;
  struct Row{juce::String label;int count=0;int kind=-1;juce::String vendor,type;int depth=0;bool group=false,expanded=false;int icon=-1;int origin=0;bool caption=false,sepBefore=false;juce::String key;};
  std::vector<Row> rows;std::set<juce::String> open{"\x01stock","\x01third"};int focus=0;
  explicit Nav(PluginBrowser& x):o(x){setWantsKeyboardFocus(true);setTitle("Plug-in origins, categories and manufacturers");}
  static constexpr int rowH=38,subH=32,capH=30,sepH=18;int heightOf(const Row& r)const{return r.caption?capH:r.depth>0?subH:rowH;}
  void rebuild(){rows.clear();const auto all=o.universe();const auto term=o.navSearch.getText().trim();int fav=0;for(auto& p:all)if(o.favorites.contains(p.createIdentifierString()))++fav;
   auto match=[&](const juce::String& t){return term.isEmpty()||t.containsIgnoreCase(term);};
   {Row r;r.label="All Plugins";r.count=all.size();r.kind=0;rows.push_back(r);}{Row r;r.label="Favorites";r.count=fav;r.kind=3;rows.push_back(r);}
   auto origin=[&](int org,const juce::String& key,const juce::String& label){juce::Array<juce::PluginDescription> in;for(auto& p:all)if(isStock(p)==(org==1))in.add(p);if(in.isEmpty())return;
    int fx=0,inst=0;std::map<juce::String,int> fxTypes,makers;for(auto& p:in){(p.isInstrument?inst:fx)++;if(!p.isInstrument)++fxTypes[typeOf(p)];++makers[vendorOf(p)];}
    const bool ex=open.count(key)>0||term.isNotEmpty();{Row r;r.label=label;r.count=in.size();r.group=true;r.expanded=ex;r.origin=org;r.sepBefore=true;r.key=key;rows.push_back(r);}if(!ex)return;
    auto kindRow=[&](const juce::String& l,int n,int kind){if(n>0&&(match(l)||match(label))){Row r;r.label=l;r.count=n;r.kind=kind;r.depth=1;r.origin=org;rows.push_back(r);}};
    kindRow("Effects",fx,1);kindRow("Instruments",inst,2);
    if(org==1){for(auto& [t,c]:fxTypes)if(match(t)||match(label)){Row r;r.label=t;r.count=c;r.type=t;r.depth=2;r.origin=org;rows.push_back(r);}return;}   // processing categories of stock effects
    std::vector<std::pair<juce::String,int>> ml(makers.begin(),makers.end());std::stable_sort(ml.begin(),ml.end(),[](auto& a,auto& b){return a.second!=b.second?a.second>b.second:a.first.compareNatural(b.first)<0;});
    bool captioned=false;
    for(auto& [m,c]:ml){std::map<juce::String,int> types;for(auto& p:in)if(vendorOf(p)==m)++types[typeOf(p)];std::vector<std::pair<juce::String,int>> shown;for(auto& t:types)if(match(m)||match(t.first)||match(label))shown.push_back(t);if(shown.empty())continue;
     if(!captioned){Row r;r.label="Manufacturers";r.caption=true;r.depth=1;rows.push_back(r);captioned=true;}
     const auto vk="\x02"+m;const bool vex=open.count(vk)>0||term.isNotEmpty();{Row r;r.label=m;r.count=c;r.group=true;r.expanded=vex;r.depth=1;r.vendor=m;r.origin=org;r.key=vk;rows.push_back(r);}
     if(vex)for(auto& [t,n]:shown){Row r;r.label=t;r.count=n;r.vendor=m;r.type=t;r.depth=2;r.origin=org;rows.push_back(r);}}};
   origin(1,"\x01stock","Native Stock Plugins");origin(2,"\x01third","Third-Party Plugins");
   int h=0;for(size_t i=0;i<rows.size();++i)h+=heightOf(rows[i])+(rows[i].sepBefore?sepH:0);h+=18;setSize(std::max(1,getWidth()),h);focus=juce::jlimit(0,std::max(0,(int)rows.size()-1),focus);repaint();}
  bool selectable(const Row& r)const{return !r.caption;}
  bool isActive(const Row& r)const{if(r.caption)return false;if(r.group)return r.depth==0&&o.navOrigin==r.origin&&o.navKind==0&&o.navVendor.isEmpty()&&o.navType.isEmpty();
   return o.navKind==std::max(0,r.kind)&&o.navOrigin==r.origin&&o.navVendor==r.vendor&&o.navType==r.type;}
  juce::Rectangle<int> rowArea(int i)const{int y=0;for(int k=0;k<=i;++k){if(rows[(size_t)k].sepBefore)y+=sepH;if(k<i)y+=heightOf(rows[(size_t)k]);}return {0,y,getWidth(),heightOf(rows[(size_t)i])};}
  void paint(juce::Graphics& g)override{for(int i=0;i<(int)rows.size();++i){const auto& r=rows[(size_t)i];auto a=rowArea(i);
    if(r.sepBefore){g.setColour(PulseTheme::border);g.drawHorizontalLine(a.getY()-sepH/2,4.f,(float)getWidth()-4.f);}
    if(isActive(r)){g.setColour(PulseTheme::selection.brighter(.05f));g.fillRoundedRectangle(a.toFloat().reduced(2.f,2.f),6.f);}
    if(hasKeyboardFocus(false)&&i==focus){g.setColour(PulseTheme::accent);g.drawRoundedRectangle(a.toFloat().reduced(2.f,2.f),6.f,1.2f);}
    auto t=a.reduced(12,0);t.removeFromLeft(r.depth==1?(r.group?18:22):r.depth==2?40:0);
    if(r.caption){g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(15.f,true));g.drawText(r.label,t,juce::Justification::centredLeft,false);continue;}
    if(r.group){auto ch=t.removeFromLeft(14).toFloat().getCentre();const float s=r.depth==0?5.f:3.5f;juce::Path v;if(r.expanded){v.startNewSubPath(ch.x-s,ch.y-s*.5f);v.lineTo(ch.x,ch.y+s*.5f);v.lineTo(ch.x+s,ch.y-s*.5f);}else{v.startNewSubPath(ch.x-s*.5f,ch.y-s);v.lineTo(ch.x+s*.5f,ch.y);v.lineTo(ch.x-s*.5f,ch.y+s);}
     g.setColour(PulseTheme::icon);g.strokePath(v,juce::PathStrokeType(1.6f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));t.removeFromLeft(r.depth==0?10:8);}
    const bool strong=r.depth==0&&r.kind!=3;   /* Figma: Favorites is a plain row */g.setColour(PulseTheme::text.withAlpha(strong?1.f:.86f));g.setFont(PulseTheme::font(strong?19.5f:18.f,strong));auto cnt=t.removeFromRight(48);g.drawFittedText(r.label,t,juce::Justification::centredLeft,1,.85f);
    g.setColour(PulseTheme::text.withAlpha(.75f));g.setFont(PulseTheme::font(17.5f));g.drawText(juce::String(r.count),cnt,juce::Justification::centredRight,false);}}
  void toggle(const Row& r){if(open.count(r.key))open.erase(r.key);else open.insert(r.key);rebuild();}
  void activate(int i,bool chevron=false){if(!juce::isPositiveAndBelow(i,(int)rows.size()))return;focus=i;const auto r=rows[(size_t)i];if(r.caption)return;
   if(r.group){if(chevron||r.depth>0){toggle(r);return;}   // origin heading: choose that origin; the chevron collapses / expands
    if(isActive(r)){toggle(r);return;}if(!r.expanded){open.insert(r.key);}o.navOrigin=r.origin;o.navKind=0;o.navVendor.clear();o.navType.clear();o.updateList();rebuild();return;}
   o.navKind=std::max(0,r.kind);o.navOrigin=r.origin;o.navVendor=r.vendor;o.navType=r.type;o.updateList();repaint();}
  void mouseUp(const juce::MouseEvent& ev)override{for(int i=0;i<(int)rows.size();++i)if(rowArea(i).contains(ev.getPosition())){activate(i,ev.x<40);return;}}
  bool keyPressed(const juce::KeyPress& k)override{if(k==juce::KeyPress::upKey){focus=std::max(0,focus-1);repaint();return true;}if(k==juce::KeyPress::downKey){focus=std::min((int)rows.size()-1,focus+1);repaint();return true;}
   if(k==juce::KeyPress::leftKey||k==juce::KeyPress::rightKey){if(juce::isPositiveAndBelow(focus,(int)rows.size())&&rows[(size_t)focus].group&&rows[(size_t)focus].expanded==(k==juce::KeyPress::leftKey))toggle(rows[(size_t)focus]);return true;}
   if(k==juce::KeyPress::returnKey||k==juce::KeyPress::spaceKey){activate(focus);return true;}return false;}};
 struct Header final:juce::Component{PluginBrowser& o;explicit Header(PluginBrowser& x):o(x){setTitle("Sort plug-ins");}
  std::array<int,5> xs{};void layoutColumns(int w){xs={52,std::max(190,w*39/100),std::max(260,w*51/100),std::max(370,w*72/100),std::max(450,w*86/100)};}
  void paint(juce::Graphics& g)override{layoutColumns(getWidth());const char* n[]={"Name","Format","Vendor","Type","Status"};g.setFont(PulseTheme::font(20.f));
   for(int c=0;c<5;++c){const int x=xs[(size_t)c],r=c<4?xs[(size_t)c+1]:getWidth();g.setColour(PulseTheme::text.withAlpha(.92f));juce::String t=n[c];g.drawText(t,x,0,r-x,getHeight(),juce::Justification::centredLeft,false);
    if(c==o.sortColumn&&c<4){const float ax=(float)x+juce::GlyphArrangement::getStringWidth(g.getCurrentFont(),t)+10.f,ay=getHeight()/2.f;juce::Path v;if(o.sortUp){v.startNewSubPath(ax-4.f,ay+2.f);v.lineTo(ax,ay-2.f);v.lineTo(ax+4.f,ay+2.f);}else{v.startNewSubPath(ax-4.f,ay-2.f);v.lineTo(ax,ay+2.f);v.lineTo(ax+4.f,ay-2.f);}
     g.strokePath(v,juce::PathStrokeType(1.5f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));}}}
  void click(int c){if(c<0||c>3)return;if(o.sortColumn==c)o.sortUp=!o.sortUp;else{o.sortColumn=c;o.sortUp=true;}o.updateList();repaint();}
  void mouseUp(const juce::MouseEvent& ev)override{layoutColumns(getWidth());for(int c=3;c>=0;--c)if(ev.x>=xs[(size_t)c]){click(c);return;}}};
 struct ScanButton final:juce::Button{PluginBrowser& o;explicit ScanButton(PluginBrowser& x):Button("Scan"),o(x){setTooltip("Scan installed plug-ins, a single bundle, or retry skipped ones");setWantsKeyboardFocus(true);}
  void paintButton(juce::Graphics& g,bool hover,bool down)override{auto r=getLocalBounds().toFloat().reduced(.5f);g.setColour(PulseTheme::strip.brighter(hover?.06f:0.f));g.fillRoundedRectangle(r,6.f);g.setColour(PulseTheme::border.brighter(.15f));g.drawRoundedRectangle(r,6.f,1.f);
   if(hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawRoundedRectangle(r,6.f,1.2f);}juce::ignoreUnused(down);
   const bool busy=o.scanning;auto t=getLocalBounds().reduced(14,0);auto ic=t.removeFromLeft(20).toFloat().withSizeKeepingCentre(16.f,16.f);g.setColour(PulseTheme::icon);
   if(busy)g.fillRoundedRectangle(ic.reduced(3.f),2.f);else{juce::Path a;a.addCentredArc(ic.getCentreX(),ic.getCentreY(),7.f,7.f,0.f,.6f,5.6f,true);g.strokePath(a,juce::PathStrokeType(1.6f));juce::Path h;h.addTriangle(ic.getRight()-1.f,ic.getY()+1.f,ic.getRight()-1.f,ic.getY()+7.f,ic.getRight()-7.f,ic.getY()+4.f);g.fillPath(h);}
   t.removeFromLeft(8);g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(19.f));g.drawText(busy?"Stop scan":"Scan",t,juce::Justification::centredLeft,false);}};
 Nav nav{*this};juce::Viewport navView;juce::TextEditor navSearch;Header header{*this};ScanButton scanMenu{*this};
 void setupApproved(){navView.setViewedComponent(&nav,false);navView.setScrollBarsShown(true,false);addChildComponent(navView);addChildComponent(navSearch);addChildComponent(header);addChildComponent(scanMenu);
  navSearch.setTextToShowWhenEmpty("Search plugins...",PulseTheme::muted);navSearch.setTitle("Search categories and manufacturers");navSearch.onTextChange=[this]{nav.rebuild();};
  navSearch.getProperties().set("pulseApprovedSearch",true);navSearch.setIndents(40,0);navSearch.setFont(PulseTheme::font(19.5f));navSearch.setJustification(juce::Justification::centredLeft);
  scanMenu.onClick=[this]{if(scanning){cancel.onClick();return;}juce::PopupMenu m;const bool idle=scan.isEnabled();m.addItem(1,"Scan installed plug-ins",idle);m.addItem(2,juce::String::fromUTF8("Scan a bundle or folder\xe2\x80\xa6"),idle);m.addItem(3,"Retry skipped plug-ins",idle);
   m.addSeparator();m.addItem(4,"Favorites only",true,onlyFavorites.getToggleState());juce::Component::SafePointer<PluginBrowser> self(this);
   m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&scanMenu),[self](int id){if(!self)return;if(id==1)self->scan.onClick();if(id==2)self->file.onClick();if(id==3)self->clearBlacklist.onClick();if(id==4){self->onlyFavorites.setToggleState(!self->onlyFavorites.getToggleState(),juce::dontSendNotification);self->updateList();}});};}
 void paintApprovedRow(int listRow,juce::Graphics& g,int w,int h,bool selected){const int row=itemAt(listRow);
  if(row<0){const bool stock=row==-1;g.setColour(PulseTheme::strip);g.fillRect(0,1,w,h-2);g.setColour(PulseTheme::border.withAlpha(.55f));g.drawHorizontalLine(h-1,0.f,(float)w);
   g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(19.5f,true));g.drawText(stock?"Native Stock Plugins":"Third-Party Plugins",14,0,w/2,h,juce::Justification::centredLeft,false);
   g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(17.f));g.drawText(juce::String(stock?"Built-in":"Scanned")+juce::String::fromUTF8(" \xc2\xb7 ")+juce::String(stock?stockShown:thirdShown),w/2,0,w/2-14,h,juce::Justification::centredRight,false);return;}
  auto& p=filtered.getReference(row);header.layoutColumns(w);const auto& xs=header.xs;
  if(selected){g.setColour(PulseTheme::selection.brighter(.04f));g.fillRoundedRectangle(juce::Rectangle<float>(0.f,1.f,(float)w,(float)h-2.f),5.f);}
  g.setColour(PulseTheme::border.withAlpha(.55f));g.drawHorizontalLine(h-1,0.f,(float)w);
  const bool fav=favorites.contains(p.createIdentifierString());{juce::Path s;s.addStar({20.f,h*.5f},5,4.6f,10.f,0.f);if(fav){g.setColour(juce::Colour(0xfff0b33b));g.fillPath(s);}else{g.setColour(PulseTheme::icon.withAlpha(.8f));g.strokePath(s,juce::PathStrokeType(1.3f));}}
  const auto type=typeOf(p);drawTypeGlyph(g,juce::Rectangle<float>((float)xs[0],h*.5f-11.f,26.f,22.f),type);
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(20.5f));g.drawFittedText(p.name,juce::Rectangle<int>(xs[0]+40,0,xs[1]-xs[0]-46,h),juce::Justification::centredLeft,1,.85f);
  g.setColour(PulseTheme::text.withAlpha(.9f));g.setFont(PulseTheme::font(19.5f));g.drawFittedText(formatText(p),juce::Rectangle<int>(xs[1],0,xs[2]-xs[1]-6,h),juce::Justification::centredLeft,1,.8f);
  g.drawFittedText(vendorOf(p),juce::Rectangle<int>(xs[2],0,xs[3]-xs[2]-6,h),juce::Justification::centredLeft,1,.85f);g.drawFittedText(type,juce::Rectangle<int>(xs[3],0,xs[4]-xs[3]-6,h),juce::Justification::centredLeft,1,.85f);
  if(isStock(p)){g.setColour(PulseTheme::muted);g.drawText("Built-in",juce::Rectangle<int>(xs[4]+20,0,w-xs[4]-20,h),juce::Justification::centredLeft,false);return;}   // part of the application: never scanned or quarantined
  const bool q=pulse::pluginsafety::isQuarantined(p);g.setColour(q?juce::Colour(0xffd34e4b):juce::Colour(0xff58c46a));g.fillEllipse((float)xs[4],h*.5f-5.f,10.f,10.f);
  g.setColour(PulseTheme::text.withAlpha(.9f));g.drawText(q?"Quarantined":"Enabled",juce::Rectangle<int>(xs[4]+20,0,w-xs[4]-20,h),juce::Justification::centredLeft,false);}
 void listBoxItemClicked(int listRow,const juce::MouseEvent& ev)override{const int row=itemAt(listRow);if(!approved||!juce::isPositiveAndBelow(row,filtered.size()))return;
  if(ev.x<40){toggleFavorite(row);return;}
  if(ev.mods.isPopupMenu()){juce::PopupMenu m;m.addItem(1,"Load into the selected slot",load.isEnabled()&&!(filtered[row].isInstrument&&!instruments));m.addItem(2,favorites.contains(filtered[row].createIdentifierString())?"Remove from favorites":"Add to favorites");
   juce::Component::SafePointer<PluginBrowser> self(this);m.showMenuAsync(juce::PopupMenu::Options(),[self,row](int id){if(!self)return;if(id==1){self->list.selectRow(self->listRowOf(row));self->loadSelected();}if(id==2)self->toggleFavorite(row);});}}
 void returnKeyPressed(int row)override{if(itemAt(row)>=0)loadSelected();}
 void resizedApproved(){auto r=getLocalBounds();auto left=r.removeFromLeft(juce::jlimit(200,320,getWidth()*24/100));r.removeFromLeft(1);
  {auto l=left.reduced(18,0);l.removeFromTop(26);navSearch.setBounds(l.removeFromTop(40));l.removeFromTop(26);navView.setBounds(l.withTrimmedBottom(4));nav.setSize(navView.getMaximumVisibleWidth(),nav.getHeight());nav.rebuild();}
  auto m=r.reduced(14,0);m.removeFromTop(26);auto top=m.removeFromTop(40);scanMenu.setBounds(top.removeFromRight(94));top.removeFromRight(54);search.setBounds(top);m.removeFromTop(20);header.setBounds(m.removeFromTop(44).withTrimmedLeft(0));list.setBounds(m.withTrimmedBottom(4));updateEmpty();repaint();}
public:
 PluginBrowser(Engine& engine,std::function<void(const juce::PluginDescription&)> callback,bool showInstruments=false):e(engine),instruments(showInstruments),onLoad(std::move(callback)){
  for(auto* c:std::array<juce::Component*,14>{&heading,&status,&search,&manufacturer,&category,&list,&scan,&file,&cancel,&load,&favorite,&onlyFavorites,&clearBlacklist,&columns})addAndMakeVisible(c);
  heading.setText(instruments?"Instrument library":"Plugin library",juce::dontSendNotification);PulseTheme::style(heading,14,true);columns.setInterceptsMouseClicks(false,false);PulseTheme::style(status,11,false,PulseTheme::muted);
  search.setTextToShowWhenEmpty("Search plugin, manufacturer, category...",PulseTheme::muted);search.onTextChange=[this]{updateList();};
  manufacturer.onChange=[this]{updateList();};category.onChange=[this]{updateList();};
  list.setRowHeight(29);scan.setColour(juce::TextButton::buttonColourId,PulseTheme::active);list.setMultipleSelectionEnabled(false);list.setColour(juce::ListBox::backgroundColourId,PulseTheme::panel);
  scan.onClick=[this]{startDefaultScan();};file.onClick=[this]{chooseFile();};cancel.onClick=[this]{finish(true,true);};load.onClick=[this]{loadSelected();};
  favorite.onClick=[this]{int row=selectedItem();if(!juce::isPositiveAndBelow(row,filtered.size()))return;auto id=filtered[row].createIdentifierString();if(favorites.contains(id))favorites.removeString(id);else favorites.add(id);persist();updateList();};
  onlyFavorites.setClickingTogglesState(true);onlyFavorites.onClick=[this]{updateList();};
  clearBlacklist.onClick=[this]{if(scanning||scanOwner!=nullptr||!e.canEditInserts())return;known.clearBlacklistedFiles();pulse::pluginsafety::clearQuarantine();pedal().deleteFile();persist();startDefaultScan();};clearBlacklist.setTooltip("Allow plugins that were skipped after a failed scan or a crash while loading, and scan again");
  restore();updateList(true);status.setText(juce::String(known.getNumTypes())+" cached plugins. Scan installed effects or a specific bundle. Double-click to load.",juce::dontSendNotification);addChildComponent(emptyList);emptyList.onAction=[this]{bool any=false;for(auto& p:known.getTypes())if(p.isInstrument==instruments){any=true;break;}if(!any){if(scan.onClick&&scan.isEnabled())scan.onClick();}else{search.clear();manufacturer.setSelectedId(1,juce::dontSendNotification);category.setSelectedId(1,juce::dontSendNotification);onlyFavorites.setToggleState(false,juce::dontSendNotification);updateList();}};setSize(740,520);setupApproved();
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
  if(approved){g.fillAll(PulseTheme::bgPrimary);g.setColour(PulseTheme::border);g.drawVerticalLine(navView.getRight()+18,0.f,(float)getHeight());
   g.setColour(PulseTheme::panel);g.fillRoundedRectangle(header.getBounds().getUnion(list.getBounds()).toFloat(),6.f);g.setColour(PulseTheme::strip);g.fillRoundedRectangle(header.getBounds().toFloat(),6.f);return;}
  g.setColour(PulseTheme::panel);g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),5,1);g.drawHorizontalLine(34,0,(float)getWidth());
  auto a=columns.getBounds().reduced(8,0);int w=a.getWidth();g.setColour(PulseTheme::header);g.fillRect(columns.getBounds());g.setColour(PulseTheme::muted);g.setFont(11.f);
  g.drawText("Plugin",a.removeFromLeft(w*29/100).reduced(2,0),juce::Justification::centredLeft);g.drawText("Vendor",a.removeFromLeft(w*23/100).reduced(2,0),juce::Justification::centredLeft);g.drawText("Format",a.removeFromLeft(w*19/100).reduced(2,0),juce::Justification::centredLeft);g.drawText("Category",a.reduced(2,0),juce::Justification::centredLeft);
 }
 void resized()override{
  if(approved){resizedApproved();return;}
  auto r=getLocalBounds().reduced(8);heading.setBounds(r.removeFromTop(26));r.removeFromTop(6);auto row=r.removeFromTop(30);int n=4;for(auto* b:{&scan,&file,&cancel,&clearBlacklist})b->setBounds(row.removeFromLeft(std::min(96,row.getWidth()/n--)).reduced(2));
  search.setBounds(r.removeFromTop(31).reduced(2));row=r.removeFromTop(27);manufacturer.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));category.setBounds(row.reduced(2));r.removeFromTop(4);
  status.setBounds(r.removeFromBottom(36));row=r.removeFromBottom(28);n=3;for(auto* b:{&onlyFavorites,&favorite,&load})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));columns.setBounds(r.removeFromTop(27));list.setBounds(r);updateEmpty();repaint();
 }
};
