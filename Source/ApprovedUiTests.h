// Approved UI implementation regression group (docs/APPROVED_UI_IMPLEMENTATION.md, design/approved-ui/README.md).
// Included inside class Main (Main.cpp) after UiCorrectionTests.h. Runs in --test-stems (testApprovedUi) and alone
// with --test-approved-ui. Every check drives the real handler and reads back engine state or visible state.
 bool auiFail(int line){return pulse::testFailure("ApprovedUiTests.h",line);}
 // Engine-facing channel state: Sections and other display choices must never change it (owner amendment).
 String engineFingerprintForTest(){String f;f<<e.channelCount()<<"|";
  for(int i=0;i<e.channelCount();++i){const auto& c=e.ch[i];f<<c.gain.load()<<","<<(int)c.mute.load()<<(int)c.solo.load()<<(int)c.recordArm.load()<<","<<c.bus.load()<<","<<c.source.load()<<","<<c.rightSource.load()<<","<<c.pan.load()<<";";}
  f<<"|"<<(int)e.enabled.load();return f;}
 bool testApprovedUi(){
  if(watchDevices)return auiFail(__LINE__);   // test instance only: never the user's preferences
  auto prefs=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-approved-ui-sections.state");prefs.deleteFile();sectionsFileOverride=prefs;persistSections=true;
  while(e.channelCount()<6)if(!e.addChannel())return auiFail(__LINE__);rebuildStrips();setSize(1672,941);
  // ---- 1. Shared shell: one 54 px header, compact icon rail, Sections replaces the toolbar buttons ----
  if(stripStyle!=4)return auiFail(__LINE__);
  if(HeaderBar::preferredHeight(getWidth())!=54||headerBar.getHeight()!=54||headerBar.getY()!=0||headerBar.getWidth()!=getWidth())return auiFail(__LINE__);
  selectSidebarForCapture(1);if(navigationRail.getWidth()!=NavigationRail::compactWidth||navigationRail.getY()!=54)return auiFail(__LINE__);
  for(int k=0;k<7;++k){auto* icon=navigationRail.iconForTest(k);if(icon==nullptr||icon->getTitle().isEmpty()||!icon->getWantsKeyboardFocus())return auiFail(__LINE__);}
  for(int w:{2,6,7,13,4,1,0}){selectWorkspaceForCapture(w);resized();
   if(!(headerBar.sectionsButtonForTest().isVisible()&&!headerBar.sectionsButtonForTest().getBounds().isEmpty())||headerBar.sectionsButtonForTest().getTitle().isEmpty())return auiFail(__LINE__);
   if(!headerBar.settingsButtonForTest().isVisible()||headerBar.settingsButtonForTest().getBounds().isEmpty())return auiFail(__LINE__);
   if(headerBar.mixerMenuForTest().isVisible()!=(w==6))return auiFail(__LINE__);   // the Main / Broadcast switch is shown on Broadcast only
   auto panel=makeSectionsPanel();if(panel->rowCountForTest()<2)return auiFail(__LINE__);
   if(statusBar.isVisible()!=statusShown)return auiFail(__LINE__);}
  {timerCallback();const auto tip=headerBar.engineTooltipForTest();if(tip.isEmpty())return auiFail(__LINE__);}
  // ---- 1b. Compact mixer geometry (corrective brief 1-3, 9): design/approved-ui/main-mixer.png at 1672 x 941 has
  //      483 px strips, bottom-aligned, with about 225 px of fader travel. Taller windows keep the same strips (the space
  //      above is the workspace for optional sections); the Inspector never leaves a partial strip.
  {while(e.channelCount()<12)if(!e.addChannel())break;rebuildStrips();setSize(1672,941);closeSettings();selectWorkspaceForCapture(2);inspectorShown=false;resized();
   auto& s0=*strips[0];const int h=s0.getHeight(),fader=s0.gain.getHeight();
   if(h!=s0.approvedPreferredHeight()||h<pulse::strip::approvedCompactHeight)return auiFail(__LINE__);
   if(h==pulse::strip::approvedCompactHeight&&(fader<215||fader>275))return auiFail(__LINE__);   /* the slider spans the ~225 px track plus the handle overhang */
   {const auto b=getLocalArea(&s0,s0.getLocalBounds());if(b.getBottom()<getHeight()-70||b.getY()<getHeight()/3)return auiFail(__LINE__);}   // bottom-aligned, upper workspace kept
   pulse::testLogLine("approved compact mixer: strip "+String(h)+" px, fader "+String(fader)+" px at 1672 x 941");
   for(auto [w,ht]:{std::pair<int,int>{1920,1080},{2560,1440},{1366,768}}){setSize(w,ht);resized();if(s0.getHeight()!=h||s0.gain.getHeight()!=fader)return auiFail(__LINE__);}   // never stretched with the window
   setSize(1672,941);showInspectorForCapture(true);{const auto area=view.getViewArea();for(auto* st:strips)if(st->isVisible()){const auto in=area.getIntersection(st->getBounds());if(!in.isEmpty()&&in!=st->getBounds())return auiFail(__LINE__);}}
   if(s0.getHeight()!=h||s0.gain.getHeight()!=fader)return auiFail(__LINE__);   // opening the Inspector does not distort the mixer
   showInspectorForCapture(false);selectWorkspaceForCapture(6);resized();if(broadcastPage.approvedStripsForTest()&&broadcastPage.firstRowHeightForTest()>h+12)return auiFail(__LINE__);
   selectWorkspaceForCapture(2);resized();}
  // ---- 2. Sections: display only, persisted, Main and Broadcast independent ----
  selectWorkspaceForCapture(2);resized();
  {const auto before=engineFingerprintForTest();const auto mainMask=mainSections.mask(),bcMask=broadcastSections.mask();
   auto panel=makeSectionsPanel();int inserts=-1;for(int i=0;i<panel->rowCountForTest();++i)if(panel->rowForTest(i)->getButtonText()=="Inserts / FX")inserts=i;if(inserts<0)return auiFail(__LINE__);
   panel->rowForTest(inserts)->onClick();if(mainSections.inserts==((mainMask&2)!=0))return auiFail(__LINE__);
   if(broadcastSections.mask()!=bcMask)return auiFail(__LINE__);   // Main's choice does not touch Broadcast
   if(engineFingerprintForTest()!=before)return auiFail(__LINE__);    // display only
   if(!prefs.existsAsFile()||!prefs.loadFileAsString().contains("main="+String(mainSections.mask())))return auiFail(__LINE__);
   const int saved=mainSections.mask();mainSections.setMask(mainMask);loadSectionPrefs();if(mainSections.mask()!=saved)return auiFail(__LINE__);   // restored from the file
   for(auto* s:strips)if(s->secInserts!=mainSections.inserts)return auiFail(__LINE__);
   panel->rowForTest(inserts)->onClick();if(mainSections.mask()!=mainMask)return auiFail(__LINE__);
   selectWorkspaceForCapture(6);resized();auto bp=makeSectionsPanel();int bIns=-1;for(int i=0;i<bp->rowCountForTest();++i)if(bp->rowForTest(i)->getButtonText()=="Inserts / FX")bIns=i;if(bIns<0)return auiFail(__LINE__);
   bp->rowForTest(bIns)->onClick();if(broadcastSections.mask()==bcMask||mainSections.mask()!=mainMask)return auiFail(__LINE__);bp->rowForTest(bIns)->onClick();if(broadcastSections.mask()!=bcMask)return auiFail(__LINE__);
   if(engineFingerprintForTest()!=before)return auiFail(__LINE__);}
  // ---- 4. Arrangement: approved tool row, Sections actions, collapsible Mixer header ----
  {selectWorkspaceForCapture(7);resized();if(!timelineArrangement.approved)return auiFail(__LINE__);
   for(auto* c:std::array<Component*,6>{&timelineButton,&arrangementToggle,&recordInputs,&stopInputs,&arrangementMixerToggle,&timelineMixToggle})if(c->isVisible())return auiFail(__LINE__);
   if(!arrangementDivider.isVisible()||!arrangementDivider.approved||arrangementDivider.getHeight()!=40)return auiFail(__LINE__);
   auto panel=makeSectionsPanel();if(panel->actionCountForTest()<10)return auiFail(__LINE__);   // timeline editor, stems, record / stop inputs, clip and marker actions, status bar, labels
   bool hasRecord=false;for(int k=0;k<panel->actionCountForTest();++k)hasRecord=hasRecord||panel->actionLabelForTest(k)=="Record inputs";if(!hasRecord)return auiFail(__LINE__);
   const bool hidden=arrangementMixerHidden;arrangementDivider.toggle();if(arrangementMixerHidden==hidden)return auiFail(__LINE__);if(!arrangementDivider.isVisible())return auiFail(__LINE__);   // the header stays to reopen it
   arrangementDivider.toggle();if(arrangementMixerHidden!=hidden)return auiFail(__LINE__);
   if(arrangementMasterShown||outputStrips[B]->isVisible())return auiFail(__LINE__);   // as in the design; Sections > Master shows it
   arrangementMasterShown=true;resized();if(!outputStrips[B]->isVisible())return auiFail(__LINE__);arrangementMasterShown=false;resized();}
  // ---- 5. Channel Inspector and EQ: every approved control writes the channel's state ----
  {selectWorkspaceForCapture(2);showInspectorForCapture(true);auto& s=*strips[1];selectStrip(s);resized();if(!inspector.approved||!inspectorScroll.isVisible())return auiFail(__LINE__);
   if(inspectorTab.isVisible())return auiFail(__LINE__);
   const float f0=s.c.eqFreq[0].load(),g0=s.c.eqGain[0].load();
   inspector.selectTabForTest(0);resized();inspector.bandButtonForTest(1).onClick();if(inspector.approvedTabForTest()!=0)return auiFail(__LINE__);
   if(!inspector.dragBandForTest(0,.5f,4.f))return auiFail(__LINE__);
   if(std::abs(s.c.eqGain[0].load()-4.f)>.11f||std::abs(s.c.eqFreq[0].load()-(float)(20.0*std::pow(1000.0,.5)))>3.f)return auiFail(__LINE__);
   inspector.bandButtonForTest(0).onClick();inspector.valueBoxForTest(1).setText("-3.5 dB",sendNotificationSync);if(std::abs(s.c.eqGain[0].load()+3.5f)>.06f)return auiFail(__LINE__);
   s.c.eqFreq[0]=f0;s.c.eqGain[0]=g0;
   inspector.selectTabForTest(1);resized();{const float t0=s.c.threshold.load();inspector.dynamicsKnobForTest(0).setValue(-24.0,sendNotificationSync);if(std::abs(s.c.threshold.load()+24.f)>.06f)return auiFail(__LINE__);s.c.threshold=t0;}
   inspector.selectTabForTest(3);resized();{const int b=jlimit(0,B-1,s.c.bus.load());const float r0=e.sends.reverbSend[b].load();inspector.sendKnobForTest(0).setValue(30.0,sendNotificationSync);if(std::abs(e.sends.reverbSend[b].load()-.3f)>.006f)return auiFail(__LINE__);e.sends.reverbSend[b]=r0;}
   inspector.selectTabForTest(2);resized();if(inspector.insertRowsForTest()!=0)return auiFail(__LINE__);   // only loaded plug-ins are listed (none here)
   inspector.selectTabForTest(0);showInspectorForCapture(false);}
  // ---- 6. Plugin Manager: categories, generated "Plugins" group, vendors, favourites, sort, rack and safeguards ----
  {selectWorkspaceForCapture(13);resized();if(!rackPanel.approved)return auiFail(__LINE__);auto* lib=rackPanel.libraryForTest();if(!lib||!lib->approved)return auiFail(__LINE__);
   const auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-approved-plugins","");const auto before=engineFingerprintForTest();
   useSamplePluginLibrary(dir);struct Back{PluginBrowser* l;File d;~Back(){l->restoreUserLibrary();d.deleteRecursively();}} back{lib,dir};
   // Figma 06 Plugin Manager (owner brief 2026-12-18): All Plugins, Favorites, then collapsible Native Stock Plugins
   // (built-in registry) and Third-Party Plugins (scanned registry) with manufacturers. Counts come from the library.
   if(lib->navLabelForTest(0)!="All Plugins"||lib->navLabelForTest(1)!="Favorites")return auiFail(__LINE__);
   const int stockN=pulse::native::descriptions().size();
   const int stock=lib->navIndexForTest("Native Stock Plugins"),third=lib->navIndexForTest("Third-Party Plugins");if(stock<0||third<=stock)return auiFail(__LINE__);
   if(lib->navCountForTest(stock)!=stockN||lib->navCountForTest(third)!=15||lib->navCountForTest(0)!=stockN+15)return auiFail(__LINE__);
   {const int si=lib->navIndexForTest("Instruments",stock);if(si<0||si>third||lib->navCountForTest(si)!=stockN)return auiFail(__LINE__);}
   {const int fx=lib->navIndexForTest("Effects",third),in=lib->navIndexForTest("Instruments",third),cap=lib->navIndexForTest("Manufacturers",third),dw=lib->navIndexForTest("Demo Works",third);
    if(fx<0||lib->navCountForTest(fx)!=13||in<0||lib->navCountForTest(in)!=2||cap<0||dw<cap||lib->navCountForTest(dw)!=4)return auiFail(__LINE__);   // manufacturers come from the detected library
    if(lib->navIndexForTest("Pulse Studio",third)>=0)return auiFail(__LINE__);   // built-in instruments never appear as a third-party manufacturer
    lib->selectNavForTest(fx);for(int r=0;r<lib->rowsForTest();++r)if(lib->rowNameForTest(r)=="Keys Player"||lib->rowNameForTest(r).startsWith("Pulse "))return auiFail(__LINE__);if(lib->rowsForTest()!=13)return auiFail(__LINE__);
    if(lib->listRowsForTest()!=14||lib->listRowTextForTest(0)!="Third-Party Plugins")return auiFail(__LINE__);   // one origin section row
    lib->toggleNavForTest(third);if(lib->navIndexForTest("Demo Works")>=0||lib->navExpandedForTest(lib->navIndexForTest("Third-Party Plugins")))return auiFail(__LINE__);   // collapsible
    lib->toggleNavForTest(lib->navIndexForTest("Third-Party Plugins"));if(lib->navIndexForTest("Demo Works")<0)return auiFail(__LINE__);}
   lib->selectNavForTest(lib->navIndexForTest("Native Stock Plugins"));if(lib->rowsForTest()!=stockN)return auiFail(__LINE__);for(int r=0;r<lib->rowsForTest();++r)if(!lib->rowNameForTest(r).startsWith("Pulse "))return auiFail(__LINE__);
   if(lib->summaryRight().contains("AAX")||lib->summaryRight().contains("VST2")||!lib->summaryRight().contains("VST3: 15"))return auiFail(__LINE__);   // only formats this build hosts
   if(!lib->summaryLeft().startsWith("Stock: "+String(stockN)+" built-in")||!lib->summaryLeft().contains("Third-party: 15 installed"))return auiFail(__LINE__);
   lib->selectNavForTest(1);if(lib->rowsForTest()!=3)return auiFail(__LINE__);
   lib->selectNavForTest(0);const int all=lib->rowsForTest();if(all!=stockN+15||lib->listRowsForTest()!=all+2||lib->listRowTextForTest(0)!="Native Stock Plugins"||lib->listRowTextForTest(stockN+1)!="Third-Party Plugins")return auiFail(__LINE__);   // both origin sections, stock first
   const auto first=lib->rowNameForTest(0);lib->sortForTest(0);if(lib->rowNameForTest(0)==first||lib->rowNameForTest(stockN-1)!=first)return auiFail(__LINE__);lib->sortForTest(0);   /* sorting reverses within each origin section */
   {int row=-1;for(int r=0;r<all;++r)if(lib->rowNameForTest(r)=="Bus Glue")row=r;if(row<0||lib->isFavoriteForTest(row)||!lib->toggleFavoriteForTest(row))return auiFail(__LINE__);
    for(int r=0;r<lib->rowsForTest();++r)if(lib->rowNameForTest(r)=="Bus Glue")row=r;if(!lib->isFavoriteForTest(row))return auiFail(__LINE__);
    if(!dir.getChildFile("plugin-library.xml").loadFileAsString().contains("Favorite"))return auiFail(__LINE__);}   // persisted in the library's own folder
   {int row=-1;for(int r=0;r<lib->rowsForTest();++r)if(lib->rowNameForTest(r)=="Keys Player")row=r;if(row<0)return auiFail(__LINE__);
    rackPanel.selectChannel(0);lib->loadRowForTest(row);if(e.rackAt(0).slots[0].plugin!=nullptr||!lib->noticeForTest().contains("instrument"))return auiFail(__LINE__);}   // an instrument never goes in an effect slot
   if(rackPanel.shownRowsForTest()<8||rackPanel.rackStateForTest(0)!="Empty")return auiFail(__LINE__);
   rackPanel.stepDestinationForTest(1);if(rackPanel.selectedRackIndex()!=1)return auiFail(__LINE__);rackPanel.stepDestinationForTest(-1);if(rackPanel.selectedRackIndex()!=0)return auiFail(__LINE__);
   auto acts=rackPanel.sectionActions();if(acts.size()<4||acts[0].label!="Low latency mode"||acts[1].label!="Compensated mode")return auiFail(__LINE__);
   const bool sb=acts[2].ticked();acts[2].run();if(acts[2].ticked()==sb)return auiFail(__LINE__);acts[2].run();if(acts[2].ticked()!=sb)return auiFail(__LINE__);
   auto panel=makeSectionsPanel();bool comp=false;for(int k=0;k<panel->actionCountForTest();++k)comp=comp||panel->actionLabelForTest(k)=="Compensated mode";if(!comp)return auiFail(__LINE__);
   // Insert rack (corrective brief): load, bypass, reorder by the handle and remove, each through the rack's own handlers,
   // checked against the engine rack. Crash-safe test effects stand in for plug-ins (no user plug-ins are loaded).
   {const bool wasEnabled=e.enabled.load();e.enabled=false;rackPanel.selectChannel(0);auto& rack=e.rackAt(0);
    for(int k=0;k<2;++k){auto d=pulse::sandbox::TestSandboxEffect::description("gain");d.name=k==0?"Test A":"Test B";if(e.changeInsertDescription(0,k,&d,true).isNotEmpty())return auiFail(__LINE__);}
    rackPanel.selectChannel(0);if(rack.slots[0].plugin==nullptr||rack.slots[1].plugin==nullptr||rackPanel.rackStateForTest(0)=="Empty")return auiFail(__LINE__);
    rackPanel.clickSlotForTest(0,60);if(!rack.slots[0].bypass.load()||!rackPanel.rackStateForTest(0).contains("Bypassed"))return auiFail(__LINE__);   // power icon
    rackPanel.clickSlotForTest(0,60);if(rack.slots[0].bypass.load())return auiFail(__LINE__);
    auto* a=rack.slots[0].plugin.get();if(!rackPanel.dragReorderForTest(0,3)||rack.slots[3].plugin.get()!=a||rack.slots[0].plugin.get()==a)return auiFail(__LINE__);   // handle drag
    const int w=rackPanel.rackListWidthForTest();rackPanel.clickSlotForTest(3,w-20);if(rack.slots[3].plugin!=nullptr)return auiFail(__LINE__);   // remove (x)
    for(int k=0;k<pulse::insertsPerRack;++k)if(rack.slots[(size_t)k].plugin)e.changeInsert(0,k,File{});
    for(auto& sl:rack.slots)if(sl.plugin)return auiFail(__LINE__);e.enabled=wasEnabled;rackPanel.selectChannel(0);}
   if(engineFingerprintForTest()!=before)return auiFail(__LINE__);}
  // ---- 7. Settings shell, Input / Output (staged) and Routing ----
  {using C=pulse::settings::Category;const auto before=engineFingerprintForTest();
   openSettings((int)C::InputConfig);resized();if(!settingsNav.isApproved()||!approvedIo.isVisible()||inputConfig.isVisible()||outputConfig.isVisible())return auiFail(__LINE__);
   if(!settingsNav.navRowForTest((int)C::InputConfig).getToggleState()||!settingsNav.rowVisibleForTest((int)C::OutputConfig))return auiFail(__LINE__);
   openSettings((int)C::OutputConfig);resized();if(!approvedIo.isVisible()||!settingsNav.navRowForTest((int)C::InputConfig).getToggleState())return auiFail(__LINE__);   // one Input / Output page
   pulse::layout::Device d;d.span=8;d.enabled.setRange(0,8,true);d.enabled.setBit(7,false);for(int c=0;c<8;++c){d.driverNames.add("In "+String(c+1));d.aliases.add(c==0?"Kick":c==1?"Snare":"");}
   auto& io=approvedIo.inputs;io.setDeviceForTest(d);if(io.rowsForTest()!=8||io.available()!=7||io.enabledCount()!=7||io.dirty())return auiFail(__LINE__);
   io.setPairsViewForTest(true);if(io.rowsForTest()!=4||io.available()!=3)return auiFail(__LINE__);io.setPairsViewForTest(false);   // pair 4 has a channel off in the driver
   io.setSearchForTest("snare");if(io.rowsForTest()!=1||io.rowForTest(0).index!=1)return auiFail(__LINE__);
   io.allForTest(false);if(!io.stagedForTest().monoOff[1]||io.stagedForTest().monoOff[0]||!io.dirty()||!approvedIo.apply.isEnabled())return auiFail(__LINE__);   // None changes only the listed rows
   io.setSearchForTest("");io.stageName(io.rowForTest(2),"Toms");if(io.nameFor(io.rowForTest(2))!="Toms")return auiFail(__LINE__);
   if(engineFingerprintForTest()!=before)return auiFail(__LINE__);   // staged: nothing reaches the engine before Apply
   approvedIo.cancel.onClick();if(io.dirty()||approvedIo.apply.isEnabled())return auiFail(__LINE__);
   io.setDeviceForTest(d);io.allForTest(false);if(io.apply().isEmpty())return auiFail(__LINE__);   // no device: Apply refuses, nothing is saved
   if(!io.dirty()||engineFingerprintForTest()!=before)return auiFail(__LINE__);   // a refused Apply keeps the staged edits
   approvedIo.cancel.onClick();if(io.dirty())return auiFail(__LINE__);
   // Device row: offline, rate and buffer disabled; Configure device... opens Audio Devices.
   if(approvedIo.bar.rateForTest().isEnabled()&&e.devices.getCurrentAudioDevice()==nullptr)return auiFail(__LINE__);
   {auto& dc=approvedIo.bar.deviceForTest();bool has=false;for(int k=0;k<dc.getNumItems();++k)has=has||dc.getItemText(k).startsWith("Configure device");if(!has)return auiFail(__LINE__);
    dc.setSelectedId(9000,sendNotificationSync);if(settingsCategory!=(int)C::AudioDevices||!audioDevicePage.isVisible())return auiFail(__LINE__);}
   // Routing: the channel routing page, legacy tabs from Sections, guarded strip calls.
   openSettings((int)C::Routing);resized();if(!approvedRouting.isVisible()||matrix.isVisible())return auiFail(__LINE__);
   {auto panel=makeSectionsPanel();int patch=-1,back=-1;for(int k=0;k<panel->actionCountForTest();++k){if(panel->actionLabelForTest(k)=="Input patch")patch=k;if(panel->actionLabelForTest(k)=="Channel routing")back=k;}
    if(patch<0||back<0)return auiFail(__LINE__);panel->runActionForTest(patch);if(!matrix.isVisible()||approvedRouting.isVisible()||matrix.currentTab()!=1)return auiFail(__LINE__);
    auto again=makeSectionsPanel();again->runActionForTest(back);if(!approvedRouting.isVisible()||matrix.isVisible())return auiFail(__LINE__);}
   {auto& s0=*strips[0];const int b0=s0.c.bus.load();const int nb=(b0+1)%B;approvedRouting.chooseBusForTest(0,nb);if(s0.c.bus.load()!=nb||approvedRouting.rowTextForTest(0,2)!=s0.busDisplayName(nb))return auiFail(__LINE__);
    approvedRouting.chooseBusForTest(0,b0);if(s0.c.bus.load()!=b0)return auiFail(__LINE__);
    if(approvedRouting.rowTextForTest(0,1)!=(s0.isStereo()?"Stereo":"Mono")||approvedRouting.rowTextForTest(0,3).isEmpty())return auiFail(__LINE__);}
   if(approvedRouting.mainOutputForTest().getNumItems()<1||approvedRouting.broadcastOutputForTest().getNumItems()<1)return auiFail(__LINE__);
   // Main and Broadcast outputs are independent (corrective brief 6): Broadcast to No output never moves Main, and back.
   {const int mp=e.masterPair.load(),bp=e.broadcastPair.load();auto& bc=approvedRouting.broadcastOutputForTest();const int was=bc.getSelectedId();
    if(bc.indexOfItemId(1)<0)return auiFail(__LINE__);bc.setSelectedId(1,sendNotificationSync);if(e.masterPair.load()!=mp||e.broadcastPair.load()!=-1)return auiFail(__LINE__);
    e.setBroadcastPair(bp);if(e.broadcastPair.load()!=bp||e.masterPair.load()!=mp)return auiFail(__LINE__);bc.setSelectedId(was,dontSendNotification);
    if(!approvedRouting.rowTextForTest(0,3).isNotEmpty())return auiFail(__LINE__);}   // Output column: the bus's resolved output, read only (no per-channel direct outputs in the engine)
   closeSettings();}
  // ---- 8. Live Performance (design/approved-ui/live-performance.png) ----
  {selectWorkspaceForCapture(1);resized();
   if(!setlist.isApproved()||!setlist.isVisible()||!setlist.approvedControlsVisibleForTest()||!liveBank||!liveBank->isVisible()||!liveAnalysis.isVisible())return auiFail(__LINE__);
   if(setlist.getBounds().intersects(liveBank->getBounds())||liveBank->getBounds().intersects(liveAnalysis.getBounds())||liveBank->getBottom()>getHeight())return auiFail(__LINE__);
   const auto before=engineFingerprintForTest();const float dg=e.dcaGain[0].load();
   // DCA buttons and the Sections DCA items are display only; the bank reflows.
   const int dcas=liveBank->visibleDcaCountForTest();setlist.dcaPickForTest(0).onClick();resized();
   if(liveBank->visibleDcaCountForTest()!=dcas-1||((liveDcaMask&1)!=0)||engineFingerprintForTest()!=before||e.dcaGain[0].load()!=dg)return auiFail(__LINE__);
   if(!sectionsPreferenceFile().loadFileAsString().contains("live="))return auiFail(__LINE__);
   setlist.dcaPickForTest(0).onClick();resized();if(liveBank->visibleDcaCountForTest()!=dcas)return auiFail(__LINE__);
   {auto panel=makeSectionsPanel();int bank=-1;for(int i=0;i<panel->rowCountForTest();++i)if(panel->rowForTest(i)->getButtonText()=="Mixer bank")bank=i;if(bank<0)return auiFail(__LINE__);
    panel->rowForTest(bank)->onClick();resized();if(liveBankShown||liveBank->isVisible()||engineFingerprintForTest()!=before)return auiFail(__LINE__);
    panel->rowForTest(bank)->onClick();resized();if(!liveBankShown||!liveBank->isVisible())return auiFail(__LINE__);}
   // DCA strip: fader and mute drive Engine::dcaGain / dcaMute (the Stage DCA controls' engine state).
   liveBank->dcaFaderForTest(0).setValue(-10.0,sendNotificationSync);if(std::abs(e.dcaGain[0].load()-Decibels::decibelsToGain(-10.f,-60.f))>1e-4f)return auiFail(__LINE__);
   liveBank->dcaMuteForTest(0).setToggleState(true,dontSendNotification);liveBank->dcaMuteForTest(0).onClick();if(!e.dcaMute[0].load())return auiFail(__LINE__);
   liveBank->dcaMuteForTest(0).setToggleState(false,dontSendNotification);liveBank->dcaMuteForTest(0).onClick();e.dcaGain[0]=dg;if(e.dcaMute[0].load())return auiFail(__LINE__);
   // Bus strip: the same bus fader / solo as the mixer; Master: the main master fader.
   const int b0=e.ch[0].bus.load();liveBank->rebuildForTest();auto* bf=liveBank->busFaderForTest(b0);if(bf==nullptr||liveBank->visibleBusCountForTest()<1)return auiFail(__LINE__);
   const double bv=busSliders[(size_t)b0].getValue();bf->setValue(-6.0,sendNotificationSync);if(std::abs(busSliders[(size_t)b0].getValue()+6.0)>.05)return auiFail(__LINE__);busSliders[(size_t)b0].setValue(bv,sendNotificationSync);
   auto* bs=liveBank->busSoloForTest(b0);bs->setToggleState(true,dontSendNotification);bs->onClick();if(!e.busSolo[(size_t)b0].load())return auiFail(__LINE__);bs->setToggleState(false,dontSendNotification);bs->onClick();if(e.busSolo[(size_t)b0].load())return auiFail(__LINE__);
   const double mv=master.getValue();liveBank->masterFaderForTest().setValue(-3.0,sendNotificationSync);if(std::abs(master.getValue()+3.0)>.05)return auiFail(__LINE__);master.setValue(mv,sendNotificationSync);
   // Repeat follows the header loop; Play with no song does nothing.
   const bool rp=repeatPlayback;setlist.loopForTest();if(repeatPlayback==rp)return auiFail(__LINE__);setlist.loopForTest();if(repeatPlayback!=rp)return auiFail(__LINE__);
   // Cues: the chips choose the section that Play / Start cue starts (sample setlist, no audio loaded).
   setlist.useSampleForCapture(File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-live-sample"),{"One","Two"},{200.0,180.0},0,0);resized();
   if(setlist.chipCountForTest()<4||setlist.nowPlayingTitleForTest()!="One")return auiFail(__LINE__);setlist.chooseChipForTest(3);if(setlist.selectedCueForTest()!=3)return auiFail(__LINE__);
   setlist.restoreAfterCapture();if(setlist.loadedForTest()!=-1)return auiFail(__LINE__);
   setlist.playPauseForTest();if(e.transport.isPlaying())return auiFail(__LINE__);
   if(engineFingerprintForTest()!=before)return auiFail(__LINE__);
   // Existing stage controls stay reachable from Sections.
   {auto panel=makeSectionsPanel();int found=0;for(int k=0;k<panel->actionCountForTest();++k){const auto l=panel->actionLabelForTest(k);found+=l.startsWith("Setlist Manager")||l=="Scenes & recall"||l=="Full mixer"||l=="Routing"||l=="Open arrangement";}if(found!=5)return auiFail(__LINE__);}}
  // ---- 9. Appearance: System / Midnight / Silver / Custom, visual only, no restart (design/approved-ui/README.md) ----
  {auto& st=pulse::look::state();const auto saved=st;auto* laf=&LookAndFeel::getDefaultLookAndFeel();const auto before=engineFingerprintForTest();
   openSettings((int)pulse::settings::Category::Appearance);resized();auto& ap=approvedAppearance;
   if(!ap.isVisible()||ap.persistEnabled||settingsPage.sectionForTest()!=1||ap.getWidth()<400)return auiFail(__LINE__);
   ap.modeButtonForTest(2).onClick();if(st.mode!=pulse::look::SilverMode||st.legacy||st.active.name!="Silver"||PulseTheme::bgPrimary.getPerceivedBrightness()<.5f)return auiFail(__LINE__);
   ap.modeButtonForTest(1).onClick();if(st.active.name!="Midnight"||PulseTheme::bgPrimary.getPerceivedBrightness()>.5f)return auiFail(__LINE__);
   st.systemDark=false;ap.modeButtonForTest(0).onClick();if(st.mode!=pulse::look::System||st.active.name!="Silver")return auiFail(__LINE__);
   st.systemDark=true;ap.setMode(0);if(st.active.name!="Midnight")return auiFail(__LINE__);
   // Custom: an edit switches to Custom and previews at once; unreadable text is corrected and reported.
   ap.choosePreset(1);if(st.mode!=pulse::look::CustomMode||st.active.name!="Graphite")return auiFail(__LINE__);
   ap.typeHexForTest("accent","#FF8800");if(st.active.accent!=Colour(0xffff8800)||ap.hexForTest("accent")!="#FF8800")return auiFail(__LINE__);
   ap.typeHexForTest("text","#202020");if(ap.notesForTest().isEmpty()||pulse::look::contrast(st.active.text,st.active.background)<4.5f)return auiFail(__LINE__);
   const auto keep=ap.hexForTest("panels");ap.typeHexForTest("panels","#12");if(ap.hexForTest("panels")!=keep)return auiFail(__LINE__);
   // Saved themes (in memory in tests): save, rename, delete; Graphite cannot be overwritten.
   if(ap.saveAsNamed("Graphite")||!ap.saveAsNamed("Stage Night")||ap.presetCountForTest()!=2)return auiFail(__LINE__);
   if(!ap.renameSelected("Stage Day")||st.custom.name!="Stage Day")return auiFail(__LINE__);
   // Export / import: Pulse Studio theme files only, colours only.
   auto dir=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-theme-test");dir.deleteRecursively();dir.createDirectory();
   auto out=dir.getChildFile("stage.json");if(!ap.exportTo(out)||!out.loadFileAsString().contains("pulse-studio-theme-1"))return auiFail(__LINE__);
   if(!ap.deleteSelected()||ap.presetCountForTest()!=1)return auiFail(__LINE__);
   if(!ap.importFrom(out)||ap.presetCountForTest()!=2||st.custom.accent!=Colour(0xffff8800))return auiFail(__LINE__);
   auto bad=dir.getChildFile("bad.json");bad.replaceWithText("{\"format\":\"other\",\"accent\":\"#00ff00\"}");if(ap.importFrom(bad)||!ap.messageForTest().startsWith("Not imported"))return auiFail(__LINE__);
   auto extra=dir.getChildFile("extra.json");extra.replaceWithText("{\"format\":\"pulse-studio-theme-1\",\"name\":\"Extra\",\"accent\":\"#112233\",\"script\":\"run me\"}");
   if(!ap.importFrom(extra)||st.custom.accent!=Colour(0xff112233)||st.custom.name!="Extra")return auiFail(__LINE__);
   auto evil=dir.getChildFile("evil.json");evil.replaceWithText("{\"format\":\"pulse-studio-theme-1\",\"accent\":\"javascript:1\"}");if(ap.importFrom(evil))return auiFail(__LINE__);
   dir.deleteRecursively();
   // Visual only: the engine state is untouched by every appearance change.
   if(engineFingerprintForTest()!=before)return auiFail(__LINE__);
   st.mode=saved.mode;st.custom=saved.custom;st.systemDark=saved.systemDark;ap.testThemes.clear();pulse::look::restoreLegacy(laf);if(!st.legacy)return auiFail(__LINE__);closeSettings();}
  // ---- Design freeze (owner 2026-12-18): the Main Mixer exactly as Figma 4:60, with every control still working.
  if(pulse::bridge::on()){setSize(1672,941);closeSettings();selectWorkspaceForCapture(2);inspectorShown=false;resized();
   // Figma Sections menu: no "View options" row; the same actions open from a right-click on Sections.
   {auto p=makeSectionsPanel();if(!p->actionsMenuOnly||p->actionsForMenu().empty())return auiFail(__LINE__);
    for(int i=0;i<p->rowCountForTest();++i)if(p->rowForTest(i)->getButtonText().startsWith("View options"))return auiFail(__LINE__);}
   // Header: Figma window buttons are the window's minimise / maximise / close areas; the rest of the bar moves the window.
   {using K=Component::WindowControlKind;auto at=[this](float x,float y){return windowControlAt(juce::Point<float>(x,y).roundToInt()+headerBar.getPosition());};
    const float w=(float)headerBar.getWidth();namespace A=pulse::figma::layout::headerAnchor;
    if(at(w-A::close_right+11.f,27.f)!=K::close||at(w-A::maximize_right+11.f,27.f)!=K::maximise||at(w-A::minimize_right+17.f,27.f)!=K::minimise)return auiFail(__LINE__);
    if(at(w-A::sections_right-40.f,27.f)!=K::caption||at(headerBar.sectionsButtonForTest().getBounds().getCentreX(),27.f)!=K::client)return auiFail(__LINE__);
    // Narrower than the Figma header (fallback layout): the window buttons stay, nothing overlaps them.
    for(int nw:{1360,1100,864}){setSize(nw,800);resized();const auto& hg=headerBar.figmaHeaderForTest();
     if(hg.close.isEmpty()||at((float)hg.close.getCentreX(),27.f)!=K::close||at((float)hg.maximize.getCentreX(),27.f)!=K::maximise||at((float)hg.minimize.getCentreX(),27.f)!=K::minimise)return auiFail(__LINE__);
     for(auto* c:headerBar.getChildren())if(c->isVisible()&&!c->getBounds().isEmpty()&&c->getRight()>hg.minimize.getCentreX()-(nw<1000?15:22))return auiFail(__LINE__);
     if(!headerBar.tempoMenuForTest().isVisible()||headerBar.tempoMenuForTest().getWidth()<100)return auiFail(__LINE__);}
    setSize(1672,941);resized();}
   // Master: M only (no "..."), the name opens the full Master; the inert pan knob is painted, not a control.
   {if(!mainMaster.figmaForTest()||mainMaster.moreShownForTest())return auiFail(__LINE__);
    const bool before=mainMaster.isExpanded();mainMaster.openFullFromTitle();if(mainMaster.isExpanded()==before)return auiFail(__LINE__);
    mainMaster.openFullFromTitle();if(mainMaster.isExpanded()!=before)return auiFail(__LINE__);resized();}
   // Fader caps at the Figma positions: share of travel for each design readout (within half a pixel of 225 px).
   {auto& g=strips[0]->gain;const double keep=g.getValue();
    const std::pair<double,double> caps[]={{-4.0,.73778},{-6.0,.56889},{-8.1,.49778},{-12.0,.35111}};
    for(auto [db,share]:caps){if(std::abs(g.valueToProportionOfLength(db)-share)>.5/225.0)return auiFail(__LINE__);if(std::abs(g.proportionOfLengthToValue(share)-db)>.06)return auiFail(__LINE__);}
    g.setValue(-6.0,sendNotificationSync);if(std::abs(Decibels::gainToDecibels(strips[0]->c.gain.load())-(-6.0f))>.05f)return auiFail(__LINE__);   // the engine still gets the dB value
    g.setValue(keep,sendNotificationSync);
    auto& m=mainMaster.faderSliderForTest();if(std::abs(m.valueToProportionOfLength(-4.2)-pulse::bridge::masterCapShare())>.5/225.0)return auiFail(__LINE__);}
   // Typeface: the embedded Inter 3.19 (not an installed font) lays text out exactly as Figma. Ink widths in px come from
   // the glyph outlines of the design's own text layers.
   {struct Ink{const char* text;float px;bool semibold;float width;};
    const Ink inks[]={{"Pulse Studio",23.f,true,136.258f},{"Sunday Service Mix",18.f,false,165.566f},{"00:00:00:00",21.f,false,119.844f},{"120.00 BPM",20.f,false,109.527f},
     {"Sections",16.f,false,63.628f},{"Mixer sections",18.f,true,125.291f},{"Input / Output",16.f,false,103.273f},{"Kick",17.f,false,32.711f},{"-6.0 dB",16.f,false,53.598f},{"M",16.f,false,11.409f}};
    for(const auto& k:inks){const Font f=pulse::bridge::font(pulse::bridge::Text{k.px,k.semibold});GlyphArrangement ga;ga.addLineOfText(f,k.text,0.f,0.f);Path path;ga.createPath(path);
     if(std::abs(path.getBounds().getWidth()-k.width)>.1f){Logger::writeToLog("ink width "+String(k.text)+" "+String(path.getBounds().getWidth(),3)+" Figma "+String(k.width,3));return auiFail(__LINE__);}}
    if(pulse::fonts::sans(false)->getName()!="Inter")return auiFail(__LINE__);}
   // Half-pixel boxes and text: M / S / R keep Figma's half-pixel box inside whole-pixel bounds (the box still takes the
   // clicks), and the strip name and readout draw as Figma-placed text.
   {auto* s=strips[0];auto mf=pulse::bridge::exactRect(s->mute);
    if(!s->mute.getProperties().contains("pulseFigmaRect")||std::abs((float)s->mute.getX()+mf.getX()-s->figmaGeom.muteF.getX())>.01f||std::abs((float)s->mute.getY()+mf.getY()-s->figmaGeom.muteF.getY())>.01f)return auiFail(__LINE__);
    if(std::abs(mf.getWidth()-s->figmaGeom.muteF.getWidth())>.01f)return auiFail(__LINE__);
    if(!s->mute.getLocalBounds().toFloat().contains(mf))return auiFail(__LINE__);
    if(!s->name.getProperties().contains("pulseFigmaText")||!s->readout.getProperties().contains("pulseFigmaText"))return auiFail(__LINE__);}
  }
  prefs.deleteFile();sectionsFileOverride=File();return true;}
