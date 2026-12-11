#pragma once
// Phase 9 (INST-P9-01) Instruments page panels: the searchable sound library (factory and user presets, categories,
// favorites, save / import / delete) and live performance (split / layer / transpose / volume per rack slot,
// performance sets, program-change recall and worship templates).
#include "../LivePerformance.h"
#include "../UI/EnterpriseTheme.h"
#include "NativeInstrumentEditor.h"

namespace pulse::native {

class SoundLibraryPanel final : public juce::Component, private juce::ListBoxModel {
 public:
  std::function<int()> slot;                     // the rack slot the page works on
  std::function<void(const juce::String&)> onLoaded;
  SoundLibraryPanel(Engine& engine, SoundLibrary& lib) : e(engine), library(lib) {
    addAndMakeVisible(search); search.setTextToShowWhenEmpty("Search sounds (piano, pad, gospel, organ...)", PulseTheme::muted); search.onTextChange = [this] { update(); };
    addAndMakeVisible(category); category.onChange = [this] { update(); };
    addAndMakeVisible(favoritesOnly); favoritesOnly.onClick = [this] { update(); };
    addAndMakeVisible(list); list.setRowHeight(24); list.setColour(juce::ListBox::backgroundColourId, PulseTheme::panel);
    for (auto* b : {&load, &favorite, &save, &import, &remove}) addAndMakeVisible(b);
    load.setTooltip("Load the selected sound into this rack slot (a native sound already in the slot keeps ringing out)");
    load.onClick = [this] { loadSelected(); };
    favorite.onClick = [this] { if (auto* x = selectedEntry()) { library.setFavorite(x->id, !library.isFavorite(x->id)); update(); } };
    save.setTooltip("Save the slot's current native sound as a user preset"); save.onClick = [this] { askName(); };
    import.setTooltip("Import a .pulsepreset file or a folder of presets / WAV, AIFF, FLAC samples"); import.onClick = [this] { chooseImport(); };
    remove.onClick = [this] { if (auto* x = selectedEntry()) setStatus(library.deleteUserPreset(x->id).isEmpty() ? "Deleted " + x->preset.name : juce::String("Only user presets can be deleted.")); update(); };
    addAndMakeVisible(status); PulseTheme::style(status, 11, false, PulseTheme::muted);
    fillCategories(); update();
  }
  void update() {
    shown = library.search(search.getText(), category.getSelectedId() > 1 ? category.getText() : juce::String(), favoritesOnly.getToggleState());
    list.updateContent(); list.repaint();
  }
  void fillCategories() {
    const auto keep = category.getText(); category.clear(juce::dontSendNotification); category.addItem("All", 1);
    auto cats = library.categories(); cats.add("User"); cats.add("Favorites");
    for (int i = 0; i < cats.size(); ++i) category.addItem(cats[i], i + 2);
    const int at = cats.indexOf(keep); category.setSelectedId(at >= 0 ? at + 2 : 1, juce::dontSendNotification);
  }
  // returns an error or empty
  juce::String loadEntry(int row) {
    if (!juce::isPositiveAndBelow(row, (int)shown.size())) return "Choose a sound.";
    const auto& entry = library.entries()[(size_t)shown[(size_t)row]]; const int k = slot ? slot() : 0;
    const auto notice = perform::loadSound(e, k, entry.preset);
    if (e.instrumentSlot(k).loaded()) for (auto& d : juce::MidiInput::getAvailableDevices()) e.devices.setMidiInputDeviceEnabled(d.identifier, true);
    setStatus(e.instrumentSlot(k).loaded() ? "Instrument " + juce::String(k + 1) + ": " + entry.preset.name + (notice.isNotEmpty() ? " (" + notice + ")" : juce::String()) : notice);
    if (onLoaded) onLoaded(entry.preset.name);
    return e.instrumentSlot(k).loaded() ? juce::String() : notice;
  }
  juce::String saveCurrentAs(const juce::String& name) {
    const int k = slot ? slot() : 0; auto& s = e.instrumentSlot(k);
    auto* p = s.loaded() && !s.sandboxed() ? asNative(s.instance()) : nullptr;
    if (!p) { setStatus("Load a Pulse Studio sound in this slot first."); return "No native instrument."; }
    auto preset = p->currentPreset(); preset.name = name.trim(); preset.category = preset.category.isNotEmpty() ? preset.category : juce::String(typeName(preset.type));
    juce::String id; const auto error = library.saveUserPreset(preset, &id);
    setStatus(error.isEmpty() ? "Saved user preset " + preset.name : error); fillCategories(); update(); return error;
  }
  void selectRowForTest(int row) { list.selectRow(row); }
  int rowCount() const { return (int)shown.size(); }
  juce::String statusText() const { return status.getText(); }
  void setSearchForTest(const juce::String& t) { search.setText(t, true); update(); }
  void resized() override {
    auto r = getLocalBounds(); auto top = r.removeFromTop(26);
    favoritesOnly.setBounds(top.removeFromRight(86)); category.setBounds(top.removeFromRight(120).reduced(1)); search.setBounds(top.reduced(1));
    auto bottom = r.removeFromBottom(22); status.setBounds(bottom);
    auto buttons = r.removeFromBottom(28);
    const int w = buttons.getWidth() / 5; for (auto* b : {&load, &favorite, &save, &import, &remove}) b->setBounds(buttons.removeFromLeft(w).reduced(1, 2));
    list.setBounds(r.reduced(0, 3));
  }

