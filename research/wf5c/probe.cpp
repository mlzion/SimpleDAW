// SPDX-License-Identifier: AGPL-3.0-only
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <numbers>
#include <vector>
#include EFFECT_HEADER

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    constexpr int blockSize = 128, instances = 24, rounds = 600;
    const double rate = 48000;
    std::srand(4);
    std::vector<std::unique_ptr<EFFECT>> amps;
    for (int i = 0; i < instances; ++i)
        amps.push_back(std::make_unique<EFFECT>(nullptr));
    std::array<float, blockSize> input{}, right{}, leftOut{}, rightOut{};
    float* in[] { input.data(), right.data() };
    float* out[] { leftOut.data(), rightOut.data() };
    const auto process = [&](auto& amp) {
        amp.processReplacing(in, out, blockSize);
    };
    const auto tau = 2 * std::numbers::pi;
    std::ofstream samples(argv[1], std::ios::binary);
    auto& amp = *amps.front();
    for (int block = 0; block < 750; ++block)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const int frame = block * blockSize + i;
            const double t = static_cast<double>(frame) / rate;
            if (frame < 48000)
                input[i] = (frame < 24000 ? .024f : .24f) * std::sin(tau * 250 * t);
            else
            {
                const int note = (frame - 48000) / 12000;
                const auto timeInNote = (frame % 12000) / rate;
                const auto f = std::array<double, 4>{82.407, 110, 146.83, 98}[note];
                input[i] = (.14 + .065 * note) * std::exp(-10 * timeInNote)
                    * (std::sin(tau * f * timeInNote) + .3 * std::sin(tau * 2 * f * timeInNote)
                        + .2 * std::sin(tau * 3 * f * timeInNote));
            }
            right[i] = input[i];
        }
        process(amp);
        for (auto value : leftOut)
            if (!std::isfinite(value))
                return 1;
        samples.write(reinterpret_cast<const char*>(leftOut.data()), sizeof(leftOut));
    }

    std::array<double, rounds> times{};
    for (auto& time : times)
    {
        const auto start = std::chrono::steady_clock::now();
        for (auto& item : amps)
            process(*item);
        time = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    }
    std::sort(times.begin(), times.end());
    std::cout << times[rounds * 95 / 100 - 1] << ',' << times.back() << ',' << sizeof(EFFECT) << '\n';
}
