#include "PluginEditor.h"

static juce::Font font(float h, bool bold = false) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }

DukuLook::DukuLook() {
    setColour(juce::ResizableWindow::backgroundColourId, ui::black);
    setColour(juce::Label::textColourId, ui::white);
    setColour(juce::ComboBox::backgroundColourId, ui::metal);
    setColour(juce::ComboBox::textColourId, ui::white);
    setColour(juce::ComboBox::outlineColourId, ui::metal.brighter(0.2f));
    setColour(juce::ComboBox::arrowColourId, ui::orange);
    setColour(juce::PopupMenu::backgroundColourId, ui::panel);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, ui::orange);
    setColour(juce::PopupMenu::highlightedTextColourId, ui::black);
    setColour(juce::TextEditor::backgroundColourId, ui::metal);
    setColour(juce::TextEditor::textColourId, ui::white);
    setColour(juce::TextEditor::focusedOutlineColourId, ui::orange);
    setColour(juce::ListBox::backgroundColourId, ui::panel);
    setColour(juce::TextButton::buttonColourId, ui::metal);
    setColour(juce::TextButton::buttonOnColourId, ui::orange);
    setColour(juce::TextButton::textColourOffId, ui::white);
    setColour(juce::TextButton::textColourOnId, ui::black);
    setColour(juce::ToggleButton::tickColourId, ui::orange);
    setColour(juce::AlertWindow::backgroundColourId, ui::panel);
    setColour(juce::AlertWindow::textColourId, ui::white);
}

void DukuLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) {
    auto area = juce::Rectangle<int>(x, y, w, h).toFloat();
    const float r = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f - 3.0f, cx = area.getCentreX(), cy = area.getCentreY();
    const float angle = a0 + pos * (a1 - a0);
    juce::Path track, value;
    track.addCentredArc(cx, cy, r, r, 0, a0, a1, true);
    value.addCentredArc(cx, cy, r, r, 0, a0, angle, true);
    g.setColour(ui::metal);  g.strokePath(track, juce::PathStrokeType(3.0f));
    g.setColour(ui::orange); g.strokePath(value, juce::PathStrokeType(3.0f));
    const float k = r - 5.0f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff55555c), cx - k, cy - k, juce::Colour(0xff17171a), cx + k, cy + k, false));
    g.fillEllipse(cx - k, cy - k, 2 * k, 2 * k);
    g.setColour(ui::yellow);
    g.drawLine(cx + std::sin(angle) * k * 0.35f, cy - std::cos(angle) * k * 0.35f,
               cx + std::sin(angle) * k * 0.9f, cy - std::cos(angle) * k * 0.9f, 2.5f);
}

void DukuLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down) {
    auto r = b.getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(down ? ui::yellow : over ? base.brighter(0.15f) : base);
    g.fillRoundedRectangle(r, 5.0f);
    if (b.getToggleState()) { g.setColour(ui::yellow); g.drawRoundedRectangle(r, 5.0f, 1.5f); }
}

Control::Control(juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& label) {
    title.setText(label, juce::dontSendNotification);
    title.setFont(font(11.0f));
    title.setJustificationType(juce::Justification::centred);
    title.setColour(juce::Label::textColourId, ui::grey);
    title.setMinimumHorizontalScale(0.7f);
    addAndMakeVisible(title);
    auto* p = s.getParameter(id);
    jassert(p != nullptr);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(p)) {
        if (choice->choices.size() == 2 && choice->choices[0] == "Off") {
            toggle = std::make_unique<juce::ToggleButton>();
            addAndMakeVisible(*toggle);
            toggleLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(s, id, *toggle);
        } else {
            menu = std::make_unique<juce::ComboBox>();
            menu->addItemList(choice->choices, 1);
            addAndMakeVisible(*menu);
            menuLink = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(s, id, *menu);
        }
    } else {
        knob = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        knob->setPopupDisplayEnabled(true, true, nullptr);
        addAndMakeVisible(*knob);
        knobLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(s, id, *knob);
        knob->setDoubleClickReturnValue(true, (double) p->convertFrom0to1(p->getDefaultValue()));
    }
}

