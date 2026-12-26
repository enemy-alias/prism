// Runs the whole plug-in without a host: state, undo, dice, samples, MIDI export, and pictures of every page.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <iostream>
using namespace juce; using namespace prism;
static int fails = 0; static void check (bool ok, const String& w) { if (! ok) { ++fails; std::cout << "FAIL " << w << std::endl; } }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init; const File out (argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (argv[1]) : File::getCurrentWorkingDirectory()); Processor p; p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512);
    AudioBuffer<float> b (2, 512); auto run = [&] (int blocks, MidiBuffer m = {}) { float pk = 0; for (int i = 0; i < blocks; ++i) { b.clear(); p.processBlock (b, m); m.clear(); pk = jmax (pk, b.getMagnitude (0, 512)); } return pk; };
    auto on = [] (int k) { MidiBuffer m; m.addEvent (MidiMessage::noteOn (1, k, 0.8f), 3); return m; }; auto off = [] (int k) { MidiBuffer m; m.addEvent (MidiMessage::noteOff (1, k), 0); return m; };
    check (run (40, on (48)) > 0.02f, "a key makes sound"); run (20, off (48));
    // state round trip
    { p.dice(); p.locks[MdGrains] = true; MemoryBlock mb; p.getStateInformation (mb); const Patch a = p.current(); Processor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); const Patch c = q.current(); float d = 0; for (int i = 0; i < kParams; ++i) d = jmax (d, std::abs (a.p[(size_t) i] - c.p[(size_t) i])); check (d < 1.0e-5f, "state: parameters " + String (d)); check (a.chords == c.chords && a.progKey == c.progKey && a.fxOrder == c.fxOrder && a.seq == c.seq && a.routes[0].dst == c.routes[0].dst, "state: chords, steps, routes"); check (q.locks[MdGrains], "state: locks"); p.locks[MdGrains] = false; }
    { const Patch a = p.current(); p.dice(); const Patch c = p.current(); check (a.p != c.p, "dice changes the patch"); p.undo(); check (p.current().p == a.p && p.current().chords == a.chords, "undo restores"); p.redo(); check (p.current().p == c.p, "redo restores"); p.undo(); }
    // every value can be typed back in
    for (int i = 0; i < kParams; ++i) for (float n : { 0.0f, 0.3f, 0.77f, 1.0f }) { const auto s = p.param (i).getText (n, 0); const float r = p.param (i).getValueForText (s); check (p.param (i).getText (r, 0) == s, "text: " + p.param (i).getName (50) + " " + s + " -> " + p.param (i).getText (r, 0)); }
    { StringArray names; for (int i = 0; i < kParams; ++i) names.add (p.param (i).getName (64)); const int n = names.size(); names.removeDuplicates (false); check (names.size() == n, "parameter names are unique"); std::cout << n << " parameters" << std::endl; }
    // user sample: A3, 220 Hz
    { const File w = out.getChildFile ("test_a3.wav"); w.deleteFile(); AudioBuffer<float> s (1, 48000); for (int i = 0; i < 48000; ++i) { const float t = (float) i / 48000; float v = 0; for (int h = 1; h < 7; ++h) v += std::sin (kTwoPi * 220 * (float) h * t) / (float) h; s.setSample (0, i, 0.3f * v * std::exp (-1.5f * t)); } WavAudioFormat f; { std::unique_ptr<AudioFormatWriter> wr (f.createWriterFor (new FileOutputStream (w), 48000, 1, 24, {}, 0)); wr->writeFromAudioSampleBuffer (s, 0, 48000); } String err; check (p.loadSample (0, w, err), "sample loads: " + err); check (p.sample (0) && std::abs (p.sample (0)->root - 220) < 1.0f, "sample root " + String (p.sample (0) ? p.sample (0)->root : 0)); check (p.loadSample (3, w, err) && (int) p.value (layerP (1, LSound)) == 8, "layer sample selects Sample"); w.deleteFile(); MemoryBlock mb; p.getStateInformation (mb); Processor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); check (q.sample (0) != nullptr && q.sample (3) != nullptr, "state: samples survive after the original file is gone"); p.dice(); check (! p.meta.samples[0].file.empty(), "dice keeps user samples"); }
    p.loadPreset (0); const File pm = p.writeProgressionMidi(); { FileInputStream in (pm); MidiFile m; check (in.openedOk() && m.readFrom (in) && m.getNumTracks() == 2 && m.getTrack (1)->getNumEvents() > 60, "progression MIDI: " + pm.getFileName()); std::cout << pm.getFileName() << std::endl; }
    { run (20, on (53)); run (20, off (53)); run (10, on (55)); run (20, off (55)); const File c = p.writeCapturedMidi(); FileInputStream in (c); MidiFile m; check (in.openedOk() && m.readFrom (in) && m.getTrack (1)->getNumEvents() >= 16, "captured MIDI"); }
    p.playProgression (true); check (run (30) > 0.02f, "progression plays"); check (p.progressionStep() == 0, "progression step"); p.playProgression (false); run (200);
    for (int i = 0; i < p.presetNames().size(); ++i) { p.loadPreset (i); run (4, on (50)); const float pk = run (40); check (pk > 0.02f && pk < 1.0f, "preset " + p.presetNames()[i] + " " + String (pk)); run (2, off (50)); }

    { p.setValue (pChordOn, 0); p.loadPreset (3); check (p.value (pChordOn) < 0.5f, "a preset keeps Notes mode"); p.dice(); check (p.value (pChordOn) < 0.5f, "dice keeps Notes mode"); p.setValue (pChordOn, 1); }
    // pictures
    p.loadPreset (0); std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); auto* e = dynamic_cast<Editor*> (ed.get()); e->setSize (1180, 760); e->addToDesktop (0); e->setVisible (true);
    auto shot = [&] (const String& n, int key) { if (key > 0) run (1, on (key)); double worst = 0; for (int i = 0; i < 40; ++i) { run (3); const double t = Time::getMillisecondCounterHiRes(); e->step(); worst = jmax (worst, Time::getMillisecondCounterHiRes() - t); } const double t0 = Time::getMillisecondCounterHiRes(); const Image im = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f); std::cout << n << ": frame " << String (worst, 1) << " ms, paint " << String (Time::getMillisecondCounterHiRes() - t0, 1) << " ms" << std::endl; const File f = out.getChildFile (n + ".png"); f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (im, os); if (key > 0) run (1, off (key)); };
    e->show (false); shot ("play_idle", 0); shot ("play", 53); p.setValue (pChordOn, 0); run (2, on (60)); run (2, on (64)); shot ("play_notes", 67); run (2, off (60)); run (2, off (64)); p.setValue (pChordOn, 1); static const char* const pg[] = { "layers", "chords", "grains", "matter", "effects" }; for (int i = 0; i < 5; ++i) { e->show (true, i); shot (String ("design_") + pg[i], 48); }
    ed = nullptr; std::cout << (fails ? String (fails) + " FAILED" : String ("all plug-in checks passed")) << std::endl; return fails ? 1 : 0;
}
