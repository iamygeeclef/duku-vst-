#pragma once
#include "PluginProcessor.h"

namespace ui {
const juce::Colour black { 0xff0b0b0c }, panel { 0xff161618 }, metal { 0xff2b2b2f }, orange { 0xffff7a00 },
                   yellow { 0xffffc933 }, white { 0xfff5f5f5 }, grey { 0xff9a9aa0 };
}

struct DukuLook : juce::LookAndFeel_V4 {
    DukuLook();
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

// One labelled knob, menu or on/off button, chosen from the parameter type
struct Control : juce::Component {
    Control(juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label);
    void resized() override;
    juce::Label title;
    std::unique_ptr<juce::Slider> knob;
    std::unique_ptr<juce::ComboBox> menu;
    std::unique_ptr<juce::ToggleButton> toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> menuLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleLink;
};

struct Page : juce::Component {
    struct Section { juce::String title; juce::Rectangle<int> area; };
    std::vector<Section> sections;
    juce::OwnedArray<Control> controls;
    void addSection(juce::AudioProcessorValueTreeState&, const juce::String& title, int x, int y, int cols,
                    const juce::String& prefix, const juce::String& ids);
    void paint(juce::Graphics&) override;
};

class DukuEditor : public juce::AudioProcessorEditor, private juce::ListBoxModel, private juce::Timer {
public:
    explicit DukuEditor(DukuProcessor&);
    ~DukuEditor() override;
    void resized() override;

private:
    struct Content : juce::Component { DukuEditor& owner; Content(DukuEditor& o) : owner(o) {} void paint(juce::Graphics& g) override { owner.paintContent(g); } };

    int getNumRows() override { return shown.size(); }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override { load(row); }
    void returnKeyPressed(int row) override { load(row); }
    void timerCallback() override;

    void paintContent(juce::Graphics&);
    void filter();
    void load(int row);
    void step(int delta);
    void showPage(int);
    int currentIndex() const;
    void askName(const juce::String& title, const juce::String& initial, std::function<void(juce::String)>);
    void renamePreset();
    void deletePreset();
    void sampleMenu(int layer);

    DukuProcessor& proc;
    DukuLook look;
    Content content { *this };
    juce::TextEditor search;
    juce::ComboBox category, size;
    juce::ListBox list;
    juce::Array<int> shown;
    juce::TextButton prev { "<" }, next { ">" }, save { "SAVE" }, fav { "Favourite" }, saveAs { "Save As" }, rename { "Rename" },
                     remove { "Delete" }, importB { "Import" }, exportB { "Export" }, folder { "Open preset folder" }, panicB { "Stop all sound" },
                     loadA { "Load sample A" }, loadB { "Load sample B" };
    std::array<juce::TextButton, 4> tabs;
    Page strip, pages[4];
    std::unique_ptr<Control> master, blend;
    juce::Label info, presetLabel;
    juce::MidiKeyboardComponent keyboard;
    juce::TooltipWindow tooltips { this };
    std::unique_ptr<juce::FileChooser> chooser;
    float meter = 0;
};