void Control::resized() {
    auto r = getLocalBounds();
    title.setBounds(r.removeFromBottom(14));
    if (knob) knob->setBounds(r);
    if (menu) menu->setBounds(r.withSizeKeepingCentre(r.getWidth() - 2, 24));
    if (toggle) toggle->setBounds(r.withSizeKeepingCentre(28, 26));
}

void Page::addSection(juce::AudioProcessorValueTreeState& s, const juce::String& title, int x, int y, int cols,
                      const juce::String& prefix, const juce::String& ids) {
    const auto list = juce::StringArray::fromTokens(ids, " ", "");
    const int rows = (list.size() + cols - 1) / cols;
    sections.push_back({ title, { x, y, cols * 76 + 8, rows * 66 + 22 } });
    for (int i = 0; i < list.size(); ++i) {
        const auto id = prefix + list[i];
        auto name = s.getParameter(id)->getName(64);
        if (prefix.isNotEmpty()) name = name.substring(2);
        auto* c = controls.add(new Control(s, id, name));
        c->setBounds(x + 4 + (i % cols) * 76, y + 20 + (i / cols) * 66, 76, 64);
        addAndMakeVisible(c);
    }
}

void Page::paint(juce::Graphics& g) {
    for (auto& s : sections) {
        g.setColour(ui::panel);  g.fillRoundedRectangle(s.area.toFloat(), 8.0f);
        g.setColour(ui::orange); g.setFont(font(11.0f, true));
        g.drawText(s.title, s.area.withHeight(20).reduced(8, 2), juce::Justification::centredLeft);
    }
}

