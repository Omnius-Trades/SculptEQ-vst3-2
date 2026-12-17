#include "CurveGraph.h"

using namespace sculpt;

namespace
{
constexpr float kLeftPad = 44.0f, kRightPad = 14.0f, kTopPad = 14.0f, kBottomPad = 26.0f;
constexpr double kLogSpan = 9.965784284662087; // log2 (20000 / 20)
constexpr float kAnalyzerFloorDb = -100.0f, kAnalyzerCeilDb = -6.0f;

juce::String formatFreq (double f)
{
    return f >= 1000.0 ? juce::String (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz";
}
} // namespace

CurveGraph::CurveGraph (SculptProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    scratch.resize (8192);
    for (auto* v : { &binsPre, &binsPost, &smoothPre, &smoothPost })
        v->assign ((size_t) estimator.numBins(), kAnalyzerFloorDb);

    nodes = proc.getNodes();
    proc.modelChanged.addChangeListener (this);
    startTimerHz (30);
}

CurveGraph::~CurveGraph()
{
    proc.modelChanged.removeChangeListener (this);
}

void CurveGraph::resized() {}

//==============================================================================
juce::Rectangle<float> CurveGraph::plot() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (kLeftPad).withTrimmedRight (kRightPad)
                           .withTrimmedTop (kTopPad).withTrimmedBottom (kBottomPad);
}

float CurveGraph::xForFreq (double f) const
{
    const auto r = plot();
    return r.getX() + r.getWidth() * (float) (std::log2 (juce::jlimit (20.0, 20000.0, f) / 20.0) / kLogSpan);
}

double CurveGraph::freqForX (float x) const
{
    const auto r = plot();
    const double t = juce::jlimit (0.0, 1.0, (double) ((x - r.getX()) / r.getWidth()));
    return 20.0 * std::pow (2.0, t * kLogSpan);
}

double CurveGraph::rangeDb() const
{
    const int idx = juce::jlimit (0, 4, (int) *proc.apvts.getRawParameterValue (ids::range));
    return (double) kRangeChoices[idx];
}

float CurveGraph::yForDb (double db) const
{
    const auto r = plot();
    return r.getY() + r.getHeight() * (float) (0.5 - db / (2.0 * rangeDb()));
}

double CurveGraph::dbForY (float y) const
{
    const auto r = plot();
    return (0.5 - (double) ((y - r.getY()) / r.getHeight())) * 2.0 * rangeDb();
}

double CurveGraph::curveDbAt (double f) const
{
    return curve.dbAt (f);
}

//==============================================================================
void CurveGraph::changeListenerCallback (juce::ChangeBroadcaster*)
{
    nodes = proc.getNodes();
    if (selected >= (int) nodes.size()) selected = -1;
    if (hovered >= (int) nodes.size()) hovered = -1;
    repaint();
    if (onHistoryChanged) onHistoryChanged();
}

void CurveGraph::timerCallback()
{
    updateSpectra();
    repaint();
}

void CurveGraph::updateSpectra()
{
    const int mode = (int) *proc.apvts.getRawParameterValue (ids::analyzer);
    analyzerPost = mode >= 1;
    analyzerPre = mode >= 2;
    slopeDb = kSlopeChoices[juce::jlimit (0, 2, (int) *proc.apvts.getRawParameterValue (ids::anSlope))];
    if (mode == 0) return;

    const double binHz = proc.getCurrentSampleRate() / estimator.size();
    auto update = [&] (const AnalyzerTap& tap, std::vector<float>& raw, std::vector<float>& sm)
    {
        tap.readLatest (scratch.data(), estimator.size());
        estimator.compute (scratch.data(), raw.data());
        for (size_t k = 0; k < raw.size(); ++k)
        {
            const double f = juce::jmax (1.0, (double) k * binHz);
            const float v = raw[k] + slopeDb * (float) std::log2 (f / 1000.0);
            const float coeff = v > sm[k] ? 0.55f : 0.10f;
            sm[k] += (v - sm[k]) * coeff;
        }
    };
    if (analyzerPre) update (proc.preTap, binsPre, smoothPre);
    update (proc.postTap, binsPost, smoothPost);
}

