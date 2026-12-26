#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace prism
{
#if JUCE_MAC
static const juce::String dataPrefix { "Application Support/" };
#else
static const juce::String dataPrefix;
#endif
namespace { bool keepsOwnValue (int i) { return i == pDeviance || i == pLevel || i == pBend; } }     // not changed by presets, Undo, or Dice

Processor::Processor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    std::vector<std::unique_ptr<juce::AudioProcessorParameterGroup>> groups;
    for (int m = 0; m < kModules; ++m) groups.push_back (std::make_unique<juce::AudioProcessorParameterGroup> ("m" + juce::String (m), moduleNames[m], " | "));
    for (int i = 0; i < kParams; ++i) { auto p = std::make_unique<HostParam> (i); hp.push_back (p.get()); groups[(size_t) params()[(size_t) i].module]->addChild (std::move (p)); }
    for (auto& g : groups) addParameterGroup (std::move (g));
    formats.registerBasicFormats(); factory = factoryPresets();
    apply (factory[0], true); engine.snapParams(); startTimerHz (20);
}
Processor::~Processor() { stopTimer(); }

void Processor::prepareToPlay (double sr, int) { engine.prepare (sr); for (int i = 0; i < kParams; ++i) engine.setTarget (i, hp[(size_t) i]->getValue()); engine.snapParams(); setLatencySamples (0); }

void Processor::midi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel()) engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure()) engine.pressure ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch()) engine.pressure ((float) m.getAfterTouchValue() / 127.0f);
    else if (m.isController())
    {
        const int c = m.getControllerNumber(); const float v = (float) m.getControllerValue() / 127.0f;
        if (c == 1) engine.wheel (v); else if (c == 64) engine.sustain (v >= 0.5f); else if (c == 123) engine.allNotesOff (false); else if (c == 120) engine.allNotesOff (true);
    }
}

void Processor::runProgression (int n)
{
    const bool on = progOn; if (on != progWas) { progWas = on; if (! on) { if (progNote >= 0) engine.noteOff (progNote); progNote = progCur = -1; progStep = -1; } else { progPos = 0; progCur = -1; } }
    if (! on) return;
    double total = 0; for (auto& l : progLens) total += std::max (1, l.load()); if (progPos >= total) { progPos = std::fmod (progPos, total); progCur = -1; }
    double at = 0; int step = 0; for (int i = 0; i < kProg; ++i) { const double l = std::max (1, progLens[i].load()); if (progPos < at + l) { step = i; break; } at += l; }
    if (step != progCur)
    {
        progCur = step; progStep = step; if (progNote >= 0) engine.noteOff (progNote); progNote = -1; const int pc = progKeys[step];
        if (pc >= 0) { progNote = 48 + pc - (pc > 7 ? 12 : 0) + (value (pChordOn) < 0.5f ? 24 : 0); engine.noteOn (progNote, 0.8f); }
    }
    progPos += bpm.load() / 60.0 * n / getSampleRate();
}

void Processor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midiIn)
{
    juce::ScopedNoDenormals nd; const int n = buf.getNumSamples(); if (buf.getNumChannels() < 2 || n == 0) { buf.clear(); return; }
    float* L = buf.getWritePointer (0); float* R = buf.getWritePointer (1);
    for (int i = 0; i < kParams; ++i) engine.setTarget (i, hp[(size_t) i]->getValue());
    Transport t; t.bpm = bpm; if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) { if (auto b = pos->getBpm()) t.bpm = juce::jlimit (20.0, 400.0, *b); if (auto q = pos->getPpqPosition()) t.ppq = *q; t.playing = pos->getIsPlaying(); }
    bpm = t.bpm; engine.setTransport (t); if (panic.exchange (false)) engine.allNotesOff (true);
    UiNote u; while (uiNotes.pop (u)) { if (u.vel > 0) engine.noteOn (u.key, u.vel); else engine.noteOff (u.key); }
    runProgression (n);
    int at = 0; for (const auto m : midiIn) { const int p = juce::jlimit (0, n, m.samplePosition); if (p > at) { engine.render (L + at, R + at, p - at); at = p; } midi (m.getMessage()); }
    if (at < n) engine.render (L + at, R + at, n - at); midiIn.clear();
    uint32_t w = scopePos.load (std::memory_order_relaxed); for (int i = 0; i < n; ++i) scope[(w + (uint32_t) i) % kScope].store (0.5f * (L[i] + R[i]), std::memory_order_relaxed); scopePos.store (w + (uint32_t) n, std::memory_order_release);
}