DukuEditor::DukuEditor(DukuProcessor& p)
    : AudioProcessorEditor(p), proc(p), keyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard) {
    setLookAndFeel(&look);
    addAndMakeVisible(content);
    content.setBounds(0, 0, 1200, 780);
    auto& s = proc.apvts;

    for (juce::Component* c : std::initializer_list<juce::Component*> { &search, &category, &list, &prev, &next, &save, &fav, &saveAs,
                                                                       &rename, &remove, &importB, &exportB, &presetLabel, &keyboard, &strip })
        content.addAndMakeVisible(c);

    presetLabel.setBounds(400, 18, 360, 36);
    presetLabel.setJustificationType(juce::Justification::centred);
    presetLabel.setFont(font(20.0f, true));
    presetLabel.setColour(juce::Label::backgroundColourId, ui::metal);
    presetLabel.setColour(juce::Label::textColourId, ui::yellow);
    prev.setBounds(360, 18, 36, 36);
    next.setBounds(764, 18, 36, 36);
    save.setBounds(810, 18, 80, 36);
    master = std::make_unique<Control>(s, "master", "Master");
    master->setBounds(1110, 4, 76, 66);
    content.addAndMakeVisible(*master);

    search.setBounds(10, 82, 250, 28);
    search.setTextToShowWhenEmpty("Search sounds...", ui::grey);
    search.onTextChange = [this] { filter(); };
    category.setBounds(10, 116, 250, 28);
    category.addItemList({ "All sounds", "Favourites", "User", "Pianos", "Gospel", "Synths", "Cinematic", "African-Inspired",
                           "Bells and Mallets", "Strings and Choir", "Experimental" }, 1);
    category.setSelectedId(1, juce::dontSendNotification);
    category.onChange = [this] { filter(); };
    list.setModel(this);
    list.setRowHeight(24);
    list.setBounds(10, 150, 250, 424);
    juce::TextButton* grid[] = { &fav, &saveAs, &rename, &remove, &importB, &exportB };
    for (int i = 0; i < 6; ++i) grid[i]->setBounds(10 + (i % 2) * 127, 580 + (i / 2) * 31, 123, 28);

    // quick strip: both layers and the blend, always visible
    strip.setBounds(270, 82, 920, 96);
    strip.addSection(s, "LAYER A", 0, 0, 5, "A_", "on source sound wave vol");
    strip.addSection(s, "LAYER B", 532, 0, 5, "B_", "on source sound wave vol");
    blend = std::make_unique<Control>(s, "blend", "A / B Blend");
    blend->setBounds(418, 16, 84, 72);
    strip.addAndMakeVisible(*blend);

    const juce::String prefix[2] = { "A_", "B_" };
    for (int l = 0; l < 2; ++l) {
        auto& page = pages[l];
        page.addSection(s, "SAMPLE", 0, 0, 4, prefix[l], "start end loop reverse");
        page.addSection(s, "PITCH AND MIX", 320, 0, 5, prefix[l], "octave semi pan glide velsens");
        page.addSection(s, "OSCILLATORS", 0, 94, 5, prefix[l], "wave wtpos unison detune sub wave2 osc2 osc2semi noise");
        page.addSection(s, "FILTER AND FILTER ENVELOPE", 396, 94, 5, prefix[l], "ftype cutoff reso fenv drive fatt fdec fsus frel lchorus");
        page.addSection(s, "AMP ENVELOPE", 0, 254, 4, prefix[l], "att dec sus rel");
        page.addSection(s, "LFO", 320, 254, 5, prefix[l], "lforate lfoshape lfopitch lfocut lfoamp");
        page.addSection(s, "VELOCITY AND KEY RANGE", 0, 348, 4, prefix[l], "vello velhi keylo keyhi");
        page.addSection(s, "PITCH ENVELOPE", 320, 348, 2, prefix[l], "penv ptime");
    }
    pages[0].addAndMakeVisible(loadA); loadA.setBounds(720, 24, 150, 34); loadA.onClick = [this] { sampleMenu(0); };
    pages[1].addAndMakeVisible(loadB); loadB.setBounds(720, 24, 150, 34); loadB.onClick = [this] { sampleMenu(1); };

    auto& fx = pages[2];
    fx.addSection(s, "DRIVE", 0, 0, 2, "", "dist sat");
    fx.addSection(s, "COMPRESSOR", 168, 0, 2, "", "compthr compratio");
    fx.addSection(s, "PARAMETRIC EQ", 336, 0, 4, "", "eqlow eqfreq eqmid eqhigh");
    fx.addSection(s, "MODULATION", 0, 100, 3, "", "chorus phaser flanger");
    fx.addSection(s, "STEREO DELAY", 244, 100, 3, "", "dtime dfb dmix");
    fx.addSection(s, "REVERB", 488, 100, 3, "", "rsize rdamp rmix");
    fx.addSection(s, "WIDTH", 732, 100, 1, "", "width");

    auto& set = pages[3];
    set.addSection(s, "MIDI", 0, 0, 2, "", "bendrange");
    for (juce::Component* c : std::initializer_list<juce::Component*> { &size, &folder, &panicB, &info }) set.addAndMakeVisible(c);
    size.setBounds(180, 24, 180, 28);
    size.addItemList({ "Size 75%", "Size 100%", "Size 125%", "Size 150%" }, 1);
    size.setTextWhenNothingSelected("Interface size");
    size.onChange = [this] { const int w = 900 + (size.getSelectedId() - 1) * 300; setSize(w, w * 13 / 20); };
    folder.setBounds(380, 24, 170, 28);
    folder.onClick = [] { DukuProcessor::userFolder().revealToUser(); };
    panicB.setBounds(566, 24, 140, 28);
    panicB.onClick = [this] { proc.panic = true; };
    info.setBounds(0, 110, 900, 80);
    info.setText("THE DUKU VST 1.0 - free virtual instrument.\nDrag knobs up or down. Double-click a knob to reset it.\n"
                 "Sample names for multisamples end in a note, for example Flute_C4.wav (C4 = MIDI 60).", juce::dontSendNotification);

    const char* tabNames[] = { "LAYER A", "LAYER B", "EFFECTS", "SETTINGS" };
    for (int i = 0; i < 4; ++i) {
        tabs[(size_t) i].setButtonText(tabNames[i]);
        tabs[(size_t) i].setBounds(270 + i * 130, 186, 124, 30);
        tabs[(size_t) i].onClick = [this, i] { showPage(i); };
        content.addAndMakeVisible(tabs[(size_t) i]);
        content.addChildComponent(pages[i]);
        pages[i].setBounds(270, 224, 920, 448);
    }
    showPage(0);

    keyboard.setBounds(10, 680, 1180, 90);
    keyboard.setAvailableRange(24, 108);
    keyboard.setKeyWidth(1180.0f / 50.0f);
    keyboard.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, ui::orange);
    keyboard.setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, ui::yellow.withAlpha(0.4f));

    prev.onClick = [this] { step(-1); };
    next.onClick = [this] { step(1); };
    save.onClick = saveAs.onClick = [this] {
        askName("Save preset", proc.presetName, [this](juce::String n) { proc.saveUserPreset(n); filter(); }); };
    fav.onClick = [this] { proc.toggleFavourite(proc.presetName); filter(); };
    rename.onClick = [this] { renamePreset(); };
    remove.onClick = [this] { deletePreset(); };
    importB.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Import preset", juce::File(), "*.dukupreset");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this](const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) { proc.importPreset(fc.getResult()); filter(); } });
    };
    exportB.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Export preset", juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
                                                      .getChildFile(juce::File::createLegalFileName(proc.presetName) + ".dukupreset"), "*.dukupreset");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                             [this](const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) fc.getResult().replaceWithText(proc.currentStateText(), false, false, "\n"); });
    };

    filter();
    setResizable(true, true);
    setResizeLimits(900, 585, 1800, 1170);
    getConstrainer()->setFixedAspectRatio(1200.0 / 780.0);
    setSize(1200, 780);
    startTimerHz(24);
}