void CurveGraph::buildDisplayPath (const std::vector<float>& bins, juce::Path& line, juce::Path& fill) const
{
    const auto r = plot();
    const int pts = juce::jmax (32, (int) (r.getWidth() / 2.0f));
    const double binHz = proc.getCurrentSampleRate() / estimator.size();
    const int maxBin = (int) bins.size() - 1;
    const double halfBand = std::pow (2.0, 1.0 / 12.0);

    auto yFor = [&] (float db)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (db - kAnalyzerFloorDb) / (kAnalyzerCeilDb - kAnalyzerFloorDb));
        return r.getBottom() - t * r.getHeight();
    };

    for (int j = 0; j < pts; ++j)
    {
        const double f = 20.0 * std::pow (1000.0, (double) j / (pts - 1));
        const double lo = f / halfBand / binHz, hi = f * halfBand / binHz;
        float db;
        if (hi - lo < 1.0)
        {
            const double pos = juce::jlimit (0.0, (double) maxBin - 1.0, f / binHz);
            const int i0 = (int) pos;
            const float t = (float) (pos - i0);
            db = bins[(size_t) i0] * (1.0f - t) + bins[(size_t) i0 + 1] * t;
        }
        else
        {
            const int i0 = juce::jlimit (0, maxBin, (int) std::ceil (lo)), i1 = juce::jlimit (i0, maxBin, (int) std::floor (hi));
            double pw = 0.0;
            for (int i = i0; i <= i1; ++i) pw += std::pow (10.0, bins[(size_t) i] / 10.0);
            db = (float) (10.0 * std::log10 (pw / (i1 - i0 + 1) + 1.0e-12));
        }
        const float x = r.getX() + r.getWidth() * (float) j / (pts - 1);
        const float y = yFor (db);
        if (j == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, r.getBottom()); fill.lineTo (x, y); }
        else { line.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (r.getRight(), r.getBottom());
    fill.closeSubPath();
}

void CurveGraph::captureReference()
{
    reference = smoothPost;
    repaint();
}

void CurveGraph::clearReference()
{
    reference.clear();
    repaint();
}

//==============================================================================
void CurveGraph::paint (juce::Graphics& g)
{
    using namespace palette;
    const auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 10.0f);

    const auto r = plot();
    g.setGradientFill (juce::ColourGradient (bg.brighter (0.06f), r.getX(), r.getY(), bg.darker (0.2f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r.expanded (2.0f), 6.0f);

    curve.set (nodes, *proc.apvts.getRawParameterValue (ids::shape) > 0.5f ? Curve::Shape::Flowing : Curve::Shape::Monotone);

    drawGrid (g);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        drawSpectra (g);
        drawCurve (g);
    }
    drawNodes (g);
    drawBadge (g);
}

void CurveGraph::drawGrid (juce::Graphics& g) const
{
    using namespace palette;
    const auto r = plot();
    g.setFont (SculptLookAndFeel::font (11.0f));

    // vertical (frequency)
    for (double decade = 10.0; decade <= 10000.0; decade *= 10.0)
        for (int m = 1; m <= 9; ++m)
        {
            const double f = decade * m;
            if (f < 20.0 || f > 20000.0) continue;
            const float x = xForFreq (f);
            g.setColour (line.withAlpha (m == 1 ? 0.9f : 0.45f));
            g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        }
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        g.setColour (dim);
        const auto label = f >= 1000.0 ? juce::String (juce::roundToInt (f / 1000.0)) + "k" : juce::String (juce::roundToInt (f));
        g.drawText (label, juce::Rectangle<float> (xForFreq (f) - 20.0f, r.getBottom() + 4.0f, 40.0f, 16.0f).toNearestInt(), juce::Justification::centred);
    }

    // horizontal (gain)
    const double range = rangeDb();
    const int step = range <= 6.0 ? 2 : range <= 12.0 ? 3 : range <= 24.0 ? 6 : 12;
    for (int db = -((int) range / step) * step; db <= (int) range; db += step)
    {
        const float y = yForDb (db);
        g.setColour (db == 0 ? juce::Colour (0xff3a4a63) : line.withAlpha (0.55f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim);
        g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (2.0f, y - 8.0f, kLeftPad - 8.0f, 16.0f).toNearestInt(), juce::Justification::centredRight);
    }
}

