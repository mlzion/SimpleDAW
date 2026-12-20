// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    ju::ComboBox fadeInCurve, fadeOutCurve;
    ju::Label inCurveLabel { {}, "Fade In Curve" }, outCurveLabel { {}, "Fade Out Curve" };

    void showClipFadeSettings()
    {
        ju::ToggleButton cross("Auto Crossfade"), declick("Auto De-click");
        ju::Label shape({}, "Crossfade Curve"), length({}, "De-click Duration");
        ju::ComboBox curve;
        ju::Slider duration(ju::Slider::LinearHorizontal, ju::Slider::TextBoxRight);
        ju::AlertWindow dialog("Audio Clip Fades", {}, ju::MessageBoxIconType::NoIcon, this);
        cross.setToggleState(settings.getBoolValue("autoCrossfade", false), ju::dontSendNotification);
        curve.addItem("Equal-power", 1);
        curve.addItem("Equal-gain", 2);
        curve.setSelectedId(settings.getBoolValue("equalGain", false) ? 2 : 1);
        declick.setToggleState(settings.getBoolValue("autoDeclick", true), ju::dontSendNotification);
        duration.setScrollWheelEnabled(false);
        duration.setRange(0, 20, 0.1);
        duration.setTextValueSuffix(" ms");
        duration.setValue(settings.getDoubleValue("declickMs", 5));
        for (ju::Component* control : std::vector<ju::Component*>{ &cross, &shape, &curve, &declick, &length, &duration })
        {
            control->setSize(260, 32);
            dialog.addCustomComponent(control);
        }
        dialog.addButton("Apply", 1, ju::KeyPress(ju::KeyPress::returnKey));
        dialog.addButton("Cancel", 0, ju::KeyPress(ju::KeyPress::escapeKey));
        if (dialog.runModalLoop() != 1)
            return;
        settings.setValue("autoCrossfade", cross.getToggleState());
        settings.setValue("equalGain", curve.getSelectedId() == 2);
        settings.setValue("autoDeclick", declick.getToggleState());
        settings.setValue("declickMs", duration.getValue());
        if (!settings.saveIfNeeded())
            report("Could not save audio fade preferences");
    }

    void initialiseFades(te::AudioClipBase& audio)
    {
        if (clipLock::locked(audio) || audio.isLooping()
            || audio.getFadeIn() != te::TimeDuration{} || audio.getFadeOut() != te::TimeDuration{})
            return;
        audio.setFadeInType(te::AudioFadeCurve::sCurve);
        audio.setFadeOutType(te::AudioFadeCurve::sCurve);
        if (settings.getBoolValue("autoDeclick", true))
        {
            const auto seconds = ju::jlimit(0.0, 20.0, settings.getDoubleValue("declickMs", 5)) / 1000.0;
            const auto edge = std::min(audio.getPosition().getLength() / 2, te::TimeDuration::fromSeconds(seconds));
            audio.setFadeIn(edge);
            audio.setFadeOut(edge);
        }
    }

    void recordingFinished(te::InputDeviceInstance&, te::EditItemID,
                           const ju::ReferenceCountedArray<te::Clip>& clips) override
    {
        const ju::ScopedValueSetter<bool> finalising(recordingTransition, true);
        for (auto* clip : clips)
            if (auto* audio = dynamic_cast<te::WaveAudioClip*>(clip))
                initialiseFades(*audio);
    }

    void setInspectorCurve(bool in)
    {
        auto* clip = inspectedAudioClip();
        if (!canEditClips() || !clip || !familyWritable(*clip) || clip->isLooping())
            return;
        const auto id = (in ? fadeInCurve : fadeOutCurve).getSelectedId();
        if (id < 1 || id > 4)
            return;
        const auto type = static_cast<te::AudioFadeCurve::Type>(id);
        edit->getUndoManager().beginNewTransaction(in ? "Fade in curve" : "Fade out curve");
        for (auto* member : cloneMembers(*clip))
            if (auto* audio = dynamic_cast<te::AudioClipBase*>(member))
            {
                if (in)
                    audio->setFadeInType(type);
                else
                    audio->setFadeOutType(type);
            }
        updateControls();
    }

    struct FadePair
    {
        te::EditItemID left, right;
        te::TimeDuration overlap;
    };

    // Only crossing edges admit a paired fade. Use IDs because moveTo can replace a clip.
    std::vector<FadePair> crossingEdges(const std::vector<te::EditItemID>& changed) const
    {
        std::vector<FadePair> pairs;
        for (auto id : changed)
        {
            auto* a = dynamic_cast<te::AudioClipBase*>(te::findClipForID(*edit, id));
            auto* track = a ? dynamic_cast<te::AudioTrack*>(a->getTrack()) : nullptr;
            if (!track || a->isLooping() || !familyWritable(*a))
                continue;
            for (auto* item : track->getClips())
            {
                auto* b = dynamic_cast<te::AudioClipBase*>(item);
                if (!b || a == b || b->isLooping())
                    continue;
                auto* left = a;
                auto* right = b;
                if (a->getPosition().getStart() > b->getPosition().getStart())
                    std::swap(left, right);
                const auto l = left->getPosition(), r = right->getPosition();
                if (l.getStart() >= r.getStart() || r.getStart() >= l.getEnd() || l.getEnd() >= r.getEnd()
                    || (left != a && std::find(changed.begin(), changed.end(), b->itemID) != changed.end())
                    || !familyWritable(*b))
                    continue;
                // A third source in this interval makes the pairing ambiguous.
                const auto& clips = track->getClips();
                const te::TimeRange overlap(r.getStart(), l.getEnd());
                if (std::none_of(clips.begin(), clips.end(), [&](auto* other) {
                        return other != a && other != b && visibleTake(*other) && dynamic_cast<te::AudioClipBase*>(other)
                            && other->getPosition().time.overlaps(overlap);
                    }))
                    pairs.push_back({ left->itemID, right->itemID, overlap.getLength() });
            }
        }
        return pairs;
    }

    void adjustCrossfades(const std::vector<FadePair>& before, const std::vector<FadePair>& after)
    {
        const auto curve = settings.getBoolValue("equalGain", false)
            ? te::AudioFadeCurve::linear : te::AudioFadeCurve::convex;
        auto audio = [this](te::EditItemID id) {
            return dynamic_cast<te::AudioClipBase*>(te::findClipForID(*edit, id));
        };
        // Release a separated pair only while both edges still match the old overlap.
        for (const auto& old : before)
        {
            if (std::any_of(after.begin(), after.end(), [&](const auto& p) {
                    return old.left == p.left && old.right == p.right;
                }))
                continue;
            auto* l = audio(old.left);
            auto* r = audio(old.right);
            if (l && r && (l->getTrack() != r->getTrack() || !l->getPosition().time.overlaps(r->getPosition().time))
                && std::abs((l->getFadeOut() - old.overlap).inSeconds()) < 1e-9
                && std::abs((r->getFadeIn() - old.overlap).inSeconds()) < 1e-9
                && l->getFadeOutType() == r->getFadeInType()
                && (l->getFadeOutType() == te::AudioFadeCurve::linear || l->getFadeOutType() == te::AudioFadeCurve::convex))
            {
                l->setFadeOut({});
                r->setFadeIn({});
            }
        }
        for (const auto& p : after)
        {
            if (std::any_of(before.begin(), before.end(), [&](const auto& old) {
                    return old.left == p.left && old.right == p.right
                        && std::abs((old.overlap - p.overlap).inSeconds()) < 1e-9;
                }))
                continue;
            auto* l = audio(p.left);
            auto* r = audio(p.right);
            // Avoid scaling either opposite fade. Keep automatic edits local to the overlap.
            const auto length = std::min({ p.overlap, l->getPosition().getLength() - l->getFadeIn(),
                                           r->getPosition().getLength() - r->getFadeOut() });
            if (length <= te::TimeDuration{})
                continue;
            l->setFadeOutType(curve);
            r->setFadeInType(curve);
            l->setFadeOut(length);
            r->setFadeIn(length);
        }
    }
