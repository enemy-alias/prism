#pragma once
#include "Matter.h"

namespace prism
{
enum Module { MdMacros, MdChords, MdStack, MdSynth, MdPluck, MdBass, MdVocal, MdBells, MdGrains, MdMatter,
              MdModulation, MdShimmer, MdOtt, MdDelay, MdSaturation, MdChorus, MdMaster, MdFilter, MdArp, MdEq, MdGlitch, MdCrush, kModules };
inline const char* const moduleNames[kModules] = { "Macros", "Chords", "Layer mix", "Synth", "Pluck", "Bass", "Vocal", "Bells", "Grains", "Matter",
    "Modulation", "Shimmer reverb", "Multiband OTT", "Spectral delay", "Saturation", "Chorus", "Master", "Filter", "Arpeggiator", "Equaliser", "Glitch", "Crusher" };
inline bool moduleDices (int m) { return m != MdMacros && m != MdMaster; }

enum class Curve { Lin, Exp, Pow, Step };
enum class Unit { Pct, BiPct, Hz, Sec, Ms, Db, Cents, Semi, X, Choice, Toggle, Int, LfoRate, DelayTime, Bits };

struct PDef
{
    std::string id, name;
    float lo = 0, hi = 1, def = 0; Curve curve = Curve::Lin; Unit unit = Unit::Pct; int module = 0;
    float sLo = 0, sHi = 1;             // the range Dice prefers, normalised
    bool mod = false, dice = true;
    const char* const* choices = nullptr; int nChoices = 0;

