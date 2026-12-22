// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

class SaveReminder final : public ju::KeyListener, private ju::Timer
{
public:
    explicit SaveReminder(ju::PropertiesFile& preferences) : settings(preferences)
    {
        popup.addKeyListener(this);
        popup.close.onClick = [this] { dismiss(); };
    }

    ~SaveReminder() override
    {
        stopTimer();
        popup.removeKeyListener(this);
        dismiss();
    }

    void attach(ju::Component& host)
    {
        host.addKeyListener(this);
        if (!settings.getBoolValue(disabledKey, false))
            startTimer(5 * 60 * 1000);
    }

    bool scheduled() const { return isTimerRunning(); }
    void dismiss() { popup.dismiss(); }

    bool keyPressed(const ju::KeyPress& key, ju::Component*) override
    {
        if ((!key.isKeyCode('J') && !key.isKeyCode('j'))
            || key.getModifiers().withoutMouseButtons() != ju::ModifierKeys::ctrlModifier)
            return false;
        if (scheduled())
        {
            stopTimer();
            settings.setValue(disabledKey, true);
            settings.saveIfNeeded();
            if (popup.isVisible())
                popup.explode();
        }
        return true;
    }

private:
    struct Popup final : ju::Component, private ju::Timer
    {
        Popup()
        {
            setSize(390, 238);
            addAndMakeVisible(close);
            close.setBounds(137, 184, 116, 38);
            close.setWantsKeyboardFocus(false);
            setWantsKeyboardFocus(true);
        }

        void show()
        {
            if (isVisible())
                return;
            angry = false;
            centreWithSize(getWidth(), getHeight());
            addToDesktop(ju::ComponentPeer::windowIsTemporary);
            setVisible(true);
            toFront(false);
            startTimer(1000);
        }

        void dismiss()
        {
            stopTimer();
            setVisible(false);
            removeFromDesktop();
            snapshot = {};
        }

        void explode()
        {
            snapshot = createComponentSnapshot(getLocalBounds());
            close.setVisible(false);
            setInterceptsMouseClicks(false, false);
            transparent = ju::Desktop::canUseSemiTransparentWindows();
            if (transparent)
                setBounds(getBounds().expanded(155, 120));
            started = ju::Time::getMillisecondCounterHiRes();
            startTimerHz(30);
            repaint();
        }

        void timerCallback() override
        {
            if (snapshot.isValid())
            {
                progress = static_cast<float>((ju::Time::getMillisecondCounterHiRes() - started) / 650.0);
                if (progress >= 1.0f)
                    return dismiss();
                repaint();
                return;
            }
            angry = !angry;
            repaint();
        }

        void paintFragments(ju::Graphics& g)
        {
            if (!transparent)
                g.fillAll(ju::Colour(0xff101821));
            const auto t = progress;
            const auto distance = t * (2.0f - t);
            g.setOpacity(1.0f - t * t);
            // Split the actual face, text and button into 24 spinning tiles.
            for (int row = 0; row < 4; ++row)
                for (int col = 0; col < 6; ++col)
                {
                    const int y = row * snapshot.getHeight() / 4;
                    const int h = (row + 1) * snapshot.getHeight() / 4 - y;
                    const int w = snapshot.getWidth() / 6;
                    const auto tile = snapshot.getClippedImage({ col * w, y, w, h });
                    const float dx = (col - 2.5f) * w, dy = y + h * 0.5f - snapshot.getHeight() * 0.5f;
                    const float spin = ((row + col) % 2 ? -1.0f : 1.0f) * (2.0f + (row * 7 + col) % 5);
                    const float spread = distance * (transparent ? 0.85f : 0.35f);
                    const auto transform = ju::AffineTransform::translation(-w * 0.5f, -h * 0.5f)
                        .scaled(1.0f - 0.75f * t).rotated(spin * t)
                        .translated(getWidth() * 0.5f + dx * (1 + spread) + spin * distance * 3,
                                    getHeight() * 0.5f + dy * (1 + spread) - 96 * t + 140 * t * t);
                    g.drawImageTransformed(tile, transform);
                }
        }

        void paint(ju::Graphics& g) override
        {
            if (snapshot.isValid())
                return paintFragments(g);
            g.fillAll(ju::Colour(0xff193c57));
            g.setColour(ju::Colours::white);
            g.setFont(21.0f);
            g.drawText("Better save or you'll be sorry!!", 0, 8, getWidth(), 40, ju::Justification::centred);

            // Draw U+1F631 and U+1F92C as vectors, independent of OS colour emoji fonts.
            g.setOrigin(135, 52);
            g.setGradientFill(ju::ColourGradient(ju::Colour(angry ? 0xffe83521 : 0xff479ce8), 60, 0,
                                                  ju::Colour(0xffffd23c), 60, 104, false));
            g.fillEllipse(0, 0, 120, 120);
            const ju::Colour ink(0xff432525);
            for (int side : { -1, 1 })
            {
                const int x = 60 + side * 25;
                if (angry)
                {
                    g.setColour(ink);
                    g.fillEllipse(x - 6, 42, 12, 16);
                    g.drawLine(60 + side * 9, 44, 60 + side * 43, 28, 7);
                }
                else
                {
                    g.setColour(ju::Colours::white);
                    g.fillEllipse(x - 14, 21, 28, 35);
                    g.setColour(ju::Colour(0xffffae22));
                    g.fillEllipse(60 + side * 46 - 15, 62, 30, 55);
                }
            }
            g.setColour(ink);
            if (angry)
            {
                g.fillRoundedRectangle(5, 66, 110, 37, 6);
                g.setColour(ju::Colours::white);
                g.setFont(26.0f);
                g.drawText("#!%&", 5, 66, 110, 37, ju::Justification::centred);
            }
            else
                g.fillEllipse(44, 61, 32, 49);
        }

        ju::TextButton close { "Close" };
        bool angry = false, transparent = false;
        ju::Image snapshot;
        double started = 0;
        float progress = 0;
    };

    void timerCallback() override { popup.show(); }

    static constexpr auto disabledKey = "saveReminderDisabled";
    ju::PropertiesFile& settings;
    Popup popup;
};
