#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

using namespace duku;
static juce::String layerId(int l, int i) { return juce::String(l == 0 ? "A_" : "B_") + layerDefs[i].id; }

juce::AudioProcessorValueTreeState::ParameterLayout DukuProcessor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto add = [&layout](const juce::String& id, const juce::String& name, const ParamDef& d, float def) {
        juce::ParameterID pid { id, 1 };
        if (d.choices != nullptr)
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, name, juce::StringArray::fromTokens(d.choices, "|", ""), (int) def));
        else if (d.integer)
            layout.add(std::make_unique<juce::AudioParameterInt>(pid, name, (int) d.min, (int) d.max, (int) def));
        else {
            juce::NormalisableRange<float> range(d.min, d.max);
            if (d.centre > d.min) range.setSkewForCentre(d.centre);
            auto text = [](float v, int) { auto a = std::abs(v); return juce::String(v, a < 10 ? 2 : a < 100 ? 1 : 0); };
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, name, range, def,
                       juce::AudioParameterFloatAttributes().withStringFromValueFunction(text)));
        }
    };
    const Patch init;
    for (int l = 0; l < 2; ++l)
        for (int i = 0; i < L_COUNT; ++i)
            add(layerId(l, i), juce::String(l == 0 ? "A " : "B ") + layerDefs[i].label, layerDefs[i], init.layer[(size_t) l][(size_t) i]);
    for (int i = 0; i < G_COUNT; ++i) add(globalDefs[i].id, globalDefs[i].label, globalDefs[i], globalDefs[i].def);
    return layout;
}

DukuProcessor::DukuProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "DUKU", createLayout()) {
    for (int l = 0; l < 2; ++l) for (int i = 0; i < L_COUNT; ++i) layerRaw[l][i] = apvts.getRawParameterValue(layerId(l, i));
    for (int i = 0; i < G_COUNT; ++i) globalRaw[i] = apvts.getRawParameterValue(globalDefs[i].id);
    loadFactorySounds();
    rescanPresets();
    for (auto& p : presets) if (p.name == "Grand Piano") { loadPreset(p); break; }
}

// Sample file names carry their mapping: Name_r060_k054-065_v001-127[_f].wav
void DukuProcessor::loadFactorySounds() {
    const auto names = juce::StringArray::fromTokens(DUKU_SOUNDS, "|", "");
    juce::WavAudioFormat wav;
    for (int i = 0; i < DukuData::namedResourceListSize; ++i) {
        const juce::String file(DukuData::getNamedResourceOriginalFilename(DukuData::namedResourceList[i]));
        if (! file.endsWithIgnoreCase(".wav")) continue;
        const int index = names.indexOf(file.upToLastOccurrenceOf("_r", false, false));
        if (index < 0 || index >= (int) bank.size()) continue;
        int size = 0;
        const char* data = DukuData::getNamedResource(DukuData::namedResourceList[i], size);
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(new juce::MemoryInputStream(data, (size_t) size, false), true));
        if (reader == nullptr) continue;
        juce::AudioBuffer<float> buf(1, (int) reader->lengthInSamples);
        reader->read(&buf, 0, buf.getNumSamples(), 0, true, false);
        Zone z;
        z.data.assign(buf.getReadPointer(0), buf.getReadPointer(0) + buf.getNumSamples());
        z.rate = reader->sampleRate;
        const auto map = file.fromLastOccurrenceOf("_r", false, false);
        z.root = map.getIntValue();
        const auto keys = map.fromFirstOccurrenceOf("_k", false, false), vels = map.fromFirstOccurrenceOf("_v", false, false);
        z.keyLo = keys.getIntValue(); z.keyHi = keys.fromFirstOccurrenceOf("-", false, false).getIntValue();
        z.velLo = vels.getIntValue(); z.velHi = vels.fromFirstOccurrenceOf("-", false, false).getIntValue();
        z.fixedPitch = map.contains("_f.");
        bank[(size_t) index].zones.push_back(std::move(z));
    }
    for (size_t i = 0; i < bank.size(); ++i) engine->sounds[i] = &bank[i];
}

