// DUKU hybrid engine: two layers of synth or sample voices. Plain C++17, no JUCE.
#pragma once
#include "Params.h"
#include "Effects.h"
#include <memory>

namespace duku {

struct Zone { std::vector<float> data; double rate = 44100; int root = 60, keyLo = 0, keyHi = 127, velLo = 1, velHi = 127; bool fixedPitch = false; };
struct Instrument {
    std::vector<Zone> zones;
    const Zone* find(int note, int vel) const {
        const Zone* best = nullptr; int bestDist = 1000;
        for (auto& z : zones) if (note >= z.keyLo && note <= z.keyHi && vel >= z.velLo && vel <= z.velHi) {
            int d = std::abs(note - z.root); if (d < bestDist) { bestDist = d; best = &z; } }
        return best;
    }
};
constexpr int kNumSounds = 11, kUserSound = 10;

// Band-limited wavetable: 4 frames that morph, one copy per octave to avoid aliasing
struct Tables {
    static constexpr int N = 2048, F = 4, O = 10;
    std::vector<float> t;
    Tables() : t((size_t) (F * O * (N + 1)), 0.f) {
        std::vector<float> s(N); for (int i = 0; i < N; ++i) s[(size_t) i] = std::sin(2 * kPi * (float) i / N);
        for (int f = 0; f < F; ++f) for (int o = 0; o < O; ++o) {
            float* d = &t[(size_t) ((f * O + o) * (N + 1))]; const int maxH = std::max(1, 512 >> o);
            for (int h = 1; h <= maxH; ++h) {
                float a = f == 0 ? (h == 1 ? 1.f : h == 2 ? 0.3f : 0.f)                 // soft
                        : f == 1 ? (h <= 8 ? 1.f / (float) h : 0.f)                       // warm
                        : f == 2 ? ((h == 1 || h == 2 || h == 3 || h == 4 || h == 6 || h == 8) ? 0.6f : 0.f) // organ
                        : (h % 2 ? 1.f : 0.2f) / std::sqrt((float) h * 2.f);              // bright
                if (a == 0.f) continue;
                for (int i = 0; i < N; ++i) d[i] += a * s[(size_t) ((h * i) % N)];
            }
            float peak = 0; for (int i = 0; i < N; ++i) peak = std::max(peak, std::fabs(d[i]));
            for (int i = 0; i < N; ++i) d[i] /= peak;
            d[N] = d[0];
        }
    }
    float read(float pos, float ph, float dt) const {
        int o = 0; float x = dt * 1024.f; while (x > 1.f && o < O - 1) { x *= 0.5f; ++o; }
        float fp = pos * (F - 1); int f = std::min((int) fp, F - 2); float m = fp - (float) f;
        float p = ph * N; int i = std::min((int) p, N - 1); float r = p - (float) i;
        const float* a = &t[(size_t) ((f * O + o) * (N + 1))]; const float* b = a + O * (N + 1);
        float va = a[i] + r * (a[i + 1] - a[i]), vb = b[i] + r * (b[i + 1] - b[i]);
        return va + m * (vb - va);
    }
};

struct Env {
    float v = 0; int stage = 0; // 0 off, 1 attack, 2 decay/sustain, 3 release
    float tick(float aInc, float dCo, float s, float rCo) {
        if (stage == 1) { v += aInc; if (v >= 1) { v = 1; stage = 2; } }
        else if (stage == 2) v = s + (v - s) * dCo;
        else if (stage == 3) { v *= rCo; if (v < 0.0005f) { v = 0; stage = 0; } }
        return v;
    }
};

struct Voice {
    bool active = false, held = false, sustained = false;
    int note = 0; unsigned age = 0; float vel = 0, pitch = 60, penv = 0;
    Env amp, filt;
    float ph[7] {}, ph2 = 0, subPh = 0, ic1[2] {}, ic2[2] {};
    const Zone* zone = nullptr; double pos = 0;
};

class Engine {
public:
    static constexpr int kVoices = 16;
    Patch patch;
    std::array<const Instrument*, kNumSounds> sounds {};       // factory bank (0..9)
    std::array<const Instrument*, 2> userSounds {};

