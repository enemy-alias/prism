#pragma once
#include "dsp/Chords.h"
#include "dsp/Grains.h"

namespace prism
{
inline Patch initPatch()
{
    Patch p; const auto& d = params(); for (int i = 0; i < kParams; ++i) p.set (i, d[(size_t) i].def);
    p.key = 0; p.scale = 0; p.size = 2; p.chords = buildChordMap (0, 0, 2); p.progKey = { 5, 7, 4, 9, 5, 7, 0, 4 }; p.progLen.fill (4);
    for (int l = 0; l < kLfos; ++l) for (int k = 0; k < kDrawn; ++k) { const float x = (float) k / kDrawn; p.drawn[(size_t) l][(size_t) k] = l == 0 ? 1 - 2 * std::fabs (2 * x - 1) : l == 1 ? std::exp (-5 * x) * 2 - 1 : l == 2 ? ((k / 4) & 1 ? -1.0f + x : 1 - x) : 0.65f * fsin (x) + 0.45f * fsin (x * 3); }
    p.samples[0].factory = 0; p.samples[1].factory = 4;
    p.seq[0] = { 1, 0, 0.5f, 0, 1, 0, 0.5f, 0.25f, 1, 0, 0.5f, 0, 1, 0, 0.5f, 0.25f }; p.seq[1] = { 0, 0.25f, 0.5f, 0.75f, 1, 0.75f, 0.5f, 0.25f, 0, -0.25f, -0.5f, -0.75f, -1, -0.75f, -0.5f, -0.25f };
    return p;
}

namespace build
{
enum Pattern { All, Upper, Low4, Top, Alternate, Root };
struct B
{
    Patch p = initPatch(); int nr = 0;
    explicit B (const char* n) { p.name = n; for (int t = 0; t < kTones; ++t) for (int c = 0; c < kColumns; ++c) p.set (mixP (t, c, 0), 0); }
    B& set (int i, float v) { p.set (i, v); return *this; }
    B& use (int col, Pattern pt, float lv = 0.65f)
    {
        for (int t = 0; t < kTones; ++t) { const bool on = pt == All || (pt == Upper && t > 0) || (pt == Low4 && t < 4) || (pt == Top && t >= 2) || (pt == Alternate && (t & 1) == 0) || (pt == Root && t == 0); if (on) p.set (mixP (t, col, 0), lv); }
        return *this;
    }
    B& sound (int l, int s, float colour, float shape, float a = -1, float d = -1, float sus = -1, float r = -1, float w = -1)
    {
        p.set (layerP (l, LSound), (float) s); p.set (layerP (l, LColour), colour); p.set (layerP (l, LShape), shape);
        if (a >= 0) p.set (layerP (l, LAttack), a); if (d >= 0) p.set (layerP (l, LDecay), d); if (sus >= 0) p.set (layerP (l, LSustain), sus); if (r >= 0) p.set (layerP (l, LRelease), r); if (w >= 0) p.set (layerP (l, LWidth), w); return *this;
    }
    B& matter (int a, int b, int c, int e, float x, float y, float z, float lv, float strike = 0.55f, float feed = 0.25f, float decay = 1)
    { p.set (pMat0, (float) a); p.set (pMat1, (float) b); p.set (pMat2, (float) c); p.set (pMat3, (float) e); p.set (pMatX, x); p.set (pMatY, y); p.set (pMatZ, z); p.set (pMatLevel, lv); p.set (pMatStrike, strike); p.set (pMatFeed, feed); p.set (pMatDecay, decay); return *this; }
    B& grain (int a, int b, float morph, float size, float dens, float spray, float oct, float lv, float att = 0.12f, float rel = 0.9f)
    { p.samples[0].factory = a; p.samples[1].factory = b; p.set (pGrainMorph, morph); p.set (pGrainSize, size); p.set (pGrainDensity, dens); p.set (pGrainSpray, spray); p.set (pGrainOctave, oct); p.set (pGrainLevel, lv); p.set (pGrainAttack, att); p.set (pGrainRelease, rel); return *this; }
    B& harmony (int key, int scale, int size, std::array<int, kProg> degrees, int spread = 1, int inv = 0)
    { p.key = key; p.scale = scale; p.size = size; p.chords = buildChordMap (key, scale, size); for (int i = 0; i < kProg; ++i) p.progKey[(size_t) i] = (key + scaleSteps[scale][degrees[(size_t) i]]) % 12; p.set (pSpread, (float) spread); p.set (pInversion, (float) inv); return *this; }
    B& reverb (float size, float decay, float shim, float mix, int iv = 1) { p.set (pShOn, 1); p.set (pShSize, size); p.set (pShDecay, decay); p.set (pShShimmer, shim); p.set (pShMix, mix); p.set (pShInterval, (float) iv); return *this; }
    B& ott (float depth, float hi = 0) { p.set (pOtOn, depth > 0); p.set (pOtDepth, depth); p.set (pOtHigh, hi); return *this; }
    B& delay (float mix, float fb = 0.35f, float time = 0.62f, float spread = 0.3f, float smear = 0.2f) { p.set (pSdOn, mix > 0); p.set (pSdMix, mix); p.set (pSdFeedback, fb); p.p[(size_t) pSdTime] = time; p.set (pSdSpread, spread); p.set (pSdSmear, smear); return *this; }
    B& sat (float drive, float mix = 0.6f, float even = 0.3f) { p.set (pStOn, 1); p.set (pStDrive, drive); p.set (pStMix, mix); p.set (pStHarm, even); return *this; }
    B& chorus (float mix, float rate = 0.6f, float depth = 0.4f) { p.set (pChOn, 1); p.set (pChMix, mix); p.set (pChRate, rate); p.set (pChDepth, depth); return *this; }
    B& route (int s, int d, float a, int via = 0) { p.routes[(size_t) nr++] = { s, d, a, via }; return *this; }
    B& filter (int type, float hz, float res = 0.25f, float env = 0.25f, float drive = 0.1f, float key = 0.4f, float spread = 0) { p.set (pFlOn, 1); p.set (pFlType, (float) type); p.set (pFlCutoff, hz); p.set (pFlRes, res); p.set (pFlEnv, env); p.set (pFlDrive, drive); p.set (pFlKey, key); p.set (pFlSpread, spread); return *this; }
    B& env (int i, float a, float d, float s, float r) { p.set (envP (i, 0), a); p.set (envP (i, 1), d); p.set (envP (i, 2), s); p.set (envP (i, 3), r); return *this; }
    B& lfo (int i, int shape, float rate, bool sync = false, float fade = 0) { p.p[(size_t) lfoP (i, 0)] = sync ? rate / (kDivs - 1) : rate; p.set (lfoP (i, 1), (float) shape); p.set (lfoP (i, 2), sync); p.set (lfoP (i, 4), fade); return *this; }
    B& arp (int mode, int div, float gate = 0.6f, int oct = 1, float swing = 0, float ratchet = 0) { p.set (pArOn, 1); p.set (pArMode, (float) mode); p.set (pArRate, (float) div); p.set (pArGate, gate); p.set (pArOct, (float) oct); p.set (pArSwing, swing); p.set (pArRatchet, ratchet); return *this; }
    B& eq (float lo, float mid, float hi, float midHz = 1400) { p.set (pEqOn, 1); p.set (pEqLow, lo); p.set (pEqMid, mid); p.set (pEqHigh, hi); p.set (pEqMidF, midHz); return *this; }
    B& glitch (float chance, int div = 9, float rev = 0.3f, float pitch = 0.2f) { p.set (pGlOn, 1); p.set (pGlChance, chance); p.set (pGlRate, (float) div); p.set (pGlReverse, rev); p.set (pGlPitch, pitch); return *this; }
    B& crush (float bits, float hz, float mix) { p.set (pCrOn, 1); p.set (pCrBits, bits); p.set (pCrRate, hz); p.set (pCrMix, mix); return *this; }
    B& steps (int i, std::array<float, kSeqSteps> v, int n = 16, int div = 11) { p.seq[(size_t) i] = v; p.set (pSeq0 + i * 3, (float) n); p.set (pSeq0 + i * 3 + 1, (float) div); return *this; }
    B& window (int w, bool even = false) { p.set (pGrainWindow, (float) w); p.set (pGrainSync, even); return *this; }
};
}

inline std::vector<Patch> factoryPresets()
{
    using namespace build; std::vector<Patch> v;
    enum { Sy, Pl, Ba, Vo, Be, Gr };
    v.push_back (B ("Sugar glass").use (Sy, Upper, 0.55f).use (Be, All, 0.65f).use (Ba, Root, 0.75f).use (Gr, Upper, 0.55f).sound (Sy, 1, 0.55f, 0.3f, 0.02f, 0.8f, 0.7f, 0.6f).sound (Be, 1, 0.6f, 0.45f).sound (Ba, 1, 0.4f, 0.3f)
        .matter (0, 13, 24, 6, 0.35f, 0.65f, 0.45f, 0.55f).grain (0, 4, 0.5f, 140, 26, 0.2f, 0.25f, 0.5f).harmony (0, 0, 3, { 3, 4, 2, 5, 3, 4, 0, 2 }).reverb (0.6f, 3.4f, 0.35f, 0.28f).ott (0.3f).delay (0.15f).route (SLfo1, pMatX, 0.18f).route (SLfo3, pGrainMorph, 0.3f).p);
    v.push_back (B ("Supersaw drop").use (Sy, All, 0.75f).use (Ba, Root, 0.85f).use (Vo, Top, 0.4f).sound (Sy, 0, 0.8f, 0.5f, 0.003f, 1.0f, 0.9f, 0.25f, 1).sound (Ba, 2, 0.45f, 0.35f).sound (Vo, 5, 0.7f, 0.6f)
        .matter (17, 13, 43, 6, 0.7f, 0.7f, 0.6f, 0.35f).harmony (5, 0, 3, { 3, 4, 2, 5, 3, 4, 5, 0 }, 2).reverb (0.5f, 1.8f, 0.2f, 0.2f).ott (0.65f, 1).sat (0.3f, 0.5f).delay (0).p);
    v.push_back (B ("Music box").use (Be, All, 0.7f).use (Pl, Alternate, 0.4f).sound (Be, 2, 0.6f, 0.45f, 0.001f, 1.8f, 0, 0.8f).sound (Pl, 2, 0.5f, 0.3f)
        .matter (24, 25, 26, 27, 0.2f, 0.8f, 0.4f, 0.6f, 0.7f, 0.1f).harmony (9, 0, 1, { 0, 2, 5, 3, 1, 4, 0, 4 }).reverb (0.45f, 2.2f, 0.15f, 0.24f).ott (0.15f).delay (0.12f, 0.3f, 0.7f).set (pStrum, 32).p);
    v.push_back (B ("Vocal chop").use (Vo, All, 0.75f).use (Ba, Root, 0.75f).use (Gr, Upper, 0.45f).sound (Vo, 6, 0.8f, 0.62f, 0.004f, 0.35f, 0.25f, 0.2f).sound (Ba, 0, 0.5f, 0.4f)
        .matter (43, 0, 42, 13, 0.4f, 0.6f, 0.5f, 0.35f).grain (3, 0, 0.3f, 70, 30, 0.1f, 0.3f, 0.45f, 0.01f, 0.3f).harmony (7, 0, 3, { 5, 3, 0, 4, 5, 3, 1, 4 }).reverb (0.4f, 1.6f, 0.25f, 0.22f).ott (0.5f).delay (0.25f, 0.45f, 0.62f, 0.4f).chorus (0.3f).p);
    v.push_back (B ("Glass harp pad").use (Gr, All, 0.75f).use (Vo, Upper, 0.4f).use (Sy, Alternate, 0.4f).sound (Vo, 4, 0.5f, 0.5f, 0.6f, 1, 0.9f, 1.6f).sound (Sy, 6, 0.5f, 0.3f, 0.5f, 1, 0.9f, 1.4f)
        .matter (2, 1, 22, 34, 0.4f, 0.7f, 0.35f, 0.5f, 0.2f, 0.5f, 1.4f).grain (4, 2, 0.4f, 320, 18, 0.3f, 0.25f, 0.6f, 0.5f, 2).harmony (2, 2, 4, { 0, 1, 5, 4, 0, 1, 2, 4 }, 2).reverb (0.85f, 7, 0.45f, 0.42f).ott (0.12f).delay (0.1f, 0.5f, 0.45f).route (SLfo3, pGrainMorph, 0.4f).route (SLfo1, pMatY, 0.25f).p);
    v.push_back (B ("Koto candy").use (Pl, All, 0.75f).use (Be, Top, 0.5f).use (Ba, Root, 0.6f).sound (Pl, 3, 0.75f, 0.35f).sound (Be, 6, 0.6f, 0.5f).sound (Ba, 7, 0.5f, 0.4f, 0.001f, 0.4f, 0, 0.2f)
        .matter (32, 44, 25, 13, 0.3f, 0.6f, 0.5f, 0.45f, 0.75f).harmony (4, 1, 1, { 5, 6, 0, 2, 5, 6, 3, 4 }).reverb (0.4f, 1.6f, 0.2f, 0.18f).ott (0.4f).delay (0.2f, 0.4f, 0.7f, 0.5f).set (pStrum, 24).p);
    v.push_back (B ("Liquid chrome").use (Sy, All, 0.6f).use (Be, Upper, 0.5f).use (Ba, Root, 0.8f).sound (Sy, 4, 0.6f, 0.35f, 0.02f, 1, 0.8f, 0.5f).sound (Be, 7, 0.6f, 0.5f).sound (Ba, 3, 0.45f, 0.45f)
        .matter (6, 11, 7, 17, 0.3f, 0.7f, 0.6f, 0.65f, 0.7f, 0.45f, 1.2f).harmony (10, 3, 3, { 0, 3, 5, 4, 0, 3, 6, 4 }).reverb (0.55f, 3, 0.3f, 0.24f, 2).ott (0.45f).sat (0.35f, 0.5f, 0.5f).chorus (0.4f, 0.4f, 0.5f).route (SLfo1, layerP (0, LShape), 0.2f).route (SLfo2, pMatX, 0.25f).p);
    v.push_back (B ("Bubble keys").use (Be, All, 0.7f).use (Ba, Root, 0.7f).use (Sy, Upper, 0.35f).sound (Be, 0, 0.6f, 0.5f, 0.001f, 1.6f, 0.1f, 0.4f).sound (Ba, 1, 0.45f, 0.3f).sound (Sy, 3, 0.5f, 0.4f, 0.004f, 0.4f, 0.3f, 0.3f)
        .matter (38, 40, 39, 43, 0.5f, 0.5f, 0.5f, 0.5f, 0.6f, 0.2f, 0.8f).harmony (3, 0, 3, { 1, 4, 0, 5, 1, 4, 2, 5 }).reverb (0.4f, 1.6f, 0.15f, 0.18f).ott (0.3f).chorus (0.45f, 0.8f).delay (0.1f).p);
    v.push_back (B ("Choir of ice").use (Vo, All, 0.7f).use (Gr, Upper, 0.6f).use (Be, Top, 0.4f).sound (Vo, 5, 0.7f, 0.55f, 0.25f, 1, 0.9f, 1.4f, 1).sound (Be, 6, 0.7f, 0.5f)
        .matter (14, 15, 16, 12, 0.5f, 0.6f, 0.6f, 0.5f, 0.6f, 0.4f, 1.4f).grain (2, 11, 0.45f, 180, 24, 0.25f, 0.4f, 0.55f, 0.3f, 1.6f).harmony (6, 1, 3, { 0, 5, 2, 6, 0, 5, 3, 4 }, 1).reverb (0.8f, 6, 0.5f, 0.38f).ott (0.2f).delay (0.12f, 0.5f).route (SEnv2, pMatZ, 0.25f).p);
    v.push_back (B ("Toy pop").use (Be, All, 0.65f).use (Pl, All, 0.55f).use (Ba, Root, 0.75f).sound (Be, 4, 0.55f, 0.4f, 0.001f, 1.1f, 0, 0.4f).sound (Pl, 6, 0.6f, 0.35f, 0.001f, 0.5f, 0, 0.3f).sound (Ba, 5, 0.4f, 0.3f, 0.003f, 0.4f, 0.5f, 0.12f)
        .matter (27, 44, 23, 42, 0.4f, 0.5f, 0.45f, 0.45f, 0.7f).harmony (2, 0, 0, { 0, 4, 5, 3, 0, 4, 1, 4 }, 0).reverb (0.35f, 1.2f, 0.1f, 0.15f).ott (0.5f).sat (0.25f, 0.4f).delay (0).p);
    v.push_back (B ("Future bass stab").use (Sy, All, 0.75f).use (Pl, Top, 0.45f).use (Ba, Root, 0.85f).sound (Sy, 0, 0.72f, 0.42f, 0.003f, 0.35f, 0.45f, 0.18f, 1).sound (Pl, 5, 0.6f, 0.5f).sound (Ba, 2, 0.4f, 0.4f, 0.003f, 0.5f, 0.7f, 0.12f)
        .matter (43, 17, 13, 6, 0.6f, 0.4f, 0.5f, 0.35f).harmony (8, 0, 4, { 3, 2, 5, 0, 3, 2, 1, 4 }, 1).reverb (0.45f, 1.5f, 0.2f, 0.18f).ott (0.7f, 1).sat (0.3f, 0.5f).delay (0).route (SSeq1, layerP (0, LColour), 0.25f).p);
    v.push_back (B ("Neon drift").use (Sy, All, 0.55f).use (Gr, All, 0.65f).use (Ba, Root, 0.6f).sound (Sy, 6, 0.65f, 0.4f, 0.4f, 1, 0.9f, 1.6f, 1).sound (Ba, 0, 0.4f, 0.2f, 0.05f, 1, 0.9f, 0.8f)
        .matter (47, 43, 22, 6, 0.3f, 0.6f, 0.5f, 0.55f, 0.3f, 0.5f, 1.6f).grain (10, 5, 0.5f, 240, 20, 0.35f, 0.45f, 0.55f, 0.4f, 2).harmony (11, 2, 4, { 0, 1, 0, 4, 5, 1, 2, 4 }, 2).reverb (0.8f, 8, 0.55f, 0.4f, 1).ott (0.1f).chorus (0.35f, 0.2f, 0.6f).delay (0.15f, 0.55f, 0.4f, -0.4f, 0.4f).route (SLfo3, pMatX, 0.4f).route (SLfo1, pMatY, 0.3f).route (SLfo3, pGrainPosA, 0.25f).p);
    v.push_back (B ("Harp and pearl").use (Pl, All, 0.75f).use (Be, Alternate, 0.4f).use (Gr, Top, 0.45f).sound (Pl, 2, 0.6f, 0.4f, 0.001f, 3, 0, 1.4f, 0.8f).sound (Be, 3, 0.5f, 0.45f)
        .matter (30, 45, 28, 2, 0.4f, 0.6f, 0.4f, 0.45f, 0.45f, 0.2f, 1.2f).grain (6, 4, 0.4f, 160, 16, 0.2f, 0.4f, 0.45f, 0.2f, 1.4f).harmony (1, 0, 3, { 3, 0, 4, 5, 3, 0, 1, 4 }).reverb (0.6f, 3.6f, 0.3f, 0.3f).ott (0.1f).delay (0.12f).set (pStrum, 60).p);
    v.push_back (B ("Broken crystal").use (Be, All, 0.6f).use (Gr, All, 0.7f).sound (Be, 6, 0.85f, 0.7f, 0.001f, 1.2f, 0, 1)
        .matter (13, 12, 5, 17, 0.5f, 0.5f, 0.8f, 0.6f, 0.9f, 0.4f, 0.8f).grain (9, 11, 0.5f, 38, 48, 0.7f, 0.6f, 0.6f, 0.005f, 0.8f).harmony (4, 6, 3, { 0, 3, 5, 1, 0, 3, 6, 4 }).reverb (0.6f, 3, 0.4f, 0.28f, 2).ott (0.45f, 1).delay (0.3f, 0.6f, 0.75f, 0.8f, 0.5f).route (SLfo2, pGrainPosB, 0.4f).route (SRandom, pMatX, 0.5f).p);
    v.push_back (B ("Donk").use (Ba, Low4, 0.75f).use (Sy, Top, 0.45f).use (Vo, Top, 0.35f).sound (Ba, 7, 0.65f, 0.55f, 0.001f, 0.3f, 0, 0.12f).set (layerP (2, LOct), 0).sound (Sy, 2, 0.6f, 0.3f, 0.002f, 0.2f, 0.1f, 0.15f).sound (Vo, 2, 0.8f, 0.65f, 0.003f, 0.2f, 0, 0.15f)
        .matter (41, 36, 42, 25, 0.5f, 0.6f, 0.4f, 0.35f, 0.8f).harmony (9, 1, 0, { 0, 5, 3, 4, 0, 5, 6, 4 }, 0).reverb (0.3f, 0.9f, 0.05f, 0.12f).ott (0.6f).sat (0.4f, 0.6f).delay (0).p);
    v.push_back (B ("Snow piano").use (Be, All, 0.75f).use (Vo, Upper, 0.3f).sound (Be, 0, 0.4f, 0.35f, 0.001f, 3.2f, 0, 0.7f).sound (Vo, 4, 0.4f, 0.5f, 0.3f, 1, 0.8f, 1.2f)
        .matter (31, 26, 16, 45, 0.2f, 0.7f, 0.35f, 0.5f, 0.5f, 0.2f, 1).harmony (10, 0, 3, { 5, 2, 3, 0, 5, 2, 1, 4 }).reverb (0.6f, 3.2f, 0.25f, 0.28f).ott (0.1f).delay (0.08f).p);
    v.push_back (B ("Granular vowels").use (Gr, All, 0.8f).use (Ba, Root, 0.55f).sound (Ba, 0, 0.4f, 0.3f)
        .matter (0, 1, 43, 39, 0.5f, 0.5f, 0.4f, 0.4f, 0.3f, 0.5f).grain (0, 1, 0.5f, 90, 40, 0.12f, 0.2f, 0.65f, 0.03f, 0.5f).harmony (0, 3, 2, { 0, 3, 6, 5, 0, 3, 1, 4 }).reverb (0.5f, 2.4f, 0.3f, 0.25f).ott (0.4f).delay (0.15f).route (SSeq2, pGrainMorph, 0.5f).route (SLfo2, pGrainPosA, 0.2f).p);
    v.push_back (B ("Bell weather").use (Be, All, 0.7f).use (Gr, Top, 0.4f).sound (Be, 5, 0.6f, 0.45f, 0.001f, 5, 0, 2.4f)
        .matter (18, 19, 22, 21, 0.6f, 0.5f, 0.45f, 0.6f, 0.6f, 0.15f, 1).grain (4, 9, 0.6f, 260, 12, 0.4f, 0.5f, 0.45f, 0.4f, 2).harmony (7, 2, 1, { 0, 4, 1, 5, 0, 4, 2, 1 }, 2).reverb (0.75f, 6, 0.4f, 0.36f).ott (0.08f).delay (0.1f).p);
    v.push_back (B ("Rubber candy").use (Ba, Low4, 0.6f).use (Pl, Top, 0.6f).use (Be, Top, 0.4f).sound (Ba, 6, 0.55f, 0.45f, 0.002f, 0.5f, 0.2f, 0.15f).set (layerP (2, LOct), 0).sound (Pl, 5, 0.7f, 0.6f).sound (Be, 7, 0.6f, 0.5f)
        .matter (35, 42, 40, 44, 0.4f, 0.4f, 0.5f, 0.45f, 0.6f).harmony (5, 4, 1, { 0, 6, 3, 0, 0, 6, 1, 4 }, 0).reverb (0.35f, 1.2f, 0.2f, 0.16f).ott (0.45f).sat (0.3f).chorus (0.3f).delay (0.12f).p);
    v.push_back (B ("Wavefold lead").use (Sy, Root, 0.95f).use (Vo, Root, 0.5f).use (Be, Root, 0.6f).set (pGlide, 70).sound (Sy, 7, 0.75f, 0.5f, 0.004f, 0.8f, 0.85f, 0.25f).sound (Vo, 0, 0.8f, 0.7f, 0.01f, 0.6f, 0.7f, 0.25f).sound (Be, 1, 0.7f, 0.5f)
        .matter (0, 17, 43, 6, 0.4f, 0.7f, 0.6f, 0.5f, 0.6f, 0.4f).harmony (0, 0, 2, { 3, 4, 2, 5, 3, 4, 0, 2 }).reverb (0.45f, 2, 0.35f, 0.24f).ott (0.5f).sat (0.3f).delay (0.22f, 0.4f, 0.62f).route (SLfo1, layerP (0, LShape), 0.15f).p);
    static const char* const cat[20] = { "Pads", "Leads", "Keys", "Vocal", "Pads", "Plucks", "Leads", "Keys", "Vocal", "Keys", "Leads", "Pads", "Plucks", "Textures", "Bass", "Keys", "Vocal", "Keys", "Bass", "Leads" };
    for (size_t i = 0; i < v.size(); ++i) v[i].category = cat[i];
    auto add = [&] (const char* c, B b) { b.p.category = c; v.push_back (b.p); };
#include "FactoryPresets.inc"
    return v;
}
} // namespace prism
