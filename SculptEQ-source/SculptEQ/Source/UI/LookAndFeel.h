#pragma once

#include "../Common.h"

namespace palette
{
    inline const juce::Colour bg        { 0xff0b0f16 };
    inline const juce::Colour panel     { 0xff131a25 };
    inline const juce::Colour panelHi   { 0xff1b2433 };
    inline const juce::Colour line      { 0xff263245 };
    inline const juce::Colour text      { 0xffd5deea };
    inline const juce::Colour dim       { 0xff7b8aa0 };
    inline const juce::Colour accent    { 0xff3de0c5 };
    inline const juce::Colour boost     { 0xffffb454 };
    inline const juce::Colour cut       { 0xff5aa9ff };
}

class SculptLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SculptLookAndFeel()
    {
        using namespace palette;
        setColour (juce::ResizableWindow::backgroundColourId, bg);
        setColour (juce::ComboBox::backgroundColourId, panelHi);
        setColour (juce::ComboBox::outlineColourId, line);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, dim);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.25f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, text);
        setColour (juce::TextButton::buttonColourId, panelHi);
        setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.35f));
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::TooltipWindow::backgroundColourId, panelHi);
        setColour (juce::TooltipWindow::textColourId, text);
    }

    static juce::Font font (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.0f); }
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.0f, true); }
    juce::Font getLabelFont (juce::Label&) override { return font (12.0f); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace palette;
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const float track = radius - 3.0f;

        // body
        g.setGradientFill (juce::ColourGradient (panelHi.brighter (0.15f), centre.x, centre.y - radius,
                                                 panel.darker (0.3f), centre.x, centre.y + radius, false));
        g.fillEllipse (centre.x - radius + 7, centre.y - radius + 7, (radius - 7) * 2, (radius - 7) * 2);
        g.setColour (line.brighter (0.25f));
        g.drawEllipse (centre.x - radius + 7, centre.y - radius + 7, (radius - 7) * 2, (radius - 7) * 2, 1.0f);

        // track
        juce::Path bg; bg.addCentredArc (centre.x, centre.y, track, track, 0.0f, startAngle, endAngle, true);
        g.setColour (line);
        g.strokePath (bg, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // value arc, drawn from the bipolar centre when the range spans zero
        const double lo = s.getMinimum(), hi = s.getMaximum();
        const bool bipolar = lo < 0.0 && hi > 0.0;
        const float zeroPos = bipolar ? (float) ((0.0 - lo) / (hi - lo)) : 0.0f;
        const float a0 = startAngle + zeroPos * (endAngle - startAngle);
        juce::Path val; val.addCentredArc (centre.x, centre.y, track, track, 0.0f, juce::jmin (a0, angle), juce::jmax (a0, angle), true);
        const auto col = s.isEnabled() ? accent : dim;
        g.setColour (col.withAlpha (0.25f));
        g.strokePath (val, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col);
        g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // pointer
        juce::Path p;
        const float r0 = radius * 0.30f, r1 = radius * 0.62f;
        p.startNewSubPath (centre.x + r0 * std::sin (angle), centre.y - r0 * std::cos (angle));
        p.lineTo (centre.x + r1 * std::sin (angle), centre.y - r1 * std::cos (angle));
        g.setColour (juce::Colours::white);
        g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace palette;
        const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (box.isMouseOver() ? panelHi.brighter (0.1f) : panelHi);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (box.hasKeyboardFocus (true) ? accent : line);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        juce::Path arrow;
        const float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
        arrow.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
        g.setColour (dim);
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        using namespace palette;
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto c = b.getToggleState() ? accent.withAlpha (0.30f) : panelHi;
        if (over) c = c.brighter (0.1f);
        if (down) c = c.brighter (0.2f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (b.getToggleState() ? accent : line);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        using namespace palette;
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        const bool isBypass = b.getName() == "bypass";
        const auto onCol = isBypass ? juce::Colour (0xffff5c6c) : accent;

        g.setColour (on ? onCol.withAlpha (0.22f) : (over ? panelHi.brighter (0.1f) : panelHi));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (on ? onCol : line);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        const float d = 8.0f;
        const auto led = juce::Rectangle<float> (r.getX() + 10.0f, r.getCentreY() - d * 0.5f, d, d);
        if (on) { g.setColour (onCol.withAlpha (0.35f)); g.fillEllipse (led.expanded (3.0f)); }
        g.setColour (on ? onCol : dim.withAlpha (0.6f));
        g.fillEllipse (led);

        g.setColour (on ? juce::Colours::white : text);
        g.setFont (font (13.0f, true));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (26.0f).toNearestInt(), juce::Justification::centredLeft);
    }
};
