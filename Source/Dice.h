#pragma once
#include "dsp/Chords.h"
#include "dsp/Grains.h"

// Dice: rerolls a Patch module by module. Deviance sets how far each value may travel and which harmony is allowed.
namespace prism
{
struct Dice
{
    Patch& p; float d; Rng rng; const std::array<bool, kModules>& locked; int only;   // only: a single module, or -1 for all

    static void roll (Patch& patch, float deviance, uint32_t seed, const std::array<bool, kModules>& locks, int onlyModule = -1)
    {
        Dice x { patch, clampf (deviance, 0, 1), Rng (seed), locks, onlyModule }; x.run();
    }
private:
    bool open (int m) const { return moduleDices (m) && ! locked[(size_t) m] && (only < 0 || only == m); }
    float discrete() const { return 0.05f + 0.90f * d; }         // chance that a stepped choice is rerolled

    void run()
    {
        if (open (MdChords)) chords();
        const auto& defs = params();
        for (int i = 0; i < kParams; ++i)
        {
            const auto& q = defs[(size_t) i]; if (! open (q.module) || ! q.dice || i == pChordOn || i == pLeading) continue;
            if (q.curve != Curve::Step) { continuous (i, q); continue; }
            if (q.module == MdChords || q.module == MdStack) continue;
            stepped (i, q);
        }
        for (int l = 0; l < kLayers; ++l)                                     // a loaded sample stays unless Dice moves off it; an empty one is never chosen
            if (open (MdSynth + l) && (int) p.get (layerP (l, LSound)) == kSample && p.samples[(size_t) (2 + l)].file.empty()) p.set (layerP (l, LSound), (float) rng.range (kSample));
        if (open (MdStack)) stack();
        if (open (MdGrains)) grains();
        if (open (MdModulation)) modulation();
        character();
        if (only < 0) effectsOrder();
        balance();
    }

    void continuous (int i, const PDef& q)
    {
        float& v = p.p[(size_t) i]; const bool level = q.name.find ("Level") != std::string::npos || i == pOtLow || i == pOtHigh || i == pOtGain;
        const bool time = q.unit == Unit::Sec || i == pStrum || i == pGlide;
        const float wide = clampf ((d - 0.45f) / 0.55f, 0, 1) * (level ? 0.15f : time ? 0.45f : i == pShDecay ? 0.5f : 0.9f);
        const float lo = lerp (q.sLo, 0.0f, wide), hi = lerp (q.sHi, 1.0f, wide), goal = lerp (lo, hi, rng.uni());
        const float travel = std::pow (d, 0.75f) * (0.5f + 0.5f * rng.uni()) * (d > 0.75f ? 1.0f + (d - 0.75f) * 2 : 1.0f);
        const float micro = level ? 0.01f : 0.018f;
        v = clampf (lerp (v, goal, std::min (1.0f, travel)) + rng.gauss() * micro * (1 - 0.5f * d), 0, 1);
        if (q.module == MdStack && p.p[(size_t) i] < 0.02f) v = v < 0.02f ? 0 : v;
    }

