// SPDX-License-Identifier: MIT
// Copyright (c) 2016 Airwindows / Chris Johnson.
// Adapted from LeadAmpProc.cpp at 3db867bb543dc19a334e77736873a3010e7ffa97.
// Speaker, cabinet interpolation, noise and dither are excluded.
#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>

namespace airwindows
{
class LeadPreamp
{
public:
    void process(float* left, float* right, int frames, double samplerate, double gain, double tone)
    {
        const auto pi = std::numbers::pi_v<double>;
        const auto B = tone;
        const auto startlevel = gain;
        const auto basstrim = gain / 10.0;
        const auto toneEQ = (B / samplerate) * 22050.0;
        const auto EQ = (basstrim / samplerate) * 22050.0;
        const auto bassfactor = 1.0 - basstrim * basstrim;
        const auto cutoff = std::clamp((15000.0 + B * 10000.0) / samplerate, .001, .49);
        fixF[fix_freq] = fixE[fix_freq] = fixD[fix_freq] = fixC[fix_freq] = fixB[fix_freq] = fixA[fix_freq] = cutoff;

        fixA[fix_reso] = 4.46570214;
        fixB[fix_reso] = 1.51387132;
        fixC[fix_reso] = 0.93979296;
        fixD[fix_reso] = 0.70710678;
        fixE[fix_reso] = 0.52972649;
        fixF[fix_reso] = 0.50316379;

        double K = tan(pi * fixA[fix_freq]); //lowpass
        double norm = 1.0 / (1.0 + K / fixA[fix_reso] + K * K);
        fixA[fix_a0] = K * K * norm;
        fixA[fix_a1] = 2.0 * fixA[fix_a0];
        fixA[fix_a2] = fixA[fix_a0];
        fixA[fix_b1] = 2.0 * (K * K - 1.0) * norm;
        fixA[fix_b2] = (1.0 - K / fixA[fix_reso] + K * K) * norm;

        K = tan(pi * fixB[fix_freq]);
        norm = 1.0 / (1.0 + K / fixB[fix_reso] + K * K);
        fixB[fix_a0] = K * K * norm;
        fixB[fix_a1] = 2.0 * fixB[fix_a0];
        fixB[fix_a2] = fixB[fix_a0];
        fixB[fix_b1] = 2.0 * (K * K - 1.0) * norm;
        fixB[fix_b2] = (1.0 - K / fixB[fix_reso] + K * K) * norm;

        K = tan(pi * fixC[fix_freq]);
        norm = 1.0 / (1.0 + K / fixC[fix_reso] + K * K);
        fixC[fix_a0] = K * K * norm;
        fixC[fix_a1] = 2.0 * fixC[fix_a0];
        fixC[fix_a2] = fixC[fix_a0];
        fixC[fix_b1] = 2.0 * (K * K - 1.0) * norm;
        fixC[fix_b2] = (1.0 - K / fixC[fix_reso] + K * K) * norm;

        K = tan(pi * fixD[fix_freq]);
        norm = 1.0 / (1.0 + K / fixD[fix_reso] + K * K);
        fixD[fix_a0] = K * K * norm;
        fixD[fix_a1] = 2.0 * fixD[fix_a0];
        fixD[fix_a2] = fixD[fix_a0];
        fixD[fix_b1] = 2.0 * (K * K - 1.0) * norm;
        fixD[fix_b2] = (1.0 - K / fixD[fix_reso] + K * K) * norm;

        K = tan(pi * fixE[fix_freq]);
        norm = 1.0 / (1.0 + K / fixE[fix_reso] + K * K);
        fixE[fix_a0] = K * K * norm;
        fixE[fix_a1] = 2.0 * fixE[fix_a0];
        fixE[fix_a2] = fixE[fix_a0];
        fixE[fix_b1] = 2.0 * (K * K - 1.0) * norm;
        fixE[fix_b2] = (1.0 - K / fixE[fix_reso] + K * K) * norm;

        K = tan(pi * fixF[fix_freq]);
        norm = 1.0 / (1.0 + K / fixF[fix_reso] + K * K);
        fixF[fix_a0] = K * K * norm;
        fixF[fix_a1] = 2.0 * fixF[fix_a0];
        fixF[fix_a2] = fixF[fix_a0];
        fixF[fix_b1] = 2.0 * (K * K - 1.0) * norm;
        fixF[fix_b2] = (1.0 - K / fixF[fix_reso] + K * K) * norm;

        for (int sample = 0; sample < frames; ++sample)
        {
            double inputSampleL = left[sample];
            double inputSampleR = right[sample];
            double outSample = (inputSampleL * fixA[fix_a0]) + fixA[fix_sL1];
            fixA[fix_sL1] = (inputSampleL * fixA[fix_a1]) - (outSample * fixA[fix_b1]) + fixA[fix_sL2];
            fixA[fix_sL2] = (inputSampleL * fixA[fix_a2]) - (outSample * fixA[fix_b2]);
            inputSampleL = outSample; //fixed biquad filtering ultrasonics
            outSample = (inputSampleR * fixA[fix_a0]) + fixA[fix_sR1];
            fixA[fix_sR1] = (inputSampleR * fixA[fix_a1]) - (outSample * fixA[fix_b1]) + fixA[fix_sR2];
            fixA[fix_sR2] = (inputSampleR * fixA[fix_a2]) - (outSample * fixA[fix_b2]);
            inputSampleR = outSample; //fixed biquad filtering ultrasonics

            double basscutL = 0.99;
            //we're going to be shifting this as the stages progress
            double inputlevelL = startlevel;
            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleAL = (iirSampleAL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleAL*basscutL);
            //highpass
            double bridgerectifier = fabs(inputSampleL);
            if (bridgerectifier > 1.57079633) bridgerectifier = 1.57079633;
            bridgerectifier = sin(bridgerectifier);
            if (inputSampleL > 0.0) inputSampleL = bridgerectifier;
            else inputSampleL = -bridgerectifier;
            //overdrive
            bridgerectifier = (smoothAL + inputSampleL);
            smoothAL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            double basscutR = 0.99;
            //we're going to be shifting this as the stages progress
            double inputlevelR = startlevel;
            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleAR = (iirSampleAR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleAR*basscutR);
            //highpass
            bridgerectifier = fabs(inputSampleR);
            if (bridgerectifier > 1.57079633) bridgerectifier = 1.57079633;
            bridgerectifier = sin(bridgerectifier);
            if (inputSampleR > 0.0) inputSampleR = bridgerectifier;
            else inputSampleR = -bridgerectifier;
            //overdrive
            bridgerectifier = (smoothAR + inputSampleR);
            smoothAR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            outSample = (inputSampleL * fixB[fix_a0]) + fixB[fix_sL1];
            fixB[fix_sL1] = (inputSampleL * fixB[fix_a1]) - (outSample * fixB[fix_b1]) + fixB[fix_sL2];
            fixB[fix_sL2] = (inputSampleL * fixB[fix_a2]) - (outSample * fixB[fix_b2]);
            inputSampleL = outSample; //fixed biquad filtering ultrasonics
            outSample = (inputSampleR * fixB[fix_a0]) + fixB[fix_sR1];
            fixB[fix_sR1] = (inputSampleR * fixB[fix_a1]) - (outSample * fixB[fix_b1]) + fixB[fix_sR2];
            fixB[fix_sR2] = (inputSampleR * fixB[fix_a2]) - (outSample * fixB[fix_b2]);
            inputSampleR = outSample; //fixed biquad filtering ultrasonics

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleBL = (iirSampleBL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleBL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothBL + inputSampleL);
            smoothBL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleBR = (iirSampleBR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleBR*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothBR + inputSampleR);
            smoothBR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            outSample = (inputSampleL * fixC[fix_a0]) + fixC[fix_sL1];
            fixC[fix_sL1] = (inputSampleL * fixC[fix_a1]) - (outSample * fixC[fix_b1]) + fixC[fix_sL2];
            fixC[fix_sL2] = (inputSampleL * fixC[fix_a2]) - (outSample * fixC[fix_b2]);
            inputSampleL = outSample; //fixed biquad filtering ultrasonics
            outSample = (inputSampleR * fixC[fix_a0]) + fixC[fix_sR1];
            fixC[fix_sR1] = (inputSampleR * fixC[fix_a1]) - (outSample * fixC[fix_b1]) + fixC[fix_sR2];
            fixC[fix_sR2] = (inputSampleR * fixC[fix_a2]) - (outSample * fixC[fix_b2]);
            inputSampleR = outSample; //fixed biquad filtering ultrasonics

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleCL = (iirSampleCL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleCL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothCL + inputSampleL);
            smoothCL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleCR = (iirSampleCR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleCR*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothCR + inputSampleR);
            smoothCR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleDL = (iirSampleDL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleDL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothDL + inputSampleL);
            smoothDL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleDR = (iirSampleDR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleDR*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothDR + inputSampleR);
            smoothDR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            outSample = (inputSampleL * fixD[fix_a0]) + fixD[fix_sL1];
            fixD[fix_sL1] = (inputSampleL * fixD[fix_a1]) - (outSample * fixD[fix_b1]) + fixD[fix_sL2];
            fixD[fix_sL2] = (inputSampleL * fixD[fix_a2]) - (outSample * fixD[fix_b2]);
            inputSampleL = outSample; //fixed biquad filtering ultrasonics
            outSample = (inputSampleR * fixD[fix_a0]) + fixD[fix_sR1];
            fixD[fix_sR1] = (inputSampleR * fixD[fix_a1]) - (outSample * fixD[fix_b1]) + fixD[fix_sR2];
            fixD[fix_sR2] = (inputSampleR * fixD[fix_a2]) - (outSample * fixD[fix_b2]);
            inputSampleR = outSample; //fixed biquad filtering ultrasonics

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleEL = (iirSampleEL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleEL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothEL + inputSampleL);
            smoothEL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleER = (iirSampleER * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleER*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothER + inputSampleR);
            smoothER = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleFL = (iirSampleFL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleFL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothFL + inputSampleL);
            smoothFL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleFR = (iirSampleFR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleFR*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothFR + inputSampleR);
            smoothFR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            outSample = (inputSampleL * fixE[fix_a0]) + fixE[fix_sL1];
            fixE[fix_sL1] = (inputSampleL * fixE[fix_a1]) - (outSample * fixE[fix_b1]) + fixE[fix_sL2];
            fixE[fix_sL2] = (inputSampleL * fixE[fix_a2]) - (outSample * fixE[fix_b2]);
            inputSampleL = outSample; //fixed biquad filtering ultrasonics
            outSample = (inputSampleR * fixE[fix_a0]) + fixE[fix_sR1];
            fixE[fix_sR1] = (inputSampleR * fixE[fix_a1]) - (outSample * fixE[fix_b1]) + fixE[fix_sR2];
            fixE[fix_sR2] = (inputSampleR * fixE[fix_a2]) - (outSample * fixE[fix_b2]);
            inputSampleR = outSample; //fixed biquad filtering ultrasonics

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleGL = (iirSampleGL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleGL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothGL + inputSampleL);
            smoothGL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleGR = (iirSampleGR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleGR*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothGR + inputSampleR);
            smoothGR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleHL = (iirSampleHL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleHL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothHL + inputSampleL);
            smoothHL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleHR = (iirSampleHR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleHR*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothHR + inputSampleR);
            smoothHR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            outSample = (inputSampleL * fixF[fix_a0]) + fixF[fix_sL1];
            fixF[fix_sL1] = (inputSampleL * fixF[fix_a1]) - (outSample * fixF[fix_b1]) + fixF[fix_sL2];
            fixF[fix_sL2] = (inputSampleL * fixF[fix_a2]) - (outSample * fixF[fix_b2]);
            inputSampleL = outSample; //fixed biquad filtering ultrasonics
            outSample = (inputSampleR * fixF[fix_a0]) + fixF[fix_sR1];
            fixF[fix_sR1] = (inputSampleR * fixF[fix_a1]) - (outSample * fixF[fix_b1]) + fixF[fix_sR2];
            fixF[fix_sR2] = (inputSampleR * fixF[fix_a2]) - (outSample * fixF[fix_b2]);
            inputSampleR = outSample; //fixed biquad filtering ultrasonics

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleIL = (iirSampleIL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleIL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothIL + inputSampleL);
            smoothIL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleIR = (iirSampleIR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleIR*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothIR + inputSampleR);
            smoothIR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleJL = (iirSampleJL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleJL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothJL + inputSampleL);
            smoothJL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleJR = (iirSampleJR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleJR*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothJR + inputSampleR);
            smoothJR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleL *= inputlevelL;
            inputlevelL = ((inputlevelL * 7.0)+1.0)/8.0;
            iirSampleKL = (iirSampleKL * (1.0 - EQ)) + (inputSampleL * EQ);
            basscutL *= bassfactor;
            inputSampleL = inputSampleL - (iirSampleKL*basscutL);
            //highpass
            if (inputSampleL > 1.57079633) inputSampleL = 1.57079633;
            if (inputSampleL < -1.57079633) inputSampleL = -1.57079633;
            inputSampleL = sin(inputSampleL);
            //overdrive
            bridgerectifier = (smoothKL + inputSampleL);
            smoothKL = inputSampleL;
            inputSampleL = bridgerectifier;
            //two-sample averaging lowpass

            inputSampleR *= inputlevelR;
            inputlevelR = ((inputlevelR * 7.0)+1.0)/8.0;
            iirSampleKR = (iirSampleKR * (1.0 - EQ)) + (inputSampleR * EQ);
            basscutR *= bassfactor;
            inputSampleR = inputSampleR - (iirSampleKR*basscutR);
            //highpass
            if (inputSampleR > 1.57079633) inputSampleR = 1.57079633;
            if (inputSampleR < -1.57079633) inputSampleR = -1.57079633;
            inputSampleR = sin(inputSampleR);
            //overdrive
            bridgerectifier = (smoothKR + inputSampleR);
            smoothKR = inputSampleR;
            inputSampleR = bridgerectifier;
            //two-sample averaging lowpass

            iirLowpassL = (iirLowpassL * (1.0 - toneEQ)) + (inputSampleL * toneEQ);
            inputSampleL = iirLowpassL;
            //lowpass. The only one of this type.

            iirLowpassR = (iirLowpassR * (1.0 - toneEQ)) + (inputSampleR * toneEQ);
            inputSampleR = iirLowpassR;
            //lowpass. The only one of this type.

            left[sample] = static_cast<float>(inputSampleL);
            right[sample] = static_cast<float>(inputSampleR);
        }
    }
private:
    enum { fix_freq, fix_reso, fix_a0, fix_a1, fix_a2, fix_b1, fix_b2, fix_sL1, fix_sL2, fix_sR1, fix_sR2, fix_total };
    double fixA[fix_total]{}, fixB[fix_total]{}, fixC[fix_total]{}, fixD[fix_total]{}, fixE[fix_total]{}, fixF[fix_total]{};
    double iirLowpassL = 0;
    double iirLowpassR = 0;
    double iirSampleAL = 0;
    double iirSampleAR = 0;
    double iirSampleBL = 0;
    double iirSampleBR = 0;
    double iirSampleCL = 0;
    double iirSampleCR = 0;
    double iirSampleDL = 0;
    double iirSampleDR = 0;
    double iirSampleEL = 0;
    double iirSampleER = 0;
    double iirSampleFL = 0;
    double iirSampleFR = 0;
    double iirSampleGL = 0;
    double iirSampleGR = 0;
    double iirSampleHL = 0;
    double iirSampleHR = 0;
    double iirSampleIL = 0;
    double iirSampleIR = 0;
    double iirSampleJL = 0;
    double iirSampleJR = 0;
    double iirSampleKL = 0;
    double iirSampleKR = 0;
    double smoothAL = 0;
    double smoothAR = 0;
    double smoothBL = 0;
    double smoothBR = 0;
    double smoothCL = 0;
    double smoothCR = 0;
    double smoothDL = 0;
    double smoothDR = 0;
    double smoothEL = 0;
    double smoothER = 0;
    double smoothFL = 0;
    double smoothFR = 0;
    double smoothGL = 0;
    double smoothGR = 0;
    double smoothHL = 0;
    double smoothHR = 0;
    double smoothIL = 0;
    double smoothIR = 0;
    double smoothJL = 0;
    double smoothJR = 0;
    double smoothKL = 0;
    double smoothKR = 0;
};
}
