#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Core/Dsp.h"

namespace ids
{
    inline constexpr auto depth     = "depth";
    inline constexpr auto tilt      = "tilt";
    inline constexpr auto outGain   = "outGain";
    inline constexpr auto mix       = "mix";
    inline constexpr auto autoGain  = "autoGain";
    inline constexpr auto bypass    = "bypass";
    inline constexpr auto phase     = "phase";
    inline constexpr auto quality   = "quality";
    inline constexpr auto channels  = "channels";
    inline constexpr auto shape     = "shape";
    inline constexpr auto range     = "range";
    inline constexpr auto analyzer  = "analyzer";
    inline constexpr auto anSlope   = "anSlope";
}

inline const int kTapChoices[] = { 2048, 4096, 8192, 16384, 32768 };
inline const float kRangeChoices[] = { 6.0f, 12.0f, 18.0f, 24.0f, 36.0f };
inline const float kSlopeChoices[] = { 0.0f, 3.0f, 4.5f };
