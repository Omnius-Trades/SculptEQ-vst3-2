#pragma once

#include "PluginProcessor.h"
#include "UI/CurveGraph.h"
#include "UI/LookAndFeel.h"

class SculptEditor : public juce::AudioProcessorEditor,
                     private juce::ChangeListener
{
public:
    explicit SculptEditor (SculptProcessor&);
    ~SculptEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<ComboAtt> att;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void setupKnob (Knob&, const juce::String& title, const char* paramId);
    void setupChoice (Choice&, const juce::String& title, const char* paramId);
    void refreshHistoryButtons();
    void stepPreset (int delta);
    void chooseFile (bool save);

    SculptProcessor& proc;
    SculptLookAndFeel laf;
    CurveGraph graph;

    // top bar
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, undoBtn { "Undo" }, redoBtn { "Redo" },
                     abA { "A" }, abB { "B" }, saveBtn { "Save" }, loadBtn { "Load" }, refBtn { "Ref" };
    juce::ToggleButton bypassBtn { "Bypass" };
    std::unique_ptr<ButtonAtt> bypassAtt;

    // bottom strip
    Knob depth, tilt, mix, output;
    Choice phase, quality, channels, shape, range, analyzer, slope;
    juce::ToggleButton autoGainBtn { "Auto gain" };
    std::unique_ptr<ButtonAtt> autoAtt;

    std::unique_ptr<juce::FileChooser> chooser;
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SculptEditor)
};
