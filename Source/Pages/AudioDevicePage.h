#pragma once
#include "../DeviceMonitor.h"
#include "../UI/EnterpriseCard.h"
#include "../UI/WorkspaceCards.h"
#include "DeviceConnectPanel.h"
#include "../UI/RepaintGate.h"

// Operational device screen: show active endpoints first, discovery/debugging on demand.
class AudioDevicePage : public juce::Component, private juce::ListBoxModel {
 Engine& e; pulse::DeviceMonitor& monitor; pulse::RepaintGate repaintGate;
 juce::Label heading,deviceName,format,connection,state,section,columns,tip,result;
 juce::TextButton configure{"Configure device"},scan{"Refresh devices"},save{"Save setup"},bulk{"Create mixer inputs"},routing{"Open routing"},autoReconnect{"Auto reconnect"};
 juce::TextButton inputs{"Active inputs"},outputs{"Active outputs"},discovered{"Discovered devices"},debug{"Diagnostics"},exportReport{"Export diagnostics"},measureRoundTrip{"Measure round trip"};bool measuring=false;
 juce::ListBox list{"Audio endpoints",this};
 juce::StringArray lines; int tab=0; bool live=false;std::unique_ptr<DeviceConnectPanel> inlineSetup;std::unique_ptr<juce::FileChooser> reportChooser;juce::TextButton disconnect{"Disconnect"};juce::Rectangle<int> connectionCard,assignmentCard,setupCard;
 juce::String diagnosticReport()const{
  juce::String report="Pulse Studio - hardware preflight report\n";
  report<<"Generated: "<<juce::Time::getCurrentTime().toString(true,true)<<"\n";
  report<<"OS: "<<juce::SystemStats::getOperatingSystemName()<<"\n";
  report<<"Monitor: "<<monitor.status()<<"\n";
  auto* d=e.devices.getCurrentAudioDevice();
  report<<"Connected device: "<<(d?d->getName():"None")<<"\n";
  report<<"Driver backend: "<<(d?d->getTypeName():"Offline")<<"\n";
  if(d){
   report<<"Sample rate (Hz): "<<juce::String(d->getCurrentSampleRate(),0)<<"\n";
   report<<"Buffer size (samples): "<<d->getCurrentBufferSizeSamples()<<"\n";
   report<<"Available input slots: "<<d->getInputChannelNames().size()<<"\n";
   report<<"Available output slots: "<<d->getOutputChannelNames().size()<<"\n";
   report<<"Operation: "<<pulse::devcfg::operationMode(d->getActiveInputChannels().countNumberOfSetBits(),d->getActiveOutputChannels().countNumberOfSetBits())<<"\n";
   report<<"Input device: "<<e.devices.getAudioDeviceSetup().inputDeviceName<<"\n";
   report<<"Output device: "<<e.devices.getAudioDeviceSetup().outputDeviceName<<"\n";
   report<<"Enabled inputs ("<<d->getActiveInputChannels().countNumberOfSetBits()<<"): "<<e.enabledChannelNames(true).joinIntoString(", ")<<"\n";
   report<<"Enabled outputs ("<<d->getActiveOutputChannels().countNumberOfSetBits()<<"): "<<e.enabledChannelNames(false).joinIntoString(", ")<<"\n";
   if(e.deviceNotice.isNotEmpty())report<<"Driver notes: "<<e.deviceNotice<<"\n";
   report<<"Driver CPU usage (%): "<<juce::String(e.devices.getCpuUsage()*100,1)<<"\n";
  }
  report<<"Engine fault: "<<(e.deviceFault.load()?"Yes":"No")<<"\n";
  report<<"Alignment fault: "<<(e.alignmentFault.load()?"Yes":"No")<<"\n";
  report<<"Broadcast Master output pair (zero based, -1 = No output): "<<e.broadcastPair.load()<<"\n";
  report<<"Broadcast A/V audio delay (ms): "<<e.broadcastDelayMs.load()<<"\n";
  report<<"Broadcast limiter: 4x FIR intersample guard, 48-sample lookahead (not certified)\n";
  report<<"Broadcast bus compressor: "<<(e.broadcastDynamicsEnabled.load()?"On":"Off")<<" (look-ahead "<<juce::String(pulse::BroadcastBusDynamics::lookaheadMs,1)+" ms, always in the broadcast path)\n";
  report<<"Broadcast limiter lookahead (ms): "<<juce::String(1000.0*pulse::BroadcastTruePeakLimiter::latencySamples/std::max(8000.0,e.rate.load()),3)<<"\n";
  report<<"Broadcast EQ enabled: "<<(e.broadcastEqEnabled.load()?"Yes":"No")<<"\n";
  int inserts=0,activeInserts=0;for(const auto& slot:e.broadcastInserts.slots)if(slot.plugin){++inserts;if(!slot.bypass.load()&&(e.broadcastQualityMode.load()||slot.plugin->getLatencySamples()==0))++activeInserts;}
  report<<"Broadcast plugin inserts loaded / active: "<<inserts<<" / "<<activeInserts<<"\n";
  report<<"Broadcast insert policy: delayed effects require Broadcast Quality mode\n";
  report<<"Audio callback peak deadline usage (%): "<<juce::String(e.callbackDeadline.peakPermille.load()/10.0,1)<<"\n";
  report<<"Audio callback deadline warnings: "<<juce::String((juce::int64)e.callbackDeadline.missedDeadlines.load())<<"\n";
  {const auto& d=e.callbackDeadline;   // PH2-01: distribution of real device callbacks since the device started
   report<<"Audio callbacks measured: "<<juce::String((juce::int64)d.callbacks.load())<<"\n";
   report<<"Audio callback % of deadline (1% bins): p50 <="<<juce::String(d.percentile(.5),0)<<"  p99 <="<<juce::String(d.percentile(.99),0)<<"  p99.9 <="<<juce::String(d.percentile(.999),0)<<"\n";
   report<<"Audio callback longest (us): "<<juce::String((juce::int64)d.maxMicros.load())<<"\n";
   report<<"Audio callback start interval peak (% of period): "<<juce::String(d.peakIntervalPermille.load()/10.0,1)<<"\n";
   report<<"Audio callback late starts (>150% of period): "<<juce::String((juce::int64)d.lateStarts.load())<<"\n";}
  report<<"Recording write errors: "<<juce::String((int)e.missedWrites.load())<<"\n";
  report<<"Device error: "<<e.deviceError<<"\n";
  report<<"Detected endpoints:\n"<<monitor.devices().joinIntoString("\n")<<"\n";
  report<<"\n"<<latencyLines(e).joinIntoString("\n")<<"\n";
  report<<"\nNote: This is a device inventory/status report. Round-trip figures are physical only when marked as measured.\n";
  return report;
 }
 int getNumRows() override {return lines.size();}
 void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selected) override {
  if(!juce::isPositiveAndBelow(row,lines.size()))return;
  g.fillAll(selected?PulseTheme::active:row%2?PulseTheme::panel:PulseTheme::bgPrimary);
  auto r=juce::Rectangle<int>(8,0,w-16,h);
  g.setFont(PulseTheme::font(12));g.setColour(PulseTheme::text);
  if(tab<2){g.setColour(PulseTheme::cyan);g.drawText(juce::String(row+1),r.removeFromLeft(50),juce::Justification::centredLeft);g.setColour(PulseTheme::text);}
  g.drawFittedText(lines[row].trim(),r,juce::Justification::centredLeft,1);
  g.setColour(PulseTheme::border);g.drawHorizontalLine(h-1,0,(float)w);
 }
 void select(int n){tab=n;for(int i=0;i<4;++i)std::array<juce::TextButton*,4>{&inputs,&outputs,&discovered,&debug}[i]->setToggleState(i==tab,juce::dontSendNotification);exportReport.setVisible(tab==3);measureRoundTrip.setVisible(tab==3);list.deselectAllRows();refresh();}
 void updateLines(const juce::StringArray& next){if(lines==next)return;lines=next;list.updateContent();list.repaint();}
 // Phase 2 (P2-LAT-01): loopback round-trip measurement. The operator picks an output pair and an input pair joined by a
 // cable; the result (samples and ms) is kept with the device, rate and buffer it was measured on.
 void startRoundTripDialog(){
  if(measuring)return;
  auto* d=e.devices.getCurrentAudioDevice();if(!d||!d->isPlaying()){result.setText("Connect an audio device first.",juce::dontSendNotification);return;}
  auto* w=new juce::AlertWindow("Measure round trip","Connect a cable from the output to the input below. A short -20 dBFS noise burst plays on that output: "
   "ALL programme audio pauses. Physically disconnect PA and IEMs from both channels and disable direct monitoring first. The result is the physical round trip of this device at this sample rate and buffer size.",juce::MessageBoxIconType::NoIcon);
  const auto outs=Engine::pairLabels(e.activeChannelNames(false)),ins=Engine::pairLabels(e.activeChannelNames(true));
  w->addComboBox("out",outs,"Output pair");w->addComboBox("in",ins,"Input pair (left channel is measured)");
  for(auto id:{"out","in"})w->getComboBoxComponent(id)->setSelectedId(0,juce::dontSendNotification);
  w->addButton("Measure",1);w->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<AudioDevicePage> safe(this);
  w->enterModalState(true,juce::ModalCallbackFunction::create([safe,w,epoch=e.deviceEpoch.load()](int r){if(!safe||r!=1)return;
   const int out=w->getComboBoxComponent("out")->getSelectedItemIndex(),in=w->getComboBoxComponent("in")->getSelectedItemIndex();
   const auto error=out<0||in<0||epoch!=safe->e.deviceEpoch.load()?juce::String("Choose both pairs on the current device."):safe->e.startRoundTripMeasurement(2*out,2*in);
   safe->measuring=error.isEmpty();safe->result.setText(error.isEmpty()?juce::String("Measuring round trip..."):error,juce::dontSendNotification);}),true);}
 void pollRoundTrip(){if(!measuring)return;juce::String message;if(e.pollRoundTripMeasurement(message)){measuring=false;result.setText(message,juce::dontSendNotification);repaint();}}
 static juce::StringArray latencyLines(const Engine& e){
  juce::StringArray l;const auto b=e.latencyBreakdown();auto ms=[&](int n){return juce::String(n)+" samples ("+juce::String(b.ms(n),2)+" ms)";};
  l.add("LATENCY (each figure separate; buffer duration is not the round trip)");
  l.add("Buffer duration: "+ms(b.buffer));
  l.add("Hardware input latency (driver-reported): "+(b.hardwareIn>0?ms(b.hardwareIn):juce::String("not reported")));
  l.add("Hardware output latency (driver-reported): "+(b.hardwareOut>0?ms(b.hardwareOut):juce::String("not reported")));
  l.add("Internal processing, Main / FOH: "+ms(b.mainInternal)+(b.mainInternal==0?" (zero added)":""));
  l.add("Internal processing, monitor mixes: "+ms(b.monitorInternal));
  l.add("Internal processing, Broadcast only: "+ms(b.broadcastInternal));
  l.add("Broadcast breakdown: native "+ms(b.broadcastInternal-b.broadcastPlugins)+", plug-ins and alignment "+ms(b.broadcastPlugins)+", separate A/V offset "+ms(e.broadcastLatency().avDelay));
  {const auto v=e.pluginLatencyInventory();const int fohPlugins=b.mainPlugins;
   l.add("Plug-in latency including alignment (already in FOH total): "+ms(fohPlugins)+(v.highOnFoh>0?"  ("+juce::String(v.highOnFoh)+" high-latency effect(s) of 1 ms or more)":"")+(v.skippedOnFoh>0?"  ("+juce::String(v.skippedOnFoh)+" skipped by Low latency mode)":""));
   for(const auto& x:v.lines)if(x.samples>0)l.add("  "+x.where+": "+x.name+" "+ms(x.samples)+(x.bypassed?" bypassed":x.skipped?" skipped (Low latency)":x.foh?" delays FOH":x.broadcast?" Broadcast only":" not running"));}
  l.add("Driver round-trip estimate, FOH: "+(b.driverReports?ms(b.driverRoundTripFoh()):juce::String("not available")));
  l.add("Driver round-trip estimate, monitor mixes: "+(b.driverReports?ms(b.driverRoundTripMonitor()):juce::String("not available")));
  l.add("Physically measured round trip: "+(b.measured?ms(b.measuredSamples)+", "+b.measuredNote:e.measuredRoundTrip.valid?b.measuredNote:juce::String("not measured (Measure round trip)")));
  const auto& d=e.callbackDeadline;
  l.add("Deadline misses by cause: CPU-bound "+juce::String((juce::int64)d.missCpuBound.load())+", preempted / not running "+juce::String((juce::int64)d.missPreempted.load())+", mixed "+juce::String((juce::int64)d.missMixed.load())+", unknown "+juce::String((juce::int64)d.missCpuUnknown.load())+"; late starts "+juce::String((juce::int64)d.lateStarts.load()));
  l.add("Audio-thread heap use: "+juce::String((juce::int64)d.blocksWithAllocation.load())+" block(s); structural-edit waits "+juce::String((juce::int64)e.gateWaits.load())+", silent blocks "+juce::String((juce::int64)e.gatedBlocks.load()));
  for(const auto& n:b.notes)l.add(n);
  return l;}