// Accepts "C3", "F#4" or a MIDI number at the end of a file name (C4 = 60)
static int noteFromName(const juce::String& stem) {
    const auto token = stem.fromLastOccurrenceOf("_", false, false).toUpperCase();
    if (token.isNotEmpty() && token.containsOnly("0123456789")) return juce::jlimit(0, 127, token.getIntValue());
    const int semis[] = { 9, 11, 0, 2, 4, 5, 7 };
    if (token.length() < 2 || token[0] < 'A' || token[0] > 'G') return 60;
    int n = semis[token[0] - 'A'], pos = 1;
    if (token[1] == '#') { ++n; pos = 2; }
    return juce::jlimit(0, 127, (token.substring(pos).getIntValue() + 1) * 12 + n);
}

bool DukuProcessor::loadUserSample(int layer, const juce::File& source) {
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    juce::Array<juce::File> files;
    if (source.isDirectory()) files = source.findChildFiles(juce::File::findFiles, false, "*.wav;*.aif;*.aiff;*.flac");
    else files.add(source);

    auto instrument = std::make_unique<Instrument>();
    for (auto& f : files) {
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(f));
        if (reader == nullptr || reader->lengthInSamples < 8) continue;
        const int length = (int) juce::jmin(reader->lengthInSamples, (juce::int64) (reader->sampleRate * 60.0));
        juce::AudioBuffer<float> buf(2, length);
        reader->read(&buf, 0, length, 0, true, true);
        if (reader->numChannels > 1) { buf.addFrom(0, 0, buf, 1, 0, length); buf.applyGain(0.5f); }
        Zone z;
        z.data.assign(buf.getReadPointer(0), buf.getReadPointer(0) + length);
        z.rate = reader->sampleRate;
        z.root = files.size() == 1 && ! f.getFileNameWithoutExtension().contains("_") ? 60 : noteFromName(f.getFileNameWithoutExtension());
        instrument->zones.push_back(std::move(z));
    }
    if (instrument->zones.empty()) return false;
    {
        const juce::ScopedLock lock(getCallbackLock());
        engine->stopLayer(layer);
        std::swap(userBank[(size_t) layer], instrument);
        engine->userSounds[(size_t) layer] = userBank[(size_t) layer].get();
    } // the previous instrument is freed here, outside the audio lock
    userSamplePath[layer] = source.getFullPathName();
    setParam(layerId(layer, L_source), 1);
    setParam(layerId(layer, L_sound), (float) kUserSound);
    return true;
}

void DukuProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) { buffer.clear(); return; }
    keyboardState.processNextMidiBuffer(midi, 0, n, true);
    for (int l = 0; l < 2; ++l) for (int i = 0; i < L_COUNT; ++i) engine->patch.layer[(size_t) l][(size_t) i] = layerRaw[l][i]->load();
    for (int i = 0; i < G_COUNT; ++i) engine->patch.global[(size_t) i] = globalRaw[i]->load();
    if (panic.exchange(false)) engine->allNotesOff();

    auto* L = buffer.getWritePointer(0);
    auto* R = buffer.getWritePointer(1);
    int done = 0;
    for (const auto meta : midi) {
        const int at = juce::jlimit(done, n, meta.samplePosition);
        if (at > done) { engine->render(L + done, R + done, at - done); done = at; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine->noteOn(m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff()) engine->noteOff(m.getNoteNumber());
        else if (m.isPitchWheel()) engine->setBend((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
        else if (m.isControllerOfType(1)) engine->setModWheel((float) m.getControllerValue() / 127.0f);
        else if (m.isControllerOfType(64)) engine->setSustain(m.getControllerValue() >= 64);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine->allNotesOff();
    }
    if (n > done) engine->render(L + done, R + done, n - done);
    outputPeak.store(buffer.getMagnitude(0, n));
}

void DukuProcessor::setParam(const juce::String& id, float value) {
    if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(value));
}

void DukuProcessor::applyText(const juce::String& text) {
    Patch patch;
    if (! patch.parse(text.toStdString())) return;
    for (int l = 0; l < 2; ++l) for (int i = 0; i < L_COUNT; ++i) setParam(layerId(l, i), patch.layer[(size_t) l][(size_t) i]);
    for (int i = 0; i < G_COUNT; ++i) setParam(globalDefs[i].id, patch.global[(size_t) i]);
    presetName = juce::String::fromUTF8(patch.name.c_str());
    presetCategory = juce::String::fromUTF8(patch.category.c_str());
    for (int l = 0; l < 2; ++l) {
        const auto path = text.fromFirstOccurrenceOf("usersample" + juce::String(l) + "=", false, false).upToFirstOccurrenceOf("\n", false, false).trim();
        if (path.isNotEmpty() && juce::File::isAbsolutePath(path) && juce::File(path).exists()) loadUserSample(l, juce::File(path));
    }
}

void DukuProcessor::loadPreset(const PresetItem& p) { panic = true; applyText(p.text); }

juce::String DukuProcessor::currentStateText() {
    Patch patch;
    for (int l = 0; l < 2; ++l) for (int i = 0; i < L_COUNT; ++i) patch.layer[(size_t) l][(size_t) i] = layerRaw[l][i]->load();
    for (int i = 0; i < G_COUNT; ++i) patch.global[(size_t) i] = globalRaw[i]->load();
    patch.name = presetName.toStdString();
    patch.category = presetCategory.toStdString();
    auto text = juce::String::fromUTF8(patch.serialise().c_str());
    for (int l = 0; l < 2; ++l) if (userSamplePath[l].isNotEmpty()) text << "usersample" << l << "=" << userSamplePath[l] << "\n";
    return text;
}

void DukuProcessor::getStateInformation(juce::MemoryBlock& dest) {
    juce::MemoryOutputStream(dest, false).writeString(currentStateText());
}
void DukuProcessor::setStateInformation(const void* data, int size) {
    applyText(juce::MemoryInputStream(data, (size_t) size, false).readString());
}

juce::File DukuProcessor::userFolder() {
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("THE DUKU VST").getChildFile("Presets");
    dir.createDirectory();
    return dir;
}

static juce::String field(const juce::String& text, const juce::String& key) {
    return text.fromFirstOccurrenceOf("\n" + key + "=", false, false).upToFirstOccurrenceOf("\n", false, false).trim();
}

void DukuProcessor::rescanPresets() {
    presets.clear();
    for (int i = 0; i < DukuData::namedResourceListSize; ++i) {
        const juce::String file(DukuData::getNamedResourceOriginalFilename(DukuData::namedResourceList[i]));
        if (! file.endsWithIgnoreCase(".dukupreset")) continue;
        int size = 0;
        const char* data = DukuData::getNamedResource(DukuData::namedResourceList[i], size);
        const auto text = juce::String::fromUTF8(data, size);
        presets.add({ field(text, "name"), field(text, "category"), text, {} });
    }
    for (auto& f : userFolder().findChildFiles(juce::File::findFiles, false, "*.dukupreset")) {
        const auto text = f.loadFileAsString();
        if (text.startsWith("DUKU1")) presets.add({ field(text, "name"), field(text, "category"), text, f });
    }
    struct ByName { static int compareElements(const PresetItem& a, const PresetItem& b) { return a.name.compareIgnoreCase(b.name); } } order;
    presets.sort(order);
}

bool DukuProcessor::saveUserPreset(const juce::String& name) {
    const auto clean = name.removeCharacters("\r\n").trim();
    if (clean.isEmpty()) return false;
    presetName = clean;
    presetCategory = "User";
    auto file = userFolder().getChildFile(juce::File::createLegalFileName(clean) + ".dukupreset");
    if (file.existsAsFile()) file = file.getNonexistentSibling();
    const bool ok = file.replaceWithText(currentStateText(), false, false, "\n");
    rescanPresets();
    return ok;
}

bool DukuProcessor::importPreset(const juce::File& source) {
    if (! source.loadFileAsString().startsWith("DUKU1")) return false;
    auto target = userFolder().getChildFile(source.getFileName());
    if (target.existsAsFile()) target = target.getNonexistentSibling();
    const bool ok = source.copyFileTo(target);
    rescanPresets();
    return ok;
}

juce::StringArray DukuProcessor::favourites() const {
    juce::StringArray list;
    list.addLines(userFolder().getSiblingFile("favourites.txt").loadFileAsString());
    list.removeEmptyStrings();
    return list;
}
void DukuProcessor::toggleFavourite(const juce::String& name) {
    auto list = favourites();
    if (list.contains(name)) list.removeString(name); else list.add(name);
    userFolder().getSiblingFile("favourites.txt").replaceWithText(list.joinIntoString("\n"));
}

juce::AudioProcessorEditor* DukuProcessor::createEditor() { return new DukuEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DukuProcessor(); }