void Processor::timerCallback()
{
    ToneEvent e; while (engine.toneEvents.pop (e)) captured.push_back (e);
    if (captured.size() > 6000) captured.erase (captured.begin(), captured.begin() + 2000);
}

// ---- patches ------------------------------------------------------------------------------------------------
Patch Processor::current() const { Patch p = meta; for (int i = 0; i < kParams; ++i) p.p[(size_t) i] = hp[(size_t) i]->getValue(); return p; }

std::array<const SampleData*, 2 + kLayers> Processor::resolveAll (Patch& p)
{
    std::array<const SampleData*, 2 + kLayers> out {}; for (int i = 0; i < 2 + kLayers; ++i) { live[(size_t) i] = resolve (p.samples[(size_t) i]); out[(size_t) i] = live[(size_t) i].get(); } return out;
}

void Processor::syncShared()
{
    Patch p = current(); const auto s = resolveAll (p); auto& sh = engine.shared;
    for (int a = 0; a < 12; ++a) for (int t = 0; t < kTones; ++t) sh.chords[a][t] = p.chords[(size_t) a][(size_t) t];
    for (int i = 0; i < kRoutes; ++i) { const auto& r = p.routes[(size_t) i]; if (sh.routeSrc[i] != r.src || sh.routeDst[i] != r.dst) { sh.routeAmt[i] = 0; sh.routeSrc[i] = r.src; sh.routeDst[i] = r.dst; } sh.routeAmt[i] = r.amt; }
    for (int q = 0; q < 2; ++q) for (int i = 0; i < kSeqSteps; ++i) sh.seq[q][i] = p.seq[(size_t) q][(size_t) i];
    for (int i = 0; i < kFx; ++i) sh.fxOrder[i] = p.fxOrder[(size_t) i];
    for (int i = 0; i < 2 + kLayers; ++i) sh.samples[i].store (s[(size_t) i], std::memory_order_release);
    for (int i = 0; i < kProg; ++i) { progKeys[i] = p.progKey[(size_t) i]; progLens[i] = p.progLen[(size_t) i]; }
    sh.trim = p.trim; ++revision;
}

void Processor::apply (const Patch& p, bool wholeState)
{
    const juce::ScopedLock sl (stateLock); meta = p; syncShared();
    for (int i = 0; i < kParams; ++i) if ((wholeState || ! keepsOwnValue (i)) && std::abs (hp[(size_t) i]->getValue() - p.p[(size_t) i]) > 1.0e-6f) hp[(size_t) i]->setValueNotifyingHost (p.p[(size_t) i]);
}

void Processor::checkpoint() { undoStack.push_back (current()); if (undoStack.size() > 100) undoStack.erase (undoStack.begin()); redoStack.clear(); }
void Processor::undo() { if (undoStack.empty()) return; redoStack.push_back (current()); const Patch p = undoStack.back(); undoStack.pop_back(); apply (p, false); }
void Processor::redo() { if (redoStack.empty()) return; undoStack.push_back (current()); const Patch p = redoStack.back(); redoStack.pop_back(); apply (p, false); }

