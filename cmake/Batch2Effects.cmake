# SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
# SPDX-License-Identifier: AGPL-3.0-only

# Keep the JUCE transfer unchanged. When observed, measure the actual
# attenuation of both stages before the existing makeup and sample clamp.
set(limiter "${juce_SOURCE_DIR}/modules/juce_dsp/widgets/juce_Limiter.h")
file(READ "${limiter}" content)
if(NOT content MATCHES "simpleDawMinimumGain")
    string(REPLACE "\r\n" "\n" content "${content}")
    set(before [=[    void process (const ProcessContext& context) noexcept]=])
    string(FIND "${content}" "${before}" anchor)
    if(anchor EQUAL -1)
        message(FATAL_ERROR "Batch 2 Limiter requires the pinned JUCE source")
    endif()
    string(REPLACE "${before}" [=[    void process (const ProcessContext& context, SampleType* simpleDawMinimumGain = nullptr) noexcept]=] content "${content}")
    set(before [=[        firstStageCompressor.process (context);

        auto secondContext = ProcessContextReplacing<SampleType> (outputBlock);
        secondStageCompressor.process (secondContext);]=])
    string(FIND "${content}" "${before}" anchor)
    if(anchor EQUAL -1)
        message(FATAL_ERROR "Batch 2 Limiter measurement stages require the pinned JUCE source")
    endif()
    string(REPLACE "${before}" [=[        if (simpleDawMinimumGain != nullptr)
        {
            for (size_t channel = 0; channel < numChannels; ++channel)
            {
                auto* input = inputBlock.getChannelPointer (channel);
                auto* output = outputBlock.getChannelPointer (channel);
                for (size_t i = 0; i < numSamples; ++i)
                {
                    const auto sample = input[i];
                    const auto first = firstStageCompressor.processSample ((int) channel, sample);
                    output[i] = secondStageCompressor.processSample ((int) channel, first);
                    if (std::abs (sample) > (SampleType) 1.0e-9)
                        *simpleDawMinimumGain = std::min (*simpleDawMinimumGain, std::abs (output[i] / sample));
                }
            }
        }
        else
        {
            firstStageCompressor.process (context);
            auto secondContext = ProcessContextReplacing<SampleType> (outputBlock);
            secondStageCompressor.process (secondContext);
        }]=] content "${content}")
    file(WRITE "${limiter}" "${content}")
endif()

# Track EQ retains the original shared filter/curve path. The insert has its
# own audio-owned filters and does not expose the native graph-curve view.
set(eq_header "plugins/effects/tracktion_Equaliser.h")
set(eq_source "plugins/effects/tracktion_Equaliser.cpp")
simpledaw_patch_midi("${eq_header}" [=[    void updateIIRFilters();]=] [=[
protected:
    void useSimpleDawInsertPath() noexcept { simpleDawInsert = true; }

private:
    bool simpleDawInsert = false;
    juce::SingleThreadedIIRFilter insertLow[EQ_CHANS], insertMid1[EQ_CHANS], insertMid2[EQ_CHANS], insertHigh[EQ_CHANS];
    float insertFrequency(float value) const noexcept;
    void updateIIRFilters();
    void updateIIRCoefficients();
    void processWithFilters(const PluginRenderContext&, auto&, auto&, auto&, auto&);]=])
simpledaw_patch_midi("${eq_source}" [=[    const juce::ScopedLock sl (filterLock);

    if (needToUpdateFilters[0])]=] [=[
    if (simpleDawInsert)
        return updateIIRCoefficients();

    const juce::ScopedLock sl (filterLock);
    updateIIRCoefficients();
}

float EqualiserPlugin::insertFrequency(float value) const noexcept
{
    return simpleDawInsert ? std::min(value, lastSampleRate * 0.49f) : value;
}

void EqualiserPlugin::updateIIRCoefficients()
{
    if (needToUpdateFilters[0])]=])
foreach(band IN ITEMS "loFreq,low,insertLow" "midFreq1,mid1,insertMid1" "midFreq2,mid2,insertMid2" "hiFreq,high,insertHigh")
    string(REPLACE "," ";" band "${band}")
    list(GET band 0 freq)
    list(GET band 1 filters)
    list(GET band 2 insert_filters)
    simpledaw_patch_midi("${eq_source}" "lastSampleRate, ${freq}->getCurrentValue()," "lastSampleRate, insertFrequency(${freq}->getCurrentValue()),")
    simpledaw_patch_midi("${eq_source}" "            ${filters}[i].setCoefficients (c);" "            if (simpleDawInsert) ${insert_filters}[i].setCoefficients (c);\n            else ${filters}[i].setCoefficients (c);")
endforeach()
simpledaw_patch_midi("${eq_source}" [=[        high[i].reset();]=] [=[        high[i].reset();
        if (simpleDawInsert)
        {
            insertLow[i].reset();
            insertMid1[i].reset();
            insertMid2[i].reset();
            insertHigh[i].reset();
        }]=])
simpledaw_patch_midi("${eq_source}" [=[        const juce::ScopedLock sl (filterLock);

        updateIIRFilters();

        jassert (fc.bufferStartSample]=] [=[        if (simpleDawInsert)
        {
            const juce::ScopedNoDenormals noDenormals;
            updateIIRCoefficients();
            processWithFilters(fc, insertLow, insertMid1, insertMid2, insertHigh);
        }
        else
        {
            const juce::ScopedLock sl (filterLock);
            updateIIRFilters();
            processWithFilters(fc, low, mid1, mid2, high);
        }
    }
}

void EqualiserPlugin::processWithFilters(const PluginRenderContext& fc,
                                        auto& lowFilters, auto& mid1Filters, auto& mid2Filters, auto& highFilters)
{
        jassert (fc.bufferStartSample]=])
simpledaw_patch_midi("${eq_source}" [=[        addAntiDenormalisationNoise (*fc.destBuffer, fc.bufferStartSample, fc.bufferNumSamples);]=] [=[        if (!simpleDawInsert)
            addAntiDenormalisationNoise (*fc.destBuffer, fc.bufferStartSample, fc.bufferNumSamples);]=])
simpledaw_patch_midi("${eq_source}" "low[i] .processSamples" "lowFilters[i] .processSamples")
foreach(band IN ITEMS mid1 mid2 high)
    simpledaw_patch_midi("${eq_source}" "${band}[i].processSamples" "${band}Filters[i].processSamples")
endforeach()
simpledaw_patch_midi("${eq_source}" [=[            fc.destBuffer->applyGain (fc.bufferStartSample, fc.bufferNumSamples, -1.0f);
    }
}]=] [=[            fc.destBuffer->applyGain (fc.bufferStartSample, fc.bufferNumSamples, -1.0f);
}]=])
simpledaw_patch_midi("${eq_source}" [=[float EqualiserPlugin::getDBGainAtFrequency (float f)
{
    if (curveNeedsUpdating)]=] [=[float EqualiserPlugin::getDBGainAtFrequency (float f)
{
    jassert (!simpleDawInsert); // Only the Inspector uses the graph curve.
    if (simpleDawInsert)
        return 0.0f;

    if (curveNeedsUpdating)]=])
