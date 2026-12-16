// Plays every factory preset through the engine and checks the audio.
// usage: engine_test <Factory_Presets> <Sound_Library> [demo_output_dir]
#include "../engine/Engine.h"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <map>
using namespace duku;
namespace fs = std::filesystem;

static std::string slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::ostringstream o; o << f.rdbuf(); return o.str(); }

static void writeWav(const fs::path& path, const std::vector<float>& interleaved, int sr) {
    std::ofstream f(path, std::ios::binary);
    auto u32 = [&](uint32_t v) { f.write((char*) &v, 4); }; auto u16 = [&](uint16_t v) { f.write((char*) &v, 2); };
    uint32_t bytes = (uint32_t) interleaved.size() * 2;
    f << "RIFF"; u32(36 + bytes); f << "WAVEfmt "; u32(16); u16(1); u16(2); u32((uint32_t) sr); u32((uint32_t) sr * 4); u16(4); u16(16); f << "data"; u32(bytes);
    for (float x : interleaved) u16((uint16_t) (int16_t) (x * 32767));
}

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const char* names[] = { "Piano", "Electric Piano", "Bell", "Kalimba", "Balafon", "Choir", "Strings", "Talking Drum", "Kpanlogo", "Afro Kit" };
    std::array<Instrument, 10> bank;
    for (auto& e : fs::directory_iterator(argv[2])) {
        auto stem = e.path().stem().string(); auto us = stem.find("_r");
        Zone z; if (std::sscanf(stem.c_str() + us, "_r%d_k%d-%d_v%d-%d", &z.root, &z.keyLo, &z.keyHi, &z.velLo, &z.velHi) != 5) continue;
        z.fixedPitch = stem.size() > 2 && stem.substr(stem.size() - 2) == "_f";
        auto raw = slurp(e.path()); z.rate = 32000; z.data.resize((raw.size() - 44) / 2);
        for (size_t i = 0; i < z.data.size(); ++i) { int16_t v; std::memcpy(&v, &raw[44 + i * 2], 2); z.data[i] = v / 32768.f; }
        for (int i = 0; i < 10; ++i) if (stem.substr(0, us) == names[i]) bank[(size_t) i].zones.push_back(z);
    }
    std::vector<fs::path> presets; for (auto& e : fs::directory_iterator(argv[1])) presets.push_back(e.path());
    std::sort(presets.begin(), presets.end());
    auto engine = std::make_unique<Engine>();
    for (int i = 0; i < 10; ++i) engine->sounds[(size_t) i] = &bank[(size_t) i];
    int failures = 0; double worstLoad = 0; std::map<std::string, std::vector<float>> demos;
    for (int sr : { 44100, 48000, 96000 }) for (int block : { 37, 512 }) for (auto& path : presets) {
        if (!engine->patch.parse(slurp(path))) { std::printf("FAIL parse %s\n", path.string().c_str()); ++failures; continue; }
        engine->prepare(sr);
        std::vector<float> L((size_t) block), R((size_t) block), out;
        float peak = 0; bool finite = true; double energy = 0;
        auto run = [&](double seconds) { for (int left = (int) (seconds * sr); left > 0; left -= block) {
            int n = std::min(block, left); engine->render(L.data(), R.data(), n);
            for (int i = 0; i < n; ++i) { finite &= std::isfinite(L[(size_t) i]) && std::isfinite(R[(size_t) i]);
                peak = std::max({ peak, std::fabs(L[(size_t) i]), std::fabs(R[(size_t) i]) }); energy += L[(size_t) i] * L[(size_t) i];
                out.push_back(L[(size_t) i]); out.push_back(R[(size_t) i]); } } };
        auto t0 = std::chrono::steady_clock::now();
        for (int note : { 48, 60, 64, 67 }) { engine->noteOn(note, 100); run(0.25); }
        run(1.0);
        for (int note : { 48, 60, 64, 67 }) engine->noteOff(note);
        run(1.5);
        double load = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 3.5;
        worstLoad = std::max(worstLoad, load);
        run(12.0);
        if (engine->activeVoices() != 0) { std::printf("FAIL stuck voice: %s\n", engine->patch.name.c_str()); ++failures; }
        if (!finite || peak > 1.0f || energy < 0.5) { std::printf("FAIL audio %s peak=%f energy=%f\n", engine->patch.name.c_str(), peak, energy); ++failures; }
        if (sr == 44100 && block == 512) { out.resize((size_t) sr * 2 * 3); for (size_t i = 0; i < (size_t) sr; ++i) { float g = (float) i / (float) sr; size_t k = out.size() - 1 - i; out[k] *= g; }
            auto& d = demos[engine->patch.category]; d.insert(d.end(), out.begin(), out.end()); }
    }
    // sustain pedal holds notes; releasing it lets them go
    engine->patch = Patch(); engine->prepare(48000); float a[256], b[256];
    engine->setSustain(true); engine->noteOn(60, 90); engine->noteOff(60);
    for (int i = 0; i < 400; ++i) engine->render(a, b, 256);
    if (engine->activeVoices() != 1) { std::puts("FAIL sustain hold"); ++failures; }
    engine->setSustain(false); for (int i = 0; i < 400; ++i) engine->render(a, b, 256);
    if (engine->activeVoices() != 0) { std::puts("FAIL sustain release"); ++failures; }
    // voice stealing under heavy playing
    for (int n = 20; n < 100; ++n) engine->noteOn(n, 100);
    engine->render(a, b, 256);
    if (engine->activeVoices() != Engine::kVoices) { std::puts("FAIL polyphony"); ++failures; }
    // changing source while notes are held must be safe
    engine->sounds[0] = &bank[0];
    for (float src : { 0.f, 1.f }) { engine->patch = Patch(); engine->prepare(48000); engine->patch.layer[0][L_source] = src;
        engine->noteOn(60, 90); engine->render(a, b, 256); engine->patch.layer[0][L_source] = 1 - src; engine->render(a, b, 256); }
    if (argc > 3) for (auto& d : demos) writeWav(fs::path(argv[3]) / (d.first + ".wav"), d.second, 44100);
    std::printf("%zu presets x 6 configurations, failures=%d, worst CPU load=%.1f%% of real time\n", presets.size(), failures, worstLoad * 100);
    return failures != 0;
}
