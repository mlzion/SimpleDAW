#pragma once

namespace simpleDaw
{
struct SoundFontPreset
{
    int bank;
    int program;
    juce::String name;
};

inline std::vector<SoundFontPreset> readSoundFontPresets(const juce::File& file)
{
    juce::FileInputStream stream(file);
    if (!stream.openedOk() || stream.getTotalLength() < 12)
        return {};
    const auto readTag = [&stream] (const char* expected) {
        char bytes[4] {};
        return stream.read(bytes, 4) == 4 && std::memcmp(bytes, expected, 4) == 0;
    };
    if (!readTag("RIFF"))
        return {};
    const auto end = std::min<juce::int64>(stream.getTotalLength(), 8 + static_cast<juce::int64>(static_cast<std::uint32_t>(stream.readInt())));
    if (!readTag("sfbk"))
        return {};
    for (juce::int64 offset = 12; offset + 8 <= end;)
    {
        if (!stream.setPosition(offset))
            return {};
        const bool list = readTag("LIST");
        const auto length = static_cast<std::uint32_t>(stream.readInt());
        const auto stop = offset + 8 + length;
        if (stop > end)
            return {};
        if (list && length >= 4 && readTag("pdta"))
        {
            for (auto chunk = offset + 12; chunk + 8 <= stop;)
            {
                if (!stream.setPosition(chunk))
                    return {};
                const bool presetHeader = readTag("phdr");
                const auto size = static_cast<std::uint32_t>(stream.readInt());
                const auto next = chunk + 8 + size;
                if (next > stop)
                    return {};
                if (presetHeader)
                {
                    constexpr int recordSize = 38;
                    if (size < recordSize || size % recordSize != 0 || size / recordSize > 65536)
                        return {};
                    std::vector<SoundFontPreset> result;
                    for (unsigned i = 0; i + 1 < size / recordSize; ++i)
                    {
                        char name[21] {};
                        if (stream.read(name, 20) != 20)
                            return {};
                        const int program = static_cast<unsigned short>(stream.readShort());
                        const int bank = static_cast<unsigned short>(stream.readShort());
                        if (program < 128 && bank < 16384)
                            result.push_back({bank, program, juce::String::fromUTF8(name)});
                        if (!stream.setPosition(stream.getPosition() + 14))
                            return {};
                    }
                    return result;
                }
                chunk = next + (size & 1);
            }
        }
        offset = stop + (length & 1);
    }
    return {};
}

class SoundFontKeyboard final : public juce::MidiKeyboardComponent
{
public:
    using juce::MidiKeyboardComponent::MidiKeyboardComponent;

    void setHighlights(std::array<uint64_t, 2> notes)
    {
        if (notes != highlighted)
        {
            highlighted = notes;
            repaint();
        }
    }

private:
    bool isHighlighted(int note) const
    {
        return (highlighted[static_cast<unsigned>(note) / 64] & (uint64_t{1} << (note % 64))) != 0;
    }

    void drawWhiteNote(int note, juce::Graphics& g, juce::Rectangle<float> area,
                       bool down, bool over, juce::Colour line, juce::Colour label) override
    {
        juce::MidiKeyboardComponent::drawWhiteNote(note, g, area, down || isHighlighted(note), over, line, label);
    }

    void drawBlackNote(int note, juce::Graphics& g, juce::Rectangle<float> area,
                       bool down, bool over, juce::Colour fill) override
    {
        juce::MidiKeyboardComponent::drawBlackNote(note, g, area, down || isHighlighted(note), over, fill);
    }

    std::array<uint64_t, 2> highlighted {};
};

class SoundFontEditor final : public juce::Component, private juce::MidiKeyboardStateListener, private juce::Timer
{
public:
    using Change = std::function<bool(const juce::File&, const SoundFontPreset&)>;
    using Adjust = std::function<void(const std::array<double, 7>&)>;
    using Send = std::function<void(const juce::MidiMessage&)>;

    static constexpr int dockHeight = 410;

