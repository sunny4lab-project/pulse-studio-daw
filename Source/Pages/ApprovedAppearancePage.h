#pragma once
// Approved UI checkpoint 9: Settings > Appearance (design/approved-ui/README.md "Appearance final decision",
// design/approved-ui/appearance-palettes.png).
//
// Theme      System (follows Windows: Silver in light mode, Midnight in dark mode), Midnight, Silver or Custom. An
//            explicit Midnight or Silver choice overrides the system setting. A click previews at once.
// Custom     the editable palette: background, panels, toolbar, text, icons, accent, borders, fader, knob, selection
//            and an optional meter palette. Graphite is the built-in preset. Saved themes can be saved, renamed,
//            deleted, imported and exported as Pulse Studio theme files (JSON, known colour keys only; anything else
//            is refused or ignored and nothing is executed). Text, secondary text and icons are kept readable
//            (pulse::look::makeReadable) and every correction is reported.
// Every change is visual only: palette tokens and component colours on the message thread. No restart, no audio
// change, and the audio callback reads none of it. The choice and the custom palette persist in appearance.json.
#include "ApprovedSettingsPages.h"
#include "../UI/AppearanceRuntime.h"

class ApprovedAppearancePage final : public juce::Component, private juce::ChangeListener {
  using Pill = pulse::approvedui::Pill;
  using Palette = pulse::look::Palette;
  std::array<std::unique_ptr<Pill>, 4> modes;
  juce::OwnedArray<Pill> actions;
  Pill *saveAs = nullptr, *rename = nullptr, *remove = nullptr, *importBtn = nullptr, *exportBtn = nullptr, *restore = nullptr;
  juce::ComboBox preset;
  pulse::approvedui::Check meterCheck;
  struct Row final : juce::Component {
    ApprovedAppearancePage &o;
    juce::String key, label;
    struct Blank final : juce::Button {
      Blank() : juce::Button("Colour") {}
      void paintButton(juce::Graphics &, bool, bool) override {} // the row paints the swatch
    } swatch;
    juce::TextEditor hexField;
    Row(ApprovedAppearancePage &owner, const juce::String &k, const juce::String &l) : o(owner), key(k), label(l) {
      swatch.setTitle(l + " colour");
      swatch.setTooltip("Choose the " + l.toLowerCase() + " colour");
      swatch.onClick = [this] { o.openPicker(*this); };
      swatch.setWantsKeyboardFocus(true);
      pulse::approvedui::field(hexField, 15.5f);
      hexField.setInputRestrictions(7, "#0123456789abcdefABCDEF");
      hexField.setTitle(l + " hex colour");
      hexField.onReturnKey = [this] { commit(); };
      hexField.onFocusLost = [this] { commit(); };
      addAndMakeVisible(swatch);
      addAndMakeVisible(hexField);
    }
    void commit() {
      juce::Colour c;
      if (pulse::look::parseHex(hexField.getText(), c))
        o.setColour(key, c);
      else
        o.sync();
    }
    void paint(juce::Graphics &g) override {
      g.setColour(PulseTheme::text.withAlpha(isEnabled() ? 1.f : .45f));
      g.setFont(PulseTheme::font(16.f));
      g.drawText(label, getLocalBounds().withWidth(getWidth() - 190), juce::Justification::centredLeft, false);
      auto sw = swatch.getBounds().toFloat().reduced(1.f);
      juce::Colour c;
      pulse::look::parseHex(hexField.getText(), c);
      g.setColour(c.withAlpha(isEnabled() ? 1.f : .4f));
      g.fillRoundedRectangle(sw, 5.f);
      g.setColour(PulseTheme::border.brighter(.3f));
      g.drawRoundedRectangle(sw, 5.f, 1.f);
      if (swatch.hasKeyboardFocus(false)) {
        g.setColour(PulseTheme::accent.brighter(.3f));
        g.drawRoundedRectangle(sw.expanded(2.f), 6.f, 1.4f);
      }
    }
    void resized() override {
      auto r = getLocalBounds().reduced(0, 4);
      hexField.setBounds(r.removeFromRight(110));
      r.removeFromRight(10);
      swatch.setBounds(r.removeFromRight(56));
    }
  };
  juce::OwnedArray<Row> rows;
  juce::Rectangle<int> themeCard, customCard, tileArea;
  std::array<juce::Rectangle<int>, 4> tiles;
  juce::StringArray notes;
  juce::String message;
  bool edited = false;
  std::unique_ptr<juce::FileChooser> chooser;
  juce::Component::SafePointer<juce::CallOutBox> picker;
  juce::String pickerKey;

