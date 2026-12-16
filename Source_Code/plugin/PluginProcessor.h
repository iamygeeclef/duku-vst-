#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../engine/Engine.h"

struct PresetItem { juce::String name, category, text; juce::File file; bool isUser() const { return file != juce::File(); } };

class DukuProcessor : public juce::AudioProcessor {
public:
    DukuProcessor();
    void prepareToPlay(double sampleRate, int) override { engine->prepare(sampleRate); }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "DUKU VST"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // presets
    juce::Array<PresetItem> presets;
    void rescanPresets();
    void loadPreset(const PresetItem&);
    juce::String currentStateText();
    bool saveUserPreset(const juce::String& name);
    bool importPreset(const juce::File&);
    static juce::File userFolder();
    juce::StringArray favourites() const;
    void toggleFavourite(const juce::String& name);
    bool loadUserSample(int layer, const juce::File& fileOrFolder);
    void setParam(const juce::String& id, float value);

    juce::String presetName { "Grand Piano" }, presetCategory { "Pianos" };
    std::atomic<bool> panic { false };
    std::atomic<float> outputPeak { 0.0f };
    juce::MidiKeyboardState keyboardState;
    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void loadFactorySounds();
    void applyText(const juce::String&);
    std::unique_ptr<duku::Engine> engine { std::make_unique<duku::Engine>() };
    std::array<duku::Instrument, 10> bank;
    std::array<std::unique_ptr<duku::Instrument>, 2> userBank;
    juce::String userSamplePath[2];
    std::atomic<float>* layerRaw[2][duku::L_COUNT] {};
    std::atomic<float>* globalRaw[duku::G_COUNT] {};
};