    SoundFontEditor(WorkMonitor& workMonitor, juce::File folder, juce::File settingsFile, juce::File selected, int bank, int program,
                    std::array<double, 7> initial, std::shared_ptr<te::AudioTrack::SoundFontDisplay> telemetry, bool unavailable,
                    Change change, Adjust adjust, Send send, int category, std::function<void(int)> rememberCategory,
                    std::function<void()> closeEditor, const std::vector<SoundFontPreset>* prepared = nullptr)
        : monitor(workMonitor), root(std::move(folder)), userSettings(std::move(settingsFile)), onSelect(std::move(change)), onAdjust(std::move(adjust)), sendMidi(std::move(send)),
          display(std::move(telemetry)), keyboard(keys, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        setSize(760, dockHeight);
        setOpaque(true);
        for (auto* control : std::initializer_list<juce::Component*>{
                &libraries, &categories, &presets, &savedPresets, &favorites, &favorite, &savePreset,
                &browse, &previous, &next, &reset, &status, &title,
                &keyboard, &octaveDown, &octaveUp, &velocity, &sustain, &panic, &close, &bend, &modulation, &expression, &meter, &auditionView, &adjustmentView})
            addAndMakeVisible(*control);
        meter.setComponentID("sf-meter");
        keyboard.setComponentID("sf-keyboard");
        libraries.setComponentID("sf-library");
        categories.setComponentID("sf-category");
        presets.setComponentID("sf-program");
        savedPresets.setComponentID("sf-presets");
        favorites.setComponentID("sf-favorites");
        previous.setComponentID("sf-previous");
        next.setComponentID("sf-next");
        previous.setTooltip("Previous instrument");
        next.setTooltip("Next instrument");
        close.setComponentID("sf-close");
        auditionView.setComponentID("sf-audition");
        adjustmentView.setComponentID("sf-adjustments");
        sustain.setComponentID("sf-sustain");
        panic.setComponentID("sf-panic");
        reset.setComponentID("sf-reset");
        meter.channels = 2;
        meter.onReset = [this] {
            for (auto& peak : display->peak)
                peak.exchange(0.0f, std::memory_order_relaxed);
        };
        title.setFont(juce::FontOptions(20.0f, juce::Font::bold));
        close.setTooltip("Close SoundFont Player");
        for (auto* view : { &auditionView, &adjustmentView })
        {
            view->setClickingTogglesState(true);
            view->setRadioGroupId(1);
        }
        auditionView.setToggleState(true, juce::dontSendNotification);
        auditionView.onClick = [this] { resized(); };
        adjustmentView.onClick = [this] { releaseAuditionNotes(); resized(); };
        startTimerHz(30);
        close.onClick = [callback = std::move(closeEditor)] { juce::MessageManager::callAsync(callback); };
        currentFile = std::move(selected);
        libraries.onChange = [this] {
            const int index = libraries.getSelectedItemIndex();
            if (juce::isPositiveAndBelow(index, files.size()))
            {
                showLibrary(files[index], -1, -1);
            }
        };
        categories.onChange = [this, rememberCategory = std::move(rememberCategory)] {
            rememberCategory(categories.getSelectedId());
            populateInstruments(selectedBank, selectedProgram);
        };
        presets.onChange = [this] { selectInstrument(); };
        savedPresets.onChange = [this] { loadEntry("PRESET", savedPresets.getSelectedId()); };
        favorites.onChange = [this] { loadEntry("FAVORITE", favorites.getSelectedId()); };
        favorite.onClick = [this] { storeEntry("FAVORITE"); };
        savePreset.onClick = [this] { storeEntry("PRESET"); };
        browse.onClick = [this] {
            const auto ticket = ++selectionGeneration;
            chooser = std::make_unique<juce::FileChooser>("Find SoundFont", root, "*.sf2");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safe = juce::Component::SafePointer<SoundFontEditor>(this), ticket] (const juce::FileChooser& pick) {
                    if (safe && safe->isEnabled() && safe->selectionGeneration == ticket && pick.getResult().existsAsFile())
                    {
                        safe->currentFile = pick.getResult();
                        safe->refreshLibraries();
                        safe->showLibrary(safe->currentFile, safe->relinkBank, safe->relinkProgram);
                        if (safe->relinkProgram < 0)
                            safe->chooseFirstInstrument();
                        else
                            safe->selectInstrument();
                    }
                });
        };
        previous.onClick = [this] { movePreset(-1); };
        next.onClick = [this] { movePreset(1); };
        reset.onClick = [this] {
            for (std::size_t i = 0; i < sliders.size(); ++i)
                sliders[i].setValue(defaults[i], juce::dontSendNotification);
            adjustInstrument();
        };
        constexpr const char* names[] {"Gain (dB)", "Attack (tc)", "Release (tc)", "Cutoff (cents)",
                                        "Resonance (dB)", "Velocity (%)", "Bend (st)"};
        constexpr double lows[] {-60, -2400, -2400, -2400, -12, 0, 0};
        constexpr double highs[] {12, 2400, 2400, 2400, 12, 200, 24};
        for (std::size_t i = 0; i < sliders.size(); ++i)
        {
            addAndMakeVisible(labels[i]);
            addAndMakeVisible(sliders[i]);
            labels[i].setText(names[i], juce::dontSendNotification);
            labels[i].setJustificationType(juce::Justification::centred);
            sliders[i].setComponentID("sf-adjustment-" + juce::String(static_cast<int>(i)));
            sliders[i].setScrollWheelEnabled(false);
            sliders[i].setSliderStyle(juce::Slider::LinearVertical);
            sliders[i].setLookAndFeel(&parameterStyle);
            sliders[i].setColour(juce::Slider::trackColourId, juce::Colours::cyan);
            sliders[i].setDoubleClickReturnValue(true, defaults[i]);
            if (i > 0 && i < 5)
                sliders[i].textFromValueFunction = [](double value) {
                    return value == 0.0 ? juce::String("Original") : juce::String(value, 0);
                };
            sliders[i].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 49, 22);
            sliders[i].setRange(lows[i], highs[i], 1);
            sliders[i].setValue(initial[i], juce::dontSendNotification);
            sliders[i].onValueChange = [this] { adjustInstrument(); };
        }
        velocity.setRange(1, 127, 1);
        velocity.setValue(96);
        velocity.setTooltip("Audition velocity");
        velocity.setComponentID("sf-audition-velocity");
        bend.setComponentID("sf-bend");
        const std::array<juce::Slider*, 4> performance {&velocity, &bend, &modulation, &expression};
        constexpr std::array titles {"Velocity", "Pitch Bend", "Modulation", "Expression"};
        for (std::size_t i = 0; i < performance.size(); ++i)
        {
            auto& control = *performance[i];
            control.setScrollWheelEnabled(false);
            control.setName(titles[i]);
            control.getProperties().set("drawParameterTitle", true);
            control.setLookAndFeel(&parameterStyle);
            control.setTextBoxStyle(juce::Slider::TextBoxRight, false, 46, 20);
        }
        bend.setRange(0, 16383, 1);
        bend.setValue(8192, juce::dontSendNotification);
        bend.setTooltip("Pitch bend");
        bend.onValueChange = [this] { sendMidi(juce::MidiMessage::pitchWheel(1, static_cast<int>(bend.getValue()))); };
        bend.onDragEnd = [this] { bend.setValue(8192, juce::sendNotificationSync); };
        modulation.setRange(0, 127, 1);
        modulation.setTooltip("Modulation CC1");
        modulation.onValueChange = [this] { sendMidi(juce::MidiMessage::controllerEvent(1, 1, static_cast<int>(modulation.getValue()))); };
        expression.setRange(0, 127, 1);
        expression.setValue(127, juce::dontSendNotification);
        expression.setTooltip("Expression CC11");
        expression.onValueChange = [this] { sendMidi(juce::MidiMessage::controllerEvent(1, 11, static_cast<int>(expression.getValue()))); };
        keyboard.setScrollButtonsVisible(false);
        updateKeyboardRange();
        octaveDown.onClick = [this] { baseNote = juce::jmax(0, baseNote - 12); updateKeyboardRange(); };
        octaveUp.onClick = [this] { baseNote = juce::jmin(84, baseNote + 12); updateKeyboardRange(); };
        sustain.onClick = [this] { sendMidi(juce::MidiMessage::controllerEvent(1, 64, sustain.getToggleState() ? 127 : 0)); };
        panic.onClick = [this] {
            stopAudition();
            sendMidi(juce::MidiMessage::allSoundOff(1));
        };
        keys.addListener(this);

        refreshLibraries();
        if (!unavailable && currentFile == juce::File() && !files.isEmpty())
            currentFile = files[0];
        showLibrary(currentFile, bank, program, category, prepared);
        if (unavailable)
        {
            relinkBank = bank;
            relinkProgram = program;
            status.setText("Library missing or changed. Browse to relink.", juce::dontSendNotification);
        }
        refreshEntries();
        if (!unavailable && program < 0)
            chooseFirstInstrument();
        resized();
    }

    ~SoundFontEditor() override
    {
        for (auto& slider : sliders)
            slider.setLookAndFeel(nullptr);
        for (auto* slider : {&velocity, &bend, &modulation, &expression})
            slider->setLookAndFeel(nullptr);
        stopAudition();
        keys.removeListener(this);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colours::black);
        g.setColour(juce::Colour(0xff222222));
        g.fillRect(getLocalBounds().removeFromTop(39));
        g.setColour(juce::Colours::dimgrey);
        g.drawRect(getLocalBounds());
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(9, 6);
        auto row = area.removeFromTop(32);
        close.setBounds(row.removeFromRight(32).reduced(1));
        title.setBounds(row.removeFromLeft(178));
        auditionView.setBounds(row.removeFromLeft(90).reduced(2));
        adjustmentView.setBounds(row.removeFromLeft(112).reduced(2));
        auto selections = area.removeFromTop(90);
        const int columnWidth = juce::jmin(420, (selections.getWidth() - 12) / 2);
        auto left = selections.removeFromLeft(columnWidth);
        auto right = selections.removeFromRight(columnWidth);
        const auto selectionRow = [](juce::Rectangle<int>& column, juce::ComboBox& box) {
            auto line = column.removeFromTop(30).reduced(0, 2);
            box.setBounds(line.removeFromLeft(line.getWidth() - 110));
            return line.withTrimmedLeft(4);
        };
        browse.setBounds(selectionRow(left, libraries));
        selectionRow(left, categories);
        auto navigation = selectionRow(left, presets);
        previous.setBounds(navigation.removeFromLeft(navigation.getWidth() / 2).withTrimmedRight(2));
        next.setBounds(navigation.withTrimmedLeft(2));
        savePreset.setBounds(selectionRow(right, savedPresets));
        favorite.setBounds(selectionRow(right, favorites));
        status.setBounds(right.removeFromTop(30));
        auto performance = area.removeFromBottom(35);
        const int performanceWidth = (performance.getWidth() - 148) / 3;
        bend.setBounds(performance.removeFromLeft(performanceWidth).reduced(2));
        modulation.setBounds(performance.removeFromLeft(performanceWidth).reduced(2));
        expression.setBounds(performance.removeFromLeft(performanceWidth).reduced(2));
        sustain.setBounds(performance.removeFromLeft(76).reduced(2));
        panic.setBounds(performance.reduced(2));
        meter.setBounds(area.removeFromRight(100).reduced(2));
        const bool audition = auditionView.getToggleState();
        for (auto* item : std::initializer_list<juce::Component*>{&keyboard, &octaveDown, &octaveUp, &velocity})
            item->setVisible(audition);
        reset.setVisible(!audition);
        for (std::size_t i = 0; i < sliders.size(); ++i)
        {
            labels[i].setVisible(!audition);
            sliders[i].setVisible(!audition);
        }
        row = area.removeFromTop(31);
        if (audition)
        {
            octaveDown.setBounds(row.removeFromLeft(90).reduced(2));
            octaveUp.setBounds(row.removeFromLeft(90).reduced(2));
            velocity.setBounds(row.removeFromLeft(180).reduced(2));
            keyboard.setBounds(area.reduced(2));
            keyboard.setKeyWidth(static_cast<float>(area.getWidth() - 4) / 21);
            return;
        }
        reset.setBounds(row.removeFromLeft(192).reduced(2));
        for (std::size_t i = 0; i < sliders.size(); ++i)
        {
            auto cell = area.removeFromLeft(area.getWidth() / static_cast<int>(sliders.size() - i)).reduced(3);
            labels[i].setBounds(cell.removeFromTop(25));
            sliders[i].setBounds(cell);
        }
    }

    void transportStopped() { ++selectionGeneration; stopAudition(); }

    static constexpr std::array<double, 7> defaults {0, 0, 0, 0, 0, 100, 2};

