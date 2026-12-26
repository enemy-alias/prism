#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Dice.h"
#include "Presets.h"
#include "Format.h"
#include "dsp/Engine.h"

namespace prism
{
// Kept as the player set them: presets, Dice, and Undo leave these alone.
inline bool keepsOwnValue (int i) { return i == pDeviance || i == pLevel || i == pBend || i == pChordOn; }

class HostParam : public juce::AudioProcessorParameterWithID
{
public:
    HostParam (int i) : AudioProcessorParameterWithID (juce::ParameterID (params()[(size_t) i].id, 1), hostName (i)), index (i), v (def()) {}
    float getValue() const override { return v.load (std::memory_order_relaxed); }
    void setValue (float x) override { v.store (juce::jlimit (0.0f, 1.0f, x), std::memory_order_relaxed); }
    float getDefaultValue() const override { return def(); }
    bool isDiscrete() const override { return info().curve == Curve::Step; }
    bool isBoolean() const override { return info().unit == Unit::Toggle; }
    int getNumSteps() const override { return isDiscrete() ? (int) (info().hi - info().lo) + 1 : AudioProcessorParameter::getNumSteps(); }
    juce::String getText (float x, int len) const override { auto t = valueText (index, x); return len > 0 ? t.substring (0, len) : t; }
    float getValueForText (const juce::String& t) const override
    {
        const auto& d = info(); if (d.choices != nullptr) { for (int c = 0; c < d.nChoices; ++c) if (t.trim().equalsIgnoreCase (d.choices[c])) return d.norm ((float) c); return getValue(); }
        // text round-trip by search, so every displayed unit can be typed back in
        const float want = t.retainCharacters ("0123456789.-").getFloatValue() * (t.contains (" s") && ! t.contains ("st") ? 1000.0f : 1.0f) * (t.contains (" L") ? -1.0f : 1.0f); float best = 0, bd = 1.0e9f;
        for (int k = 0; k <= 1000; ++k) { const float n = (float) k / 1000.0f; const auto s = getText (n, 0); const float g = s.retainCharacters ("0123456789.-").getFloatValue() * (s.contains (" s") && ! s.contains ("st") ? 1000.0f : 1.0f) * (s.contains (" L") ? -1.0f : 1.0f); if (std::abs (g - want) < bd) { bd = std::abs (g - want); best = n; } } return best;
    }
    const int index;
private:
    const PDef& info() const { return params()[(size_t) index]; }
    float def() const { return info().norm (info().def); }
    std::atomic<float> v;
};

class Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    Processor();
    ~Processor() override;
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { panic = true; }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainInputChannelSet().isDisabled(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PRISM"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return juce::String (meta.name); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the interface, on the message thread ----
    HostParam& param (int i) { return *hp[(size_t) i]; }
    float norm (int i) const { return hp[(size_t) i]->getValue(); }
    float value (int i) const { return params()[(size_t) i].denorm (norm (i)); }
    void setNorm (int i, float n) { hp[(size_t) i]->setValueNotifyingHost (n); }
    void setValue (int i, float v) { setNorm (i, params()[(size_t) i].norm (v)); }

    Patch current() const;
    void apply (const Patch&, bool wholeState);
    void checkpoint();                             // call before a change that Undo should reverse
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void undo(); void redo();
    void dice (int module = -1);
    std::array<bool, kModules> locks {};

    Patch meta;                                    // everything that is not a host parameter; push edits with syncShared()
    void syncShared();
    void setChordSettings (int key, int scale, int size);

    bool loadSample (int slot, const juce::File&, juce::String& error);
    void useFactorySample (int slot, int index);
    void retune (int slot, float hz);              // 0 returns to the detected pitch
    const SampleData* sample (int slot) const { return live[(size_t) slot].get(); }

    juce::StringArray presetNames() const;         // factory, then user
    int factoryCount() const { return (int) factory.size(); }
    void loadPreset (int index);
    int presetIndex() const;
    bool saveUserPreset (const juce::String& name);
    void deleteUserPreset (int index);
    juce::File userPresetFolder() const, sampleFolder() const;

    void uiNote (int key, bool on, float vel = 0.8f) { uiNotes.push ({ key, on ? vel : 0.0f }); }
    void playProgression (bool on) { progOn = on; }
    bool progressionPlaying() const { return progOn; }
    int progressionStep() const { return progStep; }
    juce::File writeProgressionMidi() const;
    juce::File writeCapturedMidi();
    bool hasCapture() const { return ! captured.empty(); }

    Engine engine;
    static constexpr int kScope = 8192;
    std::array<std::atomic<float>, kScope> scope {}; std::atomic<uint32_t> scopePos { 0 }; std::atomic<double> bpm { 120 }; std::atomic<uint32_t> revision { 0 };

private:
    void timerCallback() override;
    std::shared_ptr<SampleData> resolve (const SampleRef&, juce::String* error = nullptr);
    std::array<const SampleData*, 2 + kLayers> resolveAll (Patch&);
    std::unique_ptr<juce::XmlElement> toXml (const Patch&) const;
    static bool fromXml (const juce::XmlElement&, Patch&);
    void runProgression (int n);
    void midi (const juce::MidiMessage&);

    std::vector<HostParam*> hp; std::vector<Patch> factory; std::vector<Patch> undoStack, redoStack; juce::Random random;
    std::map<juce::String, std::shared_ptr<SampleData>> cache; std::array<std::shared_ptr<SampleData>, 2 + kLayers> live; juce::AudioFormatManager formats;
    struct UiNote { int key; float vel; }; Fifo<UiNote, 128> uiNotes; std::atomic<bool> panic { false }, progOn { false }; std::atomic<int> progStep { -1 };
    std::atomic<int> progKeys[kProg], progLens[kProg]; double progPos = 0; int progNote = -1, progCur = -1; bool progWas = false;
    std::vector<ToneEvent> captured; juce::CriticalSection stateLock;
};
} // namespace prism