    void stepped (int i, const PDef& q)
    {
        const int cur = (int) p.get (i);
        for (int l = 0; l < kLayers; ++l) if (i == layerP (l, LOct))
        {
            if (! rng.chance (d * 0.45f)) return; const int home = l == 2 ? -1 : 0;
            p.set (i, (float) (rng.chance (0.6f) ? home : home + (d > 0.6f ? rng.range (3) - 1 : (l == 2 ? 0 : rng.range (2))))); return;
        }
        if (i == pArOn) { if (only == MdArp) p.set (i, 1); return; }
        if (i == pGrainSync || i == pGrainWindow) { if (rng.chance (discrete() * 0.6f)) p.set (i, rng.chance (0.7f) ? 0.0f : (float) (1 + rng.range (i == pGrainSync ? 1 : 3))); return; }
        if (i == pShOn || i == pOtOn || i == pSdOn || i == pStOn || i == pChOn || i == pEqOn || i == pGlOn || i == pCrOn || i == pFlOn)
        {
            if (! rng.chance (discrete() * 0.7f)) return; const float odds = i == pShOn ? 0.92f : i == pOtOn ? 0.7f : i == pSdOn ? 0.65f : i == pGlOn ? 0.06f + 0.24f * d : i == pCrOn ? 0.12f + 0.15f * d : i == pEqOn ? 0.3f : i == pFlOn ? 0.45f : 0.45f; p.set (i, rng.chance (odds) ? 1.0f : 0.0f); return;
        }
        if (! rng.chance (discrete() * (i == pShInterval ? 0.6f : 1.0f))) return;
        if (i == pShInterval) { static const int w[8] = { 1, 1, 1, 1, 2, 3, 0, 2 }; p.set (i, (float) w[rng.range (d > 0.5f ? 8 : 5)]); return; }
        if (i >= pMat0 && i <= pMat3)
        {
            if (d < 0.35f) { const int g = matterDefs[cur].group; p.set (i, (float) (g * 6 + rng.range (6))); }      // stay in the same family of materials
            else p.set (i, (float) rng.range (kMatters));
            return;
        }
        if (i >= pSeq0 && i < pShOn) { const int k = (i - pSeq0) % 3; if (k == 0) { static const int len[6] = { 4, 8, 8, 16, 16, 6 }; p.set (i, (float) (d > 0.7f ? 3 + rng.range (14) : len[rng.range (6)])); } else p.set (i, (float) (6 + rng.range (7))); return; }
        p.set (i, q.lo + (float) rng.range (q.nChoices > 0 ? q.nChoices : (int) (q.hi - q.lo) + 1));
    }

    // ---- harmony ----
    void chords()
    {
        if (rng.chance (0.35f + 0.5f * d)) p.set (pInversion, (float) (rng.chance (0.55f) ? 0 : rng.range (d > 0.6f ? 5 : 3)));
        if (rng.chance (0.3f + 0.6f * d)) p.set (pSpread, (float) (rng.chance (0.6f) ? 1 : rng.range (4)));
        if (rng.chance (d * 0.5f)) p.set (pStrumDir, (float) rng.range (3));
        const bool newKey = rng.chance (clampf ((d - 0.15f) * 1.1f, 0, 0.85f)), newScale = rng.chance (clampf ((d - 0.12f) * 1.1f, 0, 0.9f)), newSize = rng.chance (0.25f + 0.6f * d);
        if (newKey) p.key = rng.range (12);
        if (newScale) { static const int safe[8] = { 0, 1, 0, 2, 3, 0, 1, 2 }; p.scale = d > 0.65f ? rng.range (kScales) : safe[rng.range (8)]; }
        if (newSize) { static const int z[8] = { 1, 2, 3, 3, 4, 2, 5, 1 }; p.size = z[rng.range (8)]; }
        if (newKey || newScale || newSize) p.chords = buildChordMap (p.key, p.scale, p.size);
        vary(); progression (newKey || newScale);
    }

    void vary()       // changes single chords in the map
    {
        static const std::vector<std::vector<int>> strange = {
            { 0, 5, 10, 15, 20 }, { 0, 7, 14, 21, 26 }, { 0, 4, 8, 11, 14 }, { 0, 3, 7, 11, 14 }, { 0, 4, 7, 11, 18, 21 }, { 0, 4, 10, 15, 18 }, { 0, 2, 6, 9, 13 }, { 0, 7, 11, 16, 18 },
            { 0, 6, 10, 16, 20 }, { 0, 4, 8, 14, 18, 22 }, { 0, 3, 6, 11, 14 }, { 0, 4, 7, 13, 17, 20 }, { 0, 5, 7, 11, 16 }, { 0, 3, 8, 14, 19 } };
        const float odd = clampf ((d - 0.55f) * 1.7f, 0, 0.75f);
        for (int pc = 0; pc < 12; ++pc)
        {
            auto& c = p.chords[(size_t) pc];
            if (rng.chance (odd)) { c = packTones (strange[(size_t) rng.range ((int) strange.size())]); continue; }
            if (! rng.chance (0.18f + 0.35f * d)) continue;
            const int rel = (pc - p.key + 12) % 12; int deg = -1; for (int k = 0; k < 7; ++k) if (scaleSteps[p.scale][k] == rel) deg = k; if (deg < 0) continue;
            static const int alt[6] = { 1, 2, 3, 3, 4, 5 }; c = scaleChord (p.scale, deg, alt[rng.range (6)]);      // same root, different extension
        }
    }