 private:
  Engine& e; SoundLibrary& library; std::vector<int> shown;
  juce::TextEditor search; juce::ComboBox category; juce::ToggleButton favoritesOnly{"Favorites"};
  juce::ListBox list{"Sounds", this};
  juce::TextButton load{"Load to slot"}, favorite{"Favorite"}, save{"Save preset..."}, import{"Import..."}, remove{"Delete"};
  juce::Label status; std::unique_ptr<juce::FileChooser> chooser; std::unique_ptr<juce::AlertWindow> nameDialog;
  void setStatus(const juce::String& t) { status.setText(t, juce::dontSendNotification); }
  const LibraryEntry* selectedEntry() const { const int r = list.getSelectedRow(); return juce::isPositiveAndBelow(r, (int)shown.size()) ? &library.entries()[(size_t)shown[(size_t)r]] : nullptr; }
  void loadSelected() { const auto error = loadEntry(list.getSelectedRow()); if (error.isNotEmpty()) setStatus(error); }
  int getNumRows() override { return (int)shown.size(); }
  void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool sel) override {
    if (!juce::isPositiveAndBelow(row, (int)shown.size())) return;
    const auto& x = library.entries()[(size_t)shown[(size_t)row]];
    g.fillAll(sel ? PulseTheme::active : (row % 2 ? PulseTheme::panel : PulseTheme::header));
    g.setColour(library.isFavorite(x.id) ? juce::Colours::gold : PulseTheme::border); g.setFont(12.f); g.drawText(library.isFavorite(x.id) ? "*" : "-", 4, 0, 14, h, juce::Justification::centred);
    g.setColour(PulseTheme::text); g.drawText(x.preset.name, 22, 0, w / 2, h, juce::Justification::centredLeft);
    g.setColour(PulseTheme::muted); g.setFont(11.f); g.drawText((x.preset.category.isNotEmpty() ? x.preset.category : juce::String(typeName(x.preset.type))) + (x.user ? "  user" : ""), w / 2 + 22, 0, w / 2 - 26, h, juce::Justification::centredLeft);
  }
  void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override { setStatus(loadEntry(row)); }
  void askName() {
    nameDialog = std::make_unique<juce::AlertWindow>("Save user preset", "Name for the current sound of this slot:", juce::MessageBoxIconType::NoIcon);
    nameDialog->addTextEditor("name", "My worship sound"); nameDialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey)); nameDialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<SoundLibraryPanel> self(this);
    nameDialog->enterModalState(true, juce::ModalCallbackFunction::create([self](int r) { if (!self || !self->nameDialog) return; const auto name = self->nameDialog->getTextEditorContents("name"); if (r == 1) self->saveCurrentAs(name); }), false);
  }
  void chooseImport() {
    chooser = std::make_unique<juce::FileChooser>("Import presets or a sample folder", juce::File(), "*.pulsepreset");
    juce::Component::SafePointer<SoundLibraryPanel> self(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories, [self](const juce::FileChooser& fc) {
      if (!self || fc.getResult() == juce::File()) return; int count = 0; const auto error = self->library.importLibrary(fc.getResult(), count);
      self->setStatus(error.isEmpty() ? "Imported " + juce::String(count) + " preset(s)." : error); self->fillCategories(); self->update(); });
  }
};

