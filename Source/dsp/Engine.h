#pragma once
#include "Chords.h"
#include "Effects.h"
#include "Grains.h"

namespace prism
{
// Lock-free single-producer, single-consumer queue.
template <typename T, int N> struct Fifo
{
    std::array<T, N> d {}; std::atomic<uint32_t> w { 0 }, r { 0 };
    bool push (const T& x) { const auto a = w.load (std::memory_order_relaxed); if (a - r.load (std::memory_order_acquire) >= (uint32_t) N) return false; d[a % N] = x; w.store (a + 1, std::memory_order_release); return true; }
    bool pop (T& x) { const auto a = r.load (std::memory_order_relaxed); if (a == w.load (std::memory_order_acquire)) return false; x = d[a % N]; r.store (a + 1, std::memory_order_release); return true; }
};

struct ToneEvent { int note; float vel; bool on; double beat; int key; };

// Everything the audio thread needs that is not a host parameter.
struct SharedState
{
    std::atomic<int> chords[12][kTones]; std::atomic<int> routeSrc[kRoutes], routeDst[kRoutes], routeVia[kRoutes]; std::atomic<float> drawn[kLfos][kDrawn]; std::atomic<int> key { 0 }; std::atomic<float> routeAmt[kRoutes]; std::atomic<float> gate[kColumns];   // 0 for a muted layer
    std::atomic<float> seq[2][kSeqSteps]; std::atomic<int> fxOrder[kFx]; std::atomic<const SampleData*> samples[2 + kLayers]; std::atomic<float> trim { 0 };
    SharedState()
    {
        const auto m = buildChordMap (0, 0, 2);
        for (int p = 0; p < 12; ++p) for (int t = 0; t < kTones; ++t) chords[p][t] = m[(size_t) p][(size_t) t];
        for (int i = 0; i < kRoutes; ++i) { routeSrc[i] = 0; routeDst[i] = 0; routeVia[i] = 0; routeAmt[i] = 0; } for (auto& l : drawn) for (auto& v : l) v = 0;
        for (auto& s : seq) for (auto& v : s) v = 0; for (int i = 0; i < kFx; ++i) fxOrder[i] = i; for (auto& s : samples) s = nullptr; for (auto& g : gate) g = 1;
    }
};

struct Transport { double bpm = 120, ppq = 0; bool playing = false; };

class Engine
{
public:
    Engine();
    void prepare (double sampleRate);
    void reset();
    void setTarget (int param, float normalised) { target[param] = normalised; }
    void snapParams();
    void noteOn (int key, float velocity, int channel = 0);
    void noteOff (int key);
    void allNotesOff (bool hard);
    void sustain (bool down);
    void pitchBend (float x) { bend = x; }
    void wheel (float x) { mw = x; }
    void pressure (float x) { at = x; }
    void polyPressure (int key, float x) { keyPress[key & 127] = x; }
    // MPE: each channel carries its own bend, pressure, and slide
    void channelBend (int ch, float x) { chBend[ch & 15] = x; }
    void channelPressure (int ch, float x) { chPress[ch & 15] = x; }
    void channelSlide (int ch, float x) { chSlide[ch & 15] = x; }
    void setTransport (const Transport& t) { tr = t; }
    void render (float* L, float* R, int n);     // any length

    SharedState shared;
    // read by the interface
    std::atomic<float> shown[kParams];           // latest value of each parameter after macros and modulation
    std::atomic<float> toneLevel[128];           // sounding notes
    std::atomic<int> heldKeys[128];
    std::atomic<float> grainRate { 0 };          // grains started per second
    std::atomic<int> activeVoices { 0 };
    std::atomic<float> sourceValue[kSources];    // latest value of every modulation source
    std::atomic<float> lfoPos[kLfos];            // 0 to 1
    std::atomic<int> seqPos[2], arpPos { -1 };
    std::atomic<float> bandGain[3], limiterGain { 1 };
    std::atomic<int> glitchState { 0 };
    std::atomic<float> filterHz { 0 };
    std::atomic<float> layerLevel[kColumns];     // how loud each layer is now
    Fifo<GrainEvent, 256> grainEvents;
    Fifo<ToneEvent, 1024> toneEvents;
    std::atomic<uint32_t> tick { 0 };            // advances once per control tick, so loaded audio can be retired safely

private:
    struct Voice
    {
        bool on = false, gate = false, started = false, sustained = false, single = false, lowest = true; int channel = 0, autoOff = -1; VoiceFilter filt; float fcL = 0, fcR = 0; int key = 0, tone = 0, note = 0, delay = 0; float vel = 0, freq = 0, goal = 0, cents = 0, rnd = 0, level = 0, lastL = 0, lastR = 0;
        uint32_t age = 0, seed = 0; LayerVoice lay[kLayers]; Adsr env[kLayers]; bool layOn[kLayers] {}; float lg[kLayers] {}, rg[kLayers] {};
        GrainVoice grain; Adsr genv; bool grainOn = false; float ggl = 0, ggr = 0; MatterVoice mat; bool struck = false; uint32_t matVersion = 0; float matF = 0; Adsr menv[kEnvs]; float lfoPh[kLfos] {}; int lfoN[kLfos] {}; float age2 = 0;
        float mlvl = 0;
    };
    void renderTick (float* L, float* R, int n);
    void renderVoice (Voice& v, float* L, float* R, int n);
    Voice& startVoice (int key, int tone, int note, float vel, int delay, bool single, bool lowest);
    void releaseVoice (Voice& v);
    void arpTick (int n);
    float tuned (int note) const;
    void releaseKey (int key);
    float lfoValue (int i, double ph, int cyc, uint32_t seed) const;
    void sources (const Voice* v, float* s) const;
    double beatNow() const { return tr.playing ? tr.ppq : freeBeat; }
    float pval (const float* norm, int i) const { return params()[(size_t) i].denorm (norm[i]); }

