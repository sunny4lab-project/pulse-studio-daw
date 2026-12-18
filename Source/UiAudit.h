// Phase 4A.1 UI audit (docs/PHASE4A1_UI_AUDIT.md). Included inside class Main (Main.cpp).
//
// --audit-ui <folder> [sizes] [scales]: for every screen size (default 864x648, 1280x720, 1366x768, 1920x1080,
// 2560x1440) and Windows display scale (default 100, 125, 150 %), lays the window out the way a maximized window
// is laid out on that screen at that scale (logical size = (screen - 40 px taskbar - 31 px title bar) / scale),
// renders every workspace at the physical pixel size, and checks the live component tree:
//  - collapsed: a visible control narrower or lower than 4 px;
//  - clipped: a visible control cut by an ancestor that does not scroll (more than 2 % hidden);
//  - outside: a control inside a scrolling view but outside the scrolled content (unreachable);
//  - overlap: two visible controls or text labels overlapping by more than 2 px each way;
//  - truncated: label or button text that JUCE has to end with "..." (wider than the space at 70 % squeeze);
//  - squeezed: text compressed horizontally to fit (informational).
// Text the pages paint themselves (meters, scales, cards) is not a component and is checked on the screenshots.
// The report (ui-audit.md, ui-audit.csv) lists every finding with the workspace, size, scale and component path.
 struct UiFinding{String size,scale,page,kind,path,detail;};
 static bool uiaInteractive(Component* c){
  return dynamic_cast<Button*>(c)||dynamic_cast<Slider*>(c)||dynamic_cast<ComboBox*>(c)||dynamic_cast<TextEditor*>(c)||dynamic_cast<ListBox*>(c);}
 static String uiaText(Component* c){
  if(auto* b=dynamic_cast<Button*>(c))return b->getButtonText();
  if(auto* l=dynamic_cast<Label*>(c))return l->getText();
  if(auto* x=dynamic_cast<ComboBox*>(c))return x->getText();
  return {};}
 static String uiaName(Component* c){
  String type=typeid(*c).name();type=type.fromLastOccurrenceOf("::",false,false).fromLastOccurrenceOf(" ",false,false);
  String s=type;const auto id=c->getComponentID(),name=c->getName(),text=uiaText(c);
  if(name.isNotEmpty())s<<" '"<<name.substring(0,40)<<"'";else if(id.isNotEmpty())s<<" #"<<id;
  if(text.isNotEmpty())s<<" \""<<text.replaceCharacters("\n\r","  ").substring(0,40)<<"\"";
  if(auto* b=dynamic_cast<Button*>(c);b&&text.isEmpty()&&b->getTooltip().isNotEmpty())s<<" ("<<b->getTooltip().substring(0,40)<<")";
  return s;}
 static String uiaPath(Component* c,Component* root){
  StringArray parts;for(auto* p=c;p&&p!=root;p=p->getParentComponent()){String t=typeid(*p).name();t=t.fromLastOccurrenceOf("::",false,false).fromLastOccurrenceOf(" ",false,false);if(p!=c)parts.insert(0,t);}
  parts.add(uiaName(c));return parts.joinIntoString(" > ");}
 static float uiaWidth(const Font& f,const String& t){GlyphArrangement g;g.addLineOfText(f,t,0,0);return g.getBoundingBox(0,-1,true).getWidth();}
 // How JUCE would draw this text: needed width against the space it has. 0 fits, 1 squeezed, 2 truncated.
 static int uiaTextFit(Component* c,String& detail){
  if(auto* l=dynamic_cast<Label*>(c)){
   if(l->isBeingEdited()||l->getText().isEmpty())return 0;
   const auto f=l->getLookAndFeel().getLabelFont(*l);const auto area=l->getBorderSize().subtractedFrom(l->getLocalBounds());
   if(area.getWidth()<=0)return 0;
   const int lines=std::max(1,(int)((float)area.getHeight()/std::max(1.f,f.getHeight())));
   const float need=uiaWidth(f,l->getText().replaceCharacters("\n"," "));float scale=l->getMinimumHorizontalScale();if(scale<=0)scale=Font::getDefaultMinimumHorizontalScaleFactor();
   const float room=(float)area.getWidth()*(float)lines;
   detail="needs "+String(need,0)+" px, has "+String(area.getWidth())+" px x "+String(lines)+" line"+(lines>1?"s":"");
   if(lines==1&&l->getText().containsChar('\n'))return 0;
   if(need*scale>room+1.f)return 2;if(need>room+1.f)return 1;return 0;}
  if(auto* b=dynamic_cast<TextButton*>(c)){
   if(dynamic_cast<ConsoleLook*>(&b->getLookAndFeel())==nullptr)return 0;   // its own look draws the text (navigation rail): see the screenshots
   const auto text=b->getButtonText();if(text.isEmpty()||text.containsChar('\n'))return 0;
   const int w=b->getWidth(),h=b->getHeight();
   if(b->getProperties().contains("insertState")){const auto f=Font(jlimit(9.f,11.f,h*.55f));const float need=uiaWidth(f,(int)b->getProperties()["insertState"]==0?String("+ Insert"):text),room=(float)w-12.f;detail="needs "+String(need,0)+" px, has "+String(room,0)+" px";return need*.8f>room+1.f?2:need>room+1.f?1:0;}
   const auto f=b->getLookAndFeel().getTextButtonFont(*b,h);
   if(text.length()<=2&&w<30){const float need=uiaWidth(f,text);detail="needs "+String(need,0)+" px, has "+String(w)+" px";return need>(float)w+1.f?2:0;}
   const float yIndent=jmin(4.f,(float)h*.3f),corner=(float)jmin(h,w)*.45f;const float fh=(float)roundToInt(f.getHeight()*.6f);
   const float left=jmin(fh,2.f+corner/(b->isConnectedOnLeft()?4.f:2.f)),right=jmin(fh,2.f+corner/(b->isConnectedOnRight()?4.f:2.f));
   const float room=(float)w-left-right;if(room<=0)return 2;
   const bool twoLines=text.containsChar(' ')&&(float)h-2*yIndent>=2.f*f.getHeight()*.8f;
   const float need=uiaWidth(f,text);detail="needs "+String(need,0)+" px, has "+String(room,0)+" px"+(twoLines?" x 2 lines":"");
   if(need*Font::getDefaultMinimumHorizontalScaleFactor()>room*(twoLines?2.f:1.f)+1.f)return 2;if(need>room+1.f)return 1;return 0;}
  return 0;}
 static bool uiaScrolls(Component* c){return dynamic_cast<Viewport*>(c)!=nullptr||dynamic_cast<ListBox*>(c)!=nullptr;}
 struct UiaItem{Component* c;Rectangle<int> r,visible;bool scrolled;};
 void uiaCollect(Component* c,Component* root,Rectangle<int> clip,bool scrolled,std::vector<UiaItem>& out,std::vector<UiFinding>& f,const UiFinding& at){
  if(c!=root&&!c->isVisible())return;   // the preview window itself is never put on screen
  const auto r=root->getLocalArea(c,c->getLocalBounds());const auto visible=r.getIntersection(clip);
  const bool interactive=uiaInteractive(c);const bool text=dynamic_cast<Label*>(c)&&uiaText(c).isNotEmpty();
  if((interactive||text)&&visible.isEmpty()&&!scrolled)return;   // wholly out of view of a non-scrolling parent: checked as clipped below
  if((interactive||text)&&!visible.isEmpty()){   // covered by a later sibling (another page on top): not on screen
   const auto centre=visible.getCentre();Component* top=root;
   for(int i=root->getNumChildComponents();--i>=0;){auto* k=root->getChildComponent(i);if(k->isVisible()&&k->getBounds().contains(centre)){if(auto* hit=k->getComponentAt(centre-k->getPosition())){top=hit;break;}}}
   const bool shown=top==c||(top&&(c->isParentOf(top)||top->isParentOf(c)));
   if(!shown)return;}
  if(interactive||text){
   out.push_back({c,r,visible,scrolled});
   auto add=[&](const String& kind,const String& detail){auto x=at;x.kind=kind;x.path=uiaPath(c,root);x.detail=detail;f.push_back(x);};
   if(interactive&&(c->getWidth()<4||c->getHeight()<4))add("collapsed",String(c->getWidth())+" x "+String(c->getHeight())+" px");
   else if(!scrolled&&(double)visible.getWidth()*visible.getHeight()<.98*(double)r.getWidth()*r.getHeight())add("clipped",String(100-(int)(100.0*visible.getWidth()*visible.getHeight()/std::max(1.0,(double)r.getWidth()*r.getHeight())))+" % hidden");
   String d;const int fit=uiaTextFit(c,d);if(fit==2)add("truncated",d);else if(fit==1)add("squeezed",d);
   if(dynamic_cast<ComboBox*>(c)||dynamic_cast<Slider*>(c))return;   // their own children are parts of one control
  }
  const bool scrolls=uiaScrolls(c);
  Rectangle<int> inner=clip.getIntersection(r);
  if(auto* v=dynamic_cast<Viewport*>(c)){
   if(auto* content=v->getViewedComponent()){const auto cr=root->getLocalArea(content,content->getLocalBounds());
    for(auto* child:content->getChildren())if(child->isVisible()&&(uiaInteractive(child))){const auto rr=root->getLocalArea(child,child->getLocalBounds());
     if(!cr.contains(rr.getCentre())){auto x=at;x.kind="outside";x.path=uiaPath(child,root);x.detail="outside its scrolling content";f.push_back(x);}}}}
  for(auto* child:c->getChildren()){
   // PH12-02 page scroll: a short window lays the page out taller and moves it under the fixed bars, so the window
   // edge is a scroll edge for page content (its overlaps with the bars are reported as "under fixed bar").
   const bool pageContent=c==root&&pageScrollForTest()>=0&&child!=&headerBar&&child!=&statusBar&&child!=&navigationRail&&child!=&pageScroll;
   uiaCollect(child,root,pageContent?Rectangle<int>(-100000,-100000,200000,200000):inner,scrolled||scrolls,out,f,at);}}   // inside a scrolling view: only what is in view is compared
 static bool uiaAncestor(Component* a,Component* b){for(auto* p=b->getParentComponent();p;p=p->getParentComponent())if(p==a)return true;return false;}
 void uiaCheck(std::vector<UiFinding>& f,const UiFinding& at){
  std::vector<UiaItem> items;uiaCollect(this,this,getLocalBounds(),false,items,f,at);
  for(size_t i=0;i<items.size();++i)for(size_t j=i+1;j<items.size();++j){
   auto& a=items[i];auto& b=items[j];if(a.visible.isEmpty()||b.visible.isEmpty())continue;
   const auto x=a.visible.getIntersection(b.visible);if(x.getWidth()<=2||x.getHeight()<=2)continue;
   if(uiaAncestor(a.c,b.c)||uiaAncestor(b.c,a.c))continue;
   const auto pa=uiaPath(a.c,this),pb=uiaPath(b.c,this);
   if((dynamic_cast<ListBox*>(a.c)&&pb.contains("EmptyState"))||(dynamic_cast<ListBox*>(b.c)&&pa.contains("EmptyState")))continue;   // an empty list's call to action sits on the list by design
   auto fixedBar=[this](Component* c){return headerBar.isParentOf(c)||statusBar.isParentOf(c)||navigationRail.isParentOf(c);};
   const bool underBar=pageScrollForTest()>=0&&(fixedBar(a.c)!=fixedBar(b.c));   // PH12-02: a short window scrolls the page under the fixed bars
   auto y=at;y.kind=underBar?"under fixed bar (page scrolls)":"overlap";y.path=uiaPath(a.c,this)+"  <>  "+uiaPath(b.c,this);y.detail=String(x.getWidth())+" x "+String(x.getHeight())+" px";f.push_back(y);}}
 bool auditUi(const File& folder,const StringArray& sizes,const Array<int>& scales){
  folder.createDirectory();PNGImageFormat png;bool ok=prepareArrangementSampleForCapture();
  ok=growMixerForCapture(24)&&ok;ok=prepareStripStyleSample()&&ok;   // a populated Main and Broadcast mixer with inserts
  std::vector<UiFinding> findings;StringArray pages;
  for(auto& item:sizes){auto wh=StringArray::fromTokens(item,"x","");if(wh.size()!=2)continue;const int sw=wh[0].getIntValue(),sh=wh[1].getIntValue();
   for(const int pct:scales){const float scale=(float)pct/100.f;
    const int lw=roundToInt((float)sw/scale),lh=roundToInt(((float)sh-71.f*scale)/scale);
    setSize(lw,lh);selectSidebarForCapture(lw>=1360?0:1);
    for(int w=0;w<=WorkspaceManager::count+1;++w){selectWorkspaceForCapture(w);
     const String name=w<WorkspaceManager::count?String(WorkspaceManager::names[(size_t)w]):w==WorkspaceManager::count?String("Plugin rack"):String("Mastering panel");
     const UiFinding at{item,String(pct)+"%",name,{},{},{}};
     const auto before=findings.size();uiaCheck(findings,at);
     auto shot=[&](const String& suffix){auto img=createComponentSnapshot(getLocalBounds(),true,scale);
      auto file=folder.getChildFile(item+"@"+String(pct)+"-"+String(w).paddedLeft('0',2)+"-"+File::createLegalFileName(name).replaceCharacter(' ','-')+suffix+".png");file.deleteFile();
      auto s=file.createOutputStream();ok=s!=nullptr&&png.writeImageToStream(img,*s)&&ok;};
     shot({});
     if(pageScrollForTest()>=0){scrollPageForTest(10000);uiaCheck(findings,UiFinding{item,String(pct)+"%",name+" (scrolled)",{},{},{}});shot("-scrolled");scrollPageForTest(-10000);}
     pages.add(item+"@"+String(pct)+" "+name+": "+String((int)(findings.size()-before)));
     if(w==2||w==6){   // collapsible panels: the Channel Inspector drawer and the expanded masters
      showInspectorForCapture(true);expandMastersForCapture(true);selectWorkspaceForCapture(w);
      uiaCheck(findings,UiFinding{item,String(pct)+"%",name+" (inspector and master expanded)",{},{},{}});shot("-expanded");
      showInspectorForCapture(false);expandMastersForCapture(false);selectWorkspaceForCapture(w);}}}}
  // Report.
  std::map<String,int> byKind;for(auto& x:findings)++byKind[x.kind];
  String md="# UI audit\n\nSizes: "+sizes.joinIntoString(", ")+". Scales: ";for(int s:scales)md<<s<<"% ";md<<"\n\n| Kind | Findings |\n| --- | --- |\n";
  for(auto& [k,n]:byKind)md<<"| "<<k<<" | "<<n<<" |\n";
  md<<"\n## Findings\n\n| Size | Scale | Workspace | Kind | Component | Detail |\n| --- | --- | --- | --- | --- | --- |\n";
  String csv="size,scale,workspace,kind,component,detail\n";
  auto q=[](const String& s){return "\""+s.replace("\"","\"\"")+"\"";};
  for(auto& x:findings){md<<"| "<<x.size<<" | "<<x.scale<<" | "<<x.page<<" | "<<x.kind<<" | "<<x.path.replace("|","/")<<" | "<<x.detail<<" |\n";csv<<q(x.size)<<","<<q(x.scale)<<","<<q(x.page)<<","<<q(x.kind)<<","<<q(x.path)<<","<<q(x.detail)<<"\n";}
  ok=folder.getChildFile("ui-audit.md").replaceWithText(md)&&ok;ok=folder.getChildFile("ui-audit.csv").replaceWithText(csv)&&ok;
  return ok;}
 // Audio callback timing while the interface repaints: the same synthetic device and channel count, the message
 // thread idle against the message thread rendering every workspace as fast as it can.
 String auditCallbackUnderUi(int channels,int block,double seconds){
  {const ScopedValueSetter<bool> busy(productionBusy,true);while(e.channelCount()<channels)if(!e.addChannels(std::vector<int>(1,-1)))break;}
  for(int i=strips.size();i<e.channelCount();++i)appendStrip(i);topologyChanged();
  setSize(1840,1009);selectSidebarForCapture(0);
  pulse::bench::SyntheticDevice device(48000,block,2,2);e.audioDeviceAboutToStart(&device);
  auto run=[&](bool paint){
   std::atomic<bool> done{false};std::vector<double> ms;ms.reserve((size_t)(seconds*48000/block)+16);
   std::thread audio([&]{std::vector<float> in0(block,0.f),in1(block,0.f),l(block),r(block);const float* ins[2]{in0.data(),in1.data()};float* outs[2]{l.data(),r.data()};
    const double period=(double)block/48000.0;auto next=std::chrono::steady_clock::now();const auto end=next+std::chrono::duration<double>(seconds);
    while(std::chrono::steady_clock::now()<end){const auto t0=std::chrono::steady_clock::now();e.audioDeviceIOCallbackWithContext(ins,2,outs,2,block,{});
     ms.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count());
     next+=std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(period));std::this_thread::sleep_until(next);}
    done=true;});
   int frames=0;
   while(!done){if(paint){selectWorkspaceForCapture(frames%(WorkspaceManager::count+2));timerCallback();auto img=createComponentSnapshot(getLocalBounds(),true,1.5f);++frames;}else Thread::sleep(5);}
   audio.join();std::sort(ms.begin(),ms.end());
   auto pct=[&](double p){return ms.empty()?0.0:ms[std::min(ms.size()-1,(size_t)(p*(double)ms.size()))];};
   const double deadline=1000.0*block/48000.0;const auto misses=std::count_if(ms.begin(),ms.end(),[&](double v){return v>deadline;});
   return String(paint?"UI rendering":"UI idle")+": "+String((int)ms.size())+" callbacks, p50 "+String(pct(.5),4)+" ms, p99 "+String(pct(.99),4)+" ms, p99.9 "+String(pct(.999),4)+" ms, max "+String(ms.empty()?0.0:ms.back(),4)+" ms, deadline misses "+String((int)misses)+(paint?", "+String(frames)+" full-window renders at 150 %":String());};
  const auto idle=run(false),busy=run(true);
  e.audioDeviceStopped();
  return String(channels)+" channels, "+String(block)+"-frame blocks, 48 kHz, "+String(seconds,0)+" s each\n"+idle+"\n"+busy+"\n";}
 // Phase 4A.1 Main Mixer refinement: the Main Mixer with strip A (default) and Design C at 28, 48 and 64 channels,
 // in the Compact, Standard and Expanded widths, scrolled to the start and the end, with and without the Inspector.
 bool captureMixerRefinement(const File& folder){
  folder.createDirectory();PNGImageFormat png;bool ok=prepareArrangementSampleForCapture();ok=prepareStripStyleSample()&&ok;
  const int width0=stripWidthMode,style0=stripStyle;
  auto save=[&](const String& name,float scale){auto img=createComponentSnapshot(getLocalBounds(),true,scale);auto file=folder.getChildFile(name+".png");file.deleteFile();
   auto s=file.createOutputStream();ok=s!=nullptr&&png.writeImageToStream(img,*s)&&ok;};
  for(int n:{28,48,64}){ok=growMixerForCapture(n)&&ok;ok=prepareStripStyleSample()&&ok;
   for(int style:{1,3})for(int mode=0;mode<3;++mode){setStripStyleForCapture(style);setMixerWidth(mode,false);
    const String tag=String(style==1?"A":"C")+"-"+String(n)+"ch-"+pulse::strip::widthName(mode);
    for(auto [w,h,label]:{std::tuple<int,int,const char*>{1920,1009,"1920x1080"},{1366,697,"1366x768"}}){
     setSize(w,h);selectSidebarForCapture(1);selectWorkspaceForCapture(2);mixerBank=0;   // 4A.1 default: navigation collapsed
     showInspectorForCapture(false);resized();timerCallback();
     save(String(label)+"-"+tag,1.f);
     view.setViewPosition(view.getViewedComponent()->getWidth(),0);save(String(label)+"-"+tag+"-end",1.f);view.setViewPosition(0,0);
     if(mode==1){showInspectorForCapture(true);timerCallback();save(String(label)+"-"+tag+"-inspector",1.f);showInspectorForCapture(false);}}}}
  setStripStyleForCapture(style0);setMixerWidth(width0,false);return ok;}
 // Approved UI (design/approved-ui): --capture-approved <folder> [--appearance graphite|midnight|silver]
 // Renders each implemented screen at the design size (1672 x 941 client area) with the same demonstration content as the
 // approved images (channel names, fader positions, M / S / R states; meters from fixed preview levels, never from
 // audio). Files: <screen>.png, <screen>-sections.png (Sections menu open) where the design shows it.
 bool prepareApprovedSample(){
  if(watchDevices)return false;
  // Lit meter segments per column (left, right) as Figma 4:60 draws them; the preview level sits in the middle of that segment.
  struct Row{const char* name;float db;std::uint32_t colour;bool solo,arm;int litL,litR;};
  const Row rowsMain[]={{"Kick",-6.f,0xff4c98f1,false,false,12,16},{"Snare",-5.2f,0xffa77ae7,true,false,11,15},{"Toms",-8.1f,0xff8b80d9,false,false,14,14},{"Bass",-4.f,0xff4b91e6,false,false,15,14},
   {"Keys",-7.3f,0xff64c5ca,false,true,13,17},{"Guitar",-8.8f,0xff62c8d0,false,false,15,15},{"Lead",-6.1f,0xffb494f0,true,false,12,16},{"BGV 1",-9.4f,0xffe77cc1,false,false,15,15},
   {"BGV 2",-9.6f,0xffeb7cc2,false,false,16,16},{"Pastor",-5.8f,0xfff18e68,false,true,12,16},{"Music",-6.5f,0xfff4d543,false,false,13,17},{"FX Return",-12.f,0xffaf9bdf,false,false,13,14}};   // colours: Figma 4:120 per strip
  auto levelForLit=[](int lit){return Decibels::decibelsToGain(((float)lit-.5f)/22.f*60.f-60.f);};   // pulse::bridge::litFor: 22 segments over -60..0 dB
  while(e.channelCount()<12)if(!e.addChannel())return false;
  rebuildStrips();if(strips.size()<12)return false;
  for(int i=0;i<12;++i){auto* s=strips[i];const auto& r=rowsMain[i];s->name.setText(r.name,dontSendNotification);s->gain.setValue(r.db,sendNotificationSync);s->pan.setValue(0.0,sendNotificationSync);
   s->c.automaticColour=false;s->c.customColour=r.colour;s->c.solo=r.solo;s->c.recordArm=r.arm;s->c.mute=false;s->c.postL=levelForLit(r.litL);s->c.postR=levelForLit(r.litR);s->c.peak=std::max(s->c.postL.load(),s->c.postR.load());s->c.postPeak=s->c.peak.load();s->arm.setToggleState(r.arm,dontSendNotification);s->solo.setToggleState(r.solo,dontSendNotification);}
  e.masterLeft=levelForLit(15);e.masterRight=levelForLit(14);mainMaster.setFaderForTest(-4.2f);   // Figma master 4:1005: 15 and 14 lit
  projectName="Sunday Service Mix";topologyChanged();
  if(!e.transport.isPlaying())e.transport.setPosition(0.0);   // Figma 4:77 shows 00:00:00:00 (an earlier arrangement sample leaves the playhead at 32 s)
  for(auto* s:strips){s->refreshDisplay();s->repaint();}return true;}
 // Arrangement sample of the approved image: ten tracks linked to the sample channels, audio clips from generated
 // tones written to <folder>/sample-audio (capture only), Keys and Music as MIDI parts. Gains as in the image.
 bool prepareApprovedArrangementSample(const File& folder){
  {const float lv[]={.62f,.55f,.72f,.52f,.60f,.66f,.48f,.56f,.60f,.55f};arrangementMix.captureLevels.clear();for(float v:lv)arrangementMix.captureLevels.push_back({v*.45f,v*.42f});}
  if(watchDevices)return false;auto dir=folder.getChildFile("sample-audio");dir.createDirectory();
  struct T{const char* name;int channel;float db;int kind;double from,to;};   // kind: 0 kick 1 snare 2 bass 3 midi 4 strum 5 phrase
  const T rows[]={{"Kick",0,-6.f,0,0.,112.},{"Snare",1,-5.2f,1,1.,114.},{"Bass",3,-4.f,2,0.,114.},{"Keys",4,-7.3f,3,4.,110.},{"Guitar",5,-8.8f,4,1.,114.},
   {"Lead",6,-6.1f,5,8.,116.},{"BGV 1",7,-9.4f,5,44.,116.},{"BGV 2",8,-9.6f,5,46.,116.},{"Pastor",9,-5.8f,5,8.,116.},{"Music",10,-6.5f,3,3.,116.}};
  constexpr double rate=8000.0;WavAudioFormat wav;pulse::TimelineSession s;juce::Random rnd(7);
  for(const auto& r:rows){pulse::TimelineTrack t;t.name=r.name;t.gain=Decibels::decibelsToGain(r.db);if(juce::isPositiveAndBelow(r.channel,e.channelCount()))t.channelUid=e.ch[r.channel].uid;
   if(r.kind==3){for(double at=r.from;at<r.to;at+=.5)t.notes.push_back({(pulse::Frame)(at*pulse::timelineRate),(pulse::Frame)(.42*pulse::timelineRate),60+((int)(at*2)%7)*2-(r.channel==10?12:0),.7f});}
   else{const double len=r.to-r.from;AudioBuffer<float> b(1,(int)(len*rate));auto* d=b.getWritePointer(0);
    for(int i=0;i<b.getNumSamples();++i){const double t0=i/rate,beat=std::fmod(t0,.5),bar=std::fmod(t0,2.0);float v=0.f;
     switch(r.kind){case 0:v=(float)(std::exp(-beat*18.0)*std::sin(2*MathConstants<double>::pi*55*t0));break;
      case 1:v=(float)((std::fmod(t0+.5,1.0)<.5?std::exp(-std::fmod(t0+.5,1.0)*22.0):0.0)*(rnd.nextFloat()*2-1));break;
      case 2:v=(float)((.55+.4*std::sin(bar*3.1))*std::sin(2*MathConstants<double>::pi*82*t0)*(std::fmod(t0,63.)<62.?1.:.0));break;
      case 4:v=(float)((.35+.3*std::exp(-std::fmod(t0,.25)*9.0))*(rnd.nextFloat()*2-1));break;
      default:{const double phrase=std::fmod(t0,4.0);v=(float)((phrase<2.6?std::pow(std::sin(phrase/2.6*MathConstants<double>::pi),.6)*(.45+.35*std::sin(t0*5.3)):0.02)*(rnd.nextFloat()*2-1));}}
     d[i]=juce::jlimit(-1.f,1.f,v*.9f);}
    auto f=dir.getChildFile(String(r.name).replace(" ","")+".wav");f.deleteFile();
    {std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(new FileOutputStream(f),rate,1,16,{},0));if(w==nullptr)return false;w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
    pulse::AudioClip c;c.file=f;c.start=(pulse::Frame)(r.from*pulse::timelineRate);c.length=(pulse::Frame)(len*pulse::timelineRate);t.clips.push_back(c);}
   s.tracks.push_back(std::move(t));}
  e.markers.clear();if(e.setTimeline(std::move(s),32.0).isNotEmpty())return false;
  e.ch[9].recordArm=true;e.transport.setPosition(32.0);return true;}
 // A synthetic plug-in library for the Plugin Manager capture (design/approved-ui/plugin-manager.png): generic sample
 // names and vendors, kept in the capture folder so the user's real plug-in cache is neither shown nor changed.
 // Capture only: crash-safe test effects named after the synthetic sample library stand in for loaded plug-ins (no user
 // plug-in is ever loaded). Removed again by clearSampleInserts.
 struct CaptureInsert final : pulse::routetest::TestEffect {juce::String n;
  explicit CaptureInsert(juce::String name):TestEffect(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())),n(std::move(name)){}
  const juce::String getName()const override{return n;}void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&)override{}
  void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=n;d.pluginFormatName="Sample";d.fileOrIdentifier="pulse-capture-sample";d.numInputChannels=2;d.numOutputChannels=2;}};
 void loadSampleInserts(int rack,const StringArray& names,int bypassMask){auto& r=e.rackAt(rack);   // audio is not running in a capture
  for(int k=0;k<names.size()&&k<pulse::insertsPerRack;++k){r.slots[(size_t)k].plugin=std::make_unique<CaptureInsert>(names[k]);r.slots[(size_t)k].bypass=((bypassMask>>k)&1)!=0;}r.prepare(48000.0,512);}
 void clearSampleInserts(int rack){auto& r=e.rackAt(rack);for(auto& sl:r.slots)if(sl.plugin){sl.plugin.reset();sl.bypass=false;}}
 void useSamplePluginLibrary(const File& dir){auto* lib=rackPanel.libraryForTest();if(!lib)return;Array<PluginDescription> t;StringArray fav;
  struct S{const char* n;const char* v;const char* c;bool inst;bool f;};const S s[]={{"Sample EQ","Sample Audio","Fx|EQ",false,true},{"Sample Space","Sample Audio","Fx|Reverb",false,false},{"Sample Dynamics","Sample Audio","Fx|Dynamics",false,true},
   {"Sample Vocal Tune","Sample Audio","Fx|Pitch Shift",false,false},{"Sample Master","Sample Audio","Fx|Mastering",false,true},{"Studio Q","Example Labs","Fx|EQ",false,false},{"Studio Room","Example Labs","Fx|Reverb",false,false},
   {"Channel Strip","Demo Works","Fx|Dynamics",false,false},{"Bus Glue","Demo Works","Fx|Dynamics",false,false},{"Tape Delay","Demo Works","Fx|Delay",false,false},{"Keys Player","Demo Works","Instrument|Piano",true,false},
   {"Plate Verb","Test Tone Co","Fx|Reverb",false,false},{"Echo Line","Test Tone Co","Fx|Delay",false,false},{"Poly Synth","Test Tone Co","Instrument|Synth",true,false},{"Modulator","Test Tone Co","Fx|Modulation",false,false}};
  int k=0;for(auto& x:s){PluginDescription d;d.name=x.n;d.descriptiveName=x.n;d.manufacturerName=x.v;d.category=x.c;d.isInstrument=x.inst;d.pluginFormatName="VST3";d.fileOrIdentifier="C:/Sample/"+String(x.n)+".vst3";d.uniqueId=d.deprecatedUid=1000+k++;d.numInputChannels=x.inst?0:2;d.numOutputChannels=2;d.version="1.0";t.add(d);if(x.f)fav.add(d.createIdentifierString());}
  lib->useLibraryForCapture(dir,t,fav);}
 // Live Performance sample: channels grouped onto six named buses and four DCAs, a four-song sample setlist (names
 // and durations only), illustrative bus levels. Bus assignments, names and the setlist are restored afterwards.
 std::vector<int> liveBusBackup,liveDcaBackup;std::array<String,B> liveNameBackup;std::array<double,B> liveFaderBackup{};std::array<float,Engine::dcaCount> liveDcaGainBackup{};
 void prepareLiveSample(const File& folder){const int bus[]={0,0,0,1,2,2,3,3,3,4,5,5},dca[]={0,0,0,1,2,3,-1,-1,-1,-1,-1,-1};const char* names[]={"Drums","Bass","Keys","Vocals","Speech","Music"};
  liveBusBackup.clear();liveDcaBackup.clear();for(int c=0;c<e.channelCount();++c){liveBusBackup.push_back(e.ch[c].bus.load());liveDcaBackup.push_back(e.ch[c].dca.load());}for(int b=0;b<B;++b)liveNameBackup[(size_t)b]=customNames[b];
  for(int c=0;c<std::min(12,e.channelCount());++c){e.ch[c].bus=bus[c];e.ch[c].dca=dca[c];}for(int b=0;b<6;++b)customNames[b]=names[b];
  const float lv[]={.5f,.62f,.46f,.58f,.52f,.44f};for(int b=0;b<6;++b){e.busLeft[(size_t)b]=lv[b]*.22f;e.busRight[(size_t)b]=lv[b]*.2f;}
  const double fdb[]={-6.0,-5.2,-7.3,-4.0,-8.8,-9.4};const float ddb[]={-5.8f,-6.5f,-12.f,-6.1f};for(int b=0;b<B;++b)liveFaderBackup[(size_t)b]=busSliders[(size_t)b].getValue();for(int d=0;d<Engine::dcaCount;++d)liveDcaGainBackup[(size_t)d]=e.dcaGain[(size_t)d].load();
  for(int b=0;b<6;++b)busSliders[(size_t)b].setValue(fdb[b],sendNotificationSync);for(int d=0;d<4;++d)e.dcaGain[(size_t)d]=Decibels::decibelsToGain(ddb[d],-60.f);
  setlist.useSampleForCapture(folder.getChildFile("sample-setlist"),{"Opening Song","Second Song","Third Song","Closing Song"},{252.0,238.0,301.0,214.0},1,2);
  ensureLiveBank();liveBank->rebuildForTest();liveBank->syncNow();liveBank->refreshNames();}
 void restoreLiveSample(){for(int c=0;c<(int)liveBusBackup.size()&&c<e.channelCount();++c){e.ch[c].bus=liveBusBackup[(size_t)c];e.ch[c].dca=liveDcaBackup[(size_t)c];}for(int b=0;b<B;++b)customNames[b]=liveNameBackup[(size_t)b];
  for(int b=0;b<B;++b){e.busLeft[(size_t)b]=0.f;e.busRight[(size_t)b]=0.f;busSliders[(size_t)b].setValue(liveFaderBackup[(size_t)b],sendNotificationSync);}for(int d=0;d<Engine::dcaCount;++d)e.dcaGain[(size_t)d]=liveDcaGainBackup[(size_t)d];setlist.restoreAfterCapture();if(liveBank){liveBank->rebuildForTest();liveBank->syncNow();}}
 bool captureApproved(const File& folder){
  folder.createDirectory();PNGImageFormat png;bool ok=prepareApprovedSample();
  // The Sections menu is drawn onto the snapshot where the CallOutBox would open it (under the Sections button,
  // clamped to the window), from the same panel the button builds.
  auto save=[&](const String& name,bool sections){auto img=createComponentSnapshot(getLocalBounds(),true,1.f);
   if(sections){auto panel=makeSectionsPanel();panel->setVisible(true);auto& btn=headerBar.sectionsButtonForTest();const auto a=getLocalArea(&btn,btn.getLocalBounds());
    if(pulse::bridge::on()){// Pulse Design Bridge: the menu where SectionsPanel::show opens it (Figma 4:1075), with its own panel chrome
     namespace M=pulse::figma::layout::menuRule;const int x=jlimit(0,getWidth()-panel->getWidth(),a.getX()+(int)M::offsetX),y=a.getBottom()+(int)M::offsetY;Graphics g(img);
     pulse::bridge::paintMenuPanel(g,{x,y,panel->getWidth(),panel->getHeight()});g.drawImageAt(panel->createComponentSnapshot(panel->getLocalBounds(),true,1.f),x,y);}
    else{
    const int pw=panel->getWidth()+12,ph=panel->getHeight()+12,x=jlimit(4,getWidth()-pw-4,a.getCentreX()-pw/2),y=a.getBottom()+2;Graphics g(img);
    g.setColour(PulseTheme::popup);g.fillRoundedRectangle(Rectangle<float>((float)x,(float)y,(float)pw,(float)ph),8.f);g.setColour(PulseTheme::border);g.drawRoundedRectangle(Rectangle<float>((float)x+.5f,(float)y+.5f,(float)pw-1.f,(float)ph-1.f),8.f,1.f);
    g.drawImageAt(panel->createComponentSnapshot(panel->getLocalBounds(),true,1.f),x+6,y+6);}}
   auto file=folder.getChildFile(name+".png");file.deleteFile();auto s=file.createOutputStream();ok=s!=nullptr&&png.writeImageToStream(img,*s)&&ok;};
  setStripStyleForCapture(4);setMixerWidth(1,false);setSize(1672,941);selectSidebarForCapture(1);selectMonitorForCapture(2);showInspectorForCapture(false);mixerBank=0;
  for(auto [ws,name]:std::initializer_list<std::pair<int,const char*>>{{2,"main-mixer"},{6,"broadcast-mixer"},{7,"arrangement"},{13,"plugin-manager"},{4,"audio-devices"},{1,"live-performance"},{11,"settings"},{0,"dashboard"},{8,"ai-engineer"},{14,"instruments"},{15,"mastering"},{12,"analytics"},{10,"snapshots"},{9,"setlist"},{5,"external"}}){
   if(ws==6){const char* bn[]={"Kick","Snare","Bass","Keys","Guitar","Lead","Alto","Tenor","Pastor","Music","Vocals","FX"};for(int i=0;i<12;++i)strips[i]->name.setText(bn[i],dontSendNotification);topologyChanged();}
   if(ws==7){ok=prepareApprovedArrangementSample(folder)&&ok;}
   if(ws==13)useSamplePluginLibrary(folder.getChildFile("sample-plugins"));
   if(ws==1)prepareLiveSample(folder);
   selectWorkspaceForCapture(ws);resized();timerCallback();
   if(ws==13){rackPanel.selectChannel(5);loadSampleInserts(rackPanel.selectedRackIndex(),{"Sample EQ","Sample Dynamics","Sample Vocal Tune","Sample Space","Sample Master"},0);rackPanel.selectChannel(5);resized();}
   if(ws==7){timelineArrangement.loadWaveformsForCapture(8000);resized();}
   if(ws==6){broadcastPage.busLimitForCapture=2;broadcastPage.resized();}
   if(ws==6)broadcastPage.approvedSampleForCapture({-6.f,-5.2f,-8.1f,-4.f,-7.3f,-8.8f,-6.1f,-9.4f,-9.6f,-5.8f,-6.5f,-12.f},{.62f,.55f,.5f,.72f,.52f,.6f,.66f,.48f,.56f,.6f,.55f,.5f},{1,6},{-6.9f,-7.8f});
   resized();save(name,false);
   if(ws==2||ws==6||ws==13||ws==1)save(String(name)+"-sections",true);
   if(ws==1)restoreLiveSample();if(ws==7)arrangementMix.captureLevels.clear();
   if(ws==6){broadcastPage.busLimitForCapture=-1;broadcastPage.resized();}
   if(ws==13){clearSampleInserts(rackPanel.selectedRackIndex());if(auto* lib=rackPanel.libraryForTest())lib->restoreUserLibrary();}}
  // Inspector (design/approved-ui/inspector.png): Lead selected, its EQ bands set as in the image. Inserts show the
  // channel's real rack (no plug-ins are loaded in the capture, so none are listed).
  {ok=prepareApprovedSample()&&ok;selectWorkspaceForCapture(2);auto& lead=*strips[6];const float f[]={110.f,260.f,1900.f,8000.f},gdb[]={3.6f,-2.6f,4.8f,.6f},q[]={1.2f,1.4f,1.1f,.9f};
   for(int b=0;b<4;++b){lead.c.eqFreq[(size_t)b]=f[b];lead.c.eqGain[(size_t)b]=gdb[b];lead.c.eqQ[(size_t)b]=q[b];}
   loadSampleInserts(6,{"Sample EQ","Sample Dynamics","Sample Space"},4);
   showInspectorForCapture(true);selectStrip(lead);inspector.selectTabForTest(0);inspector.bandButtonForTest(0).onClick();resized();timerCallback();resized();save("inspector",false);showInspectorForCapture(false);clearSampleInserts(6);}
  // Input / Output and Routing (design/approved-ui/input-output.png, routing.png). No device is opened by a capture, so the
  // I/O lists show a synthetic 48 x 48 device (sample names, documented as such) and the device row shows Offline.
  {ok=prepareApprovedSample()&&ok;auto dev=[](bool in){pulse::layout::Device d;d.span=48;d.enabled.setRange(0,48,true);
    const char* ins[]={"Kick","Snare","Toms","Bass","Keys L","Keys R","Lead","BGV 1","BGV 2","Pastor"};const char* outs[]={"Main L","Main R","Out 3","Out 4","Out 5","Out 6","Out 7","Out 8","Broadcast L","Broadcast R"};
    for(int c=0;c<48;++c){d.driverNames.add((in?"Input ":"Output ")+String(c+1));d.aliases.add(c<10?String(in?ins[c]:outs[c]):String());}
    for(int p=0;p<24;++p)d.pairAliases.add({});
    if(in)d.layout.monoOff.setRange(28,20,true);else{d.layout.monoOff.setRange(0,48,true);for(int c:{0,1,8,9})d.layout.monoOff.setBit(c,false);}return d;};
   openSettings((int)pulse::settings::Category::InputConfig);approvedIo.inputs.setDeviceForTest(dev(true));approvedIo.outputs.setDeviceForTest(dev(false));resized();save("input-output",false);
   approvedIo.inputs.reload();approvedIo.outputs.reload();
   openSettings((int)pulse::settings::Category::Routing);resized();approvedRouting.refresh(true);save("routing",false);save("routing-sections",true);
   using SC=pulse::settings::Category;const std::pair<SC,const char*> other[]={{SC::General,"settings-general"},{SC::AudioDevices,"settings-audio-devices"},{SC::Midi,"settings-midi"},{SC::Recording,"settings-recording"},{SC::Plugins,"settings-plugins"},
    {SC::MonitorMixes,"settings-monitor-mixes"},{SC::Performance,"settings-performance"},{SC::Shortcuts,"settings-shortcuts"},{SC::Advanced,"settings-advanced"}};
   for(auto [c,n]:other){openSettings((int)c);resized();save(n,false);}closeSettings();}
  // Appearance (design/approved-ui/appearance-palettes.png): the Main Mixer with Sections open in Graphite (Custom preset),
  // Midnight and Silver, then Settings > Appearance. The capture never writes the user's appearance file and puts the
  // palette it started with back.
  {ok=prepareApprovedSample()&&ok;auto& st=pulse::look::state();const auto keep=st;auto* laf=&LookAndFeel::getDefaultLookAndFeel();approvedAppearance.persistEnabled=false;
   const std::pair<int,const char*> looks[]={{pulse::look::CustomMode,"appearance-graphite"},{pulse::look::MidnightMode,"appearance-midnight"},{pulse::look::SilverMode,"appearance-silver"}};
   for(auto [m,n]:looks){st.custom=pulse::look::graphite();st.mode=m;pulse::look::activate(laf);selectWorkspaceForCapture(2);resized();timerCallback();for(auto* s2:strips)s2->repaint();save(n,true);}
   st.mode=pulse::look::MidnightMode;pulse::look::activate(laf);openSettings((int)pulse::settings::Category::Appearance);resized();save("appearance-settings",false);closeSettings();
   st.mode=keep.mode;st.custom=keep.custom;if(keep.legacy)pulse::look::restoreLegacy(laf);else pulse::look::activate(laf);approvedAppearance.persistEnabled=watchDevices;}
  if(captureMatrix)ok=captureApprovedMatrix(folder.getChildFile("matrix"))&&ok;
  selectWorkspaceForCapture(2);return ok;}
 // --capture-approved <folder> --matrix: the approved screens at the contract's window sizes and Windows scaling
 // (snapshot scale 1.0 / 1.25 / 1.5 renders what 100 / 125 / 150 percent DPI draws for the same logical size), and a
 // layout audit: every visible control inside the window, none overlapping another sibling control, none clipped to
 // nothing. Findings go to matrix/layout-audit.txt.
 bool captureMatrix=false;
 bool captureApprovedMatrix(const File& dir){dir.createDirectory();PNGImageFormat png;bool ok=prepareApprovedSample();String audit;int faults=0;
  struct Size{int w,h;std::initializer_list<float> scales;};const Size sizes[]={{864,648,{1.f}},{1024,768,{1.f,1.25f}},{1280,720,{1.f,1.25f}},{1366,768,{1.f,1.25f,1.5f}},{1366,800,{1.f,1.25f}},{1440,900,{1.f,1.25f}},{1672,941,{1.f,1.25f}},{1920,1080,{1.f,1.25f,1.5f}},{2560,1440,{1.f}}};
  const std::pair<int,const char*> screens[]={{2,"main-mixer"},{6,"broadcast-mixer"},{7,"arrangement"},{1,"live-performance"},{13,"plugin-manager"},{-3,"routing"},{-1,"input-output"},{-2,"appearance"}};
  prepareLiveSample(dir);useSamplePluginLibrary(dir.getChildFile("sample-plugins"));   /* never the user's plug-in library */
  for(auto& sz:sizes){setSize(sz.w,sz.h);
   for(auto [ws,name]:screens){if(ws>=0){closeSettings();selectWorkspaceForCapture(ws);}else openSettings(ws==-1?(int)pulse::settings::Category::InputConfig:ws==-2?(int)pulse::settings::Category::Appearance:(int)pulse::settings::Category::Routing);
    if(ws==13){useSamplePluginLibrary(dir.getChildFile("sample-plugins"));rackPanel.selectChannel(5);}
    resized();timerCallback();resized();
    if(ws==13){auto* lib=rackPanel.libraryForTest();if(lib==nullptr||lib->rowNameForTest(40).isNotEmpty()){++faults;audit<<"plugin-manager skipped: sample library not active\n";continue;}}   /* privacy: never capture the user's plug-ins */
    // Layout audit (logical pixels): controls of the visible page.
    std::function<void(Component&)> walk=[&](Component& c){if(!c.isVisible())return;juce::Array<Component*> kids;for(auto* k:c.getChildren())if(k->isVisible()&&!k->getBounds().isEmpty())kids.add(k);
     for(auto* k:kids){const auto b=getLocalArea(&c,k->getBounds());const bool control=dynamic_cast<Button*>(k)||dynamic_cast<Slider*>(k)||dynamic_cast<ComboBox*>(k)||dynamic_cast<TextEditor*>(k);
      if(control&&!getLocalBounds().contains(b.getCentre())){++faults;audit<<sz.w<<"x"<<sz.h<<" "<<name<<": outside window: "<<k->getTitle()<<" "<<k->getName()<<" "<<b.toString()<<"\n";}
      if(control&&(k->getWidth()<8||k->getHeight()<8)){++faults;audit<<sz.w<<"x"<<sz.h<<" "<<name<<": too small: "<<k->getTitle()<<" "<<k->getName()<<" "<<b.toString()<<"\n";}}
     for(int i=0;i<kids.size();++i)for(int j=i+1;j<kids.size();++j){auto* a=kids[i];auto* b=kids[j];const bool ca=dynamic_cast<Button*>(a)||dynamic_cast<ComboBox*>(a)||dynamic_cast<TextEditor*>(a),cb=dynamic_cast<Button*>(b)||dynamic_cast<ComboBox*>(b)||dynamic_cast<TextEditor*>(b);
      if(ca&&cb&&a->getBounds().getIntersection(b->getBounds()).getWidth()>2&&a->getBounds().getIntersection(b->getBounds()).getHeight()>2){++faults;audit<<sz.w<<"x"<<sz.h<<" "<<name<<": overlap: "<<a->getTitle()<<"|"<<a->getName()<<" / "<<b->getTitle()<<"|"<<b->getName()<<"\n";}}
     for(auto* k:kids)walk(*k);};
    walk(*this);
    for(float sc:sz.scales){auto img=createComponentSnapshot(getLocalBounds(),true,sc);auto f=dir.getChildFile(String(name)+"-"+String(sz.w)+"x"+String(sz.h)+"@"+String(roundToInt(sc*100))+".png");f.deleteFile();if(auto st=f.createOutputStream())ok=png.writeImageToStream(img,*st)&&ok;else ok=false;}}}
  closeSettings();restoreLiveSample();if(auto* lib=rackPanel.libraryForTest())lib->restoreUserLibrary();dir.getChildFile("sample-plugins").deleteRecursively();setSize(1672,941);resized();
  dir.getChildFile("layout-audit.txt").replaceWithText("Layout audit: "+String(faults)+" findings\n"+audit);return ok;}