    void prepare(double s) { sr = (float) s; tables(); fx.prepare(sr); reset(); for (auto& c : ch) c.d.prepare(sr); }
    void reset() { for (auto& l : voices) for (auto& v : l) v = Voice(); for (auto& c : ch) c.lfo = 0; sustain = false; bend = wheel = 0; }
    void stopLayer(int l) { for (auto& v : voices[l]) v = Voice(); }

    void noteOn(int note, int vel) {
        if (vel <= 0) { noteOff(note); return; }
        for (int l = 0; l < 2; ++l) {
            auto& p = patch.layer[(size_t) l];
            if (p[L_on] < 0.5f || note < p[L_keylo] || note > p[L_keyhi] || vel < p[L_vello] || vel > p[L_velhi]) continue;
            const Zone* z = nullptr;
            if (p[L_source] > 0.5f) {
                int s = (int) p[L_sound];
                const Instrument* ins = s == kUserSound ? userSounds[(size_t) l] : sounds[(size_t) s];
                if (ins) z = ins->find(note, vel);
                if (!z || z->data.size() < 8) continue;
            }
            Voice& v = allocate(l);
            float env = v.amp.v; v = Voice();
            v.active = v.held = true; v.note = note; v.age = ++counter; v.vel = (float) vel / 127.f;
            v.pitch = (p[L_glide] > 0.001f && lastNote[l] >= 0) ? (float) lastNote[l] : (float) note;
            v.amp.v = env * 0.5f; v.amp.stage = v.filt.stage = 1; v.penv = 1; v.zone = z;
            if (z) v.pos = p[L_reverse] > 0.5f ? (double) p[L_end] * (double) (z->data.size() - 2)
                                               : (double) p[L_start] * (double) (z->data.size() - 2);
            for (int u = 0; u < 7; ++u) v.ph[u] = u == 0 ? 0.f : random() * 0.5f + 0.5f;
            lastNote[l] = note;
        }
    }
    void noteOff(int note) {
        for (auto& l : voices) for (auto& v : l) if (v.active && v.held && v.note == note) {
            v.held = false; if (sustain) v.sustained = true; else release(v); }
    }
    void setSustain(bool down) {
        sustain = down;
        if (!down) for (auto& l : voices) for (auto& v : l) if (v.sustained) { v.sustained = false; release(v); }
    }
    void setBend(float b) { bend = b; }     // -1..1
    void setModWheel(float m) { wheel = m; }
    void allNotesOff() { sustain = false; for (auto& l : voices) for (auto& v : l) if (v.active) { v.held = v.sustained = false; release(v); } }
    int activeVoices() const { int n = 0; for (auto& l : voices) for (auto& v : l) n += v.active; return n; }

    // Overwrites L/R with n samples of stereo audio
    void render(float* L, float* R, int n) {
        for (int done = 0; done < n; done += kBlock) {
            int m = std::min(kBlock, n - done);
            float* l = L + done; float* r = R + done;
            std::fill(l, l + m, 0.f); std::fill(r, r + m, 0.f);
            for (int i = 0; i < 2; ++i) renderLayer(i, l, r, m);
            fx.process(l, r, m, patch.global);
        }
    }

private:
    static constexpr int kBlock = 32;
    struct Chorus { ModDelay d; float lfo = 0; };
    std::array<std::array<Voice, kVoices>, 2> voices;
    Chorus ch[2]; Effects fx;
    float sr = 44100, bend = 0, wheel = 0; bool sustain = false;
    unsigned counter = 0, seed = 22222; int lastNote[2] { -1, -1 };