    std::vector<std::unique_ptr<Voice>> voices;
    float target[kParams] {}, smooth[kParams] {}, base[kParams] {}, real[kParams] {}; bool stepped[kParams] {};
    struct R { int src, dst; float amt; int via; }; R routes[kRoutes] {}; int nRoutes = 0; bool voiceRoutes = false;
    float sr = 48000, bend = 0, mw = 0, at = 0, levelS = 0; bool pedal = false; bool keyDown[128] {}, keyHeldByPedal[128] {};
    Transport tr; double freeBeat = 0; double lfoPhase[kLfos] {}; int lfoCycle[kLfos] {}; float seqVal[2] {}, lfoDt[kLfos] {}; float gEnv[kEnvs] {}, gTone = 0, gSlide = 0, gVel = 0, gKey = 0, gRnd = 0;
    Tones prevChord; float lastFreq[kTones] {}; uint32_t ageCounter = 0; Rng rng { 77 };
    MatterBlend blend; uint32_t blendVersion = 1; float blendKey[10] {}; float declickL = 0, declickR = 0, dcl = 0.99f; int grainCount = 0; float grainClock = 0;
    float keyPress[128] {}, chBend[16] {}, chPress[16] {}, chSlide[16] {}; double cx = 0.1, cy = 0, cz = 20; float follow = 0, layPeak[kColumns] {};
    struct Held { bool on = false; Tones t; float vel = 0; int order = 0; } held[128]; int heldCount = 0, heldOrder = 0, arpStep = -1, arpIndex = 0; double arpOrigin = 0; bool latched[128] {}; std::vector<int> monoStack;
    Equaliser eq; Glitch glitch; Crusher crush; ShimmerReverb reverb; Multiband multi; SpectralDelay spectral; Saturator sat; Chorus chorus; Limiter limiter; float fxOn[kFx] {}; bool fxLive[kFx] {}; OnePole dcL, dcR; const SampleData* smp[2 + kLayers] {};
};

// Writes a complete patch into an engine. Samples are passed separately because the caller owns them.
inline void loadPatch (Engine& e, const Patch& p, const std::array<const SampleData*, 2 + kLayers>& samples)
{
    for (int i = 0; i < kParams; ++i) e.setTarget (i, p.p[(size_t) i]);
    for (int a = 0; a < 12; ++a) for (int t = 0; t < kTones; ++t) e.shared.chords[a][t] = p.chords[(size_t) a][(size_t) t];
    for (int i = 0; i < kRoutes; ++i) { const auto& r = p.routes[(size_t) i]; e.shared.routeAmt[i] = 0; e.shared.routeSrc[i] = r.src; e.shared.routeDst[i] = r.dst; e.shared.routeVia[i] = r.via; e.shared.routeAmt[i] = r.amt; }
    for (int l = 0; l < kLfos; ++l) for (int i = 0; i < kDrawn; ++i) e.shared.drawn[l][i] = p.drawn[(size_t) l][(size_t) i];
    e.shared.key = p.key;
    for (int s = 0; s < 2; ++s) for (int i = 0; i < kSeqSteps; ++i) e.shared.seq[s][i] = p.seq[(size_t) s][(size_t) i];
    for (int i = 0; i < kFx; ++i) e.shared.fxOrder[i] = p.fxOrder[(size_t) i];
    for (int i = 0; i < 2 + kLayers; ++i) e.shared.samples[i].store (samples[(size_t) i], std::memory_order_release);
    e.shared.trim = p.trim;
}

// Renders two chords offline and returns the trim, in dB, that brings the sound to the common loudness.
float measureTrim (const Patch& p, const std::array<const SampleData*, 2 + kLayers>& samples);
} // namespace prism
