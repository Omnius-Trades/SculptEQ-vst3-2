#include "PluginEditor.h"

using namespace palette;

SculptEditor::SculptEditor (SculptProcessor& p)
    : AudioProcessorEditor (&p), proc (p), graph (p)
{
    setLookAndFeel (&laf);
    setResizable (true, true);
    setResizeLimits (820, 520, 1900, 1200);
    setSize (1040, 640);

    addAndMakeVisible (graph);
    graph.onHistoryChanged = [this] { refreshHistoryButtons(); };

    // preset selector
    for (int i = 0; i < SculptProcessor::getNumFactoryPresets(); ++i)
        presetBox.addItem (SculptProcessor::getFactoryPresetName (i), i + 1);
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this]
    {
        currentPreset = presetBox.getSelectedId() - 1;
        proc.loadFactoryPreset (currentPreset);
    };
    addAndMakeVisible (presetBox);

    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (+1); };
    undoBtn.onClick = [this] { proc.undo(); };
    redoBtn.onClick = [this] { proc.redo(); };
    saveBtn.onClick = [this] { chooseFile (true); };
    loadBtn.onClick = [this] { chooseFile (false); };
    refBtn.setClickingTogglesState (false);
    refBtn.setTooltip ("Capture the current output spectrum as a dashed reference line. Click again to clear.");
    refBtn.onClick = [this]
    {
        if (graph.hasReference()) graph.clearReference(); else graph.captureReference();
        refBtn.setToggleState (graph.hasReference(), juce::dontSendNotification);
    };

    abA.setRadioGroupId (1); abB.setRadioGroupId (1);
    abA.setClickingTogglesState (true); abB.setClickingTogglesState (true);
    abA.setToggleState (proc.getActiveSlot() == 0, juce::dontSendNotification);
    abB.setToggleState (proc.getActiveSlot() == 1, juce::dontSendNotification);
    abA.onClick = [this] { proc.switchSlot (0); };
    abB.onClick = [this] { proc.switchSlot (1); };

    for (auto* b : { &prevBtn, &nextBtn, &undoBtn, &redoBtn, &abA, &abB, &saveBtn, &loadBtn, &refBtn })
        addAndMakeVisible (*b);

    bypassBtn.setName ("bypass");
    bypassAtt = std::make_unique<ButtonAtt> (proc.apvts, ids::bypass, bypassBtn);
    addAndMakeVisible (bypassBtn);

    // controls
    setupKnob (depth, "DEPTH", ids::depth);
    setupKnob (tilt, "TILT", ids::tilt);
    setupKnob (mix, "MIX", ids::mix);
    setupKnob (output, "OUTPUT", ids::outGain);
    setupChoice (shape, "CURVE SHAPE", ids::shape);
    setupChoice (phase, "PHASE", ids::phase);
    setupChoice (quality, "RESOLUTION", ids::quality);
    setupChoice (channels, "PROCESS", ids::channels);
    setupChoice (range, "RANGE", ids::range);
    setupChoice (analyzer, "ANALYZER", ids::analyzer);
    setupChoice (slope, "SLOPE", ids::anSlope);

    autoAtt = std::make_unique<ButtonAtt> (proc.apvts, ids::autoGain, autoGainBtn);
    autoGainBtn.setTooltip ("Compensates the average level change of the curve");
    addAndMakeVisible (autoGainBtn);

    proc.modelChanged.addChangeListener (this);
    refreshHistoryButtons();
}

SculptEditor::~SculptEditor()
{
    proc.modelChanged.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void SculptEditor::setupKnob (Knob& k, const juce::String& title, const char* paramId)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 92, 18);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    k.slider.setMouseDragSensitivity (180);
    k.att = std::make_unique<SliderAtt> (proc.apvts, paramId, k.slider);
    k.label.setText (title, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (SculptLookAndFeel::font (11.0f, true));
    k.label.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
}

void SculptEditor::setupChoice (Choice& c, const juce::String& title, const char* paramId)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (param->choices, 1);
    c.att = std::make_unique<ComboAtt> (proc.apvts, paramId, c.box);
    c.label.setText (title, juce::dontSendNotification);
    c.label.setFont (SculptLookAndFeel::font (11.0f, true));
    c.label.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (c.box);
    addAndMakeVisible (c.label);
}

void SculptEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshHistoryButtons();
}

void SculptEditor::refreshHistoryButtons()
{
    undoBtn.setEnabled (proc.canUndo());
    redoBtn.setEnabled (proc.canRedo());
    abA.setToggleState (proc.getActiveSlot() == 0, juce::dontSendNotification);
    abB.setToggleState (proc.getActiveSlot() == 1, juce::dontSendNotification);
}

