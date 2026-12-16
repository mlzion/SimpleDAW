// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#pragma once

namespace mixerAutomation
{
inline const ju::Identifier enabledProperty { "simpleDawMixerAutomation" };

inline bool enabled(te::Edit& edit)
{
    return static_cast<bool>(edit.state.getProperty(enabledProperty, true));
}

inline bool reading(te::Edit& edit, bool paused)
{
    auto& transport = edit.getTransport();
    return enabled(edit) && (paused || transport.isPlaying() || transport.isRecording());
}

inline void configureVolume(ju::Slider& slider)
{
    slider.setRange(simpleDaw::vmi::floorDb, simpleDaw::vmi::ceilingDb, 0.1);
    slider.setSkewFactorFromMidPoint(simpleDaw::vmi::midpointDb);
}

inline void configurePan(ju::Slider& slider)
{
    slider.setRange(-100, 100, 1);
}

// SimpleDAW keeps the graph running when stopped. Use the native curve bypass
// for that state, including on disk. A paused transport still reads its head.
// Setting the global read flag alone would leave the last effective value latched.
inline void follow(te::AutomatableParameter& parameter, bool reading, te::TimePosition head)
{
    auto& curve = parameter.getCurve();
    if (parameter.hasAutomationPoints())
    {
        // Tracktion opts default track faders into beat remapping. Mixer
        // envelopes stay at absolute seconds, including on reopened tracks.
        auto& remap = parameter.automatableEditElement.remapOnTempoChange;
        if (remap.get())
            remap.setValue(false, nullptr);
        curve.bypass = !reading;
    }
    parameter.updateToFollowCurve(head);

    // Following a curve writes the attached property asynchronously. Synchronise
    // it before a stopped save or static edit, without creating a history entry.
    if (!reading || !parameter.hasAutomationPoints())
    {
        auto* plugin = parameter.getPlugin();
        if (auto* volume = dynamic_cast<te::VolumeAndPanPlugin*>(plugin))
        {
            auto& value = volume->panParam.get() == &parameter ? volume->pan : volume->volume;
            value.setValue(parameter.getCurrentExplicitValue(), nullptr);
        }
        else if (auto* send = dynamic_cast<te::AuxSendPlugin*>(plugin))
            send->gainLevel.setValue(parameter.getCurrentExplicitValue(), nullptr);
    }
}

inline void publish(te::AutomatableParameter& parameter, bool reading, te::TimePosition head)
{
    follow(parameter, reading, head);
    auto& curve = parameter.getCurve();
    // The first add happens before Tracktion attaches the curve to its parent.
    // Publish explicitly. The default 10 ms iterator can collapse to one
    // sample, which clears the stream. Exclude the device callback during
    // that transition (native active check and stream read lock separately).
    if (parameter.isAutomationActive()
        && (curve.getNumPoints() <= 1 || curve.getLength().inSeconds() < 0.01))
    {
        const ju::ScopedLock lock(parameter.getEdit().engine.getDeviceManager().deviceManager.getAudioCallbackLock());
        parameter.updateStream();
    }
    else
        parameter.updateStream();
}

inline void followTransport(te::Edit& edit, bool reading, te::TimePosition head, bool afterHistory = false)
{
    reading = reading && enabled(edit);
    const auto refresh = [&](te::AutomatableParameter& parameter)
    {
        if (afterHistory && (parameter.hasAutomationPoints() || parameter.isAutomationActive()
                             || parameter.getCurrentValue() != parameter.getCurrentExplicitValue()))
            publish(parameter, reading, head);
        else if (parameter.hasAutomationPoints())
            follow(parameter, reading, head);
    };
    const auto fader = [&](te::VolumeAndPanPlugin* volume)
    {
        if (volume)
            for (auto* parameter : { volume->volParam.get(), volume->panParam.get() })
                refresh(*parameter);
    };
    fader(edit.getMasterVolumePlugin().get());
    for (auto* track : te::getAudioTracks(edit))
    {
        fader(audioRouting::fader(*track));
        if (audioRouting::isReturn(*track) || drumMaster::isLane(*track))
            continue;
        for (auto bus : audioRouting::buses)
            if (auto* send = audioRouting::routingPlugin<te::AuxSendPlugin>(*track, audioRouting::busRole(bus)))
                refresh(*send->gain);
    }
}
}
