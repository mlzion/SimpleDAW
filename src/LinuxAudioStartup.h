// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#if JUCE_LINUX
#include <cmath>

class LinuxAudioStartup final : private ju::Timer, private ju::AudioIODeviceCallback
{
public:
    LinuxAudioStartup(const ju::File& directory, const ju::String& command)
        : pending(directory.getChildFile("AudioStartup.pending")),
          lastGood(directory.getChildFile("AudioLastGood.xml")),
          safe(command == "--safe-start"), restore(command == "--restore-last-good-audio")
    {
    }

    ~LinuxAudioStartup() override
    {
        stopTimer();
        if (manager)
            manager->removeAudioCallback(this);
    }

    bool initialise(ju::AudioDeviceManager& devices, const ju::XmlElement* settings)
    {
        manager = &devices;
        if (safe || (pending.exists() && !restore))
            return audioDisabled(safe ? "requested safe start" : "previous audio startup did not complete");

        // A native crash cannot reach an exception handler or unwind this call.
        // Write the marker before JUCE enumerates or opens any backend.
        if (!pending.replaceWithText("Audio startup in progress\n"))
            return audioDisabled("could not write the startup marker");

        std::unique_ptr<ju::XmlElement> recovered;
        if (restore)
        {
            recovered = ju::XmlDocument::parse(lastGood);
            if (!recovered || !validSetup(*recovered))
                return audioDisabled("no valid last-known-good audio setup");
            if (settings && settings->hasTagName("DEVICESETUP"))
            {
                for (const auto* input : settings->getChildWithTagNameIterator("MIDIINPUT"))
                    recovered->addChildElement(new ju::XmlElement(*input));
                for (const auto* attr : { "defaultMidiOutput", "defaultMidiOutputDevice" })
                    if (settings->hasAttribute(attr))
                        recovered->setAttribute(attr, settings->getStringAttribute(attr));
            }
            settings = recovered.get();
        }

        if (settings && !validSetup(*settings))
            return audioDisabled("invalid saved audio setup");
        if (settings)
        {
            const auto backend = settings->getStringAttribute("deviceType");
            const auto& types = devices.getAvailableDeviceTypes();
            if (std::none_of(types.begin(), types.end(), [&](const auto* type) {
                    return type->getTypeName() == backend;
                }))
                return audioDisabled("requested audio backend unavailable: " + backend);
        }

        log(settings ? "opening " + settings->getStringAttribute("deviceType") : "opening default audio");
        const auto error = devices.initialise(2, 2, settings, false);
        if (error.isNotEmpty() || devices.getCurrentAudioDevice() == nullptr)
            return audioDisabled(error.isEmpty() ? "no audio device opened" : error);
        opening = true;
        startedAt = ju::Time::getMillisecondCounterHiRes();
        return true;
    }

    void watch()
    {
        if (manager)
        {
            manager->addAudioCallback(this);
            startTimer(500);
        }
    }

    ju::String status() const { return startupStatus; }

private:
    static bool validSetup(const ju::XmlElement& setup)
    {
        if (!setup.hasTagName("DEVICESETUP") || setup.getStringAttribute("deviceType").isEmpty())
            return false;
        const auto rate = setup.getDoubleAttribute("audioDeviceRate", 44100.0);
        const auto buffer = setup.getIntAttribute("audioDeviceBufferSize", 256);
        if (!std::isfinite(rate) || rate <= 0 || rate > 768000 || buffer <= 0 || buffer > 1048576)
            return false;
        for (const auto* attr : { "audioDeviceInChans", "audioDeviceOutChans" })
            if (setup.hasAttribute(attr))
            {
                const auto mask = setup.getStringAttribute(attr);
                if (mask.isEmpty() || mask.length() > 512
                    || mask.retainCharacters("01") != mask)
                    return false;
            }
        return true;
    }

    static void log(const ju::String& message)
    {
        std::fprintf(stderr, "SimpleDAW audio startup: %s\n", message.toRawUTF8());
        std::fflush(stderr);
    }

    bool audioDisabled(const ju::String& reason)
    {
        log(reason + "; leaving audio disabled");
        startupStatus = "Audio disabled. Choose a device in Options > Audio and MIDI Devices.";
        return true;
    }

    void timerCallback() override
    {
        const auto blocks = callbackBlocks.load(std::memory_order_relaxed);
        auto* device = manager->getCurrentAudioDevice();
        if (!device || !device->isPlaying() || blocks < 3)
        {
            if (opening && ju::Time::getMillisecondCounterHiRes() - startedAt >= 5000)
            {
                opening = false;
                audioDisabled("audio callbacks did not start");
                manager->closeAudioDevice();
            }
            return;
        }

        const auto setup = manager->getAudioDeviceSetup();
        ju::XmlElement snapshot("DEVICESETUP");
        snapshot.setAttribute("deviceType", manager->getCurrentAudioDeviceType());
        snapshot.setAttribute("audioInputDeviceName", setup.inputDeviceName);
        snapshot.setAttribute("audioOutputDeviceName", setup.outputDeviceName);
        snapshot.setAttribute("audioDeviceRate", device->getCurrentSampleRate());
        snapshot.setAttribute("audioDeviceBufferSize", device->getCurrentBufferSizeSamples());
        snapshot.setAttribute("audioDeviceInChans", device->getActiveInputChannels().toString(2));
        snapshot.setAttribute("audioDeviceOutChans", device->getActiveOutputChannels().toString(2));
        const auto xml = snapshot.toString();
        if (xml == confirmed)
            return;

        if (validSetup(snapshot) && lastGood.replaceWithText(xml) && pending.deleteFile())
        {
            confirmed = xml;
            opening = false;
            log("verified " + snapshot.getStringAttribute("deviceType") + " callback stream");
        }
    }

    void audioDeviceAboutToStart(ju::AudioIODevice*) override { callbackBlocks = 0; }
    void audioDeviceStopped() override { callbackBlocks = 0; }

    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* output,
                                          int channels, int frames,
                                          const ju::AudioIODeviceCallbackContext&) override
    {
        for (int channel = 0; channel < channels; ++channel)
            if (output[channel])
                ju::FloatVectorOperations::clear(output[channel], frames);
        if (callbackBlocks.load(std::memory_order_relaxed) < 3)
            callbackBlocks.fetch_add(1, std::memory_order_relaxed);
    }

    ju::File pending, lastGood;
    bool safe, restore, opening = false;
    ju::AudioDeviceManager* manager = nullptr;
    std::atomic<int> callbackBlocks { 0 };
    double startedAt = 0.0;
    ju::String startupStatus, confirmed;
};
#endif