void SculptEditor::stepPreset (int delta)
{
    const int n = SculptProcessor::getNumFactoryPresets();
    currentPreset = ((currentPreset + delta) % n + n) % n;
    presetBox.setSelectedId (currentPreset + 1, juce::dontSendNotification);
    proc.loadFactoryPreset (currentPreset);
}

void SculptEditor::chooseFile (bool save)
{
    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> (save ? "Save curve preset" : "Load curve preset", dir, "*.sculpt");
    const int flags = save ? (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting)
                           : (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles);
    chooser->launchAsync (flags, [this, save] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        if (save) proc.savePresetToFile (f); else proc.loadPresetFromFile (f);
    });
}

//==============================================================================
void SculptEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    // title
    auto top = getLocalBounds().removeFromTop (54).reduced (16, 0);
    g.setColour (accent);
    g.fillRoundedRectangle (16.0f, 19.0f, 6.0f, 18.0f, 3.0f);
    g.setColour (juce::Colours::white);
    g.setFont (SculptLookAndFeel::font (21.0f, true));
    g.drawText ("Sculpt", 30, 12, 80, 30, juce::Justification::centredLeft);
    g.setColour (accent);
    g.drawText ("EQ", 30 + (int) SculptLookAndFeel::font (21.0f, true).getStringWidthFloat ("Sculpt"), 12, 40, 30, juce::Justification::centredLeft);
    juce::ignoreUnused (top);

    // bottom strip panel + group captions
    auto strip = getLocalBounds().removeFromBottom (150).reduced (14, 6).toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (strip, 10.0f);
}

void SculptEditor::resized()
{
    auto area = getLocalBounds();

    // --- top bar
    auto bar = area.removeFromTop (54).reduced (14, 10);
    bar.removeFromLeft (150); // logo
    bypassBtn.setBounds (bar.removeFromRight (96));
    bar.removeFromRight (8);
    refBtn.setBounds (bar.removeFromRight (46));
    bar.removeFromRight (8);
    loadBtn.setBounds (bar.removeFromRight (54));
    bar.removeFromRight (4);
    saveBtn.setBounds (bar.removeFromRight (54));
    bar.removeFromRight (12);
    abB.setBounds (bar.removeFromRight (34));
    bar.removeFromRight (2);
    abA.setBounds (bar.removeFromRight (34));
    bar.removeFromRight (12);
    redoBtn.setBounds (bar.removeFromRight (54));
    bar.removeFromRight (4);
    undoBtn.setBounds (bar.removeFromRight (54));

    prevBtn.setBounds (bar.removeFromLeft (30));
    bar.removeFromLeft (4);
    const int boxW = juce::jmax (100, juce::jmin (bar.getWidth() - 34, 250));
    presetBox.setBounds (bar.getX(), bar.getY(), boxW, bar.getHeight());
    nextBtn.setBounds (bar.getX() + boxW + 4, bar.getY(), 30, bar.getHeight());

    // --- bottom strip
    auto strip = area.removeFromBottom (150).reduced (14, 6).reduced (12, 8);
    const int knobW = 108;

    auto place = [] (Knob& k, juce::Rectangle<int> r)
    {
        k.label.setBounds (r.removeFromTop (14));
        k.slider.setBounds (r);
    };
    auto placeChoice = [] (Choice& c, juce::Rectangle<int> r)
    {
        c.label.setBounds (r.removeFromTop (16));
        c.box.setBounds (r.removeFromTop (28));
    };

    // left: curve knobs + shape
    place (depth, strip.removeFromLeft (knobW));
    place (tilt, strip.removeFromLeft (knobW));
    strip.removeFromLeft (14);
    // right: output knobs
    place (output, strip.removeFromRight (knobW));
    place (mix, strip.removeFromRight (knobW));
    strip.removeFromRight (14);

    // middle: two rows of combos
    const int cols = 4;
    const int cw = juce::jmax (80, (strip.getWidth() - (cols - 1) * 10) / cols);
    auto rowA = strip.removeFromTop (strip.getHeight() / 2);
    auto rowB = strip;
    auto cell = [&] (juce::Rectangle<int>& row) { auto r = row.removeFromLeft (cw); row.removeFromLeft (10); return r; };

    placeChoice (shape, cell (rowA));
    placeChoice (phase, cell (rowA));
    placeChoice (quality, cell (rowA));
    placeChoice (channels, cell (rowA));

    placeChoice (range, cell (rowB));
    placeChoice (analyzer, cell (rowB));
    placeChoice (slope, cell (rowB));
    {
        auto r = cell (rowB);
        autoGainBtn.setBounds (r.withTrimmedTop (16).withHeight (28));
    }

    // --- graph
    graph.setBounds (area.reduced (14, 4));
}
