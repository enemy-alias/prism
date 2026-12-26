#include "Engine.h"

namespace prism
{
namespace
{
struct MacroMap { int macro, dst; float amt; };
// What each macro adds to other parameters at 100%.
const MacroMap macroMap[] = {
    { pShimmer, pShShimmer, 0.55f }, { pShimmer, pShMix, 0.16f }, { pShimmer, pGrainOctave, 0.65f }, { pShimmer, pMatZ, 0.30f }, { pShimmer, pGrainDensity, 0.12f },
    { pSugar, pStDrive, 0.30f }, { pSugar, pOtDepth, 0.45f }, { pSugar, layerP (0, LColour), 0.22f }, { pSugar, layerP (3, LShape), 0.22f }, { pSugar, layerP (3, LColour), 0.25f }, { pSugar, pChMix, 0.35f }, { pSugar, pOtHigh, 0.12f },
    { pGlass, pMatLevel, 0.35f }, { pGlass, pMatStrike, 0.40f }, { pGlass, pMatFeed, 0.35f }, { pGlass, pMatDecay, 0.16f }, { pGlass, layerP (4, LLevel), 0.20f }, { pGlass, layerP (4, LColour), 0.25f },
    { pSpace, pShMix, 0.38f }, { pSpace, pShSize, 0.30f }, { pSpace, pShDecay, 0.28f }, { pSpace, pSdMix, 0.28f }, { pSpace, pSdFeedback, 0.22f }, { pSpace, pGrainWidth, 0.20f } };
}

Engine::Engine()
{
    for (int i = 0; i < kVoices; ++i) voices.push_back (std::make_unique<Voice>());
    const auto& d = params();
    for (int i = 0; i < kParams; ++i) { stepped[i] = d[(size_t) i].curve == Curve::Step; target[i] = smooth[i] = base[i] = d[(size_t) i].norm (d[(size_t) i].def); real[i] = d[(size_t) i].def; shown[i] = target[i]; }
    for (auto& t : toneLevel) t = 0; for (auto& k : heldKeys) k = 0; prevChord.fill (kNoTone); matterTable();
}

void Engine::prepare (double rate)
{
    sr = (float) rate; reverb.prepare (sr); multi.prepare (sr); spectral.prepare (sr); sat.prepare (sr); chorus.prepare (sr); limiter.prepare (sr);
    dcL.setHz (12, sr); dcR.setHz (12, sr); dcl = std::exp (-1.0f / (0.0025f * sr)); reset();
}
void Engine::reset()
{
    allNotesOff (true); reverb.reset(); multi.reset(); spectral.reset(); sat.reset(); chorus.reset(); declickL = declickR = 0; dcL.z = dcR.z = 0; prevChord.fill (kNoTone);
    for (auto& f : lastFreq) f = 0; snapParams();
}
void Engine::snapParams() { for (int i = 0; i < kParams; ++i) smooth[i] = target[i]; for (int i = 0; i < kFx; ++i) { static const int on[kFx] = { pShOn, pOtOn, pSdOn, pStOn, pChOn }; fxOn[i] = target[on[i]] > 0.5f ? 1.0f : 0.0f; } }

void Engine::allNotesOff (bool hard)
{
    for (auto& k : keyDown) k = false; for (auto& k : keyHeldByPedal) k = false; for (auto& k : heldKeys) k = 0; pedal = false;
    for (auto& v : voices)
    {
        if (v->on && v->gate) toneEvents.push ({ v->note, 0, false, beatNow(), v->key });
        v->gate = false; if (hard) { if (v->on) { declickL += v->lastL; declickR += v->lastR; } v->on = false; } else { for (auto& e : v->env) e.off(); v->genv.off(); for (auto& e : v->menv) e.off(); }
    }
}

void Engine::startVoice (int key, int tone, int note, float vel, int delay, bool single, bool lowest)
{
    Voice* best = nullptr; float bs = 1.0e9f;
    for (auto& v : voices)
    {
        if (! v->on) { best = v.get(); break; }
        const float score = v->level * (v->gate ? 6.0f : 1.0f) + (v->gate ? 0.5f : 0.0f) - (float) (ageCounter - v->age) * 1.0e-4f; if (score < bs) { bs = score; best = v.get(); }
    }
    Voice& v = *best;
    if (v.on) { declickL += v.lastL; declickR += v.lastR; if (v.gate) toneEvents.push ({ v.note, 0, false, beatNow(), v.key }); }
    v.on = v.gate = true; v.started = false; v.sustained = false; v.single = single; v.lowest = lowest; v.key = key; v.tone = tone; v.note = note; v.vel = vel; v.delay = delay; v.age = ++ageCounter; v.seed = rng.next(); v.rnd = rng.bi(); v.level = 1; v.lastL = v.lastR = 0;
    const float h = smooth[pHuman]; v.cents = rng.bi() * 5.0f * h; v.goal = midiToHz ((float) note);
    v.freq = (real[pGlide] > 1.0f && lastFreq[tone] > 0) ? lastFreq[tone] : v.goal; lastFreq[tone] = v.goal;
    for (int l = 0; l < kLayers; ++l) { v.layOn[l] = false; v.env[l].kill(); v.lg[l] = v.rg[l] = 0; }
    v.genv.kill(); v.grainOn = false; v.ggl = v.ggr = 0; v.mat.reset(); v.struck = false; v.matVersion = 0; v.matF = 0; v.mlvl = 0; v.grain.killAll();
    for (auto& e : v.menv) { e.kill(); }
    for (int i = 0; i < 3; ++i) { v.lfoPh[i] = 0; v.lfoN[i] = 0; }
}

void Engine::noteOn (int key, float vel)
{
    if (key < 0 || key > 127) return;
    if (keyDown[key] || keyHeldByPedal[key]) releaseKey (key);
    keyDown[key] = true; keyHeldByPedal[key] = false; heldKeys[key] = 1;
    Tones notes; notes.fill (kNoTone);
    if (target[pChordOn] > 0.5f)
    {
        Tones m; for (int t = 0; t < kTones; ++t) m[(size_t) t] = shared.chords[key % 12][t].load (std::memory_order_relaxed);
        notes = voiceChord (key, m, (int) pval (target, pInversion), (int) pval (target, pSpread), target[pLeading] > 0.5f, prevChord); prevChord = notes;
    }
    const bool single = target[pChordOn] <= 0.5f; bool lowest = true;
    if (single)
    {
        // Notes mode: one key, one note. Only the lowest held key keeps the Bass layer, so chords played by hand stay clear.
        notes[0] = key; for (int k = 0; k < key; ++k) if (heldKeys[k].load (std::memory_order_relaxed) != 0) { lowest = false; break; }
        if (lowest) for (auto& v : voices) if (v->on && v->gate && v->single && v->key > key) { v->lowest = false; v->env[2].off(); }
    }
    int cnt = 0; for (int x : notes) cnt += x != kNoTone;
    const float strum = pval (target, pStrum) * 0.001f * sr, h = target[pHuman]; const int dir = (int) pval (target, pStrumDir);
    for (int i = 0; i < cnt; ++i)
    {
        const float place = cnt < 2 ? 0.0f : dir == 0 ? (float) i / (float) (cnt - 1) : dir == 1 ? 1.0f - (float) i / (float) (cnt - 1) : rng.uni();
        startVoice (key, i, notes[(size_t) i], clampf (vel * (1 + 0.22f * h * rng.bi()), 0.02f, 1.0f), (int) (place * strum + rng.uni() * h * (single ? 0.0f : 0.014f) * sr), single, lowest);
    }
}
void Engine::releaseKey (int key)
{
    for (auto& v : voices) if (v->on && v->gate && v->key == key)
    {
        v->gate = false; if (v->started) { for (auto& e : v->env) e.off(); v->genv.off(); for (auto& e : v->menv) e.off(); toneEvents.push ({ v->note, 0, false, beatNow(), key }); }
    }
    keyHeldByPedal[key] = false; heldKeys[key] = 0;
}
void Engine::noteOff (int key) { if (key < 0 || key > 127) return; keyDown[key] = false; if (pedal) keyHeldByPedal[key] = true; else releaseKey (key); }
void Engine::sustain (bool d) { pedal = d; if (! d) for (int k = 0; k < 128; ++k) if (keyHeldByPedal[k] && ! keyDown[k]) releaseKey (k); }

float Engine::lfoValue (int i, double phd, int cyc, uint32_t seed) const
{
    const float ph = (float) (phd - std::floor (phd));
    auto hash = [&] (int c) { uint32_t h = (uint32_t) c * 374761393u + seed * 668265263u + (uint32_t) i * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return (float) ((h ^ (h >> 16)) & 0xffffff) / 8388607.5f - 1.0f; };
    switch ((int) (pval (smooth, pLfo0 + i * 4 + 1)))
    {
        case 0: return fsin (ph);
        case 1: return 1 - 4 * std::fabs ((ph < 0.75f ? ph + 0.25f : ph - 0.75f) - 0.5f);
        case 2: return 1 - 2 * ph;
        case 3: return ph < 0.5f ? 1.0f : -1.0f;
        case 4: return hash (cyc);
        default: { const float t = ph * ph * (3 - 2 * ph); return lerp (hash (cyc), hash (cyc + 1), t); }
    }
}

void Engine::sources (const Voice* v, float* s) const
{
    s[SNone] = 0;
    for (int i = 0; i < 3; ++i)
    {
        const bool re = smooth[pLfo0 + i * 4 + 3] > 0.5f && v != nullptr;
        s[SLfo1 + i] = re ? lfoValue (i, v->lfoPh[i], v->lfoN[i], v->seed) : lfoValue (i, lfoPhase[i], lfoCycle[i], 1);
    }
    s[SEnv1] = v ? v->menv[0].v : gEnv[0]; s[SEnv2] = v ? v->menv[1].v : gEnv[1]; s[SSeq1] = seqVal[0]; s[SSeq2] = seqVal[1];
    s[SVelocity] = v ? v->vel : gVel; s[SKey] = v ? clampf ((float) (v->note - 60) / 36.0f, -1, 1) : gKey; s[SWheel] = mw; s[SPressure] = at; s[SRandom] = v ? v->rnd : gRnd;
    s[SShimmer] = smooth[pShimmer]; s[SSugar] = smooth[pSugar]; s[SGlass] = smooth[pGlass]; s[SSpace] = smooth[pSpace];
}

void Engine::render (float* L, float* R, int n)
{
    int o = 0;
    while (o < n)
    {
        const int c = std::min (kTick, n - o); renderTick (L + o, R + o, c); o += c;
        const double beats = tr.bpm / 60.0 * c / sr; freeBeat += beats; if (tr.playing) tr.ppq += beats;
    }
}

void Engine::renderTick (float* L, float* R, int n)
{
    const float dt = (float) n / sr, k = 1 - std::exp (-dt / 0.012f); const auto& defs = params();
    for (int i = 0; i < kParams; ++i) { if (stepped[i]) smooth[i] = target[i]; else { const float d = target[i] - smooth[i]; smooth[i] = std::fabs (d) < 1.0e-5f ? target[i] : smooth[i] + d * k; } }
    for (int i = 0; i < 2 + kLayers; ++i) { const auto* s = shared.samples[i].load (std::memory_order_acquire); if (s != smp[i]) { smp[i] = s; for (auto& v : voices) { v->grain.killAll(); if (i >= 2) v->lay[i - 2].smp = s; } } }
    tick.fetch_add (1, std::memory_order_release);

    // tempo-locked or free LFOs, and step sequences
    for (int i = 0; i < 3; ++i)
    {
        const int b = pLfo0 + i * 4; const bool sync = smooth[b + 2] > 0.5f;
        if (sync)
        {
            const double div = divBeats[divIndex (smooth[b])], ph = (tr.playing ? tr.ppq : freeBeat) / div; lfoPhase[i] = ph - std::floor (ph); lfoCycle[i] = (int) std::floor (ph); lfoDt[i] = (float) (tr.bpm / 60.0 / div) * dt;
        }
        else { lfoDt[i] = lfoHz (smooth[b]) * dt; lfoPhase[i] += lfoDt[i]; if (lfoPhase[i] >= 1) { lfoPhase[i] -= 1; ++lfoCycle[i]; } }
    }
    for (int i = 0; i < 2; ++i)
    {
        const int b = pSeq0 + i * 3, steps = (int) pval (smooth, b); const double x = (tr.playing ? tr.ppq : freeBeat) / divBeats[(int) pval (smooth, b + 1)]; const int st = (int) (((int64_t) std::floor (x) % steps + steps) % steps);
        const float want = shared.seq[i][st].load (std::memory_order_relaxed), g = smooth[b + 2]; seqVal[i] += (want - seqVal[i]) * (1 - std::exp (-dt / (0.002f + 0.25f * g * g)));
    }
    // macros, then modulation of the shared values
    std::copy (smooth, smooth + kParams, base);
    for (const auto& m : macroMap) base[m.dst] = clampf (base[m.dst] + smooth[m.macro] * m.amt, 0, 1);
    nRoutes = 0; voiceRoutes = false;
    for (int i = 0; i < kRoutes; ++i)
    {
        const int s = shared.routeSrc[i].load (std::memory_order_relaxed), d = shared.routeDst[i].load (std::memory_order_relaxed); const float a = shared.routeAmt[i].load (std::memory_order_relaxed);
        if (s <= 0 || s >= kSources || d < 0 || d >= kParams || a == 0 || ! defs[(size_t) d].mod) continue; routes[nRoutes++] = { s, d, a }; if (d < pShOn) voiceRoutes = true;
    }
    float gs[kSources]; sources (nullptr, gs);
    float fxNorm[kParams - pShOn]; for (int i = pShOn; i < kParams; ++i) fxNorm[i - pShOn] = base[i];
    for (int i = 0; i < nRoutes; ++i) if (routes[i].dst >= pShOn) { float& x = fxNorm[routes[i].dst - pShOn]; x = clampf (x + routes[i].amt * gs[routes[i].src], 0, 1); }
    for (int i = 0; i < pShOn; ++i) real[i] = defs[(size_t) i].denorm (base[i]);
    for (int i = pShOn; i < kParams; ++i) real[i] = defs[(size_t) i].denorm (fxNorm[i - pShOn]);

    const float bk[10] = { base[pMatX], base[pMatY], base[pMatZ], base[pMat0], base[pMat1], base[pMat2], base[pMat3], base[pMatStretch], base[pMatDecay], base[pMatWidth] };
    float diff = 0; for (int i = 0; i < 10; ++i) diff = std::max (diff, std::fabs (bk[i] - blendKey[i]));
    if (diff > 2.0e-4f) { std::copy (bk, bk + 10, blendKey); const int c[4] = { (int) real[pMat0], (int) real[pMat1], (int) real[pMat2], (int) real[pMat3] }; blendMatter (c, real[pMatX], real[pMatY], real[pMatZ], real[pMatStretch], real[pMatDecay], blend); ++blendVersion; }

    for (int i = 0; i < n; ++i) L[i] = R[i] = 0;
    float tl[128] {}; int live = 0; const Voice* newest = nullptr;
    for (auto& vp : voices)
    {
        Voice& v = *vp; if (! v.on) continue;
        if (v.delay > 0) { v.delay -= n; if (v.delay > 0) { ++live; continue; } }
        renderVoice (v, L, R, n); if (v.on) { ++live; tl[v.note & 127] = std::max (tl[v.note & 127], v.level); if (newest == nullptr || v.age > newest->age) newest = &v; }
    }
    if (newest) { gEnv[0] = newest->menv[0].v; gEnv[1] = newest->menv[1].v; gVel = newest->vel; gKey = clampf ((float) (newest->note - 60) / 36.0f, -1, 1); gRnd = newest->rnd; }
    else { gEnv[0] *= 0.99f; gEnv[1] *= 0.99f; }
    for (int i = 0; i < 128; ++i) toneLevel[i].store (tl[i], std::memory_order_relaxed); activeVoices.store (live, std::memory_order_relaxed);
    grainClock += dt; if (grainClock > 0.1f) { grainRate.store ((float) grainCount / grainClock, std::memory_order_relaxed); grainClock = 0; grainCount = 0; }

    for (int i = 0; i < n; ++i) { L[i] += declickL; R[i] += declickR; declickL *= dcl; declickR *= dcl; L[i] = dcL.hp (L[i]); R[i] = dcR.hp (R[i]); if (! finiteBits (L[i])) L[i] = 0; if (! finiteBits (R[i])) R[i] = 0; }

    static const int onP[kFx] = { pShOn, pOtOn, pSdOn, pStOn, pChOn };
    for (int s = 0; s < kFx; ++s)
    {
        const int f = shared.fxOrder[s].load (std::memory_order_relaxed); if (f < 0 || f >= kFx) continue;
        const float want = smooth[onP[f]] > 0.5f ? 1.0f : 0.0f; fxOn[f] += (want - fxOn[f]) * std::min (1.0f, dt / 0.02f);
        if (want == 0 && fxOn[f] < 0.002f) { fxOn[f] = 0; if (fxLive[f]) { fxLive[f] = false; if (f == 0) reverb.reset(); if (f == 1) multi.reset(); if (f == 3) sat.reset(); if (f == 4) chorus.reset(); } continue; }
        fxLive[f] = true; float dl[kTick], dr[kTick]; std::copy (L, L + n, dl); std::copy (R, R + n, dr);
        switch (f)
        {
            case 0: { static const float iv[4] = { 7, 12, 19, 24 }; reverb.process (L, R, n, real[pShSize], real[pShDecay], real[pShShimmer], iv[(int) real[pShInterval]], real[pShTone], real[pShMix]); break; }
            case 1: multi.process (L, R, n, real[pOtDepth], real[pOtTime], real[pOtLow], real[pOtHigh], real[pOtGain]); break;
            case 2:
            {
                const float t = smooth[pSdSync] > 0.5f ? std::min (2.4f, (float) (divBeats[divIndex (real[pSdTime])] * 60.0 / tr.bpm)) : delaySeconds (real[pSdTime]);
                spectral.process (L, R, n, t, real[pSdFeedback] * 0.93f, real[pSdSpread], real[pSdSmear], real[pSdMix]); break;
            }
            case 3: sat.process (L, R, n, real[pStDrive], real[pStHarm], real[pStTone], real[pStMix]); break;
            default: chorus.process (L, R, n, real[pChRate], real[pChDepth], real[pChWidth], real[pChMix]); break;
        }
        if (fxOn[f] < 0.998f) for (int i = 0; i < n; ++i) { L[i] = lerp (dl[i], L[i], fxOn[f]); R[i] = lerp (dr[i], R[i], fxOn[f]); }
    }
    const float g1 = dbToGain (real[pLevel] + shared.trim.load (std::memory_order_relaxed)) * 1.8f; for (int i = 0; i < n; ++i) { levelS += (g1 - levelS) * 0.004f; L[i] *= levelS; R[i] *= levelS; }
    limiter.process (L, R, n);

    // values after modulation, for the interface
    if (newest == nullptr) for (int i = 0; i < pShOn; ++i) shown[i].store (base[i], std::memory_order_relaxed);
    for (int i = pShOn; i < kParams; ++i) shown[i].store (fxNorm[i - pShOn], std::memory_order_relaxed);
}

void Engine::renderVoice (Voice& v, float* L, float* R, int n)
{
    const float dt = (float) n / sr; const auto& defs = params();
    float local[pShOn]; const float* q = real; float s[kSources];
    const bool first = ! v.started;
    if (first)
    {
        v.started = true; toneEvents.push ({ v.note, v.vel, true, beatNow(), v.key });
        for (int i = 0; i < 2; ++i) v.menv[i].on(); if (! v.gate) toneEvents.push ({ v.note, 0, false, beatNow() + 0.05, v.key });
    }
    for (int i = 0; i < 2; ++i) { const int b = pEnv0 + i * 4; v.menv[i].set (real[b], real[b + 1], real[b + 2], real[b + 3], sr / (float) n); v.menv[i].next(); }
    for (int i = 0; i < 3; ++i) { v.lfoPh[i] += lfoDt[i]; if (v.lfoPh[i] >= 1) { v.lfoPh[i] -= 1; ++v.lfoN[i]; } }
    if (v.age == ageCounter) for (int i = 0; i < pShOn; ++i) shown[i].store (base[i], std::memory_order_relaxed);
    if (voiceRoutes)
    {
        sources (&v, s); std::copy (real, real + pShOn, local); float acc[kRoutes]; int dst[kRoutes], m = 0;
        for (int i = 0; i < nRoutes; ++i)
        {
            if (routes[i].dst >= pShOn) continue; int j = 0; while (j < m && dst[j] != routes[i].dst) ++j;
            if (j == m) { dst[m] = routes[i].dst; acc[m++] = base[routes[i].dst]; } acc[j] += routes[i].amt * s[routes[i].src];
        }
        for (int j = 0; j < m; ++j) { local[dst[j]] = defs[(size_t) dst[j]].denorm (acc[j]); if (v.age == ageCounter) shown[dst[j]].store (clampf (acc[j], 0, 1), std::memory_order_relaxed); }
        q = local;
    }
    // pitch
    if (std::fabs (v.freq - v.goal) > 0.01f) { const float gk = 1 - std::exp (-dt / std::max (0.001f, q[pGlide] * 0.001f * 0.3f)); v.freq *= std::exp2 (std::log2 (v.goal / v.freq) * gk); }
    const float f = v.freq * std::exp2 ((bend * real[pBend] + v.cents * 0.01f) / 12.0f);
    const float velGain = 0.28f + 0.72f * v.vel * std::sqrt (v.vel);

    // In Notes mode a column plays at its loudest chord-note level, centred, so every layer in the sound is heard.
    int row[kColumns]; for (int c = 0; c < kColumns; ++c) { row[c] = v.tone; if (v.single) for (int t = 0; t < kTones; ++t) if (q[mixP (t, c, 0)] > q[mixP (row[c], c, 0)]) row[c] = t; }
    alignas (16) float sumL[kTick] {}, sumR[kTick] {}; float a[kTick], b[kTick]; bool alive = false;
    for (int l = 0; l < kLayers; ++l)
    {
        const float lv = q[layerP (l, LLevel)], mx = v.single && l == 2 && ! v.lowest && ! v.layOn[2] ? 0.0f : q[mixP (row[l], l, 0)]; const float g = lv * lv * mx * mx * 2.2f * velGain * 0.35f;
        LayerSettings ls { (int) q[layerP (l, LSound)], q[layerP (l, LColour)], q[layerP (l, LShape)], q[layerP (l, LWidth)], q[layerP (l, LDecay)] };
        const float fl = f * std::exp2 (q[layerP (l, LOct)] + q[mixP (row[l], l, 1)] / 1200.0f);
        if (! v.layOn[l])
        {
            if (g < 1.0e-5f || (! v.gate && ! first)) continue;
            v.layOn[l] = true; v.lay[l].start (l, ls, v.vel, clampf (fl, 16, sr * 0.45f), sr, v.seed + (uint32_t) l * 7919u, smp[2 + l]); v.env[l].on();
        }
        auto& e = v.env[l]; if (! e.active()) { v.lg[l] = v.rg[l] = 0; continue; }
        e.set (q[layerP (l, LAttack)], q[layerP (l, LDecay)], q[layerP (l, LSustain)], q[layerP (l, LRelease)], sr); if (! v.gate && e.st != Adsr::Release && e.v > 0.02f) e.off();
        if (! v.gate && first && e.st == Adsr::Attack && e.ca < 0.02f) e.off();
        alive = true; ls.sound = v.lay[l].sound; v.lay[l].render (a, b, n, clampf (fl, 16, sr * 0.45f), clampf (fl, 16, sr * 0.45f), ls, sr);
        const float pan = v.single ? 0.0f : q[mixP (v.tone, l, 2)], gl = g * std::sqrt (0.5f * (1 - pan)) * 1.414f, gr = g * std::sqrt (0.5f * (1 + pan)) * 1.414f; const float il = (gl - v.lg[l]) / (float) n, ir = (gr - v.rg[l]) / (float) n;
        if (first) { v.lg[l] = gl; v.rg[l] = gr; }
        for (int i = 0; i < n; ++i) { const float ev = e.next(); if (! first) { v.lg[l] += il; v.rg[l] += ir; } sumL[i] += a[i] * ev * v.lg[l]; sumR[i] += b[i] * ev * v.rg[l]; }
    }
    // grains
    {
        const float lv = q[pGrainLevel], mx = q[mixP (row[5], 5, 0)], g = lv * lv * mx * mx * 2.2f * velGain * 0.35f * 1.25f;
        if (! v.grainOn && g > 1.0e-5f && (v.gate || first)) { v.grainOn = true; v.grain.start (v.seed ^ 0x5bd1e995u); v.genv.on(); }
        if (v.grainOn && v.genv.active())
        {
            v.genv.set (q[pGrainAttack], 0.5f, 1, q[pGrainRelease], sr); if (! v.gate && v.genv.st != Adsr::Release && v.genv.v > 0.02f) v.genv.off();
            const GrainSettings gs { q[pGrainMorph], q[pGrainPosA], q[pGrainPosB], q[pGrainScan], q[pGrainSize] * 0.001f, q[pGrainDensity], q[pGrainSpray], q[pGrainPitch], q[pGrainOctave], q[pGrainReverse], q[pGrainWidth], q[pGrainColour] };
            v.grain.render (a, b, n, f * std::exp2 (q[mixP (row[5], 5, 1)] / 1200.0f), gs, smp[0], smp[1], sr, [this] (const GrainEvent& e) { ++grainCount; grainEvents.push (e); });
            alive = true; const float pan = v.single ? 0.0f : q[mixP (v.tone, 5, 2)], gl = g * std::sqrt (0.5f * (1 - pan)) * 1.414f, gr = g * std::sqrt (0.5f * (1 + pan)) * 1.414f; const float il = (gl - v.ggl) / (float) n, ir = (gr - v.ggr) / (float) n;
            for (int i = 0; i < n; ++i) { const float ev = v.genv.next(); v.ggl += il; v.ggr += ir; sumL[i] += a[i] * ev * v.ggl; sumR[i] += b[i] * ev * v.ggr; }
        }
    }
    // resonator
    const float ml = q[pMatLevel]; const float mg = ml * ml * 1.15f;
    if (mg > 1.0e-5f || v.mlvl > 1.0e-5f)
    {
        const float damp = v.gate ? 1.0f : 0.45f; const MatterBlend* m = &blend; MatterBlend own; bool dirty = v.matVersion != blendVersion || std::fabs (f - v.matF) > f * 2.0e-5f || v.mat.fresh || (! v.gate && v.matVersion != 0 && v.struck && v.sustained == false);
        if (q == local && (q[pMatX] != real[pMatX] || q[pMatY] != real[pMatY] || q[pMatZ] != real[pMatZ] || q[pMatStretch] != real[pMatStretch] || q[pMatDecay] != real[pMatDecay] || q[pMatWidth] != real[pMatWidth]))
        { const int c[4] = { (int) q[pMat0], (int) q[pMat1], (int) q[pMat2], (int) q[pMat3] }; blendMatter (c, q[pMatX], q[pMatY], q[pMatZ], q[pMatStretch], q[pMatDecay], own); m = &own; dirty = true; }
        if (dirty) { v.mat.tune (*m, f, damp, q[pMatWidth], sr); v.matVersion = m == &own ? 0 : blendVersion; v.matF = f; if (! v.gate) v.sustained = true; }
        if (! v.struck) { v.struck = true; v.mat.strike (velGain * 0.20f, q[pMatStrike], m->noise, sr); }
        for (int i = 0; i < n; ++i) a[i] = 0.5f * (sumL[i] + sumR[i]);
        v.mat.render (a, q[pMatFeed] * q[pMatFeed] * 2.0f, mg, sumL, sumR, n, rng); v.mlvl = v.mat.energy * mg; if (v.mlvl > 2.0e-5f) alive = true;
    }
    float pk = 0; for (int i = 0; i < n; ++i) { L[i] += sumL[i]; R[i] += sumR[i]; pk = std::max (pk, std::fabs (sumL[i]) + std::fabs (sumR[i])); }
    v.lastL = sumL[n - 1]; v.lastR = sumR[n - 1]; v.level = std::max (pk, v.level * std::exp (-dt / 0.05f));
    if (! finiteBits (pk)) { v.on = false; v.lastL = v.lastR = 0; return; }
    if (! alive && v.level < 1.0e-4f) { if (v.gate && ! v.sustained) { /* key still held but silent: keep the slot free */ toneEvents.push ({ v.note, 0, false, beatNow(), v.key }); } v.on = false; }
}

float measureTrim (const Patch& src, const std::array<const SampleData*, 2 + kLayers>& samples)
{
    constexpr float rate = 32000; auto e = std::make_unique<Engine>(); Patch p = src; p.trim = 0; p.set (pLevel, 0); p.set (pStrum, 0); p.set (pHuman, 0); p.set (pChordOn, 1); e->prepare (rate); loadPatch (*e, p, samples); e->snapParams();
    const int win = (int) (0.2f * rate); std::vector<float> L ((size_t) win), R ((size_t) win); Svf hp, shelf; hp.set (90, 0.7f, rate); shelf.set (1700, 0.7f, rate); float loud = 0, peak = 0;
    int down = -1;
    for (int w = 0; w < 11; ++w)
    {
        if (w == 0 || w == 6) { if (down >= 0) e->noteOff (down); const int pc = std::max (0, p.progKey[w == 0 ? 0 : 1]); down = 48 + pc; if (pc > 7) down -= 12; e->noteOn (down, 0.8f); }
        e->render (L.data(), R.data(), win); float s = 0;
        for (int i = 0; i < win; ++i) { float x = hp.hp (0.5f * (L[(size_t) i] + R[(size_t) i])); x += 0.5f * shelf.hp (x); s += x * x; peak = std::max (peak, std::fabs (L[(size_t) i])); }
        loud = std::max (loud, s / (float) win);
    }
    return clampf (-19.0f - 10.0f * std::log10 (loud + 1.0e-9f), -15.0f, 24.0f);
}
} // namespace prism
