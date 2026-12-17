#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace sculpt;

namespace
{
struct FactoryPreset { const char* name; std::vector<Node> nodes; };

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        { "Init (flat)",        { { 60, 0 }, { 250, 0 }, { 1000, 0 }, { 4000, 0 }, { 12000, 0 } } },
        { "Voice - Streaming Mic", { { 20, -36 }, { 70, -14 }, { 110, -4 }, { 250, -2.5f }, { 500, -1 }, { 1000, 0 }, { 3200, 2.5f }, { 5500, 2 }, { 9000, -1 }, { 14000, 1.5f } } },
        { "Air and Warmth",   { { 60, 2 }, { 200, 1 }, { 1000, 0 }, { 5000, 0.5f }, { 12000, 3.5f }, { 18000, 4 } } },
        { "Vocal Presence",     { { 70, -9 }, { 120, -3 }, { 320, -2 }, { 1000, 0 }, { 3200, 3 }, { 5500, 2.5f }, { 12000, 2 } } },
        { "Smile",              { { 50, 4 }, { 200, 0.5f }, { 1000, -2 }, { 4000, 0.5f }, { 12000, 4 } } },
        { "Low-End Weight",     { { 35, 3 }, { 60, 5 }, { 100, 3 }, { 250, -2 }, { 600, 0 }, { 4000, 0 } } },
        { "Mud Cut",            { { 100, 0 }, { 250, -4 }, { 420, -3 }, { 800, 0 }, { 4000, 0 } } },
        { "Tame the Harsh",     { { 1000, 0 }, { 2200, -1 }, { 3200, -3.5f }, { 4600, -2 }, { 8000, -1 }, { 14000, 0 } } },
        { "Dark Tilt",          { { 40, 6 }, { 1000, 0 }, { 16000, -8 } } },
        { "Bright Tilt",        { { 40, -6 }, { 1000, 0 }, { 16000, 8 } } },
        { "Rumble Filter",      { { 20, -36 }, { 32, -14 }, { 48, -3 }, { 80, 0 }, { 1000, 0 } } },
        { "Telephone",          { { 80, -36 }, { 300, -3 }, { 1200, 4 }, { 3000, 1 }, { 4500, -18 }, { 8000, -36 } } },
    };
    return presets;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    auto dbText = [] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; };
    auto dbParse = [] (const String& t) { return t.retainCharacters ("-+.0123456789").getFloatValue(); };

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::depth, 1 }, "Depth",
            NormalisableRange<float> (0.0f, 2.0f, 0.01f), 1.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; })
                                           .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("0123456789.").getFloatValue() / 100.0f; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::tilt, 1 }, "Tilt",
            NormalisableRange<float> (-1.5f, 1.5f, 0.01f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 2) + " dB/oct"; })
                                           .withValueFromStringFunction (dbParse)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::outGain, 1 }, "Output",
            NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (dbText).withValueFromStringFunction (dbParse)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::mix, 1 }, "Mix",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; })
                                           .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("0123456789.").getFloatValue() / 100.0f; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::autoGain, 1 }, "Auto Gain", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::phase, 1 }, "Phase", StringArray { "Linear", "Minimum" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::quality, 1 }, "Resolution",
            StringArray { "2048 taps", "4096 taps", "8192 taps", "16384 taps", "32768 taps" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::channels, 1 }, "Channels", StringArray { "Stereo", "Mid only", "Side only" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::shape, 1 }, "Curve Shape", StringArray { "Monotone", "Flowing" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::range, 1 }, "Display Range",
            StringArray { "6 dB", "12 dB", "18 dB", "24 dB", "36 dB" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::analyzer, 1 }, "Analyzer", StringArray { "Off", "Post", "Pre + Post" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::anSlope, 1 }, "Analyzer Slope", StringArray { "0 dB/oct", "3 dB/oct", "4.5 dB/oct" }, 2));
    return l;
}

const juce::StringArray& redesignParams()
{
    static const juce::StringArray p { ids::depth, ids::tilt, ids::autoGain, ids::phase, ids::quality, ids::channels, ids::shape };
    return p;
}
} // namespace

//==============================================================================
SculptProcessor::SculptProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SCULPT", createLayout())
{
    pDepth = apvts.getRawParameterValue (ids::depth);
    pTilt = apvts.getRawParameterValue (ids::tilt);
    pOut = apvts.getRawParameterValue (ids::outGain);
    pMix = apvts.getRawParameterValue (ids::mix);
    pAuto = apvts.getRawParameterValue (ids::autoGain);
    pBypass = apvts.getRawParameterValue (ids::bypass);
    pPhase = apvts.getRawParameterValue (ids::phase);
    pQuality = apvts.getRawParameterValue (ids::quality);
    pChannels = apvts.getRawParameterValue (ids::channels);
    pShape = apvts.getRawParameterValue (ids::shape);

    nodes = factoryPresets()[0].nodes;

    for (auto& id : redesignParams())
        apvts.addParameterListener (id, this);

    slots[0] = captureState();
}

SculptProcessor::~SculptProcessor()
{
    cancelPendingUpdate();
    for (auto& id : redesignParams())
        apvts.removeParameterListener (id, this);
}

