// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <chowdsp_wdf/chowdsp_wdf.h>
#include <math_approx/math_approx.hpp>
using juce::SmoothedValue;
namespace ValueSmoothingTypes = juce::ValueSmoothingTypes;
using juce::jlimit;
namespace wdft = chowdsp::wdft;