public:
 std::function<void()> onConfigure,onBulkAdd,onRouting;std::function<juce::StringArray()> assignmentRows;
 AudioDevicePage(Engine& engine,pulse::DeviceMonitor& watcher):e(engine),monitor(watcher){setOpaque(true);
  for(auto* x:std::array<juce::Component*,20>{&heading,&deviceName,&format,&connection,&state,&section,&columns,&tip,&result,&configure,&scan,&save,&bulk,&routing,&autoReconnect,&inputs,&outputs,&discovered,&debug,&list})addAndMakeVisible(x);
  heading.setText("AUDIO DEVICE SETUP",juce::dontSendNotification);PulseTheme::style(heading,16,true);
  PulseTheme::style(deviceName,16,true);PulseTheme::style(format,12,false,PulseTheme::muted);PulseTheme::style(connection,12,true,PulseTheme::cyan);PulseTheme::style(state,12,false,PulseTheme::muted);PulseTheme::style(section,11,true);PulseTheme::style(columns,11,false,PulseTheme::muted);PulseTheme::style(tip,11,false,PulseTheme::muted);PulseTheme::style(result,11,false,PulseTheme::cyan);
  configure.setColour(juce::TextButton::buttonColourId,PulseTheme::active);configure.onClick=[this]{if(onConfigure)onConfigure();};
  scan.onClick=[this]{if(!monitor.scanNow()){result.setText("Unassign Broadcast outputs and copies and stop playback/recording before scanning.",juce::dontSendNotification);return;}result.setText("Device inventory refreshed.",juce::dontSendNotification);refresh();};
  save.onClick=[this]{auto error=e.saveDeviceSettings();result.setText(error.isEmpty()?juce::String("Device setup saved."):error,juce::dontSendNotification);};
  bulk.onClick=[this]{if(onBulkAdd)onBulkAdd();};routing.onClick=[this]{if(onRouting)onRouting();};
  autoReconnect.setClickingTogglesState(true);autoReconnect.setToggleState(monitor.autoEnabled(),juce::dontSendNotification);autoReconnect.onClick=[this]{monitor.setAutoEnabled(autoReconnect.getToggleState());};
  inputs.onClick=[this]{select(0);};outputs.onClick=[this]{select(1);};discovered.onClick=[this]{select(2);};debug.onClick=[this]{select(3);};
  addAndMakeVisible(exportReport);exportReport.setTooltip("Save local driver and channel details for a hardware review of any interface; no audio is captured.");exportReport.onClick=[this]{
   reportChooser=std::make_unique<juce::FileChooser>("Save audio hardware diagnostics",juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("PulseStudio-Hardware-Report.txt"),"*.txt");
   juce::Component::SafePointer<AudioDevicePage> safe(this);
   reportChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting,[safe](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File{})return;auto output=f.getResult().withFileExtension("txt");auto text=safe->diagnosticReport();safe->result.setText(output.replaceWithText(text)?"Diagnostics saved to "+output.getFullPathName():"Could not write diagnostics file.",juce::dontSendNotification);});
  };
  addAndMakeVisible(measureRoundTrip);measureRoundTrip.setTooltip("Loopback measurement of the physical round trip: a cable from an output to an input. Plays a short -20 dBFS noise burst on that output.");
  measureRoundTrip.onClick=[this]{startRoundTripDialog();};
  addAndMakeVisible(disconnect);disconnect.onClick=[this]{if(!e.canChangeLatencyMode())return;monitor.beginConfiguration();e.devices.closeAudioDevice();monitor.tick(false);refresh();};list.setRowHeight(26);list.setColour(juce::ListBox::backgroundColourId,PulseTheme::bgPrimary);list.setOutlineThickness(1);list.setColour(juce::ListBox::outlineColourId,PulseTheme::border);select(0);
 }
 ~AudioDevicePage() override {list.setModel(nullptr);}
 // Test hooks
 const juce::StringArray& rowsForTest()const{return lines;}
 void selectTabForTest(int n){select(n);}
 juce::String tabTextForTest(int n)const{return n==0?inputs.getButtonText():outputs.getButtonText();}
 juce::String columnsForTest()const{return columns.getText();}
 juce::String tipForTest()const{return tip.getText();}
 juce::String formatForTest()const{return format.getText();}
 juce::String reportForTest()const{return diagnosticReport();}
 DeviceConnectPanel* setupForTest(){return inlineSetup.get();}
 void refresh(){pollRoundTrip();if(!inlineSetup){inlineSetup=std::make_unique<DeviceConnectPanel>(e,true);inlineSetup->beforeConnect=[this]{monitor.beginConfiguration();e.startAudio();};inlineSetup->afterConnect=[this]{monitor.tick(false);refresh();};addAndMakeVisible(*inlineSetup);resized();}
  inlineSetup->updateStatus(); // status display follows device changes made elsewhere (repaints only on change)
  auto* d=e.devices.getCurrentAudioDevice();bool active=d&&d->isPlaying()&&!e.deviceFault.load();live=e.enabled.load();bool idle=e.canChangeLatencyMode(),review=monitor.requiresReview();
  auto ins=e.enabledChannelNames(true),outs=e.enabledChannelNames(false);
  deviceName.setText(d?d->getName():"No audio interface connected",juce::dontSendNotification);
  connection.setText(active?"CONNECTED":"NOT CONNECTED",juce::dontSendNotification);connection.setColour(juce::Label::textColourId,active?PulseTheme::cyan:pulse::look::c(0xfff59e0b));
  format.setText(d?d->getTypeName()+"  |  "+juce::String(d->getCurrentSampleRate(),0)+" Hz  |  "+juce::String(d->getCurrentBufferSizeSamples())+" samples  |  "+juce::String(ins.size())+" IN / "+juce::String(outs.size())+" OUT  |  "+pulse::devcfg::operationMode(ins.size(),outs.size()):"Select Configure device to choose a driver and interface.",juce::dontSendNotification);
  state.setText(!idle?(e.onAir()?"Broadcast Output Active — unassign Broadcast outputs and copies to change device settings.":"Stop playback or recording to change device settings."):review?"Device needs verification — open Configure device, check and reconnect.":active?(live?"Audio Engine Connected — ready to patch inputs and outputs.":"Device running — starting the audio engine."):"Choose and connect an audio device.",juce::dontSendNotification);
  disconnect.setEnabled(idle&&active);configure.setEnabled(idle);scan.setEnabled(idle);save.setEnabled(idle&&active&&!review);bulk.setEnabled(idle&&active&&!ins.isEmpty()&&!review);
  bulk.setTooltip(!idle?"Unassign Broadcast outputs and copies and stop playback/recording":!active?"Connect an audio device first":review?"Verify the device configuration first":ins.isEmpty()?"No inputs are enabled (output-only operation). Enable inputs with Channels... in Audio interface":"Create muted mixer strips for unused enabled inputs");
  inputs.setButtonText("Inputs ("+juce::String(ins.size())+")");outputs.setButtonText("Outputs ("+juce::String(outs.size())+")");
  juce::StringArray next;
  if(tab<2){
   next=tab==0&&assignmentRows?assignmentRows():tab==0?ins:outs;if(tab==1&&d){next.add("--- LOGICAL OUTPUTS (processed whether or not a physical output is enabled) ---");next.addArray(e.logicalRoutingRows());}const bool rowsAreStrips=tab==0&&assignmentRows&&!next.isEmpty();if(tab==0&&next.isEmpty())next=ins;
   section.setText(tab==0?"Hardware channel assignment":"Enabled hardware outputs",juce::dontSendNotification);columns.setText(rowsAreStrips?"HARDWARE INPUT / MIXER CHANNEL / DESTINATION / STATUS   ("+juce::String(ins.size())+" inputs enabled: "+pulse::devcfg::channelList(d?d->getActiveInputChannels():juce::BigInteger{})+")":tab==0?"ENABLED HARDWARE INPUT / DRIVER NAME":"ENABLED HARDWARE OUTPUT / DRIVER NAME   ("+juce::String(outs.size())+" enabled: "+pulse::devcfg::channelList(d?d->getActiveOutputChannels():juce::BigInteger{})+")",juce::dontSendNotification);
   tip.setText(!d?"No device connected. Open Configure device.":(tab==0?next.isEmpty():outs.isEmpty())?(tab==0?"No inputs enabled: playback-only operation. Use Channels... in Audio interface to enable inputs.":"No outputs enabled: recording-only operation. Main, AUX and Broadcast are still processed internally (silent). Use Channels... to enable outputs."):tab==0?"Create mixer inputs, then open Routing to assign mono/stereo sources.":"Use Routing to assign master and auxiliary stereo output pairs.",juce::dontSendNotification);
  }else if(tab==2){next=monitor.devices();section.setText("DISCOVERED DRIVER ENDPOINTS",juce::dontSendNotification);columns.setText("DRIVER / DEVICE (not necessarily connected)",juce::dontSendNotification);tip.setText("Discovery is separate from the active device. Select Configure device to connect.",juce::dontSendNotification);}
  else{
   section.setText("TECHNICAL DIAGNOSTICS",juce::dontSendNotification);columns.setText("ENGINE / DRIVER STATUS",juce::dontSendNotification);
 #if JUCE_WINDOWS && JUCE_ASIO
   next.add("Windows ASIO backend: ENABLED");
 #endif
   next.add(monitor.status());if(e.deviceError.isNotEmpty())next.add(e.deviceError);if(d){next.add("Device capacity: "+juce::String(d->getInputChannelNames().size())+" in / "+juce::String(d->getOutputChannelNames().size())+" out");juce::String rates="Available rates: ";for(auto v:d->getAvailableSampleRates())rates<<juce::String(v,0)<<" ";next.add(rates);juce::String buffers="Available buffers: ";for(auto v:d->getAvailableBufferSizes())buffers<<v<<" ";next.add(buffers);}
   next.addArray(latencyLines(e));
   tip.setText("Driver details for troubleshooting only.",juce::dontSendNotification);
  }
  updateLines(next);
  // Lean UI: repaint the connection card only when its values change.
  pulse::DisplaySignature s;s.flag(active).integer(ins.size()).integer(outs.size()).text(ins.joinIntoString(",")).text(outs.joinIntoString(","));
  if(active)s.text(d->getName()).text(d->getTypeName()).num(d->getCurrentSampleRate(),1.0).integer(d->getCurrentBufferSizeSamples());
  repaintGate.repaintIfChanged(*this,s);
 }
 void paint(juce::Graphics& g)override{g.fillAll(PulseTheme::bgPrimary);pulseui::card(g,setupCard,"Audio interface");pulseui::card(g,connectionCard,"Connection status");pulseui::card(g,assignmentCard,"Hardware channel assignment");auto a=connectionCard.reduced(8).withTrimmedTop(33);auto* d=e.devices.getCurrentAudioDevice();bool active=d&&d->isPlaying()&&!e.deviceFault.load();pulseui::kv(g,a.removeFromTop(25),"Device",active?d->getName():juce::String("Offline"));pulseui::kv(g,a.removeFromTop(25),"Driver",active?d->getTypeName():juce::String("--"));pulseui::kv(g,a.removeFromTop(25),"Input channels",d?juce::String(d->getActiveInputChannels().countNumberOfSetBits())+"  ("+pulse::devcfg::channelList(d->getActiveInputChannels())+")":juce::String("--"));pulseui::kv(g,a.removeFromTop(25),"Output channels",d?juce::String(d->getActiveOutputChannels().countNumberOfSetBits())+"  ("+pulse::devcfg::channelList(d->getActiveOutputChannels())+")":juce::String("--"));{const auto b=e.latencyBreakdown();pulseui::kv(g,a.removeFromTop(25),"Measured round trip",b.measured?juce::String(b.measuredSamples)+" samples ("+juce::String(b.ms(b.measuredSamples),2)+" ms)":e.measuredRoundTrip.valid?juce::String("Measure again (device changed)"):juce::String("Not measured"));}pulseui::kv(g,a.removeFromTop(25),"Clock / sample rate",active?juce::String(d->getCurrentSampleRate(),0)+" Hz":juce::String("--"));pulseui::kv(g,a.removeFromTop(25),"Buffer duration",active&&d->getCurrentSampleRate()>0?juce::String(1000.0*d->getCurrentBufferSizeSamples()/d->getCurrentSampleRate(),2)+" ms":juce::String("--"));}
 void resized()override{auto a=getLocalBounds().reduced(5);auto top=a.removeFromTop(std::min(300,a.getHeight()*3/5));setupCard=top.removeFromLeft((top.getWidth()-6)/2);top.removeFromLeft(6);connectionCard=top;a.removeFromTop(6);assignmentCard=a;auto left=setupCard.reduced(5);if(inlineSetup)inlineSetup->setBounds(setupCard.reduced(9,0).withTrimmedTop(38).withTrimmedBottom(8));auto right=connectionCard.reduced(7).withTrimmedTop(212);auto row=right.removeFromTop(25);configure.setButtonText("Advanced setup");configure.setBounds(row.removeFromLeft(std::min(115,row.getWidth()/2)).reduced(1));disconnect.setBounds(row.removeFromLeft(std::min(90,row.getWidth())).reduced(1));autoReconnect.setBounds(row.reduced(1));row=right.removeFromTop(25);scan.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(1));save.setBounds(row.reduced(1));result.setBounds(right.removeFromTop(24));for(auto* c:std::array<juce::Component*,6>{&heading,&deviceName,&format,&connection,&state,&section})c->setVisible(false);auto r=assignmentCard.reduced(7).withTrimmedTop(31);row=r.removeFromTop(27);int n=6;for(auto* b:{&inputs,&outputs,&discovered,&debug,&bulk,&routing})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(1));columns.setBounds(r.removeFromTop(20));if(tab==3){auto bottom=r.removeFromBottom(24);exportReport.setBounds(bottom.removeFromRight(std::min(150,bottom.getWidth())).reduced(1));measureRoundTrip.setBounds(bottom.removeFromRight(std::min(150,bottom.getWidth())).reduced(1));}tip.setBounds(r.removeFromBottom(20));list.setBounds(r);}
public: static juce::StringArray latencyReportLines(const Engine& e){return latencyLines(e);}   // Phase 3: shared with Settings > Performance and Latency
};