bool SculptProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono());
}

void SculptProcessor::parameterChanged (const juce::String&, float)
{
    triggerAsyncUpdate();
}

void SculptProcessor::handleAsyncUpdate()
{
    redesign();
    notifyModelChanged();
}

void SculptProcessor::notifyModelChanged()
{
    modelChanged.sendChangeMessage();
}

//==============================================================================
void SculptProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    maxBlock = juce::jmax (1, samplesPerBlock);
    numChannelsPrepared = juce::jmax (1, getTotalNumOutputChannels());

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, (juce::uint32) numChannelsPrepared };
    convolution.prepare (spec);
    dryDelay.setMaximumDelayInSamples (kTapChoices[4] / 2 + 8);
    dryDelay.prepare (spec);
    dryBuffer.setSize (numChannelsPrepared, maxBlock, false, false, true);

    outGainSm.reset (sampleRate, 0.03);
    mixSm.reset (sampleRate, 0.03);
    bypassSm.reset (sampleRate, 0.03);
    outGainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    mixSm.setCurrentAndTargetValue (pMix->load());
    bypassSm.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);

    redesign();
    notifyModelChanged();
}

void SculptProcessor::redesign()
{
    const double sr = getCurrentSampleRate();

    Curve curve;
    curve.set (getNodes(), pShape->load() > 0.5f ? Curve::Shape::Flowing : Curve::Shape::Monotone);

    DesignSpec spec;
    spec.taps = kTapChoices[juce::jlimit (0, 4, (int) pQuality->load())];
    spec.sampleRate = sr;
    spec.minimumPhase = pPhase->load() > 0.5f;
    spec.shaping.depth = pDepth->load();
    spec.shaping.tiltDbPerOct = pTilt->load();
    spec.autoGain = pAuto->load() > 0.5f;

    const auto result = designIR (curve, spec);
    const int numCh = juce::jmax (1, numChannelsPrepared);
    const int mode = juce::jlimit (0, 2, (int) pChannels->load()); // 0 stereo, 1 mid, 2 side

    juce::AudioBuffer<float> ir (numCh, spec.taps);
    ir.clear();
    for (int c = 0; c < numCh; ++c)
    {
        const bool filtered = numCh == 1 || mode == 0 || (mode == 1 && c == 0) || (mode == 2 && c == 1);
        if (filtered)
            juce::FloatVectorOperations::copy (ir.getWritePointer (c), result.ir.data(), spec.taps);
        else
            ir.setSample (c, result.latencySamples, 1.0f); // pass-through, delayed to match
    }

    midSideActive.store (numCh == 2 && mode != 0);
    currentTaps.store (spec.taps);
    currentMinPhase.store (spec.minimumPhase);
    latency.store (result.latencySamples);
    setLatencySamples (result.latencySamples);

    convolution.loadImpulseResponse (std::move (ir), sr,
                                     numCh == 2 ? juce::dsp::Convolution::Stereo::yes : juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::no,
                                     juce::dsp::Convolution::Normalise::no);
}

//==============================================================================
void SculptProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), numChannelsPrepared);
    for (int c = numCh; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    outGainSm.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    mixSm.setTargetValue (pMix->load());
    bypassSm.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);

    juce::dsp::AudioBlock<float> whole (buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) buffer.getNumSamples());
    for (size_t pos = 0; pos < whole.getNumSamples(); pos += (size_t) maxBlock)
    {
        const auto len = juce::jmin ((size_t) maxBlock, whole.getNumSamples() - pos);
        processChunk (whole.getSubBlock (pos, len));
    }
}

void SculptProcessor::processChunk (juce::dsp::AudioBlock<float> block)
{
    const int n = (int) block.getNumSamples();
    const int numCh = (int) block.getNumChannels();

    const float* chPtrs[2] = { block.getChannelPointer (0), numCh > 1 ? block.getChannelPointer (1) : nullptr };
    preTap.push (chPtrs, juce::jmin (numCh, 2), n);

    // Delay-compensated dry copy for bypass / mix
    for (int c = 0; c < numCh; ++c)
        juce::FloatVectorOperations::copy (dryBuffer.getWritePointer (c), block.getChannelPointer ((size_t) c), n);
    dryDelay.setDelay ((float) latency.load());
    {
        juce::dsp::AudioBlock<float> dryBlock (dryBuffer);
        auto sub = dryBlock.getSubBlock (0, (size_t) n).getSubsetChannelBlock (0, (size_t) numCh);
        dryDelay.process (juce::dsp::ProcessContextReplacing<float> (sub));
    }

    const bool ms = midSideActive.load() && numCh == 2;
    if (ms)
    {
        auto* l = block.getChannelPointer (0);
        auto* r = block.getChannelPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]);
            l[i] = m; r[i] = s;
        }
    }

    convolution.process (juce::dsp::ProcessContextReplacing<float> (block));

    if (ms)
    {
        auto* l = block.getChannelPointer (0);
        auto* r = block.getChannelPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float m = l[i], s = r[i];
            l[i] = m + s; r[i] = m - s;
        }
    }

    for (int i = 0; i < n; ++i)
    {
        const float g = outGainSm.getNextValue();
        const float mix = mixSm.getNextValue();
        const float byp = bypassSm.getNextValue();
        for (int c = 0; c < numCh; ++c)
        {
            auto* wet = block.getChannelPointer ((size_t) c);
            const float dry = dryBuffer.getSample (c, i);
            const float processed = (wet[i] * mix + dry * (1.0f - mix)) * g;
            wet[i] = processed + (dry - processed) * byp;
        }
    }

    postTap.push (chPtrs, juce::jmin (numCh, 2), n);
}