void Processor::dice (int module)
{
    checkpoint(); Patch p = current(); Dice::roll (p, value (pDeviance), (uint32_t) random.nextInt(), locks, module);
    if (module != MdChords) { const auto s = resolveAll (p); p.trim = measureTrim (p, s); }
    apply (p, false);
}

void Processor::setChordSettings (int key, int scale, int size) { checkpoint(); const int shift = (key - meta.key + 12) % 12; for (auto& k : meta.progKey) if (k >= 0) k = (k + shift) % 12; meta.key = key; meta.scale = scale; meta.size = size; meta.chords = buildChordMap (key, scale, size); syncShared(); }

// ---- samples ------------------------------------------------------------------------------------------------
juce::File Processor::sampleFolder() const { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (dataPrefix + "inter_mission/PRISM/Samples"); }
juce::File Processor::userPresetFolder() const { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (dataPrefix + "inter_mission/PRISM/Presets"); }

std::shared_ptr<SampleData> Processor::resolve (const SampleRef& r, juce::String* error)
{
    if (r.factory < 0 && r.file.empty()) return nullptr;
    const juce::String base = r.factory >= 0 ? "factory " + juce::String (r.factory) : juce::String::fromUTF8 (r.file.c_str()), key = base + "|" + juce::String (r.rootHz, 3);
    if (auto it = cache.find (key); it != cache.end()) return it->second;
    std::shared_ptr<SampleData> s; if (auto it = cache.find (base + "|0.000"); it != cache.end()) s = it->second;
    if (s == nullptr)
    {
        if (r.factory >= 0) s = renderFactorySample (juce::jlimit (0, kFactorySamples - 1, r.factory));
        else
        {
            const juce::File f = sampleFolder().getChildFile (base); std::unique_ptr<juce::AudioFormatReader> rd (formats.createReaderFor (f));
            if (rd == nullptr) { if (error) *error = f.existsAsFile() ? "This file type can't be read." : "The sample file is missing."; return nullptr; }
            const int n = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 60)); if (n < 256) { if (error) *error = "The file is too short."; return nullptr; }
            juce::AudioBuffer<float> b ((int) std::max (2u, rd->numChannels), n); b.clear(); rd->read (&b, 0, n, 0, true, true);
            std::vector<float> m ((size_t) n); const int ch = (int) rd->numChannels; for (int c = 0; c < ch; ++c) for (int i = 0; i < n; ++i) m[(size_t) i] += b.getSample (c, i) / (float) ch;
            s = std::make_shared<SampleData>(); s->setAudio (m.data(), n, (float) rd->sampleRate); const auto pr = detectPitch (m.data(), n, (float) rd->sampleRate); s->root = pr.hz; s->confidence = pr.confidence; s->name = r.name;
        }
        cache[base + "|0.000"] = s;
    }
    if (r.rootHz > 0) { auto c = std::make_shared<SampleData> (*s); c->root = r.rootHz; cache[key] = c; s = c; }
    return s;
}

bool Processor::loadSample (int slot, const juce::File& f, juce::String& error)
{
    // keep a copy, so a session still opens after the original moves
    sampleFolder().createDirectory(); const auto id = juce::String::toHexString ((f.getFullPathName() + juce::String (f.getSize()) + juce::String (f.getLastModificationTime().toMilliseconds())).hashCode64()); const auto copy = sampleFolder().getChildFile (id + f.getFileExtension());
    if (! copy.existsAsFile() && ! f.copyFileTo (copy)) { error = "The file couldn't be copied."; return false; }
    SampleRef r; r.file = copy.getFileName().toStdString(); r.name = f.getFileNameWithoutExtension().toStdString(); if (resolve (r, &error) == nullptr) { copy.deleteFile(); return false; }
    checkpoint(); meta.samples[(size_t) slot] = r; syncShared(); if (slot >= 2) setValue (layerP (slot - 2, LSound), 8); return true;
}
void Processor::useFactorySample (int slot, int index) { checkpoint(); SampleRef r; r.factory = index; meta.samples[(size_t) slot] = r; syncShared(); if (slot >= 2 && index >= 0) setValue (layerP (slot - 2, LSound), 8); }
void Processor::retune (int slot, float hz) { meta.samples[(size_t) slot].rootHz = hz; syncShared(); }

