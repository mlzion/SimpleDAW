// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

// Cover the entire control (including editable labels) so a selection click
// never starts a slider gesture or reaches the double-click reset handler.
class SelectableSlider : public ju::Slider
{
public:
    void setPicker(bool active, bool selected)
    {
        if (active && !picker.isVisible())
        {
            addAndMakeVisible(picker);
            picker.setBounds(getLocalBounds());
            picker.toFront(false);
        }
        else if (!active)
            picker.setVisible(false);
        if (selected)
        {
            getProperties().set("automationSelected", true);
            repaint();
        }
        else if (getProperties().remove("automationSelected"))
        {
            repaint();
        }
    }

    struct Picker final : ju::Component
    {
        Picker() { setMouseClickGrabsKeyboardFocus(false); }
        void parentSizeChanged() override
        {
            if (auto* parent = getParentComponent())
                setBounds(parent->getLocalBounds());
        }
        std::function<void()> toggle;
        void mouseDown(const ju::MouseEvent& event) override
        {
            if (isEnabled() && event.mods.isLeftButtonDown() && toggle)
                toggle();
        }
    } picker;
};

// Track clicks must wait for double-click arbitration. A drag still starts as
// soon as the pointer crosses the movement threshold.
class ParameterSlider final : public SelectableSlider, private ju::Timer
{
public:
    ParameterSlider() { setScrollWheelEnabled(false); }

    std::function<void(int)> onKeyStep;

    bool keyPressed(const ju::KeyPress& key) override
    {
        if (onKeyStep && (key == ju::KeyPress::upKey || key == ju::KeyPress::downKey
            || key == ju::KeyPress::leftKey || key == ju::KeyPress::rightKey))
        {
            onKeyStep(key == ju::KeyPress::upKey || key == ju::KeyPress::rightKey ? 1 : -1);
            return true;
        }
        return ju::Slider::keyPressed(key);
    }

    void setPicker(bool active, bool selected)
    {
        if (active)
            cancelClick();
        SelectableSlider::setPicker(active, selected);
    }

    enum class Scale { linear, logarithmic, bipolar };

    void setParameterScale(double minimum, double maximum, Scale scale)
    {
        if (scale == Scale::logarithmic && minimum > 0 && maximum > minimum)
        {
            setNormalisableRange({ minimum, maximum,
                [](double low, double high, double position) { return low * std::pow(high / low, position); },
                [](double low, double high, double value) { return std::log(value / low) / std::log(high / low); } });
        }
        else if (scale == Scale::bipolar && minimum < 0 && maximum > 0)
        {
            setNormalisableRange({ minimum, maximum,
                [](double low, double high, double position) {
                    return position < 0.5 ? low * (1 - 2 * position) : high * (2 * position - 1);
                },
                [](double low, double high, double value) {
                    return 0.5 + 0.5 * value / (value < 0 ? -low : high);
                } });
        }
        else
            setRange(minimum, maximum);
    }

    void setParameterContext(ju::ValueTree next)
    {
        if (next != context)
        {
            cancelClick();
            context = std::move(next);
        }
    }

    void mouseDown(const ju::MouseEvent& event) override
    {
        if (!isDoubleClickReturnEnabled() || !event.mods.isLeftButtonDown())
        {
            commitClick();
            ju::Slider::mouseDown(event);
            return;
        }
        const bool doubleClick = release.has_value() && event.getNumberOfClicks() > 1;
        if (doubleClick)
            cancelClick();
        else
            commitClick();
        press.emplace(event);
        resetting = doubleClick;
    }

    void mouseDrag(const ju::MouseEvent& event) override
    {
        if (press)
        {
            if (event.getDistanceFromDragStart() < 4)
                return;
            ju::Slider::mouseDown(*press);
            press.reset();
        }
        ju::Slider::mouseDrag(event);
    }

    void mouseUp(const ju::MouseEvent& event) override
    {
        if (!press)
        {
            ju::Slider::mouseUp(event);
            return;
        }
        if (resetting)
        {
            cancelClick();
            if (isEnabled())
                setValue(getDoubleClickReturnValue(), ju::sendNotificationSync);
            return;
        }
        release.emplace(event);
        const auto elapsed = (event.eventTime - press->eventTime).inMilliseconds();
        startTimer(static_cast<int>(std::max<std::int64_t>(1, ju::MouseEvent::getDoubleClickTimeout() - elapsed + 25)));
    }

    void mouseDoubleClick(const ju::MouseEvent&) override {}

    void visibilityChanged() override
    {
        if (!isVisible())
            cancelClick();
    }

    void enablementChanged() override
    {
        ju::Slider::enablementChanged();
        if (!isEnabled())
            cancelClick();
    }

private:
    void cancelClick()
    {
        stopTimer();
        resetting = false;
        press.reset();
        release.reset();
    }

    void commitClick()
    {
        if (press && release && isEnabled() && isShowing())
        {
            const auto down = *press;
            const auto up = *release;
            cancelClick();
            ju::Slider::mouseDown(down);
            ju::Slider::mouseUp(up);
        }
        else
            cancelClick();
    }

    void timerCallback() override { commitClick(); }

    ju::ValueTree context;
    std::optional<ju::MouseEvent> press, release;
    bool resetting = false;
};
