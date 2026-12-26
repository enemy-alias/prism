// Offline tests of the sound engine. No JUCE needed.
#include "../Source/dsp/Engine.h"
#include "../Source/Dice.h"
#include "../Source/Presets.h"
#include <chrono>
#include <cstdio>
#include <map>
using namespace prism;

static std::map<int, std::shared_ptr<SampleData>> fac;
static bool trimmed = false;
static void load (Engine& e, const Patch& p)
{
    std::array<const SampleData*, 7> sm {};
    for (int i = 0; i < 7; ++i) { const int f = p.samples[(size_t) i].factory; if (f >= 0) { if (! fac[f]) fac[f] = renderFactorySample (f); sm[(size_t) i] = fac[f].get(); } }
    Patch q = p; if (trimmed) q.trim = measureTrim (p, sm);
    loadPatch (e, q, sm);
    e.snapParams();
}
static void wav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr = 48000)
{
    FILE* f = fopen (path.c_str(), "wb"); const uint32_t n = (uint32_t) L.size() * 4, r = n + 36, br = (uint32_t) sr * 4, sz = 16, s = (uint32_t) sr; const uint16_t pcm = 1, ch = 2, ba = 4, bits = 16;
    fwrite ("RIFF", 1, 4, f); fwrite (&r, 4, 1, f); fwrite ("WAVEfmt ", 1, 8, f); fwrite (&sz, 4, 1, f); fwrite (&pcm, 2, 1, f); fwrite (&ch, 2, 1, f); fwrite (&s, 4, 1, f); fwrite (&br, 4, 1, f); fwrite (&ba, 2, 1, f); fwrite (&bits, 2, 1, f); fwrite ("data", 1, 4, f); fwrite (&n, 4, 1, f);
    for (size_t i = 0; i < L.size(); ++i) { int16_t v[2] = { (int16_t) (clampf (L[i], -1, 1) * 32767), (int16_t) (clampf (R[i], -1, 1) * 32767) }; fwrite (v, 2, 2, f); } fclose (f);
}
struct Stat { float rms, peak; bool bad; };
static Stat stat (const std::vector<float>& L, const std::vector<float>& R) { double e = 0; float pk = 0; bool bad = false; for (size_t i = 0; i < L.size(); ++i) { e += L[i] * L[i] + R[i] * R[i]; pk = std::max (pk, std::max (std::fabs (L[i]), std::fabs (R[i]))); bad |= ! finiteBits (L[i]) || ! finiteBits (R[i]); } return { gainToDb ((float) std::sqrt (e / (2.0 * (double) L.size()))), pk, bad }; }

// Plays the patch's progression: one key per chord.
static void play (Engine& e, const Patch& p, std::vector<float>& L, std::vector<float>& R, int chords, float secs, float tail, float sr = 48000)
{
    const int n = (int) (secs * sr), t = (int) (tail * sr); L.assign ((size_t) (n * chords + t), 0); R = L; int o = 0;
    for (int c = 0; c < chords; ++c) { int k = 48 + p.progKey[(size_t) (c % kProg)]; if (k > 55) k -= 12; if (p.get (pChordOn) < 0.5f) k += 24; e.noteOn (k, 0.8f); const int g = (int) (n * 0.9f); e.render (&L[(size_t) o], &R[(size_t) o], g); e.noteOff (k); e.render (&L[(size_t) (o + g)], &R[(size_t) (o + g)], n - g); o += n; }
    e.render (&L[(size_t) o], &R[(size_t) o], t);
}