private:
    void chooseFirstInstrument()
    {
        if (!instruments.empty())
        {
            presets.setSelectedItemIndex(0, juce::dontSendNotification);
            selectInstrument();
        }
    }

    unsigned selectionGeneration = 0;

    bool selectInstrument()
    {
        ++selectionGeneration;
        const auto index = presets.getSelectedItemIndex();
        if (!juce::isPositiveAndBelow(index, static_cast<int>(instruments.size())))
            return false;
        const auto& instrument = instruments[static_cast<std::size_t>(index)];
        const bool selected = onSelect(currentFile, instrument);
        if (selected)
        {
            selectedBank = instrument.bank;
            selectedProgram = instrument.program;
            relinkBank = relinkProgram = -1;
        }
        status.setText(selected ? "Loading instrument..." : "The instrument could not be selected", juce::dontSendNotification);
        return selected;
    }

    void adjustInstrument()
    {
        std::array<double, 7> controls {};
        for (std::size_t i = 0; i < sliders.size(); ++i)
            controls[i] = sliders[i].getValue();
        onAdjust(controls);
    }

    void timerCallback() override
    {
        const auto request = display->request.load(std::memory_order_acquire);
        if (request != 0 && currentFile != juce::File())
        {
            const auto message = display->failed.load(std::memory_order_acquire) == request ? "Could not load instrument"
                : display->active.load(std::memory_order_acquire) == request ? "" : "Loading instrument...";
            if (status.getText() != message)
                status.setText(message, juce::dontSendNotification);
        }
        std::array<uint64_t, 2> notes {};
        bool repaintMeter = false;
        for (std::size_t ch = 0; ch < notes.size(); ++ch)
        {
            const auto peak = display->peak[ch].exchange(0.0f, std::memory_order_relaxed);
            repaintMeter |= meter.reading[ch].update(juce::Decibels::gainToDecibels(peak, -60.0f), 1.0f / 30);
            notes[ch] = display->pressed[ch].load(std::memory_order_relaxed)
                      | display->struck[ch].exchange(0, std::memory_order_relaxed);
        }
        if (repaintMeter)
            meter.repaint();
        keyboard.setHighlights(notes);
    }

    void refreshLibraries()
    {
        files = root.findChildFiles(juce::File::findFiles, true, "*.sf2");
        if (currentFile != juce::File())
            files.addIfNotAlreadyThere(currentFile);
        libraries.clear(juce::dontSendNotification);
        libraries.setTextWhenNothingSelected("Choose a SoundFont library");
        for (int i = 0; i < files.size(); ++i)
            libraries.addItem(files[i].getFileName(), i + 1);
    }

    void showLibrary(const juce::File& file, int bank, int program, int category = 1,
                     const std::vector<SoundFontPreset>* prepared = nullptr)
    {
        ++selectionGeneration;
        currentFile = file;
        selectedBank = bank;
        selectedProgram = program;
        libraries.setSelectedId(files.indexOf(file) + 1, juce::dontSendNotification);
        WorkMonitor::Operation operation(monitor, "Reading SoundFont");
        allInstruments = prepared ? *prepared : readSoundFontPresets(file);
        categories.clear(juce::dontSendNotification);
        categories.addItem("All instruments", 1);
        const auto stem = file.getFileNameWithoutExtension().toLowerCase();
        if (stem == "fluidr3_gm" || stem == "generaluser-gs" || stem == "musescore_general_full")
        {
            constexpr std::array families {"Piano", "Chromatic percussion", "Organ", "Guitar", "Bass",
                "Strings", "Ensemble", "Brass", "Reed", "Pipe", "Synth lead", "Synth pad",
                "Synth effects", "Ethnic", "Percussive", "Sound effects"};
            for (std::size_t i = 0; i < families.size(); ++i)
                categories.addItem(families[i], 20000 + static_cast<int>(i));
        }
        for (const auto& entry : allInstruments)
            if (categories.indexOfItemId(entry.bank + 2) < 0)
                categories.addItem("Bank " + juce::String(entry.bank), entry.bank + 2);
        categories.setSelectedId(categories.indexOfItemId(category) >= 0 ? category : 1, juce::dontSendNotification);
        populateInstruments(bank, program);
        status.setText(file == juce::File() ? "No SoundFont libraries found"
                      : !file.existsAsFile() ? "Library missing. Browse to relink it."
                      : instruments.empty() ? "No readable SF2 instruments found" : juce::String(),
                      juce::dontSendNotification);
    }

    void populateInstruments(int bank, int program)
    {
        instruments.clear();
        const int category = categories.getSelectedId();
        for (const auto& entry : allInstruments)
            if (category == 1 || category == entry.bank + 2
                || (entry.bank == 0 && category == 20000 + entry.program / 8))
                instruments.push_back(entry);
        presets.clear(juce::dontSendNotification);
        const auto current = std::find_if(allInstruments.begin(), allInstruments.end(), [&](const auto& entry) {
            return entry.bank == bank && entry.program == program;
        });
        presets.setTextWhenNothingSelected(current == allInstruments.end() ? "Choose an instrument"
                                                                           : "Current: " + current->name);
        for (std::size_t i = 0; i < instruments.size(); ++i)
        {
            const auto& preset = instruments[i];
            const auto id = static_cast<int>(i + 1);
            presets.addItem(preset.name + "  (" + juce::String(preset.bank) + "/" + juce::String(preset.program) + ")", id);
            if (preset.bank == bank && preset.program == program)
                presets.setSelectedId(id, juce::dontSendNotification);
        }
    }

    std::unique_ptr<juce::XmlElement> loadSettings() const
    {
        auto xml = juce::XmlDocument::parse(userSettings);
        return xml && xml->hasTagName("SOUNDFONT_PLAYER") ? std::move(xml)
            : std::make_unique<juce::XmlElement>("SOUNDFONT_PLAYER");
    }

    void refreshEntries()
    {
        const auto xml = loadSettings();
        favorites.clear(juce::dontSendNotification);
        savedPresets.clear(juce::dontSendNotification);
        favorites.setTextWhenNothingSelected("Favorites");
        savedPresets.setTextWhenNothingSelected("User presets");
        int id = 0;
        for (auto* child : xml->getChildIterator())
        {
            ++id;
            auto& list = child->hasTagName("FAVORITE") ? favorites : savedPresets;
            list.addItem(child->getStringAttribute("name"), id);
        }
    }

    void loadEntry(const char* kind, int id)
    {
        const auto xml = loadSettings();
        auto* child = xml->getChildElement(id - 1);
        if (!child || !child->hasTagName(kind))
            return;
        const auto path = child->getStringAttribute("file");
        if (!juce::File::isAbsolutePath(path))
            return;
        auto resolved = resolveSoundFontLibrary(root, child->getStringAttribute("relative"), path,
                                                child->getStringAttribute("sha256"));
        if (resolved == juce::File() && child->getStringAttribute("sha256").isNotEmpty())
        {
            status.setText("Preset library missing or changed. Browse to relink.", juce::dontSendNotification);
            return;
        }
        currentFile = resolved == juce::File() ? juce::File(path) : resolved;
        refreshLibraries();
        showLibrary(currentFile, child->getIntAttribute("bank"), child->getIntAttribute("program"));
        if (selectInstrument() && child->hasTagName("PRESET"))
        {
            for (std::size_t i = 0; i < sliders.size(); ++i)
                sliders[i].setValue(child->getDoubleAttribute("setting" + juce::String(static_cast<int>(i)), defaults[i]),
                                    juce::dontSendNotification);
            adjustInstrument();
        }
    }

    void storeEntry(const char* kind)
    {
        const auto index = presets.getSelectedItemIndex();
        if (index < 0 || static_cast<std::size_t>(index) >= instruments.size())
            return;
        const auto& instrument = instruments[static_cast<std::size_t>(index)];
        const auto path = currentFile.getFullPathName();
        const auto fingerprint = soundFontFingerprint(currentFile);
        if (fingerprint.isEmpty())
            return;
        auto xml = loadSettings();
        auto* existing = static_cast<juce::XmlElement*>(nullptr);
        for (auto* child : xml->getChildIterator())
            if (child->hasTagName(kind) && (child->getStringAttribute("sha256") == fingerprint
                    || (child->getStringAttribute("sha256").isEmpty() && child->getStringAttribute("file") == path))
                && child->getIntAttribute("bank") == instrument.bank
                && child->getIntAttribute("program") == instrument.program)
            {
                existing = child;
                break;
            }

        const bool isFavorite = juce::String(kind) == "FAVORITE";
        if (isFavorite && existing)
            xml->removeChildElement(existing, true);
        else
        {
            auto* child = existing ? existing : xml->createNewChildElement(kind);
            child->setAttribute("name", currentFile.getFileNameWithoutExtension() + " / " + instrument.name);
            child->setAttribute("file", path);
            child->setAttribute("relative", soundFontRelativePath(currentFile, root));
            child->setAttribute("sha256", fingerprint);
            child->setAttribute("bank", instrument.bank);
            child->setAttribute("program", instrument.program);
            if (!isFavorite)
                for (std::size_t i = 0; i < sliders.size(); ++i)
                    child->setAttribute("setting" + juce::String(static_cast<int>(i)), sliders[i].getValue());
        }

        if (userSettings.getParentDirectory().createDirectory().failed() || !xml->writeTo(userSettings))
            status.setText("Could not save SoundFont preferences", juce::dontSendNotification);
        else
            refreshEntries();
    }

    void movePreset(int direction)
    {
        const int count = presets.getNumItems();
        if (count > 0)
            presets.setSelectedItemIndex(juce::jlimit(0, count - 1, presets.getSelectedItemIndex() + direction));
    }

    void updateKeyboardRange()
    {
        stopAudition();
        keyboard.setAvailableRange(baseNote, baseNote + 35);
    }

    void stopAudition()
    {
        if (sustain.getToggleState())
        {
            sustain.setToggleState(false, juce::dontSendNotification);
            sendMidi(juce::MidiMessage::controllerEvent(1, 64, 0));
        }
        releaseAuditionNotes();
    }

    void releaseAuditionNotes()
    {
        for (int note = 0; note < 128; ++note)
            if (keys.isNoteOn(1, note))
                keys.noteOff(1, note, 0.0f);
        keys.reset();
    }

    void handleNoteOn(juce::MidiKeyboardState*, int channel, int note, float) override
    {
        sendMidi(juce::MidiMessage::noteOn(channel, note, static_cast<juce::uint8>(velocity.getValue())));
    }
    void handleNoteOff(juce::MidiKeyboardState*, int channel, int note, float) override
    {
        sendMidi(juce::MidiMessage::noteOff(channel, note));
    }

    WorkMonitor& monitor;
    juce::File root, userSettings, currentFile;
    Change onSelect;
    Adjust onAdjust;
    Send sendMidi;
    std::shared_ptr<te::AudioTrack::SoundFontDisplay> display;
    LevelMeter meter {"Instrument L/R", true};
    juce::MidiKeyboardState keys;
    SoundFontKeyboard keyboard;
    int baseNote = 48;
    int relinkBank = -1, relinkProgram = -1;
    int selectedBank = -1, selectedProgram = -1;
    juce::Array<juce::File> files;
    std::vector<SoundFontPreset> allInstruments, instruments;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ComboBox libraries, categories, presets, savedPresets, favorites;
    juce::Label status, title {{}, "SoundFont Player"};
    juce::TextButton favorite{"Favorite"}, savePreset{"Save Preset"}, browse{"Browse..."}, previous{"Prev"}, next{"Next"},
        reset{"Reset to Instrument Defaults"}, close{"X"}, octaveDown{"Octave -"}, octaveUp{"Octave +"}, panic{"Panic"};
    juce::ToggleButton sustain{"Sustain"};
    juce::TextButton auditionView{"Audition"}, adjustmentView{"Adjustments"};
    juce::Slider velocity, bend, modulation, expression;
    std::array<juce::Label, 7> labels;
    EffectParameterStyle parameterStyle;
    std::array<juce::Slider, 7> sliders;
};
}