void CurveGraph::drawSpectra (juce::Graphics& g) const
{
    using namespace palette;
    if (! analyzerPost) return;

    if (analyzerPre)
    {
        juce::Path line, fill;
        buildDisplayPath (smoothPre, line, fill);
        g.setColour (dim.withAlpha (0.10f));
        g.fillPath (fill);
        g.setColour (dim.withAlpha (0.55f));
        g.strokePath (line, juce::PathStrokeType (1.0f));
    }

    {
        juce::Path line, fill;
        buildDisplayPath (smoothPost, line, fill);
        const auto r = plot();
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.38f), 0.0f, r.getY(), accent.withAlpha (0.02f), 0.0f, r.getBottom(), false));
        g.fillPath (fill);
        g.setColour (accent.withAlpha (0.85f));
        g.strokePath (line, juce::PathStrokeType (1.2f));
    }

    if (! reference.empty())
    {
        juce::Path line, fill;
        buildDisplayPath (reference, line, fill);
        juce::Path dashed;
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.3f).createDashedStroke (dashed, line, dashes, 2);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.fillPath (dashed);
    }
}

void CurveGraph::drawCurve (juce::Graphics& g)
{
    using namespace palette;
    const auto r = plot();
    const int pts = juce::jmax (64, (int) r.getWidth());
    const float y0 = yForDb (0.0);
    const double depth = *proc.apvts.getRawParameterValue (ids::depth);
    const double tilt = *proc.apvts.getRawParameterValue (ids::tilt);
    Shaping sh; sh.depth = depth; sh.tiltDbPerOct = tilt;

    juce::Path line, fill;
    for (int i = 0; i < pts; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (pts - 1);
        const float y = yForDb (totalDb (curve, sh, freqForX (x)));
        if (i == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, y0); fill.lineTo (x, y); }
        else { line.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (r.getRight(), y0);
    fill.closeSubPath();

    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<int> ((int) r.getX(), (int) r.getY(), (int) r.getWidth(), (int) (y0 - r.getY())));
        g.setGradientFill (juce::ColourGradient (boost.withAlpha (0.45f), 0.0f, r.getY(), boost.withAlpha (0.04f), 0.0f, y0, false));
        g.fillPath (fill);
    }
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<int> ((int) r.getX(), (int) y0, (int) r.getWidth(), (int) (r.getBottom() - y0) + 1));
        g.setGradientFill (juce::ColourGradient (cut.withAlpha (0.04f), 0.0f, y0, cut.withAlpha (0.45f), 0.0f, r.getBottom(), false));
        g.fillPath (fill);
    }

    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.strokePath (line, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white);
    g.strokePath (line, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void CurveGraph::drawNodes (juce::Graphics& g) const
{
    using namespace palette;
    const auto r = plot();
    const double depth = *proc.apvts.getRawParameterValue (ids::depth);

    for (int i = 0; i < (int) nodes.size(); ++i)
    {
        const auto& n = nodes[(size_t) i];
        const juce::Point<float> c (xForFreq (n.freq), yForDb (juce::jlimit (-rangeDb(), rangeDb(), depth * n.gainDb)));
        const bool active = i == selected || i == hovered;
        const auto col = n.gainDb > 0.05f ? boost : n.gainDb < -0.05f ? cut : accent;
        const float rad = active ? 8.0f : 6.0f;

        if (active) { g.setColour (col.withAlpha (0.25f)); g.fillEllipse (c.x - 14, c.y - 14, 28, 28); }
        g.setColour (bg);
        g.fillEllipse (c.x - rad - 2, c.y - rad - 2, (rad + 2) * 2, (rad + 2) * 2);
        g.setColour (col);
        g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
        g.setColour (i == selected ? juce::Colours::white : bg.withAlpha (0.8f));
        g.fillEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f);
    }

    const int show = dragging && selected >= 0 ? selected : hovered >= 0 ? hovered : selected;
    if (show >= 0 && show < (int) nodes.size())
    {
        const auto& n = nodes[(size_t) show];
        const auto text = describe (n);
        const float w = SculptLookAndFeel::font (12.0f, true).getStringWidthFloat (text) + 20.0f, h = 24.0f;
        float x = xForFreq (n.freq) - w * 0.5f, y = yForDb (depth * n.gainDb) - 40.0f;
        if (y < r.getY() + 2) y = yForDb (depth * n.gainDb) + 18.0f;
        x = juce::jlimit (r.getX(), r.getRight() - w, x);
        const juce::Rectangle<float> box (x, y, w, h);
        g.setColour (panelHi.withAlpha (0.96f));
        g.fillRoundedRectangle (box, 6.0f);
        g.setColour (line.brighter (0.3f));
        g.drawRoundedRectangle (box, 6.0f, 1.0f);
        g.setColour (juce::Colours::white);
        g.setFont (SculptLookAndFeel::font (12.0f, true));
        g.drawText (text, box.toNearestInt(), juce::Justification::centred);
    }
}

