// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    enum Command
    {
        newProject = 100, openProject, saveProject, saveProjectAs, importAudio, exportAudio, exitApp,
        undo, redo, cut, copy, paste, duplicate, deleteItem,
        audioTrack, midiTrack, midiItem, devices, about,
        locateFile, monitoringReport, playStop, startRecording, importMidiFile, cancelRulerGesture
    };

    struct MixerTarget;
    static constexpr size_t maxInspectorEffects = 8;
    enum class EditingArea { window, inspector, timeline, tracks };
    enum class RulerHandle { none, cursor, centre, start, end };
    enum class ClipDragEdge { none, start, end };
    static constexpr int snapOff = 1, snapThirtySecond = 6, snapHalf = 7, snapBar = 8;
    static constexpr std::array timelineSnapOrder { snapBar, snapHalf, 2, 3, 4, snapThirtySecond, snapOff };
    enum class UniversalAction
    {
        cut, remove, copy, paste, up, down, left, right,
        startMinus, startPlus, endMinus, endPlus, split, trim, glue, duplicate, clone
    };

    using ItemSelection = std::set<te::EditItemID>;

    struct ActionSelection
    {
        std::optional<EditingArea> requestedArea;
        ItemSelection clips;
        ItemSelection tracks;
        ItemSelection effects;

        te::EditItemID singleTrack() const
        {
            return tracks.size() == 1 ? *tracks.begin() : te::EditItemID{};
        }

        void setClips(ItemSelection items)
        {
            tracks.clear();
            clips = std::move(items);
        }

        void selectClip(te::EditItemID id, bool toggle)
        {
            tracks.clear();
            click(clips, id, toggle);
        }

        void selectTrack(te::EditItemID id, bool toggle = false)
        {
            clips.clear();
            click(tracks, id, toggle);
        }

        EditingArea activeArea(bool hasWindow, bool hasInspector) const
        {
            if (requestedArea && (*requestedArea != EditingArea::window || hasWindow)
                && (*requestedArea != EditingArea::inspector || hasInspector))
                return *requestedArea;
            return tracks.empty() ? EditingArea::timeline : EditingArea::tracks;
        }

        static void click(ItemSelection& items, te::EditItemID id, bool toggle)
        {
            if (!toggle)
                items.clear();
            if (id.isValid() && (!toggle || items.erase(id) == 0))
                items.insert(id);
        }
    };

    struct ActionButton
    {
        ju::TextButton* button;
        UniversalAction action;
        ju::Colour colour;
    };

    enum class CloneRole { independent, parent, child };

    static void paintCloneIcon(ju::Graphics& g, CloneRole role, ju::Point<int> position)
    {
        const auto offset = ju::AffineTransform::translation(static_cast<float>(position.x), static_cast<float>(position.y));
        if (role == CloneRole::parent)
        {
            ju::Path crown;
            crown.startNewSubPath(0, 2);
            crown.lineTo(4, 5);
            crown.lineTo(8, 0);
            crown.lineTo(12, 5);
            crown.lineTo(16, 2);
            crown.lineTo(14, 12);
            crown.lineTo(2, 12);
            crown.closeSubPath();
            g.setColour(ju::Colours::gold);
            g.fillPath(crown, offset);
        }
        else if (role == CloneRole::child)
        {
            ju::Path link;
            link.addRoundedRectangle(0.5f, 3.5f, 9.0f, 5.0f, 2.5f);
            link.addRoundedRectangle(6.5f, 3.5f, 9.0f, 5.0f, 2.5f);
            g.setColour(ju::Colours::orange);
            g.strokePath(link, ju::PathStrokeType(1.35f),
                         ju::AffineTransform::rotation(-0.45f, 8.0f, 6.0f).followedBy(offset));
        }
    }

    struct AreaLabel final : ju::Label
    {
        void paintOverChildren(ju::Graphics& g) override
        {
            paintCloneIcon(g, role, { getWidth() - 25, 7 });
            if (active)
            {
                g.setColour(ju::Colours::white);
                g.drawRect(getLocalBounds(), 2);
            }
        }

        void setActive(bool next)
        {
            if (active != next)
            {
                active = next;
                repaint();
            }
        }

        CloneRole role = CloneRole::independent;
        bool active = false;
    };

    struct PanelState
    {
        explicit PanelState(ju::PropertiesFile& settings)
            : props(settings), inspectorWidth(ju::jlimit(200, 600, props.getIntValue("inspectorWidth", 270))),
              inspectorOpen(props.getBoolValue("inspectorOpen", true)),
              tallTracks(props.getBoolValue("tallTracks", false)),
              mixerOpen(props.getBoolValue("mixerOpen", false)) {}

        void save() const
        {
            props.setValue("inspectorWidth", inspectorWidth);
            props.setValue("inspectorOpen", inspectorOpen);
            props.setValue("tallTracks", tallTracks);
            props.setValue("mixerOpen", mixerOpen);
            props.saveIfNeeded();
        }

        ju::PropertiesFile& props;
        int inspectorWidth;
        bool inspectorOpen, tallTracks, mixerOpen;
    };

    static ju::PropertiesFile::Options settingsOptions()
    {
        ju::PropertiesFile::Options options;
        options.applicationName = "SimpleDAW";
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }

    #include "SongMarkers.inc"

    struct Arrangement final : ju::Component, ju::ChangeListener
    {
        explicit Arrangement(MainGui& gui) : owner(gui)
        {
            formats.registerBasicFormats();
            setWantsKeyboardFocus(true);
            setTitle("Track list and arrangement");
            setMouseClickGrabsKeyboardFocus(false);
        }

        struct Wave
        {
            Wave(Arrangement& arrangement, const ju::File& source)
                : file(source), modified(file.getLastModificationTime()), size(file.getSize()), thumbnail(512, arrangement.formats, arrangement.cache)
            {
                thumbnail.addChangeListener(&arrangement);
                thumbnail.setSource(new ju::FileInputSource(file, true));
            }

            ju::File file;
            ju::Time modified;
            ju::int64 size;
            ju::AudioThumbnail thumbnail;
        };

        void resized() override { owner.markerRow.setBounds(0, timelineHeaderHeight, getWidth(), markerHeight); }
        void paint(ju::Graphics& g) override { owner.paintArrangement(g); }
        void paintOverChildren(ju::Graphics& g) override { owner.paintArrangementSelection(g); }
        void changeListenerCallback(ju::ChangeBroadcaster*) override { repaint(); }
        void mouseDown(const ju::MouseEvent& event) override
        {
            owner.arrangementDown(event);
        }
        void mouseMove(const ju::MouseEvent& event) override
        {
            const auto* clip = owner.arrangementClipAt(event.getPosition());
            const bool resize = clip && owner.canEditClips() && owner.actionSelection.clips.contains(clip->itemID)
                && owner.clipEdgeAt(*clip, event.x) != ClipDragEdge::none;
            setMouseCursor(resize ? ju::MouseCursor::LeftRightResizeCursor : ju::MouseCursor::NormalCursor);
        }
        void mouseDrag(const ju::MouseEvent& event) override { owner.arrangementDrag(event); }
        void mouseUp(const ju::MouseEvent& event) override { owner.arrangementUp(event); }
        void mouseDoubleClick(const ju::MouseEvent& event) override { owner.arrangementDoubleClick(event); }
        void mouseWheelMove(const ju::MouseEvent& event, const ju::MouseWheelDetails& wheel) override
        {
            if (owner.arrangementRightPress)
            {
                owner.arrangementRightWheel = true;
                if (owner.pressedRulerHandle != RulerHandle::none)
                {
                    owner.resetRulerDrag();
                    repaint();
                    return;
                }
                if (owner.arrangementRightPan)
                {
                    owner.scrollTime(-(wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX)
                        * getWidth() / owner.pixelsPerSecond);
                    return;
                }
            }
            if (event.mods.isAnyMouseButtonDown())
                return;
            if (event.y < rulerHeight)
            {
                owner.scrollTimelineWheel(wheel.deltaX != 0.0f ? wheel.deltaX : wheel.deltaY);
                return;
            }
            owner.scrollTimelineWheel(wheel.deltaX);
            owner.scrollArrangementWheelRows(wheel.deltaY);
        }

        ju::AudioThumbnail& waveform(te::EditItemID id, const ju::File& file)
        {
            auto& wave = waves[id];
            if (!wave || wave->file != file || wave->size != file.getSize()
                || wave->modified != file.getLastModificationTime())
                wave = std::make_unique<Wave>(*this, file);
            return wave->thumbnail;
        }

        MainGui& owner;
        ju::AudioFormatManager formats;
        ju::AudioThumbnailCache cache { 48 };
        std::map<te::EditItemID, std::unique_ptr<Wave>> waves;
    };

    struct Splitter final : ju::Component
    {
        explicit Splitter(MainGui& gui) : owner(gui)
        {
            setMouseCursor(ju::MouseCursor::LeftRightResizeCursor);
        }
        void paint(ju::Graphics& g) override { g.fillAll(ju::Colour(0xff444444)); }
        void mouseDown(const ju::MouseEvent&) override
        {
            initial = owner.inspector.getWidth();
        }
        void mouseDrag(const ju::MouseEvent& event) override
        {
            owner.panels.inspectorWidth = ju::jlimit(200, owner.maxInspector(), initial - event.getDistanceFromDragStartX());
            owner.resized();
        }
        void mouseUp(const ju::MouseEvent&) override { owner.panels.save(); }
        MainGui& owner;
        int initial = 0;
    };

    struct Meter
    {
        explicit Meter(te::LevelMeterPlugin& plugin) : Meter(plugin.measurer) {}
        explicit Meter(te::LevelMeasurer& measurer) : source(&measurer) { measurer.addClient(client); }
        ~Meter() { if (source != nullptr) source->removeClient(client); }

        void poll(float elapsed, bool outputAudible)
        {
            const int channels = client.getNumChannelsUsed();
            float maximum = -100.0f;
            for (int ch = 0; ch < std::max(channels, 2); ++ch)
            {
                const auto db = ch < channels ? client.getAndClearAudioLevel(ch).dB : -100.0f;
                maximum = std::max(maximum, db);
                if (ch < 2)
                {
                    const auto index = static_cast<size_t>(ch);
                    trackStereo[index].update(db, elapsed);
                    stereo[index].update(outputAudible ? db : -100.0f, elapsed);
                }
            }
            reading.update(maximum, elapsed);
        }

        void resetPeak()
        {
            reading.resetPeak();
            for (auto* channels : { &trackStereo, &stereo })
                for (auto& channel : *channels)
                    channel.resetPeak();
        }

        ju::WeakReference<te::LevelMeasurer> source;
        te::LevelMeasurer::Client client;
        MeterReading reading;
        // The Track Inspector shows the same pre-mute tap as the arrangement.
        // The Mixer separately masks levels for tracks outside the audible mix.
        std::array<MeterReading, 2> trackStereo, stereo;
    };

public:
    explicit MainGui(te::Engine& e, ju::File preferences = {})
        : engine(e), settings(preferences == ju::File{} ? settingsOptions().getDefaultFile() : preferences,
                              settingsOptions()), panels(settings)
    {
        setWantsKeyboardFocus(true);
        commandManager.registerAllCommandsForTarget(this);
        commandManager.setFirstCommandTarget(this);
        setApplicationCommandManagerToWatch(&commandManager);
        addAndMakeVisible(menuBar);
        addAndMakeVisible(tunerButton);
        tunerButton.onClick = [this] { openTuner(); };
        addAndMakeVisible(arrangement);
        arrangement.addAndMakeVisible(markerRow);
        addAndMakeVisible(inspector);
        addAndMakeVisible(inspectorDivider);
        addAndMakeVisible(editingPanelArea);
        initializeMixer();
        editingPanelArea.setInterceptsMouseClicks(false, true);
        editingPanelArea.addChildComponent(outgoingEditor);
        editingPanelArea.addChildComponent(effectsEditor);
        configureBrowser();
        configureExport();
        outgoingEditor.setInterceptsMouseClicks(false, false);
        effectsEditor.addMouseListener(this, true);
        editingPanelArea.addChildComponent(pianoRoll);
        editingPanelArea.addChildComponent(drumEditor);
        drumEditor.addMouseListener(this, true);
        pianoRoll.addMouseListener(this, true);
        pianoRoll.canAccessNotes = [this](bool copying) {
            return (copying ? ordinaryTransport() : canEditClips()) && pianoRoll.clip
                && pianoRoll.clip->itemID == pianoRollClip && !panels.mixerOpen && pianoRoll.isVisible()
                && te::findClipForID(*edit, pianoRollClip) == pianoRoll.clip.get()
                && (copying ? pianoRollWritable(*pianoRoll.clip) : canEditNotes(*pianoRoll.clip));
        };
        pianoRoll.onFocus = [this] { focusPianoRoll(); };
        pianoRoll.onChange = [this] { updateControls(); };
        pianoRoll.onClose = [this] { closePianoRoll(); };
        pianoRoll.linkedMembers = [this](te::MidiClip& clip) {
            std::vector<te::MidiClip*> linked;
            for (auto* member : cloneMembers(clip))
                if (auto* midi = dynamic_cast<te::MidiClip*>(member); midi && midi != &clip)
                    linked.push_back(midi);
            return linked;
        };
        for (ju::Label* label : { &position, &status, static_cast<ju::Label*>(&inspector) })
        {
            addAndMakeVisible(*label);
            label->setColour(ju::Label::textColourId, ju::Colours::white);
            label->setFont(ju::FontOptions(16.0f, ju::Font::bold));
        }
        addAndMakeVisible(monitor);
#if SIMPLEDAW_ENABLE_SOUNDFONT
        monitor.soundFontPending = [this] {
            return pendingFontEditor || (edit && edit->getCurrentPlaybackContext() && soundFontLoadsPending());
        };
#endif
        position.setFont(ju::FontOptions(21.0f, ju::Font::bold));
        position.setJustificationType(ju::Justification::centred);
        position.setColour(ju::Label::backgroundColourId, ju::Colour(0xff122844));
        inspector.setColour(ju::Label::backgroundColourId, ju::Colour(0xff292929));
        inspector.setJustificationType(ju::Justification::centredTop);
        inspector.setInterceptsMouseClicks(true, false);
        inspector.addMouseListener(this, false);

        recordButton = &button(transportButtons, "RECORD", [this] { record(); }, 0xffa60000);
        button(transportButtons, "STOP", [this] { stop(); });
        playButton = &button(transportButtons, "PLAY", [this] { play(); }, 0xff006e17);
        pauseButton = &button(transportButtons, "PAUSE", [this] { pause(); }, 0xff735100);
        addAndMakeVisible(tempo);
        tempo.setJustification(ju::Justification::centred);
        tempo.setFont(ju::FontOptions(16.0f, ju::Font::bold));
        tempo.setTitle("Tempo");
        tempo.setTooltip("Tempo in BPM. Press Enter to apply.");
        tempo.onFocusLost = [this] { refreshControls(); };
        tempo.onReturnKey = [this] { applyTempo(); };
        combo(signature, { "2/4", "3/4", "4/4", "5/4", "6/8", "7/8", "9/8", "12/8" }, "Time signature");
        signature.onChange = [this] {
            if (ready() && signature.getSelectedId() != 0)
            {
                edit->getUndoManager().beginNewTransaction("Time signature");
                edit->tempoSequence.getTimeSigAt(editCursor).setStringTimeSig(signature.getText());
            }
        };

        recordMode = &button(transportOptions, "NORMAL", [this] {
            if (editingStopped())
            {
                setRecordingPunch(!edit->recordingPunchInOut);
                updateControls();
            }
        }, 0xff18395c);
        recordMode->setTitle("Recording mode");
        recordMode->setTooltip("Switch between Normal and time-selection Punch recording");
        loopButton = &button(transportOptions, "LOOP", [this] { toggleLoop(); }, 0xff18395c);
        clickButton = &button(metronomeControls, "METRONOME", [this] {
            settings.setValue("metronomeEnabled", !settings.getBoolValue("metronomeEnabled"));
            if (!settings.saveIfNeeded())
                report("Could not save metronome preferences");
            applyMetronomeSettings();
            updateControls();
        });
        countButton = &button(metronomeControls, "COUNT-IN", [this] {
            settings.setValue("countInEnabled", !settings.getBoolValue("countInEnabled"));
            if (!settings.saveIfNeeded())
                report("Could not save count-in preferences");
            updateControls();
        });
        constexpr std::array snapNames { "Bar", "1/2", "1/4", "1/8", "1/16", "1/32", "Off" };
        for (size_t index = 0; index < snapButtons.size(); ++index)
        {
            auto& control = snapButtons[index];
            control.setButtonText(snapNames[index]);
            control.setTitle("Timeline snap " + control.getButtonText());
            control.setTooltip(control.getTitle());
            control.setRadioGroupId(1);
            control.setClickingTogglesState(true);
            control.onClick = [this] { refreshControls(); };
            addAndMakeVisible(control);
        }
        setTimelineSnap(snapBar);

        using Action = UniversalAction;
        addActionGroup(editButtons, 0xff263e53, { { "CUT", Action::cut }, { "DELETE", Action::remove },
                                                { "COPY", Action::copy }, { "PASTE", Action::paste } });
        addActionGroup(modifyButtons, 0xff354a5e, { { "DUPLICATE", Action::duplicate }, { "CLONE", Action::clone },
                                                  { "SPLIT", Action::split }, { "TRIM", Action::trim }, { "GLUE", Action::glue } });
        undoButton = &button(historyButtons, "UNDO", [this] { useHistory(false); });
        redoButton = &button(historyButtons, "REDO", [this] { useHistory(true); });
        for (auto* control : historyButtons)
            control->setWantsKeyboardFocus(false);
        historySummary.setWantsKeyboardFocus(false);
        historySummary.setTooltip("Show command history");
        historySummary.onClick = [this] { showCommandHistory(); };
        addAndMakeVisible(historySummary);
        inspectorButton = &button(inspectorToggle, "INSPECTOR", [this] {
            if (panels.mixerOpen)
                busInspectorOpen = !busInspectorOpen;
            else
                panels.inspectorOpen = !panels.inspectorOpen;
            saveLayout();
        });
        inspectorButton->setWantsKeyboardFocus(false);
        mixerButton = &button(inspectorToggle, "ARRANGE", [this] { setMixerOpen(!panels.mixerOpen); }, 0xff693c96);
        mixerButton->setWantsKeyboardFocus(false);
        fitProject = &button(navigation, "FIT PROJECT", [this] { fitTimeline(false); }, 0xff193c57);
        fitProject->setWantsKeyboardFocus(false);

        auto configureNavigation = [](ju::Button& control) {
            control.setWantsKeyboardFocus(false);
            control.setRepeatSpeed(330, 110, 65);
        };
        auto& zoomOut = button(navigation, "ZOOM OUT", [this] { navigateZoom(0.8); }, 0xff193c57);
        zoomOut.setTooltip("Zoom out in the active workspace");
        configureNavigation(zoomOut);
        const auto arrow = [&](int dx, int dy, bool page, const char* hint, std::function<void()> action) {
            auto& control = *navigationArrows.add(new ju::DrawableButton(hint, ju::DrawableButton::ImageOnButtonBackground));
            ju::Path shape;
            for (int i = 0; i < (page ? 2 : 1); ++i)
            {
                const float x = 12.0f * i;
                shape.addTriangle(x, 0.0f, x + 10.0f, 7.0f, x, 14.0f);
            }
            shape.applyTransform(ju::AffineTransform::rotation(std::atan2(float(dy), float(dx))));
            ju::DrawablePath icon;
            icon.setPath(shape);
            icon.setFill(ju::FillType(ju::Colours::white));
            control.setImages(&icon);
            control.setColour(ju::TextButton::buttonColourId, ju::Colour(0xff193c57));
            control.setTooltip(hint);
            control.setTitle(hint);
            control.onClick = std::move(action);
            configureNavigation(control);
            addAndMakeVisible(control);
            navigation.push_back(&control);
        };
        arrow(-1, 0, true, "Scroll left one page", [this] { navigateTime(-1, true); });
        arrow(-1, 0, false, "Scroll left one bar", [this] { navigateTime(-1, false); });
        arrow(0, -1, false, "Scroll up one row", [this] { navigateRows(-1); });
        arrow(0, 1, false, "Scroll down one row", [this] { navigateRows(1); });
        arrow(1, 0, false, "Scroll right one bar", [this] { navigateTime(1, false); });
        arrow(1, 0, true, "Scroll right one page", [this] { navigateTime(1, true); });
        auto& zoomIn = button(navigation, "ZOOM IN", [this] { navigateZoom(1.25); }, 0xff193c57);
        zoomIn.setTooltip("Zoom into the active workspace");
        configureNavigation(zoomIn);
        fitSelection = &button(navigation, "FIT SELECTION", [this] { fitTimeline(true); }, 0xff193c57);
        fitSelection->setWantsKeyboardFocus(false);
        inspectorControls.addChildComponent(drumKitButton);
        inspectorControls.addChildComponent(drumCollapse);
        inspectorControls.addChildComponent(drumAudition);
        drumAudition.onClick = [this] {
            if (auto* track = resolveInspectorChannel().track)
                auditionLane(*track);
        };
        drumKitButton.onClick = [this] { editDrumLanes(false); };
        drumCollapse.onClick = [this] { editDrumLanes(true); };
        inspectorControls.addChildComponent(instrumentLabel);
        inspectorControls.addChildComponent(instrumentChoice);
        inspectorControls.addChildComponent(instrumentEdit);
        instrumentChoice.onClick = [this] { openBrowser(pluginBrowser::Mode::instrument); };
        instrumentEdit.onClick = [this] {
            if (auto* track = actionTrack(); track && inspectorContext == EditingArea::tracks)
            {
#if SIMPLEDAW_ENABLE_SOUNDFONT
                if (instrumentKind(*track) == InstrumentKind::soundFont)
                {
                    openSoundFontEditor(*track);
                    return;
                }
#endif
                if (instrumentKind(*track) == InstrumentKind::external)
                    if (auto* synth = dynamic_cast<te::ExternalPlugin*>(trackSynth(*track)))
                        openExternalPluginEditor(*synth);
            }
        };
        drumEditor.addChildComponent(drumPopup);
        for (size_t i = 0; i < drumSubdivisionButtons.size(); ++i)
        {
            auto& control = drumSubdivisionButtons[i];
            drumPopup.addAndMakeVisible(control);
            control.setButtonText(ju::String(static_cast<int>(i + 1)));
            control.setTooltip("Toggle this 64th-note subdivision");
            control.setBounds(static_cast<int>(i * 28), 0, 28, 30);
            control.setWantsKeyboardFocus(false);
            control.onClick = [this, i] {
                if (auto* clip = selectedDrumPattern(); clip && drumPopupStep && canEditFamily(*clip))
                {
                    auto editor = makeDrumEditor(*clip);
                    DrumPattern(*clip, editor).toggleSubdivision(*drumPopupStep, static_cast<int>(i), drumPopupVelocity);
                    updateControls();
                }
            };
        }
        button(inspectorButtons, "COPY SETTINGS", [this] { useInspectorSettings(false); });
        button(inspectorButtons, "APPLY SETTINGS", [this] { useInspectorSettings(true); });
        const char* busNames[] { "Master", "FX1", "FX2" };
        for (size_t index = 0; index < busSelectors.size(); ++index)
        {
            auto& button = busSelectors[index];
            button.setButtonText(busNames[index]);
            button.setColour(ju::TextButton::buttonOnColourId, ju::Colour(0xff327498));
            button.setWantsKeyboardFocus(false);
            button.onClick = [this, index] { selectInspectorBus(static_cast<InspectorBus>(index)); };
            inspector.addChildComponent(button);
        }
        inspector.setInterceptsMouseClicks(true, true);
        inspector.addAndMakeVisible(inspectorViewport);
        inspectorViewport.setViewedComponent(&inspectorControls, false);
        inspectorViewport.setScrollBarsShown(true, false);
        inspectorViewport.setScrollBarThickness(22);
        inspectorControls.addMouseListener(this, true);
        inspectorControls.addAndMakeVisible(inspectorMeter);
        inspectorMeter.onReset = [this] {
            if (auto* meter = inspectorMeterSource())
                meter->resetPeak();
            arrangement.repaint();
        };
        for (auto* control : inspectorButtons)
            inspectorControls.addAndMakeVisible(control);
        inspectorControls.addChildComponent(inspectorName);
        button(colourInspectorButtons, "COLOR", [this] { chooseInspectorColour(); });
        inspectorControls.addChildComponent(colourInspectorButtons.front());
        inspectorName.setEditable(true);
        inspectorName.setTooltip("Click to edit the name");
        inspectorName.setColour(ju::Label::backgroundColourId, ju::Colour(0xff171717));
        inspectorName.setColour(ju::Label::outlineColourId, ju::Colour(0xff858585));
        for (auto* label : { &clipGainLabel, &fadeInLabel, &fadeOutLabel })
            inspectorControls.addChildComponent(*label);
        inspectorName.onEditorShow = [this] {
            nameTarget = {};
            if (auto* track = inspectorContext == EditingArea::tracks ? actionTrack() : nullptr)
                nameTarget = track->state;
            if (auto* clip = inspectorContext == EditingArea::timeline ? selectedClip() : nullptr)
                nameTarget = clip->state;
            if (inspectorContext == EditingArea::timeline)
                if (auto* clip = selectedClip(); clip && clipDisplayName(clip->getName()) != clip->getName())
                    if (auto* editor = inspectorName.getCurrentTextEditor())
                    {
                        editor->setText(clip->getName(), false);
                        editor->selectAll();
                    }
            actionSelection.requestedArea = EditingArea::inspector;
            updateControls();
        };
        inspectorName.onTextChange = [this] {
            const auto target = std::exchange(nameTarget, ju::ValueTree{});
            if (!canEditMetadata())
                return;
            const auto name = inspectorName.getText().trim();
            if (name.isEmpty())
            {
                updateControls();
                return;
            }
            if (inspectorContext == EditingArea::tracks)
            {
                if (auto* track = actionTrack(); track && track->state == target && name != track->getName())
                {
                    edit->getUndoManager().beginNewTransaction("Rename track");
                    track->setName(name);
                }
            }
            else if (inspectorContext == EditingArea::timeline)
            {
                if (auto* clip = selectedClip(); clip && clip->state == target && canRenameClip(*clip) && name != clip->getName())
                {
                    edit->getUndoManager().beginNewTransaction("Rename clip");
                    for (auto* member : cloneMembers(*clip))
                        member->setName(name);
                }
            }
            updateControls();
        };
        auto& mute = button(trackInspectorToggles, "MUTE", [this] {
            if (panels.mixerOpen)
                toggleInspectorBusMute();
            else if (auto* track = actionTrack())
                toggleTrackMute(*track);
        });
        auto& solo = button(trackInspectorToggles, "SOLO", [this] {
            if (panels.mixerOpen)
                toggleInspectorBusSolo();
            else if (auto* track = actionTrack())
                toggleTrackSolo(*track);
        });
        configureStatusButton(mute, muteColour);
        configureStatusButton(solo, soloColour);
        inspectorControls.addChildComponent(mute);
        inspectorControls.addChildComponent(solo);
        for (auto* slider : { &inspectorVolume, &inspectorPan, &inspectorEQ[0], &inspectorEQ[1], &inspectorEQ[2] })
            slider->getProperties().set("solidMixerThumb", true);
        for (auto* slider : { &inspectorVolume, &inspectorPan, &inspectorGain,
                             &inspectorFadeIn, &inspectorFadeOut })
        {
            configureInspectorSlider(*slider);
            slider->setChangeNotificationOnlyOnRelease(true);
            inspectorControls.addChildComponent(*slider);
        }
        inspectorVolume.setName("Track volume");
        inspectorPan.setName("Track pan");
        inspectorGain.setName("Clip gain");
        inspectorFadeIn.setName("Fade in");
        inspectorFadeOut.setName("Fade out");
        for (auto* slider : { &inspectorVolume, &inspectorPan, &inspectorGain,
                             &inspectorFadeIn, &inspectorFadeOut })
            slider->setTooltip(slider->getName());
        inspectorVolume.setSliderStyle(ju::Slider::LinearHorizontal);
        mixerAutomation::configureVolume(inspectorVolume);
        inspectorVolume.setTextValueSuffix(" dB");
        inspectorVolume.setDoubleClickReturnValue(true, 0);
        mixerAutomation::configurePan(inspectorPan);
        inspectorPan.setDoubleClickReturnValue(true, 0);
        inspectorPan.textFromValueFunction = [](double value) {
            return value == 0 ? ju::String("Center")
                : ju::String(value < 0 ? "L" : "R") + ju::String(static_cast<int>(std::abs(value)));
        };
        inspectorPan.valueFromTextFunction = [](const ju::String& text) {
            const auto value = text.trim().toUpperCase();
            if (value.startsWithChar('L'))
                return -value.substring(1).getDoubleValue();
            if (value.startsWithChar('R'))
                return value.substring(1).getDoubleValue();
            return value.getDoubleValue();
        };
        inspectorGain.setRange(-60, 24, 0.1);
        inspectorGain.setTextValueSuffix(" dB");
        inspectorGain.setDoubleClickReturnValue(true, 0);
        for (auto* fade : { &inspectorFadeIn, &inspectorFadeOut })
        {
            fade->setTextValueSuffix(" s");
            fade->setDoubleClickReturnValue(true, 0);
        }
        for (auto* slider : { &inspectorVolume, &inspectorPan, &inspectorGain,
                             &inspectorVelocity, &inspectorTranspose })
            configureLiveSlider(*slider);
        inspectorVolume.onValueChange = [this] {
            changeInspectorParameter(inspectorVolume, panels.mixerOpen ? "Bus volume" : "Track volume");
        };
        inspectorPan.onValueChange = [this] {
            changeInspectorParameter(inspectorPan, panels.mixerOpen ? "Bus pan" : "Track pan");
        };
        configureMasterSendButton(inspectorMasterSend);
        inspectorControls.addChildComponent(inspectorMasterSend);
        inspectorMasterSend.onClick = [this] {
            auto* track = inspectorContext == EditingArea::tracks ? actionTrack() : nullptr;
            if (!track || !canChangeMasterSend(*track, false))
                return;
            if (const auto state = audioRouting::masterSend(*track))
            {
                auto& history = edit->getUndoManager();
                history.beginNewTransaction("Master Send");
                audioRouting::setMasterSend(*track, !*state);
                history.beginNewTransaction();
                updateControls();
            }
        };
        for (size_t index = 0; index < inspectorSends.size(); ++index)
        {
            auto& slider = inspectorSends[index];
            const auto bus = audioRouting::buses[index];
            configureSendSlider(slider, bus, 76, 26, true);
            configureLiveSlider(slider);
            slider.setLookAndFeel(&inspectorParameterStyle);
            slider.getProperties().set("solidMixerThumb", true);
            slider.onValueChange = [this, index, bus] {
                changeInspectorParameter(inspectorSends[index], bus == audioRouting::Bus::fx1 ? "FX1 send" : "FX2 send");
                refreshControls();
            };
            inspectorControls.addChildComponent(slider);
        }
        inspectorGain.onValueChange = [this] {
            if (auto* clip = inspectedAudioClip(); clip && canEditClips() && familyWritable(*clip))
            {
                beginParameterChange(inspectorGain, "Clip gain");
                for (auto* member : cloneMembers(*clip))
                    if (auto* audio = dynamic_cast<te::AudioClipBase*>(member))
                        audio->setGainDB(static_cast<float>(inspectorGain.getValue()));
                refreshControls();
            }
        };
        for (auto* slider : { &inspectorVelocity, &inspectorTranspose })
        {
            configureInspectorSlider(*slider);
            slider->setChangeNotificationOnlyOnRelease(true);
            inspectorControls.addChildComponent(*slider);
        }
        inspectorVelocity.setName("Clip velocity");
        inspectorVelocity.setTooltip("Clip velocity");
        inspectorVelocity.setRange(0, 200, 1);
        inspectorVelocity.setTextValueSuffix(" %");
        inspectorVelocity.setDoubleClickReturnValue(true, 100);
        inspectorTranspose.setName("Clip transpose");
        inspectorTranspose.setTooltip("Clip transpose");
        inspectorTranspose.setRange(-24, 24, 1);
        inspectorTranspose.setTextValueSuffix(" st");
        inspectorTranspose.setDoubleClickReturnValue(true, 0);
        inspectorVelocity.onValueChange = [this] {
            setMidiInspectorValue(midiVelocityProperty, static_cast<int>(inspectorVelocity.getValue()), 100, "Clip velocity");
        };
        inspectorTranspose.onValueChange = [this] {
            setMidiInspectorValue(midiTransposeProperty, static_cast<int>(inspectorTranspose.getValue()), 0, "Clip transpose");
        };
        clipMute.onClick = [this] {
            if (auto* clip = inspectorContext == EditingArea::timeline ? selectedClip() : nullptr; clip && canMuteClip(*clip))
            {
                edit->getUndoManager().beginNewTransaction("Clip mute");
                const bool mute = !clip->isMuted();
                for (auto* member : cloneMembers(*clip))
                    member->setMuted(mute);
                edit->restartPlayback();
                updateControls();
            }
        };
        configureStatusButton(clipMute, muteColour);
        configureItemInspector();
        inspectorControls.addChildComponent(clipMute);
        for (auto* control : { &fadeInCurve, &fadeOutCurve })
        {
            combo(*control, { "Linear", "Convex", "Concave", "S-Curve" },
                  control == &fadeInCurve ? "Fade In Curve" : "Fade Out Curve");
            inspectorControls.addChildComponent(*control);
        }
        inspectorControls.addChildComponent(inCurveLabel);
        inspectorControls.addChildComponent(outCurveLabel);
        fadeInCurve.onChange = [this] { setInspectorCurve(true); };
        fadeOutCurve.onChange = [this] { setInspectorCurve(false); };
        inspectorFadeIn.onValueChange = [this] { setInspectorFade(true); };
        inspectorFadeOut.onValueChange = [this] { setInspectorFade(false); };
        clipLoop.onClick = [this] { changeClipLoop(inspectorContext == EditingArea::timeline ? selectedClip() : nullptr, true); };
        inspectorControls.addChildComponent(clipLoop);
        inspectorControls.addChildComponent(explodeLoop);
        explodeLoop.onClick = [this] { explodeClipLoops(); };
        inspectorControls.addChildComponent(inspectorLoopCount);
        inspectorLoopCount.setEditable(true);
        inspectorLoopCount.setName("Loop count");
        inspectorLoopCount.setTitle("Loop count");
        inspectorLoopCount.setJustificationType(ju::Justification::centred);
        inspectorLoopCount.setColour(ju::Label::backgroundColourId, ju::Colour(0xff161d23));
        inspectorLoopCount.setColour(ju::Label::outlineColourId, ju::Colour(0xff67818f));
        inspectorLoopCount.setTooltip(ju::String::fromUTF8("Clip loop repeat count (1–") + ju::String(maxLoopCount) + "). Click to edit.");
        inspectorLoopCount.onEditorShow = [this] {
            auto* clip = selectedClip();
            loopTarget = clip ? clip->state : ju::ValueTree{};
        };
        inspectorLoopCount.onTextChange = [this] {
            const auto target = std::exchange(loopTarget, ju::ValueTree{});
            if (auto* clip = selectedClip(); inspectorContext == EditingArea::timeline && clip && clip->state == target)
                changeClipLoop(clip, false);
        };
        button(trackInputButtons, "INPUT", [this] { chooseInspectorInput(); });
        auto& arm = button(trackInputButtons, "RECORD ARM", [this] { armInspectorInput(); });
        configureStatusButton(arm, armColour, ju::Colours::white);
        auto& overdub = button(trackInputButtons, "OVERDUB OFF", [this] {
            auto* track = actionTrack();
            if (!editingStopped() || !track || trackType(*track) != TrackType::midi || drumMaster::isDrum(*track))
                return;
            auto& undo = edit->getUndoManager();
            undo.beginNewTransaction("Toggle MIDI overdub");
            track->state.setProperty("simpleDawMidiOverdub", !midiOverdub(*track), &undo);
            edit->markAsChanged();
            undo.beginNewTransaction();
            updateControls();
        });
        configureStatusButton(overdub, armColour, ju::Colours::white);
        overdub.setTooltip("Keep earlier clips audible during MIDI punch recording");
        for (auto* control : trackInputButtons)
            inspectorControls.addChildComponent(control);
        const char* eqLabels[] = { "LOW 100 Hz", "MID 1 kHz", "HIGH 10 kHz" };
        for (size_t index = 0; index < inspectorEQ.size(); ++index)
        {
            auto& slider = inspectorEQ[index];
            slider.setName(eqLabels[index]);
            slider.setTooltip(eqLabels[index]);
            slider.setRange(trackEQMin, trackEQMax, 0.1);
            configureInspectorSlider(slider);
            slider.setTextValueSuffix(" dB");
            slider.setDoubleClickReturnValue(true, 0);
            configureLiveSlider(slider);
            slider.onValueChange = [this, index] { setInspectorEQ(index); };
            inspectorControls.addChildComponent(slider);
        }
        for (auto* slider : { &inspectorVolume, &inspectorPan, &inspectorGain, &inspectorFadeIn,
                             &inspectorFadeOut, &inspectorVelocity, &inspectorTranspose,
                             &inspectorEQ[0], &inspectorEQ[1], &inspectorEQ[2] })
        {
            slider->setLookAndFeel(&inspectorParameterStyle);
            slider->setColour(ju::Slider::trackColourId, ju::Colour(0xff44bddb));
            slider->setTitle(slider->getName());
            // Audio clip sliders already have labels in the Inspector layout.
            slider->getProperties().set("drawParameterTitle",
                slider != &inspectorGain && slider != &inspectorFadeIn && slider != &inspectorFadeOut);
        }
        for (auto* slider : { &inspectorVolume, &inspectorPan })
            slider->getProperties().set("horizontalBarThickness", 34);
        inspectorEffects.setModel(&inspectorEffectsModel);
        inspectorEffects.setMultipleSelectionEnabled(true);
        inspectorEffects.setRowHeight(32);
        inspectorEffects.setWantsKeyboardFocus(false);
        inspectorControls.addChildComponent(inspectorEffects);
        eqBypass.onClick = [this] {
            if (auto* eq = channelEQ(resolveInspectorChannel().plugins); eq && canBypass(*eq))
                toggleEffectBypass(*eq);
            updateControls();
        };
        inspectorControls.addChildComponent(eqBypass);
        button(effectButtons, "ADD EFFECT", [this] { openBrowser(pluginBrowser::Mode::effects); });
        button(effectButtons, "ENABLE / DISABLE", [this] { toggleInspectorEffect(); });
        for (auto* button : effectButtons)
            inspectorControls.addChildComponent(button);
        button(trackCreationButtons, "+ Audio", [this] { addTrack(false); });
        button(trackCreationButtons, "+ MIDI", [this] { addTrack(true); });
        for (auto* control : trackCreationButtons)
            arrangement.addAndMakeVisible(control);
        heightButton = &button(workspaceHeightButtons, "MIN", [this] { toggleTrackHeights(); });
        arrangement.addAndMakeVisible(heightButton);
        heightButton->setWantsKeyboardFocus(false);
        heightButton->setTooltip("Toggle highlighted track heights, or all tracks when nothing is selected");
        report("Create or open a project to begin");
        if (preferences == ju::File{})
            ensureResourceDirectories();
        setSize(1440, 850);
        updateControls();
        loadVmiPorts();
        startTimerHz(30);
    }

    ~MainGui() override
    {
        diagnostics.stop();
        stopTimer();
        closeTuner();
        pianoRoll.clearProject();
        if (shortcutHost != nullptr)
        {
            shortcutHost->removeKeyListener(&saveReminder);
            shortcutHost->removeKeyListener(commandManager.getKeyMappings());
        }
        setApplicationCommandManagerToWatch(nullptr);
        menuBar.setModel(nullptr);
        stop();
        if (edit)
            edit->getTransport().removeListener(this);
        meters.clear();
    }

    // Inspector calls this on an explicit open request. Selection changes use their usual path.
    bool openEffectsEditor(te::EditItemID trackID, te::EditItemID pluginID)
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::effects, "Open or refresh effect editor");
        if (auto* plugin = dynamic_cast<te::ExternalPlugin*>(effectsEditor.resolve({ trackID, pluginID }).second))
            return openExternalPluginEditor(*plugin);

        const auto outgoing = effectsSnapshot();
        const bool sameTarget = effectsEditor.target && effectsEditor.target->track == trackID
            && effectsEditor.target->plugin == pluginID;
        if (!(sameTarget ? effectsEditor.refresh() : effectsEditor.open(trackID, pluginID)))
        {
            report("This effect editor is unavailable");
            return false;
        }
        const auto* channel = inspectorChannelTrack();
        if (!panels.mixerOpen || (trackID.isValid() && (!channel || trackID != channel->itemID)))
            setMixerOpen(false);
        closeSoundFontEditor();
        hidePianoRoll();
        hideDrumEditor();
        actionSelection.requestedArea = EditingArea::window;
        browser.setVisible(false);
        hideExport();
        effectsEditor.setVisible(true);
        effectsEditor.toFront(false);
        resized();
        slideEditorOut(outgoing);
        if (effectsEditor.isShowing())
        {
            const auto destination = editingPanelArea.getLocalBounds();
            effectsEditor.setBounds(destination.translated(0, destination.getHeight()));
            editorAnimator.animateComponent(&effectsEditor, destination, 1.0f, 220, false, 1.0, 0.0);
        }
        updateControls();
        return true;
    }

    void installWindowShortcuts(ju::Component& host)
    {
        shortcutHost = &host;
        host.addKeyListener(commandManager.getKeyMappings());
        // JUCE dispatches listeners in reverse registration order.
        saveReminder.attach(host);
    }

    void cancelRulerInteraction()
    {
        if (effectDragAnchor.isValid())
        {
            effectDragAnchor = {};
            effectDropSlot = -1;
            inspectorEffects.repaint();
            commandManager.commandStatusChanged();
        }
        if (!draggingRange && pressedRulerHandle == RulerHandle::none && !trackDragAnchor.isValid())
            return;
        trackDragAnchor = {};
        trackDropIndicator.reset();
        showMixerDrop(-1);
        resetRulerDrag();
        arrangement.repaint();
        commandManager.commandStatusChanged();
    }

    void showAudioStartupStatus(const ju::String& message) { report(message); }

    bool prepareToQuit()
    {
        if (exportEditor.busy)
        {
            exportEditor.cancelled = true;
            return false;
        }
        if (edit && (edit->getTransport().isPlaying() || countInPending()))
            stop();
        return confirmProjectChanges();
    }

    void paint(ju::Graphics& g) override { g.fillAll(ju::Colours::black); }

    void resized() override
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::gui, "Main layout and resize");
        auto area = getLocalBounds().reduced(5);
        auto menuRow = area.removeFromTop(28);
        tunerButton.setBounds(menuRow.removeFromRight(88).reduced(3, 2));
        menuBar.setBounds(menuRow);
        layoutTransport(area.removeFromTop(84));
        area.removeFromTop(4);
        auto toolbar = area.removeFromTop(42);
        const int count = static_cast<int>(actionButtons.size());
        const int cell = toolbar.getWidth() / count;
        toolbar.removeFromLeft((toolbar.getWidth() % count) / 2);
        for (const auto& slot : actionButtons)
        {
            slot.button->setVisible(true);
            slot.button->setBounds(toolbar.removeFromLeft(cell).reduced(2));
        }
        area.removeFromTop(4);
        auto strip = area.removeFromBottom(26);
        monitor.setBounds(strip.removeFromRight(WorkMonitor::stripWidth));
        status.setBounds(strip);
        navigationBounds = area.removeFromBottom(40);
        layoutNavigation(navigationBounds);

        const bool showInspector = inspectorVisible();
        for (auto& selector : busSelectors)
            selector.setVisible(panels.mixerOpen && showInspector);
        inspector.setVisible(showInspector);
        inspectorDivider.setVisible(showInspector);
        editingPanelArea.setVisible(browser.isVisible() || !panels.mixerOpen || (effectsEditor.isVisible() && isBusEffectsEditor())
                                   || editorAnimator.isAnimating(&outgoingEditor));
        mixerPanel.setVisible(panels.mixerOpen);
        for (auto* control : trackCreationButtons)
            control->setVisible(!panels.mixerOpen);
        if (showInspector)
        {
            inspector.setBounds(area.removeFromRight(ju::jmin(panels.inspectorWidth, maxInspector())));
            inspectorDivider.setBounds(area.removeFromRight(8));
            auto viewportArea = inspector.getLocalBounds();
            if (panels.mixerOpen)
            {
                viewportArea.removeFromTop(30);
                auto row = viewportArea.removeFromTop(38).reduced(6, 0);
                const int width = row.getWidth() / 3;
                for (auto& selector : busSelectors)
                    selector.setBounds(row.removeFromLeft(width).reduced(2));
            }
            else
                viewportArea.removeFromTop(inspectorContext == EditingArea::tracks ? 66 : 110);
            inspectorViewport.setBounds(viewportArea);
            const bool showTrackSends = !panels.mixerOpen && inspectorContext == EditingArea::tracks && inspectorMasterSend.isVisible();
            constexpr int sendRowHeight = 32, mainSliderHeight = 48;
            constexpr int mainControlsHeight = 2 * mainSliderHeight + LevelMeter::horizontalStereoHeight;
            const int trackContentHeight = 584 + mainControlsHeight + (showTrackSends ? 3 * sendRowHeight : 0);
            inspectorControls.setSize(std::max(0, inspectorViewport.getWidth() - inspectorViewport.getScrollBarThickness()),
                                      panels.mixerOpen ? 456 + mainControlsHeight
                                          : inspectorContext == EditingArea::tracks ? trackContentHeight : itemInspectorHeight());
            auto controls = inspectorControls.getLocalBounds().reduced(8);
            auto trackControls = controls;
            if (panels.mixerOpen)
            {
                if (selectedFxBus())
                    layoutRow({ trackInspectorToggles[0], trackInspectorToggles[1] }, trackControls.removeFromTop(38));
                else
                    layoutRow({ trackInspectorToggles[0] }, trackControls.removeFromTop(38));
            }
            else
            {
                auto identity = controls.removeFromTop(32);
                colourInspectorButtons.front()->setBounds(identity.removeFromRight(62).reduced(2));
                inspectorName.setBounds(identity);
                controls.removeFromTop(4);
                trackControls = controls;
                auto inputRow = trackControls.removeFromTop(36);
                if (instrumentChoice.isVisible())
                    trackInputButtons[2]->setBounds(inputRow.removeFromRight(116).reduced(2));
                trackInputButtons[0]->setBounds(inputRow.reduced(2));
                if (drumCollapse.isVisible())
                    layoutRow({ &drumCollapse, &drumKitButton }, inputRow);
                else
                    layoutRow({ &drumKitButton, &drumAudition }, inputRow);
                if (instrumentChoice.isVisible())
                {
                    instrumentLabel.setBounds(trackControls.removeFromTop(20).reduced(2, 0));
                    auto row = trackControls.removeFromTop(34);
                    instrumentEdit.setBounds(row.removeFromRight(66).reduced(2));
                    instrumentChoice.setBounds(row.reduced(2));
                }
                layoutRow({ trackInspectorToggles[0], trackInspectorToggles[1], trackInputButtons[1] },
                          trackControls.removeFromTop(38));
            }
            inspectorVolume.setBounds(trackControls.removeFromTop(mainSliderHeight));
            inspectorMeter.setBounds(trackControls.removeFromTop(LevelMeter::horizontalStereoHeight).reduced(2, 0));
            inspectorPan.setBounds(trackControls.removeFromTop(mainSliderHeight));
            if (showTrackSends)
            {
                inspectorMasterSend.setBounds(trackControls.removeFromTop(sendRowHeight).reduced(2));
                for (auto& send : inspectorSends)
                    send.setBounds(trackControls.removeFromTop(sendRowHeight).reduced(2));
            }
            for (auto& eq : inspectorEQ)
                eq.setBounds(trackControls.removeFromTop(32));
            eqBypass.setBounds(trackControls.removeFromTop(32).reduced(2));
            inspectorEffects.setBounds(trackControls.removeFromTop(186).reduced(2));
            layoutRow({ effectButtons[0], effectButtons[1] }, trackControls.removeFromTop(36));
            layoutRow(inspectorButtons, trackControls.removeFromTop(36));
            layoutItemInspector(controls);
        }

        if (panels.mixerOpen)
        {
            arrangement.setBounds(area.removeFromTop(rulerHeight));
            mixerPanel.setBounds(area);
            layoutMixer();
            if (editingPanelArea.isVisible())
            {
                const auto height = ju::roundToInt(0.8 * area.getHeight());
                editingPanelArea.setBounds(area.removeFromBottom(height));
                editingPanelArea.toFront(false);
                effectsEditor.setBounds(editingPanelArea.getLocalBounds());
                browser.setBounds(editingPanelArea.getLocalBounds());
            }
            return;
        }
        auto arrangementArea = area;
#if SIMPLEDAW_ENABLE_SOUNDFONT
        if (pianoRoll.isVisible() || drumEditor.isVisible())
        {
            soundFontPanel.reset();
            pendingFontEditor.reset();
        }
        if (soundFontPanel)
        {
            auto timeline = area.withTrimmedLeft(headerWidth);
            const auto height = ju::jmin(simpleDaw::SoundFontEditor::dockHeight, ju::roundToInt(0.8 * timeline.getHeight()));
            editingPanelArea.setBounds(timeline.removeFromBottom(height));
            soundFontPanel->setBounds(editingPanelArea.getLocalBounds());
            if (auto* editor = soundFontPanel->getViewedComponent())
                editor->setSize(ju::jmax(478, soundFontPanel->getMaximumVisibleWidth()), editor->getHeight());
        }
        else
#endif
        if (exportEditor.isVisible())
        {
            editorAnimator.cancelAnimation(&exportEditor, false);
            auto timeline = area.withTrimmedLeft(headerWidth);
            const auto height = std::min(278, ju::roundToInt(0.68 * timeline.getHeight()));
            editingPanelArea.setBounds(timeline.removeFromBottom(height));
            exportEditor.setBounds(editingPanelArea.getLocalBounds());
        }
        else if (browser.isVisible())
        {
            auto timeline = area.withTrimmedLeft(headerWidth);
            editingPanelArea.setBounds(timeline.removeFromBottom(ju::roundToInt(0.8 * timeline.getHeight())));
            browser.setBounds(editingPanelArea.getLocalBounds());
        }
        else if (effectsEditor.isVisible() || pianoRoll.isVisible() || drumEditor.isVisible())
        {
            auto timeline = area.withTrimmedLeft(headerWidth);
            ju::Component* editor = drumEditor.isVisible() ? static_cast<ju::Component*>(&drumEditor)
                : pianoRoll.isVisible() ? static_cast<ju::Component*>(&pianoRoll) : static_cast<ju::Component*>(&effectsEditor);
            editorAnimator.cancelAnimation(editor, false);
            // Effects needs its existing dock height for the parameter controls at minimum window size.
            auto reservedHeight = editor == &effectsEditor ? 0 : rulerHeight;
            if (editor != &effectsEditor)
            {
                const auto* clip = editor == &drumEditor ? selectedDrumPattern()
                    : edit ? te::findClipForID(*edit, pianoRollClip) : nullptr;
                const auto* track = clip ? dynamic_cast<const te::AudioTrack*>(clip->getTrack()) : nullptr;
                reservedHeight += heightForTrack(track);
            }
            const auto dockHeight = std::min(ju::roundToInt(0.8 * timeline.getHeight()),
                std::max(0, timeline.getHeight() - reservedHeight));
            editingPanelArea.setBounds(timeline.removeFromBottom(dockHeight));
            if (editor != &effectsEditor)
                arrangementArea.setBottom(timeline.getBottom());
            editor->setBounds(editingPanelArea.getLocalBounds());
        }
        arrangement.setBounds(arrangementArea);
        auto header = arrangement.getLocalBounds().withWidth(headerWidth).reduced(7, 0);
        layoutRow(trackCreationButtons, header.withTrimmedTop(57).withHeight(32));
        heightButton->setBounds(header.removeFromRight(56).withY(14).withHeight(28));
        if (drumEditor.isVisible())
        {
            fitDrumViewport(drumViewStart);
            scrollDrumRows(0);
        }
        scrollRows(0);
        if (edit && (pianoRoll.isVisible() || drumEditor.isVisible()))
            if (const auto* clip = drumEditor.isVisible() ? static_cast<te::Clip*>(selectedDrumPattern())
                    : te::findClipForID(*edit, pianoRollClip))
                if (const auto row = visibleTracks().indexOf(dynamic_cast<te::AudioTrack*>(clip->getTrack())); row >= 0)
                    revealTrack(row);
    }

    #include "../tests/NativeAutomation.inc"
    #include "../tests/AutomationSliders.inc"
    #include "../tests/AutomationWorkspace.inc"
    #include "../tests/VmiApplication.inc"
    #include "../tests/Markers.inc"
    #include "../tests/SaveHistory.inc"
    #include "../tests/MixerHistory.inc"
    #include "../tests/HostedTransport.inc"
    #include "../tests/SendTransactions.inc"
    #include "../tests/ProjectPreferences.inc"
    #include "../tests/RoutingExport.inc"
    #include "../tests/DrumGrid.inc"
    #include "../tests/DrumPlayback.inc"
    #include "../tests/ExternalPluginWindows.inc"
    #include "../tests/ExternalPluginState.inc"
    bool ensureTestArrangementTracks(int count)
    {
        const auto current = audioRouting::arrangementTracks(*edit).size();
        ensureTypedAudioTracks(*edit, te::getAudioTracks(*edit).size() + std::max(0, count - current));
        return audioRouting::arrangementTracks(*edit).size() >= count && audioRouting::prepare(*edit);
    }

    static bool testEffectsEditor(te::Engine& engine);

    static bool testPlacement(te::Engine& engine)
    {
        auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-universal-actions", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        const auto project = dir.getChildFile("test.tracktionedit");
        const auto audio = dir.getChildFile("test.wav");
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "Universal Actions: %s\n", step);
            return passed;
        };
        MainGui gui(engine, dir.getChildFile("gui.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        const auto seconds = te::TimePosition::fromSeconds<double>;
        gui.setTimelineSnap(snapBar);
        auto& meter = gui.edit->tempoSequence.getTimeSigAt(seconds(0));
        meter.setStringTimeSig("7/8");
        const auto firstBar = gui.barTime(1);
        const auto wholeBar = gui.timelineMoveDelta(seconds(0), false);
        if (!check(firstBar > seconds(0) && wholeBar && seconds(0) + *wholeBar == firstBar
            && gui.snapSeconds(firstBar.inSeconds() * 0.8) == firstBar.inSeconds(),
            "bar snap follows the 7/8 meter"))
            return false;
        meter.setStringTimeSig("4/4");

        const auto checkThresholds = [&](int grid, double increment, double anchor) {
            gui.setTimelineSnap(grid);
            gui.draggingRange = true;
            gui.dragAnchor = anchor;
            const auto fixed = seconds(8.0);
            // Increase and then decrease the same drag without resetting its anchor.
            for (const auto direction : { 1, -1 })
                for (const auto& [steps, length] : std::array<std::pair<double, int>, 13> {{
                    { 0.49, 0 }, { 0.50, 1 }, { 0.51, 1 }, { 1.49, 1 }, { 1.50, 2 }, { 1.51, 2 },
                    { 2.49, 2 }, { 2.50, 3 }, { 2.51, 3 }, { 2.49, 2 }, { 1.49, 1 }, { 0.49, 0 }, { 0.0, 0 }
                }})
                {
                    gui.updateDragPreview(anchor + direction * steps * increment);
                    const auto& range = gui.rangePreview;
                    if (length == 0)
                    {
                        if (!check(!range, "below halfway creates no range, including when shrinking"))
                            return false;
                    }
                    else
                    {
                        const auto endpoint = seconds(8.0 + direction * length * increment);
                        if (!check(range
                            && std::abs((range->getStart() - std::min(fixed, endpoint)).inSeconds()) < 1.0e-9
                            && std::abs((range->getEnd() - std::max(fixed, endpoint)).inSeconds()) < 1.0e-9,
                            "halfway snaps to the next division in either direction"))
                            return false;
                    }
                }
            gui.draggingRange = false;
            return true;
        };
        if (!checkThresholds(snapBar, gui.barTime(1).inSeconds(), 8.2)
            || !checkThresholds(4, 0.125, 8.02)
            || !checkThresholds(snapOff, 0.010, 8.002))
            return false;
        gui.setTimelineSnap(1);
        return writeTestWave(audio) && testClipPlacementAndMinimum(gui, engine, project, audio, check);
    }

    static bool testMidiImport(te::Engine& engine)
    {
        auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-midi-import", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        const auto project = dir.getChildFile("import.tracktionedit");
        const auto file = dir.getChildFile("conductor.mid");
        const auto writeMidi = [](const ju::File& target, bool multipleNotes) {
            ju::MidiFile midi;
            midi.setTicksPerQuarterNote(480);
            ju::MidiMessageSequence conductor;
            conductor.addEvent(ju::MidiMessage::tempoMetaEvent(1000000));
            midi.addTrack(conductor);
            ju::MidiMessageSequence notes;
            notes.addEvent(ju::MidiMessage::noteOn(1, 64, static_cast<ju::uint8>(91)), 240);
            notes.addEvent(ju::MidiMessage::noteOff(1, 64), 600);
            midi.addTrack(notes);
            if (multipleNotes)
                midi.addTrack(notes);
            ju::FileOutputStream stream(target);
            return stream.openedOk() && midi.writeTo(stream, 1);
        };
        if (!writeMidi(file, false))
            return false;

        MainGui gui(engine, dir.getChildFile("gui.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        if (!gui.ensureTestArrangementTracks(2))
            return false;
        auto* midiTrack = gui.trackAt(0);
        auto* audioTrack = gui.trackAt(1);
        midiTrack->state.setProperty(trackTypeProperty, "MIDI", nullptr);
        audioTrack->state.setProperty(trackTypeProperty, "Audio", nullptr);
        const auto start = te::TimePosition::fromSeconds(2.0);
        const auto multiple = dir.getChildFile("multiple.mid");
        if (!writeMidi(multiple, true)
            || gui.importMidi(*audioTrack, file, start).wasOk()
            || gui.importMidi(*midiTrack, multiple, start).wasOk()
            || gui.importMidi(*midiTrack, dir.getChildFile("missing.mid"), start).wasOk()
            || !midiTrack->getClips().isEmpty() || !audioTrack->getClips().isEmpty())
            return false;

        const auto bpm = gui.edit->tempoSequence.getTempoAt(start).getBpm();
        if (gui.importMidi(*midiTrack, file, start).failed())
            return false;
        const auto id = gui.selectedClip()->itemID;
        const auto verify = [&](te::Edit& editToCheck) {
            auto* clip = dynamic_cast<te::MidiClip*>(te::findClipForID(editToCheck, id));
            if (!clip || clip->getPosition().getStart() != start
                || editToCheck.tempoSequence.getTempoAt(start).getBpm() != bpm)
                return false;
            const auto& notes = clip->getSequence().getNotes();
            return notes.size() == 1 && notes[0]->getNoteNumber() == 64 && notes[0]->getVelocity() == 91
                && notes[0]->getStartBeat().inBeats() == 0.5
                && notes[0]->getLengthBeats().inBeats() == 0.75;
        };
        if (!verify(*gui.edit))
            return false;
        gui.useHistory(false);
        if (!midiTrack->getClips().isEmpty())
            return false;
        gui.useHistory(true);
        if (!verify(*gui.edit) || !gui.save())
            return false;
        auto reopened = te::loadEditFromFile(engine, project);
        return reopened && verify(*reopened);
    }

    static bool testSplitAndTrim(MainGui& gui, te::Clip& clip)
    {
        using Action = UniversalAction;
        const auto original = clip.getPosition();
        const auto length = original.getLength();
        const auto start = original.getStart();
        const auto middle = start + length / 2;
        auto* track = static_cast<te::AudioTrack*>(clip.getTrack());
        const auto count = track->getClips().size();
        gui.setTimelineSnap(1);
        gui.actionSelection.setClips({ clip.itemID });
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.editCursor = start;
        gui.timeSelection.reset();
        gui.updateControls();
        if (gui.canDispatch(Action::split) || gui.canDispatch(Action::trim))
            return false;
        gui.editCursor = middle;
        gui.timeSelection = te::TimeRange(start + length / 4, middle);
        if (!gui.canDispatch(Action::split) || !gui.canDispatch(Action::trim))
            return false;
        gui.dispatchAction(Action::trim);
        if (clip.getPosition().time != *gui.timeSelection
            || std::abs((clip.getPosition().getOffset() - original.getOffset() - length / 4).inSeconds()) > 1e-8)
            return false;
        gui.useHistory(false);
        if (clip.getPosition() != original)
            return false;
        gui.useHistory(true);
        if (clip.getPosition().time != *gui.timeSelection)
            return false;
        gui.useHistory(false);
        gui.dispatchAction(Action::split);
        if (gui.actionSelection.clips.size() != 2 || track->getClips().size() != count + 1
            || clip.getPosition().getEnd() != middle
            || gui.canDispatch(Action::split) || gui.canDispatch(Action::trim))
            return false;
        const auto results = gui.selectedClips();
        for (auto* result : results)
            if (auto* audio = dynamic_cast<te::AudioClipBase*>(result))
                if ((result == &clip ? audio->getFadeOut() : audio->getFadeIn()) != te::TimeDuration{})
                    return false;
        for (auto* result : results)
            if (result->getName() != clip.getName() || result->isMuted() != clip.isMuted()
                || result->state.getProperty(midiVelocityProperty) != clip.state.getProperty(midiVelocityProperty)
                || result->state.getProperty(midiTransposeProperty) != clip.state.getProperty(midiTransposeProperty))
                return false;
        gui.useHistory(false);
        return track->getClips().size() == count && clip.getPosition() == original;
    }

    static bool testMidiPunch(te::Engine& engine, const ju::File& dir, bool overdub)
    {
        const auto project = dir.getChildFile("punch.tracktionedit");
        MainGui gui(engine, dir.getChildFile("punch.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(true);
        auto* silent = gui.actionTrack();
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!silent || !track || silent == track || midiOverdub(*track))
            return false;
        if (overdub)
            static_cast<ju::Button*>(gui.trackInputButtons[2])->onClick();
        if (midiOverdub(*track) != overdub || midiOverdub(*silent))
            return false;

        const auto time = [](double seconds) { return te::TimePosition::fromSeconds(seconds); };
        const te::TimeRange window { time(1), time(3) };
        for (double rate : { 44100.0, 48000.0, 96000.0 })
            if (sharesPunchFrame({ time(0), time(1 + 0.25 / rate) }, window, rate)
                || sharesPunchFrame({ time(3 - 0.25 / rate), time(4) }, window, rate)
                || !sharesPunchFrame({ time(0), time(1 + 1.0 / rate) }, window, rate)
                || !sharesPunchFrame({ time(3 - 1.0 / rate), time(4) }, window, rate))
                return false;
        auto original = te::insertMIDIClip(*track, "Original", window);
        auto untouched = te::insertMIDIClip(*silent, "Silent destination", { time(0), time(4) });
        if (!original || !untouched)
            return false;
        untouched->setMuted(true);
        untouched->getSequence().addNote(60, {}, te::BeatDuration::fromBeats(1), 90, 0, nullptr);
        const auto before = untouched->state.createCopy();
        const auto originalState = original->state.createCopy();
        gui.setRecordingPunch(true);
        gui.setLoopEnabled(false);
        PunchDestinations targets;
        for (auto* destination : { track, silent })
        {
            targets[destination->itemID].inputs = 1;
            targets[destination->itemID].midi = true;
        }
        // Like audio, a single pass in a gap is a one-member group.
        // Switching back to an ordinary item must restore its MIDI controls.
        auto& undo = gui.edit->getUndoManager();
        const te::TimeRange gap { time(0.25), time(0.75) };
        silent->state.setProperty("simpleDawMidiOverdub", overdub, nullptr);
        if (!gui.preparePunch(targets, gap))
            return false;
        auto single = te::insertMIDIClip(*track, "Single", gap);
        auto overOriginal = te::insertMIDIClip(*silent, "Over original", gap);
        if (!single || !overOriginal)
            return false;
        for (auto* take : { single.get(), overOriginal.get() })
        {
            take->getSequence().addNote(60, {}, te::BeatDuration::fromBeats(0.5), 90, 0, nullptr);
            gui.edit->midiPunchResults.inserted.emplace_back(take->getTrack()->itemID, take->itemID);
        }
        if (!gui.finishPunch(true) || !gui.punchDestinations.empty() || single->isMuted()
            || takeNumber(*single) != 1 || alternativesFor(single.get()).size() != 1)
            return false;
        const auto split = alternativesFor(overOriginal.get());
        if (split.size() != 2 || !split.count(0) || !split.count(1) || split.at(0).size() != 1
            || !split.at(0).front()->isMuted() || overOriginal->isMuted() || silent->getClips().size() != 4)
            return false;
        // Auditioning an already muted Original must not unmute it.
        if (!gui.selectMidiMember(*split.at(0).front()) || !split.at(0).front()->isMuted()
            || overOriginal->isMuted() == overdub || !undo.undo() || overOriginal->isMuted())
            return false;
        silent->state.removeProperty("simpleDawMidiOverdub", nullptr);
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.actionSelection.selectClip(single->itemID, false);
        gui.updateControls();
        if (!gui.takeCount.isVisible() || !gui.activeTake.isVisible() || gui.deleteTake.isEnabled()
            || gui.muteTake.isVisible() != overdub || gui.soloTake.isVisible() != overdub || !gui.mergeTakes.isVisible()
            || !gui.keepTake.isEnabled() || gui.inspectorVelocity.isVisible() || gui.inspectorTranspose.isVisible()
            || gui.clipLoop.isVisible() || gui.clipMute.isVisible())
            return false;
        gui.actionSelection.selectClip(original->itemID, false);
        gui.updateControls();
        if (gui.takeCount.isVisible() || gui.activeTake.isVisible() || gui.keepTake.isVisible()
            || !gui.inspectorVelocity.isVisible() || !gui.inspectorTranspose.isVisible()
            || !gui.clipLoop.isVisible() || !gui.clipMute.isVisible() || !undo.undo())
            return false;

        gui.timeSelection = window;
        gui.setLoopEnabled(true);
        auto& transport = gui.edit->getTransport();
        if (!transport.looping.get() || transport.getLoopRange() != window)
            return false;
        // An entirely empty session rolls back both split and unsplit clips.
        if (!gui.preparePunch(targets, window) || transport.looping.get() || !gui.loopEnabled()
            || gui.finishPunch(false) || !transport.looping.get()
            || silent->getClips().size() != 1 || !untouched->state.isEquivalentTo(before)
            || !original->state.isEquivalentTo(originalState))
            return false;
        if (!gui.preparePunch(targets, window) || original->isMuted() == overdub)
            return false;
        // An empty first pass must not consume a number or terminate repetition.
        if (gui.finishPunch(true) || !gui.prepareNextPass(targets, window))
            return false;
        auto first = te::insertMIDIClip(*track, "Controller", window);
        if (!first)
            return false;
        first->getSequence().addControllerEvent({}, 1, 64 << 7, nullptr);
        gui.edit->midiPunchResults.inserted.emplace_back(track->itemID, first->itemID);
        if (!gui.finishPunch(true) || takeNumber(*first) != 1 || !gui.prepareNextPass(targets, window)
            || first->isMuted() == overdub || gui.finishPunch(true) || first->isMuted()
            || !gui.prepareNextPass(targets, window))
            return false;
        auto last = te::insertMIDIClip(*track, "Partial", { time(1), time(1.05) });
        if (!last)
            return false;
        last->getSequence().addNote(64, {}, te::BeatDuration::fromBeats(0.01), 90, 0, nullptr);
        gui.edit->midiPunchResults.inserted.emplace_back(track->itemID, last->itemID);
        if (!gui.finishPunch(false) || gui.repeatPunch || takeNumber(*last) != 2 || last->isMuted()
            || first->isMuted() == overdub || original->isMuted() == overdub
            || silent->getClips().size() != 1 || !untouched->state.isEquivalentTo(before))
            return false;
        const auto takes = alternativesFor(last.get());
        if (!transport.looping.get() || takes.size() != 3 || !takes.count(0) || !takes.count(1)
            || !takes.count(2) || takeNumber(*original) != 0
            || first->state["simpleDawTakeAlternative"] == last->state["simpleDawTakeAlternative"])
            return false;
        // The track switch now describes the next recording, not this group.
        track->state.setProperty("simpleDawMidiOverdub", !overdub, nullptr);
        const auto firstName = first->getName() + (overdub ? " (D1)" : " (T1)");
        const auto lastName = last->getName() + (overdub ? " (D2)" : " (T2)");
        for (auto* member : { original.get(), first.get(), last.get() })
            if (!member->state.hasProperty("simpleDawTakeOverdub") || overdubTake(*member) != overdub)
                return false;
        if (takeName(*first, first->getName()) != firstName || takeName(*first, firstName) != firstName
            || takeName(*last, last->getName()) != lastName || midiOverdub(*track) == overdub)
            return false;
        // Exercise B2 against the actual punch groups, including the short last pass.
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.actionSelection.selectClip(last->itemID, false);
        gui.updateControls();
        const int row = gui.visibleTracks().indexOf(track);
        const auto point = gui.clipBounds(last->getPosition().time, gui.rowTop(row), gui.rowHeight(row)).getCentre();
        const auto firstAudition = [&] {
            return last->isMuted() != overdub && !first->isMuted() && original->isMuted() != overdub
                && first->getPosition().time == window && original->getPosition().time == window
                && gui.selectedClips().size() == 3 && alternativesFor(first.get()) == takes;
        };
        if (gui.selectedClip() != last.get() || gui.activeTake.getSelectedId() != 3
            || gui.activeTake.getText() != (overdub ? "D2" : "T2") || gui.inspectorName.getText() != lastName
            || gui.midiMemberAt(*last, point, row, true) != first.get()
            || gui.midiMemberAt(*first, point, row, true) != original.get()
            || gui.midiMemberAt(*original, point, row, true) != last.get())
            return false;
        if (!gui.selectMidiMember(*original) || original->isMuted() || first->isMuted() == overdub
            || last->isMuted() == overdub || !undo.undo() || last->isMuted() || original->isMuted() == overdub)
            return false;
        gui.updateControls();
        gui.activeTake.setSelectedId(2, ju::sendNotificationSync);
        if (gui.selectedClip() != first.get() || gui.arrangementClipAt(point) != first.get()
            || !firstAudition() || !gui.pianoRollWritable(*first) || gui.pianoRollWritable(*last)
            || gui.familyWritable(*first))
            return false;
        gui.explodeTakes.onClick();
        if (first->getName() != firstName || last->getName() != lastName || clipLock::takeMember(*first)
            || first->state.hasProperty("simpleDawTakeOverdub") || !undo.undo() || !firstAudition())
            return false;
        gui.updateControls();
        last->state.setProperty(clipLock::property, true, nullptr);
        if (gui.pianoRollWritable(*first) || gui.selectMidiMember(*original))
            return false;
        last->state.removeProperty(clipLock::property, nullptr);
        const auto now = ju::Time::getCurrentTime();
        const auto click = [&](int count) {
            return ju::MouseEvent(ju::Desktop::getInstance().getMainMouseSource(), point.toFloat(),
                ju::ModifierKeys(ju::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0,
                &gui.arrangement, &gui.arrangement, now, point.toFloat(), now, count, false);
        };
        gui.arrangement.mouseDown(click(1));
        gui.arrangement.mouseUp(click(1));
        const auto pending = gui.midiClickGeneration;
        gui.arrangement.mouseDown(click(2));
        gui.arrangement.mouseDoubleClick(click(2));
        gui.arrangement.mouseUp(click(2));
        if (pending == gui.midiClickGeneration || !gui.pianoRoll.isVisible() || !gui.pianoRoll.editable
            || gui.pianoRoll.clip.get() != first.get() || gui.selectedClip() != first.get())
            return false;
        const auto sibling = last->state.createCopy();
        if (gui.pianoRoll.mutation().insert({ { {}, 0, 0.25, 64, 91 } }, "Edit MIDI take").size() != 1
            || !last->state.isEquivalentTo(sibling) || !firstAudition() || !gui.save())
            return false;
        {
            auto reopened = te::loadEditFromFile(engine, project);
            auto* saved = reopened ? dynamic_cast<te::MidiClip*>(te::findClipForID(*reopened, first->itemID)) : nullptr;
            auto* savedTrack = saved ? dynamic_cast<te::AudioTrack*>(saved->getTrack()) : nullptr;
            if (!savedTrack || !visibleTake(*saved) || saved->isMuted() || midiOverdub(*savedTrack) == overdub
                || alternativesFor(saved).size() != 3 || MidiNoteEditor(*saved).notes().size() != 1)
                return false;
            // Simulate a pre-CB1 project in the detached copy.
            for (auto* member : savedTrack->getClips())
            {
                if (!member->state.hasProperty("simpleDawTakeOverdub") || overdubTake(*member) != overdub
                    || member->isMuted() != (!overdub && takeNumber(*member) != 1))
                    return false;
                member->state.removeProperty("simpleDawTakeOverdub", nullptr);
            }
            restoreTakeModes(*savedTrack);
            if (needsMidiAudition(*saved) || needsMidiAudition(*alternativesFor(saved).at(2).front()) == overdub)
                return false;
            for (auto* member : savedTrack->getClips())
                if (!member->state.hasProperty("simpleDawTakeOverdub") || overdubTake(*member) != overdub
                    || member->isMuted() != (!overdub && takeNumber(*member) != 1))
                    return false;
        }
        if (!undo.undo() || !MidiNoteEditor(*first).notes().empty() || !firstAudition()
            || !undo.redo() || MidiNoteEditor(*first).notes().size() != 1 || !undo.undo()
            || !undo.undo() || !visibleTake(*last) || visibleTake(*first)
            || last->isMuted() || first->isMuted() == overdub || !undo.redo() || !firstAudition() || !undo.undo())
            return false;
        track->state.setProperty("simpleDawMidiOverdub", overdub, nullptr);
        return undo.undo() && track->getClips().size() == 1 && original->state.isEquivalentTo(originalState)
            && undo.redo() && track->getClips().size() == 3 && silent->getClips().size() == 1
            && untouched->state.isEquivalentTo(before) && midiOverdub(*track) == overdub;
    }

    static bool testEmittedNoteRelease()
    {
        simpleDaw::MidiPlaybackNotes notes;
        std::vector<std::pair<int, int>> released;
        const auto off = [&](ju::MidiMessage message) {
            released.emplace_back(message.isNoteOff() ? message.getChannel() : 0, message.getNoteNumber());
        };
        const auto start = [&](int channel, int pitch, int shift) {
            auto message = ju::MidiMessage::noteOn(channel, pitch, 1.0f);
            return notes.map(message, shift, 100, off, true);
        };
        if (!start(3, 60, 12) || !start(4, 50, -12) || !start(3, 120, 12) || !start(3, 121, 12))
            return false;
        // The two clamped pitches retrigger one key. Removing its old owner
        // must not silence the new owner. The other channel is untouched.
        simpleDaw::MidiPlaybackNotes::PitchMask removed {};
        removed[60] = removed[120] = true;
        notes.release(off, &removed);
        if (released != std::vector<std::pair<int, int>> { { 3, 127 }, { 3, 72 } })
            return false;
        auto stale = ju::MidiMessage::noteOff(3, 60);
        if (notes.map(stale, -24, 100, off))
            return false;
        notes.release(off);
        notes.release(off);
        return released == std::vector<std::pair<int, int>> { { 3, 127 }, { 3, 72 }, { 3, 127 }, { 4, 38 } };
    }

    static bool testMidiInspector(te::Engine& engine)
    {
        if (!testEmittedNoteRelease())
            return false;
        const auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-midi-inspector", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        if (!testMidiPunch(engine, dir, false) || !testMidiPunch(engine, dir, true) || !testTakeMerge(engine, dir))
            return false;
        const auto project = dir.getChildFile("inspector.tracktionedit");
        MainGui gui(engine, dir.getChildFile("gui.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!track)
            return false;
        auto clip = te::insertMIDIClip(*track, "MIDI fixture",
            { te::TimePosition{}, te::TimePosition::fromSeconds(2) });
        if (!clip)
            return false;
        clip->getSequence().addNote(120, te::BeatPosition{}, te::BeatDuration::fromBeats(1), 90, 0, nullptr);
        gui.actionSelection.setClips({ clip->itemID });
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.updateControls();

        const auto verify = [](te::MidiClip& item, int expectedPitch, int expectedVelocity) {
            const auto events = item.getSequence().exportToPlaybackMidiSequence(item, te::MidiList::TimeBase::beatsRaw, false);
            int ons = 0;
            int offs = 0;
            for (const auto* event : events)
            {
                const auto& message = event->message;
                if (!message.isNoteOn() && !message.isNoteOff())
                    continue;
                if (message.getNoteNumber() != expectedPitch)
                    return false;
                if (message.isNoteOn())
                {
                    if (message.getVelocity() != expectedVelocity)
                        return false;
                    ++ons;
                }
                else
                    ++offs;
            }
            const auto count = expectedVelocity == 0 ? 0 : 1;
            const auto& notes = item.getSequence().getNotes();
            return ons == count && offs == count && notes.size() == 1
                && notes[0]->getNoteNumber() == 120 && notes[0]->getVelocity() == 90
                && notes[0]->getLengthBeats().inBeats() == 1;
        };

        if (!verify(*clip, 120, 90) || !liveClipSupported(*clip))
            return false;
        {
            const auto state = clip->state.createCopy();
            const auto history = gui.edit->getUndoManager().getUndoDescription();
            const ju::ScopedValueSetter<bool> transition(gui.recordingTransition, true);
            gui.setMidiInspectorValue(midiTransposeProperty, 12, 0, "Rejected transpose");
            gui.clipMute.onClick();
            gui.itemLock.onClick();
            gui.changeClipLoop(clip.get(), true);
            if (!state.isEquivalentTo(clip->state) || gui.edit->getUndoManager().getUndoDescription() != history)
                return false;
        }
        gui.setMidiInspectorValue(midiTransposeProperty, 24, 0, "Transpose");
        gui.setMidiInspectorValue(midiVelocityProperty, 200, 100, "Velocity");
        if (!verify(*clip, 127, 127))
            return false;
        gui.setMidiInspectorValue(midiVelocityProperty, 0, 100, "Velocity");
        if (!verify(*clip, 127, 0))
            return false;
        gui.useHistory(false);
        if (!verify(*clip, 127, 127))
            return false;
        gui.setMidiInspectorValue(midiTransposeProperty, -24, 0, "Transpose");
        if (!verify(*clip, 96, 127) || !gui.save())
            return false;
        auto reopened = te::loadEditFromFile(engine, project);
        auto* restored = reopened ? dynamic_cast<te::MidiClip*>(te::findClipForID(*reopened, clip->itemID)) : nullptr;
        if (!restored || !verify(*restored, 96, 127))
            return false;
        const auto inherited = gui.trackColour(*track);
        if (!gui.colourInspectorButtons.front()->isVisible())
            return false;
        gui.edit->getUndoManager().beginNewTransaction("Change color");
        gui.setClipShade(*clip, 1);
        if (gui.inspectedClipColour(*clip) != inherited.darker(0.35f) || !gui.save())
            return false;
        auto shaded = te::loadEditFromFile(engine, project);
        auto* shadedClip = shaded ? te::findClipForID(*shaded, clip->itemID) : nullptr;
        if (!shadedClip || shadedClip->state[clipShadeProperty] != clip->state[clipShadeProperty])
            return false;
        gui.edit->getUndoManager().beginNewTransaction("Track color");
        gui.setClipShade(*clip, 3);
        if (gui.inspectedClipColour(*clip) != inherited)
            return false;
        gui.useHistory(false);
        if (gui.inspectedClipColour(*clip) != inherited.darker(0.35f))
            return false;
        gui.clipMute.onClick();
        if (!clip->isMuted() || track->isMuted(false) || !gui.clipMute.getToggleState()
            || gui.clipMute.getButtonText() != "CLIP MUTED")
            return false;
        gui.useHistory(false);
        return !clip->isMuted() && testSplitAndTrim(gui, *clip);
    }

    #include "../tests/ClipGlue.inc"

    static bool testInspectorLoop(te::Engine& engine)
    {
        const auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-inspector-loop", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        const auto project = dir.getChildFile("loop.tracktionedit");
        MainGui gui(engine, dir.getChildFile("gui.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        const auto start = te::TimePosition::fromSeconds(1);
        const auto pattern = te::TimeDuration::fromSeconds(1);
        auto midi = te::insertMIDIClip(*track, "Pattern", { start, pattern });
        if (!midi || !gui.setClipLoop(*midi, true, 1) || !midi->isLooping()
            || !gui.setClipLoop(*midi, true, 3) || midi->getPosition().getLength() != pattern * 3)
            return false;
        gui.useHistory(false);
        if (midi->getPosition().getLength() != pattern)
            return false;
        gui.useHistory(true);
        gui.setTimelineSnap(1);
        auto size = gui.clipChanges(UniversalAction::endPlus, { midi.get() });
        if (!gui.applyClipChanges(size, "Resize loop")
            || std::abs(midi->getPosition().getLength().inSeconds() - 3.03) > 1.0e-6)
            return false;
        gui.useHistory(false);
        if (!gui.setClipLoop(*midi, false, 3) || midi->isLooping()
            || midi->getPosition().getLength() != pattern || !gui.setClipLoop(*midi, true, 3))
            return false;

        const auto checkExplosion = [&](te::Clip& loop, int count) {
            const auto before = loop.getPosition();
            gui.actionSelection.setClips({ loop.itemID });
            gui.actionSelection.requestedArea = EditingArea::timeline;
            gui.updateControls();
            gui.explodeClipLoops();
            if (track->getClips().size() != count || loop.isLooping())
                return false;
            auto next = before.getStart();
            for (auto* piece : track->getClips())
            {
                const auto pos = piece->getPosition();
                if (piece->isLooping() || pos.getStart() != next || pos.getLength() <= te::TimeDuration{})
                    return false;
                if (auto* audio = dynamic_cast<te::WaveAudioClip*>(piece))
                {
                    if (audio->getOriginalFile() != static_cast<te::WaveAudioClip&>(loop).getOriginalFile())
                        return false;
                }
                else if (pos.getOffset() != (piece == &loop ? before.getOffset() : te::TimeDuration{}))
                    return false;
                next = pos.getEnd();
            }
            gui.useHistory(false);
            return next == before.getEnd() && track->getClips().size() == 1
                && loop.isLooping() && loop.getPosition() == before;
        };
        const auto full = midi->getPosition();
        const auto quarter = pattern / 4.0;
        midi->setPosition({ { start, start + pattern * 2 }, quarter });
        if (!checkExplosion(*midi, 3))
            return false;
        midi->setPosition(full);

        gui.addTrack(false);
        track = gui.actionTrack();
        const auto wave = dir.getChildFile("pattern.wav");
        if (!writeTestWave(wave) || !insertAudio(*track, wave, start))
            return false;
        auto* audio = dynamic_cast<te::AudioClipBase*>(track->getClips().getFirst());
        if (!audio)
            return false;
        const auto length = audio->getPosition().getLength();
        const auto fade = length / 4.0;
        audio->setFadeIn(fade);
        if (!gui.setClipLoop(*audio, true, 2) || !audio->isLooping()
            || audio->getFadeIn() != te::TimeDuration{} || !checkExplosion(*audio, 2)
            || !gui.setClipLoop(*audio, false, 2)
            || audio->isLooping() || audio->getFadeIn() != fade || audio->getPosition().getLength() != length
            || !gui.save())
            return false;
        auto reopened = te::loadEditFromFile(engine, project);
        auto* restored = reopened ? te::findClipForID(*reopened, midi->itemID) : nullptr;
        return restored && restored->isLooping() && restored->getPosition().getLength() == pattern * 3
            && testMidiGlue(gui, *midi);
    }

    static bool testInspectorClone(te::Engine& engine)
    {
        const auto checkpoint = [](const char* operation) {
            std::fprintf(stderr, "Inspector Clone: %s\n", operation);
            std::fflush(stderr);
        };
        const auto fail = [](int line) {
            std::fprintf(stderr, "Inspector regression failed at MainGui.inc:%d\n", line);
            return false;
        };
        checkpoint("create fixture and GUI");
        const auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-inspector-clone", {});
        if (dir.createDirectory().failed())
            return fail(__LINE__);
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        const auto project = dir.getChildFile("clone.tracktionedit");
        MainGui gui(engine, dir.getChildFile("gui.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        const auto sourceRow = gui.trackCount();
        gui.addTrack(true);
        gui.addTrack(true);
        gui.addTrack(false);
        gui.selectTrack(sourceRow);
        const auto start = te::TimePosition::fromSeconds(1);
        const auto duration = te::TimeDuration::fromSeconds(1);
        auto source = te::insertMIDIClip(*gui.actionTrack(), "Parent", { start, duration });
        if (!source)
            return fail(__LINE__);
        const auto sourceID = source->itemID;
        gui.actionSelection.setClips({ sourceID });
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.editCursor = start + duration * 2;
        gui.updateControls();
        auto& modify = gui.modifyButtons;
        if (modify.size() != 5 || static_cast<ju::TextButton*>(modify[2])->getButtonText() != "SPLIT"
            || static_cast<ju::TextButton*>(modify[3])->getButtonText() != "TRIM"
            || static_cast<ju::TextButton*>(modify[4])->getButtonText() != "GLUE")
            return fail(__LINE__);
        auto& cloneButton = *static_cast<ju::TextButton*>(modify[1]);
        if (!cloneButton.isEnabled() || cloneButton.getButtonText() != "CLONE")
            return fail(__LINE__);
        checkpoint("create linked MIDI child");
        gui.dispatchAction(UniversalAction::clone);
        auto* clone = gui.selectedClip();
        if (!clone || clone == source.get() || clone->getPosition().getStart() != gui.editCursor
            || gui.cloneMembers(*clone).size() != 2 || gui.cloneMembers(*clone).front() != source.get())
            return fail(__LINE__);
        if (cloneButton.getButtonText() != "UNCLONE" || !cloneButton.isEnabled())
            return fail(__LINE__);
        const auto cloneID = clone->itemID;
        checkpoint("protect a MIDI child against direct and propagated edits");
        gui.itemLock.onClick();
        if (!clipLock::locked(*clone) || gui.canDispatch(UniversalAction::cut)
            || gui.canDispatch(UniversalAction::remove) || !gui.canDispatch(UniversalAction::duplicate)
            || !gui.canDispatch(UniversalAction::clone)
            || !gui.movePlan({ source.get(), clone }, 0, duration).empty()
            || !gui.resizeClip(*source, false, duration).empty())
            return fail(__LINE__);
        const auto notes = source->getSequence().getNotes().size();
        auto editor = gui.makeDrumEditor(*source);
        if (!editor.insert({ { {}, 0, 0.25, 60, 100 } }, "Blocked note").empty()
            || source->getSequence().getNotes().size() != notes)
            return fail(__LINE__);
        gui.itemLock.onClick();
        const auto beat = te::BeatPosition::fromBeats<double>;
        source->getSequence().addControllerEvent(beat(0.5), 11, 7500, nullptr);
        const auto linkedNotes = [&](te::Edit& project, int pitch) {
            for (auto id : { sourceID, cloneID })
            {
                auto* clip = dynamic_cast<te::MidiClip*>(te::findClipForID(project, id));
                if (!clip)
                    return false;
                const auto values = MidiNoteEditor(*clip).notes();
                if (values.size() != 1 || values.front().pitch != pitch || values.front().velocity != 96)
                    return false;
            }
            auto* parent = dynamic_cast<te::MidiClip*>(te::findClipForID(project, sourceID));
            auto* event = parent->getSequence().getControllerEventAt(beat(0.5), 11);
            return event && event->getControllerValue() == 7500;
        };
        if (!editor.insert({ { {}, 0.25, 0.25, 60, 96 }, { {}, -1, 0.25, 65, 96 } }, "Invalid group").empty()
            || !editor.notes().empty() || editor.insert({ { {}, 0.25, 0.25, 60, 96 } }, "Linked note").empty()
            || !linkedNotes(*gui.edit, 60))
            return fail(__LINE__);
        auto changed = editor.notes();
        changed.front().pitch = 61;
        if (!editor.change(changed, "Transpose linked note") || !linkedNotes(*gui.edit, 61))
            return fail(__LINE__);
        gui.useHistory(false);
        if (!linkedNotes(*gui.edit, 60))
            return fail(__LINE__);
        gui.useHistory(true);
        if (!linkedNotes(*gui.edit, 61))
            return fail(__LINE__);
        checkpoint("move linked child, Undo and Redo");
        // Undo detaches the clip tree before adding it back. The track may
        // release the last Clip::Ptr between those actions.
        const auto childOnRow = [&](int row) {
            clone = te::findClipForID(*gui.edit, cloneID);
            return clone && clone->getTrack() == gui.trackAt(row)
                && gui.cloneRole(*clone) == CloneRole::child && linkedNotes(*gui.edit, 61);
        };
        if (!gui.applyClipChanges(gui.movePlan({ clone }, 1, duration), "Move clone")
            || !childOnRow(sourceRow + 1) || source->getPosition().getStart() != start
            || !gui.movePlan({ clone }, 1, {}).empty())
            return fail(__LINE__);
        gui.useHistory(false);
        if (!childOnRow(sourceRow))
            return fail(__LINE__);
        gui.useHistory(true);
        if (!childOnRow(sourceRow + 1))
            return fail(__LINE__);
        checkpoint("apply linked Inspector velocity, colour and mute");
        gui.setMidiInspectorValue(midiVelocityProperty, 50, 100, "Velocity");
        if (static_cast<int>(source->state.getProperty(midiVelocityProperty)) != 50)
            return fail(__LINE__);
        gui.trackAt(sourceRow)->setColour(ju::Colours::blue);
        gui.trackAt(sourceRow + 1)->setColour(ju::Colours::orange);
        const auto linkedColour = gui.inspectedClipColour(*source);
        if (gui.inspectedClipColour(*clone) != linkedColour)
            return fail(__LINE__);
        gui.clipMute.onClick();
        if (!source->isMuted() || !clone->isMuted())
            return fail(__LINE__);
        gui.useHistory(false);
        checkpoint("check linked Split/Trim restrictions and unlink");
        for (auto* linked : std::array<te::Clip*, 2> { source.get(), clone })
        {
            const auto range = linked->getPosition().time;
            gui.actionSelection.setClips({ linked->itemID });
            gui.actionSelection.requestedArea = EditingArea::timeline;
            gui.editCursor = range.getStart() + range.getLength() / 2;
            gui.timeSelection = te::TimeRange(range.getStart(), gui.editCursor);
            gui.updateControls();
            if (gui.canDispatch(UniversalAction::split) || gui.canDispatch(UniversalAction::trim))
                return fail(__LINE__);
        }
        gui.dispatchAction(UniversalAction::clone);
        if (gui.inspectedClipColour(*clone) != ju::Colours::orange
            || gui.inspectedClipColour(*source) != ju::Colours::blue || gui.cloneMembers(*source).size() != 1)
            return fail(__LINE__);
        gui.useHistory(false);
        if (gui.cloneMembers(*source).size() != 2)
            return fail(__LINE__);
        checkpoint("remove and restore original parent");
        gui.edit->getUndoManager().beginNewTransaction("Remove parent");
        source->removeFromParent();
        if (gui.cloneMembers(*clone).size() != 1 || gui.cloneMembers(*clone).front() != clone)
            return fail(__LINE__);
        gui.useHistory(false);
        gui.editCursor = start + duration * 6;
        checkpoint("duplicate clip independently and save");
        gui.dispatchAction(UniversalAction::duplicate);
        auto* duplicate = gui.selectedClip();
        if (!duplicate || duplicate->itemID == cloneID || gui.cloneMembers(*duplicate).size() != 1
            || duplicate->getTrack() != gui.trackAt(sourceRow + 1))
            return fail(__LINE__);
        gui.setMidiInspectorValue(midiVelocityProperty, 70, 100, "Velocity");
        if (static_cast<int>(source->state[midiVelocityProperty]) != 50 || !gui.save())
            return fail(__LINE__);
        {
            auto reopened = te::loadEditFromFile(engine, project);
            if (!reopened || !linkedNotes(*reopened, 61))
                return fail(__LINE__);
        }
        const auto selectClip = [&](te::Clip& clip) {
            gui.actionSelection.setClips({ clip.itemID });
            gui.actionSelection.requestedArea = EditingArea::timeline;
            gui.updateControls();
        };
        if (gui.cloneRole(*duplicate) != CloneRole::independent || gui.inspector.role != CloneRole::independent)
            return fail(__LINE__);
        checkpoint("clone from parent and check history");
        selectClip(*source);
        gui.editCursor = start + duration * 7;
        if (cloneButton.getButtonText() != "CLONE" || gui.inspector.role != CloneRole::parent)
            return fail(__LINE__);
        cloneButton.onClick();
        auto* secondClone = gui.selectedClip();
        if (!secondClone || gui.cloneMembers(*source).size() != 3 || gui.cloneRole(*source) != CloneRole::parent
            || gui.cloneRole(*clone) != CloneRole::child || gui.inspector.role != CloneRole::child
            || cloneButton.getButtonText() != "UNCLONE")
            return fail(__LINE__);
        const auto secondID = secondClone->itemID;
        gui.useHistory(false);
        if (gui.cloneMembers(*source).size() != 2 || te::findClipForID(*gui.edit, secondID))
            return fail(__LINE__);
        gui.useHistory(true);
        secondClone = te::findClipForID(*gui.edit, secondID);
        if (!secondClone || gui.cloneMembers(*source).size() != 3)
            return fail(__LINE__);

        checkpoint("unclone child and undo");
        selectClip(*secondClone);
        cloneButton.onClick();
        if (gui.cloneRole(*secondClone) != CloneRole::independent || gui.cloneMembers(*source).size() != 2)
            return fail(__LINE__);
        gui.useHistory(false);
        if (gui.cloneRole(*secondClone) != CloneRole::child || gui.cloneMembers(*source).size() != 3)
            return fail(__LINE__);

        checkpoint("delete parent, verify promotion and save");
        const auto clonePosition = clone->getPosition();
        const auto secondPosition = secondClone->getPosition();
        selectClip(*source);
        gui.dispatchAction(UniversalAction::remove);
        if (te::findClipForID(*gui.edit, sourceID) || gui.cloneRole(*clone) != CloneRole::parent
            || gui.cloneRole(*secondClone) != CloneRole::child || clone->getPosition() != clonePosition
            || secondClone->getPosition() != secondPosition
            || static_cast<int>(secondClone->state[midiVelocityProperty]) != 50)
            return fail(__LINE__);
        gui.useHistory(false);
        auto* original = te::findClipForID(*gui.edit, sourceID);
        if (!original || gui.cloneRole(*original) != CloneRole::parent || gui.cloneRole(*clone) != CloneRole::child)
            return fail(__LINE__);
        gui.useHistory(true);
        selectClip(*clone);
        if (gui.cloneRole(*clone) != CloneRole::parent || cloneButton.getButtonText() != "CLONE" || !gui.save())
            return fail(__LINE__);

        checkpoint("reopen project and verify restored clone family");
        MainGui reloaded(engine, dir.getChildFile("reload.settings"));
        auto reopened = te::loadEditFromFile(engine, project);
        if (!reopened)
            return fail(__LINE__);
        reloaded.setProject(std::move(reopened), project);
        auto* restoredClone = te::findClipForID(*reloaded.edit, cloneID);
        auto* restoredSecond = te::findClipForID(*reloaded.edit, secondID);
        if (!restoredClone || !restoredSecond || reloaded.cloneRole(*restoredClone) != CloneRole::parent
            || reloaded.cloneRole(*restoredSecond) != CloneRole::child
            || static_cast<int>(restoredSecond->state[midiVelocityProperty]) != 50)
            return fail(__LINE__);

        checkpoint("render Inspector parent and child badges");
        const auto hasBadgeColour = [](CloneRole role, ju::Colour colour) {
            ju::Image badge(ju::Image::ARGB, 20, 16, true);
            {
                ju::Graphics graphics(badge);
                paintCloneIcon(graphics, role, { 2, 2 });
            }
            for (int y = 0; y < badge.getHeight(); ++y)
                for (int x = 0; x < badge.getWidth(); ++x)
                    if (badge.getPixelAt(x, y).withAlpha(1.0f) == colour && badge.getPixelAt(x, y).getAlpha() > 128)
                        return true;
            return false;
        };
        if (!hasBadgeColour(CloneRole::parent, ju::Colours::gold) || !hasBadgeColour(CloneRole::child, ju::Colours::orange)
            || hasBadgeColour(CloneRole::independent, ju::Colours::gold) || hasBadgeColour(CloneRole::independent, ju::Colours::orange))
            return fail(__LINE__);

        checkpoint("insert source WAV and clone audio");
        const auto wave = dir.getChildFile("sample.wav");
        auto* audioTrack = gui.trackAt(sourceRow + 2);
        if (!writeTestWave(wave) || !insertAudio(*audioTrack, wave, start))
            return fail(__LINE__);
        auto* audio = audioTrack->getClips().getFirst();
        selectClip(*audio);
        gui.editCursor = start + duration;
        cloneButton.onClick();
        auto* audioChild = dynamic_cast<te::WaveAudioClip*>(gui.selectedClip());
        const bool passed = audioChild && audioChild != audio && audioChild->getOriginalFile() == wave
            && gui.cloneRole(*audio) == CloneRole::parent && gui.cloneRole(*audioChild) == CloneRole::child
            && cloneButton.getButtonText() == "UNCLONE";
        if (!passed)
            return fail(__LINE__);
        checkpoint("audio processing, gesture history and persistent lock");
        const auto originalPosition = audioChild->getPosition();
        const auto near = [](double a, double b) { return std::abs(a - b) < 1.0e-6; };
        if (gainForPeak(0.0f) || gainForPeak(0.001f) != 24.0f || gainForPeak(1.0f) != 0.0f)
            return fail(__LINE__);
        gui.fadeInCurve.setSelectedId(te::AudioFadeCurve::concave, ju::sendNotificationSync);
        gui.fadeOutCurve.setSelectedId(te::AudioFadeCurve::convex, ju::sendNotificationSync);
        gui.inspectorFadeIn.setValue(0.004, ju::sendNotificationSync);
        auto* parentAudio = dynamic_cast<te::AudioClipBase*>(audio);
        if (!parentAudio || parentAudio->getFadeInType() != te::AudioFadeCurve::concave
            || parentAudio->getFadeOutType() != te::AudioFadeCurve::convex
            || !near(audioChild->getFadeIn().inSeconds(), 0.004))
            return fail(__LINE__);
        gui.itemPitch.setValue(2.5, ju::sendNotificationSync);
        gui.itemStretch.onDragStart();
        gui.itemStretch.setValue(50, ju::sendNotificationSync);
        gui.itemStretch.setValue(150, ju::sendNotificationSync);
        gui.itemStretch.onDragEnd();
        if (!near(audioChild->getPosition().getLength().inSeconds(), 0.15)
            || audioChild->getPosition().getStart() != originalPosition.getStart()
            || audio->getPosition().getStart() != start)
            return fail(__LINE__);
        gui.useHistory(false);
        if (!near(audioChild->getSpeedRatio(), 1) || !near(audioChild->getPitchChange(), 2.5))
            return fail(__LINE__);
        gui.useHistory(true);
        gui.itemSlip.setValue(500, ju::sendNotificationSync);
        if (!near(slipSeconds(*audioChild), 0))
            return fail(__LINE__);
        // A trimmed 40 ms pattern inside a 100 ms file has 60 ms of travel.
        for (auto* member : gui.cloneMembers(*audioChild))
        {
            const auto left = member->getPosition().getStart();
            member->setPosition({ { left, left + te::TimeDuration::fromSeconds(0.06) },
                                  te::TimeDuration::fromSeconds(0.03) });
        }
        gui.updateControls();
        const auto fixed = audioChild->getPosition().time;
        gui.itemSlip.setValue(-500, ju::sendNotificationSync);
        if (!near(sourceStart(*audioChild), 0))
            return fail(__LINE__);
        gui.itemSlip.setValue(500, ju::sendNotificationSync);
        if (!near(sourceStart(*audioChild), 0.06) || audioChild->getPosition().time != fixed)
            return fail(__LINE__);
        gui.itemReverse.onClick();
        gui.itemPolarity.onClick();
        gui.itemNormalize.onClick();
        gui.itemLock.onClick();
        const auto childID = audioChild->itemID;
        selectClip(*audio);
        gui.clipMute.onClick();
        if (audioChild->isMuted() || gui.inspectorGain.isEnabled() || gui.fadeInCurve.isEnabled()
            || gui.fadeOutCurve.isEnabled() || !gui.save())
            return fail(__LINE__);
        auto saved = te::loadEditFromFile(engine, project);
        auto* restoredAudio = saved ? dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*saved, childID)) : nullptr;
        if (!restoredAudio || !clipLock::locked(*restoredAudio) || !restoredAudio->getIsReversed()
            || restoredAudio->getFadeInType() != te::AudioFadeCurve::concave
            || restoredAudio->getFadeOutType() != te::AudioFadeCurve::convex
            || !inverted(*restoredAudio) || !near(restoredAudio->getSpeedRatio(), 2.0 / 3.0)
            || restoredAudio->getTimeStretchMode() != te::TimeStretcher::soundtouchBetter
            || !near(restoredAudio->getPitchChange(), 2.5) || !near(slipSeconds(*restoredAudio), -0.04)
            || std::abs(restoredAudio->getGainDB() - 16.478f) > 0.01f)
            return fail(__LINE__);
        checkpoint("checks passed, releasing test fixtures");
        return true;
    }

#if SIMPLEDAW_ENABLE_SOUNDFONT
    #include "../tests/SoundFontCorrective.inc"

    static bool testSoundFont(te::Engine& engine)
    {
        const auto fail = [](const char* reason) {
            std::fprintf(stderr, "WF3B soundfont_application FAIL: %s\n", reason);
            return false;
        };
        const auto path = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_TEST_SF2", {});
        if (!ju::File::isAbsolutePath(path))
            return false;
        const ju::File bank(path);
        const auto presets = simpleDaw::readSoundFontPresets(bank);
        if (std::none_of(presets.begin(), presets.end(), [](const auto& p) { return p.bank == 0 && p.program == 0; }))
            return false;

        const auto folder = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-SoundFont", {});
        if (folder.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { folder.deleteRecursively(); } };
        const auto project = folder.getChildFile("instrument.tracktionedit");
        const auto movedRoot = folder.getChildFile("resources");
        const auto libraryRoot = movedRoot.getChildFile("SoundFonts");
        const auto relativeBank = ju::String::fromUTF8("Piano 演奏/Portable.sf2");
        const auto relocated = libraryRoot.getChildFile(relativeBank);
        const auto restoreBank = [&] {
#if JUCE_WINDOWS
            return bank.copyFileTo(relocated); // Standard users may not create symbolic links.
#else
            return bank.createSymbolicLink(relocated, false);
#endif
        };
        if (relocated.getParentDirectory().createDirectory().failed()
            || !restoreBank())
            return false;
        const auto hash = simpleDaw::soundFontFingerprint(bank);
        if (hash.isEmpty() || simpleDaw::soundFontRelativePath(relocated, libraryRoot) != relativeBank
            || simpleDaw::resolveSoundFontLibrary(libraryRoot, relativeBank, {}, hash) != relocated
            || simpleDaw::resolveSoundFontLibrary(libraryRoot, relativeBank, {}, "invalid") != ju::File())
            return false;
        MainGui gui(engine, folder.getChildFile("settings.xml"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        if (!gui.setResourceRoot(movedRoot))
            return false;
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!track)
            return false;
        const auto id = track->itemID;
        const auto oldPath = folder.getChildFile("old-machine.sf2").getFullPathName();
        track->state.setProperty("simpleDawSoundFontFile", oldPath, nullptr);
        track->state.setProperty("simpleDawSoundFontRelative", relativeBank, nullptr);
        track->state.setProperty("simpleDawSoundFontSHA256", hash, nullptr);
        track->state.setProperty("simpleDawSoundFontBank", 0, nullptr);
        track->state.setProperty("simpleDawSoundFontProgram", 0, nullptr);
        auto clip = te::insertMIDIClip(*track, "SoundFont note",
            {te::TimePosition{}, te::TimeDuration::fromSeconds(1)});
        if (!clip)
            return false;
        clip->getSequence().addNote(60, te::BeatPosition{}, te::BeatDuration::fromBeats(1), 100, 0, nullptr);
        gui.addTrack(true);
        auto* other = gui.actionTrack();
        if (!other || other == track)
            return false;
        const auto otherID = other->itemID;
        other->state.setProperty("simpleDawSoundFontFile", oldPath, nullptr);
        other->state.setProperty("simpleDawSoundFontRelative", relativeBank, nullptr);
        other->state.setProperty("simpleDawSoundFontSHA256", hash, nullptr);
        other->state.setProperty("simpleDawSoundFontProgram", 4, nullptr);
        auto otherClip = te::insertMIDIClip(*other, "Second SoundFont instrument",
            {te::TimePosition{}, te::TimeDuration::fromSeconds(1)});
        if (!otherClip)
            return false;
        otherClip->getSequence().addNote(72, te::BeatPosition{}, te::BeatDuration::fromBeats(1), 100, 0, nullptr);
        clip = nullptr;
        otherClip = nullptr;
        gui.edit->markAsChanged();
        if (!gui.save())
            return false;

        gui.setProject(te::loadEditFromFile(engine, project), project);
        track = gui.trackForID(id);
        other = gui.trackForID(otherID);
        if (!track || !other || int(other->state.getProperty("simpleDawSoundFontProgram")) != 4
            || track->state.getProperty("simpleDawSoundFontFile").toString() != oldPath)
            return false;
        auto verifiedOffGui = std::make_shared<std::atomic<bool>>(false);
        const auto guiThread = std::this_thread::get_id();
        gui.edit->simpleDawSoundFontHash = [verifiedOffGui, guiThread, verify = gui.edit->simpleDawSoundFontHash](const ju::File& file) {
            verifiedOffGui->store(std::this_thread::get_id() != guiThread);
            return verify(file);
        };
        gui.openSoundFontEditor(*track);
        if (!gui.pendingFontEditor)
            return fail("restored editor verification was not queued");
        // A closed editor must never reopen on late verification.
        gui.closeSoundFontEditor();
        if (gui.pendingFontEditor || gui.soundFontPanel)
            return fail("close retained a pending editor or panel");
        gui.openSoundFontEditor(*track);
        if (!waitForFontEditor(gui) || !gui.soundFontPanel->getViewedComponent())
            return fail("relocated editor did not open");
        if (!verifiedOffGui->load())
            return fail("relocated library verification did not run off the GUI thread");
        if (gui.fontMetadata->stamp.file != relocated || gui.fontMetadata->presets.empty())
            return fail("relocated library path or preset metadata missing");
        gui.closeSoundFontEditor();

        const auto peak = [](const ju::File& file) {
            ju::WavAudioFormat wave;
            std::unique_ptr<ju::AudioFormatReader> reader(wave.createReaderFor(file.createInputStream().release(), true));
            if (!reader || reader->lengthInSamples <= 0 || reader->lengthInSamples > 192000)
                return -1.0f;
            ju::AudioBuffer<float> buffer(2, static_cast<int>(reader->lengthInSamples));
            if (!reader->read(&buffer, 0, buffer.getNumSamples(), 0, true, true))
                return -1.0f;
            return buffer.getMagnitude(0, buffer.getNumSamples());
        };

        const auto rendered = folder.getChildFile("rendered.wav");
        if (!renderFixtureWave(*gui.edit, rendered) || peak(rendered) <= 0.001f)
            return false;
        if (!relocated.deleteFile())
            return false;
        gui.edit->restartPlayback();
        const auto missing = folder.getChildFile("missing.wav");
        if (!renderFixtureWave(*gui.edit, missing) || peak(missing) != 0.0f || !restoreBank())
            return false;
        const auto restored = folder.getChildFile("restored.wav");
        if (!renderFixtureWave(*gui.edit, restored) || peak(restored) <= 0.001f)
            return false;

        auto& manager = engine.getDeviceManager();
        auto& host = manager.getHostedAudioDeviceInterface();
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 48000;
        params.blockSize = 128;
        host.initialise(params);
        host.prepareToPlay(params.sampleRate, params.blockSize);
        manager.dispatchPendingUpdates();
        manager.deviceManager.dispatchPendingMessages();
        ju::MessageManager::getInstance()->runDispatchLoopUntil(100);
        // A new Edit simulates reopening from disk with no retained runtime.
        gui.setProject(te::loadEditFromFile(engine, project), project);
        track = gui.trackForID(id);
        if (!track)
            return false;
        gui.selectTrack(gui.visibleTracks().indexOf(track));
        auto& reuseTransport = gui.edit->getTransport();
        reuseTransport.ensureContextAllocated();
        const auto waitForLive = [&](bool awaitPlayback = false) {
            ju::AudioBuffer<float> audio(2, params.blockSize);
            ju::MidiBuffer midi;
            const auto pending = [&] {
                return gui.soundFontLoadsPending() || (awaitPlayback && gui.pendingSoundFontPlay);
            };
            for (int retry = 0; retry < 2000 && pending(); ++retry)
            {
                audio.clear();
                midi.clear();
                host.processBlock(audio, midi);
                ju::MessageManager::getInstance()->runDispatchLoopUntil(2);
            }
            return !pending();
        };
        const auto display = track->soundFontDisplay;
        if (!waitForLive() || !display->request.load() || display->active.load() != display->request.load())
            return fail("restored live patch did not activate");
        const auto loads = display->libraryLoads.load();
        const auto preparations = display->patchPreparations.load();
        const auto originalReuses = display->runtimeReuses.load();
        if (loads != 1 || preparations != 1)
            return fail("cold restore expected one library load and one patch preparation");
        const auto restoredGeneration = display->request.load();
        gui.openSoundFontEditor(*track);
        if (!waitForFontEditor(gui) || display->request.load() != restoredGeneration
            || display->libraryLoads.load() != loads || display->patchPreparations.load() != preparations)
            return fail("editor reopen failed or reloaded the live patch");
        // Ordinary fader history must leave the open instrument and its runtime alone.
        gui.edit->dispatchPendingUpdatesSynchronously();
        const auto reuses = display->runtimeReuses.load();
        const auto* panel = gui.soundFontPanel.get();
        auto* fader = audioRouting::fader(*track);
        if (!fader)
            return fail("missing track fader");
        const auto before = fader->getVolumeDb();
        gui.edit->getUndoManager().beginNewTransaction("Track volume");
        fader->setVolumeDb(-6.0f);
        gui.useHistory(false);
        if (std::abs(fader->getVolumeDb() - before) > 0.01f || !gui.edit->getUndoManager().canRedo())
            return fail("fader undo or redo availability");
        gui.useHistory(true);
        gui.edit->dispatchPendingUpdatesSynchronously();
        if (std::abs(fader->getVolumeDb() + 6.0f) > 0.01f || gui.soundFontPanel.get() != panel
            || display->request.load() != restoredGeneration || display->runtimeReuses.load() != reuses)
            return fail("fader history disturbed the open instrument or rebuilt its graph");
        gui.closeSoundFontEditor();

        gui.addTrack(false);
        if (!gui.actionTrack())
            return false;
        gui.addInspectorEffect(gui.resolveInspectorChannel(), 1);
        gui.edit->dispatchPendingUpdatesSynchronously();
        const auto effects = gui.inspectorEffectsList();
        if (effects.size() != 1)
            return false;
        gui.actionSelection.effects = { effects.front()->itemID };
        gui.editInspectorEffect(UniversalAction::remove);
        gui.edit->dispatchPendingUpdatesSynchronously();
        gui.useHistory(false);
        gui.edit->dispatchPendingUpdatesSynchronously();
        gui.useHistory(true);
        gui.edit->dispatchPendingUpdatesSynchronously();
        reuseTransport.ensureContextAllocated(true);
        if (display->libraryLoads.load() != loads || display->patchPreparations.load() != preparations
            || display->runtimeReuses.load() <= originalReuses)
            return fail("effect history failed to reuse the prepared runtime");

        // Freeing the context releases its runtime. A new context loads once.
        reuseTransport.freePlaybackContext();
        reuseTransport.ensureContextAllocated();
        if (!waitForLive() || display->active.load() != display->request.load()
            || display->libraryLoads.load() != loads + 1 || display->patchPreparations.load() != preparations + 1)
            return fail("recreated context did not activate exactly one fresh preparation");
        if (!testSoundFontCorrectiveEditor(gui, host, folder.getChildFile("corrective.tracktionedit")))
            return false;
        return true;
    }
#endif

    static bool testWf5c6b1(te::Engine& engine)
    {
        const auto folder = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-WF5C6B1", {});
        if (folder.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { folder.deleteRecursively(); } };
        const auto file = folder.getChildFile("rat.tracktionedit");
        MainGui gui(engine, folder.getChildFile("settings.xml"));
        gui.setProject(te::createEmptyEdit(engine, file), file);
        gui.addTrack(false);
        auto* track = gui.actionTrack();
        const auto trackID = track->itemID;
        gui.addInspectorEffect(gui.resolveInspectorChannel(), firstLibraryEffectChoice + libraryFx::hard);
        gui.addInspectorEffect(gui.resolveInspectorChannel(), firstLibraryEffectChoice + libraryFx::rat);
        auto inserts = audioInserts(track);
        if (inserts.size() != 2 || inserts.front()->getPluginType() != libraryFx::definitions[libraryFx::hard].id)
            return false;
        auto* pedal = inserts.back();
        auto& editor = gui.effectsEditor;
        const auto distortion = pedal->getAutomatableParameterByID("distortion");
        if (!editor.open(trackID, pedal->itemID) || editor.controls.size() != 3 || editor.presets.size() != 3
            || !editor.applyPreset(editor.presets.back()) || distortion->getCurrentExplicitValue() != 9.3f
            || !gui.replayHistory(false) || distortion->getCurrentExplicitValue() != 4
            || !gui.replayHistory(true) || distortion->getCurrentExplicitValue() != 9.3f
            || !editor.saveCurrentPreset("User RAT pilot"))
            return false;
        editor.close();
        gui.actionSelection.effects = { pedal->itemID };
        gui.reorderEffects(0);
        gui.toggleInspectorEffect();
        gui.editInspectorEffect(UniversalAction::copy);
        gui.editInspectorEffect(UniversalAction::paste);
        if (!gui.save())
            return false;
        auto reopened = te::loadEditFromFile(engine, file);
        if (!reopened)
            return false;
        inserts = audioInserts(te::findAudioTrackForID(*reopened, trackID));
        return inserts.size() == 3 && !inserts.front()->isEnabled()
            && inserts.back()->getPluginType() == libraryFx::definitions[libraryFx::rat].id
            && inserts.back()->getAutomatableParameterByID("distortion")->getCurrentExplicitValue() == 9.3f;
    }

    static bool testWf5c5(te::Engine& engine)
    {
        const auto folder = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-WF5C5", {});
        if (folder.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { folder.deleteRecursively(); } };
        const auto fail = [](const char* message) {
            std::fprintf(stderr, "WF5C5 editor: %s\n", message);
            return false;
        };
        const auto file = folder.getChildFile("sync.tracktionedit");
        MainGui gui(engine, folder.getChildFile("settings.xml"));
        gui.setProject(te::createEmptyEdit(engine, file), file);
        gui.addTrack(false);
        auto* track = gui.actionTrack();
        const auto trackID = track->itemID;
        for (auto choice : { libraryFx::delay, libraryFx::chorus, libraryFx::flanger, libraryFx::phaser,
            libraryFx::tremolo, libraryFx::vibrato, libraryFx::doubler, libraryFx::wah })
            gui.addInspectorEffect(gui.resolveInspectorChannel(), firstLibraryEffectChoice + choice);
        auto inserts = audioInserts(track);
        if (inserts.size() != 8)
            return fail("eight effects inserted");
        for (auto* plugin : inserts)
        {
            auto& editor = gui.effectsEditor;
            const auto* definition = libraryFx::find(plugin->getPluginType());
            if (!definition || !editor.open(trackID, plugin->itemID) || editor.controls.size() != definition->parameters.size()
                || editor.presets.size() != 3)
                return fail("shared controls and three factory presets");
            for (const auto& control : editor.controls)
            {
                const auto parameter = plugin->getAutomatableParameterByID(control->definition.id);
                const auto val = parameter->getCurrentExplicitValue();
                const auto parsed = control->parse(control->format(*parameter, val));
                if (!parsed || std::abs(*parsed - val) > .001f)
                    return fail("readout and typed natural value round-trip");
            }
            if (!editor.applyPreset(editor.presets.back()) || !editor.saveCurrentPreset("User motion"))
                return fail("factory and user presets");
            editor.close();
        }
        gui.addInspectorEffect(gui.resolveInspectorChannel(), firstLibraryEffectChoice + libraryFx::wah);
        if (audioInserts(track).size() != 8)
            return fail("ninth insert rejected");
        auto& editor = gui.effectsEditor;
        auto* delay = inserts.front();
        if (!editor.open(trackID, delay->itemID))
            return fail("open Delay with Sync preset");
        auto incomplete = editor.presets.front().createCopy();
        incomplete.removeChild(incomplete.getChildWithProperty("parameter", "sync"), nullptr);
        incomplete.removeChild(incomplete.getChildWithProperty("parameter", "division"), nullptr);
        if (editor.applyPreset(incomplete) || delay->getAutomatableParameterByID("sync")->getCurrentExplicitValue() != 1)
            return fail("reject incomplete preset without changing Sync");
        editor.close();
        gui.actionSelection.effects = { delay->itemID };
        gui.reorderEffects(2);
        if (audioInserts(track)[1] != delay)
            return fail("reorder synchronized delay");
        gui.toggleInspectorEffect();
        if (delay->isEnabled())
            return fail("bypass");
        gui.editInspectorEffect(UniversalAction::copy);
        gui.actionSelection.effects = { inserts.back()->itemID };
        gui.editInspectorEffect(UniversalAction::remove);
        gui.editInspectorEffect(UniversalAction::paste);
        if (!gui.save())
            return fail("save copied insert");
        auto reopened = te::loadEditFromFile(engine, file);
        if (!reopened)
            return fail("reopen");
        inserts = audioInserts(te::findAudioTrackForID(*reopened, trackID));
        if (inserts.size() != 8 || inserts[1]->isEnabled()
            || inserts.back()->getPluginType() != libraryFx::definitions[libraryFx::delay].id
            || inserts.back()->getAutomatableParameterByID("sync")->getCurrentExplicitValue() != 1
            || inserts.back()->getAutomatableParameterByID("division")->getCurrentExplicitValue() != 10)
            return fail("reopened bypass, effect ordering, and synced copy");
        return true;
    }

    static bool testWf5c3(te::Engine& engine)
    {
        const auto directory = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-WF5C3", {});
        if (directory.createDirectory().failed())
            return false;
        const ju::ScopeGuard remove { [&] { directory.deleteRecursively(); } };
        const auto project = directory.getChildFile("amplifiers.tracktionedit");
        MainGui gui(engine, directory.getChildFile("settings.xml"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(false);
        auto* track = gui.actionTrack();
        const auto trackID = track->itemID;
        for (int i = 0; i < 5; ++i)
            gui.addInspectorEffect(gui.resolveInspectorChannel(), firstLibraryEffectChoice + libraryFx::count + i);
        auto effects = audioInserts(track);
        if (effects.size() != 5)
            return false;
        const std::array controlCounts { 7, 7, 6, 8, 7 };
        for (size_t i = 0; i < effects.size(); ++i)
        {
            if (!gui.effectsEditor.open(trackID, effects[i]->itemID)
                || gui.effectsEditor.controls.size() != static_cast<size_t>(controlCounts[i])
                || !gui.effectsEditor.applyPreset(gui.effectsEditor.presets.front())
                || !gui.effectsEditor.saveCurrentPreset("Amp preset"))
                return false;
        }
        auto* plexi = dynamic_cast<americanClean::BritishPlexi*>(effects[1]);
        if (!plexi || plexi->cabinetId() != americanClean::plexiCabinet)
            return false;
        if (!gui.save())
            return false;
        auto restored = te::loadEditFromFile(engine, project);
        if (!restored)
            return false;
        const auto saved = audioInserts(te::findAudioTrackForID(*restored, trackID));
        if (saved.size() != effects.size())
            return false;
        gui.setProject(std::move(restored), project);
        auto* reopened = dynamic_cast<americanClean::BritishPlexi*>(saved[1]);
        return reopened && reopened->cabinetId() == americanClean::plexiCabinet
            && reopened->state.hasProperty("simpleDawSelectedPreset")
            && gui.effectsEditor.open(trackID, reopened->itemID)
            && gui.effectsEditor.applyPreset(gui.effectsEditor.presets.front());
    }

    static bool testWf5cPilot(te::Engine& engine)
    {
        const auto folder = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-WF5C", {});
        if (folder.createDirectory().failed())
            return false;
        const ju::ScopeGuard remove { [&] { folder.deleteRecursively(); } };
        const auto fail = [](const char* message) {
            std::fprintf(stderr, "WF5C editor: %s\n", message);
            return false;
        };
        const auto settings = folder.getChildFile("gui.settings");
        MainGui gui(engine, settings);
        auto* track = gui.createManagedFixture(folder.getChildFile("pilot.tracktionedit"));
        if (!track)
            return fail("create managed cabinet project");
        const auto project = gui.projectFile;
        const auto trackID = track->itemID;
        gui.selectTrack(gui.visibleTracks().indexOf(track));
        gui.addInspectorEffect(gui.resolveInspectorChannel(), firstLibraryEffectChoice + libraryFx::count);
        const auto effects = audioInserts(track);
        if (effects.size() != 1)
            return fail("one insert contains amp and cabinet");
        auto* amp = dynamic_cast<americanClean::Insert*>(effects.front());
        if (!amp || !gui.effectsEditor.open(track->itemID, amp->itemID)
            || gui.effectsEditor.controls.size() != americanClean::parameters.size()
            || gui.effectsEditor.cabinetChoice.getNumItems() != static_cast<int>(cabinetIR::factories.size())
            || cabinetIR::selected(amp->state) != cabinetIR::defaultCabinet)
            return fail("American Clean parameters, factory cabs and default");
        const auto original = folder.getChildFile("portable.wav");
        if (!writeTestWave(original) || !gui.effectsEditor.importCabinet(*amp, original))
            return fail("import WAV");
        const auto id = cabinetIR::selected(amp->state);
        const auto adopted = cabinetIR::fileFor(amp->edit, id);
        if (!cabinetIR::isUser(id) || !adopted.existsAsFile() || !adopted.hasIdenticalContentTo(original))
            return fail("content-addressed project adoption");
        if (!gui.replayHistory(false)
            || cabinetIR::selected(amp->state) != cabinetIR::defaultCabinet
            || !gui.replayHistory(true) || cabinetIR::selected(amp->state) != id)
            return fail("Undo and Redo retain selection");
        gui.effectsEditor.cabinetBypass.onClick();
        if (!static_cast<bool>(amp->state.getProperty(cabinetIR::bypass, false)) || !amp->isEnabled()
            || !gui.effectsEditor.saveCurrentPreset("Portable cabinet") || !gui.save())
            return fail("independent cabinet bypass, user preset and project save");

        if (!gui.saveProjectAsFile(folder.getChildFile("fork.tracktionedit")))
            return fail("Save As with user cabinet");
        auto& fork = *gui.edit;
        const auto copiedIR = cabinetIR::fileFor(fork, id);
        if (!gui.managedProject() || !copiedIR.isAChildOf(gui.projectFile.getParentDirectory())
            || copiedIR == adopted || !copiedIR.existsAsFile() || !copiedIR.hasIdenticalContentTo(original))
            return fail("Save As carries original cabinet media");
        if (!adopted.deleteFile())
            return fail("create missing cabinet fixture");
        auto missing = te::loadEditFromFile(engine, project);
        if (!missing)
            return fail("reopen source after missing WAV");
        gui.setProject(std::move(missing), project);
        track = gui.trackForID(trackID);
        if (!track)
            return fail("reopen original cabinet track");
        gui.selectTrack(gui.visibleTracks().indexOf(track));
        const auto reopened = audioInserts(track);
        if (reopened.size() != 1)
            return fail("restore amp and persisted reference");
        auto* restored = dynamic_cast<americanClean::Insert*>(reopened.front());
        if (!restored || !gui.effectsEditor.open(track->itemID, restored->itemID)
            || cabinetIR::selected(restored->state) != id || !gui.effectsEditor.cabinetStatus.getText().contains("Missing")
            || !gui.effectsEditor.importCabinet(*restored, original))
            return fail("display missing file and relink through editor");

        MainGui other(engine, settings);
        auto* otherTrack = other.createManagedFixture(folder.getChildFile("other.tracktionedit"));
        if (!otherTrack)
            return fail("create managed preset destination");
        other.selectTrack(other.visibleTracks().indexOf(otherTrack));
        other.addInspectorEffect(other.resolveInspectorChannel(), firstLibraryEffectChoice + libraryFx::count);
        const auto otherEffects = audioInserts(otherTrack);
        if (otherEffects.size() != 1 || !other.effectsEditor.open(otherTrack->itemID, otherEffects.front()->itemID)
            || other.effectsEditor.presets.size() != 4 || !other.effectsEditor.applyPreset(other.effectsEditor.presets.back())
            || !cabinetIR::fileFor(*other.edit, id).existsAsFile()
            || cabinetIR::selected(otherEffects.front()->state) != id)
            return fail("recall user cabinet preset and adopt the WAV in another project");
        other.actionSelection.effects = { otherEffects.front()->itemID };
        other.editInspectorEffect(UniversalAction::copy);
        other.editInspectorEffect(UniversalAction::paste);
        other.addInspectorEffect(other.resolveInspectorChannel(), 2);
        const auto copied = audioInserts(otherTrack);
        if (copied.size() != 3 || copied[0]->itemID == copied[1]->itemID
            || cabinetIR::selected(copied[1]->state) != id)
            return fail("effect clipboard preserves user cabinet identity and creates an independent insert");
        return true;
    }

    static bool testCombinedEffects(te::Engine& engine)
    {
        const auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-combined-editor", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        const auto fail = [](const char* text) {
            std::fprintf(stderr, "Combined editor: %s\n", text);
            return false;
        };
#if JUCE_LINUX
        const auto expectedSettingsFile = ju::File::getSpecialLocation(ju::File::userHomeDirectory)
            .getChildFile(".SimpleDAW/SimpleDAW.settings");
        if (settingsOptions().getDefaultFile() != expectedSettingsFile)
            return fail("resolve Linux user preset settings path");
#endif
        const auto preferences = dir.getChildFile("interface.settings");
        const auto project = dir.getChildFile("effects.tracktionedit");
        MainGui gui(engine, preferences);
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!track || !insertBuiltIn<te::FourOscPlugin>(*track, true))
            return fail("create instrument track");
        for (int i = 0; i < libraryFx::flanger; ++i)
            gui.addInspectorEffect(gui.resolveInspectorChannel(), firstLibraryEffectChoice + i);
        const auto trackID = track->itemID;
        const auto effects = audioInserts(track);
        if (effects.size() != libraryFx::flanger)
            return fail("insert all seven library effects");
        for (size_t i = 0; i < effects.size(); ++i)
        {
            auto& editor = gui.effectsEditor;
            const auto& definition = libraryFx::definitions[i];
            auto* effect = effects[i];
            if (effect->getPluginType() != definition.id || !editor.open(trackID, effect->itemID)
                || editor.controls.size() != definition.parameters.size() || editor.presets.size() != (i < 2 ? 3 : 2))
                return fail("resolve matching slider and presets for each library type");
            for (size_t parameterIndex = 0; parameterIndex < definition.parameters.size(); ++parameterIndex)
            {
                const auto& spec = definition.parameters[parameterIndex];
                auto& control = *editor.controls[parameterIndex];
                auto parameter = effect->getAutomatableParameterByID(spec.id);
                const auto formatted = control.format(*parameter, spec.initial);
                const auto parsed = control.parse(formatted);
                if (!parsed || std::abs(*parsed - spec.initial) > 0.0001f
                    || control.slider.getDoubleClickReturnValue() != spec.initial
                    || parameter->getCurrentExplicitValue() != spec.initial
                    || parameter->getValueRange().getStart() != spec.low
                    || parameter->getValueRange().getEnd() != spec.high)
                    return fail("round-trip actual units, approved ranges and double-click defaults");
            }
            if (!editor.applyPreset(editor.presets[0]) || !editor.saveCurrentPreset("Portable test")
                || editor.saveCurrentPreset(definition.presets[0].name))
                return fail("save user preset and protect factory name");
            editor.close();
        }

        gui.actionSelection.effects = { effects.front()->itemID };
        gui.editInspectorEffect(UniversalAction::copy);
        gui.editInspectorEffect(UniversalAction::paste);
        gui.addInspectorEffect(gui.resolveInspectorChannel(), firstLibraryEffectChoice);
        const auto copied = audioInserts(track);
        if (copied.size() != 8 || copied.back()->itemID == effects.front()->itemID
            || copied.back()->getPluginType() != effects.front()->getPluginType() || !gui.save())
            return fail("copy shared preset parameters with a fresh ID and enforce eight inserts");
        const auto backup = dir.getChildFile("backup.settings");
        if (!preferences.copyFileTo(backup))
            return fail("back up preferences with presets");
        MainGui portable(engine, backup);
        const auto second = dir.getChildFile("second.tracktionedit");
        portable.setProject(te::createEmptyEdit(engine, second), second);
        portable.addTrack(false);
        auto* secondTrack = portable.actionTrack();
        portable.addInspectorEffect(portable.resolveInspectorChannel(), firstLibraryEffectChoice);
        const auto secondEffects = audioInserts(secondTrack);
        if (secondEffects.size() != 1 || !portable.effectsEditor.open(secondTrack->itemID, secondEffects.front()->itemID)
            || portable.effectsEditor.presets.size() != 4
            || !portable.effectsEditor.applyPreset(portable.effectsEditor.presets[3])
            || secondEffects.front()->getAutomatableParameterByID("time")->getCurrentExplicitValue() != 95)
            return fail("restore backed-up app-wide preset in another project and settings instance");

        MainGui withoutPresets(engine, dir.getChildFile("empty.settings"));
        auto reopened = te::loadEditFromFile(engine, project);
        if (!reopened)
            return fail("reopen saved project");
        withoutPresets.setProject(std::move(reopened), project);
        const auto restored = audioInserts(te::findAudioTrackForID(*withoutPresets.edit, trackID));
        if (restored.size() != 8 || restored[0]->itemID != effects[0]->itemID
            || !withoutPresets.effectsEditor.open(trackID, restored[0]->itemID)
            || withoutPresets.effectsEditor.presets.size() != 3
            || restored[0]->getAutomatableParameterByID("time")->getCurrentExplicitValue() != 95)
            return fail("project keeps actual values with no preset library");
        return true;
    }

    static bool testBatch2Effects(te::Engine& engine)
    {
        const auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-batch2-editor", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        const auto project = dir.getChildFile("batch2.tracktionedit");
        MainGui gui(engine, dir.getChildFile("gui.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!track || !insertBuiltIn<te::FourOscPlugin>(*track, true))
            return false;
        const auto fail = [](const char* context) {
            std::fprintf(stderr, "Batch 2 editor: %s\n", context);
            return false;
        };
        for (auto choice : { 5, 6, 7 })
            gui.addInspectorEffect(gui.resolveInspectorChannel(), choice);
        auto effects = audioInserts(track);
        if (effects.size() != 3 || !dynamic_cast<batch2::Equaliser*>(effects[0])
            || !dynamic_cast<batch2::Limiter*>(effects[1]) || !dynamic_cast<batch2::NoiseGate*>(effects[2]))
            return fail("insert EQ, Limiter and Gate after the MIDI synth");
        const auto trackID = track->itemID;
        for (size_t i = 0; i < effects.size(); ++i)
        {
            auto* plugin = effects[i];
            auto& editor = gui.effectsEditor;
            if (!editor.open(trackID, plugin->itemID) || editor.controls.size() != std::array<size_t, 3>{ 12, 2, 4 }[i]
                || editor.presets.size() != 3)
                return fail("open all parameter and factory preset controls");
            auto& control = *editor.controls.front();
            auto parameter = plugin->getAutomatableParameterByID(control.definition.id);
            if (!parameter || !parameter->getDefaultValue())
                return fail("read parameter reset default");
            const auto defaultValue = *parameter->getDefaultValue();
            const auto value = i == 0 ? 810.0f : -12.0f;
            control.value.setText(i == 0 ? "810 Hz" : "-12.0 dB", ju::sendNotificationSync);
            if (std::abs(parameter->getCurrentExplicitValue() - value) > 0.0001f
                || !gui.replayHistory(false)
                || std::abs(parameter->getCurrentExplicitValue() - defaultValue) > 0.0001f
                || !gui.replayHistory(true)
                || std::abs(parameter->getCurrentExplicitValue() - value) > 0.0001f)
                return fail("direct entry, default undo and redo");
            if (!editor.applyPreset(editor.presets[1]) || !gui.replayHistory(false)
                || std::abs(parameter->getCurrentExplicitValue() - value) > 0.0001f
                || !editor.saveCurrentPreset("Batch 2 test preset"))
                return fail("factory preset undo and per-effect user preset save");
            editor.bypass.onClick();
            if (plugin->isEnabled())
                return fail("shared bypass action");
            gui.actionSelection.effects = { plugin->itemID };
            gui.editInspectorEffect(UniversalAction::copy);
            gui.editInspectorEffect(UniversalAction::paste);
            const auto copied = audioInserts(track).back();
            if (copied == plugin || copied->itemID == plugin->itemID || copied->isEnabled()
                || copied->getPluginType() != plugin->getPluginType()
                || std::abs(copied->getAutomatableParameterByID(control.definition.id)->getCurrentExplicitValue() - value) > 0.0001f)
                return fail("individual effect copy preserves values and bypass with a new ID");
            editor.close();
        }
        gui.actionSelection.effects = { effects[1]->itemID };
        gui.reorderEffects(0);
        gui.addInspectorEffect(gui.resolveInspectorChannel(), 1);
        gui.addInspectorEffect(gui.resolveInspectorChannel(), 2);
        gui.editInspectorEffect(UniversalAction::paste);
        const auto ordered = audioInserts(track);
        if (ordered.size() != 8 || ordered[0] != effects[1] || !gui.save())
            return fail("reorder mixed chain, enforce eight slots and save");
        auto reopened = te::loadEditFromFile(engine, project);
        const auto restored = reopened ? audioInserts(te::findAudioTrackForID(*reopened, trackID)) : std::vector<te::Plugin*>{};
        if (restored.size() != ordered.size())
            return fail("restore mixed chain");
        for (size_t i = 0; i < ordered.size(); ++i)
            if (restored[i]->itemID != ordered[i]->itemID || restored[i]->isEnabled() != ordered[i]->isEnabled())
                return fail("restore effect sequence and bypass");
        return true;
    }

    static bool testDrumLaneEffects(te::Engine& engine, const ju::File& dir)
    {
        const auto file = dir.getChildFile("lane.tracktionedit");
        MainGui gui(engine, dir.getChildFile("lane.settings"));
        auto project = te::createEmptyEdit(engine, file);
        auto* master = drumMaster::provision(*project, true);
        if (!master)
            return false;
        gui.setProject(std::move(project), file);
        auto* lane = gui.trackAt(1);
        auto* other = gui.trackAt(2);
        if (!lane || !other || !drumMaster::isLane(*lane) || !drumMaster::isLane(*other))
            return false;
        auto* sampler = drumMaster::sampler(*lane);
        auto* fader = audioRouting::fader(*lane);
        const auto sample = dir.getChildFile("Drum Samples/Kit/Clap.wav");
        if (!sampler || !drumMaster::sampler(*other) || sample.getParentDirectory().createDirectory().failed()
            || !writeTestWave(sample) || !gui.setResourceRoot(dir))
            return false;
        const auto state = sampler->state.getChildWithName(drumMaster::laneType);
        const auto otherState = drumMaster::sampler(*other)->state.getChildWithName(drumMaster::laneType);
        const auto before = state[drumMaster::sampleProperty].toString();
        const auto otherBefore = otherState[drumMaster::sampleProperty].toString();
        gui.selectTrack(1);
        gui.editDrumLanes(false);
        if (gui.browser.mode != pluginBrowser::Mode::samples || !gui.browser.isVisible())
            return false;
        const auto choices = gui.browser.sampleSource();
        const auto match = std::find_if(choices.begin(), choices.end(), [&](const auto& entry) {
            return entry.key == sample.getFullPathName();
        });
        if (match == choices.end())
            return false;
        gui.browser.dismiss();
        if (state[drumMaster::sampleProperty].toString() != before)
            return false;
        gui.editDrumLanes(false);
        gui.selectTrack(2);
        gui.applyBrowserEntry(*match);
        if (gui.browser.isVisible() || sampler->resolveSample(state) != sample
            || otherState[drumMaster::sampleProperty].toString() != otherBefore)
            return false;
        gui.useHistory(false);
        if (state[drumMaster::sampleProperty].toString() != before)
            return false;
        gui.selectTrack(2);
        gui.openBrowser(pluginBrowser::Mode::effects);
        gui.selectTrack(1);
        const auto target = gui.resolveInspectorChannel();
        if (!sampler || !fader || target.track != lane || !gui.effectButtons.front()->isEnabled()
            || !gui.browserDestination(target, false) || gui.browserDestination(target, true))
            return false;
        const auto add = [&](int choice) {
            for (const auto& item : gui.browser.builtins)
                if (!item.instrument && item.native == choice)
                {
                    gui.applyBrowserEntry(item);
                    return;
                }
        };
        add(1);
        add(2);
        auto effects = audioInserts(lane);
        if (effects.size() != 2 || !gui.browser.isVisible() || !audioInserts(other).empty()
            || !audioInserts(master).empty() || lane->pluginList.indexOf(sampler) >= lane->pluginList.indexOf(effects[0])
            || lane->pluginList.indexOf(effects[1]) >= lane->pluginList.indexOf(fader))
            return false;
        const auto first = effects[0]->itemID, second = effects[1]->itemID;
        gui.actionSelection.requestedArea = EditingArea::inspector;
        gui.actionSelection.effects = { first, second };
        gui.dispatchAction(UniversalAction::remove);
        if (!audioInserts(lane).empty() || drumMaster::sampler(*lane) != sampler || audioRouting::fader(*lane) != fader)
            return false;
        gui.useHistory(false);
        effects = audioInserts(lane);
        if (effects.size() != 2 || effects[0]->itemID != first || effects[1]->itemID != second)
            return false;
        gui.useHistory(true);
        return audioInserts(lane).empty() && drumMaster::sampler(*lane) == sampler
            && audioRouting::fader(*lane) == fader && gui.browser.isVisible();
    }

    static bool testInspectorEffects(te::Engine& engine)
    {
        const auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-inspector-effects", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        if (!testDrumLaneEffects(engine, dir))
            return false;
        const auto project = dir.getChildFile("effects.tracktionedit");
        MainGui gui(engine, dir.getChildFile("gui.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!track || !insertBuiltIn<te::FourOscPlugin>(*track, true))
            return false;
        gui.addInspectorEffect(gui.resolveInspectorChannel(), 2);
        for (int i = 0; i < 8; ++i)
            gui.addInspectorEffect(gui.resolveInspectorChannel(), 1);
        auto effects = audioInserts(track);
        if (effects.size() != 8 || track->pluginList.indexOf(effects.front()) <= 0)
            return false;
        if (!dynamic_cast<te::CompressorPlugin*>(effects.front()))
            return false;
        const auto id = effects[1]->itemID;
        gui.actionSelection.effects = { id };
        gui.reorderEffects(0);
        effects = audioInserts(track);
        if (effects.size() != 8 || effects[0]->itemID != id)
            return false;
        gui.inspectorEffects.selectRow(2);
        gui.inspectorEffects.selectRow(0);
        if (gui.effectsEditor.isOpen() || !gui.actionSelection.effects.contains(id))
            return false;

        const auto now = ju::Time::getCurrentTime();
        const ju::MouseEvent click(ju::Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0,
            &gui.inspectorEffects, &gui.inspectorEffects, now, {}, now, 2, false);
        gui.inspectorEffectsModel.listBoxItemDoubleClicked(0, click);
        if (!gui.effectsEditor.isOpen() || gui.activeEditingArea() != EditingArea::window
            || !gui.actionSelection.effects.contains(id))
            return false;
        auto& editor = gui.effectsEditor;
        const auto roomSize = std::find_if(editor.controls.begin(), editor.controls.end(),
            [](const auto& control) { return control->definition.id == "room size"; });
        if (roomSize == editor.controls.end())
            return false;
        (*roomSize)->slider.setValue(0.63, ju::sendNotificationSync);
        auto* edited = dynamic_cast<te::ReverbPlugin*>(effects[0]);
        auto* neighbour = dynamic_cast<te::ReverbPlugin*>(effects[2]);
        if (!edited || !neighbour || std::abs(edited->getRoomSize() - 0.63f) > 0.0001f
            || std::abs(neighbour->getRoomSize() - 0.3f) > 0.0001f)
            return false;
        gui.toggleInspectorEffect();
        if (effects[0]->isEnabled() || editor.bypass.getButtonText() != "BYPASSED" || !gui.save())
            return false;
        auto reopened = te::loadEditFromFile(engine, project);
        const auto restored = reopened ? audioInserts(te::findAudioTrackForID(*reopened, track->itemID))
                                       : std::vector<te::Plugin*>{};
        if (restored.size() != 8 || !dynamic_cast<te::CompressorPlugin*>(restored[1]) || restored[0]->itemID != id || restored[0]->isEnabled())
            return false;
        auto* restoredReverb = dynamic_cast<te::ReverbPlugin*>(restored[0]);
        if (!restoredReverb || std::abs(restoredReverb->getRoomSize() - 0.63f) > 0.0001f)
            return false;
        gui.editInspectorEffect(UniversalAction::remove);
        if (audioInserts(track).size() != 7 || editor.isOpen())
            return false;
        gui.inspectorEQ[0].setValue(8.0, ju::dontSendNotification);
        gui.setInspectorEQ(0);
        const auto* eq = trackEQ(track);
        if (!eq || audioInserts(track).size() != 7
            || eq->loFreqValue.get() != 100.0f || eq->loGainValue.get() != 8.0f)
            return false;
        gui.useHistory(false);
        if (trackEQ(track) != nullptr)
            return false;
        gui.useHistory(true);
        auto* restoredEQ = trackEQ(track);
        if (!restoredEQ || restoredEQ->loGainValue.get() != 8.0f)
            return false;
        gui.inspectorEQ[0].setValue(-7.0, ju::sendNotificationSync);
        gui.useHistory(false);
        if (restoredEQ->getAutomatableParameterByID(eqGainIDs[0])->getCurrentValue() != 8.0f)
            return false;
        gui.eqBypass.onClick();
        if (restoredEQ->isEnabled() || !gui.save())
            return false;
        auto withEQ = te::loadEditFromFile(engine, project);
        auto* savedEQ = withEQ ? trackEQ(te::findAudioTrackForID(*withEQ, track->itemID)) : nullptr;
        if (!savedEQ || savedEQ->isEnabled() || savedEQ->loGainValue.get() != 8.0f)
            return false;

        // Non-adjacent inserts move as a group. Automation stays with the original.
        using Action = UniversalAction;
        gui.panels.inspectorOpen = true;
        gui.actionSelection.requestedArea = EditingArea::inspector;
        const auto chain = audioInserts(track);
        if (chain.size() != 7)
            return false;
        const auto first = chain[0]->itemID;
        const auto third = chain[2]->itemID;
        auto* parameter = chain[2]->getAutomatableParameters().getFirst();
        parameter->getCurve().addPoint(te::TimePosition::fromSeconds(1.0), 0.5f, 0.0f);
        gui.actionSelection.effects = { third, first };
        gui.reorderEffects(7);
        const auto moved = audioInserts(track);
        if (moved.size() != 7 || moved[5]->itemID != first || moved[6]->itemID != third || !parameter->hasAutomationPoints()
            || gui.canDispatch(Action::remove))
            return false;
        gui.useHistory(false);
        if (audioInserts(track) != chain)
            return false;
        gui.useHistory(true);
        if (audioInserts(track) != moved)
            return false;
        gui.dispatchAction(Action::copy);
        if (gui.canDispatch(Action::paste))
            return false;
        gui.actionSelection.effects = { moved[0]->itemID, moved[1]->itemID };
        gui.dispatchAction(Action::remove);
        if (audioInserts(track).size() != 5)
            return false;
        gui.useHistory(false);
        if (audioInserts(track).size() != 7)
            return false;
        gui.useHistory(true);
        gui.dispatchAction(Action::paste);
        const auto pasted = audioInserts(track);
        if (pasted.size() != 7 || pasted[5]->itemID == first || pasted[6]->itemID == third
            || !dynamic_cast<te::CompressorPlugin*>(pasted[5]) || !dynamic_cast<te::ReverbPlugin*>(pasted[6])
            || pasted[6]->getAutomatableParameters().getFirst()->hasAutomationPoints())
            return false;
        const auto pastedID = pasted[6]->itemID;
        gui.useHistory(false);
        if (audioInserts(track).size() != 5)
            return false;
        gui.useHistory(true);
        const auto redone = audioInserts(track);
        return redone.size() == 7 && redone[6]->itemID == pastedID && redone[4]->itemID == third
            && redone[4]->getAutomatableParameters().getFirst()->hasAutomationPoints();
    }

    static bool testAudioOverlap(te::Engine& engine)
    {
        const auto fail = [](int line) {
            std::fprintf(stderr, "Inspector regression failed at MainGui.inc:%d\n", line);
            return false;
        };
        const auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-audio-overlap", {});
        if (dir.createDirectory().failed())
            return fail(__LINE__);
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        const auto project = dir.getChildFile("overlap.tracktionedit");
        const auto source = dir.getChildFile("source.wav");
        MainGui gui(engine, dir.getChildFile("gui.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(false);
        auto* track = gui.actionTrack();
        const auto start = te::TimePosition::fromSeconds(0.1);
        auto init = [&gui](auto& audio) { gui.initialiseFades(audio); };
        if (!track || !writeTestWave(source, 13230) || !insertAudio(*track, source, start, init)
            || !insertAudio(*track, source, start, init))
            return fail(__LINE__);

        auto clips = track->getClips();
        if (clips.size() != 2)
            return fail(__LINE__);
        const auto summedFile = dir.getChildFile("summed.wav");
        const auto singleFile = dir.getChildFile("single.wav");
        clips[1]->state.setProperty("simpleDawReplaceOverlap", true, nullptr);
        const auto trackID = track->itemID;
        if (!gui.save())
            return fail(__LINE__);
        gui.setProject(te::loadEditFromFile(engine, project), project);
        auto* restoredTrack = gui.trackForID(trackID);
        if (!restoredTrack || restoredTrack->getClips().size() != 2 || !renderFixtureWave(*gui.edit, summedFile))
            return fail(__LINE__);
        restoredTrack->getClips()[1]->setMuted(true);
        gui.edit->restartPlayback();
        if (!renderFixtureWave(*gui.edit, singleFile))
            return fail(__LINE__);

        const auto peak = [](const ju::File& file) {
            ju::AudioFormatManager formats;
            formats.registerBasicFormats();
            std::unique_ptr<ju::AudioFormatReader> reader(formats.createReaderFor(file));
            if (!reader || reader->lengthInSamples > 100000)
                return -1.0f;
            ju::AudioBuffer<float> data(2, static_cast<int>(reader->lengthInSamples));
            if (!reader->read(&data, 0, data.getNumSamples(), 0, true, true))
                return -1.0f;
            return data.getMagnitude(0, data.getNumSamples());
        };
        const auto summed = peak(summedFile);
        const auto single = peak(singleFile);
        if (single <= 0.02f || std::abs(summed / single - 2.0f) >= 0.12f)
            return fail(__LINE__);
        auto* left = dynamic_cast<te::AudioClipBase*>(restoredTrack->getClips()[0]);
        auto* right = dynamic_cast<te::AudioClipBase*>(restoredTrack->getClips()[1]);
        const auto ms = [](double n) { return te::TimeDuration::fromSeconds(n / 1000); };
        const auto near = [](auto a, auto b) { return std::abs((a - b).inSeconds()) < 1e-8; };
        if (!left || !right || !near(left->getFadeOut(), ms(5)) || !near(right->getFadeIn(), ms(5))
            || left->getFadeInType() != te::AudioFadeCurve::sCurve
            || right->getFadeOutType() != te::AudioFadeCurve::sCurve)
            return fail(__LINE__);

        // Identical files at unity must null when just one clip is inverted.
        right->setMuted(false);
        const auto nullFile = dir.getChildFile("polarity-null.wav");
        if (!setInverted(*right, true))
            return fail(__LINE__);
        gui.edit->restartPlayback();
        if (!renderFixtureWave(*gui.edit, nullFile))
            return fail(__LINE__);
        const auto residual = peak(nullFile);
        if (residual < 0 || residual > single * 0.001f || !setInverted(*right, false))
            return fail(__LINE__);

        auto move = [&](double delta) {
            return gui.applyClipChanges(gui.movePlan({ right }, 0, ms(delta)), "Move audio");
        };
        if (!move(250) || !near(left->getFadeOut(), ms(5)) || !near(right->getFadeIn(), ms(5)))
            return fail(__LINE__);
        gui.settings.setValue("autoCrossfade", true);
        if (!move(20) || !near(left->getFadeOut(), ms(30)) || !near(right->getFadeIn(), ms(30))
            || left->getFadeOutType() != te::AudioFadeCurve::convex
            || right->getFadeInType() != te::AudioFadeCurve::convex)
            return fail(__LINE__);
        gui.useHistory(false);
        if (!near(left->getFadeOut(), ms(5)) || !near(right->getFadeIn(), ms(5))
            || !near(right->getPosition().getStart() - start, ms(250)))
            return fail(__LINE__);
        gui.useHistory(true);
        if (!near(left->getFadeOut(), ms(30)) || !near(right->getFadeIn(), ms(30)))
            return fail(__LINE__);
        gui.settings.setValue("equalGain", true);
        if (!gui.applyClipChanges(gui.resizeClip(*left, false, ms(-10)), "Resize audio")
            || !near(left->getFadeOut(), ms(20)) || !near(right->getFadeIn(), ms(20))
            || left->getFadeOutType() != te::AudioFadeCurve::linear
            || right->getFadeInType() != te::AudioFadeCurve::linear)
            return fail(__LINE__);
        left->state.setProperty(clipLock::property, true, nullptr);
        if (!move(5) || !near(left->getFadeOut(), ms(20)) || !near(right->getFadeIn(), ms(20)))
            return fail(__LINE__);
        left->state.removeProperty(clipLock::property, nullptr);
        gui.settings.setValue("autoCrossfade", false);
        return testSplitAndTrim(gui, *restoredTrack->getClips().getFirst()) && testAudioGlue(gui, source);
    }

    static bool testClipPlacementAndMinimum(MainGui& gui, te::Engine& engine, const ju::File& project,
                                            const ju::File& audio, bool (*check)(bool, const char*))
    {
        using Action = UniversalAction;
        const auto seconds = te::TimePosition::fromSeconds<double>;
        if (!gui.ensureTestArrangementTracks(3))
            return false;
        auto* first = gui.trackAt(0);
        auto* second = gui.trackAt(1);
        auto* third = gui.trackAt(2);
        first->state.setProperty(trackTypeProperty, "MIDI", nullptr);
        second->state.setProperty(trackTypeProperty, "MIDI", nullptr);
        third->state.setProperty(trackTypeProperty, "Audio", nullptr);
        if (!check(insertAudio(*third, audio, seconds(3)), "create short WAV fixture"))
            return false;

        gui.selectTrack(2);
        gui.insertMidi();
        if (!check(third->getClips().size() == 1 && gui.status.getText().contains("Cannot place MIDI clips"),
                   "MIDI Item refuses an Audio track"))
            return false;
        gui.selectTrack(0);
        gui.importWave();
        if (!check(first->getClips().isEmpty() && gui.status.getText().contains("Cannot place Audio clips"),
                   "Audio File refuses a MIDI track before choosing a file"))
            return false;

        auto midi = te::insertMIDIClip(*first, "Threshold", { seconds(1), seconds(1.135) });
        if (!check(midi != nullptr, "create MIDI clip near the size threshold"))
            return false;
        const auto id = midi->itemID;
        midi = nullptr;
        const auto find = [&] { return te::findClipForID(*gui.edit, id); };
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.actionSelection.setClips({ id });
        gui.setTimelineSnap(1);
        const auto original = find()->getPosition();
        gui.dispatchAction(Action::endMinus);
        const auto atMinimum = find()->getPosition();
        if (!check(std::abs(atMinimum.getLength().inSeconds() - 0.125) < 1.0e-9
                && !gui.canDispatch(Action::endMinus) && !gui.canDispatch(Action::startPlus),
                   "Snap Off reaches the exact 4/4 threshold and blocks both further shrink actions"))
            return false;
        gui.useHistory(false);
        if (!check(find()->getPosition() == original, "Undo restores pre-trim duration"))
            return false;
        gui.useHistory(true);
        if (!check(find()->getPosition() == atMinimum, "Redo restores exact threshold"))
            return false;
        gui.setTimelineSnap(4);
        if (!check(!gui.canDispatch(Action::endMinus) && !gui.canDispatch(Action::startPlus),
                   "Snap On does not override the minimum"))
            return false;

        gui.setTimelineSnap(1);
        find()->setPosition({ { seconds(1), seconds(1.04) }, {} });
        if (!check(!gui.canDispatch(Action::startPlus) && !gui.canDispatch(Action::endMinus)
                && !gui.canDispatch(Action::startMinus) && gui.canDispatch(Action::endPlus),
                   "legacy short clip can grow without revealing media before its source"))
            return false;
        gui.dispatchAction(Action::endPlus);
        if (!check(std::abs(find()->getPosition().getLength().inSeconds() - 0.05) < 1.0e-9
                && !gui.canDispatch(Action::endMinus), "a short clip grows by one full Snap Off step"))
            return false;

        if (!check(gui.canDispatch(Action::down), "compatible single vertical move is available"))
            return false;
        gui.dispatchAction(Action::down);
        if (!check(find()->getTrack() == second && gui.incompatiblePlacement(Action::down).isNotEmpty(),
                   "single vertical move rejects the next incompatible lane"))
            return false;
        gui.dispatchAction(Action::down);
        if (!check(find()->getTrack() == second && third->getClips().size() == 1, "rejected move starts no transaction"))
            return false;
        gui.useHistory(false);
        if (!check(find()->getTrack() == first, "Undo returns the compatible move to its source"))
            return false;
        gui.useHistory(true);
        if (!check(find()->getTrack() == second, "Redo restores the compatible move"))
            return false;

        auto& sequence = gui.edit->tempoSequence;
        sequence.getTimeSigAt(seconds(0)).setStringTimeSig("7/8");
        sequence.insertTempo(te::BeatPosition::fromBeats(1.0), 70.0, 1.0f);
        te::tempo::Sequence::Position position(sequence.getInternalSequence());
        const auto ppq = [&position](double beats) {
            position.setPPQTime(beats);
            return position.getTime();
        };
        const te::TimeRange acrossTempo { ppq(0.4), ppq(0.8) };
        if (!check(gui.meetsMinimumDuration(acrossTempo, { ppq(0.4), ppq(0.61875) })
                && !gui.meetsMinimumDuration(acrossTempo, { ppq(0.4), ppq(0.61) }),
                   "7/8 minimum uses the start meter and musical duration across a tempo change"))
            return false;

        gui.selectTrack(0);
        gui.dispatchAction(Action::copy);
        gui.selectTrack(2);
        gui.dispatchAction(Action::paste);
        if (!check(trackType(*gui.trackAt(3)) == TrackType::midi && gui.trackAt(3)->getClips().isEmpty(),
                   "duplicate preserves the type of an empty MIDI track"))
            return false;

        for (bool includeClips : { false, true })
        {
            gui.selectTrack(1);
            gui.duplicateTrack(*second, includeClips);
            auto* copy = gui.actionTrack();
            if (!check(copy && copy != second && trackType(*copy) == TrackType::midi
                    && copy->getClips().size() == (includeClips ? 1 : 0)
                    && second->getClips().size() == 1, "Duplicate respects Include clips"))
                return false;
            const auto copyID = copy->itemID;
            gui.useHistory(false);
            if (!check(!gui.trackForID(copyID), "Undo removes the duplicate"))
                return false;
            gui.useHistory(true);
            if (!check(gui.trackForID(copyID) && gui.trackForID(copyID)->getClips().size() == (includeClips ? 1 : 0),
                       "Redo restores the chosen clip option"))
                return false;
            gui.useHistory(false);
        }
        if (!check(gui.save(), "save explicitly typed tracks"))
            return false;
        gui.setProject(te::loadEditFromFile(engine, project), project);
        if (!check(gui.trackAt(3)->state[trackTypeProperty].toString() == "MIDI"
                && gui.trackAt(1)->state[trackTypeProperty].toString() == "MIDI"
                && gui.trackAt(2)->state[trackTypeProperty].toString() == "Audio",
                   "reopen preserves explicit typing"))
            return false;

        auto* destinationTrack = gui.trackAt(2);
        destinationTrack->state.removeProperty(trackTypeProperty, nullptr);
        if (!check(!validTrackTypes(*gui.edit) && placementError(TrackType::audio, *destinationTrack).isNotEmpty(),
                   "missing type rejects placement even with existing audio"))
            return false;
        destinationTrack->state.setProperty(trackTypeProperty, "Audio", nullptr);
        return check(validTrackTypes(*gui.edit)
                && te::insertMIDIClip(*destinationTrack, "Invalid placement", { seconds(1), seconds(2) }) != nullptr
                && !validTrackTypes(*gui.edit), "reject incompatible clip data");
    }

    static bool testRecordingIntegrity(te::Engine& engine)
    {
        auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory).getNonexistentChildFile("SimpleDAW-corrections", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        return testInputRoutes(engine, dir, 44100.0, 512) && testInputRoutes(engine, dir, 48000.0, 128);
    }

private:
    bool invokeShortcut(Command command, int key, bool down = true, ju::Component* origin = nullptr)
    {
        InvocationInfo invocation(command);
        invocation.invocationMethod = InvocationInfo::fromKeyPress;
        invocation.keyPress = ju::KeyPress(key);
        invocation.isKeyDown = down;
        invocation.originatingComponent = origin;
        return commandManager.invoke(invocation, false);
    }

    #include "../tests/AudioTakes.inc"

    static bool testInputRoutes(te::Engine& engine, const ju::File& directory, double rate, int frames)
    {
        auto& manager = engine.getDeviceManager();
        auto& host = manager.getHostedAudioDeviceInterface();
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = rate;
        params.blockSize = frames;
        host.initialise(params);
        host.prepareToPlay(params.sampleRate, params.blockSize);
        manager.dispatchPendingUpdates();
        for (int i = 0; i < manager.getNumWaveInDevices(); ++i)
            if (auto* wave = manager.getWaveInDevice(i))
                wave->setEnabled(true);
        manager.deviceManager.dispatchPendingMessages();
        manager.dispatchPendingUpdates();

        MainGui gui(engine, directory.getChildFile("routes.settings"));
        const auto path = directory.getChildFile("routes.tracktionedit");
        auto project = te::createEmptyEdit(engine, path);
        // The initial track supplied by Tracktion also needs an explicit
        // type for the production track Copy command.
        project->ensureNumberOfAudioTracks(2);
        for (auto* track : te::getAudioTracks(*project))
            track->state.setProperty(trackTypeProperty, "Audio", nullptr);
        gui.setProject(std::move(project), path);
        // Creating tracks schedules Tracktion's MIDI inventory update.
        // Finish device setup before retaining any input instances.
        ju::MessageManager::getInstance()->runDispatchLoopUntil(100);
        manager.dispatchPendingUpdates();
        auto& routeEdit = gui.edit;
        auto& transport = routeEdit->getTransport();
        transport.ensureContextAllocated();
        auto tracks = te::getAudioTracks(*routeEdit);
        auto inputs = routeEdit->getAllInputDevices();
        inputs.removeIf([](auto* input) { return input->getInputDevice().getDeviceType() != te::InputDevice::waveDevice; });
        if (inputs.isEmpty())
            return false;
#if JUCE_LINUX
        const auto stereoRoute = std::find_if(inputs.begin(), inputs.end(), [](auto* route) {
            const auto* wave = dynamic_cast<const te::WaveInputDevice*>(&route->getInputDevice());
            return wave && wave->getChannels().size() == 2;
        });
        if (stereoRoute == inputs.end())
            return false;
        auto* stereo = inputs.removeAndReturn(inputs.indexOf(*stereoRoute));
        const auto* pair = stereo ? dynamic_cast<const te::WaveInputDevice*>(&stereo->getInputDevice()) : nullptr;
        if (!pair || pair->getChannels()[0].indexInDevice != 0 || pair->getChannels()[1].indexInDevice != 1
            || inputs.size() < 2)
            return false;
#endif
        auto& input = *inputs[0];
        auto& first = *tracks[0];
        auto& second = *tracks[1];
#if JUCE_LINUX
        if (inputs.size() < 2)
            return false;
        auto& otherInput = *inputs[1];
        const auto* mono1 = dynamic_cast<const te::WaveInputDevice*>(&input.getInputDevice());
        const auto* mono2 = dynamic_cast<const te::WaveInputDevice*>(&otherInput.getInputDevice());
        if (!mono1 || !mono2 || mono1->getChannels().size() != 1 || mono2->getChannels().size() != 1
            || mono1->getChannels()[0].indexInDevice == mono2->getChannels()[0].indexInDevice)
            return false;
        if (toggleInput(input, first).failed() || toggleInput(otherInput, second).failed()
            || !isArmed(input, first.itemID) || !isArmed(otherInput, second.itemID)
            || isArmed(input, second.itemID) || isArmed(otherInput, first.itemID)
            || toggleInput(input, first).failed() || toggleInput(otherInput, second).failed())
            return false;
#endif
        input.getInputDevice().setMonitorMode(te::InputDevice::MonitorMode::automatic);
        std::fprintf(stderr, "Assigning two hosted routes\n");
        if (toggleInput(input, first).failed() || toggleInput(input, second).failed()
            || !isArmed(input, first.itemID) || !isArmed(input, second.itemID))
            return false;
        if (toggleInput(input, first).failed() || isArmed(input, first.itemID)
            || !isArmed(input, second.itemID) || toggleInput(input, first).failed())
            return false;
        std::fprintf(stderr, "Checking hosted track copy and route history\n");
        using Action = UniversalAction;
        gui.selectTrack(0);
        if (gui.actionTrack() != &first || !gui.canDispatch(Action::copy))
            return false;
        gui.dispatchAction(Action::copy);
        gui.selectTrack(1);
        if (gui.actionTrack() != &second || !gui.canDispatch(Action::paste))
            return false;
        gui.dispatchAction(Action::paste);
        auto* clone = gui.trackAt(2);
        if (!clone || !isArmed(input, clone->itemID) || !isArmed(input, first.itemID)
            || !isArmed(input, second.itemID) || !clone->getOutput().usesDefaultAudioOut())
            return false;
        const auto cloneID = clone->itemID;
        gui.useHistory(false);
        if (gui.trackCount() != 2 || isArmed(input, cloneID))
            return false;
        gui.useHistory(true);
        if (gui.trackCount() != 3 || !isArmed(input, cloneID))
            return false;
        gui.useHistory(false);

        // Applying Inspector settings must not copy the source's input assignment.
        if (toggleInput(input, second).failed())
            return false;
        gui.selectTrack(0);
        gui.useInspectorSettings(false);
        gui.selectTrack(1);
        gui.useInspectorSettings(true);
        if (!isArmed(input, first.itemID) || isArmed(input, second.itemID)
            || toggleInput(input, second).failed())
            return false;
        auto* firstMeterPlugin = first.getLevelMeterPlugin();
        auto* secondMeterPlugin = second.getLevelMeterPlugin();
        if (!firstMeterPlugin || !secondMeterPlugin)
        {
            std::fprintf(stderr, "Tracks have no level meter plugins\n");
            return false;
        }
        Meter firstMeter(*firstMeterPlugin);
        Meter secondMeter(*secondMeterPlugin);
        routeEdit->setCountInMode(te::Edit::CountIn::none);
        std::fprintf(stderr, "Starting hosted audio and transport\n");
        const auto deviceID = input.getInputDevice().getDeviceID();
        std::jthread processing([&](std::stop_token stop) {
            ju::AudioBuffer<float> buffer(2, params.blockSize);
            ju::MidiBuffer midi;
            while (!stop.stop_requested())
            {
                for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                        buffer.setSample(channel, sample, sample % 32 < 16 ? 0.2f : -0.2f);
                midi.clear();
                host.processBlock(buffer, midi);
                ju::Thread::sleep(4);
            }
        });
        if (gui.commandManager.getKeyMappings()->findCommandForKeyPress(ju::KeyPress(ju::KeyPress::spaceKey)) != playStop
            || !gui.invokeShortcut(playStop, ju::KeyPress::spaceKey) || !transport.isPlaying())
            return false;
        const auto waitForLevels = [&](bool firstAudible) {
            for (int i = 0; i < 50; ++i)
            {
                ju::MessageManager::getInstance()->runDispatchLoopUntil(20);
                const auto audible = [](Meter& meter) {
                    return meter.client.getAndClearAudioLevel(0).dB > -55.0f;
                };
                const bool firstHasSignal = audible(firstMeter);
                const bool secondHasSignal = audible(secondMeter);
                if (firstHasSignal == firstAudible && secondHasSignal)
                    return true;
            }
            return false;
        };
        std::fprintf(stderr, "Checking live levels before route removal\n");
        if (!waitForLevels(true) || !transport.isPlaying())
        {
            std::fprintf(stderr, "Hosted playback failed to settle with both inputs active (playing=%d)\n",
                         static_cast<int>(transport.isPlaying()));
            return false;
        }
        const auto findInput = [&]() -> te::InputDeviceInstance* {
            for (auto* current : routeEdit->getAllInputDevices())
                if (current->getInputDevice().getDeviceID() == deviceID)
                    return current;
            return nullptr;
        };
        const auto hasRoutes = [&](bool firstArmed) {
            const auto current = findInput();
            return current && isArmed(*current, first.itemID) == firstArmed
                && isArmed(*current, second.itemID);
        };
        std::fprintf(stderr, "Removing one route during playback\n");
        auto* currentInput = findInput();
        if (!currentInput || toggleInput(*currentInput, first).failed() || !hasRoutes(false))
            return false;
        std::fprintf(stderr, "Checking live levels after route removal\n");
        const bool levelsCorrect = waitForLevels(false);
        const bool routesCorrect = hasRoutes(false);
        if (!levelsCorrect || !routesCorrect || !transport.isPlaying())
        {
            std::fprintf(stderr, "After removal: levels=%d routes=%d playing=%d\n",
                         static_cast<int>(levelsCorrect), static_cast<int>(routesCorrect),
                         static_cast<int>(transport.isPlaying()));
            return false;
        }
        std::fprintf(stderr, "Stopping playback and starting hosted recording\n");
        const auto routeFailure = [&](int line, const char* check) {
            const auto* playback = transport.getCurrentPlaybackContext();
            std::fprintf(stderr, "recording_integrity MainGui.inc:%d %s (%.0f Hz, %d frames) "
                "playing=%d recording=%d stopping=%d transition=%d countIn=%d punchMode=%d punchDestinationsPresent=%d "
                "context=%d running=%d activeDevices=%d mixerLive=%d undoActions=%d\n",
                line, check, rate, frames, transport.isPlaying(), transport.isRecording(), transport.isRecordingStopping(),
                gui.recordingTransition, gui.countInPending(), static_cast<bool>(routeEdit->recordingPunchInOut),
                !gui.punchDestinations.empty(), playback != nullptr, playback && playback->isPlaying(),
                playback ? playback->getNumActivelyRecordingDevices() : -1, gui.mixerLive(),
                routeEdit->getUndoManager().getNumActionsInCurrentTransaction());
            return false;
        };
        if (!gui.invokeShortcut(playStop, ju::KeyPress::spaceKey, false))
            return routeFailure(__LINE__, "Space release rejected");
        if (!transport.isPlaying())
            return routeFailure(__LINE__, "Space release stopped playback");
        if (!gui.invokeShortcut(playStop, ju::KeyPress::spaceKey))
            return routeFailure(__LINE__, "Space press rejected");
        if (transport.isPlaying())
            return routeFailure(__LINE__, "Space press did not stop playback");
        currentInput = findInput();
        if (!currentInput)
            return routeFailure(__LINE__, "hosted input missing");
        if (toggleInput(*currentInput, first).failed())
            return routeFailure(__LINE__, "first route restoration failed");
        transport.record(false);
        bool bothRecording = false, foundDevice = false;
        for (auto* current : routeEdit->getAllInputDevices())
            if (current->getInputDevice().getDeviceID() == deviceID)
            {
                foundDevice = true;
                const auto firstFile = current->getRecordingFile(first.itemID);
                const auto secondFile = current->getRecordingFile(second.itemID);
                const bool recording = transport.isRecording();
                bothRecording = recording && firstFile != ju::File{} && secondFile != ju::File{} && firstFile != secondFile;
                if (!bothRecording)
                {
                    std::fprintf(stderr, "Native probe firstAssigned=%d secondAssigned=%d distinct=%d firstExists=%d secondExists=%d\n",
                        firstFile != ju::File{}, secondFile != ju::File{}, firstFile != secondFile,
                        firstFile.existsAsFile(), secondFile.existsAsFile());
                    routeFailure(__LINE__, !recording ? "native recording inactive" : firstFile == ju::File{} ? "first file missing"
                        : secondFile == ju::File{} ? "second file missing" : "shared recording file");
                }
                break;
            }
        if (!foundDevice)
            routeFailure(__LINE__, "native recording device missing");
        transport.stop(true, false);
        if (!bothRecording)
            return false;

        // From this point the test controls the audio clock directly. The
        // message loop must not run to release a prepared count-in.
        processing.request_stop();
        processing.join();
        ju::AudioBuffer<float> block(2, params.blockSize);
        ju::MidiBuffer midi;
        const auto processBlock = [&] {
            for (int ch = 0; ch < 2; ++ch)
                for (int sample = 0; sample < params.blockSize; ++sample)
                    block.setSample(ch, sample, sample % 32 < 16 ? 0.2f : -0.2f);
            midi.clear();
            host.processBlock(block, midi);
        };
        const auto verifyStart = [&](bool recording, bool metronome, int bars, double start,
                                     std::optional<te::TimeRange> loop, bool punch) {
            gui.setRecordingPunch(punch);
            gui.timeSelection = loop;
            if (loop)
                transport.setLoopRange(*loop);
            gui.setLoopEnabled(loop.has_value() && !(recording && punch));
            gui.seek(start, false);
            if (punch)
                transport.setPosition(loop->getStart()); // emulate stale, independent engine position
            gui.settings.setValue("metronomeEnabled", metronome);
            gui.settings.setValue("countInEnabled", bars != 0);
            gui.settings.setValue("countInBars", std::max(1, bars));
            gui.applyMetronomeSettings();
            const auto clipCount = first.getClips().size();
            if (recording)
                gui.record();
            else
                gui.play();
            const auto* context = transport.getCurrentPlaybackContext();
            const auto startFailure = [&](int line, const char* check) {
                std::fprintf(stderr, "Start=%.9f recordingRequested=%d punch=%d bars=%d loop=%d metronome=%d\n",
                    start, recording, punch, bars, loop.has_value(), metronome);
                return routeFailure(line, check);
            };
            if ((bars || (recording && punch)) && gui.mixerLive())
                return startFailure(__LINE__, "protected mixer enabled");
            if (!context)
                return startFailure(__LINE__, "missing playback context");
            if (gui.countInPending() != (bars != 0))
                return startFailure(__LINE__, "unexpected count-in state");
            if (recording || bars != 0)
            {
                if (gui.canNavigateTimeline())
                    return startFailure(__LINE__, "navigation permitted");
                if (gui.canEditMetadata())
                    return startFailure(__LINE__, "metadata edits permitted");
                if (gui.canDispatch(UniversalAction::copy, EditingArea::timeline))
                    return startFailure(__LINE__, "timeline copy permitted");
            }
            const auto blockSeconds = params.blockSize / params.sampleRate;
            const auto tolerance = 2.0 / params.sampleRate;
            int callbacks = 0;
            while (!context->isPlaying() && callbacks < 5000)
            {
                processBlock();
                ++callbacks;
            }
            const auto sync = context->getSyncPoint();
            const auto firstPosition = context->getPosition().inSeconds();
            if (!context->isPlaying())
                return startFailure(__LINE__, "playback did not start within 5000 callbacks");
            if (!sync)
                return startFailure(__LINE__, "missing sync point");
            if (std::abs(firstPosition - start) > tolerance)
            {
                std::fprintf(stderr, "First position=%.9f tolerance=%.9f callbacks=%d\n", firstPosition, tolerance, callbacks);
                return startFailure(__LINE__, "first position mismatch");
            }
            if (gui.editCursor.inSeconds() != start)
                return startFailure(__LINE__, "edit cursor moved");
            if (bars && routeEdit->simpleDawTransportStart.started.load() != gui.pendingCountGeneration)
                return startFailure(__LINE__, "count-in generation mismatch");
            if (bars)
            {
                const auto target = te::TimePosition::fromSeconds(start);
                const auto beats = routeEdit->tempoSequence.getTimeSigAt(target).numerator.get() * bars;
                const auto seconds = beats / routeEdit->tempoSequence.getBeatsPerSecondAt(target, true);
                const auto expected = static_cast<int>(std::ceil(seconds / blockSeconds - 1.0e-8)) + 1;
                if (callbacks != expected)
                {
                    std::fprintf(stderr, "TC1 %d-bar countdown expected %d callbacks got %d\n", bars, expected, callbacks);
                    return startFailure(__LINE__, "count-in duration");
                }
            }
            // Exercise the actual command paths with two armed destinations.
            const bool exerciseMix = recording && !bars;
            long long compensation = 0;
            if (exerciseMix && !punch)
            {
                auto* route = findInput();
                auto* device = route ? dynamic_cast<te::WaveInputDevice*>(&route->getInputDevice()) : nullptr;
                if (!device)
                    return startFailure(__LINE__, "missing wave input for compensation");
                const double adjustment = device->getRecordAdjustmentMs() + manager.getRecordAdjustmentMs();
                compensation = std::llround(ju::jlimit(-3.0, 3.0, adjustment * 0.001) * rate)
                             + context->getLatencySamples();
            }
            if (exerciseMix)
            {
                const auto selected = gui.actionSelection.tracks;
                gui.actionSelection.tracks = { first.itemID, second.itemID };
                const auto actions = routeEdit->getUndoManager().getNumActionsInCurrentTransaction();
                gui.applyVmiMixerCommand({ simpleDaw::vmi::Control::mute, 127, 0 }, mixerTarget(first));
                gui.setMixerParameter(mixerTarget(first), MixerStrip::gain, -12);
                gui.actionSelection.tracks = selected;
                const auto gain = gui.mixerParameterValue(mixerTarget(first), MixerStrip::gain);
                const auto mixFailure = [&](int line, const char* check) {
                    std::fprintf(stderr, "Expected live/muted=%d firstMuted=%d secondMuted=%d gainAvailable=%d "
                        "gainDb=%.9f requestedDb=-12 undoBefore=%d undoAfter=%d\n",
                        !punch, first.isMuted(false), second.isMuted(false), gain.has_value(), gain.value_or(0.0),
                        actions, routeEdit->getUndoManager().getNumActionsInCurrentTransaction());
                    return startFailure(line, check);
                };
                if (gui.mixerLive() == punch)
                    return mixFailure(__LINE__, "mixer eligibility");
                if (first.isMuted(false) == punch)
                    return mixFailure(__LINE__, "first grouped mute");
                if (second.isMuted(false) == punch)
                    return mixFailure(__LINE__, "second grouped mute");
                if (!gain)
                    return mixFailure(__LINE__, "missing gain");
                if ((std::abs(*gain + 12) < 0.01) == punch)
                    return mixFailure(__LINE__, "gain eligibility at -12 dB");
                if (punch && routeEdit->getUndoManager().getNumActionsInCurrentTransaction() != actions)
                    return mixFailure(__LINE__, "punch Undo action count");
            }
            bool wrapped = false;
            auto last = sync->time;
            const int extra = static_cast<int>(std::ceil((punch ? 1.2 : 0.6) / blockSeconds));
            for (int i = 0; i < extra; ++i)
            {
                processBlock();
                if (auto next = context->getSyncPoint())
                {
                    wrapped |= next->time < last;
                    last = next->time;
                }
            }
            // The activation callback consumes input before the graph applies
            // the seek. Its input ends at the requested start. Map the exclusive
            // device boundary before Stop resets the playhead (as in punchCase).
            long long generated = 0;
            if (exerciseMix && !punch)
            {
                const auto end = context->globalStreamTimeToEditTimeUnlooped(manager.getCurrentStreamTime());
                generated = std::llround(end.inSeconds() * rate) - std::llround(start * rate);
            }
            const bool expectedWrap = loop && !(recording && punch) && start < loop->getEnd().inSeconds();
            gui.serviceCountIn();
            // Preserve the original cleanup even when a transport assertion fails.
            const bool state = (!gui.countInPending() || startFailure(__LINE__, "count-in still pending"))
                && (transport.isPlaying() || startFailure(__LINE__, "transport stopped early"))
                && (transport.isRecording() == recording || startFailure(__LINE__, "recording state mismatch"))
                && (wrapped == expectedWrap || startFailure(__LINE__, expectedWrap ? "missing loop wrap" : "unexpected loop wrap"));
            if (recording)
            {
                if (punch)
                    gui.servicePunch();
                else
                    gui.stop();
                if (transport.isRecording())
                    return startFailure(__LINE__, "still recording after completion");
                const auto clips = first.getClips();
                if (clips.size() != clipCount + 1)
                {
                    std::fprintf(stderr, "TC1 audio clip count %d, expected %d\n", clips.size(), clipCount + 1);
                    return startFailure(__LINE__, "first clip count");
                }
                auto* capture = dynamic_cast<te::AudioClipBase*>(clips.getLast());
                if (!capture)
                    return startFailure(__LINE__, "missing audio capture");
                if (capture->getFadeInType() != te::AudioFadeCurve::sCurve)
                    return startFailure(__LINE__, "fade-in type");
                if (capture->getFadeOutType() != te::AudioFadeCurve::sCurve)
                    return startFailure(__LINE__, "fade-out type");
                if (exerciseMix && !punch)
                {
                    gui.setMixerSwitch(first, MixerStrip::mute, false);
                    gui.setMixerSwitch(second, MixerStrip::mute, false);
                    gui.setMixerParameter(mixerTarget(first), MixerStrip::gain, 0);
                    // The native file must contain the original input while both outputs were muted.
                    auto* wave = dynamic_cast<te::WaveAudioClip*>(capture);
                    if (!wave)
                        return startFailure(__LINE__, "expected WaveAudioClip");
                    std::unique_ptr<ju::AudioFormatReader> reader(gui.arrangement.formats.createReaderFor(wave->getOriginalFile()));
                    ju::AudioBuffer<float> samples(1, 512);
                    if (!reader)
                    {
                        std::fprintf(stderr, "Recording file exists=%d bytes=%lld\n", wave->getOriginalFile().existsAsFile(),
                            static_cast<long long>(wave->getOriginalFile().getSize()));
                        return startFailure(__LINE__, "cannot open recording");
                    }
                    const auto midpoint = reader->lengthInSamples / 2;
                    if (!reader->read(&samples, 0, 512, midpoint, true, false))
                    {
                        std::fprintf(stderr, "Recording length=%lld readStart=%lld frames=512\n",
                            static_cast<long long>(reader->lengthInSamples), static_cast<long long>(midpoint));
                        return startFailure(__LINE__, "recording read failed");
                    }
                    for (int n = 0; n < 512; ++n)
                        if (std::abs(std::abs(samples.getSample(0, n)) - 0.2f) > 0.0001f)
                        {
                            std::fprintf(stderr, "Recording length=%lld frame=%lld windowIndex=%d expectedMagnitude=0.2 "
                                "actual=%.9f tolerance=0.0001\n", static_cast<long long>(reader->lengthInSamples),
                                static_cast<long long>(midpoint + n), n, samples.getSample(0, n));
                            return startFailure(__LINE__, "source sample mismatch");
                        }

                    const auto scheduled = static_cast<long long>(extra) * frames;
                    if (generated != scheduled)
                    {
                        std::fprintf(stderr, "C03 scheduled=%lld mapped=%lld startCallbacks=%d\n",
                                     scheduled, generated, callbacks);
                        return startFailure(__LINE__, "normal capture clock interval");
                    }
                    // A negative native adjustment writes a silence block in
                    // place of the first input block. A positive one trims PCM.
                    const auto padding = std::max(0LL, -compensation);
                    const auto skipped = compensation < 0 ? static_cast<long long>(frames) : compensation;
                    const auto expectedLength = generated - skipped + padding;
                    if (reader->lengthInSamples != expectedLength || expectedLength <= padding)
                    {
                        std::fprintf(stderr, "C03 generated=%lld compensation=%lld expected=%lld actual=%lld\n",
                            generated, compensation, expectedLength, static_cast<long long>(reader->lengthInSamples));
                        return startFailure(__LINE__, "normal capture length");
                    }
                    // Check the exact first signal frame, both edges and
                    // continuity, independently of the midpoint magnitude test.
                    for (long long offset = 0; offset < expectedLength; offset += samples.getNumSamples())
                    {
                        const int count = static_cast<int>(std::min<long long>(samples.getNumSamples(), expectedLength - offset));
                        if (!reader->read(&samples, 0, count, offset, true, false))
                            return startFailure(__LINE__, "normal capture interval read");
                        for (int i = 0; i < count; ++i)
                        {
                            const auto frame = offset + i;
                            const auto inputFrame = frame - padding + skipped;
                            const float expected = frame < padding ? 0.0f
                                : (inputFrame % frames) % 32 < 16 ? 0.2f : -0.2f;
                            const auto actual = samples.getSample(0, i);
                            if (!std::isfinite(actual) || std::abs(actual - expected) > 0.0001f)
                            {
                                std::fprintf(stderr, "C03 frame=%lld firstSignal=%lld input=%lld expected=%.6f actual=%.6f\n",
                                    frame, padding, inputFrame, expected, actual);
                                return startFailure(__LINE__, "normal capture signal boundary or continuity");
                            }
                        }
                    }
                }
                const auto recorded = capture->getPosition().time;
                const auto edge = std::min(0.005, recorded.getLength().inSeconds() / 2);
                if (std::abs(capture->getFadeIn().inSeconds() - edge) > 1e-8)
                    return startFailure(__LINE__, "fade-in duration");
                if (std::abs(capture->getFadeOut().inSeconds() - edge) > 1e-8)
                    return startFailure(__LINE__, "fade-out duration");
                const double expectedStart = punch ? loop->getStart().inSeconds() : start;
                if (std::abs(recorded.getStart().inSeconds() - expectedStart) > blockSeconds)
                {
                    std::fprintf(stderr, "Capture start=%.9f expected=%.9f\n", recorded.getStart().inSeconds(), expectedStart);
                    return startFailure(__LINE__, "capture start");
                }
                if (punch && std::abs((recorded.getEnd() - loop->getEnd()).inSeconds()) > blockSeconds)
                {
                    std::fprintf(stderr, "Capture end=%.9f expected=%.9f\n", recorded.getEnd().inSeconds(), loop->getEnd().inSeconds());
                    return startFailure(__LINE__, "punch end");
                }
                clips.getLast()->removeFromParent();
                if (second.getClips().size() != 1)
                    return startFailure(__LINE__, "second clip count");
                second.getClips().getLast()->removeFromParent();
            }
            else
                transport.stop(true, false);
            return state;
        };
        for (int repetition = 0; repetition < 2; ++repetition)
        {
            if (!verifyStart(false, false, 0, 0.2, {}, false))
                return false;
            const te::TimeRange window { te::TimePosition::fromSeconds(0.3), te::TimePosition::fromSeconds(0.5) };
            for (const double start : { 0.2, 0.4, 0.5, 0.7 })
                if (!verifyStart(false, false, repetition, start, window, false)
                    || !verifyStart(false, false, repetition, start, window, true))
                    return false;
        }
        routeEdit->tempoSequence.getTempoAt(te::TimePosition{}).setBpm(rate == 44100.0 ? 108.0 : 144.0);
        const te::TimeRange punchWindow { te::TimePosition::fromSeconds(0.35), te::TimePosition::fromSeconds(0.55) };
        for (const auto bars : { 0, 1, 2, 3, 4 })
            if (!verifyStart(true, bars % 2 != 0, bars, 0.2, {}, false)
                || !verifyStart(true, bars % 2 != 0, bars, 0.25, punchWindow, true))
                return false;

        // Exercise the native writer with indexed, nonzero input. Compare
        // the reopened file against the device clock independently of clip trim.
        const auto punchCase = [&](double cursor, double in, double out, double run,
                                   double adjustmentMs, bool rolling, bool checkEdits) {
            const auto fail = [&](int line) {
                std::fprintf(stderr, "B4 Punch failure at %d, %.0f Hz, cursor %.3f, window %.3f-%.3f\n",
                             line, rate, cursor, in, out);
                return routeFailure(line, "indexed punch");
            };
            auto* route = findInput();
            auto* device = route ? dynamic_cast<te::WaveInputDevice*>(&route->getInputDevice()) : nullptr;
            if (!device)
                return fail(__LINE__);
            const auto originalAdjustment = device->getRecordAdjustmentMs();
            const ju::ScopeGuard restoreAdjustment { [&] { device->setRecordAdjustmentMs(originalAdjustment); } };
            device->setRecordAdjustmentMs(adjustmentMs);
            gui.settings.setValue("countInEnabled", false);
            gui.settings.setValue("metronomeEnabled", false);
            gui.applyMetronomeSettings();
            gui.timeSelection = te::TimeRange { te::TimePosition::fromSeconds(in), te::TimePosition::fromSeconds(out) };
            gui.seek(cursor, false);
            const auto before = first.getClips().size();
            if (rolling)
            {
                // The GUI only accepts Record while stopped. Exercise Tracktion's
                // rolling entry point with the same selection used by gui.record().
                transport.setLoopRange(*gui.timeSelection);
                gui.play();
                for (int i = 0; i < 4; ++i)
                    processBlock();
                const auto* playback = transport.getCurrentPlaybackContext();
                if (!playback || !playback->isPlaying() || playback->getPosition().inSeconds() <= cursor
                    || transport.isRecording())
                    return fail(__LINE__);
                transport.record(false);
            }
            else
                gui.record();
            if (cursor >= in)
            {
                if (transport.isRecording())
                    return routeFailure(__LINE__, "punch started at or beyond punch-in");
                return first.getClips().size() == before || routeFailure(__LINE__, "rejected punch changed clip count");
            }
            const auto* context = transport.getCurrentPlaybackContext();
            if (!context || !transport.isRecording())
                return fail(__LINE__);
            const auto frame = [rate](double seconds) { return std::llround(seconds * rate); };
            const auto signal = [](long long index) {
                return 0.125f + static_cast<float>((index * 137 + index / 4093) % 4093) / 8192.0f;
            };
            const auto delay = frame(adjustmentMs / 1000.0) + manager.getRecordAdjustmentSamples()
                               + context->getLatencySamples();
            const auto initial = frame(manager.getCurrentStreamTime());
            const auto blocks = static_cast<int>(std::ceil(run * rate / frames));
            for (int i = 0; i < blocks; ++i)
            {
                for (int n = 0; n < frames; ++n)
                    for (int ch = 0; ch < 2; ++ch)
                        block.setSample(ch, n, signal(initial + i * frames + n));
                midi.clear();
                host.processBlock(block, midi);
                if (!rolling && cursor == 0.7 && i == blocks / 2)
                {
                    gui.stop();
                    gui.stop();
                    if (!transport.isRecording())
                        return fail(__LINE__);
                }
            }
            const auto now = manager.getCurrentStreamTime();
            const auto timeline = frame(context->globalStreamTimeToEditTimeUnlooped(now).inSeconds());
            const auto shift = frame(now) - timeline + delay;
            const auto fileStart = std::max({ frame(in - 0.5), frame(cursor), initial - shift });
            const auto fileEnd = std::min(frame(out + 0.5), frame(now) - shift);
            const auto left = std::max(frame(in), fileStart);
            const auto right = std::min({ frame(out), fileEnd, frame(context->getUnloopedPosition().inSeconds()) });
            if (!transport.isPlaying() || !transport.isRecording() || timeline < frame(cursor + run) - frames)
                return fail(__LINE__);
            if (rolling || timeline < frame(out))
                gui.stop();
            else
                gui.servicePunch();
            if (transport.isRecording() || frame(transport.getPosition().inSeconds()) != frame(cursor))
                return fail(__LINE__);
            if (timeline < frame(out))
                return first.getClips().size() == before || fail(__LINE__);

            auto* wave = dynamic_cast<te::WaveAudioClip*>(first.getClips().getLast());
            if (!wave || first.getClips().size() != before + 1)
                return fail(__LINE__);
            if (slipSeconds(*wave) != 0)
                return fail(__LINE__);
            const auto actualLeft = frame(wave->getPosition().getStart().inSeconds());
            const auto actualRight = frame(wave->getPosition().getEnd().inSeconds());
            const auto actualOffset = frame(sourceStart(*wave));
            if (actualLeft != left || actualRight != right || actualOffset != left - fileStart)
            {
                std::fprintf(stderr, "Punch frames [%lld, %lld) offset %lld, expected [%lld, %lld) offset %lld\n",
                             actualLeft, actualRight, actualOffset, left, right, left - fileStart);
                return fail(__LINE__);
            }
            std::unique_ptr<ju::AudioFormatReader> reader(gui.arrangement.formats.createReaderFor(wave->getOriginalFile()));
            if (!reader || reader->lengthInSamples != fileEnd - fileStart || reader->sampleRate != rate)
                return fail(__LINE__);
            ju::AudioBuffer<float> samples(1, static_cast<int>(reader->lengthInSamples));
            if (!reader->read(&samples, 0, samples.getNumSamples(), 0, true, false))
                return fail(__LINE__);
            for (int n = 0; n < samples.getNumSamples(); ++n)
                if (std::abs(samples.getSample(0, n) - signal(fileStart + shift + n)) > 0.0001f)
                {
                    std::fprintf(stderr, "Punch discontinuity at file frame %d, expected input frame %lld\n",
                                 n, fileStart + shift + n);
                    return fail(__LINE__);
                }

            const auto fixed = wave->getPosition().time;
            gui.slipAudio(*wave, -0.5);
            if (frame(sourceStart(*wave)) != 0 || wave->getPosition().time != fixed)
                return fail(__LINE__);
            gui.slipAudio(*wave, 0.5);
            if (frame(sourceStart(*wave)) != fileEnd - fileStart - (right - left) || wave->getPosition().time != fixed)
                return fail(__LINE__);
            gui.slipAudio(*wave, 0);
            if (checkEdits)
            {
                gui.actionSelection.requestedArea = EditingArea::timeline;
                gui.actionSelection.selectClip(wave->itemID, false);
                gui.updateControls();
                if (!gui.keepTake.isEnabled() || gui.deleteTake.isEnabled() || gui.familyWritable(*wave))
                    return fail(__LINE__);
                gui.keepTake.onClick();
                const auto margin = te::TimeDuration::fromSeconds(0.5);
                if (left - fileStart != frame(0.5) || fileEnd - right != frame(0.5)
                    || !gui.applyClipChanges(gui.resizeClip(*wave, true, -margin), "Recover lead")
                    || !gui.applyClipChanges(gui.resizeClip(*wave, false, margin), "Recover tail"))
                    return fail(__LINE__);
                auto& undo = routeEdit->getUndoManager();
                undo.beginNewTransaction();
                if (!undo.undo() || frame(wave->getPosition().getEnd().inSeconds()) != right
                    || !undo.redo() || frame(wave->getPosition().getEnd().inSeconds()) != fileEnd
                    || !undo.undo() || !undo.undo() || wave->getPosition().time != fixed
                    || !undo.undo() || !gui.save())
                    return fail(__LINE__);
                auto reopened = te::loadEditFromFile(engine, path);
                auto* saved = reopened ? dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*reopened, wave->itemID)) : nullptr;
                if (!saved || saved->state["simpleDawTakeGroup"].toString().isEmpty()
                    || saved->state["simpleDawTakeGroup"] != wave->state["simpleDawTakeGroup"]
                    || saved->state["simpleDawTakeAlternative"] != wave->state["simpleDawTakeAlternative"]
                    || frame(sourceStart(*saved)) != frame(0.5) || slipSeconds(*saved) != 0
                    || frame(saved->getSourceLength().inSeconds()) != fileEnd - fileStart)
                    return fail(__LINE__);
            }
            if (checkEdits)
            {
                // Cancel mid-window with two armed destinations and a clip
                // spanning both boundaries. No split or muted remnant may survive.
                // First verify a new session cannot append, then turn the two
                // recordings into ordinary, independent split-test fixtures.
                gui.record();
                if (transport.isRecording())
                    return fail(__LINE__);
                for (auto* clip : { static_cast<te::Clip*>(wave), second.getClips().getLast() })
                {
                    gui.actionSelection.selectClip(clip->itemID, false);
                    gui.updateControls();
                    gui.keepTake.onClick();
                    if (clipLock::takeMember(*clip))
                        return fail(__LINE__);
                }
                const auto original = wave->state.createCopy();
                gui.timeSelection = te::TimeRange { te::TimePosition::fromSeconds(0.86),
                                                   te::TimePosition::fromSeconds(0.96) };
                gui.seek(0.7, false);
                gui.record();
                if (!transport.isRecording() || first.getClips().size() != before + 3)
                    return fail(__LINE__);
                for (int i = 0; i < static_cast<int>(0.21 * rate / frames); ++i)
                    processBlock();
                gui.stop();
                if (transport.isRecording() || first.getClips().size() != before + 1
                    || !wave->state.isEquivalentTo(original) || second.getClips().size() != 1)
                    return fail(__LINE__);

                gui.toggleLoop();
                gui.record();
                if (transport.isRecording() || !transport.looping.get() || !gui.loopEnabled())
                    return fail(__LINE__);
                // Exercise both a wholly enclosed Original and a two-sided split.
                // For [0.81, 4.01], Tracktion's setEnd can yield 0.9100000000000001.
                const bool split = out > 3.0;
                gui.timeSelection = te::TimeRange { te::TimePosition::fromSeconds(split ? 0.91 : 0.75),
                                                   te::TimePosition::fromSeconds(split ? 2.91 : 2.75) };
                gui.seek(0.1, false);
                gui.settings.setValue("countInEnabled", true);
                gui.settings.setValue("countInBars", 1);
                gui.record();
                for (int pass = 1; pass <= 2; ++pass)
                {
                    if (!transport.isRecording())
                        return routeFailure(__LINE__, "repeat inactive");
                    if (!gui.countInPending())
                        return routeFailure(__LINE__, "repeat count-in missing");
                    if (transport.looping.get())
                        return routeFailure(__LINE__, "repeat loop enabled");
                    if (gui.editCursor.inSeconds() != 0.1)
                        return routeFailure(__LINE__, "repeat cursor");
                    if (wave->isMuted() == split)
                        return routeFailure(__LINE__, "repeat mute");
                    if (gui.transportPhase() != TransportPhase::punch)
                        return routeFailure(__LINE__, "repeat phase");
                    if (gui.mixerLive())
                        return routeFailure(__LINE__, "repeat mixer live");
                    if (gui.canEditMetadata())
                        return routeFailure(__LINE__, "repeat metadata");
                    if (gui.canNavigateTimeline())
                        return routeFailure(__LINE__, "repeat navigation");
                    if (gui.editingStopped())
                        return routeFailure(__LINE__, "repeat editing stopped");
                    if (gui.canEditClips())
                        return routeFailure(__LINE__, "repeat clip edit");
                    if (gui.canSelectTake())
                        return routeFailure(__LINE__, "repeat take selection");
                    auto changed = gui.punchDestinations;
                    ++changed.at(first.itemID).inputs;
                    if (gui.prepareNextPass(changed, gui.punchWindow)
                        || gui.prepareNextPass(gui.punchDestinations, fixed))
                        return fail(__LINE__);
                    for (int i = 0; i < static_cast<int>(6 * rate / frames); ++i)
                        processBlock();
                    gui.serviceCountIn();
                    gui.servicePunch();
                    if (gui.completedPasses != pass || !gui.countInPending())
                        return fail(__LINE__);
                    for (const auto& entry : gui.punchDestinations)
                    {
                        const auto& destination = entry.second;
                        if (destination.members.size() != static_cast<size_t>(pass + 1)
                            || destination.latest.size() != 1)
                            return fail(__LINE__);
                        auto* latest = te::findClipForID(*routeEdit, *destination.latest.begin());
                        if (!latest || !latest->isMuted()
                            || latest->state["simpleDawTakeGroup"].toString() != destination.group
                            || static_cast<int>(latest->state["simpleDawTakeNumber"]) != pass)
                            return fail(__LINE__);
                    }
                }
                gui.stop(); // Cancel the third count-in.
                if (transport.isRecording() || !transport.looping.get() || !gui.punchDestinations.empty())
                    return fail(__LINE__);
                const auto validGroup = [split](te::AudioTrack& track) {
                    int members = 0, outside = 0;
                    std::set<int> numbers;
                    std::set<ju::String> groups, alternatives;
                    for (auto* clip : track.getClips())
                    {
                        if (!clip->state.hasProperty("simpleDawTakeGroup"))
                        {
                            if (clip->isMuted())
                                return false;
                            ++outside;
                            continue;
                        }
                        ++members;
                        const int number = clip->state["simpleDawTakeNumber"];
                        if (clip->isMuted() != (number != 2))
                            return false;
                        numbers.insert(number);
                        groups.insert(clip->state["simpleDawTakeGroup"].toString());
                        alternatives.insert(clip->state["simpleDawTakeAlternative"].toString());
                    }
                    return members == 3 && outside == (split ? 2 : 0)
                        && groups.size() == 1 && groups.begin()->isNotEmpty()
                        && alternatives.size() == 3 && alternatives.begin()->isNotEmpty()
                        && numbers == std::set<int>{ 0, 1, 2 };
                };
                auto& history = routeEdit->getUndoManager();
                const auto originalID = wave->itemID;
                // Exercise the Inspector against real split and unsplit punch results.
                for (auto* clip : first.getClips())
                    if (takeNumber(*clip) == 2)
                        gui.actionSelection.selectClip(clip->itemID, false);
                gui.updateControls();
                const auto activeIs = [&](int number, size_t count) {
                    auto* selected = gui.selectedClip();
                    const auto takes = alternativesFor(selected);
                    if (!selected || takeNumber(*selected) != number || takes.size() != count
                        || gui.activeTake.getSelectedId() != number + 1)
                        return false;
                    for (const auto& [key, clips] : takes)
                        for (auto* clip : clips)
                            if (visibleTake(*clip) != (key == number) || clip->isMuted() != (key != number))
                                return false;
                    return true;
                };
                if (!activeIs(2, 3) || gui.takeCount.getText() != "Recorded takes: 2")
                    return fail(__LINE__);
                gui.activeTake.setSelectedId(2, ju::sendNotificationSync);
                if (!activeIs(1, 3))
                    return fail(__LINE__);
                gui.deleteTake.onClick();
                if (!activeIs(0, 2) || gui.activeTake.getItemId(1) != 3)
                    return fail(__LINE__);
                gui.deleteTake.onClick();
                if (!activeIs(2, 1))
                    return fail(__LINE__);
                gui.useHistory(false);
                if (!activeIs(0, 2))
                    return fail(__LINE__);
                gui.useHistory(true);
                if (!activeIs(2, 1))
                    return fail(__LINE__);
                gui.useHistory(false);
                if (!activeIs(0, 2))
                    return fail(__LINE__);
                if (split && (!gui.testTakeEdits(first, path) || !activeIs(0, 2)))
                    return fail(__LINE__);
                const auto retained = gui.selectedClip()->itemID;
                gui.keepTake.onClick();
                if (!gui.selectedClip() || gui.selectedClip()->itemID != retained
                    || !gui.familyWritable(*gui.selectedClip()) || first.getClips().size() != (split ? 3 : 1))
                    return fail(__LINE__);
                gui.useHistory(false);
                if (!activeIs(0, 2))
                    return fail(__LINE__);
                gui.useHistory(false);
                gui.useHistory(false);
                if (!activeIs(2, 3) || !validGroup(first) || !validGroup(second) || !history.undo())
                    return fail(__LINE__);
                wave = dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*routeEdit, originalID));
                if (!wave || !wave->state.isEquivalentTo(original) || second.getClips().size() != 1
                    || !history.redo() || !validGroup(first) || !validGroup(second) || !history.undo())
                    return fail(__LINE__);
                gui.toggleLoop();
                gui.settings.setValue("countInEnabled", false);
            }
            if (second.getClips().size() != 1)
                return fail(__LINE__);
            wave->removeFromParent();
            second.getClips().getLast()->removeFromParent();
            return true;
        };
        if (!punchCase(0.1, 0.81, 1.01, 3.0, 350, false, true)
            || !punchCase(0.1, 0.81, 4.01, 6.0, 350, false, true)
            || !punchCase(0.1, 0.91, 1.41, 2.2, -30, true, false)
            || !punchCase(0.0, 0.15, 0.21, 1.0, -30, false, false)
            || !punchCase(0.7, 0.81, 1.51, 2.0, 10, false, false)
            || !punchCase(0.81, 0.81, 1.51, 0.3, 10, false, false)
            || !punchCase(0.4, 0.81, 1.51, 0.25, 0, false, false)
            || !punchCase(1.9, 0.81, 1.51, 0.4, 0, false, false))
            return false;

        routeEdit->recordingPunchInOut = false;
        gui.timeSelection.reset();
        // Confirm that the normal Loop recorder stays active across a wrap.
        transport.setLoopRange({ te::TimePosition::fromSeconds(0.2), te::TimePosition::fromSeconds(2.3) });
        transport.looping = true;
        gui.record();
        const auto* loopContext = transport.getCurrentPlaybackContext();
        if (!loopContext)
            return routeFailure(__LINE__, "loop context missing");
        if (!transport.isRecording())
            return routeFailure(__LINE__, "loop recording inactive");
        for (int n = 0; n < static_cast<int>(2.4 * rate / frames); ++n)
            processBlock();
        const bool loopRecorded = (transport.isRecording() || routeFailure(__LINE__, "loop recording stopped"))
            && (loopContext->getPosition().inSeconds() < 0.6 || routeFailure(__LINE__, "loop did not wrap"))
            && (loopContext->getUnloopedPosition().inSeconds() > 2.4 || routeFailure(__LINE__, "loop clock did not advance"));
        transport.stop(true, false);
        transport.looping = false;
        if (!loopRecorded)
            return false;

        gui.addTrack(true);
        auto* midiTrack = gui.actionTrack();
        const auto inputsForMidi = routeEdit->getAllInputDevices();
        const auto midiRoute = std::find_if(inputsForMidi.begin(), inputsForMidi.end(), [](auto* instance) {
            const auto* device = dynamic_cast<const te::MidiInputDevice*>(&instance->getInputDevice());
            return device && te::HostedAudioDeviceInterface::isHostedMidiInputDevice(*device);
        });
        if (!midiTrack)
            return routeFailure(__LINE__, "MIDI track missing");
        if (midiRoute == inputsForMidi.end())
            return routeFailure(__LINE__, "hosted MIDI input missing");
        if (toggleInput(**midiRoute, *midiTrack).failed())
            return routeFailure(__LINE__, "MIDI input assignment failed");

        const auto sendNote = [&](int pitch, bool on) {
            block.clear();
            midi.clear();
            midi.addEvent(on ? ju::MidiMessage::noteOn(1, pitch, static_cast<ju::uint8>(90))
                             : ju::MidiMessage::noteOff(1, pitch), 0);
            host.processBlock(block, midi);
        };
        gui.seek(0.8, false);
        gui.settings.setValue("countInEnabled", true);
        gui.settings.setValue("countInBars", 1);
        gui.record();
        if (!gui.countInPending())
            return routeFailure(__LINE__, "MIDI count-in missing");
        sendNote(65, true);
        sendNote(65, false);
        const auto* midiContext = transport.getCurrentPlaybackContext();
        for (int n = 0; midiContext && !midiContext->isPlaying() && n < 5000; ++n)
            processBlock();
        if (!midiContext)
            return routeFailure(__LINE__, "MIDI context missing");
        if (!midiContext->isPlaying())
            return routeFailure(__LINE__, "MIDI context stopped");
        gui.serviceCountIn();
        sendNote(60, true);
        gui.setMixerParameter(mixerTarget(*midiTrack), MixerStrip::balance, 25);
        const auto livePan = gui.mixerParameterValue(mixerTarget(*midiTrack), MixerStrip::balance);
        if (!livePan)
            return routeFailure(__LINE__, "MIDI pan unavailable");
        if (std::abs(*livePan - 25) > 0.01)
        {
            std::fprintf(stderr, "MIDI pan=%.9f expected=25 tolerance=0.01\n", *livePan);
            return routeFailure(__LINE__, "MIDI pan mismatch");
        }
        for (int n = 0; n < 8; ++n)
            processBlock();
        sendNote(60, false);
        processBlock();
        gui.serviceCountIn();
        gui.stop();
        const auto* recordedMidi = dynamic_cast<const te::MidiClip*>(midiTrack->getClips().getLast());
        if (!recordedMidi)
            return routeFailure(__LINE__, "recorded MIDI clip missing");
        if (std::abs(recordedMidi->getPosition().time.getStart().inSeconds() - 0.8) > params.blockSize / params.sampleRate)
            return routeFailure(__LINE__, "MIDI clip start");
        const auto& notes = recordedMidi->getSequence().getNotes();
        if (notes.size() != 1)
            return routeFailure(__LINE__, "recorded MIDI note count");
        if (notes[0]->getNoteNumber() != 60)
            return routeFailure(__LINE__, "expected MIDI note 60");

        gui.record();
        if (!gui.countInPending())
            return routeFailure(__LINE__, "MIDI count-in missing");
        gui.stop();
        processBlock();
        if (gui.countInPending())
            return routeFailure(__LINE__, "cancel left count-in pending");
        if (transport.isPlaying())
            return routeFailure(__LINE__, "cancel left playback active");
        if (transport.isRecording())
            return routeFailure(__LINE__, "cancel left recording active");

        // Same transport, different recording ranges. MIDI must still filter
        // both outside notes while audio keeps both handles.
        gui.settings.setValue("countInEnabled", false);
        gui.applyMetronomeSettings();
        gui.timeSelection = te::TimeRange { te::TimePosition::fromSeconds(2.8), te::TimePosition::fromSeconds(3.4) };
        routeEdit->recordingPunchInOut = true;
        gui.seek(2.1, false);
        gui.record();
        const auto* mixed = transport.getCurrentPlaybackContext();
        if (!mixed)
            return routeFailure(__LINE__, "mixed context missing");
        if (!transport.isRecording())
            return routeFailure(__LINE__, "mixed recording inactive");
        const auto advance = [&](double target) {
            for (int n = 0; n < 2000 && mixed->getPosition().inSeconds() < target; ++n)
                processBlock();
        };
        processBlock();
        for (int i = 0; i < 3; ++i)
        {
            advance(2.5 + i * 0.6);
            sendNote(70 + i, true);
            processBlock();
            sendNote(70 + i, false);
        }
        advance(4.2);
        gui.stop();
        auto* audio = dynamic_cast<te::WaveAudioClip*>(first.getClips().getLast());
        auto* punched = dynamic_cast<te::MidiClip*>(midiTrack->getClips().getLast());
        if (!audio)
            return routeFailure(__LINE__, "mixed audio missing");
        if (!punched)
            return routeFailure(__LINE__, "mixed MIDI missing");
        if (std::abs(sourceStart(*audio) - 0.5) > 1.0e-8)
            return routeFailure(__LINE__, "mixed audio source start");
        if (std::abs(audio->getSourceLength().inSeconds() - 1.6) > 1.0e-8)
            return routeFailure(__LINE__, "mixed audio source length");
        const auto& punchedNotes = punched->getSequence().getNotes();
        if (punchedNotes.size() != 1)
            return routeFailure(__LINE__, "punched MIDI note count");
        return punchedNotes[0]->getNoteNumber() == 71 || routeFailure(__LINE__, "expected punched MIDI note 71");
    }

    ju::TextButton& button(std::vector<ju::Component*>& row, const ju::String& label,
                           std::function<void()> action, uint32_t colour = 0xff292929)
    {
        auto& control = *buttons.add(new ju::TextButton(label));
        control.setColour(ju::TextButton::buttonColourId, ju::Colour(colour));
        control.setColour(ju::TextButton::buttonOnColourId, ju::Colour(0xff075ba8));
        control.setColour(ju::TextButton::textColourOffId, ju::Colours::white);
        control.setColour(ju::TextButton::textColourOnId, ju::Colours::white);
        control.onClick = std::move(action);
        addAndMakeVisible(control);
        row.push_back(&control);
        return control;
    }

    void addActionGroup(std::vector<ju::Component*>& row, uint32_t colour,
                        std::initializer_list<std::pair<const char*, UniversalAction>> actions)
    {
        for (const auto& [label, action] : actions)
        {
            auto& control = button(row, ju::String::fromUTF8(label), {}, colour);
            control.setWantsKeyboardFocus(false);
            control.onClick = [this, action] { dispatchAction(action); };
            actionButtons.push_back({ &control, action, ju::Colour(colour) });
        }
    }

    void layoutTransport(ju::Rectangle<int> bounds)
    {
        constexpr int buttonSize = 72;
        auto modes = bounds.removeFromLeft(112);
        for (auto* control : transportOptions)
            control->setBounds(modes.removeFromTop(42).reduced(2));
        bounds.removeFromLeft(4);
        for (auto* control : transportButtons)
            control->setBounds(bounds.removeFromLeft(buttonSize + 4).withSizeKeepingCentre(buttonSize, buttonSize));
        bounds.removeFromLeft(8);

        auto history = bounds.removeFromRight(bounds.getWidth() / 5);
        layoutRow(historyButtons, history.removeFromTop(42));
        historySummary.setBounds(history.reduced(2));
        bounds.removeFromRight(8);
        auto display = bounds.removeFromLeft(bounds.getWidth() * 2 / 5);
        position.setBounds(display.removeFromTop(42).reduced(2));
        layoutRow(metronomeControls, display);
        bounds.removeFromLeft(8);
        bounds.removeFromRight(bounds.getWidth() % 2);
        layoutRow({ &tempo, &signature }, bounds.removeFromTop(42));
        for (size_t index = 0; index < snapButtons.size(); ++index)
        {
            const auto left = bounds.getWidth() * static_cast<int>(index) / static_cast<int>(snapButtons.size());
            const auto right = bounds.getWidth() * static_cast<int>(index + 1) / static_cast<int>(snapButtons.size());
            snapButtons[index].setBounds(bounds.withX(bounds.getX() + left).withWidth(right - left).reduced(2));
        }
    }

    void setTimelineSnap(int id)
    {
        for (size_t index = 0; index < snapButtons.size(); ++index)
            if (timelineSnapOrder[index] == id)
                snapButtons[index].setToggleState(true, ju::dontSendNotification);
    }

    int timelineSnap() const
    {
        for (size_t index = 0; index < snapButtons.size(); ++index)
            if (snapButtons[index].getToggleState())
                return timelineSnapOrder[index];
        return snapBar;
    }

    bool inspectorVisible() const { return panels.mixerOpen ? busInspectorOpen : panels.inspectorOpen; }

    void fitTimeline(bool selected)
    {
        if (!edit)
            return;
        double start = selected ? te::Edit::getMaximumEditEnd().inSeconds() : 0.0;
        double end = 0.0;
        const auto include = [&](te::TimeRange range) {
            start = std::min(start, range.getStart().inSeconds());
            end = std::max(end, range.getEnd().inSeconds());
        };
        if (selected)
        {
            for (auto* clip : selectedClips())
                include(clip->getPosition().time);
            if (end <= start && timeSelection)
                include(*timeSelection);
        }
        else
            for (auto* track : te::getAudioTracks(*edit))
                for (auto* clip : track->getClips())
                    include(clip->getPosition().time);

        const int width = arrangement.getWidth() - timelineLeft();
        if (end <= start || width <= 0)
            return;
        // Long projects may require a wider view than manual zoom normally allows.
        pixelsPerSecond = std::min(1200.0, 0.96 * width / (end - start));
        setViewStart((start + end - visibleSeconds()) / 2.0);
        // Keep an off-screen playhead from immediately undoing the fit.
        holdFit = edit->getTransport().isPlaying();
    }

    void layoutNavigation(ju::Rectangle<int> bounds)
    {
        heightButton->setVisible(!panels.mixerOpen);
        mixerButton->setBounds(bounds.removeFromLeft(headerWidth));
        mixerButton->setButtonText(panels.mixerOpen ? "MIXER" : "ARRANGE");
        inspectorButton->setBounds(bounds.removeFromRight(ju::jmin(panels.inspectorWidth, maxInspector())));
        layoutRow(navigation, bounds.withSizeKeepingCentre(ju::jmin(780, bounds.getWidth()), bounds.getHeight()),
                  { 5, 4, 2, 2, 2, 2, 2, 2, 4, 5 });
    }

    void navigateRows(int direction)
    {
        if (pianoRollHasFocus() && pianoRoll.clip)
            pianoRoll.scrollPitch(direction);
        else if (drumGridHasFocus())
            scrollDrumRows(direction);
        else if (panels.mixerOpen)
            mixerTimeline.scrollPixels(direction * MixerOverview::rowHeight);
        else
            scrollRows(direction);
    }

    void navigateTime(int direction, bool byScreen)
    {
        if (pianoRollHasFocus() && pianoRoll.clip)
            pianoRoll.scrollTime(direction * (byScreen ? pianoRoll.visibleBeats() : pianoRoll.beatsPerBar()));
        else if (drumGridHasFocus())
        {
            if (byScreen)
                return scrollDrumTime(direction);
            auto& tempo = edit->tempoSequence;
            const auto bar = tempo.toBarsAndBeats(te::TimePosition::fromSeconds(drumViewStart)).bars;
            if (bar == 0 && direction < 0)
                return fitDrumViewport(0.0);
            const auto quarters = DrumPattern::quarterAtTime(tempo, barTime(bar + direction))
                                - DrumPattern::quarterAtTime(tempo, barTime(bar));
            fitDrumViewport(DrumPattern::timeAtQuarter(tempo, std::max(0.0, drumLeftQuarter + quarters)).inSeconds());
        }
        else if (byScreen)
            scrollTime(direction * visibleSeconds());
        else
            scrollBar(direction);
    }

    void navigateZoom(double factor)
    {
        if (pianoRollHasFocus())
            return pianoRoll.zoomSelection(factor);
        if (drumGridHasFocus())
            return zoomDrumPattern(factor);
        if (!edit)
            return;

        const auto tracks = visibleTracks();
        int first = tracks.size(), last = -1;
        const auto includeTrack = [&](te::AudioTrack* track) {
            const auto row = tracks.indexOf(track);
            if (row >= 0)
            {
                first = std::min(first, row);
                last = std::max(last, row);
            }
        };
        for (auto id : actionSelection.tracks)
            includeTrack(trackForID(id));

        double start = te::Edit::getMaximumEditEnd().inSeconds(), end = 0.0;
        const auto clips = selectedClips();
        for (auto* clip : clips)
        {
            const auto range = clip->getPosition().time;
            start = std::min(start, range.getStart().inSeconds());
            end = std::max(end, range.getEnd().inSeconds());
            includeTrack(dynamic_cast<te::AudioTrack*>(clip->getTrack()));
        }
        pixelsPerSecond = ju::jlimit(8.0, 1200.0, pixelsPerSecond * factor);
        const auto anchor = clips.empty() ? editCursor.inSeconds() : (start + end) / 2.0;
        setViewStart(anchor - visibleSeconds() / 2.0);

        if (last >= first)
        {
            const auto center = (rowTop(first) + rowTop(last) + rowHeight(last)) / 2;
            const auto targetTop = center - (arrangement.getHeight() - rulerHeight) / 2;
            int row = first;
            while (row > 0 && rowTop(row) > targetTop)
                --row;
            scrollRows(row - firstRow);
        }
        if (edit->getTransport().isPlaying())
            reveal(edit->getTransport().getPosition());
    }

    void combo(ju::ComboBox& control,
               std::initializer_list<const char*> items, const ju::String& title)
    {
        int id = 0;
        for (auto item : items)
            control.addItem(item, ++id);
        control.setTitle(title);
        control.setTooltip(title);
        control.setJustificationType(ju::Justification::centred);
        addAndMakeVisible(control);
    }

    static void layoutRow(const std::vector<ju::Component*>& row, ju::Rectangle<int> bounds,
                          std::initializer_list<int> weights = {},
                          std::initializer_list<size_t> breaks = {})
    {
        constexpr int groupGap = 8;
        const auto width = bounds.getWidth() - static_cast<int>(breaks.size()) * groupGap;
        const auto total = weights.size() == 0 ? static_cast<int>(row.size())
                                              : std::accumulate(weights.begin(), weights.end(), 0);
        int accumulated = 0;
        auto weight = weights.begin();
        auto groupBreak = breaks.begin();
        int offset = bounds.getX();
        for (size_t i = 0; i < row.size(); ++i)
        {
            if (groupBreak != breaks.end() && *groupBreak == i)
            {
                offset += groupGap;
                ++groupBreak;
            }
            const auto left = accumulated * width / total;
            accumulated += weights.size() == 0 ? 1 : *weight++;
            const auto right = accumulated * width / total;
            row[i]->setBounds(ju::Rectangle<int>(offset + left, bounds.getY(),
                                                   right - left, bounds.getHeight()).reduced(2));
        }
    }

    int maxInspector() const { return ju::jlimit(200, 600, getWidth() - 740); }

    void saveLayout()
    {
        panels.save();
        resized();
        updateControls();
    }

#include "MetronomeSettings.inc"
#include "ProjectMedia.inc"
#include "ProjectPreferences.inc"
#include "DrumInspector.inc"
#include "DrumGrid.inc"
#include "Tuner.inc"

    ju::StringArray getMenuBarNames() override { return { "FILE", "EDIT", "INSERT", "SETTINGS", "HELP" }; }

    ju::PopupMenu getMenuForIndex(int index, const ju::String&) override
    {
        ju::PopupMenu menu;
        const auto add = [&](std::initializer_list<Command> list) {
            for (auto id : list) menu.addCommandItem(&commandManager, id);
        };
        switch (index)
        {
            case 0:
                add({ newProject, openProject, saveProject, saveProjectAs, importAudio, importMidiFile, exportAudio, exitApp });
                addRecentProjects(menu);
                break;
            case 1:
                add({ undo, redo });
                for (const auto& slot : actionButtons)
                {
                    const auto action = slot.action;
                    if (action == UniversalAction::cut || action == UniversalAction::duplicate || action == UniversalAction::split)
                        menu.addSeparator();
                    // Follow the toolbar label, including Clone/Unclone. Only
                    // the toolbar offers a warning for incompatible placement.
                    const auto label = slot.button->getButtonText();
                    menu.addItem(label.substring(0, 1) + label.substring(1).toLowerCase(),
                                 canDispatch(action), false, [this, action] { dispatchAction(action); });
                }
                menu.addSeparator();
                menu.addItem("Explode Clip Loops", explodableLoop() != nullptr, false, [this] { explodeClipLoops(); });
                add({ locateFile });
                break;
            case 2:
            {
                add({ audioTrack, midiTrack });
                ju::PopupMenu lengths;
                auto* track = selectedTrack();
                const bool canInsertMidi = canEditClips() && track && placementError(TrackType::midi, *track).isEmpty();
                for (int bars = 1; bars <= 4; ++bars)
                    lengths.addItem(midiLengthMenuBase + bars, ju::String(bars) + (bars == 1 ? " bar" : " bars"),
                                    true, bars == midiInsertBars);
                menu.addSubMenu("MIDI Clip", lengths, canInsertMidi);
                break;
            }
            case 3:
            {
                add({ devices, monitoringReport });
                menu.addItem("Diagnostic Recorder", [this] { showDiagnostics(); });
                addVmiPortMenu(menu, true);
                addVmiPortMenu(menu, false);
                menu.addItem("Audio Clip Fades", [this] { showClipFadeSettings(); });
                menu.addItem("Metronome & Count-in", [this] { showMetronomeSettings(); });
                menu.addItem("Manage Plugins", [this] { openBrowser(pluginBrowser::Mode::management); });
                menu.addItem("SimpleDAW Resource Root", [this] { chooseResourceRoot(); });
                menu.addItem("Refresh Drum Library", [this] { if (ensureResourceDirectories()) refreshDrumLibrary(); });
                auto* master = edit ? drumMaster::find(*edit) : nullptr;
                menu.addItem(enableDrumMasterMenuItem, "Enable Drum Master", master && editingStopped(),
                             master && master->isProcessing(false));
                break;
            }
            case 4: add({ about }); break;
            default: break;
        }
        return menu;
    }

    static constexpr int enableDrumMasterMenuItem = 10001, midiLengthMenuBase = 10010;

    void menuItemSelected(int item, int menu) override
    {
        if (menu == 2 && ju::isPositiveAndBelow(item - midiLengthMenuBase - 1, 4))
        {
            if (insertMidi(item - midiLengthMenuBase))
                updateControls();
            return;
        }
        if (menu != 3 || item != enableDrumMasterMenuItem || !editingStopped())
            return;
        auto* master = drumMaster::find(*edit);
        if (!master)
            return;
        auto* primary = trackAt(selection);
        const bool enable = !master->isProcessing(false);
        if (!enable)
        {
            std::erase_if(actionSelection.tracks, [this](auto id) {
                auto* track = trackForID(id);
                return track && drumMaster::isDrum(*track);
            });
            std::erase_if(actionSelection.clips, [this, master](auto id) {
                auto* clip = te::findClipForID(*edit, id);
                return clip && clip->getTrack() == master;
            });
        }
        edit->getUndoManager().beginNewTransaction(enable ? "Enable Drum Master" : "Disable Drum Master");
        drumMaster::setEnabled(*master, enable);
        selection = visibleTracks().indexOf(primary);
        firstRow = 0;
        edit->restartPlayback();
        updateControls();
    }
    ju::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }

    void getAllCommands(ju::Array<ju::CommandID>& list) override
    {
        for (int id = newProject; id <= cancelRulerGesture; ++id)
            list.add(id);
    }

    void getCommandInfo(ju::CommandID id, ju::ApplicationCommandInfo& info) override
    {
        static const char* names[] = {
            "New", "Open", "Save", "Save As", "Import Audio", "Export", "Exit",
            "Undo", "Redo", "Cut", "Copy", "Paste", "Duplicate", "Delete",
            "Audio Track", "MIDI Track", "MIDI Item", "Audio and MIDI Devices", "About SimpleDAW",
            "Locate File", "Audio Monitoring Report", "Play / Stop", "Record", "Import MIDI", "Cancel ruler gesture"
        };
        if (id < newProject || id > cancelRulerGesture)
        {
            info.setActive(false);
            return;
        }
        const auto name = names[id - newProject];
        info.setInfo(name, name, "SimpleDAW", 0);
        const auto stopped = editingStopped();
        const auto* track = trackAt(selection);
        switch (id)
        {
            case newProject: case openProject: info.setActive(!edit || stopped); break;
            case saveProject: info.setActive(canSaveProject()); break;
            case saveProjectAs: case exportAudio: info.setActive(stopped); break;
            case undo: info.setActive(canUseHistory(false)); break;
            case redo: info.setActive(canUseHistory(true)); break;
            case cut: info.setActive(canDispatch(UniversalAction::cut)); break;
            case duplicate: info.setActive(canDispatch(UniversalAction::duplicate)); break;
            case copy: info.setActive(canDispatch(UniversalAction::copy)); break;
            case paste: info.setActive(canDispatch(UniversalAction::paste)
                || incompatiblePlacement(UniversalAction::paste).isNotEmpty()); break;
            case deleteItem: info.setActive(canDispatch(UniversalAction::remove) || canClearTimeSelection()); break;
            case locateFile:
                info.setActive(stopped && activeEditingArea() == EditingArea::timeline && missingWave(selectedClip())
                    && familyWritable(*selectedClip()));
                break;
            case audioTrack: case midiTrack: info.setActive(canChangeGraph() && canAddTrack()); break;
            case importMidiFile: info.setActive(stopped && track); break;
            case importAudio: info.setActive(stopped && track && !drumMaster::isDrum(*track)); break;
            case midiItem: info.setActive(canEditClips() && track && !drumMaster::isLane(*track)); break;
            case playStop: case startRecording: info.setActive(edit != nullptr); break;
            case cancelRulerGesture:
                info.setActive(draggingRange || pressedRulerHandle != RulerHandle::none || trackDragAnchor.isValid()
                    || effectDragAnchor.isValid());
                info.addDefaultKeypress(ju::KeyPress::escapeKey, {});
                break;
            default: break;
        }
        if (id == saveProject) info.addDefaultKeypress('s', ju::ModifierKeys::ctrlModifier);
        if (id == playStop || id == deleteItem)
        {
            info.flags |= ju::ApplicationCommandInfo::wantsKeyUpDownCallbacks;
            info.addDefaultKeypress(id == playStop ? ju::KeyPress::spaceKey : ju::KeyPress::deleteKey, {});
        }
        if (id == startRecording) info.addDefaultKeypress('r', {});
    }

    bool perform(const InvocationInfo& invocation) override
    {
        if (exportEditor.busy)
            return true;
        if ((invocation.commandID == playStop || invocation.commandID == deleteItem)
            && invocation.invocationMethod == InvocationInfo::fromKeyPress)
        {
            auto* focused = ju::Component::getCurrentlyFocusedComponent();
            if (!invocation.isKeyDown
                || dynamic_cast<ju::TextInputTarget*>(focused ? focused : invocation.originatingComponent))
                return true;
        }

        switch (invocation.commandID)
        {
            case cancelRulerGesture:
                cancelRulerInteraction();
                break;
            case newProject: chooseProject(true); break;
            case openProject: chooseProject(false); break;
            case saveProject: save(); break;
            case saveProjectAs: saveAs(); break;
            case importAudio: importWave(); break;
            case importMidiFile: chooseMidiImport(); break;
            case exportAudio: exportProject(); break;
            case exitApp: ju::JUCEApplication::getInstance()->systemRequestedQuit(); break;
            case undo: useHistory(false); break;
            case redo: useHistory(true); break;
            case cut: dispatchAction(UniversalAction::cut); break;
            case copy: dispatchAction(UniversalAction::copy); break;
            case paste: dispatchAction(UniversalAction::paste); break;
            case duplicate: dispatchAction(UniversalAction::duplicate); break;
            case deleteItem:
                if (canClearTimeSelection())
                    clearTimeSelection();
                else
                    dispatchAction(UniversalAction::remove);
                break;
            case locateFile: locateSelectedFile(); break;
            case audioTrack: addTrack(false); break;
            case midiTrack: addTrack(true); break;
            case midiItem: insertMidi(); break;
            case devices: configureDevices(); break;
            case monitoringReport: showMonitoringReport(); break;
            case about: ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::InfoIcon,
                "About SimpleDAW", ju::String(applicationTitle)
#if JUCE_WINDOWS
                + " Basic Alpha 1"
#endif
                + "\nJUCE and Tracktion Engine"); break;
            case playStop: if (countInPending() || (edit && edit->getTransport().isPlaying())) stop(); else play(); break;
            case startRecording: record(); break;
            default: return false;
        }
        updateControls();
        return true;
    }

    ju::Array<te::AudioTrack*> visibleTracks(std::optional<bool> showDrumLanes = std::nullopt) const
    {
        if (!edit)
            return {};
        auto tracks = audioRouting::arrangementTracks(*edit);
        if (auto* master = drumMaster::find(*edit))
        {
            tracks.removeIf([](auto* track) { return drumMaster::isLane(*track); });
            if (!master->isProcessing(false))
                tracks.removeFirstMatchingValue(master);
            else
            {
                tracks.removeFirstMatchingValue(master);
                tracks.insert(0, master);
                if (showDrumLanes.value_or(!static_cast<bool>(master->state[drumMaster::collapsedProperty])))
                {
                    int index = tracks.indexOf(master) + 1;
                    for (auto* lane : drumMaster::lanes(*master))
                        tracks.insert(index++, lane);
                }
            }
        }
        return tracks;
    }

    ju::Array<te::AudioTrack*> arrangementAndMixerTracks() const
    {
        return panels.mixerOpen && mixerDrumsExpanded ? visibleTracks(true) : visibleTracks();
    }

    int trackCount() const { return visibleTracks().size(); }
    te::AudioTrack* trackAt(int index) const { return visibleTracks()[index]; }
    te::Clip* selectedClip() const
    {
        if (!edit || actionSelection.clips.empty())
            return nullptr;
        auto* first = te::findClipForID(*edit, *actionSelection.clips.begin());
        if (!first || actionSelection.clips.size() == 1)
            return first;
        // A marquee can select several visible fragments of one Original.
        if (!clipLock::takeMember(*first))
            return nullptr;
        for (auto id : actionSelection.clips)
        {
            auto* clip = te::findClipForID(*edit, id);
            if (!clip || clip->state["simpleDawTakeGroup"] != first->state["simpleDawTakeGroup"])
                return nullptr;
        }
        return first;
    }

    static te::WaveAudioClip* missingWave(te::Clip* clip)
    {
        auto* wave = dynamic_cast<te::WaveAudioClip*>(clip);
        return wave && !wave->getOriginalFile().existsAsFile() ? wave : nullptr;
    }

    static void replaceWaveSource(te::WaveAudioClip& clip, const ju::File& file, bool beginTransaction = true)
    {
        auto& undoManager = clip.edit.getUndoManager();
        if (beginTransaction)
            undoManager.beginNewTransaction("Locate missing audio");
        auto& reference = clip.getSourceFileReference();
        const auto previous = reference.source.get();
        const auto path = te::SourceFileReference::findPathFromFile(clip.edit, file, true);
        for (auto take : clip.state.getChildWithName(te::IDs::TAKES))
            if (take.getProperty(te::IDs::source).toString() == previous)
                take.setProperty(te::IDs::source, path, &undoManager);
        reference.setToDirectFileReference(file, true);
        clip.edit.restartPlayback();
    }

    void locateSelectedFile()
    {
        if (!ready())
            return;
        auto* clip = missingWave(selectedClip());
        if (!clip)
            return;
        const auto id = clip->itemID;
        chooseFile("Locate " + clip->getOriginalFile().getFileName(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3",
            ju::FileBrowserComponent::openMode | ju::FileBrowserComponent::canSelectFiles,
            [this, id](const ju::File& file) {
                if (!ready())
                    return;
                auto* wave = missingWave(te::findClipForID(*edit, id));
                if (!wave)
                    return;
                if (!familyWritable(*wave))
                    return;
                const te::AudioFile replacement(engine, file);
                if (!replacement.isValid() || replacement.getLength() <= 0.0)
                    return report("Choose a readable audio file");
                const auto adopted = adoptProjectMedia(file, "Audio");
                if (adopted == ju::File{})
                    return;
                edit->getUndoManager().beginNewTransaction("Locate missing audio");
                for (auto* member : cloneMembers(*wave))
                    if (auto* linkedWave = dynamic_cast<te::WaveAudioClip*>(member))
                    {
                        replaceWaveSource(*linkedWave, adopted, false);
                        arrangement.waves.erase(member->itemID);
                    }
                report("Audio relinked");
                updateControls();
            }, DefaultFolder::audio);
    }

    EditingArea activeEditingArea() const
    {
        return actionSelection.activeArea(
            panels.mixerOpen ? effectsEditor.isVisible() && isBusEffectsEditor()
                             : effectsEditor.isVisible() || pianoRoll.isVisible() || drumEditor.isVisible(),
            inspectorVisible());
    }

    enum class TransportPhase { idle, paused, playback, playbackCountIn, recording, punch };
    bool recordingTransition = false;
    bool recordingTrackOutput = false;
    ju::ValueTree nameTarget, loopTarget;

    TransportPhase transportPhase() const
    {
        if (!edit)
            return TransportPhase::idle;
        const auto& transport = edit->getTransport();
        // Punch owns the shared Undo transaction even between native passes.
        bool capturing = recordingTransition || recordActive() || transport.isRecordingStopping();
        if (const auto* context = transport.getCurrentPlaybackContext())
            capturing |= context->getNumActivelyRecordingDevices() > 0;
#if SIMPLEDAW_ENABLE_SOUNDFONT
        capturing |= pendingSoundFontRecord;
#endif
        if (!punchDestinations.empty() || (capturing && edit->recordingPunchInOut))
            return TransportPhase::punch;
        if (capturing)
            return TransportPhase::recording;
        if (countInPending())
            return TransportPhase::playbackCountIn;
        if (transport.isPlaying())
            return TransportPhase::playback;
        return paused ? TransportPhase::paused : TransportPhase::idle;
    }

    // Project edits must stay outside count-in and every capture phase.
    bool ordinaryTransport() const
    {
        const auto phase = transportPhase();
        return edit && (phase == TransportPhase::idle || phase == TransportPhase::paused
                        || phase == TransportPhase::playback);
    }

    bool canEditMetadata() const { return ordinaryTransport(); }
    bool canNavigateTimeline() const { return ordinaryTransport(); }

    bool canRenameClip(te::Clip& clip) const
    {
        return canEditMetadata() && familyWritable(clip)
            && (editingStopped() || !static_cast<bool>(engine.getPropertyStorage().getProperty(
                te::SettingID::renameClipRenamesSource)));
    }

    bool canCopyPlayingClip(te::Clip& clip) const
    {
        // Tracktion's clipboard flushes clip plugins and effects before copying.
        auto* audio = dynamic_cast<te::AudioClipBase*>(&clip);
        return ordinaryClip(clip) && clip.getAllPlugins().isEmpty() && (!audio || !audio->getClipEffects());
    }

    bool editingStopped() const
    {
        const auto phase = transportPhase();
        return edit && (phase == TransportPhase::idle || phase == TransportPhase::paused);
    }

    bool canEditClips() const { return ordinaryTransport() && !edit->isRendering(); }

    // A clip plugin can force a SummingNode instead of the track combiner
    // that owns emitted-note retirement. Do not transfer pedal state between
    // instruments or discard an upcoming pedal release.
    static bool liveClipSupported(te::Clip& clip)
    {
        auto* track = clip.getTrack();
        if (!track || track->isFrozen(te::Track::anyFreeze) || clip.isLinked() || clip.isGrouped()
            || !clip.getAllPlugins().isEmpty())
            return false;
        if (auto* midi = dynamic_cast<te::MidiClip*>(&clip))
        {
            if (!midi->hasValidSequence() || midi->getMPEMode())
                return false;
            for (auto* event : midi->getSequence().getControllerEvents())
                if (event->getType() == 64 || event->getType() == 66 || event->getType() == 69)
                    return false;
            return true;
        }
        auto* wave = dynamic_cast<te::WaveAudioClip*>(&clip);
        return wave && !wave->getClipEffects() && !wave->isUsingMelodyne() && !wave->getWarpTime()
            && !(wave->canUseProxy() && wave->usesTimeStretchedProxy());
    }

    bool canEditFamily(te::Clip& clip) const
    {
        if (!canEditClips())
            return false;
        const auto members = cloneMembers(clip);
        return !members.empty() && clipLock::writable(members)
            && (editingStopped() || std::all_of(members.begin(), members.end(),
                [](auto* member) { return liveClipSupported(*member); }));
    }

    bool canMuteClip(te::Clip& clip) const
    {
        // Audio mute changes the live level without replacing source media.
        return dynamic_cast<te::AudioClipBase*>(&clip) ? canEditClips() && familyWritable(clip)
                                                       : canEditFamily(clip);
    }

    bool canEditTimeline() const
    {
        return canEditClips() && activeEditingArea() == EditingArea::timeline;
    }

    // Tracktion rebuilds the playing graph asynchronously. Keep preparation,
    // recording and resource publication outside these structural commands.
    bool canChangeGraph() const
    {
        if (!canEditClips() || (!editingStopped() && (parameterGesture || effectsEditor.activeDrag)))
            return false;
#if SIMPLEDAW_ENABLE_SOUNDFONT
        if (pendingSoundFontPlay)
            return false;
#endif
        return true;
    }

    static bool livePluginState(const ju::ValueTree& state)
    {
        if (state.hasType(te::IDs::PLUGIN))
        {
            const auto type = state[te::IDs::type].toString();
            if (type == te::ExternalPlugin::xmlTypeName || type == te::FourOscPlugin::xmlTypeName
                || te::EditItemID::fromProperty(state, te::IDs::masterPluginID).isValid())
                return false;
        }
        for (auto child : state)
            if (!livePluginState(child))
                return false;
        return true;
    }

    static bool hasUnsupportedAutomation(te::Plugin& plugin)
    {
        auto* volume = dynamic_cast<te::VolumeAndPanPlugin*>(&plugin);
        auto* send = dynamic_cast<te::AuxSendPlugin*>(&plugin);
        for (auto* parameter : plugin.getAutomatableParameters())
            if (parameter->hasAutomationPoints()
                && !(volume && (parameter == volume->volParam.get() || parameter == volume->panParam.get()))
                && !(send && parameter == send->gain.get()))
                return true;
        return false;
    }

    bool canChangePlugins(const te::PluginList* list) const
    {
        if (!list || !canChangeGraph())
            return false;
        if (!editingStopped())
            for (auto* plugin : *list)
                if (!livePluginState(plugin->state) || hasUnsupportedAutomation(*plugin))
                    return false;
        return true;
    }

    bool canSaveProject() const
    {
        if (editingStopped())
            return true;
        if (!canChangeGraph() || projectFile == ju::File{})
            return false;
#if SIMPLEDAW_ENABLE_SOUNDFONT
        if (soundFontLoadsPending())
            return false;
#endif
        if (edit->getParameterControlMappings().getNumControllerIDs() != 0
            || edit->state.getChildWithName(te::IDs::CONTROLLERMAPPINGS).isValid())
            return false;
        for (auto* track : te::getAudioTracks(*edit))
            for (auto* clip : track->getClips())
                if (auto* wave = dynamic_cast<te::AudioClipBase*>(clip); wave && wave->getClipEffects())
                    return false;
        for (auto* plugin : te::getAllPlugins(*edit, true))
        {
            if (dynamic_cast<te::ExternalPlugin*>(plugin) || dynamic_cast<te::FourOscPlugin*>(plugin))
                return false;
            if (hasUnsupportedAutomation(*plugin))
                return false;
        }
        return true;
    }

    // Playback writes effective values into attached properties. Normalise only
    // the detached tree, never bypass a live envelope or suspend the callback.
    ju::ValueTree explicitSnapshot(const ju::ValueTree& root) const
    {
        auto copy = root.createCopy();
        const auto visit = [&](auto&& self, const ju::ValueTree& live, ju::ValueTree saved) -> void {
            // TrackOutput persists positional numbers, even though the live
            // destination follows the track ID across insertions and moves.
            if (live.hasType(te::IDs::TRACK))
                if (auto* track = te::findAudioTrackForID(*edit, te::EditItemID::fromID(live)))
                    if (auto* destination = track->getOutput().getDestinationTrack())
                        saved.getChildWithName(te::IDs::OUTPUTDEVICES).getChildWithName(te::IDs::DEVICE)
                            .setProperty(te::IDs::name, "track " + ju::String(destination->getAudioTrackNumber()), nullptr);
            if (live.hasType(te::IDs::PLUGIN) && (live.hasProperty(te::IDs::parameters)
                || live.getChildWithName(te::IDs::AUTOMATIONCURVE).isValid()))
            {
                const auto plugin = te::findPluginForState(*edit, live);
                const auto store = [&](te::AutomatableParameter& parameter, const ju::Identifier& property) {
                    // Discard the engine's stale explicit-value cache when
                    // materialising the explicit properties themselves.
                    saved.removeProperty(te::IDs::parameters, nullptr);
                    if (!parameter.hasAutomationPoints() && !live.hasProperty(te::IDs::parameters))
                        return;
                    saved.setProperty(property, parameter.getCurrentExplicitValue(), nullptr);
                    const int index = live.indexOf(parameter.getCurve().state);
                    if (index >= 0)
                        saved.getChild(index).setProperty(te::IDs::bypass, true, nullptr);
                };
                if (auto* volume = dynamic_cast<te::VolumeAndPanPlugin*>(plugin.get()))
                {
                    store(*volume->volParam, te::IDs::volume);
                    store(*volume->panParam, te::IDs::pan);
                }
                else if (auto* send = dynamic_cast<te::AuxSendPlugin*>(plugin.get()))
                    store(*send->gain, te::IDs::auxSendSliderPos);
            }
            for (int i = 0; i < live.getNumChildren(); ++i)
                self(self, live.getChild(i), saved.getChild(i));
        };
        visit(visit, root, copy);
        return copy;
    }

    bool canUseHistory(bool redoAction) const
    {
        if (!edit)
            return false;
        auto& history = edit->getUndoManager();
        if (editingStopped())
            return redoAction ? history.canRedo() : history.canUndo();
        if (!canChangeGraph())
            return false;

        // Classify every action on the actual Undo/Redo side. Never infer safety
        // from a name, or replay a transaction to discover its contents.
        enum class Kind { unknown, marker, track, automation };
        Kind transaction = Kind::unknown;
        // Build only for automation and only once per inspection. Adjacent
        // point actions normally refer to the same curve, including detached
        // curves on Redo. Keep the last match at the front.
        using Owner = std::pair<ju::ValueTree, ju::ValueTree>;
        std::optional<std::vector<Owner>> owners;
        const auto ownedByMixer = [&](const ju::ValueTree& curve, const ju::ValueTree& parent) {
            if (!owners)
            {
                owners.emplace();
                for (auto* plugin : te::getAllPlugins(*edit, true))
                {
                    if (auto* volume = dynamic_cast<te::VolumeAndPanPlugin*>(plugin))
                    {
                        owners->emplace_back(volume->volParam->getCurve().state, plugin->state);
                        owners->emplace_back(volume->panParam->getCurve().state, plugin->state);
                    }
                    else if (auto* send = dynamic_cast<te::AuxSendPlugin*>(plugin))
                        owners->emplace_back(send->gain->getCurve().state, plugin->state);
                }
            }
            const auto found = std::find_if(owners->begin(), owners->end(), [&](const Owner& owner) {
                return owner.first == curve && (!parent.isValid() || owner.second == parent);
            });
            if (found == owners->end())
                return false;
            if (found != owners->begin())
                std::iter_swap(owners->begin(), found);
            return true;
        };
        return history.transactionMatches(redoAction, [&](const ju::UndoableAction& action) {
            ju::Identifier key;
            ju::ValueTree child;
            const auto target = ju::ValueTree::describeAction(action, key, child);
            Kind kind = Kind::unknown;
            if ((target == edit->state && child.hasType(songMarkersType))
                || (target.hasType(songMarkersType) && child.hasType(songMarkerType))
                || (target.hasType(songMarkerType) && target.getParent() == songMarkers()
                    && (key == ju::Identifier("position") || key == ju::Identifier("designation") || key == ju::Identifier("colour"))))
                kind = Kind::marker;
            else if (target.hasType(te::IDs::TRACK) && target.isAChildOf(edit->state)
                     && (key == te::IDs::name || key == te::IDs::mute || key == te::IDs::solo || key == ju::Identifier("colour")))
                kind = Kind::track;
            else if ((target.hasType(te::IDs::POINT) && (key == te::IDs::t || key == te::IDs::v || key == te::IDs::c))
                     || (target.hasType(te::IDs::AUTOMATIONCURVE) && child.hasType(te::IDs::POINT))
                     || (target.hasType(te::IDs::PLUGIN) && child.hasType(te::IDs::AUTOMATIONCURVE)))
            {
                const auto curve = child.hasType(te::IDs::AUTOMATIONCURVE) ? child
                    : target.hasType(te::IDs::POINT) ? target.getParent() : target;
                if (ownedByMixer(curve, child == curve ? target : ju::ValueTree{}))
                    kind = Kind::automation;
            }
            if (kind == Kind::unknown || (transaction != Kind::unknown && kind != transaction))
                return false;
            transaction = kind;
            return true;
        });
    }

    static ju::String historyDescription(const ju::String& description)
    {
        return description.isEmpty() ? "Edit project" : description;
    }

    void showCommandHistory()
    {
        ju::PopupMenu menu;
        struct HistoryRow final : ju::PopupMenu::CustomComponent
        {
            HistoryRow(ju::String description, bool undone)
                : CustomComponent(false), text(std::move(description)), faded(undone) {}
            void getIdealSize(int& width, int& height) override { width = 250; height = 24; }
            void paint(ju::Graphics& g) override
            {
                g.setColour(ju::Colours::white.withAlpha(faded ? 0.45f : 0.92f));
                g.drawText(text, getLocalBounds().reduced(8, 0), ju::Justification::centredLeft, true);
            }
            ju::String text;
            bool faded;
        };

        if (edit)
        {
            auto& undo = edit->getUndoManager();
            const auto redo = undo.getRedoDescriptions();
            for (int i = redo.size(); --i >= 0;)
                menu.addCustomItem(i + 1, std::make_unique<HistoryRow>(historyDescription(redo[i]), true));

            const auto applied = undo.getUndoDescriptions();
            if (applied.isEmpty())
                menu.addSectionHeader("Current position: project opened");
            constexpr int visibleUndoCommands = 20;
            for (int i = 0; i < std::min(visibleUndoCommands, applied.size()); ++i)
            {
                const auto description = historyDescription(applied[i]);
                if (i == 0)
                    menu.addSectionHeader("Current: " + description);
                else
                    menu.addCustomItem(redo.size() + i, std::make_unique<HistoryRow>(description, false));
            }
        }
        else
            menu.addSectionHeader("No project open");
        menu.showMenuAsync(ju::PopupMenu::Options().withTargetComponent(&historySummary));
    }

    // Optional message-thread timings. Excludes later graph work and deferred destruction.
    struct EffectTiming
    {
        EffectTiming(DiagnosticRecorder& recorder, DiagnosticRecorder::Category group, const char* operation, double minimum = 0)
            : diagnostics(recorder), category(group), label(operation), minimumMs(minimum)
        {
            static const bool enabled = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_EFFECT_TIMING", {}) == "1";
            terminal = enabled && (group != DiagnosticRecorder::selection || depth > 0);
            if (terminal || diagnostics.enabled(category))
            {
                if (category == DiagnosticRecorder::effects)
                    ++depth;
                start = ju::Time::getMillisecondCounterHiRes();
            }
        }

        // Keep standalone refreshes in selection diagnostics. Include nested
        // refreshes in effects-only recordings without duplicating events.
        EffectTiming(DiagnosticRecorder& recorder, const char* operation, bool periodic)
            : EffectTiming(recorder, depth && !recorder.enabled(DiagnosticRecorder::selection)
                               ? DiagnosticRecorder::effects : DiagnosticRecorder::selection,
                           operation, periodic ? 10 : 0) {}

        ~EffectTiming() { finish(); }

        void finish()
        {
            if (!start)
                return;
            if (category == DiagnosticRecorder::effects)
                --depth;
            const auto duration = ju::Time::getMillisecondCounterHiRes() - *start;
            if (terminal)
                std::fprintf(stderr, "SimpleDAW %s: %.3f ms\n", label, duration);
            if (duration >= minimumMs && diagnostics.enabled(category))
                diagnostics.event(category, ju::String(label) + detail, duration);
            start.reset();
        }

        inline static thread_local int depth = 0;
        DiagnosticRecorder& diagnostics;
        DiagnosticRecorder::Category category;
        const char* label;
        double minimumMs;
        bool terminal = false;
        mutable ju::String detail;
        std::optional<double> start;
    };

    bool replayHistory(bool redo)
    {
        // Observe just the native transaction. Parameter synchronisation below must
        // neither extend the transaction nor be mistaken for another structural edit.
        struct Changes final : ju::ValueTree::Listener
        {
            void valueTreePropertyChanged(ju::ValueTree& tree, const ju::Identifier& property) override
            {
                if (tree.hasType(te::IDs::PLUGIN))
                {
                    changes.emplace_back(tree, property);
                    return;
                }
                if (property == te::IDs::lastSignificantChange || tree.hasType(te::IDs::AUTOMATIONCURVE)
                    || tree.hasType(te::IDs::POINT))
                    return;
                if (tree.hasType(te::IDs::TRACK))
                {
                    if (property == te::IDs::mute || property == te::IDs::solo || property == te::IDs::soloIsolate)
                        return;
#if SIMPLEDAW_ENABLE_SOUNDFONT
                    if (property.toString().startsWith("simpleDawSoundFont"))
                        fonts.insert(te::EditItemID::fromID(tree));
#endif
                }
                // The Edit watcher owns clip timing and MIDI changes.
                if (te::Clip::isClipState(tree) && (property == te::IDs::start || property == te::IDs::length
                                                   || property == te::IDs::offset))
                    return;
                if (tree.hasType(te::IDs::NOTE) || tree.hasType(te::IDs::CONTROL) || tree.hasType(te::IDs::SYSEX))
                    return;
                needsRestart = true;
            }

            void childChanged(const ju::ValueTree& child)
            {
                if (child.hasType(te::IDs::PLUGIN) || child.hasType(te::IDs::TRACK))
                    nativeRestart = true;
                else if (!te::Clip::isClipState(child) && !child.hasType(te::IDs::NOTE)
                         && !child.hasType(te::IDs::CONTROL) && !child.hasType(te::IDs::SYSEX)
                         && !child.hasType(te::IDs::AUTOMATIONCURVE) && !child.hasType(te::IDs::POINT))
                    needsRestart = true;
            }

            void valueTreeChildAdded(ju::ValueTree&, ju::ValueTree& child) override { childChanged(child); }
            void valueTreeChildRemoved(ju::ValueTree&, ju::ValueTree& child, int) override
            {
#if SIMPLEDAW_ENABLE_SOUNDFONT
                if (child.hasType(te::IDs::TRACK) && child.hasProperty("simpleDawSoundFontFile"))
                    fonts.insert(te::EditItemID::fromID(child));
#endif
                childChanged(child);
            }
            void valueTreeChildOrderChanged(ju::ValueTree& parent, int, int) override
            {
                if (!parent.hasType(te::IDs::AUTOMATIONCURVE))
                    needsRestart = true;
            }

            bool nativeRestart = false, needsRestart = false;
            std::vector<std::pair<ju::ValueTree, ju::Identifier>> changes;
#if SIMPLEDAW_ENABLE_SOUNDFONT
            ItemSelection fonts;
#endif
        } observed;

        auto& project = *edit;
        {
            project.state.addListener(&observed);
            const ju::ScopeGuard detach { [&] { project.state.removeListener(&observed); } };
            auto& history = project.getUndoManager();
            if (!(redo ? history.redo() : history.undo()))
                return false;
        }

        // Attached properties alone do not restore explicit parameter values.
        te::Plugin::Ptr plugin;
        for (auto& [state, property] : observed.changes)
        {
            if (!plugin || plugin->state != state)
                plugin = te::findPluginForState(project, state);
            const auto* definitions = plugin ? EffectsEditor::parameterDefinitions(*plugin) : nullptr;
            ju::String parameterID;
            if (definitions)
                for (const auto& definition : *definitions)
                    if (definition.property == property)
                        parameterID = definition.id;
            if (dynamic_cast<te::EqualiserPlugin*>(plugin.get()))
            {
                const std::array properties { te::IDs::loGain, te::IDs::midGain1, te::IDs::hiGain };
                for (size_t index = 0; index < properties.size(); ++index)
                    if (properties[index] == property)
                        parameterID = eqGainIDs[index];
            }
            if (dynamic_cast<te::VolumeAndPanPlugin*>(plugin.get()))
            {
                // The Master plugin uses distinct parameter IDs for the same state properties.
                const bool isMaster = plugin.get() == project.getMasterVolumePlugin().get();
                if (property == te::IDs::volume)
                    parameterID = isMaster ? "master volume" : "volume";
                else if (property == te::IDs::pan)
                    parameterID = isMaster ? "master pan" : "pan";
            }
            if (property == te::IDs::auxSendSliderPos && dynamic_cast<te::AuxSendPlugin*>(plugin.get()))
                parameterID = "send level";
            if (parameterID.isEmpty())
            {
                // Tracktion handles bypass. Keep the fallback for opaque plugin state,
                // routing and resource changes such as a cabinet impulse replacement.
                if (property != te::IDs::enabled)
                    observed.needsRestart = true;
                continue;
            }
            if (auto parameter = plugin->getAutomatableParameterByID(parameterID))
            {
                // Undo of a first edit removes the property. Temporarily materialize the native
                // default so refreshing the parameter cannot create an undo step and discard Redo.
                const auto defaultValue = state.hasProperty(property) ? std::nullopt : parameter->getDefaultValue();
                if (defaultValue)
                    state.setProperty(property, *defaultValue, nullptr);
                // With a playback context Tracktion's explicit setter also
                // writes a sole point through Undo. Make that write a no-op
                // during history replay so the restored point and Redo survive.
                auto& curve = parameter->getCurve();
                const bool mixer = dynamic_cast<te::VolumeAndPanPlugin*>(plugin.get())
                                || dynamic_cast<te::AuxSendPlugin*>(plugin.get());
                if (mixer && curve.getNumPoints() == 1)
                {
                    auto point = curve.state.getChild(0);
                    const auto restored = point.getProperty(te::IDs::v);
                    point.setProperty(te::IDs::v, static_cast<float>(state[property]), nullptr);
                    parameter->updateFromAttachedValue();
                    point.setProperty(te::IDs::v, restored, nullptr);
                }
                else
                    parameter->updateFromAttachedValue();
                if (defaultValue)
                    state.removeProperty(property, nullptr);
            }
        }
#if SIMPLEDAW_ENABLE_SOUNDFONT
        for (auto id : observed.fonts)
            if (auto* track = trackForID(id))
                track->soundFontDisplay->controlsChanged.store(false, std::memory_order_release);
        const auto affected = [&](te::EditItemID id) {
            return observed.fonts.contains(id) || !trackForID(id);
        };
        if ((soundFontPanel && affected(soundFontPanelTrack)) || (pendingFontEditor && affected(pendingFontEditor->id)))
            closeSoundFontEditor();
#endif
        if (observed.needsRestart && !observed.nativeRestart && !project.getTransport().isPlaying())
            requestGraphRestart(project);
        return true;
    }

    void useHistory(bool redoAction)
    {
        if (!canUseHistory(redoAction))
            return;
        WorkMonitor::Operation operation(monitor, redoAction ? "Restoring redo" : "Restoring undo");
        const EffectTiming timing(diagnostics, DiagnosticRecorder::effects, redoAction ? "Redo" : "Undo");
        automationEditor.resetSelection();
        const bool liveAutomation = transportPhase() == TransportPhase::playback;
        const auto* primary = liveAutomation ? nullptr : trackAt(selection);
        const auto primaryID = primary ? primary->itemID : te::EditItemID{};
        const auto drumNotes = liveAutomation ? std::vector<ju::ValueTree>{} : selectedDrumNoteIDs();
        const auto* previous = liveAutomation ? nullptr : selectedClip();
        const auto group = previous ? previous->state["simpleDawTakeGroup"].toString() : ju::String{};
        // A paused effective property can equal the Undo target, suppressing
        // the property change used by replayHistory to refresh explicit values.
        if (paused && !liveAutomation)
            mixerAutomation::followTransport(*edit, false, {});
        const bool applied = [&] {
            const EffectTiming replay(diagnostics, DiagnosticRecorder::effects, "History transaction and parameter restore");
            return replayHistory(redoAction);
        }();
        if (applied || paused)
            mixerAutomation::followTransport(*edit, liveAutomation || paused, edit->getTransport().getPosition(), applied);
        if (applied && !liveAutomation)
        {
            if (group.isNotEmpty() && (!selectedClip() || !visibleTake(*selectedClip())))
                for (auto* track : te::getAudioTracks(*edit))
                    for (auto* clip : track->getClips())
                        if (clip->state["simpleDawTakeGroup"].toString() == group && visibleTake(*clip))
                        {
                            actionSelection.selectClip(clip->itemID, false);
                            break;
                        }
            restoreDrumNoteSelection(drumNotes);
            selection = visibleTracks().indexOf(trackForID(primaryID));
        }
        updateControls();
    }

    te::AudioTrack* trackForID(te::EditItemID id) const
    {
        auto* track = edit && id.isValid() ? te::findAudioTrackForID(*edit, id) : nullptr;
        return track && !audioRouting::isReturn(*track) ? track : nullptr;
    }

    te::TimePosition pasteStart() const
    {
        return te::TimePosition::fromSeconds(snapSeconds(editCursor.inSeconds()));
    }

    static bool ordinaryClip(te::Clip& clip)
    {
        return !clipLock::takeMember(clip) && !clip.isGrouped() && !clip.isLinked() && !clip.getPosition().time.isEmpty()
            && (dynamic_cast<te::WaveAudioClip*>(&clip) || dynamic_cast<te::MidiClip*>(&clip));
    }

    enum class TrackType { audio, midi, invalid };

    static ju::String trackTypeName(TrackType type)
    {
        switch (type)
        {
            case TrackType::audio: return "Audio";
            case TrackType::midi: return "MIDI";
            case TrackType::invalid: return {};
        }
        return {};
    }

    static TrackType clipType(const te::Clip& clip)
    {
        return dynamic_cast<const te::MidiClip*>(&clip) ? TrackType::midi : TrackType::audio;
    }

    static TrackType trackType(const te::AudioTrack& track)
    {
        if (drumMaster::isMaster(track)) return TrackType::midi;
        const auto saved = track.state[trackTypeProperty].toString();
        if (saved == "Audio") return TrackType::audio;
        if (saved == "MIDI") return TrackType::midi;
        return TrackType::invalid;
    }

    static bool validTrackTypes(te::Edit& project)
    {
        for (auto* track : audioRouting::arrangementTracks(project))
        {
            if (drumMaster::isDrum(*track))
                continue;
            const auto type = trackType(*track);
            if (type == TrackType::invalid)
                return false;
            for (auto* clip : track->getClips())
                if (clipType(*clip) != type)
                    return false;
        }
        return true;
    }

    static ju::String placementError(TrackType type, const te::AudioTrack& destination)
    {
        if (drumMaster::isLane(destination))
            return "Place drum patterns on the Master Drum Track.";
        const auto targetType = trackType(destination);
        if (targetType == TrackType::invalid)
            return "Invalid track type.";
        if (targetType == type)
            return {};
        return "Cannot place " + trackTypeName(type) + " clips on "
            + (targetType == TrackType::audio ? "an Audio" : "a MIDI") + " track.";
    }

    void warnPlacement(const ju::String& message)
    {
        report(message);
        if (isShowing())
            ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::WarningIcon, "Incompatible track", message, "OK");
    }

    bool meetsMinimumDuration(te::TimeRange before, te::TimeRange after) const
    {
        const auto& sequence = edit->tempoSequence;
        const auto& meter = sequence.getTimeSigAt(before.getStart());
        const double minimum = meter.numerator.get() * 4.0 / (16.0 * meter.denominator.get());
        te::tempo::Sequence::Position position(sequence.getInternalSequence());
        const auto duration = [&position](te::TimeRange range) {
            position.set(range.getStart());
            const auto start = position.getPPQTime();
            position.set(range.getEnd());
            return position.getPPQTime() - start;
        };
        const auto previous = duration(before);
        const auto next = duration(after);
        constexpr auto tolerance = 1.0e-9;
        return next >= previous - tolerance || next >= minimum - tolerance;
    }

    bool destinationAvailable(te::AudioTrack* track, int added) const
    {
        return track && !track->isFrozen(te::Track::anyFreeze)
            && track->getClips().size() + added <= engine.getEngineBehaviour().getEditLimits().maxClipsInTrack;
    }

    struct Placement
    {
        te::AudioTrack* track;
        te::ClipPosition position;
        ju::ValueTree state;
    };

    std::vector<Placement> duplicateTakePlan(const std::vector<te::Clip*>& clips) const
    {
        auto* member = selectedClip();
        auto* track = member ? dynamic_cast<te::AudioTrack*>(member->getTrack()) : nullptr;
        if (!member || !clipLock::takeMember(*member) || editCursor < te::TimePosition{}
            || !destinationAvailable(track, static_cast<int>(clips.size()))
            || placementError(TrackType::audio, *track).isNotEmpty())
            return {};
        auto start = member->getPosition().getStart();
        for (auto* clip : clips)
            start = std::min(start, clip->getPosition().getStart());
        std::vector<Placement> plan;
        for (auto* clip : clips)
        {
            auto pos = clip->getPosition();
            pos.time = pos.time + (editCursor - start);
            if (pos.getEnd() > te::Edit::getMaximumEditEnd())
                return {};
            plan.push_back({ track, pos, clip->state });
        }
        return plan;
    }

    std::vector<Placement> pastePlan(ju::String* reason = nullptr) const
    {
        auto* selected = trackAt(selection);
        if ((!editingStopped() && !liveClipboard) || !clipClipboard || !selected || drumMaster::isLane(*selected))
            return {};
        auto tracks = visibleTracks();
        tracks.removeIf([](auto* track) { return drumMaster::isLane(*track); });
        const auto selectedIndex = tracks.indexOf(selected);
        const auto anchor = pasteStart();
        std::map<te::AudioTrack*, int> added;
        std::vector<Placement> plan;
        for (const auto& item : clipClipboard->clips)
        {
            auto* track = tracks[selectedIndex + item.trackOffset];
            const auto start = anchor + te::TimeDuration::fromSeconds(double(item.state[te::IDs::start]));
            const auto& tempoSequence = edit->tempoSequence;
            const bool musical = item.hasBeatTimes && !item.state.hasProperty("simpleDawTakeGroup");
            const auto end = musical ? tempoSequence.toTime(tempoSequence.toBeats(start) + item.lengthBeats)
                : start + te::TimeDuration::fromSeconds(double(item.state[te::IDs::length]));
            const auto offset = te::TimeDuration::fromSeconds(musical
                ? item.offsetBeats.inBeats() / tempoSequence.getBeatsPerSecondAt(start)
                : double(item.state[te::IDs::offset]));
            if (!destinationAvailable(track, ++added[track]) || start < te::TimePosition{}
                || end <= start || end > te::Edit::getMaximumEditEnd())
                return {};
            const auto type = item.state.hasType(te::IDs::MIDICLIP) ? TrackType::midi : TrackType::audio;
            const auto error = placementError(type, *track);
            if (error.isNotEmpty())
            {
                if (reason) *reason = error;
                return {};
            }
            plan.push_back({ track, { { start, end }, offset }, item.state });
        }
        return plan;
    }

    bool snapshotClips(const std::vector<te::Clip*>& clips)
    {
        auto tracks = visibleTracks();
        tracks.removeIf([](auto* track) { return drumMaster::isLane(*track); });
        auto first = tracks.size();
        te::SelectableList items;
        for (auto* clip : clips)
        {
            first = std::min(first, tracks.indexOf(dynamic_cast<te::AudioTrack*>(clip->getTrack())));
            items.add(clip);
        }
        auto snapshot = std::make_unique<te::Clipboard::Clips>();
        snapshot->addSelectedClips(items, {}, te::Clipboard::Clips::AutomationLocked::no);
        if (first < 0 || snapshot->clips.size() != clips.size())
            return false;

        // Tracktion records offsets in the full edit tree. The arrangement uses visible audio rows.
        const auto allTracks = te::getAllTracks(*edit);
        auto firstFull = allTracks.size();
        for (auto* clip : clips)
            firstFull = std::min(firstFull, allTracks.indexOf(clip->getTrack()));
        for (auto& item : snapshot->clips)
            item.trackOffset = tracks.indexOf(dynamic_cast<te::AudioTrack*>(allTracks[firstFull + item.trackOffset])) - first;
        liveClipboard = std::all_of(clips.begin(), clips.end(), [](auto* clip) { return liveClipSupported(*clip); });
        clipClipboard = std::move(snapshot);
        return true;
    }

    void pasteClips(const std::vector<Placement>& plan, bool duplicate = false)
    {
        auto& history = edit->getUndoManager();
        history.beginNewTransaction(duplicate ? "Duplicate takes" : "Paste clips");
        TakeCopies copies;
        ItemSelection pasted;
        std::map<te::EditItemID, te::EditItemID> remappedIDs;
        for (const auto& placement : plan)
        {
            auto state = placement.state.createCopy();
            const bool grouped = state.hasProperty("simpleDawTakeGroup");
            if (grouped)
                copies.remap(state);
            else
            {
                clearCloneIdentity(state, nullptr);
                state.removeProperty(clipColourProperty, nullptr);
                state.removeProperty(clipShadeProperty, nullptr);
            }
            te::EditItemID::remapIDs(state, nullptr, *edit, &remappedIDs);
            const auto& position = placement.position;
            state.setProperty(te::IDs::start, position.getStart().inSeconds(), nullptr);
            te::Clip* clip = nullptr;
            if (grouped)
            {
                // Restore the complete snapshot like track paste. The engine's
                // import defaults can infer tempo/length and add edge fades.
                placement.track->state.addChild(state, -1, &history);
                clip = te::findClipForState(*placement.track, state);
            }
            else
            {
                state.setProperty(te::IDs::length, position.getLength().inSeconds(), nullptr);
                state.setProperty(te::IDs::offset, position.getOffset().inSeconds(), nullptr);
                clip = placement.track->insertClipWithState(state);
            }
            if (clip)
            {
                setDrumClipChannel(*clip);
                if (visibleTake(*clip))
                    pasted.insert(clip->itemID);
            }
            else
            {
                history.undoCurrentTransactionOnly();
                report("Could not paste clips");
                return;
            }
        }
        history.beginNewTransaction();
        actionSelection.setClips(std::move(pasted));
    }

    static constexpr int maxLoopCount = 100;
    inline static const ju::Identifier loopCountProperty { "simpleDawLoopCount" };
    inline static const ju::Identifier loopFadeInProperty { "simpleDawLoopFadeIn" };
    inline static const ju::Identifier loopFadeOutProperty { "simpleDawLoopFadeOut" };

    bool canControlLoop(const te::Clip& clip) const
    {
        if (clipLock::takeMember(clip) || (clip.isLooping() && !clip.state.hasProperty(loopCountProperty)))
            return false;
        if (dynamic_cast<const te::MidiClip*>(&clip))
            return true;
        auto* wave = dynamic_cast<const te::WaveAudioClip*>(&clip);
        return wave && !wave->isUsingMelodyne() && !wave->getAutoTempo() && !wave->getWarpTime()
            && wave->getOriginalFile().existsAsFile();
    }

    bool setClipLoop(te::Clip& clip, bool enable, int count, bool beginTransaction = true)
    {
        if (count < 1 || !canControlLoop(clip))
            return false;
        const auto position = clip.getPosition();
        const bool wasLooping = clip.isLooping();
        auto* midi = dynamic_cast<te::MidiClip*>(&clip);
        auto* audio = dynamic_cast<te::AudioClipBase*>(&clip);
        auto& tempo = edit->tempoSequence;
        const auto start = position.getStart();
        const auto firstBeat = tempo.toBeats(start);
        const auto patternBeats = midi ? (wasLooping ? midi->getLoopLengthBeats()
            : tempo.toBeats(position.getEnd()) - firstBeat) : te::BeatDuration{};
        const auto patternTime = wasLooping ? clip.getLoopLength() : position.getLength();
        const auto repeats = enable ? count : 1;
        const auto end = midi ? tempo.toTime(firstBeat + patternBeats * repeats)
            : start + patternTime * repeats;
        if (end <= start || end > te::Edit::getMaximumEditEnd())
            return false;

        auto& undo = edit->getUndoManager();
        if (beginTransaction)
            undo.beginNewTransaction("Clip loop");
        clip.state.setProperty(loopCountProperty, count, &undo);
        if (enable && !wasLooping)
        {
            if (midi)
            {
                const auto offset = tempo.toBeats(start) - tempo.toBeats(position.getStartOfSource());
                const auto sourceStart = te::BeatPosition{} + offset;
                midi->setLoopRangeBeats({ sourceStart, sourceStart + patternBeats });
            }
            else
            {
                const auto sourceStart = te::TimePosition{} + position.getOffset();
                audio->setLoopRange({ sourceStart, sourceStart + patternTime });
                if (audio->getLoopLength() != patternTime)
                {
                    if (beginTransaction)
                        undo.undoCurrentTransactionOnly();
                    return false;
                }
                audio->state.setProperty(loopFadeInProperty, audio->getFadeIn().inSeconds(), &undo);
                audio->state.setProperty(loopFadeOutProperty, audio->getFadeOut().inSeconds(), &undo);
                audio->setFadeIn({});
                audio->setFadeOut({});
            }
            clip.setPosition({ { start, end }, {} });
        }
        else if (!enable && wasLooping)
        {
            const auto offset = midi ? start - tempo.toTime(firstBeat - (midi->getLoopStartBeats() - te::BeatPosition{}))
                : audio->getLoopStart() - te::TimePosition{};
            if (midi)
                midi->setLoopRangeBeats({});
            else
                audio->setLoopRange({});
            clip.setPosition({ { start, end }, offset });
            if (audio)
            {
                audio->setFadeIn(te::TimeDuration::fromSeconds(static_cast<double>(audio->state.getProperty(loopFadeInProperty, 0.0))));
                audio->setFadeOut(te::TimeDuration::fromSeconds(static_cast<double>(audio->state.getProperty(loopFadeOutProperty, 0.0))));
                audio->state.removeProperty(loopFadeInProperty, &undo);
                audio->state.removeProperty(loopFadeOutProperty, &undo);
            }
        }
        else if (enable)
        {
            clip.setPosition({ { start, end }, position.getOffset() });
        }
        edit->markAsChanged();
        requestGraphRestart(*edit);
        return true;
    }

    te::Clip* explodableLoop() const
    {
        auto* clip = inspectorContext == EditingArea::timeline ? selectedClip() : nullptr;
        return clip && canEditFamily(*clip) && clip->isLooping() && canControlLoop(*clip) ? clip : nullptr;
    }

    void explodeClipLoops()
    {
        auto* clip = explodableLoop();
        if (!clip)
            return;
        auto* track = dynamic_cast<te::AudioTrack*>(clip->getTrack());
        const auto pos = clip->getPosition();
        const bool midi = dynamic_cast<te::MidiClip*>(clip) != nullptr;
        auto& tempo = edit->tempoSequence;
        const auto origin = pos.getStart();
        const auto beat = tempo.toBeats(origin);
        const double period = midi ? clip->getLoopLengthBeats().inBeats() : clip->getLoopLength().inSeconds();
        if (!(period > 0))
            return;
        const double offset = midi ? (beat - tempo.toBeats(pos.getStartOfSource())).inBeats()
                                   : pos.getOffset().inSeconds();
        const double source = midi ? clip->getLoopStartBeats().inBeats() : clip->getLoopStart().inSeconds();
        double phase = std::fmod(offset, period);
        if (phase < 0)
            phase += period;
        if (period - phase < 1.0e-10)
            phase = 0;

        // Derive each boundary from the original anchor to avoid cumulative
        // drift. Only the first piece starts partway through the source loop.
        std::vector<te::ClipPosition> pieces;
        auto start = origin;
        for (int i = 0; start < pos.getEnd(); ++i)
        {
            if (!destinationAvailable(track, i))
                return report("Track frozen or insufficient space for loop clips");
            const double boundary = (i + 1) * period - phase;
            auto end = midi ? tempo.toTime(beat + te::BeatDuration::fromBeats(boundary))
                            : origin + te::TimeDuration::fromSeconds(boundary);
            if ((pos.getEnd() - end).inSeconds() < 1.0e-10)
                end = pos.getEnd();
            if (end <= start)
                return;
            const auto intoSource = source + (i == 0 ? phase : 0.0);
            const auto pieceOffset = midi
                ? start - tempo.toTime(tempo.toBeats(start) - te::BeatDuration::fromBeats(intoSource))
                : te::TimeDuration::fromSeconds(intoSource);
            pieces.push_back({ { start, end }, pieceOffset });
            start = end;
        }
        if (pieces.empty())
            return;

        auto& history = edit->getUndoManager();
        history.beginNewTransaction("Explode Clip Loops");
        const auto family = cloneMembers(*clip);
        if (family.size() == 2)
            clearCloneIdentity((family.front() == clip ? family.back() : family.front())->state, &history);
        clearCloneIdentity(clip->state, &history);
        clip->state.removeProperty(te::IDs::linkID, &history);
        for (const auto& key : { loopCountProperty, loopFadeInProperty, loopFadeOutProperty })
            clip->state.removeProperty(key, &history);
        if (midi)
            clip->setLoopRangeBeats({});
        else
            clip->setLoopRange({});

        // Copy edit state only. Each MIDI sequence owns its events and each
        // audio reference continues to point to the original file.
        ItemSelection selected { clip->itemID };
        for (size_t i = 1; i < pieces.size(); ++i)
        {
            auto state = clip->state.createCopy();
            te::EditItemID::remapIDs(state, nullptr, *edit);
            state.setProperty(te::IDs::start, pieces[i].getStart().inSeconds(), nullptr);
            state.setProperty(te::IDs::length, pieces[i].getLength().inSeconds(), nullptr);
            state.setProperty(te::IDs::offset, pieces[i].getOffset().inSeconds(), nullptr);
            track->state.addChild(state, -1, &history);
            auto* added = te::findClipForState(*track, state);
            if (!added)
            {
                history.undoCurrentTransactionOnly();
                return report("Could not create loop clips");
            }
            selected.insert(added->itemID);
        }
        clip->setPosition(pieces.front());
        history.beginNewTransaction();
        actionSelection.setClips(std::move(selected));
        edit->markAsChanged();
        requestGraphRestart(*edit);
        updateControls();
    }

    void changeClipLoop(te::Clip* clip, bool toggle)
    {
        if (!clip || !canEditFamily(*clip))
            return;
        const auto text = inspectorLoopCount.getText().trim();
        const auto count = toggle ? static_cast<int>(clip->state.getProperty(loopCountProperty, 1))
            : text.containsOnly("0123456789") && text.length() <= 3 ? text.getIntValue() : 0;
        const bool enable = toggle ? !clip->isLooping() : clip->isLooping();
        if (!toggle && (count < 1 || count > maxLoopCount))
            report("Enter a loop count from 1 to " + ju::String(maxLoopCount));
        else if (count < 1)
            report("Loop count or pattern exceeds the available source or timeline");
        else
        {
            auto& undo = edit->getUndoManager();
            undo.beginNewTransaction("Clip loop");
            for (auto* member : cloneMembers(*clip))
                if (!setClipLoop(*member, enable, static_cast<int>(count), false))
                {
                    undo.undoCurrentTransactionOnly();
                    requestGraphRestart(*edit);
                    report("Loop count or pattern exceeds the available source or timeline");
                    break;
                }
        }
        updateControls();
    }

    static void configureMasterSendButton(ju::TextButton& button)
    {
        button.setButtonText("Master Send");
        button.setTooltip("Send this track directly to Master");
        button.setColour(ju::TextButton::buttonOnColourId, ju::Colour(0xff267447));
        button.setColour(ju::TextButton::buttonColourId, ju::Colour(0xff293137));
    }

    inline static const auto muteColour = ju::Colours::yellow;
    inline static const auto soloColour = ju::Colours::limegreen;
    inline static const auto armColour = ju::Colours::red;

    static void configureStatusButton(ju::TextButton& button, ju::Colour active, ju::Colour text = ju::Colours::black)
    {
        button.setColour(ju::TextButton::buttonOnColourId, active);
        button.setColour(ju::TextButton::textColourOnId, text);
    }

    static void configureInspectorSlider(ju::Slider& slider)
    {
        slider.setScrollWheelEnabled(false);
        slider.setTextBoxStyle(ju::Slider::TextBoxRight, false, 76, 26);
    }

    static constexpr double sendSliderMidpoint = -18.0;

    static void configureSendSlider(ju::Slider& slider, audioRouting::Bus bus, int valueWidth, int valueHeight,
                                    bool editable = false)
    {
        slider.setName(bus == audioRouting::Bus::fx1 ? "FX1" : "FX2");
        slider.setTitle(slider.getName());
        slider.setTooltip(slider.getName() + " send level (dB)");
        slider.setSliderStyle(ju::Slider::LinearHorizontal);
        slider.setRange(audioRouting::silentSendDb, audioRouting::maxSendDb, 0.1);
        slider.setSkewFactorFromMidPoint(sendSliderMidpoint);
        slider.setScrollWheelEnabled(false);
        slider.setDoubleClickReturnValue(true, audioRouting::silentSendDb);
        slider.setTextBoxStyle(ju::Slider::TextBoxRight, !editable, valueWidth, valueHeight);
        slider.textFromValueFunction = [](double db) {
            return db <= audioRouting::silentSendDb ? ju::String::fromUTF8("−∞") : ju::String(db, 1);
        };
        if (editable)
            slider.valueFromTextFunction = [](const ju::String& text) {
                const auto value = text.trim();
                if (value == ju::String::fromUTF8("−∞") || value == ju::String::fromUTF8("-∞")
                    || value.equalsIgnoreCase("-inf"))
                    return static_cast<double>(audioRouting::silentSendDb);
                return value.getDoubleValue();
            };
        slider.setColour(ju::Slider::trackColourId, ju::Colour(0xff44bddb));
        slider.getProperties().set("drawParameterTitle", true);
        slider.getProperties().set("fillFromMinimum", true);
    }

    bool clipSlider(const ju::Slider& slider) const
    {
        return &slider == &inspectorGain || &slider == &inspectorVelocity || &slider == &inspectorTranspose
            || &slider == &itemPitch || &slider == &itemStretch || &slider == &itemSlip;
    }

    void configureLiveSlider(ju::Slider& slider)
    {
        slider.setChangeNotificationOnlyOnRelease(false);
        slider.onDragStart = [this, &slider] {
            if (clipSlider(slider) ? canEditClips() : mixerLive())
            {
                parameterGesture = &slider;
                envelopeGesture.reset();
                if (const auto destination = inspectorDestinationFor(slider))
                    captureEnvelope(*destination, slider);
                edit->getUndoManager().beginNewTransaction(slider.getName());
            }
        };
        slider.onDragEnd = [this, &slider] { finishParameterGesture(slider); };
    }

    void finishParameterGesture(const ju::Slider& slider)
    {
        if (edit && parameterGesture == &slider)
        {
            envelopeGesture.reset();
            parameterGesture = nullptr;
            if (clipSlider(slider) ? canEditClips() : mixerLive())
                edit->getUndoManager().beginNewTransaction();
        }
    }

    void beginParameterChange(const ju::Slider& slider, const char* name)
    {
        if (parameterGesture != &slider)
            edit->getUndoManager().beginNewTransaction(name);
    }

    void setMidiInspectorValue(const ju::Identifier& property, int value, int defaultValue, const char* transaction)
    {
        if (!canEditClips() || inspectorContext != EditingArea::timeline)
            return;
        auto* clip = dynamic_cast<te::MidiClip*>(selectedClip());
        if (!clip || !familyWritable(*clip) || static_cast<int>(clip->state.getProperty(property, defaultValue)) == value)
            return;
        auto& undo = edit->getUndoManager();
        beginParameterChange(property == midiVelocityProperty ? inspectorVelocity : inspectorTranspose, transaction);
        for (auto* member : cloneMembers(*clip))
            member->state.setProperty(property, value, &undo);
        edit->markAsChanged();
        updateControls();
    }

    te::AudioClipBase* inspectedAudioClip() const
    {
        return inspectorContext == EditingArea::timeline
            ? dynamic_cast<te::AudioClipBase*>(selectedClip()) : nullptr;
    }

    void setInspectorFade(bool fadeIn)
    {
        auto* clip = inspectedAudioClip();
        if (!canEditClips() || !clip || !familyWritable(*clip) || clip->isLooping())
            return;
        const auto opposite = fadeIn ? clip->getFadeOut() : clip->getFadeIn();
        const auto remaining = std::max(0.0, (clip->getPosition().getLength() - opposite).inSeconds());
        const auto requested = fadeIn ? inspectorFadeIn.getValue() : inspectorFadeOut.getValue();
        const auto length = te::TimeDuration::fromSeconds(std::min(requested, remaining));
        edit->getUndoManager().beginNewTransaction(fadeIn ? "Clip fade in" : "Clip fade out");
        for (auto* member : cloneMembers(*clip))
        {
            auto* audio = dynamic_cast<te::AudioClipBase*>(member);
            if (!audio)
                continue;
            if (fadeIn)
                audio->setFadeIn(length);
            else
                audio->setFadeOut(length);
        }
        updateControls();
    }

    inline static const ju::Identifier cloneFamilyProperty { "simpleDawCloneFamily" };
    inline static const ju::Identifier cloneOrderProperty { "simpleDawCloneOrder" };

    static void clearCloneIdentity(ju::ValueTree state, ju::UndoManager* undo)
    {
        state.removeProperty(cloneFamilyProperty, undo);
        state.removeProperty(cloneOrderProperty, undo);
    }

    std::vector<te::Clip*> cloneMembers(te::Clip& clip) const
    {
        const auto family = static_cast<int>(clip.state.getProperty(cloneFamilyProperty, 0));
        if (family == 0)
            return { &clip };

        std::vector<te::Clip*> members;
        for (auto* track : te::getAudioTracks(*edit))
            for (auto* item : track->getClips())
                if (static_cast<int>(item->state.getProperty(cloneFamilyProperty, 0)) == family)
                    members.push_back(item);
        std::sort(members.begin(), members.end(), [](const auto* a, const auto* b) {
            return static_cast<int>(a->state.getProperty(cloneOrderProperty, 0))
                < static_cast<int>(b->state.getProperty(cloneOrderProperty, 0));
        });
        return members;
    }

    bool familyWritable(te::Clip& clip) const
    {
        return clipLock::writable(cloneMembers(clip));
    }

    #include "AudioTakes.inc"
    #include "ItemInspector.inc"
    #include "ClipFades.inc"

    CloneRole cloneRole(te::Clip& clip) const
    {
        const auto members = cloneMembers(clip);
        if (members.size() < 2)
            return CloneRole::independent;
        return members.front() == &clip ? CloneRole::parent : CloneRole::child;
    }

    inline static const juce::Identifier clipColourProperty { "simpleDawClipColour" };
    inline static const juce::Identifier clipShadeProperty { "simpleDawClipShade" };

    juce::Colour trackColour(const te::AudioTrack& track) const
    {
        const auto tracks = visibleTracks();
        const auto index = tracks.indexOf(const_cast<te::AudioTrack*>(&track));
        return track.getColour().isTransparent() ? palette(std::max(0, index)) : track.getColour();
    }

    juce::Colour inspectedClipColour(te::Clip& clip) const
    {
        const auto members = cloneMembers(clip);
        auto* parent = members.front();
        const auto& property = members.size() > 1 ? clipColourProperty : clipShadeProperty;
        if (parent->state.hasProperty(property))
            return juce::Colour::fromString(parent->state[property].toString());
        if (auto* track = dynamic_cast<te::AudioTrack*>(parent->getTrack()))
            return trackColour(*track);
        return parent->getColour();
    }

    void setClipShade(te::Clip& clip, int choice)
    {
        const auto members = cloneMembers(clip);
        if (!clipLock::writable(members))
            return;
        const auto& property = members.size() > 1 ? clipColourProperty : clipShadeProperty;
        const auto colour = inspectedClipColour(clip);
        const auto shade = choice == 1 ? colour.darker(0.35f) : colour.brighter(0.35f);
        auto& undo = edit->getUndoManager();
        for (auto* member : members)
            if (choice == 3)
                member->state.removeProperty(property, &undo);
            else
                member->state.setProperty(property, shade.toString(), &undo);
    }

    void chooseInspectorColour()
    {
        if (!canEditMetadata())
            return;
        const auto context = inspectorContext;
        auto* track = context == EditingArea::tracks ? actionTrack() : nullptr;
        auto* clip = context == EditingArea::timeline ? selectedClip() : nullptr;
        if (!track && !clip)
            return;
        const auto id = track ? track->itemID : clip->itemID;
        const auto project = edit->state;
        const auto original = track ? track->state : clip->state;
        const ju::Component::SafePointer<MainGui> safe(this);
        juce::PopupMenu menu;
        if (track)
            for (int i = 0; i < 8; ++i)
                menu.addColouredItem(i + 1, "Color " + juce::String(i + 1), palette(i));
        else
        {
            const auto colour = inspectedClipColour(*clip);
            menu.addColouredItem(1, "Darker", colour.darker(0.35f));
            menu.addColouredItem(2, "Lighter", colour.brighter(0.35f));
            menu.addItem(3, "Track Color");
        }
        const auto choice = menu.show();
        if (choice == 0 || !safe || !canEditMetadata() || edit->state != project || inspectorContext != context)
            return;
        if (track ? (!actionTrack() || actionTrack()->state != original)
                  : (!selectedClip() || selectedClip()->state != original || !familyWritable(*selectedClip())))
            return;

        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Change color");
        if (track)
        {
            if (auto* current = trackForID(id))
                current->setColour(palette(choice - 1));
        }
        else if (auto* current = te::findClipForID(*edit, id))
        {
            setClipShade(*current, choice);
        }
        edit->markAsChanged();
        updateControls();
        arrangement.repaint();
    }

    bool canUnclone(te::Clip& clip) const
    {
        return cloneRole(clip) == CloneRole::child && familyWritable(clip);
    }

    void uncloneClip(te::Clip* clip)
    {
        if (!clip)
            return;
        const auto members = cloneMembers(*clip);
        if (members.size() > 1 && clipLock::writable(members))
        {
            auto& undo = edit->getUndoManager();
            undo.beginNewTransaction("Unclone clip");
            clip->state.removeProperty(clipColourProperty, &undo);
            clearCloneIdentity(clip->state, &undo);
            if (members.size() == 2)
            {
                auto* remaining = members.front() == clip ? members.back() : members.front();
                clearCloneIdentity(remaining->state, &undo);
                remaining->state.removeProperty(clipColourProperty, &undo);
            }
            edit->markAsChanged();
            updateControls();
        }
    }

    void copyTimelineClip(te::Clip* source, bool linked)
    {
        if (!source)
            return;
        auto* track = dynamic_cast<te::AudioTrack*>(source->getTrack());
        if (!track)
            return;
        const auto type = dynamic_cast<te::MidiClip*>(source) ? TrackType::midi : TrackType::audio;
        if (const auto error = placementError(type, *track); error.isNotEmpty())
            return warnPlacement(error);

        const auto position = source->getPosition();
        auto length = position.getLength();
        auto offset = position.getOffset();
        if (type == TrackType::midi)
        {
            auto& tempo = edit->tempoSequence;
            const auto sourceBeat = tempo.toBeats(position.getStart());
            const auto beats = tempo.toBeats(position.getEnd()) - sourceBeat;
            const auto offsetBeats = sourceBeat - tempo.toBeats(position.getStartOfSource());
            const auto destinationBeat = tempo.toBeats(editCursor);
            length = tempo.toTime(destinationBeat + beats) - editCursor;
            offset = editCursor - tempo.toTime(destinationBeat - offsetBeats);
        }
        if (length <= te::TimeDuration{} || editCursor + length > te::Edit::getMaximumEditEnd())
            return report("The duplicate would exceed the available timeline");

        auto state = source->state.createCopy();
        te::EditItemID::remapIDs(state, nullptr, *edit);
        state.removeProperty(te::IDs::linkID, nullptr);
        clearCloneIdentity(state, nullptr);
        state.removeProperty(clipColourProperty, nullptr);
        state.removeProperty(clipShadeProperty, nullptr);
        state.setProperty(te::IDs::start, editCursor.inSeconds(), nullptr);
        state.setProperty(te::IDs::length, length.inSeconds(), nullptr);
        state.setProperty(te::IDs::offset, offset.inSeconds(), nullptr);
        if (linked)
            state.setProperty(clipColourProperty, inspectedClipColour(*source).toString(), nullptr);
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction(linked ? "Clone clip" : "Duplicate clip");
        if (auto* duplicateClip = track->insertClipWithState(state))
        {
            if (linked)
            {
                auto family = static_cast<int>(source->state.getProperty(cloneFamilyProperty, 0));
                int order = 1;
                if (cloneMembers(*source).size() == 1)
                {
                    for (auto* row : te::getAudioTracks(*edit))
                        for (auto* item : row->getClips())
                            family = std::max(family, static_cast<int>(item->state.getProperty(cloneFamilyProperty, 0)));
                    ++family;
                    source->state.setProperty(clipColourProperty, duplicateClip->state[clipColourProperty], &undo);
                    source->state.removeProperty(clipShadeProperty, &undo);
                    source->state.setProperty(cloneFamilyProperty, family, &undo);
                    source->state.setProperty(cloneOrderProperty, 0, &undo);
                }
                else
                    for (auto* member : cloneMembers(*source))
                        order = std::max(order, static_cast<int>(member->state.getProperty(cloneOrderProperty, 0)) + 1);
                duplicateClip->state.setProperty(cloneFamilyProperty, family, &undo);
                duplicateClip->state.setProperty(cloneOrderProperty, order, &undo);
                duplicateClip->setColour(source->getColour());
            }
            actionSelection.setClips({ duplicateClip->itemID });
            actionSelection.requestedArea = EditingArea::timeline;
            updateControls();
        }
        else
        {
            undo.undoCurrentTransactionOnly();
            report("Could not duplicate the clip");
        }
    }

    std::vector<te::Clip*> selectedClips() const
    {
        std::vector<te::Clip*> clips;
        for (auto id : actionSelection.clips)
        {
            auto* clip = te::findClipForID(*edit, id);
            if (!clip)
                return {};
            clips.push_back(clip);
        }
        return expandTakes(clips);
    }

    inline static const juce::Identifier midiTrimExtentProperty { "simpleDawMidiTrimExtent" };

    struct ClipChange
    {
        te::Clip* clip;
        te::AudioTrack* destination;
        te::ClipPosition position;
        std::optional<te::TimeRange> loopTime;
        std::optional<te::BeatRange> loopBeats;
        bool sourceResize = false;
    };

    std::vector<ClipChange> movePlan(const std::vector<te::Clip*>& clips, int rowDelta,
                                     te::TimeDuration delta, ju::String* reason = nullptr, bool skipDrumLanes = false) const
    {
        if (!clipLock::unlocked(clips))
            return {};
        auto tracks = visibleTracks();
        if (skipDrumLanes)
            tracks.removeIf([](auto* track) { return drumMaster::isLane(*track); });
        std::vector<ClipChange> changes;
        std::map<te::AudioTrack*, int> outgoing, incoming;
        if (rowDelta != 0)
            for (auto* clip : clips)
                ++outgoing[dynamic_cast<te::AudioTrack*>(clip->getTrack())];

        for (auto* clip : clips)
        {
            auto* source = dynamic_cast<te::AudioTrack*>(clip->getTrack());
            if ((!ordinaryClip(*clip) && !clipLock::takeMember(*clip)) || !source || source->isFrozen(te::Track::anyFreeze)
                || (!editingStopped() && !liveClipSupported(*clip)))
                return {};
            auto position = clip->getPosition();
            if (dynamic_cast<te::MidiClip*>(clip) && (clip->isLooping() || clip->state.hasProperty(cloneFamilyProperty)))
            {
                auto& tempo = edit->tempoSequence;
                const auto originalBeat = tempo.toBeats(position.getStart());
                const auto musicalLength = tempo.toBeats(position.getEnd()) - originalBeat;
                const auto offsetBeats = originalBeat - tempo.toBeats(position.getStartOfSource());
                const auto start = position.getStart() + delta;
                if (start < te::TimePosition{})
                    return {};
                const auto startBeat = tempo.toBeats(start);
                position = { { start, tempo.toTime(startBeat + musicalLength) },
                    start - tempo.toTime(startBeat - offsetBeats) };
            }
            else
                position.time = position.time + delta;
            if (position.getStart() < te::TimePosition{} || position.getEnd() > te::Edit::getMaximumEditEnd())
                return {};

            te::AudioTrack* destination = nullptr;
            if (rowDelta != 0)
            {
                destination = tracks[tracks.indexOf(source) + rowDelta];
                if (!destinationAvailable(destination, ++incoming[destination] - outgoing[destination])
                    || !clip->canBeAddedTo(*destination))
                    return {};
                const auto error = placementError(clipType(*clip), *destination);
                if (error.isNotEmpty())
                {
                    if (reason) *reason = error;
                    return {};
                }
            }
            changes.push_back({ clip, destination, position });
        }

        // Move outer rows first, so outgoing clips vacate a lane before incoming clips arrive.
        if (rowDelta != 0)
            std::stable_sort(changes.begin(), changes.end(), [&](const auto& a, const auto& b) {
                return rowDelta < 0 ? tracks.indexOf(a.destination) < tracks.indexOf(b.destination)
                                    : tracks.indexOf(a.destination) > tracks.indexOf(b.destination);
            });
        return changes;
    }

    bool applyClipChanges(const std::vector<ClipChange>& changes, const ju::String& transaction)
    {
        if (!canEditClips() || changes.empty())
            return false;
        // Revalidate the drag plan at commit. A group may only translate as a unit.
        std::map<te::Clip*, const ClipChange*> grouped;
        for (const auto& change : changes)
        {
            if (clipLock::locked(*change.clip) || (!editingStopped() && !liveClipSupported(*change.clip)))
                return false;
            if (clipLock::takeMember(*change.clip) && !grouped.emplace(change.clip, &change).second)
                return false;
        }
        while (!grouped.empty())
        {
            const auto* anchor = grouped.begin()->second;
            const auto delta = anchor->position.getStart() - anchor->clip->getPosition().getStart();
            const auto takes = alternativesFor(anchor->clip);
            if (takes.empty())
                return false;
            for (const auto& entry : takes)
                for (auto* member : entry.second)
                {
                    const auto it = grouped.find(member);
                    if (it == grouped.end())
                        return false;
                    const auto& move = *it->second;
                    const auto old = member->getPosition();
                    if (move.destination != anchor->destination || move.loopTime || move.loopBeats || move.sourceResize
                        || move.position.getOffset() != old.getOffset()
                        || std::abs((move.position.getStart() - old.getStart() - delta).inSeconds()) > 1.e-9
                        || std::abs((move.position.getEnd() - old.getEnd() - delta).inSeconds()) > 1.e-9)
                        return false;
                    grouped.erase(it);
                }
        }
        auto& history = edit->getUndoManager();
        std::vector<te::EditItemID> changedAudio;
        if (settings.getBoolValue("autoCrossfade", false))
            for (const auto& change : changes)
                if (dynamic_cast<te::AudioClipBase*>(change.clip))
                    changedAudio.push_back(change.clip->itemID);
        const auto before = crossingEdges(changedAudio);
        history.beginNewTransaction(transaction);
        for (const auto& change : changes)
        {
            auto* clip = change.clip;
            const auto previous = clip->getPosition();
            if (change.destination)
            {
                const auto id = clip->itemID;
                const auto moved = clip->moveTo(*change.destination);
                clip = moved ? te::findClipForID(*edit, id) : nullptr;
                if (!clip || clip->getTrack() != change.destination)
                {
                    history.undoCurrentTransactionOnly();
                    report("Could not move clips");
                    return false;
                }
                setDrumClipChannel(*clip);
            }
            if (change.destination && !clipLock::takeMember(*clip) && clip->state.hasProperty(clipShadeProperty)
                && cloneMembers(*clip).size() == 1)
                clip->state.removeProperty(clipShadeProperty, &history);
            if (change.sourceResize && dynamic_cast<te::MidiClip*>(clip))
            {
                const auto& tempo = edit->tempoSequence;
                const auto oldExtent = (tempo.toBeats(previous.getEnd()) - tempo.toBeats(previous.getStartOfSource())).inBeats();
                const auto newExtent = (tempo.toBeats(change.position.getEnd())
                    - tempo.toBeats(change.position.getStartOfSource())).inBeats();
                const auto storedExtent = static_cast<double>(clip->state.getProperty(midiTrimExtentProperty, 0.0));
                clip->state.setProperty(midiTrimExtentProperty,
                    std::max({ storedExtent, oldExtent, newExtent }), &history);
            }
            if (change.loopTime)
                clip->setLoopRange(*change.loopTime);
            if (change.loopBeats)
                clip->setLoopRangeBeats(*change.loopBeats);
            if (clip->getPosition() != change.position)
                clip->setPosition(change.position);
        }
        if (!changedAudio.empty())
            adjustCrossfades(before, crossingEdges(changedAudio));
        requestGraphRestart(*edit);
        return true;
    }

    std::vector<ClipChange> clipChanges(UniversalAction action, const std::vector<te::Clip*>& clips,
                                        ju::String* reason = nullptr) const
    {
        using Action = UniversalAction;
        if (clips.empty())
            return {};
        if (action == Action::up || action == Action::down)
            return movePlan(clips, action == Action::up ? -1 : 1, {}, reason, true);
        const bool move = action == Action::left || action == Action::right;
        const bool start = action == Action::startMinus || action == Action::startPlus;
        const bool earlier = action == Action::left || action == Action::startMinus || action == Action::endMinus;
        auto anchor = te::Edit::getMaximumEditEnd();
        for (auto* clip : clips)
        {
            auto pos = clip->getPosition();
            if (!move && clip->isLooping() && canControlLoop(*clip))
                pos = singleLoopPattern(*clip);
            anchor = std::min(anchor, (move || start) ? pos.getStart() : pos.getEnd());
        }
        const auto step = timelineMoveDelta(anchor, earlier);
        if (!step)
            return {};
        const auto delta = *step;

        if (move)
            return movePlan(clips, 0, delta);

        return clips.size() == 1 ? resizeClip(*clips.front(), start, delta) : std::vector<ClipChange>{};
    }

    std::vector<ClipChange> resizeClip(te::Clip& target, bool start, te::TimeDuration delta) const
    {
        auto* clip = &target;
        auto* source = dynamic_cast<te::AudioTrack*>(clip->getTrack());
        if (!canEditFamily(target) || !ordinaryClip(*clip) || !source || source->isFrozen(te::Track::anyFreeze)
            || (clip->isLooping() && !canControlLoop(*clip)) || clip->getNumTakes(true) > 1)
            return {};

        auto position = clip->isLooping() ? singleLoopPattern(*clip) : clip->getPosition();
        const auto original = position.time;
        if (start)
        {
            const auto next = position.getStart() + delta;
            if (next < te::TimePosition{} || next >= position.getEnd())
                return {};
            position.time = position.time.withStart(next);
            position.offset = position.offset + delta;
        }
        else
        {
            const auto next = position.getEnd() + delta;
            if (next <= position.getStart() || next > te::Edit::getMaximumEditEnd())
                return {};
            position.time = position.time.withEnd(next);
        }

        if (position.offset < te::TimeDuration{} || !meetsMinimumDuration(original, position.time))
            return {};
        if (auto* wave = dynamic_cast<te::WaveAudioClip*>(clip))
        {
            const te::AudioFile sourceFile(engine, wave->getOriginalFile());
            if (!sourceFile.isValid() || wave->getWarpTime() || wave->getAutoTempo()
                || (position.offset + position.time.getLength()).inSeconds() * wave->getSpeedRatio()
                    > sourceFile.getLength() + 1.0e-9)
                return {};
        }
        if (clip->isLooping())
            return resizeLoopFamily(*clip, position);

        std::vector<ClipChange> changes { { clip, nullptr, position, {}, {}, true } };
        for (auto* member : cloneMembers(*clip))
        {
            if (member == clip)
                continue;
            const auto memberStart = member->getPosition().getStart();
            auto size = position.getLength();
            auto offset = position.getOffset();
            if (dynamic_cast<te::MidiClip*>(clip))
            {
                auto& tempo = edit->tempoSequence;
                const auto beat = tempo.toBeats(position.getStart());
                const auto duration = tempo.toBeats(position.getEnd()) - beat;
                const auto offsetBeats = beat - tempo.toBeats(position.getStartOfSource());
                const auto memberBeat = tempo.toBeats(memberStart);
                size = tempo.toTime(memberBeat + duration) - memberStart;
                offset = memberStart - tempo.toTime(memberBeat - offsetBeats);
            }
            const auto end = memberStart + size;
            if (end <= memberStart || end > te::Edit::getMaximumEditEnd())
                return {};
            changes.push_back({ member, nullptr, { { memberStart, end }, offset }, {}, {}, true });
        }
        return changes;
    }

    te::ClipPosition singleLoopPattern(te::Clip& clip) const
    {
        const auto start = clip.getPosition().getStart();
        if (dynamic_cast<te::MidiClip*>(&clip))
        {
            auto& tempo = edit->tempoSequence;
            const auto beat = tempo.toBeats(start);
            return { { start, tempo.toTime(beat + clip.getLoopLengthBeats()) },
                start - tempo.toTime(beat - (clip.getLoopStartBeats() - te::BeatPosition{})) };
        }
        return { { start, start + clip.getLoopLength() }, clip.getLoopStart() - te::TimePosition{} };
    }

    std::vector<ClipChange> resizeLoopFamily(te::Clip& clip, const te::ClipPosition& pattern) const
    {
        const int count = static_cast<int>(clip.state.getProperty(loopCountProperty, 1));
        auto& tempo = edit->tempoSequence;
        const auto patternBeat = tempo.toBeats(pattern.getStart());
        const auto beatLength = tempo.toBeats(pattern.getEnd()) - patternBeat;
        const auto beatOffset = patternBeat - tempo.toBeats(pattern.getStartOfSource());
        const auto timeLength = pattern.getLength();
        const auto timeOffset = pattern.getOffset();
        const bool midi = dynamic_cast<te::MidiClip*>(&clip) != nullptr;
        std::vector<ClipChange> changes;
        for (auto* member : cloneMembers(clip))
        {
            if (!member->isLooping() || !canControlLoop(*member))
                return {};
            const auto start = member == &clip ? pattern.getStart() : member->getPosition().getStart();
            const auto end = midi ? tempo.toTime(tempo.toBeats(start) + beatLength * count)
                                  : start + timeLength * count;
            if (end <= start || end > te::Edit::getMaximumEditEnd())
                return {};
            ClipChange change { member, nullptr, { { start, end }, {} } };
            if (midi)
            {
                const auto source = te::BeatPosition{} + beatOffset;
                change.loopBeats = te::BeatRange { source, source + beatLength };
            }
            else
            {
                const auto source = te::TimePosition{} + timeOffset;
                change.loopTime = te::TimeRange { source, source + timeLength };
            }
            changes.push_back(change);
        }
        return changes;
    }

    te::AudioTrack* actionTrack() const
    {
        auto* track = trackForID(actionSelection.singleTrack());
        return track && (!drumMaster::isDrum(*track) || arrangementAndMixerTracks().contains(track)) ? track : nullptr;
    }

    te::AudioTrack* trackMoveNeighbor(te::AudioTrack* track, UniversalAction action) const
    {
        if (!track || drumMaster::isMaster(*track))
            return nullptr;
        const auto tracks = panels.mixerOpen ? visibleTracks(mixerDrumsExpanded) : visibleTracks();
        if (!tracks.contains(track))
            return nullptr;
        auto* neighbor = tracks[tracks.indexOf(track) + (action == UniversalAction::up ? -1 : 1)];
        return neighbor && !drumMaster::isMaster(*neighbor)
            && drumMaster::isLane(*neighbor) == drumMaster::isLane(*track)
            && neighbor->state.getParent() == track->state.getParent() ? neighbor : nullptr;
    }

    struct TrackInputSetting
    {
        ju::ValueTree device, assignment;
        std::optional<te::InputDevice::MonitorMode> monitoring;
    };

    struct TrackOutputSetting
    {
        te::EditItemID track;
        ju::String device;
    };

    struct TrackSnapshot
    {
        ju::ValueTree state;
        TrackOutputSetting output;
        std::vector<TrackInputSetting> inputs;
        bool live = false;
    };

    struct TrackSettings
    {
        std::vector<ju::ValueTree> plugins;
        TrackOutputSetting output;
    };

    TrackOutputSetting trackOutput(te::AudioTrack& track) const
    {
        auto& output = track.getOutput();
        if (auto* destination = output.getDestinationTrack())
            return { destination->itemID, {} };
        return { {}, output.state.getChildWithName(te::IDs::DEVICE)[te::IDs::name].toString() };
    }

    bool outputAvailable(const TrackOutputSetting& output) const
    {
        if (output.track.isValid())
            return trackForID(output.track) != nullptr;
        auto& manager = engine.getDeviceManager();
        return output.device.isEmpty() || output.device == te::DeviceManager::getDefaultAudioOutDeviceName(false)
            || output.device == te::DeviceManager::getDefaultMidiOutDeviceName(false)
            || manager.findOutputDeviceForID(output.device) || manager.findOutputDeviceWithName(output.device);
    }

    void setTrackOutput(te::AudioTrack& track, const TrackOutputSetting& output)
    {
        if (auto* destination = trackForID(output.track))
            track.getOutput().setOutputToTrack(destination);
        else
            track.getOutput().setOutputToDeviceID(output.device);
    }

    bool liveTrackStructure(te::AudioTrack& track, bool deleting) const
    {
        if (track.isFrozen(te::Track::anyFreeze) || !livePluginState(track.state)
            || (!drumMaster::isLane(track) && !track.getOutput().usesDefaultAudioOut()))
            return false;
        for (auto* plugin : track.pluginList)
            if (hasUnsupportedAutomation(*plugin))
                return false;
        for (auto* clip : track.getClips())
            if (!liveClipSupported(*clip) || cloneMembers(*clip).size() > 1 || clipLock::takeMember(*clip))
                return false;
        if (!deleting)
            return true;
        for (auto* other : te::getAudioTracks(*edit))
            if (other->getOutput().getDestinationTrack() == &track)
                return false;
        for (auto* input : edit->getAllInputDevices())
            if (input->owner.isTrackDevice() && input->getTargets().contains(track.itemID))
                return false;
        return !track.getWaveInputDevice().isEnabled() && !track.getMidiInputDevice().isEnabled();
    }

    TrackSnapshot snapshotTrack(te::AudioTrack& track)
    {
        if (editingStopped())
            track.flushStateToValueTree();
        TrackSnapshot snapshot { editingStopped() ? track.state.createCopy() : explicitSnapshot(track.state),
                                 trackOutput(track), {}, liveTrackStructure(track, false) };
        for (int i = 0; i < snapshot.state.getNumChildren(); ++i)
            clearCloneIdentity(snapshot.state.getChild(i), nullptr);
        for (auto device : edit->state.getChildWithName(te::IDs::INPUTDEVICES))
            for (auto assignment : device)
                if (assignment.hasType(te::IDs::INPUTDEVICEDESTINATION)
                    && te::EditItemID::fromProperty(assignment, te::IDs::targetID) == track.itemID)
                {
                    auto* input = engine.getDeviceManager().findInputDeviceForID(device[te::IDs::deviceID].toString());
                    snapshot.inputs.push_back({ device, assignment.createCopy(),
                        input ? std::optional{ input->getMonitorMode() } : std::nullopt });
                }
        return snapshot;
    }

    bool canAddTrack() const
    {
        auto tracks = visibleTracks();
        tracks.removeIf([](auto* track) { return drumMaster::isDrum(*track); });
        return edit && tracks.size() < maxTracks
            && te::getAllTracks(*edit).size() < engine.getEngineBehaviour().getEditLimits().maxNumTracks;
    }

    bool canPasteTrack() const
    {
        return actionTrack() && !drumMaster::isDrum(*actionTrack()) && trackClipboard
            && canAddTrack() && outputAvailable(trackClipboard->output);
    }

    void duplicateTrack(te::AudioTrack& track, bool includeClips)
    {
        auto snapshot = snapshotTrack(track);
        if (!includeClips)
            for (int i = snapshot.state.getNumChildren(); --i >= 0;)
                if (te::Clip::isClipState(snapshot.state.getChild(i)))
                    snapshot.state.removeChild(i, nullptr);
        for (auto& input : snapshot.inputs)
            input.assignment.setProperty(te::IDs::armed, false, nullptr);
        pasteTrack(track, snapshot);
    }

    void promptDuplicateTrack(te::AudioTrack& track)
    {
        const auto id = track.itemID;
        struct Prompt final : ju::DialogWindow
        {
            Prompt() : DialogWindow("Include clips?", ju::Colour(0xff193c57), true) {}
            void closeButtonPressed() override { exitModalState(0); }
        };
        ju::Component content;
        Prompt dialog;
        ju::TextButton yes("Yes"), no("No");
        content.setSize(300, 86);
        content.addAndMakeVisible(yes);
        content.addAndMakeVisible(no);
        yes.setBounds(24, 22, 118, 42);
        no.setBounds(158, 22, 118, 42);
        yes.onClick = [&] { dialog.exitModalState(1); };
        no.onClick = [&] { dialog.exitModalState(2); };
        dialog.setContentNonOwned(&content, true);
        dialog.centreAroundComponent(this, dialog.getWidth(), dialog.getHeight());
        const int result = dialog.runModalLoop();
        if ((result == 1 || result == 2) && canDispatch(UniversalAction::duplicate))
            if (auto* current = actionTrack(); current && current->itemID == id)
                duplicateTrack(*current, result == 1);
    }

    void pasteTrack(te::AudioTrack& anchor, const TrackSnapshot& snapshot)
    {
        if (!canChangeGraph() || (!editingStopped() && !snapshot.live))
            return;
        const auto devices = edit->state.getChildWithName(te::IDs::INPUTDEVICES);
        if (!snapshot.inputs.empty() && editingStopped())
            edit->getTransport().ensureContextAllocated();
        const auto instances = edit->getAllInputDevices();
        for (const auto& input : snapshot.inputs)
        {
            if (input.device.getParent() != devices || std::none_of(instances.begin(), instances.end(), [&](auto* instance) {
                    // Track-to-track input devices allow only one target.
                    return instance->state == input.device && !instance->owner.isTrackDevice() && !instance->isRecording()
                        && (editingStopped() || instance->owner.isEnabled())
                        && input.monitoring && instance->owner.getMonitorMode() == *input.monitoring;
                }))
            {
                report("Cannot duplicate the copied track's input assignment");
                return;
            }
        }

        auto parent = anchor.state.getParent();
        const auto insertIndex = parent.indexOf(anchor.state) + 1;
        if (!parent.isValid() || insertIndex <= 0)
            return;

        auto state = snapshot.state.createCopy();
        TakeCopies copies;
        for (auto child : state)
            copies.remap(child);
        te::EditItemID::IDMap remapped;
        te::EditItemID::remapIDs(state, nullptr, *edit, &remapped);
        const auto remapPluginLinks = [&](auto&& visit, ju::ValueTree node) -> void {
            const auto master = te::EditItemID::fromProperty(node, te::IDs::masterPluginID);
            if (const auto replacement = remapped.find(master); replacement != remapped.end())
                node.setProperty(te::IDs::masterPluginID, replacement->second, nullptr);
            for (auto child : node)
                visit(visit, child);
        };
        remapPluginLinks(remapPluginLinks, state);
        const auto id = te::EditItemID::fromID(state);
        const auto baseName = state[te::IDs::name].toString() + " Copy";
        auto name = baseName;
        const auto tracks = te::getAllTracks(*edit);
        for (int suffix = 2; std::any_of(tracks.begin(), tracks.end(), [&](auto* track) {
                 return track->getName().equalsIgnoreCase(name);
             }); ++suffix)
            name = baseName + " " + ju::String(suffix);
        state.setProperty(te::IDs::name, name, nullptr);
        // Track output numbers are positional. Resolve the saved target identity after insertion.
        auto device = state.getChildWithName(te::IDs::OUTPUTDEVICES).getChildWithName(te::IDs::DEVICE);
        if (device.isValid())
            device.setProperty(te::IDs::name, "", nullptr);

        auto& history = edit->getUndoManager();
        history.beginNewTransaction("Duplicate track");
        parent.addChild(state, insertIndex, &history);
        auto* duplicate = trackForID(id);
        if (!duplicate)
        {
            history.undoCurrentTransactionOnly();
            report("Could not duplicate the track");
            return;
        }
        setTrackOutput(*duplicate, snapshot.output);
        for (auto input : snapshot.inputs)
        {
            auto assignment = input.assignment.createCopy();
            assignment.setProperty(te::IDs::targetID, id, nullptr);
            input.device.addChild(assignment, -1, &history);
        }
        selectTrack(visibleTracks().indexOf(duplicate));
        revealTrack(selection);
        requestGraphRestart(*edit);
    }

    static ju::ValueTree copyEffectSettings(te::Plugin& plugin)
    {
        plugin.flushPluginStateToValueTree();
        auto state = plugin.state.createCopy();
        te::AutomationCurve::removeAllAutomationCurvesRecursively(state);
        state.removeChild(state.getChildWithName(te::IDs::MODIFIERASSIGNMENTS), nullptr);
        state.removeProperty(te::IDs::masterPluginID, nullptr);
        return state;
    }

    void copyInspectorSettings(te::AudioTrack& track)
    {
        TrackSettings settings { {}, trackOutput(track) };
        for (auto* plugin : track.pluginList)
            if (!audioRouting::isInternal(*plugin))
                settings.plugins.push_back(copyEffectSettings(*plugin));
        inspectorClipboard = std::move(settings);
    }

    struct TrackSettingsApply
    {
        te::AudioTrack* track;
        const TrackSettings* settings;
        std::vector<te::Plugin::Ptr> plugins;
        std::map<te::EditItemID, te::EditItemID> replacedPlugins;
        bool bus = false;

        bool editable(te::Plugin& plugin) const
        {
            return bus ? isBusSettingsPlugin(plugin) : !audioRouting::isInternal(plugin);
        }
    };

    bool canApplyInspectorSettings(te::AudioTrack& destination) const
    {
        if (!inspectorClipboard || !outputAvailable(inspectorClipboard->output)
            || destination.isFrozen(te::Track::anyFreeze))
            return false;
        auto* output = trackForID(inspectorClipboard->output.track);
        return !output || (output != &destination && !output->getOutput().feedsInto(&destination));
    }

    size_t pluginLimit(const te::PluginList& list) const
    {
        const auto limits = engine.getEngineBehaviour().getEditLimits();
        return static_cast<size_t>(list.getOwnerTrack() ? limits.maxPluginsOnTrack : limits.maxNumMasterPlugins);
    }

    static bool acceptsPlugin(te::AudioTrack* track, te::Plugin& plugin)
    {
        return !plugin.isMissing() && (track ? track->canContainPlugin(&plugin) : plugin.canBeAddedToMaster());
    }

    ju::Result reconstructPlugins(const std::vector<ju::ValueTree>& snapshots, te::AudioTrack* track, bool bus,
                                  std::vector<te::Plugin::Ptr>& prepared, te::EditItemID::IDMap* ids = nullptr)
    {
        for (const auto& snapshot : snapshots)
        {
            auto state = snapshot.createCopy();
            te::EditItemID::remapIDs(state, nullptr, *edit, ids);
            auto plugin = edit->getPluginCache().getOrCreatePluginFor(state);
            if (!plugin || !acceptsPlugin(track, *plugin) || (bus && !isBusSettingsPlugin(*plugin)))
                return ju::Result::fail("Could not paste effect");
            const auto sidechain = plugin->getSidechainSourceID();
            if (sidechain.isValid() && (bus || !track || !trackForID(sidechain) || sidechain == track->itemID))
                return ju::Result::fail("Copied effect has an unavailable sidechain");
            prepared.push_back(plugin);
        }
        return ju::Result::ok();
    }

    bool prepareTrackPlugins(TrackSettingsApply& item)
    {
        auto& oldPlugins = item.track ? item.track->pluginList : edit->getMasterPluginList();
        if ((item.track && item.track->isFrozen(te::Track::anyFreeze))
            || item.settings->plugins.size() + std::count_if(oldPlugins.begin(), oldPlugins.end(),
                   [&](auto* plugin) { return !item.editable(*plugin); }) > pluginLimit(oldPlugins))
            return false;

        // Settings share one ID map across the chain. Clipboard inserts are independent copies.
        te::EditItemID::IDMap ids;
        if (reconstructPlugins(item.settings->plugins, item.track, item.bus, item.plugins, &ids).failed())
            return false;

        for (int index = 0; index < oldPlugins.size(); ++index)
        {
            auto* old = oldPlugins[index];
            if (!item.editable(*old))
                continue;
            const auto matches = [old, &item](te::Plugin* candidate) {
                return item.editable(*candidate) && old->getPluginType() == candidate->getPluginType()
                    && old->getIdentifierString() == candidate->getIdentifierString();
            };
            const auto before = std::count_if(oldPlugins.begin(), oldPlugins.begin() + index, matches);
            const auto count = std::count_if(oldPlugins.begin(), oldPlugins.end(), matches);
            std::vector<te::Plugin*> candidates;
            for (const auto& plugin : item.plugins)
                if (matches(plugin.get()))
                    candidates.push_back(plugin.get());
            // Repeated effects are paired by occurrence only when the pairing is unambiguous.
            auto* replacement = candidates.size() == static_cast<size_t>(count) ? candidates[size_t(before)] : nullptr;
            auto state = replacement ? replacement->state : ju::ValueTree{};

            // Parameter IDs and ranges must agree before carrying automation into a new effect.
            for (auto child : old->state)
            {
                if (child.hasType(te::IDs::AUTOMATIONCURVE))
                {
                    const auto parameters = old->getAutomatableParameters();
                    const auto previous = std::find_if(parameters.begin(), parameters.end(),
                        [&child](const auto* parameter) { return parameter->getCurve().state == child; });
                    if (previous == parameters.end() || !replacement)
                        return false;
                    auto next = replacement->getAutomatableParameterByID((*previous)->paramID);
                    if (!next || (*previous)->getValueRange() != next->getValueRange())
                        return false;
                    auto curve = child.createCopy();
                    // Tracktion's child-added listener uses the name to bind a replacement curve.
                    curve.setProperty(te::IDs::name, next->paramID, nullptr);
                    state.addChild(curve, -1, nullptr);
                    next->curveHasChanged();
                }
                if (child.hasType(te::IDs::MODIFIERASSIGNMENTS) && child.getNumChildren() > 0)
                {
                    for (auto assignment : child)
                        if (!replacement || !replacement->getAutomatableParameterByID(assignment[te::IDs::paramID].toString()))
                            return false;
                    state.getOrCreateChildWithName(te::IDs::MODIFIERASSIGNMENTS, nullptr)
                        .copyPropertiesAndChildrenFrom(child, nullptr);
                }
            }
            for (auto* track : te::getAllTracks(*edit))
            {
                if (te::EditItemID::fromProperty(track->state, te::IDs::currentAutoParamPluginID) != old->itemID)
                    continue;
                if (!replacement || !replacement->getAutomatableParameterByID(track->state[te::IDs::currentAutoParamTag].toString()))
                    return false;
                item.replacedPlugins.emplace(old->itemID, replacement->itemID);
            }
        }
        return true;
    }

    bool inspectorOutputWouldFeedBack(te::AudioTrack& track) const
    {
        const auto target = inspectorClipboard->output.track;
        if (!target.isValid())
            return false;

        std::map<te::EditItemID, std::vector<te::EditItemID>> inputEdges;
        for (auto device : edit->state.getChildWithName(te::IDs::INPUTDEVICES))
        {
            const auto source = te::EditItemID::fromProperty(device, te::IDs::sourceTrack);
            if (source.isValid())
                for (auto assignment : device)
                    if (assignment.hasType(te::IDs::INPUTDEVICEDESTINATION))
                        inputEdges[source].push_back(te::EditItemID::fromProperty(assignment, te::IDs::targetID));
        }

        std::vector<te::EditItemID> remaining { target };
        std::set<te::EditItemID> seen;
        while (!remaining.empty())
        {
            const auto id = remaining.back();
            remaining.pop_back();
            if (id == track.itemID)
                return true;
            if (!seen.insert(id).second)
                continue;
            if (auto* downstream = trackForID(id))
                if (auto* output = downstream->getOutput().getDestinationTrack())
                    remaining.push_back(output->itemID);
            if (const auto edges = inputEdges.find(id); edges != inputEdges.end())
                remaining.insert(remaining.end(), edges->second.begin(), edges->second.end());
        }
        return false;
    }

    // The caller opens one transaction for the entire edit, including any removals.
    bool insertPreparedPlugins(te::PluginList& list, int index, std::span<const te::Plugin::Ptr> plugins)
    {
        for (const auto& plugin : plugins)
            if (!list.insertPlugin(plugin->state, index++))
            {
                auto& undo = edit->getUndoManager();
                undo.undoCurrentTransactionOnly();
                undo.beginNewTransaction();
                return false;
            }
        return true;
    }

    bool beginPluginInsertion(te::PluginList& list, int index, std::span<const te::Plugin::Ptr> plugins,
                              const ju::String& name, const ju::String& failure)
    {
        auto* track = list.getOwnerTrack();
        if (!canChangePlugins(&list) || (track && track->isFrozen(te::Track::anyFreeze)))
            return false;
        if (!editingStopped())
            for (const auto& plugin : plugins)
                if (!plugin || !livePluginState(plugin->state))
                    return false;
        if (!plugins.empty() && list.size() + plugins.size() > pluginLimit(list))
        {
            report("Plugin limit reached");
            return false;
        }
        edit->getUndoManager().beginNewTransaction(name);
        if (insertPreparedPlugins(list, index, plugins))
            return true;
        report(failure);
        return false;
    }

    void finishPluginEdit(bool restartGraph = false)
    {
        edit->getUndoManager().beginNewTransaction();
        edit->markAsChanged();
        if (restartGraph)
            requestGraphRestart(*edit);
        updateControls();
    }

    bool applyPluginSettings(TrackSettingsApply& item, te::VolumeAndPanPlugin* volume = nullptr)
    {
        if (!prepareTrackPlugins(item))
        {
            report(item.bus ? "Bus settings are incompatible with the selected bus"
                            : "Track settings are incompatible with the selected track");
            return false;
        }
        auto& list = item.track ? item.track->pluginList : edit->getMasterPluginList();
        edit->getUndoManager().beginNewTransaction(item.bus ? "Apply bus settings" : "Apply track settings");
        for (auto* plugin : list.getPlugins())
            if (item.editable(*plugin))
                plugin->removeFromParent();
        if (!insertPreparedPlugins(list, item.bus ? audioInsertIndex(list, volume) : 0, item.plugins))
        {
            if (!item.bus)
                requestGraphRestart(*edit);
            report(item.bus ? "Could not apply bus settings" : "Could not apply track settings");
            return false;
        }
        updateInspectorAutomationReferences(item);
        return true;
    }

    void applyInspectorSettings(te::AudioTrack& track)
    {
        TrackSettingsApply item { &track, &*inspectorClipboard, {}, {} };
        if (inspectorOutputWouldFeedBack(track))
            return report("Track settings are incompatible with the selected track");
        if (!applyPluginSettings(item))
            return;
        setTrackOutput(track, item.settings->output);
        requestGraphRestart(*edit);
    }

    void updateInspectorAutomationReferences(const TrackSettingsApply& item)
    {
        auto& history = edit->getUndoManager();
        for (auto* lane : te::getAllTracks(*edit))
        {
            auto state = lane->state;
            const auto id = te::EditItemID::fromProperty(state, te::IDs::currentAutoParamPluginID);
            if (const auto replacement = item.replacedPlugins.find(id); replacement != item.replacedPlugins.end())
                state.setProperty(te::IDs::currentAutoParamPluginID, replacement->second, &history);
        }
    }

    void useInspectorSettings(bool apply)
    {
        if (panels.mixerOpen)
            return useBusSettings(apply);
        auto* track = actionTrack();
        if (!editingStopped() || !panels.inspectorOpen || inspectorContext != EditingArea::tracks || !track)
            return;
        actionSelection.requestedArea = EditingArea::inspector;
        if (!apply)
            copyInspectorSettings(*track);
        else if (canApplyInspectorSettings(*track))
            applyInspectorSettings(*track);
        updateControls();
    }

    static std::optional<PianoRoll::Action> noteAction(UniversalAction action)
    {
        using UAT = UniversalAction;
        using Note = PianoRoll::Action;
        switch (action)
        {
            case UAT::cut: return Note::cut;
            case UAT::remove: return Note::remove;
            case UAT::copy: return Note::copy;
            case UAT::paste: return Note::paste;
            case UAT::up: return Note::up;
            case UAT::down: return Note::down;
            case UAT::left: return Note::left;
            case UAT::right: return Note::right;
            case UAT::startMinus: return Note::startMinus;
            case UAT::startPlus: return Note::startPlus;
            case UAT::endMinus: return Note::endMinus;
            case UAT::endPlus: return Note::endPlus;
            default: return {};
        }
    }

    bool pianoRollHasFocus() const
    {
        return pianoRoll.isVisible() && activeEditingArea() == EditingArea::window;
    }

    #include "ClipGlue.inc"

    bool canDispatch(UniversalAction action) const
    {
        return autoEditing ? automationEditor.canApply(action) : canDispatch(action, activeEditingArea());
    }

    bool canDispatch(UniversalAction action, EditingArea area) const
    {
        using Action = UniversalAction;
        const bool playbackCopy = action == Action::copy && transportPhase() == TransportPhase::playback;
        if (!canEditClips() && !editingStopped())
            return false;
        if (area == EditingArea::tracks)
        {
            if (!canChangeGraph())
                return false;
            auto* track = actionTrack();
            if (action == Action::up || action == Action::down)
                return trackMoveNeighbor(track, action);
            // The Mixer permits reordering, never editing the hidden arrangement.
            if (panels.mixerOpen)
                return false;
            if (!editingStopped())
            {
                if (action == Action::paste)
                    return canPasteTrack() && trackClipboard->live;
                if (!track || !liveTrackStructure(*track, action == Action::remove))
                    return false;
            }
            if (action == Action::duplicate)
                return track && (drumMaster::isDrum(*track) ? canDuplicateDrumLane(*track)
                    : canAddTrack() && trackType(*track) != TrackType::invalid && outputAvailable(trackOutput(*track)));
            if (action == Action::copy)
                return track && !drumMaster::isDrum(*track) && trackType(*track) != TrackType::invalid;
            if (action == Action::remove)
                return track && !drumMaster::isMaster(*track)
                    && clipLock::unlocked(track->getClips());
            return action == Action::paste && canPasteTrack();
        }
        if (panels.mixerOpen && (!busInspectorOpen || area != EditingArea::inspector))
            return false;
        if (area == EditingArea::window && pianoRoll.isVisible())
        {
            const auto note = noteAction(action);
            return note && pianoRoll.canApply(*note);
        }
        if (area == EditingArea::window && drumEditor.isVisible() && selectedDrumPattern())
            return canDispatchDrumEdit(action);
        if (area == EditingArea::inspector)
        {
            if (action != Action::copy && action != Action::paste && action != Action::remove)
                return false;
            const auto target = resolveInspectorChannel();
            return canEditInspectorEffect(action, target, inspectorEffectsList(target));
        }
        if (area != EditingArea::timeline)
            return false;
        if (action == Action::paste)
            return !pastePlan().empty();
        const auto clips = selectedClips();
        if (playbackCopy)
            return !clips.empty() && std::all_of(clips.begin(), clips.end(),
                [this](auto* clip) { return canCopyPlayingClip(*clip); });
        if (!editingStopped() && !std::all_of(clips.begin(), clips.end(), [](auto* clip) {
                return liveClipSupported(*clip);
            }))
            return false;
        if (action == Action::split || action == Action::trim)
            return modifyRange(action).has_value();
        if (action == Action::glue)
            return canGlue(clips);
        if (action == Action::duplicate || action == Action::clone)
        {
            if (action == Action::duplicate && !clips.empty() && clipLock::takeMember(*clips.front()))
                return !duplicateTakePlan(clips).empty();
            if (clips.size() != 1 || !ordinaryClip(*clips.front()))
                return false;
            auto& clip = *clips.front();
            if (action == Action::clone && canUnclone(clip))
                return true;
            auto* track = dynamic_cast<te::AudioTrack*>(clip.getTrack());
            return editCursor >= te::TimePosition{} && editCursor < te::Edit::getMaximumEditEnd()
                && destinationAvailable(track, 1);
        }
        if ((action == Action::remove || action == Action::cut) && !clipLock::unlocked(clips))
            return false;
        if (action == Action::remove)
            return !clips.empty();
        if (action == Action::copy || action == Action::cut)
            return !clips.empty() && std::all_of(clips.begin(), clips.end(), [](auto* clip) {
                return ordinaryClip(*clip) || clipLock::takeMember(*clip);
            });
        if (action == Action::startMinus || action == Action::startPlus
            || action == Action::endMinus || action == Action::endPlus)
            return clips.size() == 1 && !clipChanges(action, clips).empty();
        return !clipChanges(action, clips).empty();
    }

    void deleteSelection(bool tracks, bool cutting)
    {
        auto* project = edit.get();
        const auto area = tracks ? EditingArea::tracks : EditingArea::timeline;
        const auto id = actionSelection.singleTrack();
        const auto ids = actionSelection.clips;
        const auto clips = tracks ? std::vector<te::Clip*>{} : selectedClips();
        const bool missing = std::any_of(clips.begin(), clips.end(), [](auto* clip) { return missingWave(clip); });
        if ((tracks || missing) && !ju::AlertWindow::showOkCancelBox(ju::MessageBoxIconType::WarningIcon,
                tracks ? "Delete track?" : "Remove missing audio?",
                tracks ? "Remove the selected track and its contents from the project?"
                       : "The selection includes missing audio. Remove the selected clips from the project?",
                cutting ? "Cut Clips" : "Delete", "Cancel", this))
            return;
        const auto action = cutting ? UniversalAction::cut : UniversalAction::remove;
        if (edit.get() != project || activeEditingArea() != area
            || (tracks ? actionSelection.singleTrack() != id : actionSelection.clips != ids) || !canDispatch(action))
            return;
        if (cutting && !snapshotClips(selectedClips()))
            return;

        edit->getUndoManager().beginNewTransaction(tracks ? "Delete track" : cutting ? "Cut clips" : "Delete clips");
        if (tracks)
        {
            const auto* primary = trackAt(selection);
            const auto primaryID = primary ? primary->itemID : te::EditItemID{};
            auto& removing = *actionTrack();
            if (!editingStopped())
            {
#if SIMPLEDAW_ENABLE_SOUNDFONT
                if (removing.state.hasProperty("simpleDawSoundFontFile"))
                {
                    removing.soundFontDisplay->stopGeneration.fetch_add(1, std::memory_order_relaxed);
                    invalidateFontRequest(removing);
                }
#endif
                if (auto* sampler = drumMaster::sampler(removing))
                    sampler->midiPanic();
            }
            edit->deleteTrack(&removing);
            selection = visibleTracks().indexOf(trackForID(primaryID));
            actionSelection.tracks.clear();
        }
        else
        {
            for (auto* clip : selectedClips())
                clip->removeFromParent();
            actionSelection.clips.clear();
        }
        requestGraphRestart(*edit);
    }

    ju::String incompatiblePlacement(UniversalAction action) const
    {
        using Action = UniversalAction;
        ju::String reason;
        if (!autoEditing && canEditTimeline() && !panels.mixerOpen)
        {
            if (action == Action::paste)
                pastePlan(&reason);
            if (action == Action::up || action == Action::down)
                clipChanges(action, selectedClips(), &reason);
        }
        return reason;
    }

    std::optional<te::TimeRange> modifyRange(UniversalAction action) const
    {
        auto* clip = selectedClip();
        auto* track = clip ? dynamic_cast<te::AudioTrack*>(clip->getTrack()) : nullptr;
        if (!clip || clipLock::locked(*clip) || !ordinaryClip(*clip) || cloneMembers(*clip).size() > 1
            || !destinationAvailable(track, action == UniversalAction::split ? 1 : 0))
            return {};
        const auto original = clip->getPosition().time;
        if (action == UniversalAction::split)
        {
            const auto cursor = te::TimePosition::fromSeconds(snapSeconds(editCursor.inSeconds()));
            const auto margin = te::TimeDuration::fromSeconds(0.001);
            if (cursor > original.getStart() + margin && cursor < original.getEnd() - margin)
                return te::TimeRange(original.getStart(), cursor);
        }
        else if (timeSelection)
        {
            const auto start = std::max(original.getStart(), timeSelection->getStart());
            const auto end = std::min(original.getEnd(), timeSelection->getEnd());
            if (start < end)
                return te::TimeRange(start, end);
        }
        return {};
    }

    void dispatchAction(UniversalAction action)
    {
        using Action = UniversalAction;
        if (autoEditing)
            return automationEditor.apply(action);
        const auto area = activeEditingArea();
        if (!canDispatch(action, area))
        {
            if (auto reason = incompatiblePlacement(action); reason.isNotEmpty())
                warnPlacement(reason);
            return;
        }
        if (area == EditingArea::window)
        {
            if (pianoRoll.isVisible())
                pianoRoll.apply(*noteAction(action));
            else
                dispatchDrumEdit(action);
            return;
        }
        if (area == EditingArea::inspector)
            return editInspectorEffect(action);
        const bool tracks = area == EditingArea::tracks;
        auto& history = edit->getUndoManager();
        if (action == Action::duplicate || action == Action::clone)
        {
            if (!tracks)
            {
                auto* clip = selectedClip();
                if (clipLock::takeMember(*clip))
                {
                    const auto clips = selectedClips();
                    for (auto* member : clips)
                        member->flushStateToValueTree();
                    pasteClips(duplicateTakePlan(clips), true);
                }
                else if (action == Action::clone && canUnclone(*clip))
                    uncloneClip(clip);
                else
                    copyTimelineClip(clip, action == Action::clone);
            }
            else
            {
                auto& track = *actionTrack();
                if (drumMaster::isLane(track))
                    duplicateDrumLane(track);
                else
                    promptDuplicateTrack(track);
            }
        }
        else if (action == Action::remove || action == Action::cut)
            deleteSelection(tracks, action == Action::cut);
        else if (action == Action::copy)
        {
            if (tracks)
                trackClipboard = snapshotTrack(*actionTrack());
            else
                snapshotClips(selectedClips());
        }
        else if (action == Action::paste)
        {
            if (tracks)
                pasteTrack(*actionTrack(), *trackClipboard);
            else
                pasteClips(pastePlan());
        }
        else if (action == Action::glue)
            glueClips(selectedClips());
        else if (action == Action::split || action == Action::trim)
        {
            auto* clip = selectedClip();
            const auto range = *modifyRange(action);
            if (action == Action::trim && range == clip->getPosition().time)
                return;
            history.beginNewTransaction(action == Action::split ? "Split clip" : "Trim clip");
            if (action == Action::split)
            {
                if (auto* right = static_cast<te::AudioTrack*>(clip->getTrack())->splitClip(*clip, range.getEnd()))
                    actionSelection.setClips({ clip->itemID, right->itemID });
                else
                    history.undoCurrentTransactionOnly();
            }
            else
            {
                const bool crossfade = settings.getBoolValue("autoCrossfade", false);
                const auto before = crossfade ? crossingEdges({ clip->itemID }) : std::vector<FadePair>{};
                const auto old = clip->getPosition();
                clip->setPosition({ range, old.getOffset() + (range.getStart() - old.getStart()) });
                if (auto* audio = dynamic_cast<te::AudioClipBase*>(clip); audio && !audio->isLooping())
                {
                    audio->setFadeIn(std::min(audio->getFadeIn(), range.getLength()));
                    audio->setFadeOut(std::min(audio->getFadeOut(), range.getLength() - audio->getFadeIn()));
                    if (crossfade)
                        adjustCrossfades(before, crossingEdges({ clip->itemID }));
                }
            }
            history.beginNewTransaction();
            requestGraphRestart(*edit);
        }
        else if (tracks)
        {
            auto* track = actionTrack();
            auto* neighbor = trackMoveNeighbor(track, action);
            auto parent = track->state.getParent();
            history.beginNewTransaction(drumMaster::isLane(*track) ? "Reorder drum lane" : "Reorder track");
            parent.moveChild(parent.indexOf(track->state), parent.indexOf(neighbor->state), &history);
            selection = visibleTracks().indexOf(track);
        }
        else
        {
            const auto changes = clipChanges(action, selectedClips());
            const bool moving = action == Action::up || action == Action::down || action == Action::left || action == Action::right;
            const auto count = static_cast<int>(changes.size());
            const auto items = count == 1 ? ju::String(" clip") : " " + ju::String(count) + " clips";
            applyClipChanges(changes, (moving ? "Move" : "Resize") + items);
        }
        updateControls();
    }

    bool canClearTimeSelection() const
    {
        return !autoEditing && canNavigateTimeline() && activeEditingArea() == EditingArea::timeline
            && timeSelection.has_value() && actionSelection.clips.empty();
    }

    void clearTimeSelection()
    {
        if (!canNavigateTimeline())
            return;
        timeSelection.reset();
        auto& transport = edit->getTransport();
        transport.looping = false;
        transport.setLoopRange({});
        edit->markAsChanged();
        report("Time selection cleared");
        updateControls();
    }

    static ju::StringArray unavailablePlugins(te::Edit& target)
    {
        ju::StringArray result;
        for (auto* plugin : te::getAllPlugins(target, true))
            if (auto* external = dynamic_cast<te::ExternalPlugin*>(plugin); external && external->isMissing())
            {
                const auto* track = external->getOwnerTrack();
                result.add((track ? track->getName() : ju::String("Master")) + " / " + external->getName());
            }
        return result;
    }

    void warnUnavailablePlugins()
    {
        const auto missing = unavailablePlugins(*edit);
        if (missing.isEmpty())
            return;
        report(ju::String(missing.size()) + " unavailable plugin(s). Project references retained.");
        ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::WarningIcon, "Unavailable plugins",
            "These plugins could not be loaded. Their saved references and settings remain in the project.\n\n"
                + missing.joinIntoString("\n"));
    }

    inline static const ju::Identifier inspectorEQProperty { "simpleDawBuiltInEQ" };

    static te::EqualiserPlugin* channelEQ(te::PluginList* list)
    {
        if (list)
            for (auto* plugin : *list)
                if (static_cast<bool>(plugin->state.getProperty(inspectorEQProperty, false)))
                    return dynamic_cast<te::EqualiserPlugin*>(plugin);
        return nullptr;
    }

    static te::EqualiserPlugin* trackEQ(te::AudioTrack* track)
    {
        return channelEQ(track ? &track->pluginList : nullptr);
    }

    void setInspectorEQ(size_t band)
    {
        changeInspectorParameter(inspectorEQ[band], panels.mixerOpen ? "Bus EQ" : "Track EQ");
        updateControls();
    }

    static constexpr double trackEQMin = -12.0, trackEQMax = 12.0;

    void setChannelEQ(te::PluginList& list, te::VolumeAndPanPlugin* volume, size_t band, float gain)
    {
        auto* eq = channelEQ(&list);
        if (!mixerLive() || (!eq && (!ordinaryTransport() || gain == 0.0f)))
            return;
        if (!eq)
        {
            auto plugin = createBuiltIn<te::EqualiserPlugin>(*edit);
            eq = dynamic_cast<te::EqualiserPlugin*>(plugin.get());
            if (!eq)
                return;
            eq->state.setProperty(inspectorEQProperty, true, nullptr);
            eq->getAutomatableParameterByID(eqFrequencyIDs[0])->setParameter(100.0f, ju::sendNotification);
            eq->getAutomatableParameterByID(eqFrequencyIDs[1])->setParameter(1000.0f, ju::sendNotification);
            eq->getAutomatableParameterByID(eqFrequencyIDs[2])->setParameter(10000.0f, ju::sendNotification);
            if (!list.insertPlugin(plugin->state, audioInsertIndex(list, volume)))
                return;
        }
        if (auto parameter = eq->getAutomatableParameterByID(eqGainIDs[band]))
            parameter->setParameter(gain, ju::sendNotification);
        edit->markAsChanged();
    }

    enum class InstrumentKind { none = 1, fourOsc, soundFont, external };

    static te::Plugin* trackSynth(te::AudioTrack& track)
    {
        for (auto* plugin : track.pluginList)
            if (plugin->isSynth())
                return plugin;
        return nullptr;
    }

    static InstrumentKind instrumentKind(te::AudioTrack& track)
    {
        if (track.state.hasProperty("simpleDawSoundFontFile"))
            return InstrumentKind::soundFont;
        if (auto* synth = trackSynth(track))
            return dynamic_cast<te::FourOscPlugin*>(synth) ? InstrumentKind::fourOsc : InstrumentKind::external;
        return InstrumentKind::none;
    }

    bool openExternalPluginEditor(te::ExternalPlugin& plugin)
    {
        if (!ordinaryTransport())
            return false;
        if (plugin.isVST3())
        {
            plugin.showWindowExplicitly();
            if (plugin.windowState->isWindowShowing())
                return true;
        }
        report("Original editor is unavailable for " + plugin.getName());
        return false;
    }

    #include "BrowserWorkspace.inc"

    void selectTrackInstrument(te::AudioTrack& track, InstrumentKind next,
                               const ju::PluginDescription* external = nullptr)
    {
        const EffectTiming timing(diagnostics, DiagnosticRecorder::effects, "Select track instrument");
        if (diagnostics.enabled(DiagnosticRecorder::effects))
            timing.detail = " destination=" + track.getName() + " instrument="
                + (external ? external->name + " [" + external->pluginFormatName + "]"
                            : ju::String(next == InstrumentKind::fourOsc ? "4OSC [native]"
                                : next == InstrumentKind::soundFont ? "SoundFont" : "None"));
        const auto previous = instrumentKind(track);
        if (!canChangePlugins(&track.pluginList)
            || (!editingStopped() && (!track.getOutput().usesDefaultAudioOut() || external
                                      || next == InstrumentKind::external || next == InstrumentKind::fourOsc))
            || (previous == next && !external) || (next == InstrumentKind::external && !external)
            || drumMaster::isDrum(track) || trackType(track) != TrackType::midi)
            return;
        te::Plugin::Ptr previousSynth { trackSynth(track) };
        te::Plugin::Ptr replacement;
        if (external)
        {
            replacement = loadBrowserPlugin(*external, &track, pluginBrowser::Mode::instrument);
            const auto target = resolveInspectorChannel();
            if (!editingStopped() || !replacement || target.track != &track || !browserDestination(target, true))
                return;
        }
        else if (next == InstrumentKind::fourOsc)
            replacement = createBuiltIn<te::FourOscPlugin>(*edit, true);
        if ((external || next == InstrumentKind::fourOsc) && (!replacement || !acceptsPlugin(&track, *replacement)))
            return report("Could not insert instrument");
        if (!beginPluginInsertion(track.pluginList, 0, { &replacement, replacement ? 1u : 0u },
                                  "Select track instrument", "Could not insert instrument"))
            return;
        auto& undo = edit->getUndoManager();
        closeSoundFontEditor();
        if (previousSynth)
            previousSynth->deleteFromParent();
        if (previous == InstrumentKind::soundFont)
        {
#if SIMPLEDAW_ENABLE_SOUNDFONT
            track.soundFontDisplay->stopGeneration.fetch_add(1, std::memory_order_relaxed);
            invalidateFontRequest(track);
#endif
            track.state.removeProperty("simpleDawSoundFontFile", &undo);
        }
#if SIMPLEDAW_ENABLE_SOUNDFONT
        if (next == InstrumentKind::soundFont)
        {
            track.state.setProperty("simpleDawSoundFontFile", ju::String(), &undo);
            for (const auto* key : {"simpleDawSoundFontRelative", "simpleDawSoundFontSHA256",
                                    "simpleDawSoundFontBank", "simpleDawSoundFontProgram", "simpleDawSoundFontCategory"})
                track.state.removeProperty(key, &undo);
            invalidateFontRequest(track);
        }
#endif
        finishPluginEdit(true);
    }

#if SIMPLEDAW_ENABLE_SOUNDFONT
    static void invalidateFontRequest(te::AudioTrack& track)
    {
        auto& display = *track.soundFontDisplay;
        const ju::ScopedLock lock(display.requestLock);
        const auto ticket = display.request.fetch_add(1, std::memory_order_acq_rel) + 1;
        display.failed.store(ticket, std::memory_order_release);
        display.verifiedFile = ju::File{};
        display.fingerprint.clear();
    }

    struct FontMetadata
    {
        simpleDaw::SoundFontStamp stamp;
        std::vector<simpleDaw::SoundFontPreset> presets;
    };
    struct FontEditorRequest
    {
        te::EditItemID id, selectionAtOpen;
        ju::String path, relative, expected;
        ju::File root;
        uint32_t generation = 0;
        FontMetadata result;
        std::atomic<bool> ready { false };
    };
    std::shared_ptr<FontMetadata> fontMetadata;
    std::shared_ptr<FontEditorRequest> pendingFontEditor;

    void finishFontEditor()
    {
        if (!pendingFontEditor || !pendingFontEditor->ready.load(std::memory_order_acquire))
            return;
        auto request = std::move(pendingFontEditor);
        auto* target = edit ? trackForID(request->id) : nullptr;
        if (!ordinaryTransport() || !target || instrumentKind(*target) != InstrumentKind::soundFont
            || request->selectionAtOpen != actionSelection.singleTrack()
            || request->root != configuredFolder(DefaultFolder::soundFonts)
            || request->generation != target->soundFontDisplay->request.load()
            || request->path != target->state.getProperty("simpleDawSoundFontFile").toString()
            || request->relative != target->state.getProperty("simpleDawSoundFontRelative").toString()
            || request->expected != target->state.getProperty("simpleDawSoundFontSHA256").toString())
            return;
        if (request->result.stamp != simpleDaw::SoundFontStamp::read(request->result.stamp.file))
            return report("SoundFont changed during preparation. Open the editor again.");
        openSoundFontEditor(*target, &request->result);
    }

    void openSoundFontEditor(te::AudioTrack& track, const FontMetadata* prepared = nullptr)
    {
        if (!ordinaryTransport() || instrumentKind(track) != InstrumentKind::soundFont)
            return;
        WorkMonitor::Operation operation(monitor, "Opening SoundFont");
        const EffectTiming timing(diagnostics, DiagnosticRecorder::effects, "SoundFont editor and library resolution");
        if (diagnostics.enabled(DiagnosticRecorder::effects))
            timing.detail = " destination=" + track.getName();
        if (!prepared && engine.getDeviceManager().deviceManager.getCurrentAudioDevice())
        {
            const DiagnosticRecorder::Scope context(diagnostics, DiagnosticRecorder::engine,
                                                    "SoundFont editor playback context");
            edit->getTransport().ensureContextAllocated();
        }

        constexpr std::array properties {"simpleDawSoundFontGain", "simpleDawSoundFontAttack",
            "simpleDawSoundFontRelease", "simpleDawSoundFontCutoff", "simpleDawSoundFontResonance",
            "simpleDawSoundFontVelocity", "simpleDawSoundFontBend"};
        const auto trackID = track.itemID;
        const auto* project = edit.get();
        const auto safe = ju::Component::SafePointer<MainGui>(this);
        const auto resolveTrack = [safe, project, trackID] () -> te::AudioTrack* {
            auto* current = safe && safe->edit.get() == project && safe->ordinaryTransport()
                ? safe->trackForID(trackID) : nullptr;
            return current && instrumentKind(*current) == InstrumentKind::soundFont ? current : nullptr;
        };
        auto values = simpleDaw::SoundFontEditor::defaults;
        for (std::size_t i = 0; i < values.size(); ++i)
            values[i] = static_cast<double>(track.state.getProperty(properties[i], values[i]));
        const auto path = track.state.getProperty("simpleDawSoundFontFile").toString();
        const auto libraryRoot = configuredFolder(DefaultFolder::soundFonts);
        const auto relative = track.state.getProperty("simpleDawSoundFontRelative").toString();
        const auto expected = track.state.getProperty("simpleDawSoundFontSHA256").toString();
        pendingFontEditor.reset();
        if (!prepared && (path.isNotEmpty() || relative.isNotEmpty()))
        {
            closeSoundFontEditor();
            hideEffectsEditor();
            hidePianoRoll();
            hideDrumEditor();
            auto request = std::make_shared<FontEditorRequest>();
            pendingFontEditor = request;
            request->id = trackID;
            request->selectionAtOpen = actionSelection.singleTrack();
            request->path = path;
            request->root = libraryRoot;
            request->relative = relative;
            request->expected = expected;
            request->generation = track.soundFontDisplay->request.load();
            fontWorker.addJob([weak = std::weak_ptr<FontEditorRequest>(request), cache = fontMetadata,
                               hash = edit->simpleDawSoundFontHash,
                               enabled = edit->simpleDawSoundFontDiagnosticsEnabled,
                               log = edit->simpleDawSoundFontReporter] {
                const auto request = weak.lock();
                if (!request)
                    return;
                const bool trace = enabled && enabled();
                const auto start = trace ? ju::Time::getMillisecondCounterHiRes() : 0;
                simpleDaw::SoundFontStamp verified;
                const auto file = simpleDaw::resolveSoundFontLibrary(request->root, request->relative,
                    request->path, request->expected, [&](const ju::File& candidate) {
                        verified = simpleDaw::SoundFontStamp::read(candidate);
                        return hash(candidate);
                    });
                const auto stamp = simpleDaw::SoundFontStamp::read(file);
                if (stamp.bytes >= 0 && request->expected.isNotEmpty() && stamp != verified)
                {
                    request->ready.store(true, std::memory_order_release);
                    return;
                }
                if (stamp.bytes >= 0 && stamp != cache->stamp)
                {
                    const auto readStart = trace ? ju::Time::getMillisecondCounterHiRes() : 0;
                    auto presets = simpleDaw::readSoundFontPresets(file);
                    if (trace)
                        log("SoundFont worker preset headers file=" + file.getFileName(),
                            ju::Time::getMillisecondCounterHiRes() - readStart);
                    if (stamp == simpleDaw::SoundFontStamp::read(file))
                        *cache = {stamp, std::move(presets)};
                }
                else if (trace && stamp.bytes >= 0)
                    log("SoundFont worker preset cache hit file=" + file.getFileName(), -1);
                if (stamp.bytes >= 0 && stamp == cache->stamp)
                    request->result = *cache;
                if (trace)
                    log("SoundFont editor worker resolution completed file=" + file.getFileName(),
                        ju::Time::getMillisecondCounterHiRes() - start);
                request->ready.store(true, std::memory_order_release);
            });
            return;
        }
        const auto file = prepared ? prepared->stamp.file : ju::File{};
        const DiagnosticRecorder::Scope widgets(diagnostics, DiagnosticRecorder::effects, "SoundFont editor GUI construction");

        auto editor = std::make_unique<simpleDaw::SoundFontEditor>(
            monitor, libraryRoot, resourceRoot().getChildFile("Presets").getChildFile("SoundFont Player.xml"), file,
            static_cast<int>(track.state.getProperty("simpleDawSoundFontBank", -1)),
            static_cast<int>(track.state.getProperty("simpleDawSoundFontProgram", -1)), values,
            track.soundFontDisplay, path.isNotEmpty() && file == ju::File(),
            [resolveTrack, libraryRoot](const ju::File& selected, const simpleDaw::SoundFontPreset& instrument) {
                auto* target = resolveTrack();
                if (!target || instrumentKind(*target) != InstrumentKind::soundFont || !selected.existsAsFile())
                    return false;
                auto& undo = target->edit.getUndoManager();
                undo.beginNewTransaction("Select SoundFont instrument");
                if (target->state.getProperty("simpleDawSoundFontFile").toString() != selected.getFullPathName())
                    target->state.removeProperty("simpleDawSoundFontSHA256", &undo);
                target->state.setProperty("simpleDawSoundFontFile", selected.getFullPathName(), &undo);
                target->state.setProperty("simpleDawSoundFontRelative", simpleDaw::soundFontRelativePath(selected, libraryRoot), &undo);
                target->state.setProperty("simpleDawSoundFontBank", instrument.bank, &undo);
                target->state.setProperty("simpleDawSoundFontProgram", instrument.program, &undo);
                auto& display = *target->soundFontDisplay;
                {
                    const ju::ScopedLock lock(display.requestLock);
                    display.requestedFile = selected;
                    display.bank = instrument.bank;
                    display.program = instrument.program;
                    display.editorRequest = display.request.fetch_add(1, std::memory_order_release) + 1;
                }
                target->edit.markAsChanged();
                return true;
            },
            [resolveTrack, properties](const std::array<double, 7>& controls) {
                if (auto* target = resolveTrack())
                {
                    auto& undo = target->edit.getUndoManager();
                    undo.beginNewTransaction("Adjust SoundFont instrument");
                    for (std::size_t i = 0; i < controls.size(); ++i)
                    {
                        target->state.setProperty(properties[i], controls[i], &undo);
                        target->soundFontDisplay->controls[i].store(static_cast<float>(controls[i]), std::memory_order_relaxed);
                    }
                    target->soundFontDisplay->controlsChanged.store(true, std::memory_order_release);
                    target->edit.markAsChanged();
                }
            },
            [resolveTrack, source = te::createUniqueMPESourceID()] (const ju::MidiMessage& message) {
                if (auto* target = resolveTrack(); target && target->state.hasProperty("simpleDawSoundFontFile"))
                    target->injectLiveMidiMessage(message, source);
            },
            static_cast<int>(track.state.getProperty("simpleDawSoundFontCategory", 1)),
            [resolveTrack](int category) {
                if (auto* target = resolveTrack())
                {
                    target->state.setProperty("simpleDawSoundFontCategory", category, nullptr);
                    target->edit.markAsChanged();
                }
            },
            [safe] { if (safe) safe->closeSoundFontEditor(); }, prepared ? &prepared->presets : nullptr);
        hideEffectsEditor();
        hidePianoRoll();
        hideDrumEditor();
        setMixerOpen(false);
        hideExport();
        soundFontPanelTrack = trackID;
        soundFontPanel = std::make_unique<ju::Viewport>();
        soundFontPanel->setViewedComponent(editor.release(), true);
        soundFontPanel->setTitle("SoundFont Player");
        editingPanelArea.addAndMakeVisible(*soundFontPanel);
        resized();
    }
#endif

    void closeSoundFontEditor()
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::effects, "SoundFont editor close", 1);
#if SIMPLEDAW_ENABLE_SOUNDFONT
        pendingFontEditor.reset();
        if (soundFontPanel)
        {
            soundFontPanel.reset();
            resized();
        }
#endif
    }

    static int audioInsertIndex(te::AudioTrack& track)
    {
        return audioInsertIndex(track.pluginList, audioRouting::fader(track));
    }

    static int audioInsertIndex(te::PluginList& list, te::VolumeAndPanPlugin* fader)
    {
        auto* eq = channelEQ(&list);
        const auto index = eq ? list.indexOf(eq) : list.indexOf(fader);
        if (index >= 0)
            return index;
        // An FX return is the input of its chain. Other protected processors follow the inserts.
        const auto firstRouting = std::find_if(list.begin(), list.end(), [](auto* plugin) {
            return audioRouting::isInternal(*plugin) && !dynamic_cast<te::AuxReturnPlugin*>(plugin);
        });
        return static_cast<int>(std::distance(list.begin(), firstRouting));
    }

    static bool isInspectorEffect(te::Plugin& plugin)
    {
        return !audioRouting::isInternal(plugin) && !plugin.isSynth()
            && !static_cast<bool>(plugin.state.getProperty(inspectorEQProperty, false))
            && !dynamic_cast<te::VolumeAndPanPlugin*>(&plugin) && !dynamic_cast<te::LevelMeterPlugin*>(&plugin);
    }

    static std::vector<te::Plugin*> audioInserts(te::PluginList* list, bool drum = false)
    {
        std::vector<te::Plugin*> result;
        if (list)
            for (auto* plugin : *list)
                if (isInspectorEffect(*plugin) && !(drum && dynamic_cast<te::AuxSendPlugin*>(plugin)))
                    result.push_back(plugin);
        return result;
    }

    static std::vector<te::Plugin*> audioInserts(te::AudioTrack* track)
    {
        return track ? audioInserts(&track->pluginList, drumMaster::isMaster(*track)) : std::vector<te::Plugin*>{};
    }

    std::vector<te::Plugin*> inspectorEffectsList() const
    {
        return inspectorEffectsList(resolveInspectorChannel());
    }

    std::vector<te::Plugin*> inspectorEffectsList(const MixerTarget& target) const
    {
        auto effects = audioInserts(target.plugins, target.track && drumMaster::isMaster(*target.track));
        if (panels.mixerOpen)
            std::erase_if(effects, [](auto* plugin) { return !isBusSettingsPlugin(*plugin); });
        return effects;
    }

    bool canEditInspectorEffect(UniversalAction action, const MixerTarget& target,
                                const std::vector<te::Plugin*>& effects) const
    {
        if (!canChangePlugins(target.plugins))
            return false;
        if (!editingStopped() && action == UniversalAction::paste
            && !std::all_of(effectClipboard.begin(), effectClipboard.end(), livePluginState))
            return false;
        const auto& ids = actionSelection.effects;
        if (action == UniversalAction::copy)
            return !ids.empty();
        if (target.track && target.track->isFrozen(te::Track::anyFreeze))
            return false;
        if (action == UniversalAction::paste)
            return !effectClipboard.empty() && effects.size() + effectClipboard.size() <= maxInspectorEffects;
        if (action != UniversalAction::remove || ids.empty())
            return false;
        for (auto* plugin : effects)
            if (ids.contains(plugin->itemID)
                && (plugin->state.getChildWithName(te::IDs::AUTOMATIONCURVE).isValid()
                    || plugin->state.getChildWithName(te::IDs::MODIFIERASSIGNMENTS).getNumChildren() > 0))
                return false;
        for (auto* track : te::getAllTracks(*edit))
            if (ids.contains(te::EditItemID::fromProperty(track->state, te::IDs::currentAutoParamPluginID)))
                return false;
        return true;
    }

    bool reorderEffects(int slot)
    {
        const auto target = resolveInspectorChannel();
        auto effects = inspectorEffectsList(target);
        if (!canChangePlugins(target.plugins) || slot < 0 || slot > static_cast<int>(effects.size()) || effects.empty())
            return false;
        if (auto* track = target.track; track && track->isFrozen(te::Track::anyFreeze))
            return false;
        auto parent = effects.front()->state.getParent();
        std::vector<te::Plugin*> moving, remaining;
        size_t insertion = 0;
        for (int i = 0; i < static_cast<int>(effects.size()); ++i)
        {
            auto* plugin = effects[i];
            if (plugin->state.getParent() != parent)
                return false;
            if (actionSelection.effects.contains(plugin->itemID))
                moving.push_back(plugin);
            else
            {
                remaining.push_back(plugin);
                if (i < slot)
                    ++insertion;
            }
        }
        remaining.insert(remaining.begin() + insertion, moving.begin(), moving.end());
        if (remaining == effects)
            return false;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Reorder effects");
        // Swap only insert slots, even if protected children are interleaved.
        for (size_t i = 0; i < effects.size(); ++i)
        {
            if (effects[i] == remaining[i])
                continue;
            auto found = std::find(effects.begin() + i, effects.end(), remaining[i]);
            const int from = parent.indexOf((*found)->state);
            const int to = parent.indexOf(effects[i]->state);
            parent.moveChild(from, to, &undo);
            if (from > to + 1)
                parent.moveChild(to + 1, from, &undo);
            std::iter_swap(effects.begin() + i, found);
        }
        finishPluginEdit(true);
        return true;
    }

    void beginEffectGesture(const ju::MouseEvent& event)
    {
        effectDragAnchor = {};
        effectDropSlot = -1;
        if (event.eventComponent == &inspectorEffects.getVerticalScrollBar()
            || inspectorEffects.getVerticalScrollBar().isParentOf(event.eventComponent))
            return;
        const auto point = event.getEventRelativeTo(&inspectorEffects).getPosition();
        const int row = inspectorEffects.getRowContainingPosition(point.x, point.y);
        const auto effects = inspectorEffectsList();
        if (row < 0 || row >= static_cast<int>(effects.size()))
        {
            if (event.mods.isLeftButtonDown())
                actionSelection.effects.clear();
            return;
        }
        const auto id = effects[row]->itemID;
        const bool toggle = event.mods.isRightButtonDown();
        if (!toggle && canChangePlugins(resolveInspectorChannel().plugins))
            effectDragAnchor = id;
        if (toggle || !actionSelection.effects.contains(id) || !effectDragAnchor.isValid())
            ActionSelection::click(actionSelection.effects, id, toggle);
    }

    int effectSlotAt(const ju::MouseEvent& event)
    {
        const auto point = event.getEventRelativeTo(&inspectorEffects).getPosition();
        if (!inspectorEffects.getLocalBounds().contains(point) || event.getDistanceFromDragStart() < 5
            || !actionSelection.effects.contains(effectDragAnchor))
            return -1;
        return inspectorEffects.getInsertionIndexForPosition(point.x, point.y);
    }

    void mouseDrag(const ju::MouseEvent& event) override
    {
        if (!effectDragAnchor.isValid())
            return;
        const auto point = event.getEventRelativeTo(&inspectorEffects).getPosition();
        if (event.getDistanceFromDragStart() >= 5 && inspectorEffects.getLocalBounds().contains(point))
        {
            const int row = inspectorEffects.getRowContainingPosition(point.x, point.y);
            if (point.y < 12 && row > 0)
                inspectorEffects.scrollToEnsureRowIsOnscreen(row - 1);
            else if (point.y >= inspectorEffects.getHeight() - 12 && row >= 0 && row + 1 < inspectorEffectsModel.getNumRows())
                inspectorEffects.scrollToEnsureRowIsOnscreen(row + 1);
        }
        effectDropSlot = effectSlotAt(event);
        inspectorEffects.repaint();
    }

    void mouseUp(const ju::MouseEvent& event) override
    {
        if (!effectDragAnchor.isValid())
        {
            // JUCE may apply its native selection on release after a right-click.
            if (inspectorEffects.isParentOf(event.eventComponent))
                refreshControls();
            return;
        }
        const int slot = effectSlotAt(event);
        if (event.getDistanceFromDragStart() < 5 && actionSelection.effects.contains(effectDragAnchor))
            actionSelection.effects = { effectDragAnchor };
        effectDragAnchor = {};
        effectDropSlot = -1;
        const bool reordered = slot >= 0 && reorderEffects(slot);
        inspectorEffects.repaint();
        if (!reordered) // finishPluginEdit already refreshed successful drops.
            refreshControls();
    }

    void addInspectorEffect(MixerTarget target, int choice, const pluginBrowser::Entry* external = nullptr)
    {
        if (!canChangePlugins(target.plugins) || (external && !editingStopped()))
            return;
        WorkMonitor::Operation operation(monitor, external ? "Adding VST3 effect" : "Adding effects");
        const EffectTiming timing(diagnostics, DiagnosticRecorder::effects, external ? "VST3 effect add" : "Native effect add");
        if (inspectorEffectsList(target).size() >= maxInspectorEffects)
            return report("The track has eight or more audio inserts");

        te::Plugin::Ptr plugin;
        ju::String name;
        if (external)
        {
            plugin = loadBrowserPlugin(external->description, target.track, pluginBrowser::Mode::effects);
            // A hosted editor can dispatch messages during initialisation.
            const auto current = resolveInspectorChannel();
            if (!editingStopped() || !plugin || current.plugins != target.plugins || !browserDestination(current, false)
                || inspectorEffectsList(current).size() >= maxInspectorEffects)
                return;
            target = current;
            name = external->name;
        }
        EffectTiming insertion(diagnostics, DiagnosticRecorder::effects,
                               external ? "VST3 insertion" : "Native creation and insertion");
        if (!external)
            forEachNativeEffect([&]<typename Effect>(int id, const char* label, const char*) {
                if (id == choice)
                {
                    name = label;
                    if (diagnostics.enabled(DiagnosticRecorder::effects))
                        insertion.detail = " plugin=" + name + " [native] destination="
                            + (target.track ? target.track->getName() : ju::String("Master"));
                    plugin = createBuiltIn<Effect>(*edit);
                }
            });
        if (!plugin || !acceptsPlugin(target.track, *plugin))
            return report("Could not insert effect");
        const int index = audioInsertIndex(*target.plugins, target.fader.get());
        if (!beginPluginInsertion(*target.plugins, index, { &plugin, 1 }, "Add " + name, "Could not insert " + name))
            return;
        insertion.finish();
        finishPluginEdit();
    }

    void toggleInspectorEffect()
    {
        const auto& ids = actionSelection.effects;
        if (!mixerLive() || ids.size() != 1)
            return;
        const auto target = resolveInspectorChannel();
        for (auto* plugin : inspectorEffectsList(target))
            if (ids.contains(plugin->itemID) && canBypass(*plugin))
            {
                const EffectTiming timing(diagnostics, DiagnosticRecorder::effects,
                                          plugin->isEnabled() ? "Bypass effect command" : "Enable effect command");
                if (diagnostics.enabled(DiagnosticRecorder::effects))
                    timing.detail = " plugin=" + plugin->getName() + " destination="
                        + (target.track ? target.track->getName() : ju::String("Master"));
                toggleEffectBypass(*plugin);
                break;
            }
        updateControls();
    }

    void editInspectorEffect(UniversalAction action)
    {
        if (!canChangeGraph())
            return;
        const auto target = resolveInspectorChannel();
        const auto effects = inspectorEffectsList(target);
        if (!canEditInspectorEffect(action, target, effects))
            return;
        if (action == UniversalAction::paste)
        {
            WorkMonitor::Operation operation(monitor, "Adding effects");
            const EffectTiming timing(diagnostics, DiagnosticRecorder::effects, "Paste effects");
            std::vector<te::Plugin::Ptr> prepared;
            const auto result = reconstructPlugins(effectClipboard, target.track, panels.mixerOpen, prepared);
            if (result.failed())
                return report(result.getErrorMessage());
            const int index = audioInsertIndex(*target.plugins, target.fader.get());
            if (!beginPluginInsertion(*target.plugins, index, prepared, "Paste effects", "Could not paste effects"))
                return;
            return finishPluginEdit();
        }
        const auto& ids = actionSelection.effects;
        if (action == UniversalAction::copy)
        {
            effectClipboard.clear();
            for (auto* plugin : effects)
                if (ids.contains(plugin->itemID))
                    effectClipboard.push_back(copyEffectSettings(*plugin));
            updateControls();
            return report("Effects copied");
        }
        WorkMonitor::Operation operation(monitor, "Deleting effects");
        const EffectTiming timing(diagnostics, DiagnosticRecorder::effects, "Effect delete");
        std::vector<te::Plugin::Ptr> removing;
        for (auto* plugin : effects)
            if (ids.contains(plugin->itemID))
                removing.emplace_back(plugin);
        const EffectTiming removal(diagnostics, DiagnosticRecorder::effects, "Detach effect group");
        edit->getUndoManager().beginNewTransaction("Remove effects");
        for (const auto& plugin : removing)
            plugin->deleteFromParent();
        actionSelection.effects.clear();
        finishPluginEdit();
    }

    ju::Image effectsSnapshot()
    {
        if (effectsEditor.isOpen() && effectsEditor.isShowing())
            return effectsEditor.createComponentSnapshot(effectsEditor.getLocalBounds());
        return {};
    }

    void slideEditorIn(ju::Component& editor)
    {
        if (!editor.isShowing())
            return;
        const auto bounds = editingPanelArea.getLocalBounds();
        editor.setBounds(bounds.translated(0, bounds.getHeight()));
        editorAnimator.animateComponent(&editor, bounds, 1.0f, 220, false, 1.0f, 0.0f);
    }

    void slideEditorOut(const ju::Image& snapshot)
    {
        editorAnimator.cancelAnimation(&outgoingEditor, false);
        outgoingEditor.setVisible(snapshot.isValid());
        if (!snapshot.isValid())
            return;
        const auto bounds = editingPanelArea.getLocalBounds();
        outgoingEditor.setImage(snapshot);
        outgoingEditor.setBounds(bounds);
        outgoingEditor.setAlpha(1.0f);
        editorAnimator.animateComponent(&outgoingEditor, bounds.translated(0, bounds.getHeight()),
                                         0.0f, 220, false, 0.0, 1.0);
    }

    void suspendEffectsEditor()
    {
        editorAnimator.cancelAnimation(&browser, false);
        browser.setVisible(false);
        if (!effectsEditor.isVisible())
            return;
        editorAnimator.cancelAnimation(&effectsEditor, false);
        effectsEditor.setVisible(false);
        if (actionSelection.requestedArea == EditingArea::window)
            actionSelection.requestedArea.reset();
    }

    void hideEffectsEditor()
    {
        suspendEffectsEditor();
        effectsEditor.close();
        resized();
    }

    void closeEffectsEditor()
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::effects, "Close effect editor and capture snapshot");
        const auto outgoing = effectsSnapshot();
        hideEffectsEditor();
        slideEditorOut(outgoing);
        if (panels.mixerOpen && outgoing.isValid())
            resized();
        updateControls();
    }

    void hidePianoRoll()
    {
        if (!pianoRoll.isVisible())
            return;
        editorAnimator.cancelAnimation(&pianoRoll, false);
        pianoRoll.setVisible(false);
        if (actionSelection.requestedArea == EditingArea::window)
            actionSelection.requestedArea.reset();
        resized();
    }

    void closePianoRoll()
    {
        const auto outgoing = pianoRoll.createComponentSnapshot(pianoRoll.getLocalBounds());
        hidePianoRoll();
        slideEditorOut(outgoing);
        updateControls();
    }

    void focusPianoRoll()
    {
        if (pianoRoll.isVisible() && pianoRollClip.isValid())
        {
            actionSelection.setClips({ pianoRollClip });
            if (auto* clip = selectedClip())
                selection = visibleTracks().indexOf(dynamic_cast<te::AudioTrack*>(clip->getTrack()));
            actionSelection.requestedArea = EditingArea::window;
            if (inspectorContext != EditingArea::timeline)
            {
                inspectorContext = EditingArea::timeline;
                resized();
            }
            updateControls();
        }
    }

    void setProject(std::unique_ptr<te::Edit> next, const ju::File& file)
    {
        hideExport();
        browser.setVisible(false);
        ++midiClickGeneration;
        if (!audioRouting::prepare(*next))
        {
            report("Could not prepare audio routing");
            return;
        }
#if SIMPLEDAW_ENABLE_SOUNDFONT
        pendingSoundFontRecord = pendingSoundFontPlay = false;
#endif
        closeSoundFontEditor();
        nameTarget = {};
        inspectorName.hideEditor(true);
        resetRulerDrag();
        trackDragAnchor = {};
        trackDropIndicator.reset();
        showMixerDrop(-1);
        hidePianoRoll();
        hideDrumEditor();
        pianoRoll.clearProject();
        drumRememberedVelocity = DrumPattern::defaultVelocity;
        drumClipboard.clear();
        pianoRollClip = {};
        if (effectsEditor.isOpen())
            hideEffectsEditor();
        slideEditorOut({});
        meters.clear();
        masterMixerMeter.reset();
        inspectorBus = InspectorBus::master;
        busSettings.reset();
        busInspectorScroll = 0;
        mixerTimeline.observe({});
        markerRow.cancel();
        trackHeightOverrides.clear();
        finishMixerGesture();
        setAutoSelect(false);
        automationEditor.clipboard.clear();
        automationEditor.resetSelection();
        mixerStrips.clear();
        mixerDrumsExpanded = false;
        layoutMixer();
        mixerViewport.setViewPosition(0, 0);
        mixerPreviousFocus = nullptr;
        arrangement.waves.clear();
        parameterGesture = nullptr;
        envelopeGesture.reset();
        closeTuner();
        {
            const std::scoped_lock lock(vmiInput.mutex);
            vmiInput.count = 0;
        }
        vmiFeedback.reset();
        if (edit)
            edit->getTransport().removeListener(this);
        edit = std::move(next);
        edit->getTransport().addListener(this);
#if SIMPLEDAW_ENABLE_SOUNDFONT
        const std::weak_ptr<DiagnosticRecorder> recorder = diagnosticOwner;
        edit->simpleDawSoundFontDiagnosticsEnabled = [recorder] {
            const auto live = recorder.lock();
            return live && live->enabled(DiagnosticRecorder::effects);
        };
        edit->simpleDawSoundFontReporter = [recorder](const ju::String& message, double duration) {
            if (auto live = recorder.lock())
                live->event(DiagnosticRecorder::effects, message, duration);
        };
        edit->simpleDawSoundFontWorker = &fontWorker;
        // Only the single preparation worker accesses this per-project cache.
        using HashEntry = std::pair<simpleDaw::SoundFontStamp, ju::String>;
        edit->simpleDawSoundFontHash = [cache = std::make_shared<std::vector<HashEntry>>(),
                                         enabled = edit->simpleDawSoundFontDiagnosticsEnabled,
                                         log = edit->simpleDawSoundFontReporter](const ju::File& file) {
            const bool trace = enabled && enabled();
            const auto start = trace ? ju::Time::getMillisecondCounterHiRes() : 0;
            const auto stamp = simpleDaw::SoundFontStamp::read(file);
            for (const auto& entry : *cache)
                if (entry.first == stamp)
                {
                    if (trace)
                        log("SoundFont worker fingerprint hit file=" + file.getFileName(), -1);
                    return entry.second;
                }
            const auto hash = simpleDaw::soundFontFingerprint(file);
            if (trace)
                log("SoundFont worker fingerprint miss file=" + file.getFileName() + " bytes=" + ju::String(stamp.bytes),
                    ju::Time::getMillisecondCounterHiRes() - start);
            if (hash.isEmpty() || simpleDaw::SoundFontStamp::read(file) != stamp)
                return ju::String{};
            std::erase_if(*cache, [&](const auto& entry) { return entry.first.file == file; });
            cache->emplace_back(stamp, hash);
            return hash;
        };
        fontMetadata = std::make_shared<FontMetadata>();
        std::atomic_store(&edit->simpleDawSoundFontRoot,
                          std::make_shared<const ju::File>(configuredFolder(DefaultFolder::soundFonts)));
#endif
        applyMetronomeSettings();
        edit->playInStopEnabled = true;
        for (auto* track : te::getAudioTracks(*edit))
        {
            if (audioRouting::isReturn(*track) || drumMaster::isDrum(*track))
                continue;
            restoreTakeModes(*track);
        }
        hideDrumEditor();
        midiInsertBars = 1;
        projectFile = file;
        selection = trackCount() == 0 ? -1 : 0;
        actionSelection = {};
        effectDragAnchor = {};
        effectDropSlot = -1;
        if (auto* track = trackAt(selection))
            actionSelection.selectTrack(track->itemID);
        clipClipboard.reset();
        trackClipboard.reset();
        inspectorClipboard.reset();
        effectClipboard = {};
        boxAnchor.reset();
        selectionBox = {};
        dragItem = {};
        clipDragPlan.clear();
        clipDragSelection.reset();
        arrangementRightPress = false;
        dragPreview.reset();
        dragError.clear();
        dragRowDelta = 0;
        editCursor = edit->getTransport().getPosition();
        const auto savedRange = edit->getTransport().getLoopRange();
        timeSelection = savedRange.getLength().inSeconds() > 0.001 ? std::optional(savedRange) : std::nullopt;
        // Earlier Punch projects stored the Loop button separately and
        // saved native looping disabled, even outside a recording session.
        if (edit->state.hasProperty("simpleDawPunchLoop"))
        {
            if (edit->recordingPunchInOut && static_cast<bool>(edit->state["simpleDawPunchLoop"]))
            {
                edit->getTransport().setLoopRange(loopRange());
                edit->getTransport().looping = true;
            }
            edit->state.removeProperty("simpleDawPunchLoop", nullptr);
        }
        paused = false;
        mixerAutomation::followTransport(*edit, false, {});
        firstRow = 0;
        viewStart = 0.0;
        edit->getUndoManager().clearUndoHistory();
        edit->resetChangedStatus();
        setSavedProjectCheckpoint();
        if (arrangement.isShowing())
            arrangement.grabKeyboardFocus();
        updateControls();
    }

    void saveAs()
    {
        if (!ready())
            return;
        chooseFile("Save project as", "*.tracktionedit",
            ju::FileBrowserComponent::saveMode | ju::FileBrowserComponent::canSelectFiles,
            [this](const ju::File& choice) { saveProjectAsFile(choice.withFileExtension("tracktionedit")); },
            DefaultFolder::projects);
    }

    bool saveProjectAsFile(const ju::File& choice)
    {
        if (!ready())
            return false;
        WorkMonitor::Operation operation(monitor, "Saving project copy");
        const auto file = managedProjectFile(choice);
        const auto directory = file.getParentDirectory();
        if (!reserveProjectFolder(directory))
            return false;
        bool complete = false;
        const ju::ScopeGuard cleanup { [&] {
            if (!complete)
                report(status.getText() + " The incomplete folder is at " + directory.getFullPathName());
        } };
        if (paused)
            mixerAutomation::followTransport(*edit, false, {});
        edit->flushState();
        auto copy = edit->state.createCopy();
        if (paused)
            mixerAutomation::followTransport(*edit, true, edit->getTransport().getPosition());
        copy.setProperty(managedProjectProperty, true, nullptr);
        if (!copyProjectReferences(copy, directory))
            return false;
        if (!copy.createXml()->writeTo(file))
        {
            report("Could not write the project copy.");
            return false;
        }
        auto next = te::loadEditFromFile(engine, file);
        if (!next || !validTrackTypes(*next))
        {
            report("Could not open the project copy.");
            return false;
        }
        complete = true;
        setProject(std::move(next), file);
        rememberProject(file);
        report("Project saved");
        return true;
    }

    static ju::Colour palette(int index)
    {
        constexpr uint32_t colours[] = { 0xff168cff, 0xff25bc48, 0xff14c6cd, 0xfff0d20c,
                                         0xffec872b, 0xffe44ab7, 0xffa95cfc, 0xfffc5151 };
        return ju::Colour(colours[index % static_cast<int>(std::size(colours))]);
    }

    te::TrackInsertPoint newTrackInsertPoint()
    {
        const auto tracks = visibleTracks();
        for (int row = tracks.size(); --row >= 0;)
        {
            auto* track = tracks[row];
            if (!actionSelection.tracks.contains(track->itemID) && !trackHasClipContext(*track))
                continue;
            if (drumMaster::isDrum(*track))
            {
                // The arrangement pins the drum group before the ordinary tracks,
                // regardless of where the kit was added to the Edit.
                for (auto* ordinary : tracks)
                    if (!drumMaster::isDrum(*ordinary))
                        return te::TrackInsertPoint(*ordinary, true);
                return te::TrackInsertPoint::getEndOfTracks(*edit);
            }
            const auto* parent = track->getParentTrack();
            return { parent ? parent->itemID : te::EditItemID{}, track->itemID };
        }
        return te::TrackInsertPoint::getEndOfTracks(*edit);
    }

    void addTrack(bool midi)
    {
        if (!canChangeGraph())
            return;
        const auto tracks = visibleTracks();
        const auto count = std::count_if(tracks.begin(), tracks.end(),
            [](const auto* track) { return !drumMaster::isDrum(*track); });
        if (!canAddTrack())
            return report("Track limit reached");
        edit->getUndoManager().beginNewTransaction(midi ? "Add MIDI track" : "Add audio track");
        if (auto track = edit->insertNewAudioTrack(newTrackInsertPoint(), nullptr))
        {
            if (!audioRouting::prepareSource(*track))
            {
                edit->getUndoManager().undoCurrentTransactionOnly();
                return report("Could not prepare track audio routing");
            }
            track->state.setProperty(trackTypeProperty, trackTypeName(midi ? TrackType::midi : TrackType::audio),
                                     &edit->getUndoManager());
            track->setName(ju::String(midi ? "MIDI " : "Audio ") + ju::String(count + 1));
            track->setColour(palette(static_cast<int>(count)));
            edit->markAsChanged();
            selectTrack(visibleTracks().indexOf(track.get()));
            revealTrack(selection);
        }
    }

    void selectTrack(int index)
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::selection, "Programmatic selection completed");
        recordTrackSelection("Programmatic track selection", trackAt(index));
        if (!panels.mixerOpen && selection != index)
            closeSoundFontEditor();
        selection = index;
        auto* track = trackAt(index);
        if (!panels.mixerOpen && effectsEditor.isVisible() && effectsEditor.target && track
            && effectsEditor.target->track != track->itemID)
            closeEffectsEditor();
        actionSelection.selectTrack(track ? track->itemID : te::EditItemID{});
        selectDrumVelocityLane(track);
        actionSelection.requestedArea = EditingArea::tracks;
        updateControls();
    }

    te::TimePosition barTime(int bar) const
    {
        return edit->tempoSequence.toTime(te::tempo::BarsAndBeats { bar, {}, 0 });
    }

    static void setDrumClipChannel(te::Clip& clip)
    {
        if (auto* midi = dynamic_cast<te::MidiClip*>(&clip);
            midi && midi->getTrack() && drumMaster::isMaster(*midi->getTrack()))
            midi->setMidiChannel(te::MidiChannel(drumMaster::midiChannel));
    }

    bool insertMidi(int requestedBars = 0)
    {
        auto* track = selectedTrack();
        if (!track || !canEditClips())
            return false;
        if (const auto error = placementError(TrackType::midi, *track); error.isNotEmpty())
        {
            warnPlacement(error);
            return false;
        }
        const auto bars = requestedBars == 0 ? midiInsertBars : requestedBars;
        if (bars < 1 || bars > 4)
            return false;
        auto& tempo = edit->tempoSequence;
        const auto start = te::TimePosition::fromSeconds(snapSeconds(editCursor.inSeconds()));
        const auto bar = tempo.toBarsAndBeats(start).bars;
        const auto length = tempo.toBeats(barTime(bar + bars)) - tempo.toBeats(barTime(bar));
        const auto end = tempo.toTime(tempo.toBeats(start) + length);
        if (end <= start || end > te::Edit::getMaximumEditEnd())
            return false;
        edit->getUndoManager().beginNewTransaction("Insert MIDI clip");
        if (auto clip = te::insertMIDIClip(*track, drumMaster::isMaster(*track) ? "Drum pattern" : "MIDI item", { start, end }))
        {
            midiInsertBars = bars;
            setDrumClipChannel(*clip);
            actionSelection.setClips({ clip->itemID });
            actionSelection.requestedArea = EditingArea::timeline;
            return true;
        }
        return false;
    }

    void applyTempo()
    {
        auto value = tempo.getText().trim();
        if (value.startsWithIgnoreCase("BPM "))
            value = value.substring(4).trim();
        const auto bpm = value.getDoubleValue();
        if (ready() && value.containsOnly("0123456789.") && value.indexOfChar('.') == value.lastIndexOfChar('.')
            && bpm >= 20.0 && bpm <= 300.0)
        {
            edit->getUndoManager().beginNewTransaction("Tempo");
            edit->tempoSequence.getTempoAt(editCursor).setBpm(bpm);
        }
        else if (edit)
            report("Enter a tempo from 20 to 300 BPM while stopped");
        arrangement.grabKeyboardFocus();
        updateControls();
    }

    double timelineSubdivisions() const
    {
        switch (timelineSnap())
        {
            case snapHalf: return 0.5;
            case snapThirtySecond: return 8.0;
            default: return 1 << std::clamp(timelineSnap() - 2, 0, 2);
        }
    }

    std::optional<te::TimeDuration> timelineMoveDelta(te::TimePosition anchor, bool earlier) const
    {
        const auto grid = timelineSnap();
        if (grid <= snapOff)
            return te::TimeDuration::fromSeconds(earlier ? -0.010 : 0.010);
        const auto& sequence = edit->tempoSequence;
        const auto beat = sequence.toBeats(anchor);
        double increment;
        if (grid == snapBar)
        {
            auto bar = sequence.toBarsAndBeats(anchor).bars;
            if (earlier && anchor == barTime(bar))
                --bar;
            if (bar < 0)
                return {};
            increment = (sequence.toBeats(barTime(bar + 1)) - sequence.toBeats(barTime(bar))).inBeats();
        }
        else
            increment = sequence.getTimeSigAt(anchor).denominator.get() / (4.0 * timelineSubdivisions());
        const auto targetBeat = beat + te::BeatDuration::fromBeats(earlier ? -increment : increment);
        if (targetBeat < te::BeatPosition{})
            return {};
        return sequence.toTime(targetBeat) - anchor;
    }

    static double nearestRangeDivision(double divisions, bool earlier)
    {
        const auto lower = std::floor(divisions);
        if (std::abs(divisions - lower - 0.5) <= 1.0e-9)
            return lower + (earlier ? 0.0 : 1.0);
        return std::round(divisions);
    }

    double snapSeconds(double seconds, std::optional<bool> rangeEarlier = {}, bool automation = false) const
    {
        seconds = ju::jlimit(0.0, te::Edit::getMaximumEditEnd().inSeconds(), seconds);
        if (!edit || (!automation && timelineSnap() <= snapOff))
            return seconds;
        const double subdivisions = automation && timelineSnap() <= snapOff ? 16.0 : timelineSubdivisions();
        auto& sequence = edit->tempoSequence;
        const auto time = te::TimePosition::fromSeconds(seconds);
        const auto bar = sequence.toBarsAndBeats(time).bars;
        const auto barStart = barTime(bar);
        if (timelineSnap() == snapBar)
        {
            const auto next = barTime(bar + 1);
            const auto distance = ((time - barStart) - (next - time)).inSeconds();
            const bool useEarlier = rangeEarlier && std::abs(distance) <= 1.0e-9
                ? *rangeEarlier : distance < 0.0;
            const auto limit = te::Edit::getMaximumEditEnd();
            if (rangeEarlier && next > limit)
                return barStart.inSeconds();
            return ju::jmin(limit, useEarlier ? barStart : next).inSeconds();
        }
        const auto beat = sequence.toBeats(time);
        const auto origin = sequence.toBeats(barStart);
        const auto increment = sequence.getTimeSigAt(time).denominator.get() / (4.0 * subdivisions);
        const auto divisions = (beat - origin).inBeats() / increment;
        const auto steps = rangeEarlier ? nearestRangeDivision(divisions, *rangeEarlier) : std::round(divisions);
        const auto snapped = sequence.toTime(origin + te::BeatDuration::fromBeats(steps * increment));
        if (rangeEarlier && snapped > te::Edit::getMaximumEditEnd())
            return sequence.toTime(origin + te::BeatDuration::fromBeats((steps - 1.0) * increment)).inSeconds();
        return snapped.inSeconds();
    }

    void seek(double seconds, bool quantise = true)
    {
        if (!canNavigateTimeline())
            return;
        const auto target = quantise ? snapSeconds(seconds) : seconds;
        editCursor = te::TimePosition::fromSeconds(ju::jlimit(0.0, te::Edit::getMaximumEditEnd().inSeconds(), target));
        edit->getTransport().setPosition(editCursor);
        reveal(editCursor);
        updateControls();
    }

    void seekBar(int delta)
    {
        if (!edit)
            return;
        auto bar = edit->tempoSequence.toBarsAndBeats(editCursor).bars;
        if (delta < 0 && editCursor > barTime(bar) + te::TimeDuration::fromSeconds(0.001))
            ++bar;
        seek(barTime(ju::jmax(0, bar + delta)).inSeconds(), false);
    }

#if SIMPLEDAW_ENABLE_SOUNDFONT
    bool soundFontLoadsPending() const
    {
        for (auto* track : te::getAudioTracks(*edit))
            if (track->state.hasProperty("simpleDawSoundFontFile"))
            {
                auto& display = *track->soundFontDisplay;
                const auto request = display.request.load(std::memory_order_acquire);
                if (request != 0 && display.active.load(std::memory_order_acquire) != request
                    && display.failed.load(std::memory_order_acquire) != request)
                    return true;
            }
        return false;
    }

    void saveSoundFontFingerprints()
    {
        for (auto* track : te::getAudioTracks(*edit))
        {
            auto& display = *track->soundFontDisplay;
            DiagnosticRecorder::Scope waiting(diagnostics, DiagnosticRecorder::engine, "SoundFont fingerprint lock wait", 1);
            const juce::ScopedLock lock(display.requestLock);
            waiting.finish();
            if (display.fingerprint.isNotEmpty() && track->state.getProperty("simpleDawSoundFontFile").toString()
                                                       == display.verifiedFile.getFullPathName())
            {
                track->state.setProperty("simpleDawSoundFontSHA256", display.fingerprint, nullptr);
            }
        }
    }
#endif

    bool playActive() const
    {
        return edit && ((edit->getTransport().isPlaying() && !edit->getTransport().isRecording())
                        || pendingTransport == PendingTransport::playback);
    }

    bool recordActive() const
    {
        return edit && (edit->getTransport().isRecording() || pendingTransport == PendingTransport::recording);
    }

    void setRecordingPunch(bool punch)
    {
        if (!editingStopped() || edit->recordingPunchInOut == punch)
            return;
        edit->recordingPunchInOut = punch;
        edit->markAsChanged();
    }

    void play()
    {
        if (!edit)
            return report("Create or open a project first");
        auto& transport = edit->getTransport();
        if (!transport.isPlaying() && ordinaryTransport())
        {
            if (!hasPlaybackOutput())
                return reportNoPlaybackOutput();
#if SIMPLEDAW_ENABLE_SOUNDFONT
            pendingSoundFontRecord = false;
            if (!edit->getCurrentPlaybackContext())
                for (auto* track : te::getAudioTracks(*edit))
                    if (track->state.getProperty("simpleDawSoundFontFile").toString().isNotEmpty())
                    {
                        transport.ensureContextAllocated();
                        break;
                    }
            if (soundFontLoadsPending())
            {
                pendingSoundFontPlay = true;
                return report("Loading SoundFont instruments...");
            }
            pendingSoundFontPlay = false;
#endif
            pianoRoll.stopAudition();
            pianoRoll.cancelGesture();
            const auto start = paused ? transport.getPosition() : editCursor;
            transport.setPosition(start);
            closeTuner();
            const bool countIn = !paused && beginCountIn(PendingTransport::playback, start);
            mixerAutomation::followTransport(*edit, true, transport.getPosition());
            transport.play(false);
            if (!transport.isPlaying())
                mixerAutomation::followTransport(*edit, false, {});
            if (countIn)
                finishCountInPreparation();
            if (transport.isPlaying() && (status.getText() == noPlaybackOutputMessage
                                          || status.getText() == "Loading SoundFont instruments..."))
                report({});
            paused = false;
            updateControls();
        }
    }

    void pause()
    {
        if (!ordinaryTransport())
            return;
        auto& transport = edit->getTransport();
        if (transport.isPlaying())
        {
            const auto head = transport.getPosition();
            transport.stop(false, false);
            transport.setPosition(head);
            paused = true;
            mixerAutomation::followTransport(*edit, true, head);
        }
    }

    te::TimeRange loopRange() const
    {
        if (timeSelection)
            return *timeSelection;
        const auto current = edit->getTransport().getLoopRange();
        if (current.getLength().inSeconds() > 0.001)
            return current;
        return { {}, ju::jmax(te::TimePosition{} + edit->getLength(), barTime(1)) };
    }

    bool loopEnabled() const
    {
        return suspendedPlaybackLoop || edit->getTransport().looping.get();
    }

    void toggleLoop()
    {
        if (edit)
            setLoopEnabled(!loopEnabled());
    }

    void setLoopEnabled(bool enabled)
    {
        if (!ordinaryTransport())
            return;
        if (countInPending() || !punchDestinations.empty())
            return;
        auto& transport = edit->getTransport();
        if (transport.looping.get() == enabled)
            return;
        transport.setLoopRange(loopRange());
        transport.looping = enabled;
        edit->markAsChanged();
        updateControls();
    }

    inline static const ju::Identifier trackHeightProperty { "simpleDawTallTrack" };

    std::vector<te::AudioTrack*> trackHeightTargets() const
    {
        std::vector<te::AudioTrack*> targets;
        if (!edit)
            return targets;
        const bool noSelection = actionSelection.tracks.empty() && actionSelection.clips.empty();
        for (auto* track : visibleTracks())
            if (!drumMaster::isLane(*track)
                && (noSelection || trackIsHighlighted(*track) || trackHasClipContext(*track)))
                targets.push_back(track);
        return targets;
    }

    bool tracksAreMaximized(const std::vector<te::AudioTrack*>& tracks) const
    {
        return !tracks.empty() && std::all_of(tracks.begin(), tracks.end(), [this](auto* track) {
            return heightForTrack(track) == 76;
        });
    }

    void toggleTrackHeights()
    {
        const auto targets = trackHeightTargets();
        const bool maximize = !tracksAreMaximized(targets);
        for (auto* track : targets)
            trackHeightOverrides[track->itemID] = maximize;
        scrollRows(0);
        updateControls();
    }

    int heightForTrack(const te::AudioTrack* track) const
    {
        if (!track)
            return panels.tallTracks ? 76 : 44;
        if (drumMaster::isLane(*track))
            return 44;
        if (const auto found = trackHeightOverrides.find(track->itemID); found != trackHeightOverrides.end())
            return found->second ? 76 : 44;
        return static_cast<bool>(track->state.getProperty(trackHeightProperty, panels.tallTracks)) ? 76 : 44;
    }

    int rowHeight(int row = -1) const { return heightForTrack(row >= 0 ? trackAt(row) : nullptr); }
    static constexpr int headerWidth = 244, timelineHeaderHeight = 102, markerHeight = 20;
    static constexpr int rulerHeight = timelineHeaderHeight + markerHeight;
    static constexpr int rulerLabelHeight = 42, rulerHandleHeight = 27;

    int rowTop(int row) const
    {
        int y = rulerHeight;
        for (int i = firstRow; i < row; ++i)
            y += rowHeight(i);
        for (int i = row; i < firstRow; ++i)
            y -= rowHeight(i);
        return y;
    }

    int rowAt(int y) const
    {
        for (int row = firstRow, top = rulerHeight; row < trackCount(); ++row)
        {
            top += rowHeight(row);
            if (y < top)
                return row;
        }
        return trackCount();
    }

    int rowsOnScreen() const
    {
        return std::max(1, rowAt(std::max(rulerHeight, arrangement.getHeight() - 1)) - firstRow + 1);
    }
    int timelineLeft() const { return panels.mixerOpen ? 0 : headerWidth; }
    double visibleSeconds() const { return ju::jmax(1, arrangement.getWidth() - timelineLeft()) / pixelsPerSecond; }
    double totalSeconds() const
    {
        const auto contentEnd = edit ? edit->getLength().inSeconds() : 0.0;
        const auto head = edit ? edit->getTransport().getPosition().inSeconds() : 0.0;
        return ju::jmax(120.0, ju::jmax(contentEnd, editCursor.inSeconds(), head) + visibleSeconds());
    }

    void scrollRows(int rows)
    {
        int lastFirst = std::max(0, trackCount() - 1);
        int height = trackCount() > 0 ? rowHeight(lastFirst) : 0;
        const auto available = arrangement.getHeight() - rulerHeight;
        while (lastFirst > 0 && height + rowHeight(lastFirst - 1) <= available)
            height += rowHeight(--lastFirst);
        firstRow = ju::jlimit(0, lastFirst, firstRow + rows);
        arrangement.repaint();
    }

    void revealTrack(int row)
    {
        if (row < firstRow)
            scrollRows(row - firstRow);
        else
            while (firstRow < row && rowTop(row) + rowHeight(row) > arrangement.getHeight())
            {
                const auto previous = firstRow;
                scrollRows(1);
                if (firstRow == previous)
                    break;
            }
    }

    void setViewStart(double seconds)
    {
        holdFit = false;
        viewStart = ju::jlimit(0.0, ju::jmax(0.0, totalSeconds() - visibleSeconds()), seconds);
        if (panels.mixerOpen)
            mixerTimeline.refresh(false);
        arrangement.repaint();
    }

    static int timelineWheelPixels(float deltaY) { return ju::roundToInt(deltaY * 72.0f); }

    void scrollArrangementWheelRows(float deltaY)
    {
        const auto pixels = timelineWheelPixels(deltaY);
        if (pixels == 0)
            return;
        // The Mixer overview scrolls in pixels. Arrangement starts on a whole track row.
        const auto rows = ju::jmax(1, ju::roundToInt(static_cast<float>(std::abs(pixels)) / MixerOverview::rowHeight));
        scrollRows(pixels > 0 ? -rows : rows);
    }

    void scrollTimelineWheel(float delta)
    {
        if (delta != 0.0f)
            scrollTime(-delta * visibleSeconds());
    }

    void scrollTime(double seconds) { setViewStart(viewStart + seconds); }

    void scrollBar(int delta)
    {
        if (!edit)
            return scrollTime(delta * 2.0);
        const auto start = te::TimePosition::fromSeconds(viewStart);
        const auto bar = edit->tempoSequence.toBarsAndBeats(start).bars;
        if (bar == 0 && delta < 0)
            return setViewStart(0.0);
        const auto end = barTime(bar + delta);
        scrollTime((end - barTime(bar)).inSeconds());
    }

    void reveal(te::TimePosition time)
    {
        const auto seconds = time.inSeconds();
        if (seconds < viewStart || seconds >= viewStart + visibleSeconds())
            setViewStart(seconds - visibleSeconds() * 0.1);
    }

    int timeX(te::TimePosition time) const
    {
        return timelineLeft() + ju::roundToInt((time.inSeconds() - viewStart) * pixelsPerSecond);
    }

    double timeAt(int x) const { return viewStart + (x - timelineLeft()) / pixelsPerSecond; }

    static ju::String elapsed(double seconds, bool milliseconds)
    {
        const auto ms = static_cast<int64_t>(std::abs(seconds) * 1000.0);
        auto text = ju::String(ms / 60000) + ":" + ju::String(ms / 1000 % 60).paddedLeft('0', 2);
        if (milliseconds)
            text += "." + ju::String(ms % 1000).paddedLeft('0', 3);
        return seconds < 0 ? "-" + text : text;
    }

    static bool isArmed(te::InputDeviceInstance& input, te::EditItemID track)
    {
        return input.getInputDevice().isEnabled() && input.isRecordingEnabled(track);
    }

    static ju::Result toggleInput(te::InputDeviceInstance& input, te::AudioTrack& track, DiagnosticRecorder* diagnostics = nullptr)
    {
        const auto id = track.itemID;
        const bool remove = isArmed(input, id);
        auto& undoManager = track.edit.getUndoManager();
        undoManager.beginNewTransaction(remove ? "Remove input assignment" : "Assign input");
        if (remove)
        {
            const auto result = input.removeTarget(id, &undoManager);
            if (result.failed())
                return result;

            // Tracktion can skip rebuilding on removal when other destinations remain.
            // Request the swap of the audio graph without stopping transport or changing other routes.
            const auto start = diagnostics && diagnostics->enabled(DiagnosticRecorder::engine)
                ? ju::Time::getMillisecondCounterHiRes() : 0;
            track.edit.restartPlayback();
            if (start != 0)
                diagnostics->event(DiagnosticRecorder::engine, "Input routing graph restart request returned",
                                   ju::Time::getMillisecondCounterHiRes() - start);
        }
        else
        {
            // A physical input can have several independent destinations.
            const auto target = input.setTarget(id, false, &undoManager, 0);
            if (!target)
                return ju::Result::fail(target.error());
            input.setRecordingEnabled(id, true);
            const auto start = diagnostics && diagnostics->enabled(DiagnosticRecorder::engine)
                ? ju::Time::getMillisecondCounterHiRes() : 0;
            track.edit.restartPlayback();
            if (start != 0)
                diagnostics->event(DiagnosticRecorder::engine, "Input routing graph restart request returned",
                                   ju::Time::getMillisecondCounterHiRes() - start);
        }
        track.edit.markAsChanged();
        return ju::Result::ok();
    }

    ju::String inputRouteLabel(const te::InputDevice& input) const
    {
#if JUCE_LINUX
        if (const auto* wave = dynamic_cast<const te::WaveInputDevice*>(&input);
            wave && input.getDeviceType() == te::InputDevice::waveDevice)
        {
            const auto& channels = wave->getChannels();
            ju::String label = input.getName();
            if (auto* device = engine.getDeviceManager().deviceManager.getCurrentAudioDevice())
            {
                const auto names = device->getInputChannelNames();
                ju::StringArray routeNames;
                for (const auto& channel : channels)
                    if (const auto name = names[channel.indexInDevice]; name.isNotEmpty())
                        routeNames.add(name);
                if (static_cast<size_t>(routeNames.size()) == channels.size())
                    label = routeNames.joinIntoString(" + ");
            }
            return label + (channels.size() == 2 ? " (Stereo)" : " (Mono)");
        }
#endif
        return input.getName();
    }

    bool canChangeInput(te::AudioTrack& track) const
    {
        if (editingStopped())
            return true;
        if (!canChangeGraph() || !edit->getCurrentPlaybackContext() || !livePluginState(track.state))
            return false;
        for (auto* input : edit->getAllInputDevices())
            if (input->getTargets().contains(track.itemID)
                && (input->isRecording() || input->owner.isTrackDevice() || !input->owner.isEnabled()))
                return false;
        return true;
    }

    // setMonitorMode restarts all transports. Never change device-wide
    // preferences to make a playback assignment or arm operation possible.
    bool canArmInput(te::AudioTrack& track) const
    {
        if (!canChangeInput(track) || drumMaster::isDrum(track) || !trackHasEnabledInput(track))
            return false;
        if (!editingStopped())
            for (auto* input : edit->getAllInputDevices())
                if (input->getTargets().contains(track.itemID)
                    && input->owner.getMonitorMode() != te::InputDevice::MonitorMode::automatic)
                    return false;
        return true;
    }

    void chooseInspectorInput()
    {
        auto* track = inspectorContext == EditingArea::tracks ? actionTrack() : nullptr;
        if (!track || !canChangeInput(*track))
            return;
        const auto type = trackType(*track);
        if (type != TrackType::midi && type != TrackType::audio)
            return;
        if (editingStopped())
        {
            auto& manager = engine.getDeviceManager();
            if (type == TrackType::midi)
            {
                for (const auto& input : manager.getMidiInDevices())
                    if (input->getDeviceType() == te::InputDevice::physicalMidiDevice)
                        input->setEnabled(true);
            }
            else
            {
                for (int i = 0; i < manager.getNumWaveInDevices(); ++i)
                    if (auto* input = manager.getWaveInDevice(i))
                        input->setEnabled(true);
            }
            edit->getTransport().ensureContextAllocated();
        }

        auto* project = edit.get();
        const auto id = track->itemID;
        ju::PopupMenu menu;
        menu.addItem(1, "None");
        ju::StringArray devices;
        const auto kind = type == TrackType::midi ? te::InputDevice::physicalMidiDevice : te::InputDevice::waveDevice;
        for (auto* input : edit->getAllInputDevices())
        {
            auto& device = input->getInputDevice();
            if (device.getDeviceType() == kind && device.isEnabled())
            {
                devices.add(device.getDeviceID());
                menu.addItem(devices.size() + 1, inputRouteLabel(device),
                    editingStopped() || device.getMonitorMode() == te::InputDevice::MonitorMode::automatic,
                    input->getTargets().contains(id));
            }
        }
        const auto choice = menu.show();
        if (choice == 0 || edit.get() != project || !trackForID(id) || !canChangeInput(*trackForID(id)))
            return;
        const auto available = edit->getAllInputDevices();
        if (choice > 1 && std::none_of(available.begin(), available.end(), [&](auto* input) {
                auto& device = input->getInputDevice();
                return device.isEnabled() && device.getDeviceType() == kind
                    && device.getDeviceID() == devices[choice - 2] && !input->isRecording()
                    && (editingStopped() || device.getMonitorMode() == te::InputDevice::MonitorMode::automatic);
            }))
            return;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Choose track input");
        for (auto* input : edit->getAllInputDevices())
        {
            auto& device = input->getInputDevice();
            const bool selected = choice > 1 && device.getDeviceType() == kind
                && device.getDeviceID() == devices[choice - 2];
            if (selected)
            {
                device.setMonitorMode(te::InputDevice::MonitorMode::automatic);
                if (!input->getTargets().contains(id))
                {
                    auto target = input->setTarget(id, false, &undo, 0);
                    if (!target)
                    {
                        undo.undoCurrentTransactionOnly();
                        return report(target.error());
                    }
                    input->setRecordingEnabled(id, false);
                }
            }
            else if (input->getTargets().contains(id))
            {
                const auto result = input->removeTarget(id, &undo);
                if (result.failed())
                {
                    undo.undoCurrentTransactionOnly();
                    return report(result.getErrorMessage());
                }
            }
        }
        edit->markAsChanged();
        requestGraphRestart(*edit);
        updateControls();
    }

    void toggleTrackMute(te::AudioTrack& track)
    {
        if (!mixerLive())
            return;
        edit->getUndoManager().beginNewTransaction("Mute track");
        track.setMute(!track.isMuted(false));
        updateControls();
    }

    void toggleTrackSolo(te::AudioTrack& track)
    {
        if (!mixerLive())
            return;
        edit->getUndoManager().beginNewTransaction("Solo track");
        track.setSolo(!track.isSolo(false));
        updateControls();
    }

    void armInspectorInput()
    {
        if (auto* track = inspectorContext == EditingArea::tracks ? actionTrack() : nullptr)
            armTrackInput(*track);
    }

    bool trackHasEnabledInput(const te::AudioTrack& track) const
    {
        for (auto* input : edit->getAllInputDevices())
            if (input->getInputDevice().isEnabled() && input->getTargets().contains(track.itemID))
                return true;
        return false;
    }

    void armTrackInput(te::AudioTrack& track)
    {
        setTrackInputArmed(track, !trackIsArmed(track));
    }

    void setTrackInputArmed(te::AudioTrack& track, bool armed)
    {
        if (!canArmInput(track))
            return;
        const auto id = track.itemID;
        if (trackIsArmed(track) == armed)
            return;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction(armed ? "Arm track" : "Disarm track");
        for (auto* input : edit->getAllInputDevices())
            if (input->getTargets().contains(id) && input->getInputDevice().isEnabled())
            {
                input->getInputDevice().setMonitorMode(te::InputDevice::MonitorMode::automatic);
                input->setRecordingEnabled(id, armed);
            }
        edit->markAsChanged();
        requestGraphRestart(*edit);
        updateControls();
    }

    bool trackIsArmed(const te::AudioTrack& track) const
    {
        for (auto* input : edit->getAllInputDevices())
            if (isArmed(*input, track.itemID))
                return true;
        return false;
    }

    void pollMeters()
    {
        const auto now = ju::Time::getMillisecondCounterHiRes();
        const auto elapsed = static_cast<float>((now - lastMeterPoll) / 1000.0);
        lastMeterPoll = now;

        std::erase_if(meters, [](const auto& entry) { return entry.second->source == nullptr; });
        const auto pollTrack = [&](te::AudioTrack* track) {
            if (auto* plugin = track->getLevelMeterPlugin())
            {
                auto& meter = meters[track->itemID];
                if (!meter || meter->source.get() != &plugin->measurer)
                    meter = std::make_unique<Meter>(*plugin);
                // The channel tap follows the fader but precedes Tracktion's final muting node.
                meter->poll(elapsed, track->shouldBePlayed());
            }
        };
        // Poll the union of arrangement and Mixer tracks once per meter.
        for (auto* track : arrangementAndMixerTracks())
            pollTrack(track);
        if (panels.mixerOpen)
            for (const auto bus : audioRouting::buses)
                if (auto* track = audioRouting::returnTrack(*edit, bus))
                    pollTrack(track);

        auto* context = panels.mixerOpen ? edit->getCurrentPlaybackContext() : nullptr;
        if (!context)
            masterMixerMeter.reset();
        else
        {
            if (!masterMixerMeter || masterMixerMeter->source.get() != &context->masterLevels)
                masterMixerMeter = std::make_unique<Meter>(context->masterLevels);
            masterMixerMeter->poll(elapsed, true);
        }
    }

    te::EditItemID inspectorPulseTarget() const
    {
        if (!panels.inspectorOpen || activeEditingArea() == EditingArea::window)
            return {};
        if (inspectorContext == EditingArea::tracks)
            return actionSelection.singleTrack();
        if (auto* clip = selectedClip())
            return clip->itemID;
        return {};
    }

    static float pulseBrightness(double milliseconds)
    {
        const auto phase = milliseconds * ju::MathConstants<double>::twoPi / 1000.0;
        return static_cast<float>(0.5 - 0.5 * std::cos(phase));
    }

    static std::optional<float> selectionPulse(te::EditItemID item, te::EditItemID target, double milliseconds)
    {
        if (!item.isValid() || item != target)
            return {};
        return pulseBrightness(milliseconds);
    }

    void updateTransportAppearance()
    {
        const auto pulse = pulseBrightness(ju::Time::getMillisecondCounterHiRes());
        const std::pair<ju::TextButton*, uint32_t> controls[] {
            { recordButton, 0xffa60000 }, { playButton, 0xff006e17 },
            { pauseButton, 0xff735100 }, { loopButton, 0xff18395c },
            { clickButton, 0xff075ba8 }, { countButton, 0xff075ba8 }
        };
        for (const auto& [control, colour] : controls)
        {
            const ju::Colour base(colour);
            control->setColour(ju::TextButton::buttonColourId, base.interpolatedWith(ju::Colours::black, 0.64f));
            if (control->getToggleState())
                control->setColour(ju::TextButton::buttonOnColourId,
                                   base.interpolatedWith(ju::Colours::white, ju::jmap(pulse, 0.18f, 0.50f)));
        }
    }

    std::optional<float> inspectorPulse(te::EditItemID item, double milliseconds) const
    {
        return selectionPulse(item, inspectorPulseTarget(), milliseconds);
    }

    std::optional<float> clipPulse(te::EditItemID item, double milliseconds) const
    {
        const auto target = drumGridHasFocus() ? drumPatternID
            : pianoRollHasFocus() ? pianoRollClip : inspectorPulseTarget();
        return selectionPulse(item, target, milliseconds);
    }

    bool trackIsHighlighted(const te::AudioTrack& track) const
    {
        return actionSelection.tracks.contains(track.itemID);
    }

    bool trackHasClipContext(const te::AudioTrack& track) const
    {
        for (auto* clip : track.getClips())
            if (actionSelection.clips.contains(clip->itemID))
                return true;
        return false;
    }

    int ordinaryTrackNumber(const te::AudioTrack& target) const
    {
        int number = 0;
        for (auto* track : te::getAudioTracks(*edit))
        {
            if (audioRouting::isReturn(*track) || drumMaster::isDrum(*track))
                continue;
            ++number;
            if (track == &target)
                return number;
        }
        return 0;
    }

    static bool missingDrumSample(te::AudioTrack& track)
    {
        if (auto* sampler = drumMaster::sampler(track))
        {
            const auto lane = sampler->state.getChildWithName(drumMaster::laneType);
            return lane[drumMaster::sampleProperty].toString().isNotEmpty()
                && !sampler->resolveSample(lane).existsAsFile();
        }
        return false;
    }

    static void paintMissingMediaHatch(ju::Graphics& g, ju::Rectangle<int> bounds)
    {
        const ju::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(bounds.reduced(2));
        g.setColour(ju::Colour(0xff6b6b6b));
        for (int x = bounds.getX() - bounds.getHeight(); x < bounds.getRight(); x += 8)
            g.drawLine(static_cast<float>(x), static_cast<float>(bounds.getBottom()),
                       static_cast<float>(x + bounds.getHeight()), static_cast<float>(bounds.getY()));
    }

    ju::Rectangle<int> trackPaintBounds(const te::AudioTrack& track, int y, int height) const
    {
        const auto bounds = trackBounds(y, height);
        return drumMaster::isLane(track) ? bounds.withTrimmedLeft(18) : bounds;
    }

    ju::String trackListTitle(const te::AudioTrack& track) const
    {
        if (drumMaster::isDrum(track))
            return track.getName();
        const auto type = trackType(track);
        const auto number = ju::String(ordinaryTrackNumber(track));
        return number + (type == TrackType::midi ? "M " : "A ") + track.getName();
    }

    void paintTrack(ju::Graphics& g, te::AudioTrack& track, int row, int y, ju::Colour colour)
    {
        const auto selected = trackIsHighlighted(track);
        const auto clipContext = trackHasClipContext(track);
        auto bounds = trackPaintBounds(track, y, rowHeight(row));
        const auto pulse = inspectorPulse(track.itemID, ju::Time::getMillisecondCounterHiRes());
        const auto fill = pulse ? ju::jmap(*pulse, 0.19f, 0.48f) : selected ? 0.25f : 0.12f;
        g.setColour(ju::Colour(0xff242424).interpolatedWith(colour, fill));
        g.fillRoundedRectangle(bounds.toFloat(), 4.0f);
        if (selected)
        {
            g.setColour(ju::Colours::white);
            g.drawRoundedRectangle(bounds.toFloat(), 4.0f, 2.0f);
        }
        if (clipContext)
        {
            g.setColour(ju::Colour(0xff78aecf));
            g.drawRoundedRectangle(bounds.reduced(3).toFloat(), 3.0f, 1.5f);
        }
        auto indicators = bounds.removeFromRight(24).reduced(3, 2);
        const auto indicatorHeight = indicators.getHeight() / 3;
        const bool states[] = { track.isMuted(false), track.isSolo(false), trackIsArmed(track) };
        const ju::Colour light[] = { ju::Colours::yellow, ju::Colours::limegreen, ju::Colours::red };
        const ju::String letters[] = { "M", "S", "R" };
        g.setFont(ju::FontOptions(10.0f, ju::Font::bold));
        for (int i = 0; i < 3; ++i)
        {
            auto led = indicators.removeFromTop(indicatorHeight).reduced(0, 1);
            g.setColour(states[i] ? light[i] : ju::Colour(0xff484848));
            g.fillRect(led);
            g.setColour(states[i] && i != 2 ? ju::Colours::black : ju::Colours::white);
            g.drawText(letters[i], led, ju::Justification::centred);
        }
        auto body = bounds.reduced(5, 3);
        auto meter = body.removeFromBottom(8).reduced(1, 1);
        g.setColour(ju::Colours::black);
        g.fillRect(meter);
        if (auto found = meters.find(track.itemID); found != meters.end())
            found->second->reading.paint(g, meter, false);
        g.setColour(colour.withMultipliedBrightness(selected ? 0.95f : 0.45f));
        g.fillRect(body.removeFromLeft(7));
        if (drumMaster::isLane(track) && missingDrumSample(track))
        {
            g.setColour(ju::Colours::grey.withMultipliedBrightness(0.42f));
            g.fillRect(body);
            paintMissingMediaHatch(g, body);
        }
        g.setColour(ju::Colours::white);
        g.setFont(ju::FontOptions(17.0f, ju::Font::bold));
        g.drawFittedText(trackListTitle(track),
                         body.reduced(5, 0),
                         ju::Justification::centredLeft, 1);
    }

    void paintAudioEnvelope(ju::Graphics& g, const te::AudioClipBase& audio,
                            te::ClipPosition position, ju::Rectangle<int> content)
    {
        const auto duration = position.getLength().inSeconds();
        const auto gain = ju::Decibels::decibelsToGain(audio.getGainDB());
        const auto fadeIn = audio.getFadeIn().inSeconds();
        const auto fadeOut = audio.getFadeOut().inSeconds();
        const auto start = position.getStart().inSeconds();
        ju::Path envelope;
        for (int x = content.getX(); x < content.getRight(); ++x)
        {
            const auto offset = ju::jlimit(0.0, duration, timeAt(x) - start);
            const auto attack = fadeIn > 0.0 ? std::min(1.0, offset / fadeIn) : 1.0;
            const auto release = fadeOut > 0.0 ? std::min(1.0, (duration - offset) / fadeOut) : 1.0;
            const auto level = std::min(1.0, gain * 0.5
                * te::AudioFadeCurve::alphaToGainForType(audio.getFadeInType(), static_cast<float>(attack))
                * te::AudioFadeCurve::alphaToGainForType(audio.getFadeOutType(), static_cast<float>(release)));
            const auto y = static_cast<float>(content.getBottom() - 1 - level * (content.getHeight() - 2));
            if (x == content.getX())
                envelope.startNewSubPath(static_cast<float>(x), y);
            else
                envelope.lineTo(static_cast<float>(x), y);
        }
        g.setColour(ju::Colours::cyan);
        g.strokePath(envelope, ju::PathStrokeType(1.5f));
    }

    void paintLoopBoundaries(ju::Graphics& g, const te::Clip& clip, te::TimePosition start,
                             ju::Rectangle<int> bounds)
    {
        const auto count = static_cast<int>(clip.state.getProperty(loopCountProperty, 1));
        if (!clip.isLooping() || count <= 1)
            return;

        auto& tempo = edit->tempoSequence;
        const bool beats = clip.beatBasedLooping();
        const auto beatStart = tempo.toBeats(start);
        const auto timeLength = clip.getLoopLength();
        const auto beatLength = clip.getLoopLengthBeats();
        const auto boundaryAt = [&](int index) {
            return beats ? tempo.toTime(beatStart + beatLength * index) : start + timeLength * index;
        };

        // One glyph per visible position at close zoom. Probe pixel columns so very
        // dense loops never require work proportional to the total repeat count.
        g.setColour(ju::Colours::orange);
        g.setFont(ju::FontOptions(13.0f, ju::Font::bold));
        const auto span = [&](int x) {
            const auto time = te::TimePosition::fromSeconds(timeAt(x));
            return beats ? (tempo.toBeats(time) - beatStart).inBeats() / beatLength.inBeats()
                         : (time - start).inSeconds() / timeLength.inSeconds();
        };
        for (int x = bounds.getX(); x < bounds.getRight(); ++x)
        {
            const auto index = std::ceil(span(x));
            if (index >= 1 && index < count && index < span(x + 1))
            {
                const auto at = timeX(boundaryAt(static_cast<int>(index)));
                g.drawText("=", at - 6, bounds.getCentreY() - 8, 12, 16, ju::Justification::centred);
                x += 8;
            }
        }
    }

    static ju::File waveformFile(te::AudioClipBase& clip)
    {
        if (clip.getAutoTempo() || clip.getWarpTime())
        {
            const auto playback = clip.getPlaybackFile().getFile();
            if (playback.existsAsFile())
                return playback;
        }
        return clip.getOriginalFile();
    }

    void paintAudioWaveform(ju::Graphics& g, te::AudioClipBase& clip, te::ClipPosition position,
                            ju::Rectangle<int> area, const ju::File& file)
    {
        auto& thumb = arrangement.waveform(clip.itemID, file);
        // Map directly to original samples, even while a reverse proxy is rendering.
        const auto speed = clip.getSpeedRatio();
        const auto flip = inverted(clip);
        const auto draw = [&](ju::Rectangle<int> chunk, double begin, double end) {
            ju::Graphics::ScopedSaveState save(g);
            begin *= speed;
            end *= speed;
            if (clip.getIsReversed())
            {
                const auto length = clip.getSourceLength().inSeconds();
                g.addTransform(ju::AffineTransform(-1, 0, static_cast<float>(chunk.getX() + chunk.getRight()),
                                                   0, 1, 0));
                std::swap(begin, end);
                begin = length - begin;
                end = length - end;
            }
            if (!flip)
                return thumb.drawChannels(g, chunk, begin, end, 1.0f);

            // Reflect each channel around its own centre, preserving stereo order.
            const auto channels = thumb.getNumChannels();
            for (int i = 0; i < channels; ++i)
            {
                ju::Graphics::ScopedSaveState channelState(g);
                const int top = chunk.getY() + i * chunk.getHeight() / channels;
                const int bottom = chunk.getY() + (i + 1) * chunk.getHeight() / channels;
                g.addTransform(ju::AffineTransform(1, 0, 0, 0, -1, static_cast<float>(top + bottom)));
                thumb.drawChannel(g, chunk.withY(top).withHeight(bottom - top), begin, end, i, 1.0f);
            }
        };
        const auto origin = position.getStart().inSeconds();
        const auto offset = position.getOffset().inSeconds();
        if (!clip.isLooping() || clip.beatBasedLooping())
        {
            const auto start = offset + timeAt(area.getX()) - origin;
            draw(area, start, start + area.getWidth() / pixelsPerSecond);
            return;
        }
        const auto length = clip.getLoopLength().inSeconds();
        const auto source = clip.getLoopStart().inSeconds();
        for (int x = area.getX(); x < area.getRight();)
        {
            auto phase = std::fmod(std::max(0.0, offset + timeAt(x) - origin), length);
            const auto width = ju::jlimit(1, area.getRight() - x,
                ju::roundToInt((length - phase) * pixelsPerSecond));
            const auto chunk = area.withX(x).withWidth(width);
            draw(chunk, source + phase, source + std::min(length, phase + width / pixelsPerSecond));
            x += width;
        }
    }

    void paintMixedWaveform(ju::Graphics& g, te::AudioTrack& track, int y, int height, ju::Colour colour)
    {
        struct Source
        {
            te::AudioClipBase* clip;
            te::ClipPosition position;
            ju::AudioThumbnail* thumbnail;
            bool inverted;
        };
        std::vector<Source> mixed;
        for (auto* item : track.getClips())
            if (auto* audio = dynamic_cast<te::AudioClipBase*>(item); audio && !audio->isMuted())
            {
                const auto file = waveformFile(*audio);
                if (file.existsAsFile())
                    mixed.push_back({ audio, audio->getPosition(), &arrangement.waveform(audio->itemID, file), inverted(*audio) });
            }
        if (mixed.size() < 2)
            return;

        const auto centre = static_cast<float>(y + 10 + height / 2);
        const auto scale = static_cast<float>(std::max(1, height - 26)) * 0.5f;
        g.setColour(colour);
        bool previousMixed = false;
        for (int x = headerWidth; x < arrangement.getWidth(); ++x)
        {
            const auto left = timeAt(x);
            const auto right = timeAt(x + 1);
            const auto time = te::TimePosition::fromSeconds((left + right) * 0.5);
            float lower = 0.0f, upper = 0.0f;
            int count = 0;
            for (const auto& source : mixed)
            {
                if (!source.position.time.contains(time))
                    continue;
                ++count;
                const auto elapsed = std::max(0.0, left - source.position.getStart().inSeconds());
                auto start = source.position.getOffset().inSeconds() + elapsed;
                auto duration = right - left;
                if (source.clip->isLooping() && !source.clip->beatBasedLooping())
                {
                    const auto length = source.clip->getLoopLength().inSeconds();
                    const auto phase = std::fmod(start, length);
                    start = source.clip->getLoopStart().inSeconds() + phase;
                    duration = std::min(duration, length - phase);
                }
                if (source.thumbnail->getNumChannels() <= 0)
                    continue;
                float lo = 0.0f, hi = 0.0f;
                start *= source.clip->getSpeedRatio();
                duration *= source.clip->getSpeedRatio();
                if (source.clip->getIsReversed())
                    start = source.clip->getSourceLength().inSeconds() - start - duration;
                source.thumbnail->getApproximateMinMax(start, start + duration, 0, lo, hi);
                if (source.inverted)
                {
                    std::swap(lo, hi);
                    lo = -lo;
                    hi = -hi;
                }
                const auto attack = source.clip->getFadeIn().inSeconds();
                const auto release = source.clip->getFadeOut().inSeconds();
                auto gain = ju::Decibels::decibelsToGain(source.clip->getGainDB());
                if (attack > 0.0)
                    gain *= static_cast<float>(std::min(1.0, elapsed / attack));
                if (release > 0.0)
                    gain *= static_cast<float>(juce::jlimit(0.0, 1.0,
                        (source.position.getEnd().inSeconds() - left) / release));
                lower += lo * gain;
                upper += hi * gain;
            }
            if (count > 1)
            {
                g.drawVerticalLine(x, centre - ju::jlimit(-1.0f, 1.0f, upper) * scale,
                                      centre - ju::jlimit(-1.0f, 1.0f, lower) * scale);
                if (!previousMixed)
                {
                    g.setColour(colour.withAlpha(0.5f));
                    g.drawVerticalLine(x, centre - scale, centre + scale);
                    g.setColour(colour);
                }
            }
            previousMixed = count > 1;
        }
    }

    void paintMidiNotes(ju::Graphics& g, te::MidiClip& clip, te::ClipPosition position,
                        ju::Rectangle<int> area, std::optional<int> drumNote = {})
    {
        auto& tempo = edit->tempoSequence;
        const auto origin = tempo.toBeats(position.getStartOfSource());
        const auto pattern = clip.getLoopLengthBeats();
        const auto sourceStart = clip.getLoopStartBeats();
        const auto sourceEnd = sourceStart + pattern;
        const auto visibleStart = tempo.toBeats(te::TimePosition::fromSeconds(timeAt(area.getX())));
        const auto visibleEnd = tempo.toBeats(te::TimePosition::fromSeconds(timeAt(area.getRight())));
        const auto length = pattern.inBeats();
        const double first = length > 0.0 ? std::max(0.0, std::floor((visibleStart - origin).inBeats() / length)) : 0.0;
        const double last = length > 0.0 ? std::ceil((visibleEnd - origin).inBeats() / length) : 0.0;
        for (double repeat = first; repeat <= last;)
        {
            const auto repeatStart = origin + pattern * repeat;
            for (auto* note : clip.getSequence().getNotes())
            {
                if (drumNote && note->getNoteNumber() != *drumNote)
                    continue;
                const auto start = length > 0.0 ? std::max(note->getStartBeat(), sourceStart) : note->getStartBeat();
                const auto end = length > 0.0 ? std::min(note->getEndBeat(), sourceEnd) : note->getEndBeat();
                if (end <= start)
                    continue;
                const auto a = timeX(tempo.toTime(repeatStart + (start - sourceStart)));
                const auto b = timeX(tempo.toTime(repeatStart + (end - sourceStart)));
                const auto pitch = drumNote ? area.getCentreY()
                    : area.getBottom() - 2 - note->getNoteNumber() * ju::jmax(1, area.getHeight() - 3) / 127;
                g.fillRect(a, pitch, ju::jmax(2, b - a), 2);
            }
            if (length <= 0.0)
                break;
            const auto nextPixel = timeX(tempo.toTime(repeatStart)) + 1;
            const auto nextBeat = tempo.toBeats(te::TimePosition::fromSeconds(timeAt(nextPixel)));
            repeat = std::max(repeat + 1.0, std::floor((nextBeat - origin).inBeats() / length));
        }
    }

    void paintDrumLane(ju::Graphics& g, te::AudioTrack& lane, int y, int height, ju::Colour colour)
    {
        auto* master = drumMaster::find(*edit);
        auto* player = drumMaster::sampler(lane);
        if (!master || !player)
            return;
        const auto settings = player->state.getChildWithName(drumMaster::laneType);
        const auto note = static_cast<int>(settings[drumMaster::noteProperty]);
        if (note < 0)
            return;
        for (auto* item : master->getClips())
        {
            auto* clip = dynamic_cast<te::MidiClip*>(item);
            if (!clip)
                continue;
            const auto bounds = clipBounds(clip->getPosition().time, y, height);
            if (bounds.isEmpty())
                continue;
            const ju::Graphics::ScopedSaveState state(g);
            g.reduceClipRegion(bounds);
            g.setColour(colour.withAlpha(clip->isMuted() ? 0.25f : 0.8f));
            paintMidiNotes(g, *clip, clip->getPosition(), bounds, note);
        }
    }

    void paintClip(ju::Graphics& g, te::Clip& clip, int y, int height, ju::Colour colour)
    {
        auto positionInEdit = clip.getPosition();
        positionInEdit.time = displayedClipRange(clip);
        const auto left = timeX(positionInEdit.getStart());
        const auto bounds = clipBounds(positionInEdit.time, y, height);
        if (bounds.isEmpty())
            return;
        const auto selected = actionSelection.clips.contains(clip.itemID);
        if (clip.state.hasProperty(clipShadeProperty) || clip.state.hasProperty(cloneFamilyProperty))
            colour = inspectedClipColour(clip);
        const auto* missing = missingWave(&clip);
        if (missing)
            colour = ju::Colours::grey;
        const auto pulse = clipPulse(clip.itemID, ju::Time::getMillisecondCounterHiRes());
        const auto fill = pulse ? ju::jmap(*pulse, 0.44f, 0.82f) : selected ? 0.56f : 0.27f;
        g.setColour(colour.withMultipliedBrightness(fill));
        g.setOpacity(0.8f);
        g.fillRoundedRectangle(bounds.toFloat(), 4.0f);
        g.setColour(colour);
        g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 4.0f, selected ? 2.0f : 1.0f);

        if (missing)
            paintMissingMediaHatch(g, bounds);
        auto content = bounds.reduced(1, 2);
        auto title = content.removeFromTop(16);
        {
            const ju::Graphics::ScopedSaveState state(g);
            g.reduceClipRegion(content);
            g.setColour(colour);
            if (auto* audio = dynamic_cast<te::AudioClipBase*>(&clip); audio && !missing)
            {
                const auto file = waveformFile(*audio);
                if (file.existsAsFile())
                {
                    if (auto* track = dynamic_cast<te::AudioTrack*>(clip.getTrack()))
                    {
                        auto hideWaveform = [&](te::TimeRange range) {
                            const auto a = timeX(range.getStart());
                            const auto b = timeX(range.getEnd());
                            g.excludeClipRegion(content.withX(a).withWidth(std::max(0, b - a)));
                        };
                        if (!dragPreview && !audio->isMuted())
                            for (auto* other : track->getClips())
                                if (auto* wave = dynamic_cast<te::AudioClipBase*>(other);
                                    wave && wave != audio && !wave->isMuted()
                                    && !missingWave(wave) && wave->getPosition().time.overlaps(positionInEdit.time))
                                    hideWaveform(wave->getPosition().time);
                    }
                    paintAudioWaveform(g, *audio, positionInEdit, content, file);
                }
            }
            else if (auto* midi = dynamic_cast<te::MidiClip*>(&clip))
                paintMidiNotes(g, *midi, positionInEdit, content);
        }
        if (height > 44)
        {
            paintLoopBoundaries(g, clip, positionInEdit.getStart(), bounds);
            const auto role = cloneRole(clip);
            if (role != CloneRole::independent && title.getWidth() >= 20)
            {
                const auto family = clip.state[cloneFamilyProperty].toString();
                const bool hasNumber = title.getWidth() >= 55;
                auto badge = title.removeFromRight(hasNumber ? 43 : 20);
                const auto icon = badge.removeFromLeft(18);
                paintCloneIcon(g, role, icon.getPosition().translated(0, 2));
                if (hasNumber)
                {
                    g.setFont(ju::FontOptions(12.0f, ju::Font::bold));
                    g.drawFittedText(family, badge, ju::Justification::centredLeft, 1);
                }
            }
            if (auto* audio = dynamic_cast<te::AudioClipBase*>(&clip); audio && !missing && !audio->isLooping())
            {
                const auto offset = positionInEdit.getOffset();
                const auto end = (offset + positionInEdit.getLength()) * audio->getSpeedRatio();
                g.setColour(ju::Colours::orange);
                if (offset > te::TimeDuration{} && left >= bounds.getX())
                    g.fillRect(left, bounds.getCentreY() - 3, 6, 6);
                const auto right = timeX(positionInEdit.getEnd());
                if (end.inSeconds() + 1.0e-6 < audio->getSourceLength().inSeconds() && right <= bounds.getRight())
                    g.fillRect(right - 6, bounds.getCentreY() - 3, 6, 6);
            }
            if (auto* midi = dynamic_cast<te::MidiClip*>(&clip); midi && !midi->isLooping())
            {
                auto& tempo = edit->tempoSequence;
                const auto origin = tempo.toBeats(positionInEdit.getStartOfSource());
                const auto start = tempo.toBeats(positionInEdit.getStart()) - origin;
                const auto end = tempo.toBeats(positionInEdit.getEnd()) - origin;
                bool leftTrim = start.inBeats() > 1.0e-6;
                bool rightTrim = end.inBeats() + 1.0e-6
                    < static_cast<double>(clip.state.getProperty(midiTrimExtentProperty, 0.0));
                for (auto* note : midi->getSequence().getNotes())
                {
                    leftTrim |= note->getStartBeat() - te::BeatPosition{} < start;
                    rightTrim |= note->getEndBeat() - te::BeatPosition{} > end;
                }
                g.setColour(ju::Colours::orange);
                if (leftTrim && left >= bounds.getX())
                    g.fillRect(left, bounds.getCentreY() - 3, 6, 6);
                const auto right = timeX(positionInEdit.getEnd());
                if (rightTrim && right <= bounds.getRight())
                    g.fillRect(right - 6, bounds.getCentreY() - 3, 6, 6);
            }
        }
        g.setFont(ju::FontOptions(13.0f, ju::Font::bold));
        g.setColour(ju::Colours::white);
        auto name = clipDisplayName(clip.getName());
        if (missing)
        {
            const auto filename = missing->getOriginalFile().getFileName();
            name = "Missing: " + (filename.isNotEmpty() ? filename : name);
        }
        if (clip.isMuted())
        {
            g.setColour(ju::Colours::yellow);
            g.drawFittedText("M", title.removeFromLeft(15), ju::Justification::centred, 1);
        }
        g.setColour(ju::Colours::white);
        if (clipLock::locked(clip) && title.getWidth() >= 12)
        {
            const auto icon = title.removeFromLeft(15).toFloat();
            const auto x = icon.getCentreX(), y = icon.getCentreY();
            g.drawRoundedRectangle(x - 3, y - 6, 6, 8, 3, 1.5f);
            g.fillRoundedRectangle(x - 5, y - 1, 10, 7, 1.5f);
        }
        if (clipLock::takeMember(clip))
            name = takeNumber(clip) ? takeName(clip, name) : name + " Orig";
        g.drawFittedText(name, title.reduced(4, 0), ju::Justification::centredLeft, 1);
    }

    void paintRecording(ju::Graphics& g, te::AudioTrack& track, int y, int height, ju::Colour colour)
    {
        const ju::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(arrangement.getLocalBounds().withTrimmedLeft(headerWidth));
        for (auto* input : edit->getAllInputDevices())
        {
            const auto file = input->getRecordingFile(track.itemID);
            if (file == ju::File{})
                continue;
            auto live = engine.getRecordingThumbnailManager().getThumbnailFor(file);
            const auto duration = live->thumb->getTotalLength();
            if (duration <= 0.0)
                continue;
            const auto start = timeX(live->punchInTime);
            const auto end = timeX(live->punchInTime + te::TimeDuration::fromSeconds(duration));
            const auto bounds = ju::Rectangle<int>(start, y + 4, ju::jmax(1, end - start), height - 8)
                .getIntersection(arrangement.getLocalBounds().withTrimmedLeft(headerWidth));
            if (bounds.isEmpty())
                continue;
            const auto visibleStart = timeAt(bounds.getX()) - live->punchInTime.inSeconds();
            g.setColour(colour.darker(0.8f));
            g.fillRect(bounds);
            g.setColour(ju::Colours::salmon);
            live->thumb->drawChannels(g, bounds, visibleStart, visibleStart + bounds.getWidth() / pixelsPerSecond, 1.0f);
        }
    }

    void paintArrangement(ju::Graphics& g)
    {
        const auto area = arrangement.getLocalBounds();
        const auto width = area.getWidth();
        g.fillAll(ju::Colour(0xff101010));
        g.setColour(ju::Colour(0xff242424));
        g.fillRect(0, 0, width, rulerHeight);
        g.setFont(ju::FontOptions(14.0f, ju::Font::bold));
        g.setColour(ju::Colours::white);
        if (!panels.mixerOpen)
            g.drawText("TRACKS", 10, 0, 64, 56, ju::Justification::centredLeft);
        if (!edit)
        {
            g.drawText("Choose File > New or Open", area, ju::Justification::centred);
            return;
        }

        const bool timelineVisible = g.clipRegionIntersects(area.withTrimmedLeft(timelineLeft()));
        if (timelineVisible)
        {
            const auto start = te::TimePosition::fromSeconds(viewStart);
            const auto end = te::TimePosition::fromSeconds(viewStart + visibleSeconds());
            const auto firstBar = edit->tempoSequence.toBarsAndBeats(start).bars;
            const auto lastBar = edit->tempoSequence.toBarsAndBeats(end).bars;
            const ju::Graphics::ScopedSaveState state(g);
            g.reduceClipRegion(area.withTrimmedLeft(timelineLeft()));
            g.setFont(ju::FontOptions(13.0f));
            for (int bar = firstBar; bar <= lastBar; ++bar)
            {
                const auto barStart = barTime(bar);
                const auto x = timeX(barStart);
                const auto next = timeX(barTime(bar + 1));
                g.setColour(ju::Colour(0xff454545));
                g.drawVerticalLine(x, 0, static_cast<float>(area.getHeight()));
                if (next - x >= 28 || bar % 4 == 0)
                {
                    g.setColour(ju::Colours::white);
                    g.drawText(ju::String(bar + 1), x + 4, 0, 50, 20, ju::Justification::centredLeft);
                }
                const auto signatureAtBar = edit->tempoSequence.getTimeSigAt(barStart).numerator.get();
                const auto startBeat = edit->tempoSequence.toBeats(barStart);
                if (signatureAtBar > 0 && (next - x) / signatureAtBar >= 9)
                    for (int beat = 1; beat < signatureAtBar; ++beat)
                    {
                        const auto at = edit->tempoSequence.toTime(startBeat + te::BeatDuration::fromBeats(beat));
                        g.setColour(ju::Colour(0xff282828));
                        g.drawVerticalLine(timeX(at), 8, static_cast<float>(area.getHeight()));
                    }
            }
            const auto step = pixelsPerSecond >= 100.0 ? 1.0 : pixelsPerSecond >= 25.0 ? 2.0 : 10.0;
            for (auto second = std::ceil(viewStart / step) * step; second <= end.inSeconds(); second += step)
            {
                g.setColour(ju::Colour(0xffdedede));
                g.drawText(elapsed(second, false), timeX(te::TimePosition::fromSeconds(second)) + 4,
                           20, 62, 21, ju::Justification::centredLeft);
            }
        }
        const auto tracks = visibleTracks();
        for (int row = firstRow, y = rulerHeight; row < tracks.size() && y < arrangement.getHeight(); y += rowHeight(row), ++row)
        {
            auto& track = *tracks[row];
            const auto colour = track.getColour().isTransparent() ? palette(row) : track.getColour();
            paintTrack(g, track, row, y, colour);
            if (!timelineVisible)
            {
                g.setColour(ju::Colour(0xff353535));
                g.drawHorizontalLine(y + rowHeight(row) - 1, 0, static_cast<float>(width));
                continue;
            }
            if (drumMaster::isLane(track))
                paintDrumLane(g, track, y, rowHeight(row), colour);
            te::Clip* front = nullptr;
            const auto paint = [&](te::Clip& clip) {
                const auto target = dragPreview && actionSelection.clips.contains(clip.itemID) ? row + dragRowDelta : row;
                paintClip(g, clip, rowTop(target), rowHeight(target), colour);
            };
            // Partial passes leave the longer members exposed outside their bounds.
            for (auto* clip : track.getClips())
                if (midiTake(*clip) && !visibleTake(*clip))
                    paint(*clip);
            for (auto* clip : track.getClips())
            {
                if (!visibleTake(*clip))
                    continue;
                if (actionSelection.clips.size() == 1 && actionSelection.clips.contains(clip->itemID)
                    && (dynamic_cast<te::WaveAudioClip*>(clip) || midiTake(*clip)))
                    front = clip;
                else
                    paint(*clip);
            }
            if (front)
                paint(*front);
            if (!dragPreview)
                paintMixedWaveform(g, track, y, rowHeight(row), colour);

            // Overlay both envelopes after all clip fills and MIX waveform exclusions.
            for (auto* clip : track.getClips())
            {
                auto* audio = dynamic_cast<te::AudioClipBase*>(clip);
                if (!visibleTake(*clip))
                    continue;
                const auto target = dragPreview && actionSelection.clips.contains(clip->itemID) ? row + dragRowDelta : row;
                if (!audio || missingWave(audio) || rowHeight(target) <= 44)
                    continue;
                auto pos = audio->getPosition();
                pos.time = displayedClipRange(*audio);
                auto content = clipBounds(pos.time, rowTop(target), rowHeight(target)).reduced(1, 2);
                content.removeFromTop(16);
                const ju::Graphics::ScopedSaveState overlay(g);
                if (g.reduceClipRegion(content))
                    paintAudioEnvelope(g, *audio, pos, content);
            }
            if (edit->getTransport().isRecording())
                paintRecording(g, track, y, rowHeight(row), colour);
            g.setColour(ju::Colour(0xff353535));
            g.drawHorizontalLine(y + rowHeight(row) - 1, 0, static_cast<float>(width));
        }
        if (!timelineVisible)
            return;
        const ju::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(area.withTrimmedLeft(timelineLeft()));
        if (const auto& range = displayedWindow())
        {
            const auto left = timeX(range->getStart());
            const auto right = timeX(range->getEnd());
            g.setColour(ju::Colour(0x504273aa));
            g.fillRect(left, 0, right - left, area.getHeight());
            g.setColour(ju::Colour(0xff6b9ce0));
            g.drawVerticalLine(left, 0, static_cast<float>(area.getHeight()));
            g.drawVerticalLine(right, 0, static_cast<float>(area.getHeight()));
        }
        g.setColour(ju::Colours::white);
        const auto cursorX = timeX(editCursor);
        g.drawVerticalLine(cursorX, 0, static_cast<float>(area.getHeight()));
        ju::Path cursorMarker;
        cursorMarker.addTriangle(static_cast<float>(cursorX - 5), 0.0f,
                                 static_cast<float>(cursorX + 5), 0.0f,
                                 static_cast<float>(cursorX), 7.0f);
        g.fillPath(cursorMarker);
        g.setFont(ju::FontOptions(13.0f, ju::Font::bold));
        for (auto handle : { RulerHandle::cursor, RulerHandle::centre, RulerHandle::start, RulerHandle::end })
        {
            const auto bounds = rulerHandle(handle).reduced(2, 1).toFloat();
            if (bounds.isEmpty())
                continue;
            const bool activeHandle = pressedRulerHandle == handle;
            g.setColour(activeHandle ? ju::Colour(0xffffc65b) : ju::Colour(0xff30475b));
            g.fillRoundedRectangle(bounds, 4.0f);
            g.setColour(activeHandle ? ju::Colours::black : ju::Colour(0xffa5c5dd));
            if (handle == RulerHandle::start || handle == RulerHandle::end)
                g.drawVerticalLine(ju::roundToInt(bounds.getCentreX()), bounds.getY() + 5.0f, bounds.getBottom() - 5.0f);
            else
                g.drawText(handle == RulerHandle::cursor ? "Edit cursor" : "Time window", bounds.toNearestInt(),
                           ju::Justification::centred);
        }
        if ((!countInPending() && edit->getTransport().isPlaying()) || paused)
        {
            g.setColour(edit->getTransport().isRecording() ? ju::Colours::red : ju::Colours::limegreen);
            const auto x = static_cast<float>(timeX(edit->getTransport().getPosition()));
            g.drawLine(x, 0, x, static_cast<float>(area.getHeight()), 2.0f);
        }
    }

    void mouseDown(const ju::MouseEvent& event) override
    {
        if (!edit || (!event.mods.isLeftButtonDown() && !event.mods.isRightButtonDown()))
            return;
        if (event.eventComponent == &inspector || event.eventComponent == &inspectorControls
            || inspectorControls.isParentOf(event.eventComponent))
        {
            auto* component = event.eventComponent;
            const auto contains = [component](ju::Component* control) {
                return control == component || control->isParentOf(component);
            };
            if (contains(&inspectorEffects))
                beginEffectGesture(event);
            if (effectsEditor.isVisible() && !contains(&inspectorEffects)
                && !std::any_of(effectButtons.begin(), effectButtons.end(), contains))
                closeEffectsEditor();
            actionSelection.requestedArea = EditingArea::inspector;
        }
        else if (event.eventComponent == &effectsEditor || effectsEditor.isParentOf(event.eventComponent))
            actionSelection.requestedArea = EditingArea::window;
        else if (pianoRoll.isParentOf(event.eventComponent) && event.eventComponent != &pianoRoll.close)
            return focusPianoRoll();
        else if (drumEditor.isParentOf(event.eventComponent) && event.eventComponent != &drumEditor.close)
            return focusDrumEditor();
        updateControls();
    }

    ju::Rectangle<int> trackBounds(int y, int height) const
    {
        return { 2, y + 2, headerWidth - 5, height - 4 };
    }

    te::TimeRange displayedClipRange(const te::Clip& clip) const
    {
        for (const auto& change : clipDragPlan)
            if (change.clip == &clip)
                return change.position.time;
        return clip.getPosition().time;
    }

    // Repeated clicks reach even perfectly coincident audio clips. Resolve
    // cycling on release so a drag always moves the selected layer.
    te::Clip* midiMemberAt(te::Clip& member, ju::Point<int> point, int row, bool cycle) const
    {
        te::Clip* first = nullptr;
        bool next = false;
        const auto takes = alternativesFor(&member);
        for (auto it = takes.rbegin(); it != takes.rend(); ++it)
            for (auto* clip : it->second)
            {
                if (!clipBounds(clip->getPosition().time, rowTop(row), rowHeight(row)).contains(point))
                    continue;
                if (!first)
                    first = clip;
                if (next || (!cycle && visibleTake(*clip)))
                    return clip;
                next = cycle && clip == &member;
            }
        return first;
    }

    te::Clip* arrangementClipAt(ju::Point<int> point, te::EditItemID cycleAfter = te::EditItemID{}) const
    {
        if (point.x < headerWidth || point.y < rulerHeight)
            return nullptr;
        const auto row = rowAt(point.y);
        te::Clip* top = nullptr;
        bool next = false;
        if (auto* track = trackAt(row))
        {
            if (auto* selected = selectedClip(); selected && midiTake(*selected) && selected->getTrack() == track
                && clipBounds(selected->getPosition().time, rowTop(row), rowHeight(row)).contains(point))
                return selected;
            const auto clips = track->getClips();
            for (int i = clips.size(); --i >= 0;)
            {
                auto* clip = clips[i];
                if (!clipBounds(clip->getPosition().time, rowTop(row), rowHeight(row)).contains(point))
                    continue;
                if (!top && midiTake(*clip))
                    return midiMemberAt(*clip, point, row, false);
                if (!visibleTake(*clip))
                    continue;
                if (!top)
                    top = clip;
                if (!dynamic_cast<te::WaveAudioClip*>(top))
                    return top;
                if (!dynamic_cast<te::WaveAudioClip*>(clip))
                    continue;
                if (next || (!cycleAfter.isValid() && actionSelection.clips.size() == 1
                             && actionSelection.clips.contains(clip->itemID)))
                    return clip;
                next = clip->itemID == cycleAfter;
            }
        }
        return top;
    }

    void selectVisibleMembers(te::Clip& clip, bool toggle)
    {
        actionSelection.selectClip(clip.itemID, toggle);
        const bool selected = actionSelection.clips.contains(clip.itemID);
        for (const auto& entry : alternativesFor(&clip))
            for (auto* member : entry.second)
                if (selected && visibleTake(*member))
                    actionSelection.clips.insert(member->itemID);
                else
                    actionSelection.clips.erase(member->itemID);
    }

    ClipDragEdge clipEdgeAt(const te::Clip& clip, int x) const
    {
        if (clipLock::takeMember(clip))
            return ClipDragEdge::none;
        const auto left = timeX(clip.getPosition().getStart());
        const auto right = timeX(clip.getPosition().getEnd());
        if (right - left < 16)
            return ClipDragEdge::none;
        if (x - left < 6)
            return ClipDragEdge::start;
        if (right - x <= 6)
            return ClipDragEdge::end;
        return ClipDragEdge::none;
    }

    ju::Rectangle<int> clipBounds(te::TimeRange range, int y, int height) const
    {
        const auto left = timeX(range.getStart());
        const auto right = timeX(range.getEnd());
        return ju::Rectangle<int>(left, y + 3, ju::jmax(2, right - left), height - 6)
            .getIntersection({ headerWidth, y + 3, arrangement.getWidth() - headerWidth, height - 6 });
    }

    ju::Rectangle<int> arrangementAreaBounds(EditingArea area) const
    {
        auto bounds = arrangement.getLocalBounds();
        if (area == EditingArea::tracks)
            return bounds.removeFromLeft(headerWidth);
        return bounds.withTrimmedLeft(headerWidth);
    }

    void paintArrangementSelection(ju::Graphics& g) const
    {
        if (!edit || panels.mixerOpen)
            return;
        if (trackDropIndicator)
        {
            g.setColour(ju::Colour(0xff78d0ff));
            g.fillRect(2, std::clamp(*trackDropIndicator - 1, rulerHeight, arrangement.getHeight() - 3),
                       headerWidth - 4, 3);
        }
        if (!selectionBox.isEmpty())
        {
            g.setColour(ju::Colours::white.withAlpha(0.13f));
            g.fillRect(selectionBox);
            g.setColour(ju::Colours::white);
            g.drawRect(selectionBox);
        }
        const auto active = activeEditingArea();
        g.setColour(ju::Colours::white);
        if (active == EditingArea::timeline || active == EditingArea::tracks)
            g.drawRect(arrangementAreaBounds(active), 2);
        if ((active != EditingArea::timeline && active != EditingArea::inspector)
            || actionSelection.clips.empty())
            return;

        // Keep selection outlines visible above the ruler range and overlapping clips.
        const auto tracks = visibleTracks();
        for (int row = firstRow, y = rulerHeight; row < tracks.size() && y < arrangement.getHeight(); y += rowHeight(row), ++row)
            for (auto* clip : tracks[row]->getClips())
                if (visibleTake(*clip) && actionSelection.clips.contains(clip->itemID))
                    if (const auto bounds = clipBounds(displayedClipRange(*clip), y, rowHeight(row)); !bounds.isEmpty())
                        g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 4.0f, 2.0f);
    }

    void openClipEditor(const ju::MouseEvent& event)
    {
        if (!edit || !event.mods.isLeftButtonDown() || event.mods.isShiftDown()
            || event.x < headerWidth || event.y < rulerHeight)
            return;
        const auto row = rowAt(event.y);
        auto* track = trackAt(row);
        if (!track)
            return;
        if (auto* clip = arrangementClipAt(event.getPosition()))
        {
            if (midiTake(*clip) && !visibleTake(*clip) && !selectMidiMember(*clip))
                return;
            auto* midi = dynamic_cast<te::MidiClip*>(clip);
            if (!midi)
                return;

            setMixerOpen(false);
            if (drumMaster::isMaster(*track))
            {
                selection = row;
                return openDrumEditor(*midi);
            }
            hideDrumEditor();
            suspendEffectsEditor();
            slideEditorOut({});
            const bool entering = !pianoRoll.isVisible();
            selection = row;
            actionSelection.setClips({ midi->itemID });
            pianoRollClip = midi->itemID;
            hideExport();
            pianoRoll.setVisible(true);
            pianoRoll.toFront(false);
            resized();
            focusPianoRoll();
            if (entering)
                slideEditorIn(pianoRoll);
            return;
        }
    }

    const std::optional<te::TimeRange>& displayedWindow() const
    {
        return rulerDragged && pressedRulerHandle != RulerHandle::cursor ? rangeFeedback : timeSelection;
    }

    ju::Rectangle<int> rulerHandle(RulerHandle handle) const
    {
        const auto width = arrangement.getWidth() - timelineLeft();
        if (width <= 0 || handle == RulerHandle::none)
            return {};
        const auto right = arrangement.getWidth() - 1;
        if (handle == RulerHandle::cursor)
        {
            const auto x = timeX(editCursor);
            if (x < timelineLeft() || x > right)
                return {};
            const auto handleWidth = std::min(width, 82);
            return { std::clamp(x - handleWidth / 2, timelineLeft(), right + 1 - handleWidth),
                     rulerLabelHeight + 1, handleWidth, rulerHandleHeight };
        }

        const auto& range = displayedWindow();
        constexpr int boundaryWidth = 26;
        if (!range || range->isEmpty() || width <= 2 * boundaryWidth)
            return {};
        const auto left = std::clamp(timeX(range->getStart()), timelineLeft(), right);
        const auto end = std::clamp(timeX(range->getEnd()), timelineLeft(), right);
        const auto centreWidth = std::min(112, width - 2 * boundaryWidth);
        const auto centreX = std::clamp(left + (end - left - centreWidth) / 2,
            timelineLeft() + boundaryWidth, right + 1 - boundaryWidth - centreWidth);
        const auto y = rulerLabelHeight + rulerHandleHeight + 4;
        if (handle == RulerHandle::centre)
            return { centreX, y, centreWidth, rulerHandleHeight };
        const auto x = handle == RulerHandle::start
            ? std::clamp(left - boundaryWidth / 2, timelineLeft(), centreX - boundaryWidth)
            : std::clamp(end - boundaryWidth / 2, centreX + centreWidth, right + 1 - boundaryWidth);
        return { x, y, boundaryWidth, rulerHandleHeight };
    }

    RulerHandle rulerHandleAt(ju::Point<int> point) const
    {
        for (auto handle : { RulerHandle::cursor, RulerHandle::centre, RulerHandle::start, RulerHandle::end })
            if (rulerHandle(handle).contains(point))
                return handle;
        return RulerHandle::none;
    }

    void arrangementDoubleClick(const ju::MouseEvent& event)
    {
        ++midiClickGeneration;
        if (event.mods.isLeftButtonDown() && !event.mods.isShiftDown() && canNavigateTimeline())
        {
            switch (rulerHandleAt(event.getPosition()))
            {
                case RulerHandle::cursor:
                    editCursor = {};
                    reveal(editCursor);
                    updateControls();
                    return;
                case RulerHandle::centre:
                    clearTimeSelection();
                    return;
                default: break;
            }
        }
        openClipEditor(event);
    }

    struct TrackReorder
    {
        juce::ValueTree parent;
        std::vector<juce::ValueTree> order;
        int insertionRow = 0;
        bool rootOrder = false;
    };

    std::optional<TrackReorder> trackReorderAt(ju::Point<int> point) const
    {
        if (!canChangeGraph() || point.x < 0 || point.x >= headerWidth
            || point.y < rulerHeight || point.y >= arrangement.getHeight())
            return {};
        const int row = rowAt(point.y);
        if (row < 0 || row >= trackCount())
            return {};
        return planTrackReorder(visibleTracks(), row, point.y >= rowTop(row) + rowHeight(row) / 2);
    }

    std::optional<TrackReorder> planTrackReorder(const ju::Array<te::AudioTrack*>& tracks,
                                                 int targetRow, bool after) const
    {
        auto* anchor = trackForID(trackDragAnchor);
        auto* target = tracks[targetRow];
        if (!canChangeGraph() || !anchor || !target || drumMaster::isMaster(*anchor) || !actionSelection.tracks.contains(trackDragAnchor))
            return {};
        const bool lanes = drumMaster::isLane(*anchor);
        const auto parent = anchor->state.getParent();
        // A drop over a visible drum lane can target the lane itself or one
        // boundary of the enclosing group, depending on the source.
        int indicatorRow = targetRow + (after ? 1 : 0);
        if (!lanes && drumMaster::isLane(*target))
            target = drumMaster::find(*edit);
        if (!target || target->state.getParent() != parent || drumMaster::isLane(*target) != lanes)
            return {};

        if (!lanes && drumMaster::isMaster(*target))
        {
            if (!after)
                return {};
            indicatorRow = tracks.indexOf(target);
            if (after)
            {
                ++indicatorRow;
                while (auto* lane = tracks[indicatorRow])
                {
                    if (!drumMaster::isLane(*lane))
                        break;
                    ++indicatorRow;
                }
            }
        }

        std::vector<juce::ValueTree> current, moved, remaining;
        for (auto* track : tracks)
        {
            if (track->state.getParent() != parent || drumMaster::isLane(*track) != lanes)
                continue;
            if (drumMaster::isMaster(*track))
                continue;
            current.push_back(track->state);
            auto& list = actionSelection.tracks.contains(track->itemID) ? moved : remaining;
            list.push_back(track->state);
        }
        if (moved.size() != actionSelection.tracks.size() || moved.empty())
            return {};
        if (drumMaster::isMaster(*target))
            remaining.insert(remaining.begin(), moved.begin(), moved.end());
        else
        {
            auto at = std::find(remaining.begin(), remaining.end(), target->state);
            if (at == remaining.end())
                return {};
            remaining.insert(at + (after ? 1 : 0), moved.begin(), moved.end());
        }
        if (remaining == current)
            return {};
        return TrackReorder { parent, std::move(remaining), indicatorRow, !lanes };
    }

    void applyTrackReorder(const TrackReorder& plan)
    {
        if (!canChangeGraph())
            return;
        auto parent = plan.parent;
        if (!parent.isValid() || (parent != edit->state && !parent.isAChildOf(edit->state))
            || std::any_of(plan.order.begin(), plan.order.end(), [&](auto tree) { return tree.getParent() != parent; }))
            return;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction(plan.rootOrder ? "Reorder tracks" : "Reorder drum lanes");
        std::vector<int> slots;
        for (const auto& track : plan.order)
            slots.push_back(parent.indexOf(track));
        std::sort(slots.begin(), slots.end());
        // Swap only the participating slots. Interleaved lanes and protected
        // processing tracks keep their positions even for multi-strip moves.
        for (size_t i = 0; i < plan.order.size(); ++i)
        {
            const int from = parent.indexOf(plan.order[i]), to = slots[i];
            if (from == to)
                continue;
            parent.moveChild(from, to, &undo);
            if (from > to + 1)
                parent.moveChild(to + 1, from, &undo);
        }
        undo.beginNewTransaction();
        edit->markAsChanged();
        selection = visibleTracks().indexOf(trackForID(trackDragAnchor));
    }

    void arrangementDown(const ju::MouseEvent& event)
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::selection, "Arrangement mouse-down completed", 5);
        if (!edit || (panels.mixerOpen && (event.x < timelineLeft() || event.y >= rulerHeight))
            || (!event.mods.isLeftButtonDown() && !event.mods.isRightButtonDown()))
            return;
        ++midiClickGeneration;
        cycleMidi = false;
        const bool toggle = event.mods.isRightButtonDown();
        const auto area = event.x < timelineLeft() ? EditingArea::tracks : EditingArea::timeline;
        resetRulerDrag();
        trackDragAnchor = {};
        trackDropIndicator.reset();
        dragPreview.reset();
        clipDragPlan.clear();
        clipDragSelection.reset();
        clipDragEdge = ClipDragEdge::none;
        clipDragged = false;
        dragError.clear();
        dragRowDelta = 0;
        dragItem = {};
        boxAnchor.reset();
        selectionBox = {};
        arrangementRightPress = arrangementRightWheel = arrangementRightDragged = arrangementRightPan = false;
        rightArrangementItem = {};
        const auto row = rowAt(event.y);
        const auto y = rowTop(row);
        auto* track = event.y >= rulerHeight ? trackAt(row) : nullptr;
        const auto hitTrack = track && trackBounds(y, rowHeight(row)).contains(event.getPosition());
        if (!toggle && hitTrack)
        {
            auto meterBounds = trackPaintBounds(*track, y, rowHeight(row)).withTrimmedRight(24).reduced(5, 3);
            if (meterBounds.removeFromBottom(8).contains(event.getPosition()))
                if (auto found = meters.find(track->itemID); found != meters.end() && found->second->reading.overload)
                {
                    found->second->resetPeak();
                    updateControls();
                    return;
                }
        }
        if (toggle)
        {
            arrangementRightPress = true;
            rightArrangementArea = area;
            if (canNavigateTimeline() && rulerHandleAt(event.getPosition()) == RulerHandle::centre)
            {
                pressedRulerHandle = RulerHandle::centre;
                arrangement.repaint();
                commandManager.commandStatusChanged();
                return;
            }
            if (area == EditingArea::tracks && hitTrack)
                rightArrangementItem = track->itemID;
            else if (auto* clip = arrangementClipAt(event.getPosition()))
                rightArrangementItem = clip->itemID;
            arrangementRightPan = area == EditingArea::timeline && event.y >= rulerHeight && !rightArrangementItem.isValid();
            return;
        }
        if (area == EditingArea::timeline && event.y < rulerHeight)
        {
            pressedRulerHandle = rulerHandleAt(event.getPosition());
            if (pressedRulerHandle != RulerHandle::none)
            {
                if (canNavigateTimeline())
                {
                    dragAnchor = editCursor.inSeconds();
                    arrangement.repaint();
                    commandManager.commandStatusChanged();
                }
                else
                    resetRulerDrag();
            }
            else
            {
                draggingRange = canNavigateTimeline();
                dragAnchor = timeAt(event.x);
                seek(dragAnchor);
            }
            return;
        }
        if (arrangement.isShowing())
            arrangement.grabKeyboardFocus();
        actionSelection.requestedArea = area;
        if (area == EditingArea::timeline)
            actionSelection.tracks.clear();
        if (area == EditingArea::tracks)
        {
            if (hitTrack)
            {
                if (drumMaster::isLane(*track) && !actionSelection.tracks.contains(track->itemID)
                    && !event.mods.isAnyModifierKeyDown())
                    auditionLane(*track);
                recordTrackSelection("Arrangement track selection", track);
                if (!panels.mixerOpen && effectsEditor.target && effectsEditor.target->track != track->itemID)
                    closeEffectsEditor();
                if (canChangeGraph() && event.x < headerWidth - 24)
                    trackDragAnchor = track->itemID;
                if (!trackDragAnchor.isValid() || !actionSelection.tracks.contains(track->itemID))
                {
                    actionSelection.selectTrack(track->itemID);
                    selectDrumVelocityLane(track);
                }
                selection = row;
            }
            else
            {
                actionSelection.selectTrack({});
                selection = -1;
            }
        }
        else if (auto* clip = arrangementClipAt(event.getPosition()))
        {
            if (!panels.mixerOpen && effectsEditor.isVisible())
            {
                if (dynamic_cast<te::MidiClip*>(clip))
                {
                    const auto outgoing = effectsSnapshot();
                    suspendEffectsEditor();
                    slideEditorOut(outgoing);
                }
                else
                    closeEffectsEditor();
            }
            selection = row;
            // Keep an existing group until a click resolves or a drag starts.
            const bool draggable = dynamic_cast<te::WaveAudioClip*>(clip) || dynamic_cast<te::MidiClip*>(clip);
            const bool wasSelected = actionSelection.clips.contains(clip->itemID);
            if (midiTake(*clip) && (!visibleTake(*clip) || (!wasSelected && needsMidiAudition(*clip))))
            {
                if (!selectMidiMember(*clip))
                    return;
            }
            else if (!draggable || !wasSelected)
                selectVisibleMembers(*clip, false);
            cycleMidi = wasSelected && midiTake(*clip) && actionSelection.clips.size() == 1
                && event.getNumberOfClicks() == 1 && canSelectTake();
            cycleAudioTake = wasSelected && clipLock::takeMember(*clip) && !midiTake(*clip)
                && selectedClip() && event.getNumberOfClicks() == 1 && canSelectTake();
            cycleAudio = wasSelected && !clipLock::takeMember(*clip) && actionSelection.clips.size() == 1
                && dynamic_cast<te::WaveAudioClip*>(clip);
            if (draggable)
            {
                dragItem = clip->itemID;
                // Never promote a protected selection into a drag after Stop.
                if (canEditClips())
                    clipDragSelection = actionSelection.clips;
                if (wasSelected)
                    clipDragEdge = clipEdgeAt(*clip, event.x);
                dragAnchor = timeAt(event.x);
            }
        }
        else
        {
            selection = track ? row : -1;
            actionSelection.clips.clear();
            boxAnchor = event.getPosition();
        }
        updateControls();
    }

    void updateSelectionBox(ju::Point<int> position)
    {
        const auto bounds = arrangementAreaBounds(EditingArea::timeline).withTrimmedTop(rulerHeight);
        selectionBox = ju::Rectangle<int>(std::min(boxAnchor->x, position.x), std::min(boxAnchor->y, position.y),
            std::abs(boxAnchor->x - position.x) + 1, std::abs(boxAnchor->y - position.y) + 1).getIntersection(bounds);
        auto& items = actionSelection.clips;
        items.clear();
        const auto tracks = visibleTracks();
        for (int row = firstRow, y = rulerHeight; row < tracks.size() && y < bounds.getBottom(); y += rowHeight(row), ++row)
            for (auto* clip : tracks[row]->getClips())
                if ((midiTake(*clip) || visibleTake(*clip)) && clipBounds(clip->getPosition().time, y, rowHeight(row)).intersects(selectionBox))
                    items.insert(clip->itemID);
        if (!panels.mixerOpen && !items.empty() && effectsEditor.isVisible())
            closeEffectsEditor();
    }

    te::TimePosition snapRulerPosition(double time, bool earlier) const
    {
        const auto limit = te::Edit::getMaximumEditEnd().inSeconds();
        time = std::clamp(time, 0.0, limit);
        if (timelineSnap() > snapOff)
            return te::TimePosition::fromSeconds(snapSeconds(time, earlier));
        constexpr double offIncrement = 0.010;
        return te::TimePosition::fromSeconds(
            std::min(nearestRangeDivision(time / offIncrement, earlier), std::floor(limit / offIncrement)) * offIncrement);
    }

    static std::optional<te::TimeRange> windowBetween(te::TimePosition first, te::TimePosition second)
    {
        if (first == second)
            return {};
        return te::TimeRange(std::min(first, second), std::max(first, second));
    }

    void resetRulerDrag()
    {
        draggingRange = rulerDragged = false;
        pressedRulerHandle = RulerHandle::none;
        rangePreview.reset();
        rangeFeedback.reset();
    }

    void updateDragPreview(double pointerTime, std::optional<int> pointerRow = std::nullopt)
    {
        if (draggingRange)
        {
            const auto limit = te::Edit::getMaximumEditEnd().inSeconds();
            const auto anchor = std::clamp(dragAnchor, 0.0, limit);
            const auto pointer = std::clamp(pointerTime, 0.0, limit);
            const auto displacement = pointer - anchor;
            const auto origin = snapRulerPosition(anchor, false);
            const auto destination = snapRulerPosition(origin.inSeconds() + displacement, displacement < 0.0);
            rangePreview = windowBetween(origin, destination);
            rangeFeedback = windowBetween(te::TimePosition::fromSeconds(anchor), te::TimePosition::fromSeconds(pointer));
        }
        else if (dragItem.isValid())
        {
            dragPreview.reset();
            clipDragPlan.clear();
            dragError.clear();
            const auto tracks = visibleTracks();
            auto* anchor = te::findClipForID(*edit, dragItem);
            if (!anchor)
                return;
            if (clipDragSelection && *clipDragSelection != actionSelection.clips)
                return;
            const auto clips = selectedClips();
            const auto edge = clipDragEdge;
            if (edge == ClipDragEdge::none && pointerRow && !tracks[*pointerRow])
                return;
            auto* source = dynamic_cast<te::AudioTrack*>(anchor->getTrack());
            if (!source)
                return;
            dragRowDelta = edge == ClipDragEdge::none && pointerRow ? *pointerRow - tracks.indexOf(source) : 0;
            if (clipDragSelection && dragRowDelta != 0)
                for (auto* clip : clips)
                {
                    const auto row = tracks.indexOf(dynamic_cast<te::AudioTrack*>(clip->getTrack()));
                    if (row < 0)
                        return;
                    dragRowDelta = std::clamp(dragRowDelta, -row, tracks.size() - 1 - row);
                }
            const auto start = anchor->getPosition().getStart();
            const auto reference = edge == ClipDragEdge::end ? anchor->getPosition().getEnd() : start;
            const auto raw = pointerTime - dragAnchor;
            const auto gridOrigin = snapRulerPosition(reference.inSeconds(), false);
            const auto delta = raw == 0.0 ? te::TimeDuration{}
                : snapRulerPosition(gridOrigin.inSeconds() + raw, raw < 0.0) - gridOrigin;
            const auto plan = [&](te::TimeDuration shift) {
                if (edge == ClipDragEdge::none)
                    return movePlan(clips, dragRowDelta, shift, &dragError);

                std::vector<ClipChange> combined;
                for (auto* clip : clips)
                {
                    const auto members = resizeClip(*clip, edge == ClipDragEdge::start, shift);
                    if (members.empty())
                        return std::vector<ClipChange>{};
                    for (const auto& change : members)
                    {
                        const auto existing = std::find_if(combined.begin(), combined.end(),
                            [&](const auto& item) { return item.clip == change.clip; });
                        if (existing == combined.end())
                            combined.push_back(change);
                        else if (existing->position != change.position || existing->loopTime != change.loopTime
                            || existing->loopBeats != change.loopBeats)
                            return std::vector<ClipChange>{};
                    }
                }
                return combined;
            };

            clipDragPlan = plan(delta);
            auto applied = delta;
            if (clipDragPlan.empty() && delta != te::TimeDuration{} && dragError.isEmpty() && !plan({}).empty())
            {
                // Find the first collective time/source limit without mutating any clips.
                double allowed = 0.0, rejected = 1.0;
                for (int i = 0; i < 42; ++i)
                {
                    const auto fraction = (allowed + rejected) * 0.5;
                    if (plan(te::TimeDuration::fromSeconds(fraction * delta.inSeconds())).empty())
                        rejected = fraction;
                    else
                        allowed = fraction;
                }
                applied = te::TimeDuration::fromSeconds(allowed * delta.inSeconds());
                clipDragPlan = plan(applied);
            }
            if (applied == te::TimeDuration{} && dragRowDelta == 0)
                clipDragPlan.clear();
            if (!clipDragPlan.empty())
                dragPreview = start + applied;
        }
    }

    int dragTargetRow(const ju::MouseEvent& event) const
    {
        if (trackCount() == 0 || arrangement.getHeight() <= rulerHeight)
            return -1;
        const auto y = std::clamp(event.y, rulerHeight, arrangement.getHeight() - 1);
        return std::clamp(rowAt(y), 0, trackCount() - 1);
    }

    bool updateRulerGesture(const ju::MouseEvent& event)
    {
        if (!draggingRange && pressedRulerHandle == RulerHandle::none)
            return false;
        if (!canNavigateTimeline())
        {
            resetRulerDrag();
            arrangement.repaint();
            return true;
        }

        const auto displacement = event.getDistanceFromDragStartX() / pixelsPerSecond;
        rulerDragged = rulerDragged || displacement != 0.0;
        if (!rulerDragged)
            return true;
        if (draggingRange)
            updateDragPreview(dragAnchor + displacement);
        else if (pressedRulerHandle == RulerHandle::cursor)
        {
            editCursor = displacement == 0.0 ? te::TimePosition::fromSeconds(dragAnchor)
                : snapRulerPosition(dragAnchor + displacement, displacement < 0.0);
        }
        else if (timeSelection)
        {
            const auto start = timeSelection->getStart();
            const auto end = timeSelection->getEnd();
            const auto limit = te::Edit::getMaximumEditEnd();
            rangePreview = timeSelection;
            if (displacement != 0.0)
            {
                const auto anchor = pressedRulerHandle == RulerHandle::end ? end : start;
                const auto requested = anchor.inSeconds() + displacement;
                const auto target = snapRulerPosition(requested, displacement < 0.0);
                if (pressedRulerHandle == RulerHandle::centre)
                    rangePreview = *timeSelection + std::clamp(target - start, te::TimePosition{} - start, limit - end);
                else if (pressedRulerHandle == RulerHandle::start)
                    rangePreview = windowBetween(requested >= end.inSeconds() ? end : std::min(target, end), end);
                else
                    rangePreview = windowBetween(start, requested <= start.inSeconds() ? start : std::max(start, target));
            }
            rangeFeedback = rangePreview;
        }
        arrangement.repaint();
        return true;
    }

    void arrangementDrag(const ju::MouseEvent& event)
    {
        if (!edit)
            return;
        if (arrangementRightPress)
        {
            arrangementRightDragged |= event.getDistanceFromDragStart() >= 5;
            if (arrangementRightDragged && pressedRulerHandle != RulerHandle::none)
            {
                resetRulerDrag();
                arrangement.repaint();
            }
            return;
        }
        if (trackDragAnchor.isValid())
        {
            trackDropIndicator.reset();
            if (event.getDistanceFromDragStart() >= 5)
                if (const auto target = trackReorderAt(event.getPosition()))
                    trackDropIndicator = rowTop(target->insertionRow);
            arrangement.repaint();
            return;
        }
        if (updateRulerGesture(event))
            return;
        if (boxAnchor && event.getDistanceFromDragStart() >= 5)
        {
            updateSelectionBox(event.getPosition());
            updateControls();
        }
        else if (clipDragSelection && canEditClips() && dragItem.isValid() && (clipDragged || event.getDistanceFromDragStart() >= 5))
        {
            clipDragged = true;
            updateDragPreview(timeAt(event.x), dragTargetRow(event));
            arrangement.repaint();
        }
    }

    void setTimeSelection(te::TimeRange range)
    {
        if (!canNavigateTimeline())
            return;
        timeSelection = range;
        edit->getTransport().setLoopRange(range);
        edit->markAsChanged();
    }

    void finishDrag()
    {
        if (rangePreview && !rangePreview->isEmpty())
        {
            setTimeSelection(*rangePreview);
            report("Time selection set");
        }
        else if (dragError.isNotEmpty())
            warnPlacement(dragError);
        else if (!clipDragPlan.empty())
            applyClipChanges(clipDragPlan, clipDragEdge == ClipDragEdge::none ? "Move clips" : "Resize clips");
    }

    void fitWindowToSelectedClips()
    {
        std::optional<te::TimeRange> bounds;
        for (auto* clip : selectedClips())
        {
            const auto range = clip->getPosition().time;
            bounds = bounds ? te::TimeRange(std::min(bounds->getStart(), range.getStart()),
                                        std::max(bounds->getEnd(), range.getEnd())) : range;
        }
        if (bounds && !bounds->isEmpty())
            setTimeSelection(*bounds);
    }

    void arrangementUp(const ju::MouseEvent& event)
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::selection, "Arrangement mouse-up completed", 5);
        if (std::exchange(arrangementRightPress, false))
        {
            if (pressedRulerHandle == RulerHandle::centre)
            {
                resetRulerDrag();
                if (canNavigateTimeline() && !arrangementRightWheel && !arrangementRightDragged
                    && event.getDistanceFromDragStart() < 5
                    && rulerHandleAt(event.getPosition()) == RulerHandle::centre)
                    fitWindowToSelectedClips();
                updateControls();
                return;
            }
            if (!edit || arrangementRightWheel || arrangementRightDragged || event.getDistanceFromDragStart() >= 5)
                return;
            if (rightArrangementArea == EditingArea::timeline)
            {
                if (auto* clip = te::findClipForID(*edit, rightArrangementItem))
                {
                    selection = visibleTracks().indexOf(dynamic_cast<te::AudioTrack*>(clip->getTrack()));
                    selectVisibleMembers(*clip, true);
                }
                else
                    return;
            }
            else if (auto* track = trackForID(rightArrangementItem))
            {
                recordTrackSelection("Arrangement right-click selection", track);
                if (!panels.mixerOpen && effectsEditor.target && effectsEditor.target->track != track->itemID)
                    closeEffectsEditor();
                actionSelection.selectTrack(rightArrangementItem, true);
                if (auto* single = actionTrack())
                {
                    selection = visibleTracks().indexOf(single);
                    selectDrumVelocityLane(single);
                }
                else
                    selection = -1;
            }
            else
                return;
            actionSelection.requestedArea = rightArrangementArea;
            if (arrangement.isShowing())
                arrangement.grabKeyboardFocus();
            updateControls();
            return;
        }
        if (trackDragAnchor.isValid())
        {
            if (event.getDistanceFromDragStart() >= 5)
            {
                if (const auto target = trackReorderAt(event.getPosition()))
                    applyTrackReorder(*target);
            }
            else if (auto* track = trackForID(trackDragAnchor))
            {
                actionSelection.selectTrack(track->itemID);
                selectDrumVelocityLane(track);
            }
            trackDragAnchor = {};
            trackDropIndicator.reset();
            updateControls();
            return;
        }
        if (updateRulerGesture(event))
        {
            const bool rangeChanged = rulerDragged && pressedRulerHandle != RulerHandle::cursor;
            const auto next = rangePreview;
            resetRulerDrag();
            if (rangeChanged && next != timeSelection)
            {
                if (next)
                    setTimeSelection(*next);
                else
                    clearTimeSelection();
            }
            updateControls();
            return;
        }
        if (edit && boxAnchor)
        {
            if (event.getDistanceFromDragStart() >= 5 || !selectionBox.isEmpty())
                updateSelectionBox(event.getPosition());
        }
        else if (clipDragSelection && canEditClips() && dragItem.isValid() && (clipDragged || event.getDistanceFromDragStart() >= 5))
        {
            updateDragPreview(timeAt(event.x), dragTargetRow(event));
            finishDrag();
        }
        else if (dragItem.isValid() && !clipDragged && event.getDistanceFromDragStart() < 5)
        {
            auto* clip = cycleAudio ? arrangementClipAt(event.getPosition(), dragItem) : nullptr;
            actionSelection.setClips({ clip ? clip->itemID : dragItem });
            if (cycleAudioTake)
            {
                // Cycle whole alternatives, including fragmented Originals.
                auto* member = selectedClip();
                const auto takes = alternativesFor(member);
                if (member && takes.size() > 1)
                {
                    auto current = takes.find(takeNumber(*member));
                    if (current != takes.end())
                        changeTake(TakeAction::select, std::prev(current == takes.begin() ? takes.end() : current)->first);
                }
            }
            // Wait for JUCE to distinguish a repeat click from opening the editor.
            if (cycleMidi)
            {
                const auto safe = ju::Component::SafePointer<MainGui>(this);
                ju::Timer::callAfterDelay(ju::MouseEvent::getDoubleClickTimeout(),
                    [safe, generation = midiClickGeneration, id = dragItem, point = event.getPosition()] {
                        if (!safe || safe->midiClickGeneration != generation)
                            return;
                        auto* current = safe->selectedClip();
                        if (!current || current->itemID != id || !midiTake(*current))
                            return;
                        const int row = safe->rowAt(point.y);
                        if (safe->trackAt(row) == current->getTrack())
                            if (auto* target = safe->midiMemberAt(*current, point, row, true); target && target != current)
                                safe->selectMidiMember(*target);
                    });
            }
        }
        boxAnchor.reset();
        selectionBox = {};
        dragItem = {};
        dragPreview.reset();
        clipDragPlan.clear();
        clipDragSelection.reset();
        resetRulerDrag();
        updateControls();
    }

    static bool isHybridMidiInput(const te::InputDevice& device)
    {
        const auto* midi = dynamic_cast<const te::MidiInputDevice*>(&device);
        return midi && (device.getDeviceType() == te::InputDevice::physicalMidiDevice
                       || te::HostedAudioDeviceInterface::isHostedMidiInputDevice(*midi));
    }

    void updateLiveMidiTarget()
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::selection, "Live MIDI target synchronization", 2);
        if (!edit)
            return;
        auto& target = edit->simpleDawLiveMidiTarget;
        const auto publish = [&](uint64_t id) {
            if (target.load(std::memory_order_relaxed) != id)
                target.store(id, std::memory_order_relaxed);
        };
        // Tracktion stores recording enablement on each input destination.
        // Read current instances so device and graph replacements need no cache invalidation.
        te::EditItemID armed;
        for (auto* input : edit->getAllInputDevices())
        {
            auto& device = input->getInputDevice();
            if (!isHybridMidiInput(device) || !device.isEnabled())
                continue;
            for (auto* destination : input->destinations)
            {
                if (!destination->recordEnabled || !destination->targetID.isValid() || destination->targetID == armed)
                    continue;
                auto* track = te::findAudioTrackForID(*edit, destination->targetID);
                if (!track || trackType(*track) != TrackType::midi || drumMaster::isDrum(*track))
                    continue;
                if (armed.isValid())
                {
                    publish(std::numeric_limits<uint64_t>::max());
                    return;
                }
                armed = track->itemID;
            }
        }
        auto* selected = actionTrack();
        const auto preferred = armed.isValid() ? armed
            : selected && trackType(*selected) == TrackType::midi && !drumMaster::isDrum(*selected)
                ? selected->itemID : te::EditItemID{};
        publish(preferred.getRawID());
        if (preferred.isValid() && edit->getCurrentPlaybackContext() == nullptr
            && engine.getDeviceManager().deviceManager.getCurrentAudioDevice() != nullptr)
        {
            const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::engine,
                                                   "Live MIDI selection allocates playback context");
            edit->getTransport().ensureContextAllocated();
        }
    }

    bool refreshDiagnosticEffectEditor()
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::effects, "Effects editor update", 2);
        return effectsEditor.refresh();
    }

    void updateControls(bool periodic = false)
    {
        updateLiveMidiTarget();
        refreshControls(periodic);
    }

    void refreshControls(bool periodic = false)
    {
        const EffectTiming refreshTiming(diagnostics, "Controls refresh including Mixer", periodic);
#if SIMPLEDAW_ENABLE_SOUNDFONT
        if (soundFontPanel)
            soundFontPanel->setEnabled(ordinaryTransport());
#endif
        if (effectsEditor.isOpen() && !refreshDiagnosticEffectEditor())
        {
            hideEffectsEditor();
            report("The edited effect is no longer available");
        }
        playButton->setToggleState(playActive(), ju::dontSendNotification);
        pauseButton->setToggleState(paused, ju::dontSendNotification);
        loopButton->setToggleState(edit && loopEnabled(), ju::dontSendNotification);
        clickButton->setToggleState(settings.getBoolValue("metronomeEnabled"), ju::dontSendNotification);
        countButton->setToggleState(settings.getBoolValue("countInEnabled"), ju::dontSendNotification);
        if (!canEditClips())
        {
            loopTarget = {};
            if (parameterGesture && (clipSlider(*parameterGesture) || !mixerLive()))
            {
                mixerGestureValues.clear();
                finishParameterGesture(*parameterGesture);
            }
        }
        if (clipDragSelection && !canEditClips())
        {
            clipDragSelection.reset();
            clipDragPlan.clear();
            dragPreview.reset();
        }
        const bool allowCreation = canChangeGraph() && canAddTrack();
        for (auto* control : trackCreationButtons)
            control->setEnabled(allowCreation);
        recordButton->setToggleState(recordActive(), ju::dontSendNotification);
        inspectorButton->setToggleState(inspectorVisible(), ju::dontSendNotification);
        fitProject->setEnabled(edit != nullptr);
        fitSelection->setEnabled(edit && (!selectedClips().empty()
            || (timeSelection && timeSelection->getLength().inSeconds() > 0.0)));
        mixerButton->setToggleState(panels.mixerOpen, ju::dontSendNotification);
        refreshAutomationWorkspace();
        const bool autoOn = !edit || mixerAutomation::enabled(*edit);
        autoReadButton.setEnabled(ordinaryTransport() && !edit->isRendering());
        autoReadButton.setToggleState(autoOn, ju::dontSendNotification);
        autoReadButton.setButtonText(autoOn ? "Auto ON" : "Auto OFF");
        updateTransportAppearance();
        if (edit)
        {
            std::erase_if(actionSelection.clips, [this](auto id) { return !te::findClipForID(*edit, id); });
            for (auto* clip : selectedClips())
                if (clipLock::takeMember(*clip))
                {
                    if (visibleTake(*clip))
                        actionSelection.clips.insert(clip->itemID);
                    else
                        actionSelection.clips.erase(clip->itemID);
                }
            if (!actionSelection.tracks.empty())
            {
                const auto visible = arrangementAndMixerTracks();
                std::erase_if(actionSelection.tracks, [this, &visible](auto id) {
                    return !visible.contains(trackForID(id));
                });
            }
        }
        const auto heightTargets = trackHeightTargets();
        heightButton->setEnabled(!heightTargets.empty());
        heightButton->setButtonText(tracksAreMaximized(heightTargets) ? "MAX" : "MIN");
        refreshDrumGrid();
        auto* editedMidiClip = edit && pianoRollClip.isValid()
            ? dynamic_cast<te::MidiClip*>(te::findClipForID(*edit, pianoRollClip)) : nullptr;
        if (editedMidiClip && midiTake(*editedMidiClip))
            if (auto* selected = dynamic_cast<te::MidiClip*>(selectedClip()); selected
                && selected->state["simpleDawTakeGroup"] == editedMidiClip->state["simpleDawTakeGroup"])
            {
                editedMidiClip = selected;
                pianoRollClip = selected->itemID;
            }
        if (!editedMidiClip)
        {
            hidePianoRoll();
            pianoRollClip = {};
        }
        const auto active = activeEditingArea();
        const bool pianoFocused = pianoRollHasFocus();
        pianoRoll.refresh(editedMidiClip, !panels.mixerOpen && pianoRoll.isVisible()
            && editedMidiClip && canEditNotes(*editedMidiClip), pianoFocused);
        const auto playing = edit && edit->getTransport().isPlaying();
        if (!panels.mixerOpen)
            pianoRoll.updatePlayback(playing ? std::optional { edit->getTransport().getPosition() } : std::nullopt,
                                     true, ju::Time::getMillisecondCounterHiRes());
        if (!panels.mixerOpen && actionSelection.requestedArea && actionSelection.requestedArea != active)
            actionSelection.requestedArea = active;
        if (!panels.mixerOpen && active != EditingArea::inspector && active != EditingArea::window)
        {
            const auto oldContext = inspectorContext;
            inspectorContext = active;
            if (oldContext != inspectorContext)
                resized();
        }

        EffectTiming inspectorTiming(diagnostics, "Inspector refresh", periodic);
        ju::String description;
        ju::String inspectorDetails;
        if (inspectorContext == EditingArea::tracks)
            inspectorDetails = "TRACK";
        else if (inspectorContext == EditingArea::timeline)
            inspectorDetails = "CLIP";
        const bool busMode = panels.mixerOpen;
        const auto inspectorTarget = resolveInspectorChannel();
        auto* channelTrack = inspectorTarget.track;
        auto* inspectorTrack = busMode ? nullptr : channelTrack;
        auto* inspectorClip = !busMode && inspectorContext == EditingArea::timeline ? selectedClip() : nullptr;
        auto* channelList = inspectorTarget.plugins;
        auto volume = inspectorTarget.fader;
        const auto trackState = channelTrack ? channelTrack->state
            : volume ? volume->state : ju::ValueTree{};
        const auto clipState = inspectorClip ? inspectorClip->state : ju::ValueTree{};
        for (auto* slider : { &inspectorVolume, &inspectorPan, &inspectorEQ[0], &inspectorEQ[1], &inspectorEQ[2] })
            slider->setParameterContext(trackState);
        for (auto* slider : { &inspectorGain, &inspectorFadeIn, &inspectorFadeOut, &inspectorVelocity, &inspectorTranspose })
            slider->setParameterContext(clipState);
        const auto inspectorRole = inspectorClip ? cloneRole(*inspectorClip) : CloneRole::independent;
        if (inspectorTrack)
        {
            description = inspectorTrack->getName();
            const auto row = ordinaryTrackNumber(*inspectorTrack);
            const auto type = trackType(*inspectorTrack);
            if (drumMaster::isMaster(*inspectorTrack))
                inspectorDetails += "\nDRUM MASTER";
            else if (drumMaster::isLane(*inspectorTrack))
                inspectorDetails += "\nDRUM LANE";
            else
                inspectorDetails += "\n" + ju::String(row) + (type == TrackType::audio ? "A" : type == TrackType::midi ? "M" : "")
                + "  " + trackTypeName(type);
        }
        else if (inspectorClip)
        {
            description = takeName(*inspectorClip, clipDisplayName(inspectorClip->getName()));
            const auto position = inspectorClip->getPosition();
            inspectorDetails += dynamic_cast<te::MidiClip*>(inspectorClip) ? "\nMIDI" : "\nAudio";
            if (auto* track = inspectorClip->getTrack())
                inspectorDetails += "  " + track->getName();
            if (inspectorRole != CloneRole::independent)
                inspectorDetails += (inspectorRole == CloneRole::parent ? "  Parent " : "  Clone ")
                    + inspectorClip->state[cloneFamilyProperty].toString() + "." + inspectorClip->state[cloneOrderProperty].toString();
            inspectorDetails += "\nStart " + ju::String(position.getStart().inSeconds(), 3)
                + " s\nLength " + ju::String(position.getLength().inSeconds(), 3) + " s";
        }
        else if (inspectorContext == EditingArea::timeline && !actionSelection.clips.empty())
            inspectorDetails += "\n" + ju::String(static_cast<int>(actionSelection.clips.size())) + " clips selected";
        if (inspector.role != inspectorRole)
        {
            inspector.role = inspectorRole;
            inspector.repaint();
        }
        inspector.setText(busMode ? ju::String("BUS INSPECTOR")
                          : inspectorDetails.isEmpty() ? "INSPECTOR" : "INSPECTOR\n" + inspectorDetails,
                          ju::dontSendNotification);
        const bool liveInspector = mixerLive();
        const bool canEditInspector = editingStopped() && (channelList || inspectorClip);
        auto* colour = static_cast<ju::Button*>(colourInspectorButtons.front());
        colour->setVisible(inspectorTrack || inspectorClip);
        const bool writableItem = !inspectorClip || familyWritable(*inspectorClip);
        colour->setEnabled(canEditMetadata() && (inspectorTrack || inspectorClip) && writableItem);
        if (inspectorTrack || inspectorClip)
            colour->setColour(ju::TextButton::buttonColourId,
                              inspectorTrack ? trackColour(*inspectorTrack) : inspectedClipColour(*inspectorClip));
        inspectorName.setVisible(inspectorTrack || inspectorClip);
        inspectorName.setEnabled(inspectorClip ? canRenameClip(*inspectorClip) : inspectorTrack && canEditMetadata());
        if (!inspectorName.isBeingEdited())
            inspectorName.setText(description, ju::dontSendNotification);
        for (auto* control : inspectorButtons)
            control->setVisible(busMode ? channelList != nullptr : inspectorTrack && !drumMaster::isDrum(*inspectorTrack));
        for (size_t index = 0; index < busSelectors.size(); ++index)
        {
            busSelectors[index].setEnabled(edit != nullptr);
            busSelectors[index].setToggleState(index == static_cast<size_t>(inspectorBus), ju::dontSendNotification);
        }
        auto* mute = static_cast<ju::Button*>(trackInspectorToggles[0]);
        auto* solo = static_cast<ju::Button*>(trackInspectorToggles[1]);
        mute->setVisible(channelList != nullptr);
        solo->setVisible(busMode ? channelTrack != nullptr : inspectorTrack != nullptr);
        for (auto* button : { mute, solo })
            button->setEnabled(liveInspector);
        if (busMode && channelList)
        {
            mute->setToggleState(inspectorBusMuted(), ju::dontSendNotification);
            const auto bus = selectedFxBus();
            solo->setToggleState(bus && audioRouting::isBusSoloed(*edit, *bus), ju::dontSendNotification);
        }
        inspectorMeter.setVisible(channelList != nullptr);
        inspectorMeterTrack = channelTrack ? channelTrack->itemID : te::EditItemID{};
        if (auto* meter = inspectorMeterSource(); meter && meter->source != nullptr)
            inspectorMeter.setReading(busMode ? meter->stereo : meter->trackStereo);
        else
            inspectorMeter.setReading({});
        for (auto* control : { &inspectorVolume, &inspectorPan })
        {
            control->setVisible(volume != nullptr);
            control->setEnabled(volume && canMixParameter(inspectorTarget, control == &inspectorVolume ? MixerStrip::gain : MixerStrip::balance));
        }
        if (volume)
        {
            if (!inspectorVolume.isMouseButtonDown())
                inspectorVolume.setValue(*mixerParameterValue(inspectorTarget, MixerStrip::gain), ju::dontSendNotification);
            if (!inspectorPan.isMouseButtonDown())
                inspectorPan.setValue(*mixerParameterValue(inspectorTarget, MixerStrip::balance), ju::dontSendNotification);
        }
        refreshAutomationDot(inspectorVolume, inspectorTarget, MixerStrip::gain);
        refreshAutomationDot(inspectorPan, inspectorTarget, MixerStrip::balance);
        auto* sendTrack = inspectorTrack;
        const auto masterState = mixerSwitchValue(inspectorTarget, MixerStrip::masterSend);
        const bool sendLayoutChanged = inspectorMasterSend.isVisible() != masterState.has_value();
        inspectorMasterSend.setVisible(masterState.has_value());
        inspectorMasterSend.setEnabled(masterState && sendTrack && canChangeMasterSend(*sendTrack, false));
        inspectorMasterSend.setToggleState(masterState.value_or(false), ju::dontSendNotification);
        for (size_t index = 0; index < inspectorSends.size(); ++index)
        {
            auto& slider = inspectorSends[index];
            const auto level = mixerParameterValue(inspectorTarget, static_cast<MixerStrip::Parameter>(MixerStrip::fx1Send + index));
            slider.setParameterContext(level ? sendTrack->state : ju::ValueTree{});
            slider.setVisible(level.has_value());
            slider.setEnabled(level.has_value() && canMixParameter(inspectorTarget, static_cast<MixerStrip::Parameter>(MixerStrip::fx1Send + index)));
            if (level && parameterGesture != &slider && !slider.isMouseButtonDown())
                slider.setValue(*level, ju::dontSendNotification);
            refreshAutomationDot(slider, inspectorTarget, static_cast<MixerStrip::Parameter>(MixerStrip::fx1Send + index));
        }
        if (sendLayoutChanged && !panels.mixerOpen && panels.inspectorOpen)
            resized();
        if (inspectorTrack)
        {
            static_cast<ju::Button*>(trackInspectorToggles[0])->setToggleState(inspectorTrack->isMuted(false), ju::dontSendNotification);
            static_cast<ju::Button*>(trackInspectorToggles[1])->setToggleState(inspectorTrack->isSolo(false), ju::dontSendNotification);
        }
        const bool isDrum = inspectorTrack && drumMaster::isDrum(*inspectorTrack);
        const bool drumMasterSelected = isDrum && drumMaster::isMaster(*inspectorTrack);
        const bool laneSelected = isDrum && !drumMasterSelected;
        const bool laneLayoutChanged = drumCollapse.isVisible() != drumMasterSelected
            || drumAudition.isVisible() != laneSelected;
        drumAudition.setVisible(laneSelected);
        drumAudition.setEnabled(laneSelected && editingStopped());
        drumKitButton.setVisible(isDrum);
        drumKitButton.setButtonText(drumMasterSelected ? "ADD LANE" : "DRUM SAMPLE");
        drumKitButton.setEnabled(isDrum && canChangeGraph() && (!drumMasterSelected
            || drumMaster::lanes(*inspectorTrack).size() < drumMaster::maxLanes));
        drumCollapse.setVisible(drumMasterSelected);
        drumCollapse.setEnabled(drumMasterSelected && canEditMetadata());
        if (drumMasterSelected)
            drumCollapse.setButtonText(static_cast<bool>(inspectorTrack->state[drumMaster::collapsedProperty])
                                       ? "EXPAND" : "COLLAPSE");
        const bool hasInstrumentSection = inspectorTrack && !isDrum && trackType(*inspectorTrack) == TrackType::midi;
        const bool instrumentLayoutChanged = instrumentChoice.isVisible() != hasInstrumentSection;
        instrumentLabel.setVisible(hasInstrumentSection);
        instrumentChoice.setVisible(hasInstrumentSection);
        instrumentEdit.setVisible(hasInstrumentSection);
        instrumentChoice.setEnabled(hasInstrumentSection && browserDestination(inspectorTarget, true));
        if (hasInstrumentSection)
        {
            const auto kind = instrumentKind(*inspectorTrack);
            instrumentChoice.setButtonText(kind == InstrumentKind::external ? trackSynth(*inspectorTrack)->getName()
                : ju::String(kind == InstrumentKind::fourOsc ? "Four Oscillator"
                             : kind == InstrumentKind::soundFont ? "SoundFont Player" : "None"));
            instrumentEdit.setEnabled(ordinaryTransport() && (kind == InstrumentKind::external
#if SIMPLEDAW_ENABLE_SOUNDFONT
                || kind == InstrumentKind::soundFont
#endif
            ));
            instrumentEdit.setTooltip(kind == InstrumentKind::fourOsc
                ? "The dedicated Four Oscillator editor is planned" : "Open instrument editor");
        }
        if (instrumentLayoutChanged || laneLayoutChanged)
            resized();
        for (auto* control : trackInputButtons)
        {
            control->setVisible(inspectorTrack && !isDrum);
            control->setEnabled(canEditInspector);
        }
        auto* overdub = static_cast<ju::Button*>(trackInputButtons[2]);
        overdub->setVisible(hasInstrumentSection);
        const bool enabledOverdub = hasInstrumentSection && midiOverdub(*inspectorTrack);
        overdub->setToggleState(enabledOverdub, ju::dontSendNotification);
        overdub->setButtonText(enabledOverdub ? "OVERDUB ON" : "OVERDUB OFF");
        if (inspectorTrack)
        {
            ju::StringArray assigned;
            bool armed = false;
            for (auto* input : edit->getAllInputDevices())
            {
                // Tracktion getTargets() excludes disabled devices.
                if (input->getTargets().contains(inspectorTrack->itemID))
                {
                    armed |= isArmed(*input, inspectorTrack->itemID);
                    assigned.add(inputRouteLabel(input->getInputDevice()));
                }
            }
            static_cast<ju::Button*>(trackInputButtons[0])->setButtonText(
                assigned.isEmpty() ? ju::String("INPUT") : assigned.joinIntoString(", "));
            static_cast<ju::Button*>(trackInputButtons[1])->setToggleState(armed, ju::dontSendNotification);
            const bool inputAllowed = !isDrum && canChangeInput(*inspectorTrack);
            trackInputButtons[0]->setEnabled(inputAllowed);
            trackInputButtons[1]->setEnabled(inputAllowed && !assigned.isEmpty() && canArmInput(*inspectorTrack));
        }
        auto* eq = channelEQ(channelList);
        for (size_t index = 0; index < inspectorEQ.size(); ++index)
        {
            auto& slider = inspectorEQ[index];
            slider.setVisible(channelList != nullptr);
            slider.setEnabled(canMixParameter(inspectorTarget, static_cast<MixerStrip::Parameter>(MixerStrip::lowEQ + index)));
            if (!slider.isMouseButtonDown())
                slider.setValue(mixerParameterValue(inspectorTarget,
                    static_cast<MixerStrip::Parameter>(MixerStrip::lowEQ + index)).value_or(0.0), ju::dontSendNotification);
        }
        eqBypass.setVisible(channelList != nullptr);
        eqBypass.setEnabled(eq && canBypass(*eq));
        EffectsEditor::updateBypassIndicator(eqBypass, eq && !eq->isEnabled());
        inspectorEffects.setVisible(channelList != nullptr);
        for (auto* button : effectButtons)
            button->setVisible(channelList != nullptr);
        size_t effectCount = 0;
        if (!channelList)
        {
            if (!inspectorEffectsModel.rows.empty())
            {
                inspectorEffectsModel.rows.clear();
                inspectorEffects.updateContent();
            }
        }
        else
        {
            const auto effects = inspectorEffectsList(inspectorTarget);
            effectCount = effects.size();
            auto& ids = actionSelection.effects;
            std::erase_if(ids, [&](auto id) {
                return std::none_of(effects.begin(), effects.end(), [id](auto* p) { return p->itemID == id; });
            });
            if (inspectorEffectsModel.rows.size() != effects.size())
                inspectorEffects.updateContent();
            inspectorEffectsModel.syncAppearance(effects);
            ju::SparseSet<int> rows;
            te::Plugin* selected = nullptr;
            for (int i = 0; i < static_cast<int>(effects.size()); ++i)
                if (ids.contains(effects[i]->itemID))
                {
                    rows.addRange({ i, i + 1 });
                    selected = effects[i];
                }
            if (inspectorEffects.getSelectedRows() != rows)
                inspectorEffects.setSelectedRows(rows, ju::dontSendNotification);
            effectButtons.front()->setEnabled(effects.size() < maxInspectorEffects && browserDestination(inspectorTarget, false));
            auto& disable = *static_cast<ju::TextButton*>(effectButtons[1]);
            disable.setEnabled(ids.size() == 1 && selected && canBypass(*selected));
            EffectsEditor::updateBypassIndicator(disable, ids.size() == 1 && selected && !selected->isEnabled());
        }
        const auto canLoop = inspectorClip && canControlLoop(*inspectorClip);
        clipLoop.setVisible(canLoop);
        const bool editableClip = inspectorClip && canEditFamily(*inspectorClip);
        clipLoop.setEnabled(canLoop && editableClip);
        const bool loopingClip = canLoop && inspectorClip->isLooping();
        clipLoop.setToggleState(loopingClip, ju::dontSendNotification);
        clipLoop.setButtonText(loopingClip ? "LOOP ON" : "LOOP OFF");
        explodeLoop.setVisible(canLoop);
        explodeLoop.setEnabled(canLoop && explodableLoop() == inspectorClip);
        inspectorLoopCount.setVisible(canLoop);
        inspectorLoopCount.setEnabled(editableClip);
        if (canLoop && !inspectorLoopCount.isBeingEdited())
            inspectorLoopCount.setText(ju::String(static_cast<int>(inspectorClip->state.getProperty(loopCountProperty, 1))),
                                       ju::dontSendNotification);
        const bool grouped = inspectorClip && clipLock::takeMember(*inspectorClip);
        auto* midi = grouped ? nullptr : dynamic_cast<te::MidiClip*>(inspectorClip);
        const auto syncMidi = [&](ju::Slider& slider, const ju::Identifier& property, int defaultValue) {
            slider.setVisible(midi != nullptr);
            slider.setEnabled(canEditClips() && writableItem);
            if (midi && !slider.isMouseButtonDown())
                slider.setValue(static_cast<int>(midi->state.getProperty(property, defaultValue)), ju::dontSendNotification);
        };
        syncMidi(inspectorVelocity, midiVelocityProperty, 100);
        syncMidi(inspectorTranspose, midiTransposeProperty, 0);
        syncItemInspector(inspectorClip, canEditClips() && writableItem);
        clipMute.setVisible(inspectorClip && !grouped);
        clipMute.setEnabled(inspectorClip && canMuteClip(*inspectorClip));
        const bool mutedClip = inspectorClip && inspectorClip->isMuted();
        clipMute.setToggleState(mutedClip, ju::dontSendNotification);
        clipMute.setButtonText(mutedClip ? "CLIP MUTED" : "CLIP MUTE");
        auto* audio = grouped ? nullptr : inspectedAudioClip();
        for (auto* label : { &clipGainLabel, &fadeInLabel, &fadeOutLabel })
            label->setVisible(audio != nullptr);
        for (auto* slider : { &inspectorGain, &inspectorFadeIn, &inspectorFadeOut })
            slider->setVisible(audio != nullptr);
        for (auto* control : { &fadeInCurve, &fadeOutCurve })
        {
            control->setVisible(audio != nullptr);
            control->setEnabled(audio && canEditClips() && writableItem && !audio->isLooping());
        }
        inCurveLabel.setVisible(audio != nullptr);
        outCurveLabel.setVisible(audio != nullptr);
        if (audio)
        {
            fadeInCurve.setSelectedId(audio->getFadeInType(), ju::dontSendNotification);
            fadeOutCurve.setSelectedId(audio->getFadeOutType(), ju::dontSendNotification);
            inspectorGain.setEnabled(canEditClips() && writableItem);
            if (!inspectorGain.isMouseButtonDown())
                inspectorGain.setValue(audio->getGainDB(), ju::dontSendNotification);
            const auto duration = audio->getPosition().getLength().inSeconds();
            const auto syncFade = [&](ju::Slider& slider, te::TimeDuration fade, te::TimeDuration opposite) {
                slider.setEnabled(canEditClips() && writableItem && !audio->isLooping());
                if (!slider.isMouseButtonDown())
                {
                    slider.setRange(0, std::max(0.001, duration - opposite.inSeconds()), 0.001);
                    slider.setValue(fade.inSeconds(), ju::dontSendNotification);
                }
            };
            syncFade(inspectorFadeIn, audio->getFadeIn(), audio->getFadeOut());
            syncFade(inspectorFadeOut, audio->getFadeOut(), audio->getFadeIn());
        }
        if (browser.isVisible() && browser.mode == pluginBrowser::Mode::samples)
            refreshSampleDestination();
        else if (browser.isVisible())
        {
            const auto destination = channelTrack ? channelTrack->getName()
                : ju::String(channelList ? "Master" : "No destination");
            browser.destination(destination, browserDestination(inspectorTarget, browser.mode == pluginBrowser::Mode::instrument)
                && (browser.mode != pluginBrowser::Mode::effects || effectCount < maxInspectorEffects));
        }
        inspectorButtons[0]->setEnabled(editingStopped() && channelList);
        inspectorButtons[1]->setEnabled(editingStopped() && (busMode ? channelList && busSettings.has_value()
            : inspectorTrack && canApplyInspectorSettings(*inspectorTrack)));
        inspector.setActive(edit && active == EditingArea::inspector);
        inspectorTiming.finish();
        effectsEditor.setActive(edit && effectsEditor.isVisible() && active == EditingArea::window);
        for (const auto& slot : actionButtons)
        {
            const bool enabled = canDispatch(slot.action) || incompatiblePlacement(slot.action).isNotEmpty();
            slot.button->setColour(ju::TextButton::buttonColourId, enabled ? slot.colour : ju::Colour(0xff444444));
            slot.button->setEnabled(enabled);
            if (slot.action == UniversalAction::clone)
            {
                auto* clip = selectedClip();
                slot.button->setButtonText(clip && canUnclone(*clip) ? "UNCLONE" : "CLONE");
            }
        }

        // Let grouped edits and pending undo notifications settle before comparing
        // against the checkpoint. Save and close still check synchronously.
        if (periodic)
            updateProjectTitle();
        historySummary.setButtonText(edit && edit->getUndoManager().canUndo()
                ? historyDescription(edit->getUndoManager().getUndoDescription()) : ju::String("Nothing to undo"));
        undoButton->setEnabled(canUseHistory(false));
        redoButton->setEnabled(canUseHistory(true));

        const bool canChangePlaybackSettings = editingStopped();
        tunerButton.setEnabled(canChangePlaybackSettings);
        if (!canChangePlaybackSettings && tunerWindow)
            closeTuner();
        signature.setEnabled(canChangePlaybackSettings);
        recordMode->setEnabled(canChangePlaybackSettings);
        const bool punch = edit && edit->recordingPunchInOut;
        recordMode->setButtonText(punch ? "PUNCH" : "NORMAL");
        recordMode->setToggleState(punch, ju::dontSendNotification);
        tempo.setEnabled(canChangePlaybackSettings);
        countButton->setEnabled(!countInPending());
        pauseButton->setEnabled(ordinaryTransport());
        loopButton->setEnabled(ordinaryTransport());
        playButton->setEnabled(ordinaryTransport());
        recordButton->setEnabled(edit && (editingStopped() || recordButton->getToggleState()));

        if (edit)
        {
            auto& transport = edit->getTransport();
            const auto point = transport.getPosition();
            const auto bars = edit->tempoSequence.toBarsAndBeats(point);
            if (countInPending())
                position.setText("Count-in   " + ju::String(std::max(1, edit->simpleDawCountIn.remaining.load())),
                                 ju::dontSendNotification);
            else
                position.setText(ju::String(bars.bars + 1) + "." + ju::String(bars.getWholeBeats() + 1)
                + "." + ju::String(static_cast<int>(bars.getFractionalBeats().inBeats() * 100)).paddedLeft('0', 2)
                + "   |   " + elapsed(point.inSeconds(), true), ju::dontSendNotification);
            if (!tempo.hasKeyboardFocus(true))
            {
                auto text = "BPM " + ju::String(edit->tempoSequence.getTempoAt(editCursor).getBpm(), 1);
                if (tempo.getText() != text)
                    tempo.setText(text, false);
            }
            signature.setText(edit->tempoSequence.getTimeSigAt(editCursor).getStringTimeSig(), ju::dontSendNotification);
        }
        else
        {
            position.setText("1.1.00   |   0:00.000", ju::dontSendNotification);
            if (tempo.getText() != "BPM")
                tempo.setText("BPM", false);
            signature.setText("4/4", ju::dontSendNotification);
        }
        if (!periodic || panels.mixerOpen)
        {
            const EffectTiming mixerTiming(diagnostics, "Mixer refresh", periodic);
            refreshMixer();
        }

        // Keep meters and track pulses live without walking every waveform on
        // idle ticks. Thumbnail changes repaint directly. Periodically recheck
        // external media even if the project itself hasn't changed.
        const auto now = ju::Time::getMillisecondCounterHiRes();
        if (!periodic || (edit && (playing || paused || countInPending() || dragPreview
            || !actionSelection.clips.empty() || edit->getTimeOfLastChange() != paintedRevision
            || now - lastMediaRefresh >= 1000.0)))
        {
            lastMediaRefresh = now;
            paintedRevision = edit ? edit->getTimeOfLastChange() : ju::Time{};
            arrangement.repaint();
        }
        else if (edit && !panels.mixerOpen)
            arrangement.repaint(0, rulerHeight, headerWidth, arrangement.getHeight());
    }

    void timerCallback() override
    {
        if (exportEditor.busy)
            return;
        if (exportEditor.isVisible())
            exportEditor.refresh(exportSelection());
        if (panels.mixerOpen && outgoingEditor.isVisible() && !editorAnimator.isAnimating(&outgoingEditor))
        {
            outgoingEditor.setVisible(false);
            resized();
        }
        if (diagnostics.recording())
            diagnostics.heartbeat();
        const DiagnosticRecorder::Scope timerTiming(diagnostics, DiagnosticRecorder::background, "Main GUI timer", 10);
        monitor.setDiagnosticRecording(diagnostics.recording());
        monitor.tick();
        sampleEngineDiagnostics();
        serviceCountIn();
        servicePunch();
#if SIMPLEDAW_ENABLE_SOUNDFONT
        finishFontEditor();
        if (edit && (pendingSoundFontPlay || pendingSoundFontRecord) && !soundFontLoadsPending())
        {
            if (std::exchange(pendingSoundFontRecord, false))
                record();
            else
                play();
        }
#endif
        if ((draggingRange && !canNavigateTimeline()) || (pressedRulerHandle != RulerHandle::none
            && (!canNavigateTimeline() || rulerHandle(pressedRulerHandle).isEmpty())))
        {
            resetRulerDrag();
            arrangement.repaint();
        }
        if (edit)
        {
            auto& transport = edit->getTransport();
            if (transport.isPlaying() && !transport.isRecording() && !hasPlaybackOutput())
            {
                stop();
                reportNoPlaybackOutput();
            }
            const auto head = transport.getPosition().inSeconds();
            if (!transport.isPlaying() || (head >= viewStart && head < viewStart + visibleSeconds()))
                holdFit = false;
            if (!holdFit && transport.isPlaying() && !countInPending())
                reveal(transport.getPosition());
            pollMeters();
            const auto revision = edit->getTimeOfLastChange();
            if (revision != waveformRevision)
            {
                waveformRevision = revision;
                std::erase_if(arrangement.waves, [this](const auto& entry) {
                    return !te::findClipForID(*edit, entry.first);
                });
            }
        }
        serviceVmi();
        updateTuner();
        updateControls(true);
    }

    te::Engine& engine;
#if SIMPLEDAW_ENABLE_SOUNDFONT
    // The pool outlives Edit (and its graph). Only application teardown
    // drains a non-interruptible bank load. Project changes just retire jobs.
    struct FontWorker : ju::ThreadPool
    {
        FontWorker() : ju::ThreadPool(1) {}
        ~FontWorker() { removeAllJobs(true, -1); }
    } fontWorker;
#endif
    std::unique_ptr<te::Edit> edit;
    ju::File projectFile;
    ju::ValueTree savedProjectState;
    ju::Time projectTitleRevision, paintedRevision, waveformRevision;
    double lastMediaRefresh = 0;
    ju::PropertiesFile settings;
    SaveReminder saveReminder { settings };
    PanelState panels;
    ju::Component::SafePointer<ju::Component> shortcutHost;
    ju::ApplicationCommandManager commandManager;
    ju::MenuBarComponent menuBar { this };
    Arrangement arrangement { *this };
    SongMarkerRow markerRow { *this };
    Splitter inspectorDivider { *this };
    ju::Label position, status;
    WorkMonitor monitor;
    ju::TextButton historySummary;
    AreaLabel inspector;
    struct InspectorEffectsModel final : ju::ListBoxModel
    {
        explicit InspectorEffectsModel(MainGui& ownerIn) : owner(ownerIn) {}
        int getNumRows() override
        {
            return static_cast<int>(owner.inspectorEffectsList().size());
        }
        static ju::Colour rowBackground(bool enabled)
        {
            return ju::Colour(enabled ? 0xff245d77 : 0xff45484c);
        }
        void syncAppearance(const std::vector<te::Plugin*>& effects)
        {
            for (size_t i = 0; i < effects.size(); ++i)
            {
                const auto state = std::pair { effects[i]->itemID, effects[i]->isEnabled() };
                if (i == rows.size())
                {
                    rows.push_back(state);
                    owner.inspectorEffects.repaintRow(static_cast<int>(i));
                }
                else if (rows[i] != state)
                {
                    rows[i] = state;
                    owner.inspectorEffects.repaintRow(static_cast<int>(i));
                }
            }
            rows.resize(effects.size());
        }
        void paintListBoxItem(int row, ju::Graphics& g, int width, int height, bool selected) override
        {
            const auto effects = owner.inspectorEffectsList();
            if (row < 0 || static_cast<size_t>(row) >= effects.size())
                return;
            auto* plugin = effects[static_cast<size_t>(row)];
            const auto enabled = plugin->isEnabled();
            g.fillAll(rowBackground(enabled));
            g.setColour(enabled ? ju::Colours::limegreen : ju::Colours::lightgrey);
            g.fillRect(6, height / 2 - 3, 6, 6);
            g.setColour(ju::Colours::white);
            g.drawFittedText(plugin->getName(), 18, 0, width - 24, height, ju::Justification::centredLeft, 1);
            if (selected)
                g.drawRect(0, 0, width, height, 2);
            if (owner.effectDropSlot == row || owner.effectDropSlot == row + 1)
            {
                g.setColour(ju::Colours::yellow);
                g.fillRect(0, owner.effectDropSlot == row ? 0 : height - 2, width, 2);
            }
        }
        void listBoxItemDoubleClicked(int row, const ju::MouseEvent& event) override
        {
            if (event.mods.isRightButtonDown())
                return;
            const auto target = owner.resolveInspectorChannel();
            const auto effects = owner.inspectorEffectsList(target);
            if (row < 0 || static_cast<size_t>(row) >= effects.size())
                return;
            const auto id = effects[static_cast<size_t>(row)]->itemID;
            owner.actionSelection.effects = { id };
            owner.openEffectsEditor(target.track ? target.track->itemID : te::EditItemID{}, id);
        }
        MainGui& owner;
        std::vector<std::pair<te::EditItemID, bool>> rows;
    };
    te::EditItemID effectDragAnchor;
    int effectDropSlot = -1;
    std::vector<ju::ValueTree> effectClipboard;
    InspectorEffectsModel inspectorEffectsModel { *this };
    ju::ListBox inspectorEffects;
    std::vector<ju::Component*> effectButtons;
    ju::Component inspectorControls;
    ju::Viewport inspectorViewport;
    LevelMeter inspectorMeter { "Track peak", false, 2 };
    te::EditItemID inspectorMeterTrack;
    ju::Label inspectorName, inspectorLoopCount;
    ju::TextButton drumAudition { "AUDITION" }, drumKitButton { "ADD LANE" }, drumCollapse { "COLLAPSE" };
    ju::Label instrumentLabel { {}, "Instrument" };
    ju::TextButton instrumentChoice;
    ju::TextButton instrumentEdit { "Edit" };
    ju::Label clipGainLabel { {}, "Gain" }, fadeInLabel { {}, "Fade In" }, fadeOutLabel { {}, "Fade Out" };
    ju::TextButton explodeLoop { "Explode" }, clipLoop { "LOOP OFF" }, clipMute { "CLIP MUTE" }, eqBypass { "EQ BYPASS" };
    ju::Slider* parameterGesture = nullptr;
    EffectParameterStyle inspectorParameterStyle;
    std::array<ParameterSlider, 3> inspectorEQ;
    ju::TextButton inspectorMasterSend;
    std::array<ParameterSlider, 2> inspectorSends;
    std::vector<ju::Component*> trackInputButtons, colourInspectorButtons;
    std::vector<ju::Component*> trackInspectorToggles;
    ParameterSlider itemPitch, itemStretch, itemSlip;
    ju::Label pitchLabel { {}, "Pitch" }, stretchLabel { {}, "Stretch" }, slipLabel { {}, "Slip" };
    ju::TextButton itemLock { "CLIP LOCK" }, itemReverse { "REVERSE" },
                   itemPolarity { "POLARITY INVERT" }, itemNormalize { "NORMALIZE" };
    ParameterSlider inspectorVolume, inspectorPan, inspectorGain, inspectorFadeIn, inspectorFadeOut;
    ParameterSlider inspectorVelocity, inspectorTranspose;
    ju::Component editingPanelArea;
    audioExport::Editor exportEditor;
    #include "BusInspector.inc"
    #include "Mixer.inc"
    #include "VmiRemote.inc"
#if SIMPLEDAW_ENABLE_SOUNDFONT
    te::EditItemID soundFontPanelTrack;
    std::unique_ptr<ju::Viewport> soundFontPanel;
    bool pendingSoundFontPlay = false, pendingSoundFontRecord = false;
#endif
    ju::ImageComponent outgoingEditor;
    EffectsEditor effectsEditor { settings, [this] { return edit.get(); }, [this] { closeEffectsEditor(); },
        [this] { refreshControls(); }, [this] { return ordinaryTransport() && !edit->isRendering(); },
        [this] { return mixerLive(); }, [this](te::Plugin& plugin) { return canBypass(plugin); },
        [this] { return chooserFolder(DefaultFolder::impulseResponses); } };
    pluginBrowser::Browser browser { engine.getPluginManager(), settings };
    PianoRoll pianoRoll;
    DrumEditorSurface drumEditor { *this };
    te::EditItemID drumPatternID;
    std::set<DrumStep> drumSteps;
    ju::Component drumPopup;
    std::array<ju::TextButton, 4> drumSubdivisionButtons;
    std::optional<DrumStep> drumPopupStep;
    std::optional<ju::Point<int>> drumAnchor;
    ju::Rectangle<int> drumSelectionBox;
    te::TimeRange drumViewportClipRange;
    double drumViewStart = 0.0, drumPixelsPerSecond = 100.0, drumLeftQuarter = 0.0, drumVisibleQuarters = 0.0;
    double drumPreviousViewStart = 0.0, drumPreviousTimelineScale = 100.0;
    int drumPreviousFirstRow = 0;
    int drumFirstLane = 0;
    double drumZoom = 1.0;
    int midiInsertBars = 1, drumPopupVelocity = DrumPattern::defaultVelocity;
    int drumRememberedVelocity = DrumPattern::defaultVelocity;
    te::EditItemID pianoRollClip;
    ju::ComponentAnimator editorAnimator;
    ju::TooltipWindow tooltips { this };
    ju::TextEditor tempo;
    ju::ComboBox signature;
    std::array<ju::TextButton, timelineSnapOrder.size()> snapButtons;
    ju::OwnedArray<ju::TextButton> buttons;
    ju::OwnedArray<ju::DrawableButton> navigationArrows;
    ju::TextButton *playButton = nullptr, *pauseButton = nullptr, *loopButton = nullptr, *recordMode = nullptr,
        *clickButton = nullptr, *countButton = nullptr, *heightButton = nullptr, *inspectorButton = nullptr, *recordButton = nullptr;
    ju::TextButton *fitProject = nullptr, *fitSelection = nullptr;
    ju::TextButton *undoButton = nullptr, *redoButton = nullptr, *mixerButton = nullptr;
    std::vector<ju::Component*> transportButtons, transportOptions, metronomeControls;
    std::vector<ju::Component*> inspectorToggle, historyButtons, inspectorButtons, navigation;
    std::vector<ju::Component*> trackCreationButtons, workspaceHeightButtons;
    ju::Rectangle<int> navigationBounds;
    std::vector<ju::Component*> editButtons, modifyButtons;
    bool busInspectorOpen = true;
    std::vector<ActionButton> actionButtons;
    ActionSelection actionSelection;
    RulerHandle pressedRulerHandle = RulerHandle::none;
    bool rulerDragged = false;
    EditingArea inspectorContext = EditingArea::timeline;
    bool liveClipboard = false;
    std::unique_ptr<te::Clipboard::Clips> clipClipboard;
    std::optional<TrackSnapshot> trackClipboard;
    std::optional<TrackSettings> inspectorClipboard;
    std::map<te::EditItemID, std::unique_ptr<Meter>> meters;
    double lastMeterPoll = ju::Time::getMillisecondCounterHiRes();
    unsigned midiClickGeneration = 0;
    bool cycleMidi = false;
    bool cycleAudioTake = false;
    bool cycleAudio = false;
    te::EditItemID dragItem, rightArrangementItem;
    EditingArea rightArrangementArea = EditingArea::timeline;
    bool arrangementRightPress = false, arrangementRightWheel = false;
    bool arrangementRightDragged = false, arrangementRightPan = false;
    std::optional<ju::Point<int>> boxAnchor;
    ju::Rectangle<int> selectionBox;
    te::TimePosition editCursor;
    std::optional<te::TimeRange> timeSelection, rangePreview, rangeFeedback;
    std::optional<te::TimePosition> dragPreview;
    std::vector<ClipChange> clipDragPlan;
    std::optional<ItemSelection> clipDragSelection;
    ClipDragEdge clipDragEdge = ClipDragEdge::none;
    bool clipDragged = false;
    double dragAnchor = 0.0;
    int dragRowDelta = 0;
    ju::String dragError;
    std::map<te::EditItemID, bool> trackHeightOverrides;
    int selection = -1, firstRow = 0;
    bool holdFit = false;
    double viewStart = 0.0, pixelsPerSecond = 100.0;
    te::EditItemID trackDragAnchor;
    std::optional<int> trackDropIndicator;
    PendingTransport pendingTransport = PendingTransport::none;
    uint64_t pendingCountGeneration = 0;
    bool paused = false, draggingRange = false;
