// Single source of truth for every DUKU parameter (used by engine, plugin and tests).
#pragma once
#include <string>
#include <array>
#include <cstdlib>
#include <sstream>

namespace duku {

struct ParamDef { const char* id; const char* label; float min, max, def; const char* choices; bool integer; float centre; };

#define DUKU_WAVES "Sine|Saw|Square|Triangle|Noise|Wavetable"
#define DUKU_SOUNDS "Piano|Electric Piano|Bell|Kalimba|Balafon|Choir|Strings|Talking Drum|Kpanlogo|Afro Kit|User Sample"

#define DUKU_LAYER_PARAMS(X) \
 X(on,"On",0,1,1,"Off|On",true,0) X(source,"Source",0,1,0,"Synth|Sample",true,0) \
 X(sound,"Sample",0,10,0,DUKU_SOUNDS,true,0) X(wave,"Osc 1",0,5,1,DUKU_WAVES,true,0) \
 X(wtpos,"WT Position",0,1,0,nullptr,false,0) X(wave2,"Osc 2",0,5,1,DUKU_WAVES,true,0) \
 X(osc2,"Osc 2 Level",0,1,0,nullptr,false,0) X(osc2semi,"Osc 2 Pitch",-24,24,0,nullptr,true,0) \
 X(sub,"Sub",0,1,0,nullptr,false,0) X(noise,"Noise",0,1,0,nullptr,false,0) \
 X(unison,"Unison",1,7,1,nullptr,true,0) X(detune,"Detune",0,50,12,nullptr,false,0) \
 X(start,"Start",0,0.95f,0,nullptr,false,0) X(end,"End",0.05f,1,1,nullptr,false,0) \
 X(loop,"Loop",0,1,0,"Off|On",true,0) X(reverse,"Reverse",0,1,0,"Off|On",true,0) \
 X(vol,"Volume",0,1,0.7f,nullptr,false,0) X(pan,"Pan",-1,1,0,nullptr,false,0) \
 X(octave,"Octave",-3,3,0,nullptr,true,0) X(semi,"Semitone",-12,12,0,nullptr,true,0) \
 X(att,"Attack",0.001f,8,0.005f,nullptr,false,0.3f) X(dec,"Decay",0.005f,8,0.5f,nullptr,false,0.6f) \
 X(sus,"Sustain",0,1,0.8f,nullptr,false,0) X(rel,"Release",0.005f,10,0.3f,nullptr,false,0.8f) \
 X(ftype,"Filter",0,2,0,"Low-pass|High-pass|Band-pass",true,0) X(cutoff,"Cutoff",30,18000,18000,nullptr,false,1000) \
 X(reso,"Resonance",0,0.95f,0.1f,nullptr,false,0) X(fenv,"Env Amount",-6,6,0,nullptr,false,0) \
 X(fatt,"F Attack",0.001f,8,0.005f,nullptr,false,0.3f) X(fdec,"F Decay",0.005f,8,0.4f,nullptr,false,0.6f) \
 X(fsus,"F Sustain",0,1,0,nullptr,false,0) X(frel,"F Release",0.005f,10,0.3f,nullptr,false,0.8f) \
 X(lforate,"LFO Rate",0.05f,20,5,nullptr,false,3) X(lfoshape,"LFO Shape",0,2,0,"Sine|Triangle|Square",true,0) \
 X(lfopitch,"LFO Pitch",0,2,0,nullptr,false,0.3f) X(lfocut,"LFO Filter",0,4,0,nullptr,false,0) \
 X(lfoamp,"LFO Volume",0,1,0,nullptr,false,0) X(penv,"Pitch Env",-24,24,0,nullptr,false,0) \
 X(ptime,"Pitch Time",0.005f,2,0.08f,nullptr,false,0.2f) X(glide,"Glide",0,1,0,nullptr,false,0.15f) \
 X(velsens,"Vel Sens",0,1,0.7f,nullptr,false,0) X(vello,"Vel Low",1,127,1,nullptr,true,0) \
 X(velhi,"Vel High",1,127,127,nullptr,true,0) X(keylo,"Key Low",0,127,0,nullptr,true,0) \
 X(keyhi,"Key High",0,127,127,nullptr,true,0) X(drive,"Drive",0,1,0,nullptr,false,0) \
 X(lchorus,"Layer Chorus",0,1,0,nullptr,false,0)

#define DUKU_GLOBAL_PARAMS(X) \
 X(master,"Master",0,1,0.7f,nullptr,false,0) X(blend,"A / B Blend",0,1,0.5f,nullptr,false,0) \
 X(bendrange,"Bend Range",0,24,2,nullptr,true,0) \
 X(dist,"Distortion",0,1,0,nullptr,false,0) X(sat,"Saturation",0,1,0,nullptr,false,0) \
 X(compthr,"Comp Threshold",-40,0,0,nullptr,false,0) X(compratio,"Comp Ratio",1,10,2,nullptr,false,0) \
 X(eqlow,"EQ Low",-12,12,0,nullptr,false,0) X(eqfreq,"EQ Mid Freq",100,8000,1000,nullptr,false,1000) \
 X(eqmid,"EQ Mid",-12,12,0,nullptr,false,0) X(eqhigh,"EQ High",-12,12,0,nullptr,false,0) \
 X(chorus,"Chorus",0,1,0,nullptr,false,0) X(phaser,"Phaser",0,1,0,nullptr,false,0) \
 X(flanger,"Flanger",0,1,0,nullptr,false,0) \
 X(dtime,"Delay Time",0.02f,1.5f,0.375f,nullptr,false,0.35f) X(dfb,"Delay Feedback",0,0.9f,0.35f,nullptr,false,0) \
 X(dmix,"Delay Mix",0,1,0,nullptr,false,0) \
 X(rsize,"Reverb Size",0,1,0.6f,nullptr,false,0) X(rdamp,"Reverb Damping",0,1,0.4f,nullptr,false,0) \
 X(rmix,"Reverb Mix",0,1,0.15f,nullptr,false,0) X(width,"Stereo Width",0,2,1,nullptr,false,0)

enum LayerParam {
#define X(id,...) L_##id,
    DUKU_LAYER_PARAMS(X)
#undef X
    L_COUNT };
enum GlobalParam {
#define X(id,...) G_##id,
    DUKU_GLOBAL_PARAMS(X)
#undef X
    G_COUNT };

#define X(id,label,mn,mx,def,ch,in,c) { #id, label, (float)(mn), (float)(mx), (float)(def), ch, in, (float)(c) },
inline const ParamDef layerDefs[] = { DUKU_LAYER_PARAMS(X) };
inline const ParamDef globalDefs[] = { DUKU_GLOBAL_PARAMS(X) };
#undef X

struct Patch {
    std::array<std::array<float, L_COUNT>, 2> layer {};
    std::array<float, G_COUNT> global {};
    std::string name = "Init", category = "User";