juce::String CurveGraph::describe (const Node& n) const
{
    int cents = 0;
    const char* note = noteName (n.freq, &cents);
    return formatFreq (n.freq) + "   " + (n.gainDb > 0 ? "+" : "") + juce::String (n.gainDb, 1) + " dB   "
         + juce::String (note) + juce::String (noteOctave (n.freq)) + (cents != 0 ? (cents > 0 ? " +" : " ") + juce::String (cents) + "c" : juce::String());
}

void CurveGraph::drawBadge (juce::Graphics& g) const
{
    using namespace palette;
    const double sr = proc.getCurrentSampleRate();
    const int lat = proc.getLatency();
    const auto text = (proc.isMinimumPhase() ? juce::String ("Minimum phase") : juce::String ("Linear phase"))
                    + "   |   " + juce::String (proc.getCurrentTaps()) + " taps   |   "
                    + (lat == 0 ? juce::String ("0 ms latency") : juce::String (1000.0 * lat / sr, 1) + " ms latency");
    const auto font = SculptLookAndFeel::font (11.0f);
    const float w = font.getStringWidthFloat (text) + 18.0f;
    const auto r = plot();
    const juce::Rectangle<float> box (r.getRight() - w - 8.0f, r.getY() + 8.0f, w, 20.0f);
    g.setColour (bg.withAlpha (0.75f));
    g.fillRoundedRectangle (box, 10.0f);
    g.setColour (dim);
    g.setFont (font);
    g.drawText (text, box.toNearestInt(), juce::Justification::centred);
}

