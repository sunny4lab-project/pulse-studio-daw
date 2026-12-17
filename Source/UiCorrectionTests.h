// Phase 4A.1 Main Mixer visual correction regression group (docs/PHASE4A1_MIXER_REFINEMENT.md). Included inside
// class Main (Main.cpp), after UiAudit.h, whose layout checks it reuses. Scope: the Main Mixer page only.
 bool uicFail(int line){return pulse::testFailure("UiCorrectionTests.h",line);}
 // 1. Strip A stays the default until the owner confirms Design C; both A and C keep the Right drawer layout, the
 //    insert list and the same fader travel on channel and bus strips.
 // 2. At every audited screen size and display scale (logical window as for a maximized window) the Mixer page has
 //    no overlapping, clipped, collapsed or unreachable controls and its toolbar keeps whole labels.
 // 3. The strip-width buttons exist only on the Mixer; the Mixer toolbar wraps instead of hiding buttons, and its
 //    buttons still drive the engine-facing state (bank, width, inspector).
 // 5. Owner, 2026-12-17: the compact Main Master shows no LUFS, true-peak or output text (expanded view only), and
 //    navigation starts collapsed to icons when no preference is saved.
 // 4. With 28, 48 and 64 channels the last channel strip can be scrolled into view and the pinned Main Stereo
 //    Master stays visible.
 bool testUiCorrection(){
  const int sidebarAtStart=sidebarMode;
  // Approved UI (design/approved-ui, contract change): the approved strip (style 4) is the default and supersedes the
  // strip A / Design C question; styles 1 and 3 stay selectable for comparison. Inserts are a Section (shown here).
  if(stripStyle!=4||mixerLayout!=1)return uicFail(__LINE__);
  if(!prepareArrangementSampleForCapture()||!growMixerForCapture(24)||!prepareStripStyleSample())return uicFail(__LINE__);
  const auto sections0=mainSections;persistSections=false;mainSections.inserts=true;applyStripSections();
  for(int style:{1,3,4}){setStripStyleForCapture(style);applyStripSections();setSize(1920,1009);selectSidebarForCapture(0);selectWorkspaceForCapture(2);
   for(auto* s:strips)if(s->style!=style||!s->inserts.isVisible())return uicFail(__LINE__);
   const auto f0=strips[0]->gain.getBounds();
   mixerBank=2;resized();
   for(int b=0;b<outputStrips.size()-1;++b){auto* o=outputStrips[b];if(o->isVisible()&&(o->faderBoundsForTest().getHeight()!=f0.getHeight()||o->faderBoundsForTest().getY()!=f0.getY())){
    pulse::testLogLine("style "+String(style)+" bus fader "+o->faderBoundsForTest().toString()+" vs channel "+f0.toString());return uicFail(__LINE__);}}
   mixerBank=0;resized();}
  setStripStyleForCapture(4);mainSections=sections0;applyStripSections();
  const std::array<std::pair<int,int>,5> screens{{{864,648},{1280,720},{1366,768},{1920,1080},{2560,1440}}};
  std::vector<UiFinding> findings;
  for(auto [sw,sh]:screens)for(int pct:{100,125,150}){
   const float scale=(float)pct/100.f;const int lw=roundToInt((float)sw/scale),lh=roundToInt(((float)sh-71.f*scale)/scale);
   setSize(lw,lh);selectSidebarForCapture(lw>=1360?0:1);
   for(int w=0;w<=WorkspaceManager::count+1;++w){selectWorkspaceForCapture(w);
    const String page=w<WorkspaceManager::count?String(WorkspaceManager::names[(size_t)w]):String(w);
    // 3: the width buttons belong to the Mixer only.
    for(auto* b:{&widthCompact,&widthStandard,&widthExpanded})if(b->isVisible()&&w!=2){pulse::testLogLine("width button on "+page);return uicFail(__LINE__);}
    if(w!=2)continue;
    for(int bank=0;bank<3;++bank){mixerBank=bank;resized();uiaCheck(findings,UiFinding{String(sw)+"x"+String(sh),String(pct)+"%",page+" bank "+String(bank),{},{},{}});}
    mixerBank=0;resized();
    for(auto* b:{&inputsBank,&busesBank,&allBank,&channelAdd,&aiMixButton,&rackButton,&dcaButton,&inspectorToggle,&widthCompact,&widthStandard,&widthExpanded})
     if(b->isVisible()&&(b->getWidth()<30||b->getHeight()<16)){pulse::testLogLine("Mixer toolbar button "+b->getButtonText()+" "+b->getBounds().toString()+" at "+String(sw)+"x"+String(sh)+" "+String(pct)+"%");return uicFail(__LINE__);}}}
  int bad=0;
  for(auto& f:findings){
   const bool layout=f.kind=="overlap"||f.kind=="clipped"||f.kind=="collapsed"||f.kind=="outside";
   const bool toolbar=f.kind=="truncated"&&(f.path.contains("'Inputs'")||f.path.contains("'Buses'")||f.path.contains("'+ Channel'")||f.path.contains("'All'"));
   if(layout||toolbar){++bad;if(bad<=20)pulse::testLogLine(f.size+" "+f.scale+" "+f.page+": "+f.kind+" "+f.path+" ("+f.detail+")");}}
  pulse::testLogLine(String((int)findings.size())+" Mixer audit notes over 15 size/scale layouts x 3 banks; layout or toolbar faults: "+String(bad));
  if(bad>0)return uicFail(__LINE__);
  // 3 (approved UI): the toolbar buttons moved into Sections; every one still drives the same state from the menu.
  setSize(691,461);selectSidebarForCapture(1);selectWorkspaceForCapture(2);
  for(auto* b:{&inputsBank,&busesBank,&allBank,&channelAdd,&aiMixButton,&rackButton,&dcaButton,&inspectorToggle,&widthCompact,&widthStandard,&widthExpanded})
   if(b->isVisible()){pulse::testLogLine("approved Mixer still shows toolbar button "+b->getButtonText());return uicFail(__LINE__);}
  {auto panel=makeSectionsPanel();auto act=[&](const String& label){for(int k=0;k<panel->actionCountForTest();++k)if(panel->actionLabelForTest(k)==label)return panel->runActionForTest(k);return false;};
   auto item=[&](const String& label)->Button*{for(int k=0;k<panel->rowCountForTest();++k)if(auto* r=panel->rowForTest(k);r!=nullptr&&r->getButtonText()==label)return r;return nullptr;};
   if(!act("Buses only")||mixerBank!=1)return uicFail(__LINE__);
   auto* returns=item("Returns");if(returns==nullptr)return uicFail(__LINE__);mixerBank=0;returns->onClick();if(mixerBank!=2)return uicFail(__LINE__);returns->onClick();if(mixerBank!=0)return uicFail(__LINE__);
   if(!act("Standard strips")||stripWidthMode!=1)return uicFail(__LINE__);
   if(!act("Expanded strips")||stripWidthMode!=2)return uicFail(__LINE__);
   if(!act("Compact strips")||stripWidthMode!=0)return uicFail(__LINE__);
   auto* insp=item("Inspector");if(insp==nullptr)return uicFail(__LINE__);
   const bool inspector=inspectorShown;insp->onClick();if(inspectorShown==inspector)return uicFail(__LINE__);insp->onClick();if(inspectorShown!=inspector)return uicFail(__LINE__);}
  const int width=1;setMixerWidth(width,false);
  // 4: 28, 48 and 64 channels scroll; the master stays pinned.
  for(int n:{28,48,64}){if(!growMixerForCapture(n))return uicFail(__LINE__);
   for(int mode=0;mode<3;++mode){setMixerWidth(mode,false);setSize(1366,697);selectSidebarForCapture(1);selectWorkspaceForCapture(2);mixerBank=0;resized();
    auto* last=strips.getLast();auto* master=&mainMaster;
    if(last==nullptr||master==nullptr||!(master->isVisible()&&master->getWidth()>40))return uicFail(__LINE__);
    const auto pinned=master->getBounds();if(pinned.intersects(view.getBounds()))return uicFail(__LINE__);
    view.setViewPosition(view.getViewedComponent()->getWidth(),0);
    const auto inView=view.getLocalArea(last,last->getLocalBounds());
    if(!view.getLocalBounds().contains(inView)||master->getBounds()!=pinned||!master->isVisible()){pulse::testLogLine(String(n)+" channels, width "+String(mode)+": last strip "+inView.toString()+" view "+view.getLocalBounds().toString());return uicFail(__LINE__);}
    view.setViewPosition(0,0);}}
  // 5: compact master and collapsed navigation default.
  setSize(1920,1009);selectWorkspaceForCapture(2);mainMaster.setExpanded(false);resized();
  if(mainMaster.showsLoudnessTextForTest())return uicFail(__LINE__);
  mainMaster.setExpanded(true);resized();if(!mainMaster.showsLoudnessTextForTest())return uicFail(__LINE__);mainMaster.setExpanded(false);resized();
  if(sidebarAtStart!=1)return uicFail(__LINE__);   // Main(false) has no saved preference: the default applies
  setMixerWidth(width,false);persistSections=true;return true;}