    Patch() {
        for (auto& l : layer) for (int i = 0; i < L_COUNT; ++i) l[i] = layerDefs[i].def;
        for (int i = 0; i < G_COUNT; ++i) global[i] = globalDefs[i].def;
        layer[1][L_on] = 0;
    }
    static float clampTo(const ParamDef& d, float v) { return !(v > d.min) ? d.min : (v > d.max ? d.max : v); }

    // Preset text format: "key=value" lines; layer keys are prefixed "A." or "B."
    bool parse(const std::string& text) {
        *this = Patch();
        std::istringstream in(text);
        std::string line;
        bool valid = false;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line == "DUKU1") { valid = true; continue; }
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            auto key = line.substr(0, eq), val = line.substr(eq + 1);
            if (key == "name") { name = val; continue; }
            if (key == "category") { category = val; continue; }
            std::istringstream vs(val); vs.imbue(std::locale::classic());
            float v = 0; if (!(vs >> v)) continue;
            if (key.size() > 2 && key[1] == '.' && (key[0] == 'A' || key[0] == 'B')) {
                for (int i = 0; i < L_COUNT; ++i)
                    if (key.compare(2, std::string::npos, layerDefs[i].id) == 0)
                        layer[key[0] == 'B'][i] = clampTo(layerDefs[i], v);
            } else for (int i = 0; i < G_COUNT; ++i)
                if (key == globalDefs[i].id) global[i] = clampTo(globalDefs[i], v);
        }
        return valid;
    }
    std::string serialise() const {
        std::ostringstream o; o.imbue(std::locale::classic());
        o << "DUKU1\nname=" << name << "\ncategory=" << category << "\n";
        for (int l = 0; l < 2; ++l) for (int i = 0; i < L_COUNT; ++i) o << (l ? "B." : "A.") << layerDefs[i].id << "=" << layer[l][i] << "\n";
        for (int i = 0; i < G_COUNT; ++i) o << globalDefs[i].id << "=" << global[i] << "\n";
        return o.str();
    }
};
}