    static const Tables& tables() { static const Tables t; return t; }
    float random() { seed = seed * 196314165u + 907633515u; return (float) seed / 2147483648.f - 1.f; }
    static void release(Voice& v) { v.amp.stage = v.filt.stage = 3; }
    Voice& allocate(int l) {
        Voice* best = &voices[(size_t) l][0]; long long score = -1;
        for (auto& v : voices[(size_t) l]) {
            long long s = !v.active ? (1LL << 50) : (v.held ? 0 : (1LL << 40)) + (long long) (counter - v.age);
            if (s > score) { score = s; best = &v; }
        }
        return *best;
    }
    static float blep(float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1; }
        if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
        return 0;
    }
    float osc(int wave, float ph, float dt, float wt) {
        switch (wave) {
            case 0: return std::sin(2 * kPi * ph);
            case 1: return 2 * ph - 1 - blep(ph, dt);
            case 2: { float h = ph + 0.5f; if (h >= 1) h -= 1; return (ph < 0.5f ? 1.f : -1.f) + blep(ph, dt) - blep(h, dt); }
            case 3: return 1 - 4 * std::fabs(ph - 0.5f);
            case 4: return random();
            default: return tables().read(wt, ph, dt);
        }
    }

    void renderLayer(int li, float* outL, float* outR, int n) {
        auto& p = patch.layer[(size_t) li];
        Chorus& c = ch[li];
        float bufL[kBlock] {}, bufR[kBlock] {};
        const int shape = (int) p[L_lfoshape];
        c.lfo += p[L_lforate] * (float) n / sr; c.lfo -= std::floor(c.lfo);
        const float lfo = shape == 0 ? std::sin(2 * kPi * c.lfo) : shape == 1 ? 1 - 4 * std::fabs(c.lfo - 0.5f) : (c.lfo < 0.5f ? 1.f : -1.f);

        const float aInc = 1.f / (p[L_att] * sr), dCo = std::exp(-4.6f / (p[L_dec] * sr)), rCo = std::exp(-6.9f / (p[L_rel] * sr));
        const float faInc = (float) n / (p[L_fatt] * sr), fdCo = std::exp(-4.6f * (float) n / (p[L_fdec] * sr)), frCo = std::exp(-6.9f * (float) n / (p[L_frel] * sr));
        const float pCo = std::exp(-4.6f * (float) n / (p[L_ptime] * sr));
        const float gCo = p[L_glide] > 0.001f ? std::exp(-4.6f * (float) n / (p[L_glide] * sr)) : 0.f;
        const float offset = p[L_octave] * 12 + p[L_semi] + bend * patch.global[G_bendrange] + lfo * (p[L_lfopitch] + wheel * 0.5f);
        const int uni = (int) p[L_unison], wave = (int) p[L_wave], wave2 = (int) p[L_wave2], type = (int) p[L_ftype];
        const bool rev = p[L_reverse] > 0.5f, loop = p[L_loop] > 0.5f;
        const float uniGain = 1.f / std::sqrt((float) uni);
        float ratio[7], panL[7], panR[7];
        for (int u = 0; u < uni; ++u) {
            float s = uni > 1 ? 2.f * (float) u / (float) (uni - 1) - 1.f : 0.f;
            ratio[u] = std::pow(2.f, s * p[L_detune] / 1200.f);
            panL[u] = std::sqrt(0.5f - 0.35f * s); panR[u] = std::sqrt(0.5f + 0.35f * s);
        }

        for (auto& v : voices[(size_t) li]) {
            if (!v.active) continue;
            v.pitch = (float) v.note + (v.pitch - (float) v.note) * gCo;
            v.penv *= pCo;
            const bool sample = v.zone != nullptr; // fixed at note-on, so switching Source mid-note is safe
            const bool fixed = sample && v.zone->fixedPitch;
            const float note = (fixed ? (float) v.zone->root : v.pitch) + offset + p[L_penv] * v.penv;
            const float freq = 440.f * std::pow(2.f, (note - 69) / 12.f);
            const float dt = std::min(freq / sr, 0.45f);
            const float dt2 = std::min(dt * std::pow(2.f, p[L_osc2semi] / 12.f) * 1.003f, 0.45f);
            const float fe = v.filt.tick(faInc, fdCo, p[L_fsus], frCo);
            const float fc = std::clamp(p[L_cutoff] * std::pow(2.f, p[L_fenv] * fe + p[L_lfocut] * lfo), 20.f, sr * 0.45f);
            const float g = std::tan(kPi * fc / sr), k = 2 - 1.9f * p[L_reso];
            const float a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const bool bypass = type == 0 && fc >= std::min(17900.f, sr * 0.45f);
            const double step = v.zone ? std::pow(2.0, (double) (note - (float) v.zone->root) / 12.0) * v.zone->rate / (double) sr : 0;
            const float level = (1 - p[L_velsens] + p[L_velsens] * v.vel * v.vel) * (1 - p[L_lfoamp] * (0.5f + 0.5f * lfo)) * 0.28f;

            for (int i = 0; i < n; ++i) {
                float x[2] { 0, 0 };
                const float a = v.amp.tick(aInc, dCo, p[L_sus], rCo);
                if (v.amp.stage == 0) { v.active = false; break; }
                if (sample) {
                    const auto& d = v.zone->data;
                    const double last = (double) (d.size() - 2);
                    const double lo = (double) p[L_start] * last, hi = std::max(lo + 4, (double) p[L_end] * last);
                    if ((!rev && v.pos >= hi) || (rev && v.pos <= lo)) {
                        if (!loop) { v.active = false; v.amp.v = 0; break; }
                        v.pos = rev ? hi - std::fmod(lo - v.pos, hi - lo) : lo + std::fmod(v.pos - hi, hi - lo);
                    }
                    const size_t j = (size_t) std::clamp(v.pos, 0.0, last);
                    const float f = (float) (v.pos - (double) j);
                    x[0] = x[1] = (d[j] + f * (d[j + 1] - d[j])) * 1.6f;
                    v.pos += rev ? -step : step;
                } else {
                    for (int u = 0; u < uni; ++u) {
                        const float du = std::min(dt * ratio[u], 0.45f);
                        const float s = osc(wave, v.ph[u], du, p[L_wtpos]) * uniGain;
                        x[0] += s * panL[u] * 1.41f; x[1] += s * panR[u] * 1.41f;
                        v.ph[u] += du; if (v.ph[u] >= 1) v.ph[u] -= 1;
                    }
                    float extra = 0;
                    if (p[L_osc2] > 0) extra += p[L_osc2] * osc(wave2, v.ph2, dt2, p[L_wtpos]);
                    if (p[L_sub] > 0) extra += p[L_sub] * std::sin(2 * kPi * v.subPh);
                    v.ph2 += dt2; if (v.ph2 >= 1) v.ph2 -= 1;
                    v.subPh += dt * 0.5f; if (v.subPh >= 1) v.subPh -= 1;
                    x[0] += extra; x[1] += extra;
                }
                if (p[L_noise] > 0) { float s = random() * p[L_noise]; x[0] += s; x[1] += s; }
                if (!bypass) for (int q = 0; q < 2; ++q) {
                    const float v3 = x[q] - v.ic2[q];
                    const float v1 = a1 * v.ic1[q] + a2 * v3, v2 = v.ic2[q] + a2 * v.ic1[q] + a3 * v3;
                    v.ic1[q] = 2 * v1 - v.ic1[q]; v.ic2[q] = 2 * v2 - v.ic2[q];
                    x[q] = type == 0 ? v2 : type == 1 ? x[q] - k * v1 - v2 : v1;
                }
                bufL[i] += x[0] * a * level; bufR[i] += x[1] * a * level;
            }
        }

        const float blend = patch.global[G_blend];
        const float bl = std::min(1.f, li == 0 ? 2 * (1 - blend) : 2 * blend);
        const float gain = p[L_on] > 0.5f ? p[L_vol] * bl * 1.4f : 0.f;
        const float gl = gain * std::min(1.f, 1 - p[L_pan]), gr = gain * std::min(1.f, 1 + p[L_pan]);
        for (int i = 0; i < n; ++i) {
            float l = bufL[i], r = bufR[i];
            if (p[L_drive] > 0) { float d = 1 + 10 * p[L_drive]; l = std::tanh(l * d) / std::sqrt(d); r = std::tanh(r * d) / std::sqrt(d); }
            c.d.process(l, r, p[L_lchorus], 0.6f, 12, 3.5f, 0);
            outL[i] += l * gl; outR[i] += r * gr;
        }
    }
};
}
