// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

// Track clicks must wait for double-click arbitration. A drag still starts as
// soon as the pointer crosses the movement threshold.
class ParameterSlider final : public ju::Slider, private ju::Timer
{
public:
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