DukuEditor::~DukuEditor() { list.setModel(nullptr); setLookAndFeel(nullptr); }

void DukuEditor::resized() { content.setTransform(juce::AffineTransform::scale((float) getWidth() / 1200.0f)); }

void DukuEditor::paintContent(juce::Graphics& g) {
    g.fillAll(ui::black);
    // DUKU logo: orange disc, black D, yellow waveform
    g.setColour(ui::orange); g.fillEllipse(14, 12, 48, 48);
    juce::Path d; d.startNewSubPath(28, 22); d.lineTo(36, 22); d.cubicTo(56, 22, 56, 50, 36, 50); d.lineTo(28, 50); d.closeSubPath();
    g.setColour(ui::black); g.fillPath(d);
    juce::Path w; w.startNewSubPath(20, 36); w.lineTo(30, 36); w.lineTo(34, 28); w.lineTo(39, 44); w.lineTo(43, 36); w.lineTo(56, 36);
    g.setColour(ui::yellow); g.strokePath(w, juce::PathStrokeType(2.5f));
    g.setColour(ui::white);  g.setFont(font(28.0f, true)); g.drawText("THE DUKU", 72, 14, 200, 30, juce::Justification::centredLeft);
    g.setColour(ui::orange); g.setFont(font(12.0f, true)); g.drawText("VIRTUAL INSTRUMENT", 73, 44, 200, 16, juce::Justification::centredLeft);
    for (int i = 0; i < 16; ++i) {
        g.setColour(meter * 16.0f > (float) i ? (i > 12 ? ui::yellow : ui::orange) : ui::metal);
        g.fillRect(906 + i * 12, 30, 9, 12);
    }
    g.setColour(ui::orange); g.fillRect(0, 74, 1200, 2);
}

void DukuEditor::timerCallback() {
    meter = juce::jmax(proc.outputPeak.load(), meter * 0.82f);
    content.repaint(900, 26, 200, 20);
    presetLabel.setText(proc.presetName, juce::dontSendNotification);
}

void DukuEditor::filter() {
    shown.clear();
    const auto text = search.getText().trim();
    const auto cat = category.getText();
    const auto favs = proc.favourites();
    for (int i = 0; i < proc.presets.size(); ++i) {
        const auto& p = proc.presets.getReference(i);
        const bool match = cat == "All sounds" || (cat == "Favourites" && favs.contains(p.name))
                           || (cat == "User" && p.isUser()) || p.category == cat;
        if (match && (text.isEmpty() || p.name.containsIgnoreCase(text))) shown.add(i);
    }
    list.updateContent();
    list.repaint();
}