    void progression (bool rekeyed)
    {
        static const int t[16][4] = { { 3, 4, 2, 5 }, { 5, 3, 0, 4 }, { 3, 2, 5, 0 }, { 0, 2, 5, 3 }, { 1, 4, 0, 5 }, { 3, 0, 4, 5 }, { 0, 4, 5, 3 }, { 5, 4, 3, 4 }, { 3, 4, 5, 0 }, { 1, 2, 3, 4 }, { 0, 5, 3, 1 }, { 3, 1, 5, 4 }, { 5, 2, 3, 0 }, { 0, 3, 5, 4 }, { 3, 5, 4, 2 }, { 1, 5, 3, 0 } };
        auto pc = [&] (int deg) { return (p.key + scaleSteps[p.scale][deg % 7]) % 12; };
        if (! rekeyed && ! rng.chance (0.15f + 0.85f * d))                       // micro-variation: swap one chord for a relative
        {
            const int i = rng.range (kProg); if (p.progKey[(size_t) i] >= 0 && rng.chance (0.6f)) { int deg = 0; for (int k = 0; k < 7; ++k) if (pc (k) == p.progKey[(size_t) i]) deg = k; p.progKey[(size_t) i] = pc (deg + (rng.chance (0.5f) ? 2 : 5)); }
            return;
        }
        const int* a = t[rng.range (16)]; const int* b = rng.chance (0.6f) ? a : t[rng.range (16)];
        for (int i = 0; i < kProg; ++i) { p.progKey[(size_t) i] = pc (i < 4 ? a[i] : b[i - 4]); p.progLen[(size_t) i] = 4; }
        if (b == a && rng.chance (0.7f)) p.progKey[7] = pc (rng.range (7));      // turn the repeat around
        if (rng.chance (0.25f + 0.4f * d)) { const int i = rng.range (4) * 2; p.progLen[(size_t) i] = 6; p.progLen[(size_t) i + 1] = 2; }
        const float leap = clampf ((d - 0.55f) * 2.0f, 0, 0.8f); int cur = p.progKey[0];
        for (int i = 1; i < kProg; ++i) { if (rng.chance (leap)) { static const int st[8] = { 4, 8, 3, 9, 1, 11, 6, 2 }; p.progKey[(size_t) i] = (cur + st[rng.range (8)]) % 12; if (d > 0.8f) p.progLen[(size_t) i] = 1 + rng.range (6); } cur = p.progKey[(size_t) i]; }
    }

    // ---- which layers sound on which chord notes ----
    void stack()
    {
        if (! rng.chance (0.1f + 0.9f * d)) return;
        bool on[kColumns]; const float odds[kColumns] = { 0.6f, 0.55f, 0.75f, 0.55f, 0.6f, 0.65f }; int n = 0;
        for (int c = 0; c < kColumns; ++c) { on[c] = rng.chance (odds[c]); n += on[c] && c != 2; }
        while (n < 2) { const int c = rng.range (kColumns); if (c != 2 && ! on[c]) { on[c] = true; ++n; } }
        while (n > 4) { const int c = rng.range (kColumns); if (c != 2 && on[c]) { on[c] = false; --n; } }
        for (int c = 0; c < kColumns; ++c)
        {
            if (locked[(size_t) (c < kLayers ? MdSynth + c : (int) MdGrains)]) on[c] = p.p[(size_t) mixP (1, c, 0)] + p.p[(size_t) mixP (0, c, 0)] > 0;       // a locked layer keeps its place
            const int pattern = c == 2 ? 6 : rng.range (d > 0.4f ? 6 : 3);
            for (int t = 0; t < kTones; ++t)
            {
                bool hit = on[c];
                switch (pattern) { case 1: hit &= t > 0; break; case 2: hit &= t < 4; break; case 3: hit &= t >= 2; break; case 4: hit &= (t & 1) == 0; break; case 5: hit &= (t & 1) == 1 || t == 4; break; case 6: hit &= t == 0; break; default: break; }
                p.set (mixP (t, c, 0), hit ? 0.45f + 0.35f * rng.uni() : 0.0f);
            }
        }
    }