// ---- presets and state --------------------------------------------------------------------------------------
std::unique_ptr<juce::XmlElement> Processor::toXml (const Patch& p) const
{
    auto x = std::make_unique<juce::XmlElement> ("PRISM"); x->setAttribute ("version", 1); x->setAttribute ("name", juce::String::fromUTF8 (p.name.c_str())); x->setAttribute ("trim", p.trim); x->setAttribute ("key", p.key); x->setAttribute ("scale", p.scale); x->setAttribute ("size", p.size);
    auto* pr = x->createNewChildElement ("params"); for (int i = 0; i < kParams; ++i) pr->setAttribute (juce::Identifier (params()[(size_t) i].id), (double) p.p[(size_t) i]);
    auto join = [] (auto& a) { juce::StringArray s; for (auto v : a) s.add (juce::String (v)); return s.joinIntoString (" "); };
    for (auto& c : p.chords) x->createNewChildElement ("chord")->setAttribute ("notes", join (c));
    auto* g = x->createNewChildElement ("progression"); g->setAttribute ("keys", join (p.progKey)); g->setAttribute ("beats", join (p.progLen));
    for (auto& s : p.seq) x->createNewChildElement ("steps")->setAttribute ("values", join (s)); x->createNewChildElement ("effects")->setAttribute ("order", join (p.fxOrder));
    for (auto& r : p.routes) if (r.src != 0) { auto* e = x->createNewChildElement ("route"); e->setAttribute ("from", r.src); e->setAttribute ("to", juce::String (params()[(size_t) r.dst].id)); e->setAttribute ("amount", r.amt); }
    for (auto& s : p.samples) { auto* e = x->createNewChildElement ("sample"); e->setAttribute ("factory", s.factory); e->setAttribute ("file", juce::String::fromUTF8 (s.file.c_str())); e->setAttribute ("name", juce::String::fromUTF8 (s.name.c_str())); e->setAttribute ("root", s.rootHz); }
    return x;
}
bool Processor::fromXml (const juce::XmlElement& x, Patch& p)
{
    if (! x.hasTagName ("PRISM")) return false; p = initPatch(); p.name = x.getStringAttribute ("name", "Untitled").toStdString(); p.trim = (float) x.getDoubleAttribute ("trim"); p.key = juce::jlimit (0, 11, x.getIntAttribute ("key")); p.scale = juce::jlimit (0, kScales - 1, x.getIntAttribute ("scale")); p.size = juce::jlimit (0, kSizes - 1, x.getIntAttribute ("size"));
    if (auto* pr = x.getChildByName ("params")) for (int i = 0; i < kParams; ++i) p.p[(size_t) i] = juce::jlimit (0.0f, 1.0f, (float) pr->getDoubleAttribute (juce::Identifier (params()[(size_t) i].id), p.p[(size_t) i]));
    auto split = [] (const juce::String& s, auto& a, auto conv) { juce::StringArray t; t.addTokens (s, " ", ""); for (int i = 0; i < (int) a.size() && i < t.size(); ++i) a[(size_t) i] = conv (t[i]); };
    auto toInt = [] (const juce::String& s) { return s.getIntValue(); }; auto toFloat = [] (const juce::String& s) { return s.getFloatValue(); };
    int c = 0, q = 0, r = 0, m = 0; for (auto* e : x.getChildIterator())
    {
        if (e->hasTagName ("chord") && c < 12) { split (e->getStringAttribute ("notes"), p.chords[(size_t) c], toInt); for (auto& v : p.chords[(size_t) c]) if (v != kNoTone) v = juce::jlimit (-24, 48, v); ++c; }
        else if (e->hasTagName ("steps") && q < 2) split (e->getStringAttribute ("values"), p.seq[(size_t) q++], toFloat);
        else if (e->hasTagName ("progression")) { split (e->getStringAttribute ("keys"), p.progKey, toInt); split (e->getStringAttribute ("beats"), p.progLen, toInt); for (auto& v : p.progKey) v = juce::jlimit (-1, 11, v); for (auto& v : p.progLen) v = juce::jlimit (1, 16, v); }
        else if (e->hasTagName ("effects")) { std::array<int, kFx> o {}; split (e->getStringAttribute ("order"), o, toInt); int seen = 0; for (int v : o) if (v >= 0 && v < kFx) seen |= 1 << v; if (seen == (1 << kFx) - 1) p.fxOrder = o; }
        else if (e->hasTagName ("route") && r < kRoutes) { const auto id = e->getStringAttribute ("to").toStdString(); for (int i = 0; i < kParams; ++i) if (params()[(size_t) i].id == id && params()[(size_t) i].mod) p.routes[(size_t) r++] = { juce::jlimit (0, kSources - 1, e->getIntAttribute ("from")), i, (float) e->getDoubleAttribute ("amount") }; }
        else if (e->hasTagName ("sample") && m < 2 + kLayers) { auto& s = p.samples[(size_t) m++]; s.factory = juce::jlimit (-1, kFactorySamples - 1, e->getIntAttribute ("factory", -1)); s.file = juce::File::createLegalFileName (e->getStringAttribute ("file")).toStdString(); s.name = e->getStringAttribute ("name").toStdString(); s.rootHz = juce::jlimit (0.0f, 8000.0f, (float) e->getDoubleAttribute ("root")); }
    }
    return true;
}