//==============================================================================
int CurveGraph::hitNode (juce::Point<float> p) const
{
    const double depth = *proc.apvts.getRawParameterValue (ids::depth);
    int best = -1;
    float bestD = 14.0f;
    for (int i = 0; i < (int) nodes.size(); ++i)
    {
        const juce::Point<float> c (xForFreq (nodes[(size_t) i].freq), yForDb (juce::jlimit (-rangeDb(), rangeDb(), depth * nodes[(size_t) i].gainDb)));
        const float d = c.getDistanceFrom (p);
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

bool CurveGraph::nearCurve (juce::Point<float> p) const
{
    const double depth = *proc.apvts.getRawParameterValue (ids::depth);
    const double tilt = *proc.apvts.getRawParameterValue (ids::tilt);
    Shaping sh; sh.depth = depth; sh.tiltDbPerOct = tilt;
    return std::abs (yForDb (totalDb (curve, sh, freqForX (p.x))) - p.y) < 8.0f;
}

void CurveGraph::commit()
{
    proc.setNodes (nodes);
}

void CurveGraph::removeNode (int index)
{
    if (index < 0 || index >= (int) nodes.size() || nodes.size() <= 1) return;
    proc.beginEdit();
    nodes.erase (nodes.begin() + index);
    selected = hovered = -1;
    commit();
}

void CurveGraph::addNodeAt (double freq, double db)
{
    if ((int) nodes.size() >= kMaxNodes) return;
    // Keep nodes at least ~1/16 octave apart so the spline stays well defined.
    for (auto& n : nodes)
        if (std::abs (std::log2 (freq / n.freq)) < 0.06) return;
    proc.beginEdit();
    nodes.push_back ({ (float) freq, (float) db });
    std::sort (nodes.begin(), nodes.end(), [] (const Node& a, const Node& b) { return a.freq < b.freq; });
    for (int i = 0; i < (int) nodes.size(); ++i)
        if (nodes[(size_t) i].freq == (float) freq) selected = i;
    commit();
}

void CurveGraph::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitNode (e.position);
    if (h != hovered) { hovered = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor
                           : nearCurve (e.position) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void CurveGraph::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void CurveGraph::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (e.mods.isPopupMenu())
    {
        showContextMenu (e, hitNode (e.position));
        return;
    }

    const int h = hitNode (e.position);
    if (h >= 0)
    {
        selected = h;
        dragging = true;
        proc.beginEdit();
        const juce::Point<float> c (xForFreq (nodes[(size_t) h].freq), yForDb (*proc.apvts.getRawParameterValue (ids::depth) * nodes[(size_t) h].gainDb));
        dragOffset = e.position - c;
    }
    else if (nearCurve (e.position) && plot().contains (e.position) && (int) nodes.size() < kMaxNodes)
    {
        // click-drag on the line itself inserts a node
        const double f = freqForX (e.position.x);
        bool tooClose = false;
        for (auto& n : nodes) if (std::abs (std::log2 (f / n.freq)) < 0.06) tooClose = true;
        if (! tooClose)
        {
            proc.beginEdit();
            nodes.push_back ({ (float) f, (float) curveDbAt (f) });
            std::sort (nodes.begin(), nodes.end(), [] (const Node& a, const Node& b) { return a.freq < b.freq; });
            for (int i = 0; i < (int) nodes.size(); ++i) if (nodes[(size_t) i].freq == (float) f) selected = i;
            dragging = true;
            dragOffset = {};
            commit();
        }
    }
    else
    {
        selected = -1;
    }
    repaint();
}

void CurveGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging || selected < 0 || selected >= (int) nodes.size() || e.mods.isPopupMenu()) return;

    auto& n = nodes[(size_t) selected];
    const auto p = e.position - dragOffset;
    const double depth = juce::jmax (0.05, (double) *proc.apvts.getRawParameterValue (ids::depth));
    const bool fine = e.mods.isShiftDown();

    double f = freqForX (p.x);
    double db = dbForY (p.y) / depth;

    if (fine)
    {
        // Shift: the pointer moves the node at 1/10 speed, measured from the mouse-down point
        const auto down = e.getMouseDownPosition().toFloat();
        const auto q = down + (e.position - down) * 0.1f - dragOffset;
        f = freqForX (q.x);
        db = dbForY (q.y) / depth;
    }
    if (e.mods.isAltDown()) f = n.freq;            // Alt: lock frequency
    if (e.mods.isCtrlDown() || e.mods.isCommandDown()) db = n.gainDb; // Ctrl/Cmd: lock gain

    const double lo = selected > 0 ? nodes[(size_t) selected - 1].freq * 1.045 : 20.0;
    const double hi = selected + 1 < (int) nodes.size() ? nodes[(size_t) selected + 1].freq / 1.045 : 20000.0;
    n.freq = (float) juce::jlimit (lo, juce::jmax (lo, hi), f);
    n.gainDb = (float) juce::jlimit (-48.0, 48.0, db);
    commit();
    repaint();
}

