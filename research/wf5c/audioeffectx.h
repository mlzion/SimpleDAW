// Minimal headless compile adapter. No Steinberg SDK or plug-in host.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using VstInt32 = int32_t;
using audioMasterCallback = void*;
using VstPlugCategory = int;
inline constexpr int kPlugCategEffect = 1, kVstMaxProgNameLen = 64, kVstMaxProductStrLen = 64,
    kVstMaxVendorStrLen = 64, kVstMaxParamStrLen = 32, kVstMaxEffectNameLen = 64;
struct AudioEffect
{
    virtual ~AudioEffect() = default;
};
struct AudioEffectX : AudioEffect
{
    AudioEffectX(audioMasterCallback, int, int) {}
    double getSampleRate() const { return rate; }
    void setNumInputs(int) {}
    void setNumOutputs(int) {}
    void setUniqueID(unsigned long) {}
    void canProcessReplacing() {}
    void canDoubleReplacing() {}
    void programsAreChunks(bool) {}
    double rate = 48000;
};
inline void vst_strncpy(char* dest, const char* src, int n)
{
    std::snprintf(dest, n + 1, "%s", src);
}
inline void float2string(float value, char* dest, int n)
{
    std::snprintf(dest, n + 1, "%.3g", value);
}
