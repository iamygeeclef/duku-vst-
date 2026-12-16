// Master effects. All memory is allocated in prepare(); process() never allocates.
#pragma once
#include "Params.h"
#include <vector>
#include <cmath>
#include <algorithm>

namespace duku {
constexpr float kPi = 3.14159265358979f;

struct DelayLine {
    std::vector<float> b; int w = 0;
    void prepare(int n) { b.assign((size_t) n + 4, 0.f); w = 0; }
    void push(float x) { b[(size_t) w] = x; if (++w >= (int) b.size()) w = 0; }
    float read(float d) const {
        float p = (float) w - d; const int n = (int) b.size();
        while (p < 0) p += (float) n;
        int i = (int) p; float f = p - (float) i; if (i >= n) i -= n;
        return b[(size_t) i] + f * (b[(size_t) ((i + 1) % n)] - b[(size_t) i]);
    }
    void clear() { std::fill(b.begin(), b.end(), 0.f); }
};

// Modulated delay used for chorus and flanger
struct ModDelay {
    DelayLine l, r; float phase = 0, sr = 44100, fbl = 0, fbr = 0;
    void prepare(float s) { sr = s; l.prepare((int) (s * 0.05f)); r.prepare((int) (s * 0.05f)); phase = fbl = fbr = 0; }
    void process(float& L, float& R, float mix, float rate, float baseMs, float depthMs, float fb) {
        l.push(L + fbl * fb); r.push(R + fbr * fb);
        phase += rate / sr; if (phase >= 1) phase -= 1;
        fbl = l.read((baseMs + depthMs * std::sin(2 * kPi * phase)) * 0.001f * sr);
        fbr = r.read((baseMs + depthMs * std::cos(2 * kPi * phase)) * 0.001f * sr);
        L += mix * (fbl - 0.4f * L); R += mix * (fbr - 0.4f * R);
    }
};

struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};
    float tick(int c, float x) { float y = b0 * x + z1[c]; z1[c] = b1 * x - a1 * y + z2[c]; z2[c] = b2 * x - a2 * y; return y; }
    // type 0 = low shelf, 1 = peak, 2 = high shelf (RBJ cookbook)
    void set(int type, float freq, float db, float sr) {
        float A = std::pow(10.f, db / 40.f), w = 2 * kPi * std::min(freq, sr * 0.45f) / sr, c = std::cos(w), al = std::sin(w) / 1.414f;
        float n0, n1, n2, d0, d1, d2, s = 2 * std::sqrt(A) * al;
        if (type == 1) { n0 = 1 + al * A; n1 = -2 * c; n2 = 1 - al * A; d0 = 1 + al / A; d1 = -2 * c; d2 = 1 - al / A; }
        else {
            float k = type == 0 ? 1.f : -1.f;
            n0 = A * ((A + 1) - k * (A - 1) * c + s); n1 = 2 * k * A * ((A - 1) - k * (A + 1) * c); n2 = A * ((A + 1) - k * (A - 1) * c - s);
            d0 = (A + 1) + k * (A - 1) * c + s; d1 = -2 * k * ((A - 1) + k * (A + 1) * c); d2 = (A + 1) + k * (A - 1) * c - s;
        }
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }
    void clear() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
};

struct Reverb {
    struct Comb { std::vector<float> b; int i = 0; float lp = 0;
        float tick(float x, float fb, float damp) { float y = b[(size_t) i]; lp = y * (1 - damp) + lp * damp + 1e-20f; b[(size_t) i] = x + lp * fb; if (++i >= (int) b.size()) i = 0; return y; } };
    struct Allpass { std::vector<float> b; int i = 0;
        float tick(float x) { float y = b[(size_t) i]; b[(size_t) i] = x + y * 0.5f; if (++i >= (int) b.size()) i = 0; return y - x; } };
    Comb comb[2][8]; Allpass ap[2][4];
    void prepare(float sr) {
        const int c[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 }, a[4] = { 556, 441, 341, 225 };
        for (int ch = 0; ch < 2; ++ch) {
            for (int k = 0; k < 8; ++k) { comb[ch][k].b.assign((size_t) ((float) (c[k] + ch * 23) * sr / 44100.f), 0.f); comb[ch][k].i = 0; comb[ch][k].lp = 0; }
            for (int k = 0; k < 4; ++k) { ap[ch][k].b.assign((size_t) ((float) (a[k] + ch * 23) * sr / 44100.f), 0.f); ap[ch][k].i = 0; }
        }
    }
    void process(float& L, float& R, float size, float damp, float mix) {
        float in = (L + R) * 0.015f, out[2] {}, fb = 0.7f + 0.28f * size;
        for (int ch = 0; ch < 2; ++ch) {
            for (auto& k : comb[ch]) out[ch] += k.tick(in, fb, damp * 0.4f);
            for (auto& k : ap[ch]) out[ch] = k.tick(out[ch]);
        }
        L = L * (1 - 0.5f * mix) + out[0] * mix * 1.6f; R = R * (1 - 0.5f * mix) + out[1] * mix * 1.6f;
    }
};