    void grains()
    {
        for (int s = 0; s < 2; ++s) { auto& r = p.samples[(size_t) s]; if (r.file.empty() && rng.chance (discrete())) { r = {}; r.factory = rng.range (kFactorySamples); } }     // user audio is never replaced
    }

    void modulation()
    {
        static const int friendly[] = { pMatX, pMatY, pMatZ, pGrainMorph, pGrainPosA, pGrainPosB, pGrainSize, pGrainDensity, pGrainSpray, pGrainOctave, pMatStrike, pMatFeed, pMatDecay, pShShimmer, pSdSpread, pSdSmear, pStDrive, pOtDepth, pGrainColour, pFlCutoff };
        for (auto& s : p.seq) if (rng.chance (discrete())) { const bool stepsOnly = rng.chance (0.5f); for (auto& v : s) v = stepsOnly ? (rng.chance (0.4f) ? 1.0f : 0.0f) : (float) (rng.range (9) - 4) / 4.0f; }
        for (auto& c : p.drawn) if (rng.chance (discrete()))        // new hand-drawn shapes: a few harmonics, or random steps
        {
            const bool blocks = rng.chance (0.35f); float a[4], ph[4], hold = rng.bi(), pk = 0.01f; for (int k = 0; k < 4; ++k) { a[k] = rng.bi() / (float) (k + 1); ph[k] = rng.uni(); }
            for (int k = 0; k < kDrawn; ++k) { if (blocks) { if (k % 4 == 0) hold = rng.bi(); c[(size_t) k] = hold; } else { float v = 0; for (int h = 0; h < 4; ++h) v += a[h] * fsin ((float) (k * (h + 1)) / kDrawn + ph[h]); c[(size_t) k] = v; } pk = std::max (pk, std::fabs (c[(size_t) k])); }
            for (auto& v : c) v /= pk;
        }
        if (! rng.chance (0.08f + 0.92f * d)) { for (auto& r : p.routes) if (r.src != 0) r.amt = clampf (r.amt * (1 + 0.12f * rng.gauss()), -1, 1); return; }
        const int n = 2 + rng.range (3 + (int) (d * 6)); p.routes = {};
        for (int i = 0; i < n; ++i)
        {
            static const int pool[17] = { SLfo1, SLfo2, SLfo3, SEnv1, SEnv2, SSeq1, SSeq2, SLfo4, SEnv3, SVelocity, SKey, SRandom, SChaosX, SChaosY, SFollower, SNotePos, SChaosX };
            Route r; r.src = pool[rng.range (d > 0.5f ? 17 : 9)]; if (rng.chance (0.10f + 0.25f * d)) { static const int vias[5] = { SEnv2, SEnv3, SLfo3, SWheel, SVelocity }; r.via = vias[rng.range (5)]; }
            const int pick = rng.range (28);
            if (pick < 20) r.dst = friendly[pick];
            else { const int l = rng.range (kLayers); r.dst = layerP (l, pick < 25 ? LColour : LShape); }
            r.amt = clampf (rng.gauss() * (0.08f + 0.30f * d), -0.9f, 0.9f); if (std::fabs (r.amt) < 0.04f) r.amt = r.amt < 0 ? -0.06f : 0.06f; p.routes[(size_t) i] = r;
        }
    }