void Processor::getStateInformation (juce::MemoryBlock& mb) { const juce::ScopedLock sl (stateLock); auto x = toXml (current()); int bits = 0; for (int i = 0; i < kModules; ++i) if (locks[(size_t) i]) bits |= 1 << i; x->setAttribute ("locks", bits); copyXmlToBinary (*x, mb); }
void Processor::setStateInformation (const void* d, int n) { if (auto x = getXmlFromBinary (d, n)) { Patch p; if (fromXml (*x, p)) { const int bits = x->getIntAttribute ("locks"); for (int i = 0; i < kModules; ++i) locks[(size_t) i] = (bits >> i) & 1; apply (p, true); } } }

juce::StringArray Processor::presetNames() const { juce::StringArray s; for (auto& p : factory) s.add (p.name); auto f = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.prism"); f.sort(); for (auto& x : f) s.add (x.getFileNameWithoutExtension()); return s; }
int Processor::presetIndex() const { return presetNames().indexOf (juce::String::fromUTF8 (meta.name.c_str())); }
void Processor::loadPreset (int i)
{
    const auto names = presetNames(); if (i < 0 || i >= names.size()) return; Patch p;
    if (i < (int) factory.size()) { p = factory[(size_t) i]; if (p.trim == 0) { const auto s = resolveAll (p); p.trim = factory[(size_t) i].trim = measureTrim (p, s); } }
    else { auto x = juce::parseXML (userPresetFolder().getChildFile (names[i] + ".prism")); if (x == nullptr || ! fromXml (*x, p)) return; p.name = names[i].toStdString(); }
    checkpoint(); apply (p, false);
}
bool Processor::saveUserPreset (const juce::String& raw)
{
    auto name = juce::File::createLegalFileName (raw.trim()); if (name.isEmpty()) return false; for (auto& f : factory) if (name.equalsIgnoreCase (juce::String (f.name))) name << " (user)";
    userPresetFolder().createDirectory(); Patch p = current(); p.name = name.toStdString(); if (! toXml (p)->writeTo (userPresetFolder().getChildFile (name + ".prism"))) return false; meta.name = p.name; ++revision; return true;
}
void Processor::deleteUserPreset (int i) { const auto n = presetNames(); if (i >= (int) factory.size() && i < n.size()) userPresetFolder().getChildFile (n[i] + ".prism").moveToTrash(); ++revision; }

// ---- MIDI export --------------------------------------------------------------------------------------------
static juce::File writeMidi (juce::MidiMessageSequence& s, const juce::String& name, double bpm)
{
    juce::MidiFile f; f.setTicksPerQuarterNote (960); juce::MidiMessageSequence t; t.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm))); t.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4)); s.updateMatchedPairs(); f.addTrack (t); f.addTrack (s);
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("PRISM"); dir.createDirectory(); auto file = dir.getChildFile (juce::File::createLegalFileName (name) + ".mid"); file.deleteFile(); if (auto o = file.createOutputStream()) f.writeTo (*o, 1); return file;
}
juce::File Processor::writeProgressionMidi() const
{
    juce::MidiMessageSequence s; double at = 0; Tones prev; prev.fill (kNoTone); const Patch p = current(); juce::StringArray names; const bool flats = keyUsesFlats (p.key, p.scale), chord = p.get (pChordOn) > 0.5f;
    for (int i = 0; i < kProg; ++i)
    {
        const int pc = p.progKey[(size_t) i]; const double len = std::max (1, p.progLen[(size_t) i]);
        if (pc >= 0)
        {
            const int key = 48 + pc - (pc > 7 ? 12 : 0) + (chord ? 0 : 24); Tones n; n.fill (kNoTone);
            if (chord) { n = voiceChord (key, p.chords[(size_t) pc], (int) p.get (pInversion), (int) p.get (pSpread), p.get (pLeading) > 0.5f, prev); prev = n; } else n[0] = key;
            for (int k : n) if (k != kNoTone) { s.addEvent (juce::MidiMessage::noteOn (1, k, (juce::uint8) 100), at * 960); s.addEvent (juce::MidiMessage::noteOff (1, k), (at + len) * 960 - 10); }
            if (i < 4) names.add (chordName (pc, p.chords[(size_t) pc], flats));
        }
        at += len;
    }
    return writeMidi (s, "PRISM " + names.joinIntoString (" ").replaceCharacters ("/#", "-s"), bpm);
}
juce::File Processor::writeCapturedMidi()
{
    timerCallback(); if (captured.empty()) return {};
    size_t first = captured.size(); double next = captured.back().beat; int sounding = 0;      // walk back to the last silence of a bar or more
    while (first > 0) { const auto& e = captured[first - 1]; if ((next - e.beat > 4.0 && sounding == 0) || e.beat > next + 1) break; sounding += e.on ? -1 : 1; sounding = std::max (0, sounding); next = e.beat; --first; }
    juce::MidiMessageSequence s; const double origin = std::floor (captured[first].beat); std::array<double, 128> on; on.fill (-1); std::array<float, 128> vel {}; double end = 0;
    auto close = [&] (int k, double b) { if (on[(size_t) k] >= 0) { s.addEvent (juce::MidiMessage::noteOn (1, k, vel[(size_t) k]), on[(size_t) k] * 960); s.addEvent (juce::MidiMessage::noteOff (1, k), std::max (b, on[(size_t) k] + 0.05) * 960); on[(size_t) k] = -1; } };
    for (size_t i = first; i < captured.size(); ++i) { const auto& e = captured[i]; const double b = std::max (0.0, e.beat - origin); end = std::max (end, b); const int k = juce::jlimit (0, 127, e.note); close (k, b); if (e.on) { on[(size_t) k] = b; vel[(size_t) k] = juce::jlimit (0.05f, 1.0f, e.vel); } }
    for (int k = 0; k < 128; ++k) close (k, end + 1); return writeMidi (s, "PRISM last played", bpm);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
} // namespace prism

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new prism::Processor(); }