void CurveGraph::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    repaint();
}

void CurveGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    const int h = hitNode (e.position);
    if (h >= 0) { removeNode (h); return; }
    if (plot().contains (e.position))
    {
        const double depth = juce::jmax (0.05, (double) *proc.apvts.getRawParameterValue (ids::depth));
        addNodeAt (freqForX (e.position.x), dbForY (e.position.y) / depth);
    }
}

void CurveGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int h = hitNode (e.position);
    if (h < 0) return;
    proc.beginEdit();
    const float step = e.mods.isShiftDown() ? 0.1f : 0.5f;
    nodes[(size_t) h].gainDb = juce::jlimit (-48.0f, 48.0f, nodes[(size_t) h].gainDb + (w.deltaY > 0 ? step : -step));
    selected = h;
    commit();
    repaint();
}

bool CurveGraph::keyPressed (const juce::KeyPress& k)
{
    const bool mod = k.getModifiers().isCommandDown() || k.getModifiers().isCtrlDown();
    if (mod && k.getKeyCode() == 'Z')
    {
        if (k.getModifiers().isShiftDown()) proc.redo(); else proc.undo();
        return true;
    }
    if (mod && k.getKeyCode() == 'Y') { proc.redo(); return true; }

    if (selected < 0 || selected >= (int) nodes.size()) return false;
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { removeNode (selected); return true; }

    const float step = k.getModifiers().isShiftDown() ? 0.1f : 0.5f;
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
    {
        proc.beginEdit();
        nodes[(size_t) selected].gainDb += k == juce::KeyPress::upKey ? step : -step;
        commit();
        return true;
    }
    if (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey)
    {
        proc.beginEdit();
        const double ratio = std::pow (2.0, (k == juce::KeyPress::rightKey ? 1.0 : -1.0) * (k.getModifiers().isShiftDown() ? 1.0 / 48.0 : 1.0 / 12.0));
        nodes[(size_t) selected].freq = (float) juce::jlimit (20.0, 20000.0, nodes[(size_t) selected].freq * ratio);
        commit();
        return true;
    }
    return false;
}

void CurveGraph::showContextMenu (const juce::MouseEvent& e, int nodeIndex)
{
    juce::PopupMenu m;
    const auto pos = e.position;
    if (nodeIndex >= 0)
    {
        m.addItem (1, "Delete node", nodes.size() > 1);
        m.addItem (2, "Set to 0 dB");
        m.addItem (3, "Snap frequency to nearest note");
    }
    else
    {
        m.addItem (4, "Add node here", (int) nodes.size() < kMaxNodes);
    }
    m.addSeparator();
    m.addItem (5, "Flatten curve");
    m.addItem (6, "Invert curve");
    m.addSeparator();
    m.addItem (7, "Undo", proc.canUndo());
    m.addItem (8, "Redo", proc.canRedo());

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (juce::Rectangle<int> ((int) pos.x, (int) pos.y, 1, 1).translated (getScreenX(), getScreenY())),
                     [this, nodeIndex, pos] (int r)
                     {
                         switch (r)
                         {
                             case 1: removeNode (nodeIndex); break;
                             case 2: proc.beginEdit(); nodes[(size_t) nodeIndex].gainDb = 0; commit(); break;
                             case 3: proc.beginEdit(); nodes[(size_t) nodeIndex].freq = (float) juce::jlimit (20.0, 20000.0, snapToNote (nodes[(size_t) nodeIndex].freq)); commit(); break;
                             case 4: addNodeAt (freqForX (pos.x), dbForY (pos.y) / juce::jmax (0.05, (double) *proc.apvts.getRawParameterValue (ids::depth))); break;
                             case 5: proc.resetCurve(); break;
                             case 6: proc.invertCurve(); break;
                             case 7: proc.undo(); break;
                             case 8: proc.redo(); break;
                             default: break;
                         }
                     });
}
