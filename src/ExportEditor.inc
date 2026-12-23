// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

namespace audioExport
{
struct Editor final : ju::Component
{
    ju::Component form;
    ju::Viewport viewport;
    ju::ToggleButton tracks { "Selected Tracks" }, clips { "Selected Clips" }, window { "Time Window" },
        tails { "Include Effects Tails" }, count { "Include Count-In" }, click { "Include Metronome" };
    ju::ComboBox mode, format, rate, channels, depth, bitrate;
    ju::Slider silence;
    ju::Label title { {}, "EXPORT" }, ending { {}, "End silence" }, folderLabel { {}, "Folder" },
        nameLabel { {}, "Filename" }, status;
    ju::TextEditor folder, name;
    ju::TextButton close { "X" };
    ju::TextButton browse { "Browse..." }, open { "Open Folder" }, start { "Export" }, cancel { "Cancel" };
    ju::ChildProcess opener;
    bool busy = false, cancelled = false;

    Editor()
    {
        setOpaque(true);
        viewport.setViewedComponent(&form, false);
        for (auto* c : std::initializer_list<ju::Component*> { &viewport, &title, &status, &close, &open, &start, &cancel })
            addAndMakeVisible(c);
        for (auto* c : std::initializer_list<ju::Component*> { &tracks, &clips, &window, &tails, &count, &click,
                &mode, &format, &rate, &channels, &depth, &bitrate, &ending, &silence,
                &folderLabel, &folder, &browse, &nameLabel, &name })
            form.addAndMakeVisible(c);
        close.setTooltip("Close Export Editor");
        title.setColour(ju::Label::textColourId, ju::Colours::white);
        start.setColour(ju::TextButton::buttonColourId, ju::Colour(0xff006e17));
        open.setColour(ju::TextButton::buttonColourId, ju::Colour(0xff193c57));
        mode.addItemList({ "Combined Mix", "Individual Tracks", "Individual Clips" }, 1);
        format.addItemList({ "WAV", "MP3" }, 1);
        channels.addItemList({ "Stereo", "Mono" }, 1);
        depth.addItem("16-bit PCM", 16);
        depth.addItem("24-bit PCM", 24);
        depth.addItem("32-bit float", 32);
        for (auto kbps : bitrates)
            bitrate.addItem(ju::String(kbps) + " kbps CBR", kbps);
        silence.setRange(0, 30, 0.1);
        silence.setTextValueSuffix(" s");
        silence.setTextBoxStyle(ju::Slider::TextBoxRight, false, 70, 24);
        silence.setTitle("End silence");
        folder.setTitle("Destination folder");
        name.setTitle("Filename or prefix");
        format.onChange = [this] { updateFormat(rate.getSelectedId()); };
        mode.onChange = [this] { updateName(); };
        window.onClick = [this] { tails.setToggleState(!window.getToggleState(), ju::dontSendNotification); };
        open.onClick = [this] {
            const auto dir = destination();
#if JUCE_WINDOWS
            if (!dir.isDirectory() || !dir.startAsProcess())
#else
            if (!dir.isDirectory() || !opener.start(ju::StringArray { "xdg-open", dir.getFullPathName() }, 0))
#endif
                message("Cannot open destination folder");
        };
    }

    void paint(ju::Graphics& g) override
    {
        g.fillAll(ju::Colour(0xff292929));
        g.setColour(ju::Colour(0xff122844));
        g.fillRect(0, 0, getWidth(), 30);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(8, 0);
        auto header = area.removeFromTop(30);
        title.setBounds(header.removeFromLeft(85));
        close.setBounds(getWidth() - 36, 3, 32, 26);
        status.setBounds(header.withTrimmedRight(36));
        auto footer = area.removeFromBottom(38).reduced(0, 4);
        start.setBounds(footer.removeFromRight(94).reduced(2, 0));
        cancel.setBounds(footer.removeFromRight(94).reduced(2, 0));
        open.setBounds(footer.removeFromLeft(115));
        viewport.setBounds(area);
        form.setSize(std::max(660, area.getWidth() - viewport.getScrollBarThickness()), 204);
        auto rows = form.getLocalBounds();
        auto row = [&](std::initializer_list<ju::Component*> items) {
            auto line = rows.removeFromTop(34);
            const auto width = line.getWidth() / static_cast<int>(items.size());
            for (auto* item : items)
                item->setBounds(line.removeFromLeft(width).reduced(3, 3));
        };
        row({ &tracks, &clips, &window, &mode });
        row({ &format, &rate, &channels, &depth });
        bitrate.setBounds(depth.getBounds());
        row({ &tails, &count, &click });
        auto line = rows.removeFromTop(34).reduced(3, 3);
        ending.setBounds(line.removeFromLeft(110));
        silence.setBounds(line);
        line = rows.removeFromTop(34).reduced(3, 3);
        folderLabel.setBounds(line.removeFromLeft(110));
        browse.setBounds(line.removeFromRight(94));
        folder.setBounds(line.withTrimmedRight(6));
        line = rows.removeFromTop(34).reduced(3, 3);
        nameLabel.setBounds(line.removeFromLeft(110));
        name.setBounds(line);
    }

    void message(const ju::String& text)
    {
        status.setText(text, ju::dontSendNotification);
        status.setTooltip(text);
    }

