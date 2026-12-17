#pragma once

#include "Common.h"
#include <array>
#include <atomic>

// Lock-free mono tap the audio thread writes to and the UI reads from.
class AnalyzerTap
{
public:
    static constexpr int kSize = 16384;

    void push (const float* const* channels, int numChannels, int numSamples) noexcept
    {
        int w = writePos.load (std::memory_order_relaxed);
        const float inv = 1.0f / (float) numChannels;
        for (int i = 0; i < numSamples; ++i)
        {
            float s = 0.0f;
            for (int c = 0; c < numChannels; ++c) s += channels[c][i];
            data[(size_t) w].store (s * inv, std::memory_order_relaxed);
            w = (w + 1) & (kSize - 1);
        }
        writePos.store (w, std::memory_order_release);
    }

    void readLatest (float* dest, int count) const noexcept
    {
        int r = (writePos.load (std::memory_order_acquire) - count) & (kSize - 1);
        for (int i = 0; i < count; ++i)
        {
            dest[i] = data[(size_t) r].load (std::memory_order_relaxed);
            r = (r + 1) & (kSize - 1);
        }
    }

private:
    std::array<std::atomic<float>, kSize> data {};
    std::atomic<int> writePos { 0 };
};

class SculptProcessor : public juce::AudioProcessor,
                        private juce::AudioProcessorValueTreeState::Listener,
                        private juce::AsyncUpdater
{
public:
    SculptProcessor();
    ~SculptProcessor() override;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SculptEQ"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Parameters
    juce::AudioProcessorValueTreeState apvts;

    // Curve model (message thread)
    std::vector<sculpt::Node> getNodes() const;
    void setNodes (std::vector<sculpt::Node> nodes);
    void beginEdit();                       // call once before a gesture, records an undo step
    void undo();
    void redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void resetCurve();
    void invertCurve();

    // Presets
    static int getNumFactoryPresets();
    static juce::String getFactoryPresetName (int index);
    void loadFactoryPreset (int index);
    bool savePresetToFile (const juce::File&);
    bool loadPresetFromFile (const juce::File&);

    // A/B compare
    int getActiveSlot() const { return activeSlot; }
    void switchSlot (int slot);

    // Analyzer
    AnalyzerTap preTap, postTap;
    double getCurrentSampleRate() const { return currentSampleRate > 0 ? currentSampleRate : 44100.0; }
    int getLatency() const { return latency.load(); }
    int getCurrentTaps() const { return currentTaps.load(); }
    bool isMinimumPhase() const { return currentMinPhase.load(); }

    juce::ChangeBroadcaster modelChanged;

private:
    void parameterChanged (const juce::String&, float) override;
    void handleAsyncUpdate() override;
    void redesign();
    void processChunk (juce::dsp::AudioBlock<float> block);

    juce::MemoryBlock captureState();
    void restoreState (const void* data, int size);
    void notifyModelChanged();

    // curve model
    mutable juce::CriticalSection nodeLock;
    std::vector<sculpt::Node> nodes;
    std::vector<std::vector<sculpt::Node>> undoStack, redoStack;

    // A/B
    int activeSlot = 0;
    std::array<juce::MemoryBlock, 2> slots;

    // DSP
    juce::dsp::Convolution convolution;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 1 };
    juce::AudioBuffer<float> dryBuffer;
    juce::LinearSmoothedValue<float> outGainSm, mixSm, bypassSm;
    double currentSampleRate = 0.0;
    int maxBlock = 512;
    int numChannelsPrepared = 2;

    std::atomic<int> latency { 0 };
    std::atomic<int> currentTaps { 8192 };
    std::atomic<bool> currentMinPhase { false };
    std::atomic<bool> midSideActive { false };

    std::atomic<float>* pDepth = nullptr;
    std::atomic<float>* pTilt = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pAuto = nullptr;
    std::atomic<float>* pBypass = nullptr;
    std::atomic<float>* pPhase = nullptr;
    std::atomic<float>* pQuality = nullptr;
    std::atomic<float>* pChannels = nullptr;
    std::atomic<float>* pShape = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SculptProcessor)
};
