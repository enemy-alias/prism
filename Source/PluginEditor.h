#pragma once
#include "ui/Overlays.h"

namespace prism
{
class Editor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void show (bool design, int page = -1);
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;
    void overlay (int which); void stageView (int); void pickSource (int);      // used by the tests
    void step();                    // one interface frame; also used by the tests
    struct Root;
private:
    void timerCallback() override; double lastFrame = 0, late = 0; int sinceChange = 0;
    Processor& proc; ui::Look look; std::unique_ptr<Root> root; bool ready = false;
};
} // namespace prism