  static juce::LookAndFeel *laf() { return &juce::LookAndFeel::getDefaultLookAndFeel(); }
  static juce::String keyLabel(const juce::String &k) {
    if (k == "background") return "Background";
    if (k == "panels") return "Panels";
    if (k == "toolbar") return "Toolbar";
    if (k == "text") return "Text";
    if (k == "icons") return "Icons";
    if (k == "accent") return "Accent";
    if (k == "borders") return "Borders";
    if (k == "fader") return "Fader";
    if (k == "knob") return "Knob";
    if (k == "selection") return "Selection";
    if (k == "meterLow") return "Meter low";
    if (k == "meterMid") return "Meter mid";
    if (k == "meterHigh") return "Meter high";
    return k;
  }
  juce::Array<Palette> saved() const {
    if (!persistEnabled)
      return testThemes;
    auto all = pulse::look::themeList();
    all.remove(0); // Graphite (built in)
    return all;
  }
  void persist() {
    if (persistEnabled)
      pulse::look::save();
  }
  void apply(const Palette &p, bool switchToCustom) {
    auto q = p;
    notes = pulse::look::makeReadable(q);
    auto &s = pulse::look::state();
    s.custom = q;
    if (switchToCustom)
      s.mode = pulse::look::CustomMode;
    if (s.mode == pulse::look::CustomMode)
      pulse::look::activate(laf());
    persist();
    sync();
  }
  void changeListenerCallback(juce::ChangeBroadcaster *b) override {
    if (auto *sel = dynamic_cast<juce::ColourSelector *>(b))
      setColour(pickerKey, sel->getCurrentColour().withAlpha(1.f));
  }
  void openPicker(Row &row) {
    auto *sel = new juce::ColourSelector(juce::ColourSelector::showColourAtTop | juce::ColourSelector::showSliders | juce::ColourSelector::showColourspace);
    sel->setSize(300, 360);
    Palette p = pulse::look::state().custom;
    if (auto *f = pulse::look::field(p, row.key))
      sel->setCurrentColour(*f, juce::dontSendNotification);
    pickerKey = row.key;
    sel->addChangeListener(this);
    picker = &juce::CallOutBox::launchAsynchronously(std::unique_ptr<juce::Component>(sel), row.swatch.getScreenBounds(), nullptr);
  }
  void refreshPresets() {
    preset.clear(juce::dontSendNotification);
    preset.addItem("Graphite (preset)", 1);
    auto list = saved();
    for (int i = 0; i < list.size(); ++i)
      preset.addItem(list[i].name, i + 2);
    const auto name = pulse::look::state().custom.name;
    int id = 1;
    for (int i = 0; i < list.size(); ++i)
      if (list[i].name == name)
        id = i + 2;
    preset.setSelectedId(id, juce::dontSendNotification);
  }
  void askName(const juce::String &title, const juce::String &initial, std::function<void(juce::String)> done) {
    auto *w = new juce::AlertWindow(title, "Theme name (letters, numbers and spaces, up to 48 characters).", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("name", initial);
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<ApprovedAppearancePage> self(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w, done](int r) {
      if (self && r == 1)
        done(w->getTextEditorContents("name"));
    }), true);
  }
  static juce::String cleanName(const juce::String &n) { return n.retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_()").trim().substring(0, 48).trim(); }

public:
  bool persistEnabled = true; // tests: never the user's appearance file unless a temporary file is set
  std::function<void()> onChanged;
  ApprovedAppearancePage() {
    const char *names[] = {"System", "Midnight", "Silver", "Custom"};
    for (int i = 0; i < 4; ++i) {
      modes[(size_t)i] = std::make_unique<Pill>(names[i], Pill::segment, 17.f);
      auto *b = modes[(size_t)i].get();
      b->setTitle(juce::String("Theme: ") + names[i]);
      b->onClick = [this, i] { setMode(i); };
      addAndMakeVisible(*b);
    }
    modes[0]->setTooltip("Follow Windows: Silver in light mode, Midnight in dark mode");
    modes[3]->setTooltip("Your custom palette (Graphite preset or a saved theme)");
    auto add = [this](const char *t, const char *tip) {
      auto *b = actions.add(new Pill(t, Pill::outline, 15.5f));
      b->setTooltip(tip);
      addAndMakeVisible(b);
      return b;
    };
    saveAs = add("Save as...", "Save the custom palette as a named theme");
    rename = add("Rename...", "Rename the selected saved theme");
    remove = add("Delete", "Delete the selected saved theme (the Graphite preset stays)");
    importBtn = add("Import...", "Import a Pulse Studio theme file (.json; colours only)");
    exportBtn = add("Export...", "Export the custom palette as a Pulse Studio theme file");
    restore = add("Restore", "Discard unsaved edits: back to the selected preset or saved theme");
    saveAs->onClick = [this] {
      askName("Save theme", pulse::look::state().custom.name == "Graphite" ? juce::String("My theme") : pulse::look::state().custom.name, [this](juce::String n) { saveAsNamed(n); });
    };
    rename->onClick = [this] {
      if (preset.getSelectedId() > 1)
        askName("Rename theme", pulse::look::state().custom.name, [this](juce::String n) { renameSelected(n); });
    };
    remove->onClick = [this] { deleteSelected(); };
    restore->onClick = [this] { restoreSelected(); };
    exportBtn->onClick = [this] {
      chooser = std::make_unique<juce::FileChooser>("Export theme", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(cleanName(pulse::look::state().custom.name) + ".json"), "*.json");
      juce::Component::SafePointer<ApprovedAppearancePage> self(this);
      chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [self](const juce::FileChooser &f) {
        if (self && f.getResult() != juce::File())
          self->exportTo(f.getResult());
      });
    };
    importBtn->onClick = [this] {
      chooser = std::make_unique<juce::FileChooser>("Import theme", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.json");
      juce::Component::SafePointer<ApprovedAppearancePage> self(this);
      chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self](const juce::FileChooser &f) {
        if (self && f.getResult().existsAsFile())
          self->importFrom(f.getResult());
      });
    };
    pulse::approvedui::combo(preset);
    preset.setTitle("Custom theme preset");
    preset.onChange = [this] { choosePreset(preset.getSelectedId()); };
    addAndMakeVisible(preset);
    meterCheck.setTitle("Custom meter colours");
    meterCheck.setTooltip("Use your own meter colours (clip red and status colours are kept)");
    meterCheck.onClick = [this] {
      auto p = pulse::look::state().custom;
      p.customMeter = meterCheck.getToggleState();
      edited = true;
      apply(p, true);
    };
    addAndMakeVisible(meterCheck);
    for (auto &k : pulse::look::keys())
      addAndMakeVisible(rows.add(new Row(*this, k, keyLabel(k))));
    sync();
  }
  ~ApprovedAppearancePage() override {
    if (picker)
      picker->dismiss();
  }
  // ---- actions (also the test hooks) ----
  void setMode(int m) {
    auto &s = pulse::look::state();
    s.mode = juce::jlimit(0, 3, m);
    pulse::look::activate(laf());
    persist();
    message.clear();
    sync();
    if (onChanged)
      onChanged();
  }
  void setColour(const juce::String &key, juce::Colour c) {
    auto p = pulse::look::state().custom;
    auto *f = pulse::look::field(p, key);
    if (f == nullptr || *f == c)
      return;
    *f = c;
    if (key.startsWith("meter"))
      p.customMeter = true;
    edited = true;
    message.clear();
    apply(p, true);
  }
  void choosePreset(int id) {
    if (id == 1) {
      edited = false;
      apply(pulse::look::graphite(), true);
      return;
    }
    auto list = saved();
    if (juce::isPositiveAndBelow(id - 2, list.size())) {
      edited = false;
      apply(list[id - 2], true);
    }
  }
  bool saveAsNamed(const juce::String &raw) {
    const auto n = cleanName(raw);
    if (n.isEmpty() || n.equalsIgnoreCase("Graphite")) {
      message = "Choose another name: Graphite is the built-in preset.";
      sync();
      return false;
    }
    auto list = saved();
    auto p = pulse::look::state().custom;
    p.name = n;
    bool replaced = false;
    for (auto &t : list)
      if (t.name.equalsIgnoreCase(n)) {
        t = p;
        replaced = true;
      }
    if (!replaced)
      list.add(p);
    pulse::look::state().custom = p;
    if (persistEnabled)
      pulse::look::saveThemes(list);
    else
      testThemes = list;
    edited = false;
    message = (replaced ? "Updated " : "Saved ") + n;
    refreshPresets();
    sync();
    return true;
  }
  bool renameSelected(const juce::String &raw) {
    const auto n = cleanName(raw);
    auto list = saved();
    const int i = preset.getSelectedId() - 2;
    if (!juce::isPositiveAndBelow(i, list.size()) || n.isEmpty() || n.equalsIgnoreCase("Graphite"))
      return false;
    for (int k = 0; k < list.size(); ++k)
      if (k != i && list[k].name.equalsIgnoreCase(n)) {
        message = "A theme named " + n + " already exists.";
        sync();
        return false;
      }
    list.getReference(i).name = n;
    pulse::look::state().custom.name = n;
    if (persistEnabled)
      pulse::look::saveThemes(list);
    else
      testThemes = list;
    message = "Renamed to " + n;
    refreshPresets();
    sync();
    return true;
  }
  bool deleteSelected() {
    auto list = saved();
    const int i = preset.getSelectedId() - 2;
    if (!juce::isPositiveAndBelow(i, list.size()))
      return false;
    const auto n = list[i].name;
    list.remove(i);
    if (persistEnabled)
      pulse::look::saveThemes(list);
    else
      testThemes = list;
    message = "Deleted " + n;
    edited = false;
    apply(pulse::look::graphite(), false);
    refreshPresets();
    return true;
  }
  void restoreSelected() {
    message = "Restored";
    choosePreset(preset.getSelectedId());
  }
  bool exportTo(const juce::File &f) {
    const bool ok = f.replaceWithText(pulse::look::toJson(pulse::look::state().custom));
    message = ok ? "Exported " + f.getFileName() : "Could not write " + f.getFileName();
    sync();
    return ok;
  }
  bool importFrom(const juce::File &f) {
    juce::String why;
    Palette p;
    if (f.getSize() > 65536 || !pulse::look::fromJson(f.loadFileAsString(), p, why)) {
      message = "Not imported: " + (why.isEmpty() ? juce::String("theme file is too large") : why);
      sync();
      return false;
    }
    pulse::look::state().custom = p;
    if (!saveAsNamed(p.name.equalsIgnoreCase("Graphite") ? juce::String("Imported Graphite") : p.name))
      return false;
    apply(pulse::look::state().custom, true);
    message = "Imported " + pulse::look::state().custom.name;
    sync();
    return true;
  }
  // Test hooks
  juce::Array<Palette> testThemes; // saved themes when persistEnabled is false (tests never touch the user's file)
  juce::String messageForTest() const { return message; }
  juce::StringArray notesForTest() const { return notes; }
  int modeForTest() const { return pulse::look::state().mode; }
  juce::Button &modeButtonForTest(int i) { return *modes[(size_t)i]; }
  int presetCountForTest() const { return preset.getNumItems(); }
  juce::String hexForTest(const juce::String &key) const {
    for (auto *r : rows)
      if (r->key == key)
        return r->hexField.getText();
    return {};
  }
  void typeHexForTest(const juce::String &key, const juce::String &hex) {
    for (auto *r : rows)
      if (r->key == key) {
        r->hexField.setText(hex, false);
        r->commit();
      }
  }
  void sync() {
    const auto &s = pulse::look::state();
    for (int i = 0; i < 4; ++i)
      modes[(size_t)i]->setToggleState(s.mode == i, juce::dontSendNotification);
    auto p = s.custom;
    for (auto *r : rows)
      if (auto *f = pulse::look::field(p, r->key)) {
        if (!r->hexField.hasKeyboardFocus(false))
          r->hexField.setText(pulse::look::hex(*f).toUpperCase(), false);
        r->setEnabled(!r->key.startsWith("meter") || p.customMeter);
        r->repaint();
      }
    meterCheck.setToggleState(p.customMeter, juce::dontSendNotification);
    const bool savedSel = preset.getSelectedId() > 1;
    rename->setEnabled(savedSel);
    remove->setEnabled(savedSel);
    if (preset.getNumItems() == 0)
      refreshPresets();
    repaint();
  }
  void visibilityChanged() override {
    if (isVisible()) {
      refreshPresets();
      sync();
    }
  }
  void paint(juce::Graphics &g) override {
    auto card = [&](juce::Rectangle<int> r, const juce::String &title) {
      g.setColour(PulseTheme::panel);
      g.fillRoundedRectangle(r.toFloat().reduced(.5f), 8.f);
      g.setColour(PulseTheme::border);
      g.drawRoundedRectangle(r.toFloat().reduced(.5f), 8.f, 1.f);
      g.setColour(PulseTheme::text);
      g.setFont(PulseTheme::font(19.f));
      g.drawText(title, r.reduced(20, 0).withTrimmedTop(14).removeFromTop(28), juce::Justification::centredLeft, false);
    };
    card(themeCard, "Theme");
    card(customCard, "Custom theme");
    const auto &s = pulse::look::state();
    {
      auto t = themeCard.reduced(20, 0);
      g.setColour(PulseTheme::muted);
      g.setFont(PulseTheme::font(15.f));
      const juce::String now = s.legacy ? juce::String("design colours (regression mode)") : s.active.name;
      g.drawFittedText(juce::String("System follows Windows: Silver in light mode, Midnight in dark mode (Windows is ") + (s.systemDark ? "dark" : "light") + "). Showing: " + now + ".",
                       juce::Rectangle<int>(t.getX(), modes[0]->getBottom() + 8, t.getWidth(), 24), juce::Justification::centredLeft, 1, .85f);
      const Palette pal[] = {s.systemDark ? pulse::look::midnight() : pulse::look::silver(), pulse::look::midnight(), pulse::look::silver(), s.custom};
      for (int i = 0; i < 4; ++i)
        paintTile(g, tiles[(size_t)i], pal[i], s.mode == i, i == 0 ? "System" : i == 3 ? s.custom.name : pal[i].name);
    }
    {
      auto t = customCard.reduced(20, 0);
      g.setColour(PulseTheme::text);
      g.setFont(PulseTheme::font(16.f));
      g.drawText("Custom meter colours", juce::Rectangle<int>(meterCheck.getRight() + 8, meterCheck.getY(), 260, meterCheck.getHeight()), juce::Justification::centredLeft, false);
      auto n = juce::Rectangle<int>(t.getX(), customCard.getBottom() - 34, t.getWidth(), 24);
      g.setColour(PulseTheme::muted);
      g.setFont(PulseTheme::font(14.5f));
      juce::String text = message;
      if (notes.size() > 0)
        text = (text.isNotEmpty() ? text + ". " : juce::String()) + notes.joinIntoString("; ");
      if (text.isEmpty() && edited)
        text = s.custom.name + " edited: Save as... keeps it as a theme; Restore discards the edits.";
      if (text.isEmpty())
        text = "Changes preview at once and are saved automatically. Colours only; no restart and no effect on audio.";
      g.drawFittedText(text, n, juce::Justification::centredLeft, 1, .85f);
    }
  }
  // A small approved-mixer preview in the palette's own colours (appearance-palettes.png).
  static void paintTile(juce::Graphics &g, juce::Rectangle<int> r, const Palette &p, bool selected, const juce::String &name) {
    if (r.isEmpty())
      return;
    auto f = r.toFloat();
    g.setColour(p.background);
    g.fillRoundedRectangle(f, 7.f);
    auto top = f.removeFromTop(18.f);
    g.setColour(p.toolbar);
    g.fillRoundedRectangle(top.withHeight(18.f), 7.f);
    g.fillRect(top.withTrimmedTop(9.f));
    g.setColour(p.text);
    g.fillRoundedRectangle(top.getX() + 10.f, top.getCentreY() - 2.f, 34.f, 4.f, 2.f);
    auto body = f.reduced(8.f, 8.f);
    const juce::uint32 colours[] = {0xff4a8be5, 0xff9a6ee0, 0xff4fc6c0, 0xffe76fae, 0xfff08a5d, 0xfff0d24a};
    const int n = 6;
    const float w = (body.getWidth() - (n - 1) * 4.f) / n;
    for (int i = 0; i < n; ++i) {
      auto s = juce::Rectangle<float>(body.getX() + i * (w + 4.f), body.getY(), w, body.getHeight());
      g.setColour(p.panel);
      g.fillRoundedRectangle(s, 3.f);
      g.setColour(juce::Colour(colours[i]));
      g.fillRect(s.getX() + 3.f, s.getY() + 5.f, s.getWidth() - 6.f, 2.f);
      g.setColour(p.knob);
      g.fillEllipse(s.getCentreX() - 4.f, s.getY() + 11.f, 8.f, 8.f);
      const float fy = s.getY() + 26.f + (float)((i * 7) % 12);
      g.setColour(p.border.brighter(.2f));
      g.fillRect(s.getCentreX() - 4.5f, s.getY() + 24.f, 1.5f, s.getHeight() - 36.f);
      g.setColour(p.fader);
      g.fillRoundedRectangle(s.getCentreX() - 8.f, fy, 8.f, 5.f, 1.f);
      const auto ml = p.customMeter ? p.meterLow : juce::Colour(0xff5bbd4c);
      g.setColour(ml);
      g.fillRect(s.getCentreX() + 3.f, s.getY() + 24.f + 12.f, 2.f, s.getHeight() - 48.f);
      g.setColour(p.muted);
      g.fillRect(s.getX() + 4.f, s.getBottom() - 8.f, s.getWidth() - 8.f, 2.f);
    }
    g.setColour(selected ? p.accent : p.border.brighter(.3f));
    g.drawRoundedRectangle(r.toFloat().reduced(.5f), 7.f, selected ? 2.f : 1.f);
    g.setColour(PulseTheme::text);
    g.setFont(PulseTheme::font(15.f));
    g.drawText(name, r.withY(r.getBottom() + 4).withHeight(22), juce::Justification::centred, false);
  }
  // Height the page needs at a width (Settings scrolls it when the window is shorter: scroll, never squeeze).
  int preferredHeight(int w) const {
    const int cols = w - 40 >= 900 ? 3 : 2, per = (rows.size() + cols - 1) / cols;
    return 290 + 14 + 54 + 40 + 14 + per * 38 + 34 + 40;
  }
  void mouseUp(const juce::MouseEvent &e) override {
    for (int i = 0; i < 4; ++i)
      if (tiles[(size_t)i].contains(e.getPosition()))
        setMode(i);
  }
  void resized() override {
    auto r = getLocalBounds();
    themeCard = r.removeFromTop(juce::jlimit(250, 330, r.getHeight() * 38 / 100));
    r.removeFromTop(14);
    customCard = r;
    {
      auto t = themeCard.reduced(20, 0);
      t.removeFromTop(54);
      auto seg = t.removeFromTop(40).withWidth(std::min(520, t.getWidth()));
      const int bw = seg.getWidth() / 4;
      for (auto &b : modes)
        b->setBounds(seg.removeFromLeft(bw).reduced(2, 0));
      t.removeFromTop(42);
      auto tr = t.withTrimmedBottom(36);
      const int tw = std::min(230, (tr.getWidth() - 3 * 18) / 4), th = std::min(tr.getHeight(), tw * 62 / 100);
      for (int i = 0; i < 4; ++i)
        tiles[(size_t)i] = juce::Rectangle<int>(tr.getX() + i * (tw + 18), tr.getY(), tw, th);
    }
    {
      auto t = customCard.reduced(20, 0);
      t.removeFromTop(54);
      auto bar = t.removeFromTop(40);
      preset.setBounds(bar.removeFromLeft(juce::jlimit(180, 260, bar.getWidth() / 4)));
      bar.removeFromLeft(12);
      const int n = actions.size(), bw = juce::jmin(118, (bar.getWidth() - (n - 1) * 8) / n);
      for (int i = 0; i < n; ++i) {
        actions[i]->setBounds(bar.removeFromLeft(bw));
        bar.removeFromLeft(8);
      }
      t.removeFromTop(14);
      t.removeFromBottom(40);
      auto meterRow = t.removeFromBottom(34);
      meterCheck.setBounds(meterRow.removeFromLeft(30));
      const int cols = t.getWidth() >= 900 ? 3 : 2, per = (rows.size() + cols - 1) / cols;
      const int cw = (t.getWidth() - (cols - 1) * 30) / cols, rh = juce::jlimit(30, 44, t.getHeight() / std::max(1, per));
      for (int i = 0; i < rows.size(); ++i)
        rows[i]->setBounds(t.getX() + (i / per) * (cw + 30), t.getY() + (i % per) * rh, cw, rh);
    }
  }
};
