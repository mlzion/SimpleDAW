// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

class EffectParameterStyle final : public ju::LookAndFeel_V4
{
public:
    explicit EffectParameterStyle(bool filledThumbIn = false) : filledThumb(filledThumbIn) {}

    static ju::Colour automationPulse()
    {
        const float phase = static_cast<float>(ju::Time::getMillisecondCounter() % 1200) / 1200.0f;
        return ju::Colour(0xffffb329).withAlpha(0.68f + 0.32f * std::cos(ju::MathConstants<float>::twoPi * phase));
    }

    static void setAutomationDot(ju::Slider& slider, std::optional<double> value)
    {
        auto& properties = slider.getProperties();
        if (value ? properties.set("automationDot", *value) : properties.remove("automationDot"))
            slider.repaint();
    }

    int getSliderThumbRadius(ju::Slider&) override { return 7; }

    ju::Slider::SliderLayout getSliderLayout(ju::Slider& slider) override
    {
        auto layout = ju::LookAndFeel_V4::getSliderLayout(slider);
        if (hasInlineTitle(slider))
            layout.sliderBounds.removeFromLeft(titleWidth(layout.sliderBounds.getWidth()));
        return layout;
    }

    void drawLinearSlider(ju::Graphics& g, int x, int y, int width, int height,
                          float position, float, float, ju::Slider::SliderStyle,
                          ju::Slider& slider) override
    {
        const bool vertical = slider.isVertical();
        const auto bounds = ju::Rectangle<int>(x, y, width, height);
        if (hasInlineTitle(slider))
        {
            const auto labelBounds = bounds.withX(2).withWidth(std::max(0, x - 4));
            g.setColour(slider.isEnabled() ? ju::Colours::white : ju::Colours::lightgrey);
            g.setFont(ju::FontOptions(12.0f));
            g.drawFittedText(slider.getName(), labelBounds, ju::Justification::centredLeft, 1, 0.65f);
        }

        const auto thickness = static_cast<int>(slider.getProperties().getWithDefault("horizontalBarThickness", 24));
        const auto bar = bounds.toFloat().withSizeKeepingCentre(
            static_cast<float>(vertical ? ju::jmin(width, 28) : width),
            static_cast<float>(vertical ? height : ju::jmin(height, thickness)));
        if (bar.isEmpty())
            return;
        const auto run = [bar, vertical](float start, float length, float inset) {
            return vertical ? bar.reduced(inset, 0).withY(start).withHeight(length)
                            : bar.reduced(0, inset).withX(start).withWidth(length);
        };
        const bool bipolar = slider.getMinimum() < 0 && slider.getMaximum() > 0
            && !static_cast<bool>(slider.getProperties()["fillFromMinimum"]);
        const auto zero = bipolar ? slider.getPositionOfValue(0) : vertical ? bar.getBottom() - 1 : bar.getX() + 1;
        const auto low = vertical ? bar.getY() : bar.getX();
        const auto high = vertical ? bar.getBottom() : bar.getRight();
        position = ju::jlimit(low, high, position);
        g.setColour(ju::Colour(0xff161d23));
        g.fillRect(bar);
        g.setColour(slider.findColour(ju::Slider::trackColourId).withMultipliedAlpha(slider.isEnabled() ? 1.0f : 0.35f));
        g.fillRect(run(std::min(zero, position), std::abs(position - zero), 1));
        if (!vertical && bipolar)
        {
            g.setColour(ju::Colour(0xff67818f));
            g.fillRect(run(zero, 1, 2));
        }
        g.setColour(slider.hasKeyboardFocus(true) ? ju::Colours::white : ju::Colour(0xff67818f));
        g.drawRect(bar, 1.0f);
        if (high - low < 12.0f)
            return;
        const auto handle = ju::jlimit(low + 1.0f, high - 11.0f, position - 5.0f);
        const ju::Colour automationColour(0xffffb329);
        auto thumb = ju::Colours::white;
        if (slider.getProperties().contains("automationSelected"))
            thumb = automationPulse();
        g.setColour(thumb.withMultipliedAlpha(slider.isEnabled() ? 1.0f : 0.45f));
        if (filledThumb || slider.getProperties().contains("solidMixerThumb"))
            g.fillRoundedRectangle(run(handle, 10.0f, 3.0f), 2.0f);
        else
            g.drawRect(run(handle, 10.0f, 3.0f), 1.5f);

        if (slider.getProperties().contains("automationDot"))
        {
            const double effective = slider.getProperties()["automationDot"];
            const auto centre = ju::jlimit(low + 6.0f, high - 6.0f, slider.getPositionOfValue(effective));
            const auto dot = run(centre - 5.0f, 10.0f, 0).withSizeKeepingCentre(10.0f, 10.0f);
            g.setColour(ju::Colour(0xff161d23));
            g.fillEllipse(dot);
            g.setColour(automationColour);
            g.fillEllipse(dot.reduced(1.5f));
        }
    }

private:
    static bool hasInlineTitle(ju::Slider& slider)
    {
        return slider.isHorizontal() && static_cast<bool>(slider.getProperties()["drawParameterTitle"]);
    }

    int titleWidth(int sliderWidth) const { return ju::jmin(filledThumb ? 33 : 74, sliderWidth / 2); }

    bool filledThumb;
};
