#pragma once

#include "../PluginProcessor.h"
#include "LookAndFeel.h"

// The main interactive display: spline editor + pre/post spectrum analyzer.
class CurveGraph : public juce::Component,
                   private juce::Timer,
                   private juce::ChangeListener
{
public:
    explicit CurveGraph (SculptProcessor&);
    ~CurveGraph() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void captureReference();
    void clearReference();
    bool hasReference() const { return ! reference.empty(); }

    std::function<void()> onHistoryChanged;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    // geometry
    juce::Rectangle<float> plot() const;
    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForDb (double db) const;
    double dbForY (float y) const;
    double rangeDb() const;

    int hitNode (juce::Point<float> p) const;
    bool nearCurve (juce::Point<float> p) const;
    double curveDbAt (double f) const;
    void commit();
    void showContextMenu (const juce::MouseEvent&, int nodeIndex);
    void removeNode (int index);
    void addNodeAt (double freq, double db);
    juce::String describe (const sculpt::Node&) const;

    void updateSpectra();
    void buildDisplayPath (const std::vector<float>& bins, juce::Path& line, juce::Path& fill) const;

    void drawGrid (juce::Graphics&) const;
    void drawSpectra (juce::Graphics&) const;
    void drawCurve (juce::Graphics&);
    void drawNodes (juce::Graphics&) const;
    void drawBadge (juce::Graphics&) const;

    SculptProcessor& proc;
    std::vector<sculpt::Node> nodes;
    sculpt::Curve curve;
    int selected = -1, hovered = -1;
    bool dragging = false;
    juce::Point<float> dragOffset;

    // analyzer
    sculpt::SpectrumEstimator estimator { 8192 };
    std::vector<float> scratch, binsPre, binsPost, smoothPre, smoothPost, reference;
    bool analyzerPost = true, analyzerPre = true;
    float slopeDb = 4.5f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CurveGraph)
};