void DukuEditor::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool) {
    if (row < 0 || row >= shown.size()) return;
    const auto& p = proc.presets.getReference(shown[row]);
    const bool current = p.name == proc.presetName;
    if (current) { g.setColour(ui::orange); g.fillRect(0, 0, w, h); }
    g.setColour(current ? ui::black : ui::white);
    g.setFont(font(14.0f, current));
    g.drawText(p.name, 8, 0, w - 30, h, juce::Justification::centredLeft);
    if (proc.favourites().contains(p.name)) { g.setColour(current ? ui::black : ui::yellow); g.drawText("*", w - 20, 0, 14, h, juce::Justification::centred); }
}

int DukuEditor::currentIndex() const {
    for (int i = 0; i < proc.presets.size(); ++i) if (proc.presets.getReference(i).name == proc.presetName) return i;
    return -1;
}

void DukuEditor::load(int row) {
    if (row < 0 || row >= shown.size()) return;
    proc.loadPreset(proc.presets.getReference(shown[row]));
    list.repaint();
}

void DukuEditor::step(int delta) {
    if (shown.isEmpty()) return;
    int row = shown.indexOf(currentIndex());
    row = row < 0 ? 0 : (row + delta + shown.size()) % shown.size();
    load(row);
    list.scrollToEnsureRowIsOnscreen(row);
}

void DukuEditor::showPage(int n) {
    for (int i = 0; i < 4; ++i) { pages[i].setVisible(i == n); tabs[(size_t) i].setToggleState(i == n, juce::dontSendNotification); }
}

void DukuEditor::askName(const juce::String& title, const juce::String& initial, std::function<void(juce::String)> done) {
    auto* w = new juce::AlertWindow(title, "Preset name:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", initial);
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->setLookAndFeel(&look);
    juce::Component::SafePointer<DukuEditor> safe(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w, done](int result) {
        w->setLookAndFeel(nullptr);
        if (result == 1 && safe != nullptr) done(w->getTextEditorContents("name"));
    }), true);
}

void DukuEditor::renamePreset() {
    const int i = currentIndex();
    if (i < 0 || ! proc.presets.getReference(i).isUser()) return; // factory sounds are read-only
    const auto old = proc.presets.getReference(i).file;
    askName("Rename preset", proc.presetName, [this, old](juce::String n) { if (proc.saveUserPreset(n)) old.deleteFile(); proc.rescanPresets(); filter(); });
}

void DukuEditor::deletePreset() {
    const int i = currentIndex();
    if (i < 0 || ! proc.presets.getReference(i).isUser()) return;
    const auto file = proc.presets.getReference(i).file;
    juce::Component::SafePointer<DukuEditor> safe(this);
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Delete preset", "Delete \"" + proc.presetName + "\"?",
        "Delete", "Cancel", this, juce::ModalCallbackFunction::create([safe, file](int ok) {
            if (ok != 0 && safe != nullptr) { file.moveToTrash(); safe->proc.rescanPresets(); safe->filter(); }
        }));
}

void DukuEditor::sampleMenu(int layer) {
    juce::PopupMenu menu;
    menu.addItem(1, "Load one sample file...");
    menu.addItem(2, "Load a folder of samples (multisample)...");
    juce::Component::SafePointer<DukuEditor> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(layer == 0 ? loadA : loadB), [safe, layer](int choice) {
        if (safe == nullptr || choice == 0) return;
        safe->chooser = std::make_unique<juce::FileChooser>("Choose samples", juce::File(), choice == 1 ? "*.wav;*.aif;*.aiff;*.flac" : "*");
        safe->chooser->launchAsync(juce::FileBrowserComponent::openMode | (choice == 1 ? juce::FileBrowserComponent::canSelectFiles
                                                                                      : juce::FileBrowserComponent::canSelectDirectories),
            [safe, layer](const juce::FileChooser& fc) { if (safe != nullptr && fc.getResult().exists()) safe->proc.loadUserSample(layer, fc.getResult()); });
    });
}