class PerformancePanel final : public juce::Component, private juce::Timer {
 public:
  std::function<int()> slot;
  explicit PerformancePanel(Engine& engine) : e(engine) {
    const char* names[] = {"Key low", "Key high", "Vel low", "Vel high", "Transpose", "Volume dB"};
    for (int i = 0; i < 6; ++i) {
      auto& f = fields[(size_t)i]; addAndMakeVisible(f.label); addAndMakeVisible(f.slider); f.label.setText(names[i], juce::dontSendNotification); PulseTheme::style(f.label, 11, false, PulseTheme::muted);
      f.slider.setSliderStyle(juce::Slider::IncDecButtons); f.slider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 52, 20); f.slider.onValueChange = [this] { if (!updating) commit(); };
    }
    for (int i = 0; i < 2; ++i) { fields[(size_t)i].slider.setRange(0, 127, 1); fields[(size_t)i].slider.textFromValueFunction = [](double v) { return noteName((int)v); }; fields[(size_t)i].slider.valueFromTextFunction = [](const juce::String& t) { const int n = parseNoteName(t); return n >= 0 ? (double)n : t.getDoubleValue(); }; }
    fields[2].slider.setRange(1, 127, 1); fields[3].slider.setRange(1, 127, 1); fields[4].slider.setRange(-48, 48, 1); fields[5].slider.setRange(-60, 6, .5);
    addAndMakeVisible(takesNotes); takesNotes.onClick = [this] { if (!updating) commit(); }; takesNotes.setTooltip("Off: the slot takes no new notes; what it is playing rings out");
    for (auto* b : {&store, &update, &recall, &remove, &applyTemplate, &resetAll}) addAndMakeVisible(b);
    addAndMakeVisible(sets); sets.setTextWhenNothingSelected("Performance sets"); addAndMakeVisible(templates); templates.addItemList(perform::templateNames(), 1); templates.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(programChange); programChange.setTooltip("MIDI program change n recalls performance set n+1"); programChange.onClick = [this] { e.performanceProgramChange = programChange.getToggleState(); };
    store.onClick = [this] { e.performanceSets.push_back(perform::capture(e, "Set " + juce::String((int)e.performanceSets.size() + 1))); e.activePerformanceSet = (int)e.performanceSets.size() - 1; fillSets(); say("Stored the current rack as " + e.performanceSets.back().name); };
    update.onClick = [this] { const int k = sets.getSelectedId() - 1; if (!juce::isPositiveAndBelow(k, (int)e.performanceSets.size())) return; const auto name = e.performanceSets[(size_t)k].name; e.performanceSets[(size_t)k] = perform::capture(e, name); say("Updated " + name); };
    recall.onClick = [this] { const int k = sets.getSelectedId() - 1; const auto n = perform::recall(e, k); refresh(); say(n.isEmpty() ? "Recalled " + sets.getText() : n); };
    remove.onClick = [this] { const int k = sets.getSelectedId() - 1; if (!juce::isPositiveAndBelow(k, (int)e.performanceSets.size())) return; e.performanceSets.erase(e.performanceSets.begin() + k); e.activePerformanceSet = -1; fillSets(); };
    applyTemplate.onClick = [this] { const auto n = perform::recall(e, perform::makeTemplate(templates.getSelectedId() - 1)); for (auto& d : juce::MidiInput::getAvailableDevices()) e.devices.setMidiInputDeviceEnabled(d.identifier, true); refresh(); say(n.isEmpty() ? templates.getText() + " ready (instruments 1-2)" : n); if (onRackChanged) onRackChanged(); };
    resetAll.onClick = [this] { perform::resetSplits(e); refresh(); say("All slots play the full keyboard at unity volume."); };
    addAndMakeVisible(status); PulseTheme::style(status, 11, false, PulseTheme::muted);
    refresh(); startTimerHz(4);
  }
  ~PerformancePanel() override { stopTimer(); }
  std::function<void()> onRackChanged;
  void refresh() {
    updating = true; auto& p = e.instrumentSlot(slot ? slot() : 0).perform;
    const double v[6] = {(double)p.keyLow.load(), (double)p.keyHigh.load(), (double)p.velLow.load(), (double)p.velHigh.load(), (double)p.transpose.load(), juce::Decibels::gainToDecibels((double)p.volume.load(), -60.0)};
    for (int i = 0; i < 6; ++i) fields[(size_t)i].slider.setValue(v[i], juce::dontSendNotification);
    takesNotes.setToggleState(p.enabled.load(), juce::dontSendNotification); programChange.setToggleState(e.performanceProgramChange.load(), juce::dontSendNotification);
    fillSets(); updating = false;
  }
  void resized() override {
    auto r = getLocalBounds(); const int colW = r.getWidth() / 3;
    for (int i = 0; i < 6; ++i) { auto cell = juce::Rectangle<int>(r.getX() + (i % 3) * colW, r.getY() + (i / 3) * 26, colW, 24); fields[(size_t)i].label.setBounds(cell.removeFromLeft(62)); fields[(size_t)i].slider.setBounds(cell.reduced(1)); }
    r.removeFromTop(54); takesNotes.setBounds(r.removeFromTop(22).removeFromLeft(200));
    auto row = r.removeFromTop(28); sets.setBounds(row.removeFromLeft(row.getWidth() / 3).reduced(1)); const int bw = row.getWidth() / 4; for (auto* b : {&store, &update, &recall, &remove}) b->setBounds(row.removeFromLeft(bw).reduced(1));
    row = r.removeFromTop(28); templates.setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(1)); applyTemplate.setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(1)); resetAll.setBounds(row.reduced(1));
    programChange.setBounds(r.removeFromTop(22)); status.setBounds(r.removeFromTop(22));
  }
  void setFieldForTest(int i, double v) { fields[(size_t)i].slider.setValue(v, juce::sendNotificationSync); }

 private:
  Engine& e; bool updating = false;
  struct Field { juce::Label label; juce::Slider slider; }; std::array<Field, 6> fields;
  juce::ToggleButton takesNotes{"Slot takes new notes"}, programChange{"Program change recalls sets"};
  juce::ComboBox sets, templates; juce::TextButton store{"Store"}, update{"Update"}, recall{"Recall"}, remove{"Delete"}, applyTemplate{"Apply template"}, resetAll{"Reset splits"};
  juce::Label status;
  void say(const juce::String& t) { status.setText(t, juce::dontSendNotification); }
  void fillSets() { const int keep = e.activePerformanceSet; sets.clear(juce::dontSendNotification); for (int i = 0; i < (int)e.performanceSets.size(); ++i) sets.addItem(juce::String(i + 1) + ". " + e.performanceSets[(size_t)i].name, i + 1); if (keep >= 0 && keep < (int)e.performanceSets.size()) sets.setSelectedId(keep + 1, juce::dontSendNotification); }
  void commit() {
    auto& p = e.instrumentSlot(slot ? slot() : 0).perform; auto v = [&](int i) { return fields[(size_t)i].slider.getValue(); };
    const int lo = (int)v(0), hi = std::max(lo, (int)v(1)), vlo = (int)v(2), vhi = std::max(vlo, (int)v(3));
    p.keyLow = lo; p.keyHigh = hi; p.velLow = vlo; p.velHigh = vhi; p.transpose = (int)v(4); p.volume = v(5) <= -60.0 ? 0.f : (float)juce::Decibels::decibelsToGain(v(5)); p.enabled = takesNotes.getToggleState();
    say("Instrument " + juce::String((slot ? slot() : 0) + 1) + ": " + noteName(lo) + "-" + noteName(hi) + (p.transpose.load() ? ", transpose " + juce::String(p.transpose.load()) : juce::String()));
  }
  void timerCallback() override { if (perform::poll(e)) { refresh(); say("Program change: recalled set " + juce::String(e.activePerformanceSet + 1)); if (onRackChanged) onRackChanged(); } }
};

}  // namespace pulse::native
