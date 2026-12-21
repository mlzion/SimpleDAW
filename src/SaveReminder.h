// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

class SaveReminder final : public ju::KeyListener, private ju::Timer
{
public:
    explicit SaveReminder(ju::PropertiesFile& preferences) : settings(preferences) {}

    void attach(ju::Component& host)
    {
        if (!settings.getBoolValue(disabledKey, false))
        {
            host.addKeyListener(this);
            startTimer(5 * 60 * 1000);
        }
    }

    bool keyPressed(const ju::KeyPress& key, ju::Component*) override
    {
        if (!key.isKeyCode('J') || key.getModifiers().withoutMouseButtons() != ju::ModifierKeys::ctrlModifier)
            return false;
        stopTimer();
        popup.dismiss();
        settings.setValue(disabledKey, true);
        settings.saveIfNeeded();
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
            close.onClick = [this] { dismiss(); };
        }

        void show()
        {
            if (isVisible())
                return;
            angry = false;
            centreWithSize(getWidth(), getHeight());
            addToDesktop(ju::ComponentPeer::windowIsTemporary | ju::ComponentPeer::windowIgnoresKeyPresses);
            setVisible(true);
            toFront(false);
            startTimer(1000);
        }

        void dismiss()
        {
            stopTimer();
            setVisible(false);
            removeFromDesktop();
        }

        void timerCallback() override
        {
            angry = !angry;
            repaint();
        }

        void paint(ju::Graphics& g) override
        {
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
        bool angry = false;
    };

    void timerCallback() override { popup.show(); }

    static constexpr auto disabledKey = "saveReminderDisabled";
    ju::PropertiesFile& settings;
    Popup popup;
};