int main (int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "check", out = argc > 2 ? argv[2] : "/tmp"; int fails = 0;
    auto check = [&] (bool ok, const std::string& what) { if (! ok) { ++fails; printf ("FAIL %s\n", what.c_str()); } };
    if (mode == "--calibrate")
    {
        // K-weighted-ish loudness over the first 0.7 s of C4 (C2 for bass), target -14 dB RMS
        printf ("#pragma once\n// Level trim for every built-in sound, measured by tests/engine_test.cpp --calibrate\nnamespace prism { inline float calibration[5][17] = {\n");
        for (int l = 0; l < kLayers; ++l) { printf ("    { "); for (int s = 0; s < kSample; ++s) { calibration[l][s] = 1; double e = 0; const float notes[3] = { l == 2 ? 36.f : 55.f, l == 2 ? 40.f : 64.f, l == 2 ? 45.f : 72.f };
            for (float nt : notes) { auto v = std::make_unique<LayerVoice>(); LayerSettings ls { s, 0.6f, 0.4f, 0.4f, 1.2f }; const float f = midiToHz (nt); v->start (l, ls, 0.8f, f, 48000, 3, nullptr); Svf shelf; shelf.set (1700, 0.7f, 48000); Svf hp; hp.set (l == 2 ? 30 : 60, 0.7f, 48000); double q = 0; const int N = 33600; for (int o = 0; o < N; o += 32) { float a[32], b[32]; v->render (a, b, 32, f, f, ls, 48000); const float env = (l == 1 || l == 4) ? std::exp (-(float) o / 48000 * 3.0f) : 1; for (int i = 0; i < 32; ++i) { float x = 0.5f * (a[i] + b[i]) * env; x = hp.hp (x); x += 0.58f * shelf.hp (x); q += x * x; } } e += std::log (q / N + 1e-12); }
            printf ("%.4ff, ", std::min (12.0, (l == 1 || l == 4 ? 0.15 : 0.20) / std::sqrt (std::exp (e / 3)))); } printf ("1.0f },\n"); }
        printf ("}; }\n"); return 0;
    }
    std::vector<float> L, R;
    if (mode == "--solo")          // every sound and material alone, for listening and measurement
    {
        for (int l = 0; l < kLayers; ++l) for (int s = 0; s < kSample; ++s) { Engine e; e.prepare (48000); Patch p = initPatch(); for (int t = 0; t < kTones; ++t) for (int c = 0; c < kColumns; ++c) p.set (mixP (t, c, 0), c == l && t == 0 ? 1.0f : 0); p.set (pChordOn, 0); p.set (pMatLevel, 0); p.set (layerP (l, LSound), (float) s); p.set (layerP (l, LOct), 0); p.set (pHuman, 0); for (int f : { pShOn, pOtOn, pSdOn }) p.set (f, 0); load (e, p); const int k = l == 2 ? 45 : 69; L.assign (96000, 0); R = L; e.noteOn (k, 0.8f); e.render (L.data(), R.data(), 72000); e.noteOff (k); e.render (&L[72000], &R[72000], 24000); wav (out + "/s_" + std::to_string (l) + "_" + std::to_string (s) + ".wav", L, R); }
        for (int m = 0; m < kMatters; ++m) { Engine e; e.prepare (48000); Patch p = initPatch(); for (int t = 0; t < kTones; ++t) for (int c = 0; c < kColumns; ++c) p.set (mixP (t, c, 0), 0); p.set (pChordOn, 0); p.set (pHuman, 0); p.set (pMatLevel, 1); for (int c = 0; c < 4; ++c) p.set (pMat0 + c, (float) m); for (int f : { pShOn, pOtOn, pSdOn }) p.set (f, 0); load (e, p); L.assign (96000, 0); R = L; e.noteOn (69, 0.8f); e.render (L.data(), R.data(), 96000); wav (out + "/m_" + std::to_string (m) + ".wav", L, R); }
        for (int g = 0; g < kFactorySamples; ++g) { Engine e; e.prepare (48000); Patch p = initPatch(); for (int t = 0; t < kTones; ++t) for (int c = 0; c < kColumns; ++c) p.set (mixP (t, c, 0), c == 5 && t == 0 ? 1.0f : 0); p.samples[0].factory = g; p.set (pGrainMorph, 0); p.set (pGrainOctave, 0); p.set (pChordOn, 0); p.set (pMatLevel, 0); p.set (pHuman, 0); for (int f : { pShOn, pOtOn, pSdOn }) p.set (f, 0); load (e, p); L.assign (96000, 0); R = L; e.noteOn (69, 0.8f); e.render (L.data(), R.data(), 72000); e.noteOff (69); e.render (&L[72000], &R[72000], 24000); wav (out + "/g_" + std::to_string (g) + ".wav", L, R); }
        return 0;
    }
    trimmed = true;
    if (mode == "--presets") { for (auto& p : factoryPresets()) { Engine e; e.prepare (48000); load (e, p); const auto t0 = std::chrono::steady_clock::now(); play (e, p, L, R, 4, 1.8f, 2.0f); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / ((double) L.size() / 48000); const auto s = stat (L, R); printf ("%-20s rms %6.1f  peak %.2f  cpu %4.1f%%\n", p.name.c_str(), s.rms, s.peak, cpu * 100); wav (out + "/p_" + p.name + ".wav", L, R); } return 0; }

    // ---- automatic checks ----
    const auto presets = factoryPresets();
    for (float sr : { 44100.f, 48000.f, 96000.f }) for (auto& p : presets) { Engine e; e.prepare (sr); load (e, p); play (e, p, L, R, 2, 0.8f, 0.6f, sr); const auto s = stat (L, R); check (! s.bad && s.peak < 1.0f && s.rms > -34 && s.rms < -9, p.name + " at " + std::to_string ((int) sr) + " rms " + std::to_string (s.rms) + " peak " + std::to_string (s.peak)); }

    const int rolls = argc > 3 ? atoi (argv[3]) : 300; float lo = 0, hi = -99; double worst = 0; std::vector<float> all; std::array<bool, kModules> none {};
    for (int i = 0; i < rolls; ++i)
    {
        Patch p = presets[(size_t) i % presets.size()]; const float d = (float) (i % 11) / 10.0f; for (int k = 0; k < 3; ++k) Dice::roll (p, d, (uint32_t) (i * 31 + k + 1), none);
        Engine e; e.prepare (48000); load (e, p); const auto t0 = std::chrono::steady_clock::now(); play (e, p, L, R, 3, 0.7f, 0.3f); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / ((double) L.size() / 48000); worst = std::max (worst, cpu);
        const auto s = stat (L, R); lo = std::min (lo, s.rms); hi = std::max (hi, s.rms); all.push_back (s.rms); check (! s.bad && s.peak < 1.0f && s.rms > -36 && s.rms < -9, "roll " + std::to_string (i) + " deviance " + std::to_string (d) + " rms " + std::to_string (s.rms) + " peak " + std::to_string (s.peak));
    }
    std::sort (all.begin(), all.end()); printf ("%d rolls: rms %.1f to %.1f, median %.1f, 5%% %.1f, 95%% %.1f, worst cpu %.0f%%\n", rolls, lo, hi, all[all.size() / 2], all[all.size() / 20], all[all.size() * 19 / 20], worst * 100);

    // Deviance grows the distance travelled; locks hold every value
    float last = -1; for (float d : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f }) { float dist = 0; for (uint32_t s = 1; s <= 40; ++s) { Patch p = presets[0]; Dice::roll (p, d, s, none); for (int i = 0; i < kParams; ++i) dist += std::fabs (p.p[(size_t) i] - presets[0].p[(size_t) i]) / (40.0f * kParams); } printf ("deviance %.2f mean travel %.3f\n", d, dist); check (dist > last, "deviance is monotonic"); last = dist; }
    for (int m = 0; m < kModules; ++m) { std::array<bool, kModules> lk {}; lk[(size_t) m] = true; for (uint32_t s = 1; s < 30; ++s) { Patch p = presets[0]; Dice::roll (p, 1, s, lk); for (int i = 0; i < kParams; ++i) if (params()[(size_t) i].module == m) check (p.p[(size_t) i] == presets[0].p[(size_t) i], std::string ("lock ") + moduleNames[m]); if (m == MdChords) check (p.chords == presets[0].chords && p.progKey == presets[0].progKey, "chord lock"); } }

    // Notes mode: one voice per key, every preset audible, Bass only under the lowest key
    for (auto p : presets) { p.set (pChordOn, 0); p.set (pArOn, 0); Engine e; e.prepare (48000); load (e, p); L.assign (24000, 0); R = L; e.noteOn (60, 0.8f); e.render (L.data(), R.data(), 24000); const auto s = stat (L, R); check (e.activeVoices == 1, p.name + " one note, one voice"); check (! s.bad && s.rms > -48 && s.peak < 1, p.name + " single note rms " + std::to_string (s.rms)); printf ("  %-20s single note %.1f dB\n", p.name.c_str(), s.rms); e.noteOn (64, 0.8f); e.noteOn (67, 0.8f); e.noteOn (72, 0.8f); L.assign (24000, 0); R = L; e.render (L.data(), R.data(), 24000); check (e.activeVoices <= 4 && (e.activeVoices == 4 || p.category == "Bass") && stat (L, R).peak < 1, p.name + " four keys, four voices"); }
    { Patch p = presets[0]; p.set (pChordOn, 0); for (int c = 0; c < kColumns; ++c) for (int t = 0; t < kTones; ++t) p.set (mixP (t, c, 0), c == 2 ? 0.8f : 0); p.set (pMatLevel, 0); for (int f : { pShOn, pOtOn, pSdOn, pStOn, pChOn }) p.set (f, 0); auto level = [&] (std::initializer_list<int> keys) { Engine e; e.prepare (48000); load (e, p); for (int k : keys) e.noteOn (k, 0.8f); L.assign (24000, 0); R = L; e.render (L.data(), R.data(), 24000); return stat (L, R).rms; }; const float one = level ({ 48 }), up = level ({ 48, 60, 67 }), down = level ({ 67, 60, 48 }); check (std::fabs (one - up) < 1.0f && std::fabs (one - down) < 1.5f, "bass follows the lowest key " + std::to_string (one) + " " + std::to_string (up) + " " + std::to_string (down)); }

    // 1.1: arpeggiator, voice modes, hold, tuning, filter, MPE
    { Patch p = presets[2]; p.set (pArOn, 1); p.set (pArRate, 11); p.set (pArMode, 0); p.set (pHuman, 0); Engine e; e.prepare (48000); load (e, p); std::vector<int> got; ToneEvent t; while (e.toneEvents.pop (t)) {} e.noteOn (48, 0.8f); L.assign (48000, 0); R = L; e.render (L.data(), R.data(), 48000); while (e.toneEvents.pop (t)) if (t.on) got.push_back (t.note); check (got.size() >= 8 && got.size() <= 9, "arp plays sixteenths at 120: " + std::to_string (got.size())); check (got.size() > 4 && got[1] > got[0] && got[2] > got[1], "arp rises"); e.noteOff (48); for (int i = 0; i < 10; ++i) e.render (L.data(), R.data(), 48000); check (e.activeVoices == 0, "arp stops"); }
    for (int vm = 1; vm <= 2; ++vm) { Patch p = presets[1]; p.set (pChordOn, 0); p.set (pVoiceMode, (float) vm); Engine e; e.prepare (48000); load (e, p); L.assign (9600, 0); R = L; e.noteOn (60, 0.8f); e.render (L.data(), R.data(), 9600); e.noteOn (64, 0.8f); e.render (L.data(), R.data(), 9600); check (e.activeVoices == 1, "mono keeps one voice"); check (e.toneLevel[64] > 0 && e.toneLevel[60] == 0, "mono moves to the new key"); e.noteOff (64); e.render (L.data(), R.data(), 9600); check (e.toneLevel[60] > 0, "mono falls back"); e.noteOff (60); for (int i = 0; i < 30; ++i) e.render (L.data(), R.data(), 9600); check (e.activeVoices == 0, "mono ends"); }
    { Patch p = presets[1]; p.set (pHold, 1); Engine e; e.prepare (48000); load (e, p); L.assign (48000, 0); R = L; e.noteOn (48, 0.8f); e.noteOff (48); e.render (L.data(), R.data(), 48000); e.render (L.data(), R.data(), 48000); check (e.activeVoices > 0, "hold keeps the chord"); e.setTarget (pHold, 0); for (int i = 0; i < 6; ++i) e.render (L.data(), R.data(), 48000); check (e.activeVoices == 0, "hold off releases"); }
    // measured filter and equaliser curves match what the displays draw
    for (int type = 0; type < kFilters; ++type) for (float hz : { 300.f, 1200.f }) for (float at : { 150.f, 600.f, 2400.f }) { if (type == 6 || type == 7) continue; VoiceFilter f; f.clean = false; f.reset(); float w = 0, e0 = 0, e1 = 0; for (int o = 0; o < 48000; o += 32) { float a[32], b[32]; for (int i = 0; i < 32; ++i) { a[i] = b[i] = 0.05f * fsin (w); w += at / 48000; w -= std::floor (w); if (o > 24000) e0 += a[i] * a[i]; } f.process (a, b, 32, type, hz, hz, 0.3f, 0, 1, 48000); if (o > 24000) for (float x : a) e1 += x * x; } const float m = 10 * std::log10 (e1 / e0), d = VoiceFilter::responseDb (type, hz, 0.3f, at); check (std::fabs (m - d) < (type == 9 ? 4.0f : 1.5f) || (m < -28 && d < -28), std::string ("filter curve ") + filterNames[type] + " " + std::to_string (hz) + " at " + std::to_string (at) + " measured " + std::to_string (m) + " drawn " + std::to_string (d)); }
    for (int band = 0; band < 3; ++band) for (float db : { -9.f, 9.f }) for (float at : { 60.f, 400.f, 1400.f, 12000.f }) { Equaliser q; q.prepare (48000); const float hz[3] = { 200, 1400, 6000 }; float g[3] = { 0, 0, 0 }; g[band] = db; float w = 0, e0 = 0, e1 = 0; for (int o = 0; o < 48000; o += 32) { float a[32], b[32]; for (int i = 0; i < 32; ++i) { a[i] = b[i] = 0.05f * fsin (w); w += at / 48000; w -= std::floor (w); if (o > 24000) e0 += a[i] * a[i]; } q.process (a, b, 32, hz, g); if (o > 24000) for (float x : a) e1 += x * x; } const float m = 10 * std::log10 (e1 / e0), d = Equaliser::responseDb (band, hz[band], db, at); check (std::fabs (m - d) < 1.2f, "eq curve " + std::to_string (band) + " " + std::to_string (db) + " at " + std::to_string (at) + " measured " + std::to_string (m) + " drawn " + std::to_string (d)); }
    // frozen reverb holds its level
    { Patch p = presets[0]; p.set (pShMix, 0.8f); Engine e; e.prepare (48000); load (e, p); L.assign (48000, 0); R = L; e.noteOn (48, 0.9f); e.render (L.data(), R.data(), 48000); e.setTarget (pShFreeze, 1); e.render (L.data(), R.data(), 9600); e.noteOff (48); for (int i = 0; i < 6; ++i) e.render (L.data(), R.data(), 48000); const float a = stat (L, R).rms; for (int i = 0; i < 10; ++i) e.render (L.data(), R.data(), 48000); const float b = stat (L, R).rms; check (a > -50 && std::fabs (a - b) < 6, "freeze holds " + std::to_string (a) + " " + std::to_string (b)); }
    // every character gives a usable sound
    for (int c = 1; c < kCharacters; ++c) for (uint32_t s = 1; s < 8; ++s) { Patch p = presets[0]; p.set (pCharacter, (float) c); Dice::roll (p, 0.5f, s * 7, none); Engine e; e.prepare (48000); load (e, p); play (e, p, L, R, 2, 0.9f, 0.3f); const auto q = stat (L, R); check (! q.bad && q.rms > -38 && q.peak < 1, std::string ("character ") + characterNames[c] + " " + std::to_string (q.rms)); }

    // hosts set parameters to any value: fuzz the full range, with odd block sizes and sample rates
    { Rng r (99); trimmed = false; for (int i = 0; i < 160; ++i) { Patch p = presets[(size_t) i % presets.size()]; for (float& v : p.p) v = r.chance (0.15f) ? (r.chance (0.5f) ? 0.0f : 1.0f) : r.uni(); for (auto& q : p.routes) q = { r.range (kSources), r.range (kParams), r.bi(), r.range (kSources) }; const float rates[4] = { 22050, 44100, 88200, 192000 }; Engine e; e.prepare (rates[i % 4]); load (e, p); bool bad = false; float pk = 0; for (int b = 0; b < 60; ++b) { const int n = 1 + r.range (900); L.assign ((size_t) n, 0); R = L; if (r.chance (0.4f)) e.noteOn (r.range (128), r.uni()); if (r.chance (0.3f)) e.noteOff (r.range (128)); if (r.chance (0.1f)) e.pitchBend (r.bi()); if (r.chance (0.2f)) { e.channelBend (0, r.bi()); e.channelPressure (0, r.uni()); e.channelSlide (0, r.uni()); e.polyPressure (r.range (128), r.uni()); } if (r.chance (0.3f)) e.setTarget (r.range (kParams), r.uni()); e.render (L.data(), R.data(), n); const auto s = stat (L, R); bad |= s.bad; pk = std::max (pk, s.peak); } check (! bad && pk < 1.0f, "fuzz " + std::to_string (i) + " peak " + std::to_string (pk)); } printf ("fuzz done\n"); }

    // stuck notes, held notes across a panic, polyphony overflow
    { Engine e; e.prepare (48000); Patch p = presets[4]; load (e, p); L.assign (48000, 0); R = L; for (int k = 36; k < 60; ++k) e.noteOn (k, 1); e.render (L.data(), R.data(), 4800); check (e.activeVoices <= kVoices, "voices"); for (int k = 36; k < 60; ++k) e.noteOff (k); for (int i = 0; i < 40; ++i) e.render (L.data(), R.data(), 48000); check (e.activeVoices == 0, "voices end: " + std::to_string (e.activeVoices.load())); check (stat (L, R).rms < -70, "tail falls to silence " + std::to_string (stat (L, R).rms)); }

    // pitch detection on synthetic material
    { Rng r (4); int ok = 0, tot = 0; float worstC = 0; for (float nt = 36; nt <= 88; nt += 3.37f) for (int kind = 0; kind < 3; ++kind) { std::vector<float> x (72000); const float f = midiToHz (nt); double ph = 0; for (size_t i = 0; i < x.size(); ++i) { ph += f * (kind == 2 ? 1 + 0.004 * std::sin (i * 0.00075) : 1) / 48000; const float t = (float) (ph - std::floor (ph)); float v = kind == 0 ? fsin (t) : 0; if (kind) for (int h = 1; h < 9; ++h) v += fsin (std::fmod (t * h, 1.0f)) / (float) (kind == 1 ? h : (h == 1 ? 4 : h)); x[i] = v * std::exp (-(float) i / 40000) + 0.01f * r.bi(); } const auto q = detectPitch (x.data(), (int) x.size(), 48000); const float c = std::fabs (hzToMidi (q.hz) - nt) * 100; ++tot; if (c < 12) ++ok; else printf ("  pitch miss: note %.2f kind %d got %.2f conf %.2f\n", nt, kind, hzToMidi (q.hz), q.confidence); if (c < 12) worstC = std::max (worstC, c); } printf ("pitch detection %d of %d, worst error %.1f cents\n", ok, tot, worstC); check (ok >= tot - 1, "pitch detection"); }
    printf (fails ? "%d FAILED\n" : "all checks passed\n", fails); return fails ? 1 : 0;
}