    void effectsOrder()
    {
        if (! rng.chance (clampf ((d - 0.4f) * 1.3f, 0, 0.8f))) return;
        for (int m : fxModule) if (locked[(size_t) m]) return;
        for (int i = kFx - 1; i > 0; --i) std::swap (p.fxOrder[(size_t) i], p.fxOrder[(size_t) rng.range (i + 1)]);
    }

    // Dice character: pulls envelopes and layer choice towards a kind of sound, and leaves the rest to chance.
    void character()
    {
        const int c = (int) p.get (pCharacter); if (c == 0 || only >= 0) return;
        struct Env { float a0, a1, d0, d1, s0, s1, r0, r1; }; static const Env e[kCharacters] = { {}, { 0.25f, 1.2f, 1, 3, 0.7f, 1, 1, 3 }, { 0.001f, 0.004f, 0.25f, 1.4f, 0, 0.1f, 0.2f, 0.8f }, { 0.001f, 0.006f, 0.9f, 3, 0, 0.35f, 0.25f, 0.8f }, { 0.002f, 0.02f, 0.3f, 1, 0.6f, 1, 0.1f, 0.4f }, { 0.001f, 0.01f, 0.2f, 0.9f, 0.3f, 0.9f, 0.08f, 0.25f }, { 0.1f, 1.5f, 1, 4, 0.5f, 1, 1.5f, 5 } };
        const Env& q = e[c]; auto pick = [&] (float a, float b) { return a * std::pow (std::max (b, 1.0e-4f) / std::max (a, 1.0e-4f), rng.uni()); };
        for (int l = 0; l < kLayers; ++l) if (open (MdSynth + l)) { p.set (layerP (l, LAttack), pick (q.a0, q.a1)); p.set (layerP (l, LDecay), pick (q.d0, q.d1)); p.set (layerP (l, LSustain), lerp (q.s0, q.s1, rng.uni())); p.set (layerP (l, LRelease), pick (q.r0, q.r1)); }
        if (open (MdGrains)) { p.set (pGrainAttack, pick (std::max (q.a0, 0.004f), q.a1)); p.set (pGrainRelease, pick (q.r0, q.r1)); }
        if (open (MdStack))
        {
            static const float want[kCharacters][kColumns] = { {}, { 0.8f, 0.05f, 0.4f, 0.7f, 0.2f, 0.9f }, { 0.2f, 0.95f, 0.5f, 0.1f, 0.5f, 0.2f }, { 0.15f, 0.3f, 0.6f, 0.1f, 0.98f, 0.15f }, { 0.98f, 0.1f, 0.2f, 0.4f, 0.2f, 0.1f }, { 0.3f, 0.1f, 1, 0.05f, 0.05f, 0.05f }, { 0.3f, 0.1f, 0.2f, 0.4f, 0.2f, 1 } };
            for (int k = 0; k < kColumns; ++k) { const bool on = rng.chance (want[c][k]); for (int t = 0; t < kTones; ++t) if (! on || k != 2) p.set (mixP (t, k, 0), on ? 0.5f + 0.25f * rng.uni() : 0.0f); else p.set (mixP (t, k, 0), t == 0 ? 0.8f : 0.0f); }
        }
        if (c == 5 && open (MdBass)) p.set (layerP (2, LOct), -1);
    }

    // Keep a roll from landing silent.
    void balance()
    {
        float sum = 0; for (int c = 0; c < kColumns; ++c) { const float lv = c < kLayers ? p.p[(size_t) layerP (c, LLevel)] : p.p[(size_t) pGrainLevel]; for (int t = 0; t < 4; ++t) sum += lv * p.p[(size_t) mixP (t, c, 0)]; }
        if (sum < ((int) p.get (pCharacter) == 5 ? 0.3f : 0.5f) && open (MdStack)) for (int t = 0; t < kTones; ++t) { p.set (mixP (t, 0, 0), 0.6f); p.set (mixP (t, 4, 0), 0.55f); }
    }
};
} // namespace prism