//==============================================================================
std::vector<Node> SculptProcessor::getNodes() const
{
    const juce::ScopedLock sl (nodeLock);
    return nodes;
}

void SculptProcessor::setNodes (std::vector<Node> n)
{
    for (auto& nd : n)
    {
        nd.freq = juce::jlimit (20.0f, 20000.0f, nd.freq);
        nd.gainDb = juce::jlimit (-60.0f, 60.0f, nd.gainDb);
    }
    std::sort (n.begin(), n.end(), [] (const Node& a, const Node& b) { return a.freq < b.freq; });
    if ((int) n.size() > kMaxNodes) n.resize ((size_t) kMaxNodes);
    {
        const juce::ScopedLock sl (nodeLock);
        nodes = std::move (n);
    }
    triggerAsyncUpdate();
}

void SculptProcessor::beginEdit()
{
    undoStack.push_back (getNodes());
    if (undoStack.size() > 200) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void SculptProcessor::undo()
{
    if (undoStack.empty()) return;
    redoStack.push_back (getNodes());
    auto prev = std::move (undoStack.back());
    undoStack.pop_back();
    setNodes (std::move (prev));
}

void SculptProcessor::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back (getNodes());
    auto next = std::move (redoStack.back());
    redoStack.pop_back();
    setNodes (std::move (next));
}

void SculptProcessor::resetCurve()
{
    beginEdit();
    auto n = getNodes();
    for (auto& nd : n) nd.gainDb = 0.0f;
    setNodes (std::move (n));
}

void SculptProcessor::invertCurve()
{
    beginEdit();
    auto n = getNodes();
    for (auto& nd : n) nd.gainDb = -nd.gainDb;
    setNodes (std::move (n));
}

//==============================================================================
int SculptProcessor::getNumFactoryPresets() { return (int) factoryPresets().size(); }
juce::String SculptProcessor::getFactoryPresetName (int i) { return factoryPresets()[(size_t) juce::jlimit (0, getNumFactoryPresets() - 1, i)].name; }

void SculptProcessor::loadFactoryPreset (int index)
{
    if (index < 0 || index >= getNumFactoryPresets()) return;
    beginEdit();
    setNodes (factoryPresets()[(size_t) index].nodes);
}

juce::MemoryBlock SculptProcessor::captureState()
{
    juce::MemoryBlock mb;
    getStateInformation (mb);
    return mb;
}

void SculptProcessor::restoreState (const void* data, int size)
{
    setStateInformation (data, size);
}

void SculptProcessor::switchSlot (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == activeSlot) return;
    slots[(size_t) activeSlot] = captureState();
    activeSlot = slot;
    if (slots[(size_t) slot].getSize() == 0)
        slots[(size_t) slot] = slots[(size_t) (1 - slot)];
    restoreState (slots[(size_t) slot].getData(), (int) slots[(size_t) slot].getSize());
}

bool SculptProcessor::savePresetToFile (const juce::File& f)
{
    auto mb = captureState();
    if (auto xml = getXmlFromBinary (mb.getData(), (int) mb.getSize()))
        return xml->writeTo (f.withFileExtension ("sculpt"));
    return false;
}

bool SculptProcessor::loadPresetFromFile (const juce::File& f)
{
    if (auto xml = juce::XmlDocument::parse (f))
    {
        if (! xml->hasTagName ("SCULPT")) return false;
        beginEdit();
        juce::MemoryBlock mb;
        copyXmlToBinary (*xml, mb);
        setStateInformation (mb.getData(), (int) mb.getSize());
        return true;
    }
    return false;
}

//==============================================================================
void SculptProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    auto* curve = xml->createNewChildElement ("CURVE");
    for (auto& n : getNodes())
    {
        auto* e = curve->createNewChildElement ("N");
        e->setAttribute ("f", (double) n.freq);
        e->setAttribute ("g", (double) n.gainDb);
    }
    copyXmlToBinary (*xml, dest);
}

void SculptProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, size));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    std::vector<Node> loaded;
    bool haveCurve = false;
    if (auto* curve = xml->getChildByName ("CURVE"))
    {
        haveCurve = true;
        for (auto* e : curve->getChildIterator())
            loaded.push_back ({ (float) e->getDoubleAttribute ("f", 1000.0), (float) e->getDoubleAttribute ("g", 0.0) });
        xml->removeChildElement (curve, true);
    }

    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    if (haveCurve) setNodes (std::move (loaded));
    triggerAsyncUpdate();
}

juce::AudioProcessorEditor* SculptProcessor::createEditor()
{
    return new SculptEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SculptProcessor();
}