struct Effects {
    float sr = 44100, env = 0, phPhase = 0, dsm = 0.375f;
    float apz[2][4] {}, phfb[2] {};
    ModDelay chorus, flanger; DelayLine dl, dr; Biquad eq[3]; Reverb reverb;

    void prepare(float s) {
        sr = s; env = 0; phPhase = 0; dsm = 0.375f;
        for (int c = 0; c < 2; ++c) { phfb[c] = 0; for (float& z : apz[c]) z = 0; }
        chorus.prepare(s); flanger.prepare(s); dl.prepare((int) (s * 1.6f)); dr.prepare((int) (s * 1.6f));
        for (auto& e : eq) e.clear();
        reverb.prepare(s);
    }
    void process(float* L, float* R, int n, const std::array<float, G_COUNT>& g) {
        eq[0].set(0, 200, g[G_eqlow], sr); eq[1].set(1, g[G_eqfreq], g[G_eqmid], sr); eq[2].set(2, 5000, g[G_eqhigh], sr);
        const float thr = std::pow(10.f, g[G_compthr] / 20.f), slope = 1.f / g[G_compratio] - 1.f;
        const float atk = std::exp(-1.f / (0.005f * sr)), rls = std::exp(-1.f / (0.15f * sr));
        for (int i = 0; i < n; ++i) {
            float s[2] = { L[i], R[i] };
            for (int c = 0; c < 2; ++c) {
                float x = s[c];
                if (g[G_dist] > 0) { float d = 1 + 25 * g[G_dist]; x += g[G_dist] * (std::tanh(x * d) * 0.5f - x); }
                if (g[G_sat] > 0) { float d = 1 + 3 * g[G_sat]; x += g[G_sat] * (std::tanh(x * d) / std::sqrt(d) - x); }
                for (auto& e : eq) x = e.tick(c, x);
                s[c] = x;
            }
            if (g[G_compthr] < -0.1f) {
                float peak = std::max(std::fabs(s[0]), std::fabs(s[1]));
                env = peak + (peak > env ? atk : rls) * (env - peak);
                if (env > thr) { float gr = std::pow(env / thr, slope); s[0] *= gr; s[1] *= gr; }
            }
            if (g[G_phaser] > 0) {
                phPhase += 0.35f / sr; if (phPhase >= 1) phPhase -= 1;
                float f = 300.f * std::pow(8.f, 0.5f + 0.5f * std::sin(2 * kPi * phPhase));
                float t = std::tan(kPi * f / sr), a = (t - 1) / (t + 1);
                for (int c = 0; c < 2; ++c) {
                    float x = s[c] + phfb[c] * 0.4f;
                    for (float& z : apz[c]) { float y = a * x + z; z = x - a * y; x = y; }
                    phfb[c] = x; s[c] += g[G_phaser] * 0.7f * (x - 0.3f * s[c]);
                }
            }
            chorus.process(s[0], s[1], g[G_chorus], 0.8f, 14, 4, 0);
            flanger.process(s[0], s[1], g[G_flanger], 0.25f, 3, 2, 0.6f);
            // stereo ping-pong style delay (keeps running so tails ring out)
            dsm += (g[G_dtime] - dsm) * 0.0005f;
            float wl = dl.read(dsm * sr), wr = dr.read(dsm * sr);
            dl.push((s[0] + s[1]) * 0.5f + wr * g[G_dfb]); dr.push(wl * g[G_dfb]);
            s[0] += wl * g[G_dmix]; s[1] += wr * g[G_dmix];
            reverb.process(s[0], s[1], g[G_rsize], g[G_rdamp], g[G_rmix]);
            float mid = (s[0] + s[1]) * 0.5f, side = (s[0] - s[1]) * 0.5f * g[G_width];
            float m = g[G_master] * 1.4f;
            L[i] = limit((mid + side) * m); R[i] = limit((mid - side) * m);
        }
    }
    static float limit(float x) { // transparent below 0.7, soft ceiling at 1.0
        if (!std::isfinite(x)) return 0;
        float a = std::fabs(x);
        return a <= 0.7f ? x : std::copysign(0.7f + 0.3f * std::tanh((a - 0.7f) / 0.3f), x);
    }
};
}