    float denorm (float n) const
    {
        n = clampf (n, 0.0f, 1.0f);
        switch (curve)
        {
            case Curve::Lin:  return lo + (hi - lo) * n;
            case Curve::Exp:  return lo * std::exp2 (n * std::log2 (hi / lo));
            case Curve::Pow:  return lo + (hi - lo) * n * n * n;
            case Curve::Step: return std::floor (lo + (hi - lo) * n + 0.5f);
        }
        return lo;
    }
    float norm (float v) const
    {
        v = clampf (v, std::min (lo, hi), std::max (lo, hi));
        switch (curve)
        {
            case Curve::Lin: case Curve::Step: return (v - lo) / (hi - lo);
            case Curve::Exp: return std::log2 (v / lo) / std::log2 (hi / lo);
            case Curve::Pow: return std::cbrt ((v - lo) / (hi - lo));
        }
        return 0;
    }
};

// ---- parameter indices ---------------------------------------------------------------------------
enum LayerParam { LSound, LOct, LLevel, LAttack, LDecay, LSustain, LRelease, LColour, LShape, LWidth, kLayerParams };
enum P : int
{
    pShimmer, pSugar, pGlass, pSpace, pDeviance, pLevel, pBend,
    pChordOn, pInversion, pSpread, pStrum, pStrumDir, pHuman, pGlide, pLeading,
    pVoiceMode, pHold, pVelCurve, pTuning, pTuneRef, pMpe, pCharacter,
    pArOn, pArMode, pArRate, pArGate, pArOct, pArSwing, pArRatchet,
    pLayer0,
    pMix0 = pLayer0 + kLayers * kLayerParams,                 // [tone][column][level, detune, pan]
    pGrainMorph = pMix0 + kTones * kColumns * 3, pGrainPosA, pGrainPosB, pGrainScan, pGrainSize, pGrainDensity, pGrainSpray, pGrainPitch, pGrainOctave,
    pGrainReverse, pGrainWidth, pGrainColour, pGrainAttack, pGrainRelease, pGrainLevel, pGrainWindow, pGrainSync,
    pMatX, pMatY, pMatZ, pMat0, pMat1, pMat2, pMat3, pMatStrike, pMatFeed, pMatDecay, pMatStretch, pMatWidth, pMatLevel,
    pFlOn, pFlType, pFlCutoff, pFlRes, pFlDrive, pFlEnv, pFlKey, pFlSpread, pFlMix,
    pLfo0,                                                     // [i][rate, shape, sync, retrigger, fade, phase]
    pEnv0 = pLfo0 + kLfos * 6,                                     // [i][A D S R]
    pSeq0 = pEnv0 + kEnvs * 4,                                     // [i][steps, rate, glide]
    pChaosRate = pSeq0 + 2 * 3,
    pShOn, pShSize, pShDecay, pShShimmer, pShInterval, pShTone, pShMix, pShPre, pShWidth, pShFreeze,     // from here on: effects, not per voice
    pOtOn, pOtDepth, pOtTime, pOtLow, pOtMid, pOtHigh, pOtGain,
    pSdOn, pSdTime, pSdSync, pSdFeedback, pSdSpread, pSdSmear, pSdMix, pSdFreeze,
    pStOn, pStDrive, pStHarm, pStTone, pStMix,
    pChOn, pChRate, pChDepth, pChWidth, pChMix,
    pEqOn, pEqLow, pEqLowF, pEqMid, pEqMidF, pEqHigh, pEqHighF,
    pGlOn, pGlRate, pGlChance, pGlReverse, pGlPitch, pGlMix,
    pCrOn, pCrBits, pCrRate, pCrTone, pCrMix,
    pStereo,
    kParams
};
inline int layerP (int layer, int what) { return pLayer0 + layer * kLayerParams + what; }
constexpr int fxOnParam[kFx] = { pShOn, pOtOn, pSdOn, pStOn, pChOn, pEqOn, pGlOn, pCrOn };
constexpr int fxModule[kFx] = { MdShimmer, MdOtt, MdDelay, MdSaturation, MdChorus, MdEq, MdGlitch, MdCrush };
inline int lfoP (int i, int what) { return pLfo0 + i * 6 + what; }
inline int envP (int i, int what) { return pEnv0 + i * 4 + what; }
inline int mixP (int tone, int col, int what) { return pMix0 + (tone * kColumns + col) * 3 + what; }

inline const char* const layerNames[kColumns] = { "Synth", "Pluck", "Bass", "Vocal", "Bells", "Grains" };
constexpr int kSample = 16;     // the layer's own sample comes after the 16 built-in sounds
constexpr int kSounds = 17;
inline const char* const soundNames[kLayers][kSounds] = {
    { "Supersaw", "Soft saw", "Square stack", "Pulse", "Hard sync", "FM glass", "Additive", "Wavefold", "Prism table", "Vowel table", "Glass table", "Comb table", "Metal table", "Bit table", "Choir table", "Sweep table", "Sample" },
    { "Nylon", "Steel", "Harp", "Koto", "Pizzicato", "FM pluck", "Saw pluck", "Mallet", "Harpsichord", "Sitar", "Muted steel", "Glass string", "Clavinet", "Banjo", "Kalimba", "Steel drum", "Sample" },
    { "Sub", "Round", "Reese", "FM growl", "808", "Square", "Rubber", "Donk", "Acid", "Hoover", "FM sub", "Pluck bass", "Vowel growl", "Wide reese", "Click sub", "Fold bass", "Sample" },
    { "Ah", "Eh", "Ee", "Oh", "Oo", "Choir", "Vowel sweep", "Breath", "Ae", "Uh", "Er", "Hum", "Robot", "Small voice", "Talk", "Whisper", "Sample" },
    { "Electric piano", "Glass bell", "Music box", "Celesta", "Toy piano", "Tubular bell", "Crystal", "FM keys", "Gamelan", "Wind chime", "Hand bell", "Vibraphone", "Wire", "Digital bell", "Ice", "Soft keys", "Sample" } };
inline const char* const spreadNames[4] = { "Close", "Open", "Wide", "Full" };
inline const char* const strumNames[3] = { "Up", "Down", "Random" };
constexpr int kLfoShapes = 7;
inline const char* const lfoShapes[kLfoShapes] = { "Sine", "Triangle", "Saw", "Square", "Steps", "Drift", "Drawn" };
constexpr int kFilters = 10;
inline const char* const filterNames[kFilters] = { "Low 12", "Low 24", "High 12", "High 24", "Band", "Notch", "Comb plus", "Comb minus", "Vowel", "Phaser" };
inline const char* const arpModes[7] = { "Up", "Down", "Up and down", "Converge", "Random", "Chord", "As played" };
inline const char* const voiceModes[3] = { "Poly", "Mono", "Legato" };
constexpr int kTunings = 8;
inline const char* const tuningNames[kTunings] = { "Equal", "Just", "Pythagorean", "Meantone", "Werckmeister", "Harmonic", "Septimal", "Stretched" };
inline const float tuningCents[kTunings][12] = {            // offsets from equal temperament, counted from the key's tonic
    { 0,0,0,0,0,0,0,0,0,0,0,0 }, { 0,11.73f,3.91f,15.64f,-13.69f,-1.96f,-9.78f,1.96f,13.69f,-15.64f,17.60f,-11.73f }, { 0,-9.78f,3.91f,-5.87f,7.82f,-1.96f,11.73f,1.96f,-7.82f,5.87f,-3.91f,9.78f },
    { 0,-23.95f,-6.84f,10.27f,-13.69f,3.42f,-20.53f,-3.42f,-27.37f,-10.27f,6.84f,-17.11f }, { 0,-9.78f,-7.82f,-5.87f,-9.78f,-1.96f,-11.73f,-3.91f,-7.82f,-11.73f,-3.91f,-7.82f }, { 0,4.96f,3.91f,-2.49f,-13.69f,-29.22f,-48.68f,1.96f,-27.37f,5.87f,-31.17f,-11.73f },
    { 0,-15.53f,31.17f,-33.13f,35.08f,-1.96f,-17.49f,1.96f,-35.08f,33.13f,-31.17f,15.53f }, { 0,0.5f,1,1.5f,2,2.5f,3,3.5f,4,4.5f,5,5.5f } };
inline const char* const windowNames[4] = { "Smooth", "Percussive", "Swell", "Flat" };
constexpr int kCharacters = 7;
inline const char* const characterNames[kCharacters] = { "Any", "Pad", "Pluck", "Keys", "Lead", "Bass", "Texture" };
inline const char* const intervalNames[4] = { "+7", "+12", "+19", "+24" };
inline const char* const offOn[2] = { "Off", "On" };
constexpr int kDivs = 14;
inline const char* const divNames[kDivs] = { "4 bars", "2 bars", "1 bar", "1/2 D", "1/2", "1/4 D", "1/4", "1/4 T", "1/8 D", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
inline const float divBeats[kDivs] = { 16, 8, 4, 3, 2, 1.5f, 1, 2.0f / 3, 0.75f, 0.5f, 1.0f / 3, 0.25f, 1.0f / 6, 0.125f };

inline const std::vector<PDef>& params()
{
    static const std::vector<PDef> defs = []
    {
        std::vector<PDef> v ((size_t) kParams);
        static std::vector<const char*> matterNames;
        for (auto& m : matterDefs) matterNames.push_back (m.name);

        auto cont = [&] (int i, const std::string& id, const std::string& name, int module, Curve c, Unit u, float lo, float hi, float def, float sLo, float sHi, bool mod = true)
        {
            auto& d = v[(size_t) i]; d.id = id; d.name = name; d.module = module; d.curve = c; d.unit = u; d.lo = lo; d.hi = hi; d.def = def; d.mod = mod;
            d.sLo = d.norm (sLo); d.sHi = d.norm (sHi);
        };
        auto pct = [&] (int i, const std::string& id, const std::string& name, int module, float def, float sLo, float sHi, bool mod = true)
        { cont (i, id, name, module, Curve::Lin, Unit::Pct, 0, 1, def, sLo, sHi, mod); };
        auto step = [&] (int i, const std::string& id, const std::string& name, int module, const char* const* ch, int n, int def)
        {
            auto& d = v[(size_t) i]; d.id = id; d.name = name; d.module = module; d.curve = Curve::Step; d.unit = Unit::Choice;
            d.lo = 0; d.hi = (float) (n - 1); d.def = (float) def; d.choices = ch; d.nChoices = n;
        };
        auto toggle = [&] (int i, const std::string& id, const std::string& name, int module, bool def) { step (i, id, name, module, offOn, 2, def ? 1 : 0); v[(size_t) i].unit = Unit::Toggle; };
        auto whole = [&] (int i, const std::string& id, const std::string& name, int module, int lo, int hi, int def, Unit u = Unit::Int)
        { auto& d = v[(size_t) i]; d.id = id; d.name = name; d.module = module; d.curve = Curve::Step; d.unit = u; d.lo = (float) lo; d.hi = (float) hi; d.def = (float) def; };

        pct (pShimmer, "shimmer", "Shimmer", MdMacros, 0, 0, 1, false); pct (pSugar, "sugar", "Sugar", MdMacros, 0, 0, 1, false);
        pct (pGlass, "glass", "Glass", MdMacros, 0, 0, 1, false);       pct (pSpace, "space", "Space", MdMacros, 0, 0, 1, false);
        pct (pDeviance, "deviance", "Deviance", MdMaster, 0.35f, 0, 1, false);
        cont (pLevel, "level", "Level", MdMaster, Curve::Lin, Unit::Db, -36, 12, 0, -6, 0, false);
        whole (pBend, "bend", "Bend range", MdMaster, 0, 24, 2, Unit::Semi);

        toggle (pChordOn, "chord", "One-finger chords", MdChords, true);
        whole (pInversion, "inversion", "Inversion", MdChords, 0, 5, 0);
        step (pSpread, "spread", "Voicing", MdChords, spreadNames, 4, 1);
        cont (pStrum, "strum", "Strum", MdChords, Curve::Pow, Unit::Ms, 0, 400, 0, 0, 45, false);
        step (pStrumDir, "strumdir", "Strum order", MdChords, strumNames, 3, 0);
        pct (pHuman, "human", "Humanise", MdChords, 0.1f, 0, 0.3f, false);
        cont (pGlide, "glide", "Glide", MdChords, Curve::Pow, Unit::Ms, 0, 1500, 0, 0, 40, false);
        toggle (pLeading, "leading", "Voice leading", MdChords, true);

        step (pVoiceMode, "voicemode", "Note mode", MdMaster, voiceModes, 3, 0);
        toggle (pHold, "hold", "Hold", MdMaster, false);
        cont (pVelCurve, "velcurve", "Velocity curve", MdMaster, Curve::Lin, Unit::BiPct, -1, 1, 0, 0, 0, false);
        step (pTuning, "tuning", "Tuning", MdMaster, tuningNames, kTunings, 0);
        cont (pTuneRef, "tuneref", "Fine tune", MdMaster, Curve::Lin, Unit::Cents, -100, 100, 0, 0, 0, false);
        toggle (pMpe, "mpe", "MPE", MdMaster, false);
        step (pCharacter, "character", "Dice character", MdMaster, characterNames, kCharacters, 0);
        toggle (pArOn, "arp", "Arpeggiator", MdArp, false);
        step (pArMode, "arp_mode", "Pattern", MdArp, arpModes, 7, 0);
        step (pArRate, "arp_rate", "Rate", MdArp, divNames, kDivs, 11);
        cont (pArGate, "arp_gate", "Gate", MdArp, Curve::Lin, Unit::Pct, 0.05f, 2, 0.6f, 0.25f, 1.1f, false);
        whole (pArOct, "arp_octaves", "Octaves", MdArp, 1, 4, 1);
        pct (pArSwing, "arp_swing", "Swing", MdArp, 0, 0, 0.4f, false);
        pct (pArRatchet, "arp_ratchet", "Ratchet", MdArp, 0, 0, 0.35f, false);

        struct LD { int sound, oct; float lvl, a, d, s, r, col, shp, wid; };
        static const LD ld[kLayers] = {
            { 0, 0, 0.62f, 0.010f, 0.9f, 0.75f, 0.45f, 0.62f, 0.35f, 0.80f },
            { 2, 0, 0.62f, 0.001f, 1.6f, 0.0f, 0.60f, 0.60f, 0.40f, 0.50f },
            { 1, -1, 0.62f, 0.004f, 1.0f, 0.8f, 0.20f, 0.40f, 0.30f, 0.10f },
            { 5, 0, 0.55f, 0.060f, 1.0f, 0.85f, 0.60f, 0.55f, 0.50f, 0.70f },
            { 1, 0, 0.58f, 0.001f, 2.2f, 0.0f, 0.90f, 0.55f, 0.45f, 0.60f } };
        static const char* const lp[kLayerParams] = { "Sound", "Octave", "Level", "Attack", "Decay", "Sustain", "Release", "Colour", "Shape", "Width" };
        static const char* const lid[kLayers] = { "synth", "pluck", "bass", "vocal", "bells" };
        for (int l = 0; l < kLayers; ++l)
        {
            const int md = MdSynth + l; const auto& d = ld[l];
            auto id = [&] (int k) { static const char* const s[] = { "sound", "oct", "level", "a", "d", "s", "r", "colour", "shape", "width" }; return std::string (lid[l]) + "_" + s[k]; };
            auto nm = [&] (int k) { return std::string (layerNames[l]) + " " + lp[k]; };
            const bool perc = l == 1 || l == 4;
            step (layerP (l, LSound), id (0), nm (0), md, soundNames[l], kSounds, d.sound);
            whole (layerP (l, LOct), id (1), nm (1), md, -3, 3, d.oct);
            pct (layerP (l, LLevel), id (2), nm (2), md, d.lvl, 0.45f, 0.70f);
            cont (layerP (l, LAttack), id (3), nm (3), md, Curve::Pow, Unit::Sec, 0.001f, 4, d.a, 0.001f, perc ? 0.004f : (l == 2 ? 0.015f : 0.25f));
            cont (layerP (l, LDecay), id (4), nm (4), md, Curve::Pow, Unit::Sec, 0.01f, 10, d.d, perc ? 0.5f : 0.3f, perc ? 3.5f : 1.6f);
            pct (layerP (l, LSustain), id (5), nm (5), md, d.s, perc ? 0.0f : 0.5f, perc ? 0.12f : 1.0f);
            cont (layerP (l, LRelease), id (6), nm (6), md, Curve::Pow, Unit::Sec, 0.005f, 10, d.r, 0.15f, l == 2 ? 0.4f : 1.6f);
            pct (layerP (l, LColour), id (7), nm (7), md, d.col, l == 2 ? 0.2f : 0.4f, l == 2 ? 0.65f : 0.9f);
            pct (layerP (l, LShape), id (8), nm (8), md, d.shp, l == 3 ? 0.35f : 0.1f, l == 3 ? 0.75f : 0.8f);
            pct (layerP (l, LWidth), id (9), nm (9), md, d.wid, l == 2 ? 0.0f : 0.4f, l == 2 ? 0.15f : 1.0f);
        }
        // which layers each chord note plays by default: bass low, bells high
        static const float mx[kTones][kColumns] = {
            { 0.60f, 0, 0.80f, 0, 0.00f, 0.55f }, { 0.65f, 0, 0, 0, 0.40f, 0.65f }, { 0.65f, 0, 0, 0, 0.55f, 0.65f }, { 0.65f, 0, 0, 0, 0.60f, 0.65f }, { 0.60f, 0, 0, 0, 0.70f, 0.65f }, { 0.55f, 0, 0, 0, 0.70f, 0.60f } };
        static const float pn[kTones] = { 0, -0.35f, 0.35f, -0.65f, 0.65f, 0 };
        for (int t = 0; t < kTones; ++t)
            for (int c = 0; c < kColumns; ++c)
            {
                const std::string id = "n" + std::to_string (t + 1) + "_" + (c < kLayers ? lid[c] : "grains"), nm = "Note " + std::to_string (t + 1) + " " + layerNames[c];
                pct (mixP (t, c, 0), id + "_level", nm + " Level", MdStack, mx[t][c], c == 2 ? (t == 0 ? 0.6f : 0.0f) : 0.4f, c == 2 ? (t == 0 ? 0.9f : 0.0f) : 0.8f);
                cont (mixP (t, c, 1), id + "_detune", nm + " Detune", MdStack, Curve::Lin, Unit::Cents, -50, 50, 0, -7, 7);
                cont (mixP (t, c, 2), id + "_pan", nm + " Pan", MdStack, Curve::Lin, Unit::BiPct, -1, 1, c == 2 ? 0.0f : pn[t] * 0.6f, c == 2 ? -0.05f : -0.7f, c == 2 ? 0.05f : 0.7f);
            }

        pct (pGrainMorph, "grain_morph", "Grain Morph", MdGrains, 0.35f, 0, 1);
        pct (pGrainPosA, "grain_pos_a", "Position A", MdGrains, 0.25f, 0.05f, 0.8f);
        pct (pGrainPosB, "grain_pos_b", "Position B", MdGrains, 0.25f, 0.05f, 0.8f);
        cont (pGrainScan, "grain_scan", "Scan", MdGrains, Curve::Lin, Unit::X, -2, 2, 0.15f, 0.0f, 0.6f);
        cont (pGrainSize, "grain_size", "Size", MdGrains, Curve::Exp, Unit::Ms, 12, 600, 130, 50, 320);
        cont (pGrainDensity, "grain_density", "Density", MdGrains, Curve::Exp, Unit::Hz, 1, 90, 26, 14, 55);
        pct (pGrainSpray, "grain_spray", "Spray", MdGrains, 0.18f, 0.02f, 0.4f);
        cont (pGrainPitch, "grain_pitch", "Pitch spread", MdGrains, Curve::Pow, Unit::Cents, 0, 100, 8, 0, 16);
        pct (pGrainOctave, "grain_octave", "Octave grains", MdGrains, 0.15f, 0, 0.5f);
        pct (pGrainReverse, "grain_reverse", "Reverse", MdGrains, 0.1f, 0, 0.4f);
        pct (pGrainWidth, "grain_width", "Width", MdGrains, 0.8f, 0.5f, 1.0f);
        pct (pGrainColour, "grain_colour", "Colour", MdGrains, 0.8f, 0.55f, 1.0f);
        cont (pGrainAttack, "grain_a", "Attack", MdGrains, Curve::Pow, Unit::Sec, 0.002f, 5, 0.12f, 0.01f, 0.6f);
        cont (pGrainRelease, "grain_r", "Release", MdGrains, Curve::Pow, Unit::Sec, 0.01f, 10, 0.9f, 0.3f, 2.2f);
        pct (pGrainLevel, "grain_level", "Level", MdGrains, 0.5f, 0.35f, 0.65f);

        step (pGrainWindow, "grain_window", "Window", MdGrains, windowNames, 4, 0);
        toggle (pGrainSync, "grain_sync", "Density sync", MdGrains, false);

        toggle (pFlOn, "filter_on", "Filter", MdFilter, false);
        step (pFlType, "filter_type", "Type", MdFilter, filterNames, kFilters, 1);
        cont (pFlCutoff, "filter_cutoff", "Cutoff", MdFilter, Curve::Exp, Unit::Hz, 30, 18000, 2400, 400, 9000);
        pct (pFlRes, "filter_resonance", "Resonance", MdFilter, 0.25f, 0.05f, 0.65f);
        pct (pFlDrive, "filter_drive", "Drive", MdFilter, 0.1f, 0, 0.45f);
        cont (pFlEnv, "filter_env", "Envelope 1", MdFilter, Curve::Lin, Unit::BiPct, -1, 1, 0.25f, -0.2f, 0.6f);
        pct (pFlKey, "filter_key", "Key follow", MdFilter, 0.4f, 0.2f, 0.8f);
        cont (pFlSpread, "filter_spread", "Stereo offset", MdFilter, Curve::Lin, Unit::BiPct, -1, 1, 0, -0.35f, 0.35f);
        pct (pFlMix, "filter_mix", "Mix", MdFilter, 1, 0.6f, 1);

        pct (pMatX, "pad_x", "Pad X", MdMatter, 0.35f, 0.08f, 0.92f); pct (pMatY, "pad_y", "Pad Y", MdMatter, 0.6f, 0.08f, 0.92f);
        pct (pMatZ, "pad_z", "Overtones", MdMatter, 0.4f, 0.2f, 0.75f);
        static const char* const cn[4] = { "Matter top left", "Matter top right", "Matter bottom left", "Matter bottom right" };
        static const int cd[4] = { 0, 13, 24, 6 };
        for (int c = 0; c < 4; ++c) step (pMat0 + c, "matter_" + std::to_string (c + 1), cn[c], MdMatter, matterNames.data(), kMatters, cd[c]);
        pct (pMatStrike, "matter_strike", "Hardness", MdMatter, 0.55f, 0.3f, 0.9f);
        pct (pMatFeed, "matter_feed", "Layer feed", MdMatter, 0.25f, 0.05f, 0.55f);
        cont (pMatDecay, "matter_decay", "Decay", MdMatter, Curve::Exp, Unit::X, 0.1f, 5, 1, 0.45f, 1.8f);
        cont (pMatStretch, "matter_stretch", "Stretch", MdMatter, Curve::Lin, Unit::BiPct, -1, 1, 0, -0.05f, 0.05f);
        pct (pMatWidth, "matter_width", "Width", MdMatter, 0.7f, 0.4f, 1.0f);
        pct (pMatLevel, "matter_level", "Level", MdMatter, 0.5f, 0.35f, 0.7f);

        for (int i = 0; i < kLfos; ++i)
        {
            const std::string id = "lfo" + std::to_string (i + 1), nm = "LFO " + std::to_string (i + 1); const int b = pLfo0 + i * 6;
            static const float rd[kLfos] = { 0.35f, 0.55f, 0.25f, 0.45f }; static const int sd[kLfos] = { 0, 1, 5, 6 };
            pct (b, id + "_rate", nm + " Rate", MdModulation, rd[i], 0.15f, 0.7f, false); v[(size_t) b].unit = Unit::LfoRate;
            step (b + 1, id + "_shape", nm + " Shape", MdModulation, lfoShapes, kLfoShapes, sd[i]);
            toggle (b + 2, id + "_sync", nm + " Sync", MdModulation, i == 1); toggle (b + 3, id + "_retrig", nm + " Retrigger", MdModulation, false);
            cont (b + 4, id + "_fade", nm + " Fade in", MdModulation, Curve::Pow, Unit::Sec, 0, 6, 0, 0, 1.2f, false); pct (b + 5, id + "_phase", nm + " Phase", MdModulation, 0, 0, 1, false);
        }
        for (int i = 0; i < kEnvs; ++i)
        {
            const std::string id = "env" + std::to_string (i + 1), nm = "Envelope " + std::to_string (i + 1); const int b = pEnv0 + i * 4;
            cont (b, id + "_a", nm + " Attack", MdModulation, Curve::Pow, Unit::Sec, 0.001f, 8, i ? 0.8f : 0.002f, 0.001f, 1.2f, false);
            cont (b + 1, id + "_d", nm + " Decay", MdModulation, Curve::Pow, Unit::Sec, 0.01f, 10, i ? 1.5f : 0.35f, 0.1f, 2.0f, false);
            pct (b + 2, id + "_s", nm + " Sustain", MdModulation, i ? 0.6f : 0.0f, 0, 0.8f, false);
            cont (b + 3, id + "_r", nm + " Release", MdModulation, Curve::Pow, Unit::Sec, 0.005f, 10, 0.5f, 0.1f, 1.5f, false);
        }
        for (int i = 0; i < 2; ++i)
        {
            const std::string id = "seq" + std::to_string (i + 1), nm = "Steps " + std::to_string (i + 1); const int b = pSeq0 + i * 3;
            whole (b, id + "_steps", nm + " Length", MdModulation, 1, kSeqSteps, i ? 16 : 8);
            step (b + 1, id + "_rate", nm + " Rate", MdModulation, divNames, kDivs, i ? 11 : 9);
            pct (b + 2, id + "_glide", nm + " Glide", MdModulation, 0.1f, 0, 0.5f, false);
        }

        pct (pChaosRate, "chaos_rate", "Chaos Rate", MdModulation, 0.35f, 0.1f, 0.7f, false);

        toggle (pShOn, "reverb_on", "Shimmer reverb", MdShimmer, true);
        pct (pShSize, "reverb_size", "Size", MdShimmer, 0.6f, 0.35f, 0.9f);
        cont (pShDecay, "reverb_decay", "Decay", MdShimmer, Curve::Exp, Unit::Sec, 0.3f, 24, 3.2f, 1.4f, 7);
        pct (pShShimmer, "reverb_shimmer", "Shimmer", MdShimmer, 0.3f, 0.1f, 0.65f);
        step (pShInterval, "reverb_interval", "Interval", MdShimmer, intervalNames, 4, 1);
        pct (pShTone, "reverb_tone", "Tone", MdShimmer, 0.6f, 0.4f, 0.85f);
        pct (pShMix, "reverb_mix", "Mix", MdShimmer, 0.28f, 0.15f, 0.45f);
        cont (pShPre, "reverb_predelay", "Predelay", MdShimmer, Curve::Pow, Unit::Ms, 0, 250, 12, 0, 60);
        pct (pShWidth, "reverb_width", "Width", MdShimmer, 1, 0.7f, 1);
        toggle (pShFreeze, "reverb_freeze", "Freeze", MdShimmer, false); v[(size_t) pShFreeze].dice = false;
        cont (pOtMid, "ott_mid", "Mid", MdOtt, Curve::Lin, Unit::Db, -12, 12, 0, -2, 2);
        toggle (pOtOn, "ott_on", "Multiband OTT", MdOtt, true);
        pct (pOtDepth, "ott_depth", "Depth", MdOtt, 0.25f, 0.1f, 0.6f);
        cont (pOtTime, "ott_time", "Time", MdOtt, Curve::Exp, Unit::X, 0.1f, 10, 1, 0.5f, 2);
        cont (pOtLow, "ott_low", "Low", MdOtt, Curve::Lin, Unit::Db, -12, 12, 0, -2, 2);
        cont (pOtHigh, "ott_high", "High", MdOtt, Curve::Lin, Unit::Db, -12, 12, 0, -2, 3);
        cont (pOtGain, "ott_gain", "Output", MdOtt, Curve::Lin, Unit::Db, -12, 12, 0, -1, 1);
        toggle (pSdOn, "delay_on", "Spectral delay", MdDelay, true);
        pct (pSdTime, "delay_time", "Time", MdDelay, 0.55f, 0.35f, 0.75f); v[(size_t) pSdTime].unit = Unit::DelayTime;
        toggle (pSdSync, "delay_sync", "Sync", MdDelay, true);
        pct (pSdFeedback, "delay_feedback", "Feedback", MdDelay, 0.35f, 0.15f, 0.65f);
        cont (pSdSpread, "delay_spread", "Spread", MdDelay, Curve::Lin, Unit::BiPct, -1, 1, 0.3f, -0.6f, 0.6f);
        pct (pSdSmear, "delay_smear", "Smear", MdDelay, 0.2f, 0, 0.6f);
        pct (pSdMix, "delay_mix", "Mix", MdDelay, 0.18f, 0.05f, 0.35f);
        toggle (pSdFreeze, "delay_freeze", "Freeze", MdDelay, false); v[(size_t) pSdFreeze].dice = false;
        toggle (pStOn, "sat_on", "Saturation", MdSaturation, false);
        pct (pStDrive, "sat_drive", "Drive", MdSaturation, 0.3f, 0.1f, 0.5f);
        pct (pStHarm, "sat_harmonics", "Even harmonics", MdSaturation, 0.3f, 0, 0.8f);
        pct (pStTone, "sat_tone", "Tone", MdSaturation, 0.7f, 0.5f, 1);
        pct (pStMix, "sat_mix", "Mix", MdSaturation, 0.5f, 0.2f, 0.8f);
        toggle (pChOn, "chorus_on", "Chorus", MdChorus, false);
        cont (pChRate, "chorus_rate", "Rate", MdChorus, Curve::Exp, Unit::Hz, 0.05f, 8, 0.6f, 0.2f, 1.6f);
        pct (pChDepth, "chorus_depth", "Depth", MdChorus, 0.4f, 0.15f, 0.6f);
        pct (pChWidth, "chorus_width", "Width", MdChorus, 0.9f, 0.6f, 1);
        pct (pChMix, "chorus_mix", "Mix", MdChorus, 0.4f, 0.2f, 0.6f);
        toggle (pEqOn, "eq_on", "Equaliser", MdEq, false);
        cont (pEqLow, "eq_low", "Low", MdEq, Curve::Lin, Unit::Db, -15, 15, 0, -4, 4); cont (pEqLowF, "eq_low_freq", "Low frequency", MdEq, Curve::Exp, Unit::Hz, 40, 600, 140, 80, 260);
        cont (pEqMid, "eq_mid", "Mid", MdEq, Curve::Lin, Unit::Db, -15, 15, 0, -5, 5); cont (pEqMidF, "eq_mid_freq", "Mid frequency", MdEq, Curve::Exp, Unit::Hz, 200, 8000, 1400, 500, 4000);
        cont (pEqHigh, "eq_high", "High", MdEq, Curve::Lin, Unit::Db, -15, 15, 0, -3, 6); cont (pEqHighF, "eq_high_freq", "High frequency", MdEq, Curve::Exp, Unit::Hz, 1500, 16000, 6500, 4000, 11000);
        toggle (pGlOn, "glitch_on", "Glitch", MdGlitch, false);
        step (pGlRate, "glitch_rate", "Slice", MdGlitch, divNames, kDivs, 9);
        pct (pGlChance, "glitch_chance", "Chance", MdGlitch, 0.4f, 0.15f, 0.6f); pct (pGlReverse, "glitch_reverse", "Reverse", MdGlitch, 0.3f, 0, 0.6f);
        pct (pGlPitch, "glitch_pitch", "Pitch jumps", MdGlitch, 0.2f, 0, 0.6f); pct (pGlMix, "glitch_mix", "Mix", MdGlitch, 1, 0.6f, 1);
        toggle (pCrOn, "crush_on", "Crusher", MdCrush, false);
        cont (pCrBits, "crush_bits", "Bits", MdCrush, Curve::Lin, Unit::X, 2, 16, 10, 6, 14); v[(size_t) pCrBits].unit = Unit::Bits;
        cont (pCrRate, "crush_rate", "Sample rate", MdCrush, Curve::Exp, Unit::Hz, 800, 48000, 16000, 7000, 40000); pct (pCrTone, "crush_tone", "Tone", MdCrush, 0.8f, 0.5f, 1); pct (pCrMix, "crush_mix", "Mix", MdCrush, 0.5f, 0.2f, 0.7f);
        cont (pStereo, "stereo", "Stereo width", MdMaster, Curve::Lin, Unit::Pct, 0, 2, 1, 1, 1, false);
        return v;
    }();
    return defs;
}

inline float lfoHz (float n) { return 0.03f * std::exp2 (n * 9.7f); }                        // 0.03 to 25 Hz
inline int divIndex (float n) { return (int) clampf (std::floor (n * (kDivs - 1) + 0.5f), 0, kDivs - 1); }
inline float delaySeconds (float n) { return 0.03f + 1.47f * n * n; }

// ---- modulation sources ----------------------------------------------------------------------------
enum Src { SNone, SLfo1, SLfo2, SLfo3, SEnv1, SEnv2, SSeq1, SSeq2, SVelocity, SKey, SWheel, SPressure, SRandom, SShimmer, SSugar, SGlass, SSpace, SLfo4, SEnv3, SChaosX, SChaosY, SFollower, SNotePos, SSlide, kSources };
inline int lfoSource (int i) { return i < 3 ? SLfo1 + i : SLfo4; }
inline int envSource (int i) { return i < 2 ? SEnv1 + i : SEnv3; }
inline int lfoOf (int s) { return s >= SLfo1 && s <= SLfo3 ? s - SLfo1 : s == SLfo4 ? 3 : -1; }
inline int envOf (int s) { return s == SEnv1 ? 0 : s == SEnv2 ? 1 : s == SEnv3 ? 2 : -1; }
inline const char* const srcNames[kSources] = { "None", "LFO 1", "LFO 2", "LFO 3", "Envelope 1", "Envelope 2", "Steps 1", "Steps 2", "Velocity", "Key", "Mod wheel", "Aftertouch", "Random",
    "Shimmer", "Sugar", "Glass", "Space", "LFO 4", "Envelope 3", "Chaos X", "Chaos Y", "Follower", "Chord note", "Slide" };

struct Route { int src = 0, dst = 0; float amt = 0; int via = 0; };      // via: a second source that scales the amount

// what a grain slot or a layer's Sample sound plays
struct SampleRef { int factory = -1; std::string file, name; float rootHz = 0; };   // rootHz 0: use the detected pitch

// ---- a complete sound --------------------------------------------------------------------------------
struct Patch
{
    std::string name = "Init", category = "User";
    std::array<float, kParams> p {};                       // normalised
    std::array<std::array<int, kTones>, 12> chords {};     // semitones above the played key; kNoTone = silent
    int key = 0, scale = 0, size = 2;
    std::array<int, kProg> progKey {}, progLen {};         // pitch class or -1, length in beats
    std::array<Route, kRoutes> routes {};
    std::array<std::array<float, kSeqSteps>, 2> seq {};
    std::array<std::array<float, kDrawn>, kLfos> drawn {};  // LFO shapes drawn by hand, -1 to 1
    std::array<int, kFx> fxOrder { 5, 6, 7, 0, 1, 2, 3, 4 };
    std::array<SampleRef, 2 + kLayers> samples {};         // grain slots A and B, then one per layer
    float trim = 0;                                        // dB, evens out loudness between sounds

    float get (int i) const { return params()[(size_t) i].denorm (p[(size_t) i]); }
    void set (int i, float v) { p[(size_t) i] = params()[(size_t) i].norm (v); }
};
} // namespace prism
