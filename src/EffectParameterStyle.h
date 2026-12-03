// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

class EffectParameterStyle final : public ju::LookAndFeel_V4
{
public:
    int getSliderThumbRadius(ju::Slider&) override { return 7; }

    void drawLinearSlider(ju::Graphics& g, int x, int y, int width, int height,
                          float position, float, float, ju::Slider::SliderStyle,
                          ju::Slider& slider) override
    {
        auto bar = ju::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                        static_cast<float>(width), static_cast<float>(height))
                       .withSizeKeepingCentre(static_cast<float>(ju::jmin(width, 28)), static_cast<float>(height));
        g.setColour(ju::Colour(0xff161d23));
        g.fillRect(bar);
        const bool bipolar = slider.getMinimum() < 0 && slider.getMaximum() > 0;
        const auto start = bipolar ? slider.getPositionOfValue(0) : bar.getBottom() - 1;
        const auto colour = slider.findColour(ju::Slider::trackColourId);
        g.setColour(colour.withMultipliedAlpha(slider.isEnabled() ? 1.0f : 0.35f));
        g.fillRect(bar.reduced(1, 0).withY(std::min(start, position)).withHeight(std::abs(position - start)));
        g.setColour(slider.hasKeyboardFocus(true) ? ju::Colours::white : ju::Colour(0xff67818f));
        g.drawRect(bar, 1.0f);
        if (bar.getHeight() < 12.0f)
            return;
        const auto handleY = ju::jlimit(bar.getY() + 1.0f, bar.getBottom() - 11.0f, position - 5.0f);
        g.setColour(ju::Colours::white.withMultipliedAlpha(slider.isEnabled() ? 1.0f : 0.45f));
        g.drawRect(bar.reduced(3.0f, 0).withY(handleY).withHeight(10.0f), 1.5f);
    }
};