    void updateName()
    {
        nameLabel.setText(mode.getSelectedId() == 1 ? "Filename" : "File prefix", ju::dontSendNotification);
    }

    void updateFormat(int selected)
    {
        const bool mp3 = format.getSelectedId() == 2;
        depth.setVisible(!mp3);
        bitrate.setVisible(mp3);
        rate.clear(ju::dontSendNotification);
        rate.addItem("Project rate", 1);
        for (int hz : ju::WavAudioFormat().getPossibleSampleRates())
            if (!mp3 || std::find(mp3Rates.begin(), mp3Rates.end(), hz) != mp3Rates.end())
                rate.addItem(ju::String(hz) + " Hz", hz);
        rate.setSelectedId(rate.indexOfItemId(selected) >= 0 ? selected : 1, ju::dontSendNotification);
    }

    ju::File destination() const
    {
        const auto path = folder.getText().trim();
        return ju::File::isAbsolutePath(path) ? ju::File(path) : ju::File{};
    }

    void refresh(const Selection& selection)
    {
        auto available = [](ju::ToggleButton& button, bool enabled) {
            button.setEnabled(enabled);
            if (!enabled)
                button.setToggleState(false, ju::dontSendNotification);
        };
        available(tracks, !selection.tracks.empty());
        available(clips, !selection.clips.empty());
        const bool wasWindow = window.getToggleState();
        available(window, selection.window && selection.window->getLength().inSeconds() > 0);
        if (wasWindow && !window.getToggleState())
            tails.setToggleState(true, ju::dontSendNotification);
    }

    void load(ju::PropertiesFile& settings, const ju::File& project, const ju::File& directory, const Selection& selection)
    {
        const auto restore = [&](ju::ComboBox& box, const char* key, int fallback) {
            const int id = settings.getIntValue(key, fallback);
            box.setSelectedId(box.indexOfItemId(id) >= 0 ? id : fallback, ju::dontSendNotification);
        };
        restore(mode, "exportMode", 1);
        restore(format, "exportFormat", 1);
        restore(channels, "exportChannels", 1);
        restore(depth, "exportBits", 24);
        restore(bitrate, "exportKbps", 320);
        updateFormat(settings.getIntValue("exportRate", 1));
        updateName();
        silence.setValue(settings.getDoubleValue("exportSilence", 2), ju::dontSendNotification);
        tracks.setToggleState(settings.getBoolValue("exportTracks"), ju::dontSendNotification);
        clips.setToggleState(settings.getBoolValue("exportClips"), ju::dontSendNotification);
        window.setToggleState(settings.getBoolValue("exportWindow"), ju::dontSendNotification);
        count.setToggleState(settings.getBoolValue("exportCount"), ju::dontSendNotification);
        click.setToggleState(settings.getBoolValue("exportClick"), ju::dontSendNotification);
        refresh(selection);
        const bool limited = window.getToggleState();
        tails.setToggleState(settings.getBoolValue(limited ? "exportWindowTails" : "exportTails", !limited),
                             ju::dontSendNotification);
        const bool same = settings.getValue("exportProject") == project.getFullPathName();
        folder.setText(same ? settings.getValue("exportFolder") : ju::String{}, false);
        if (!destination().isDirectory())
            folder.setText(directory.getFullPathName(), false);
        auto base = project.getFileNameWithoutExtension();
        if (base.isEmpty())
            base = "Mix";
        name.setText(same ? settings.getValue("exportName", base) : base, false);
        viewport.setViewPosition(0, 0);
        message({});
    }

    Options options() const
    {
        Options o;
        o.mode = static_cast<Mode>(mode.getSelectedId() - 1);
        o.mp3 = format.getSelectedId() == 2;
        o.rate = rate.getSelectedId() == 1 ? 0 : rate.getSelectedId();
        o.mono = channels.getSelectedId() == 2;
        o.depth = depth.getSelectedId();
        o.bitrate = bitrate.getSelectedId();
        o.selectedTracks = tracks.getToggleState();
        o.selectedClips = clips.getToggleState();
        o.window = window.getToggleState();
        o.tails = tails.getToggleState();
        o.metronome = click.getToggleState();
        o.countIn = count.getToggleState();
        o.silenceTenths = ju::roundToInt(silence.getValue() * 10);
        return o;
    }

    void remember(ju::PropertiesFile& settings, const ju::File& project)
    {
        settings.setValue("exportMode", mode.getSelectedId());
        settings.setValue("exportFormat", format.getSelectedId());
        settings.setValue("exportRate", rate.getSelectedId());
        settings.setValue("exportChannels", channels.getSelectedId());
        settings.setValue("exportBits", depth.getSelectedId());
        settings.setValue("exportKbps", bitrate.getSelectedId());
        settings.setValue("exportSilence", silence.getValue());
        settings.setValue("exportTracks", tracks.getToggleState());
        settings.setValue("exportClips", clips.getToggleState());
        settings.setValue("exportWindow", window.getToggleState());
        settings.setValue(window.getToggleState() ? "exportWindowTails" : "exportTails", tails.getToggleState());
        settings.setValue("exportCount", count.getToggleState());
        settings.setValue("exportClick", click.getToggleState());
        settings.setValue("exportProject", project.getFullPathName());
        settings.setValue("exportFolder", folder.getText());
        settings.setValue("exportName", name.getText());
        settings.saveIfNeeded();
    }
};
} // namespace audioExport
