// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace pluginBrowser
{
enum class Mode { effects, instrument, management, samples };

// Use the class description, never the bundle name or the user's category.
inline std::optional<Mode> externalMode(const ju::PluginDescription& d)
{
    if (d.pluginFormatName != "VST3")
        return {};
    auto tags = ju::StringArray::fromTokens(d.category, "|,", "");
    tags.trim();
    const auto has = [&](const char* tag) { return tags.contains(tag, true); };
    const bool instrument = d.isInstrument || has("Instrument") || has("Synth") || has("Sampler");
    const bool effect = has("Fx") || has("Effect");
    // JUCE's moduleinfo.json fast path can leave both channel counts unknown.
    const bool channelsKnown = d.numInputChannels || d.numOutputChannels;
    if ((instrument && effect) || (channelsKnown && d.numOutputChannels <= 0))
        return {};
    if (instrument)
        return Mode::instrument;
    if (channelsKnown ? d.numInputChannels > 0 : effect)
        return Mode::effects;
    return {};
}

struct Entry
{
    ju::String key, name, category;
    int native = 0;
    bool instrument = false;
    ju::PluginDescription description;
    bool favourite = false, hidden = false;

    void restore(const ju::PropertySet& settings)
    {
        category = settings.getValue(key + "_category", category);
        favourite = settings.getBoolValue(key + "_favorite");
        hidden = settings.getBoolValue(key + "_hidden");
    }

    bool belongsTo(Mode mode) const
    {
        if (mode == Mode::samples)
            return ju::File::isAbsolutePath(key);
        if (mode == Mode::management)
            return true;
        return instrument == (mode == Mode::instrument) && (native || externalMode(description) == mode);
    }

    bool matches(Mode mode, ju::String format, ju::String group, ju::String query,
                 bool favourites, bool showHidden) const
    {
        return belongsTo(mode)
            && (format == "All" || format == (native ? "Native" : description.pluginFormatName))
            && (group.isEmpty() || category == group)
            && (query.trim().isEmpty() || (name + " " + description.manufacturerName + " " + description.fileOrIdentifier).containsIgnoreCase(query.trim()))
            && (!favourites || favourite) && (showHidden || !hidden);
    }
};

inline ju::String identity(const ju::PluginDescription& d)
{
    if (d.uniqueId != 0)
        return "vst3_" + ju::String::toHexString(d.uniqueId);
    return "vst3_name_" + ju::String::toHexString((d.manufacturerName + "/" + d.name).hashCode64());
}

inline int saveInventory(ju::PropertySet& settings, const ju::KnownPluginList& found, const ju::File& root)
{
    ju::KnownPluginList portable;
    std::set<ju::String> seen;
    // Prefer portable bundles independently of scan order.
    const auto types = found.getTypes();
    for (bool local : { true, false })
    {
        for (auto d : types)
        {
            if (d.pluginFormatName != "VST3" || ju::File(d.fileOrIdentifier).isAChildOf(root) != local
                || !seen.insert(identity(d)).second)
                continue;
            if (local)
                d.fileOrIdentifier = ju::File(d.fileOrIdentifier).getRelativePathFrom(root);
            portable.addType(d);
        }
    }
    settings.setValue("pluginInventory", portable.createXml().get());
    return portable.getNumTypes();
}

inline void appendInventory(std::vector<Entry>& entries, const ju::PropertySet& settings,
                            const ju::KnownPluginList& fallback, const ju::File& root, ju::StringArray* unsupported = nullptr)
{
    std::set<ju::String> seen;
    const auto append = [&](ju::PluginDescription d)
    {
        if (d.pluginFormatName != "VST3")
            return;
        const auto classification = externalMode(d);
        if (!classification)
        {
            if (unsupported)
                unsupported->add(d.name + " (" + d.category + ", " + d.fileOrIdentifier + ")");
            return;
        }
        d.isInstrument = *classification == Mode::instrument;
        if (!ju::File::isAbsolutePath(d.fileOrIdentifier))
            d.fileOrIdentifier = root.getChildFile(d.fileOrIdentifier).getFullPathName();
        const auto key = identity(d);
        if (seen.insert(key).second)
            entries.push_back({key, d.name, d.category.isEmpty() ? "Uncategorized" : d.category, 0, d.isInstrument, d});
    };

    // The snapshot has already been deduplicated. Rebuilding a temporary
    // KnownPluginList would compare each new entry against every earlier one.
    if (auto xml = settings.getXmlValue("pluginInventory"))
    {
        for (auto* element : xml->getChildIterator())
        {
            ju::PluginDescription d;
            if (d.loadFromXml(*element))
                append(d);
        }
    }
    else
        for (const auto& d : fallback.getTypes())
            append(d);
}

// Tracktion owns the persisted KnownPluginList and installs its child-process scanner.
// Publish a snapshot of successful discoveries only after a complete scan.
class Scan final : private ju::Thread
{
public:
    explicit Scan(te::PluginManager& manager) : Thread("VST3 discovery"), plugins(manager) {}
    ~Scan() override
    {
        cancel();
        waitForThreadToExit(-1);
        if (format)
            plugins.knownPluginList.scanFinished();
    }

    void cancel()
    {
        signalThreadShouldExit();
        if (isThreadRunning())
            plugins.abortCurrentPluginScan();
    }

    bool start(ju::FileSearchPath paths)
    {
        for (auto* candidate : plugins.pluginFormatManager.getFormats())
            if (candidate->getName() == "VST3")
            {
                format = candidate;
                locations = candidate->getDefaultLocationsToSearch();
                locations.addPath(paths);
                locations.removeRedundantPaths();
                plugins.setUsesSeparateProcessForScanning(true);
                return startThread();
            }
        return false;
    }

    bool running() const { return isThreadRunning(); }
    struct Progress
    {
        ju::String message { ju::String::fromUTF8("Searching VST3 directories…") };
        ju::String summary { "Scanning plugins" };
    };

    Progress progress() const
    {
        const ju::ScopedLock guard(lock);
        return current;
    }

    ju::StringArray failures;
    ju::KnownPluginList found;

private:
    void run() override
    {
        ju::StringArray files;
        for (int i = 0; i < locations.getNumPaths() && !threadShouldExit(); ++i)
        {
            for (const auto& file : simpleDaw::libraryFiles(locations[i], "vst3", [this] { return threadShouldExit(); }))
                if (format->fileMightContainThisPluginType(file.getFullPathName()))
                    files.add(file.getFullPathName());
        }
        files.removeDuplicates(false);
        auto& list = plugins.knownPluginList;
        for (int i = 0; i < files.size() && !threadShouldExit(); ++i)
        {
            const auto file = files[i];
            {
                const ju::ScopedLock guard(lock);
                const auto position = ju::String(i + 1) + "/" + ju::String(files.size());
                current = { position + " " + file, "Scanning plugin " + position };
            }
            ju::OwnedArray<ju::PluginDescription> types;
            const bool blocked = list.getBlacklistedFiles().contains(file);
            list.scanAndAddFile(file, false, types, *format);
            if (threadShouldExit())
            {
                // The custom scanner treats an interrupted child request as failure.
                if (!blocked)
                    list.removeFromBlacklist(file);
                break;
            }
            if (types.isEmpty())
                failures.add(file + (blocked ? " (blacklisted)" : " (failed)"));
            for (auto* type : types)
                found.addType(*type);
        }
    }

    te::PluginManager& plugins;
    ju::AudioPluginFormat* format = nullptr;
    ju::FileSearchPath locations;
    ju::CriticalSection lock;
    Progress current;
};

class Browser final : public ju::Component, private ju::ListBoxModel, private ju::Timer
{
public:
    Browser(te::PluginManager& manager, ju::PropertiesFile& properties)
        : plugins(manager), settings(properties)
    {
        setOpaque(true);
        for (ju::Component* child : std::initializer_list<ju::Component*> {
                &title, &close, &search, &format, &category, &favourites, &hidden, &rows,
                &apply, &star, &hide, &assignment, &assign, &scan, &paths, &status, &empty })
            addAndMakeVisible(child);
        for (auto* control : { &note, &overlap, &locate, &refreshSamples })
            addChildComponent(control);
        format.addItemList({"All", "Native", "VST3", "LV2", "JSFX"}, 1);
        format.setSelectedId(1, ju::dontSendNotification);
        search.setTextToShowWhenEmpty("Search plugins", ju::Colours::grey);
        assignment.setTextToShowWhenEmpty("Category", ju::Colours::grey);
        search.onTextChange = format.onChange = category.onChange = favourites.onClick = hidden.onClick =
            [this] { filter(); };
        empty.setJustificationType(ju::Justification::centred);
        rows.setModel(this);
        rows.setRowHeight(26);
        close.onClick = [this] { dismiss(); };
        apply.onClick = [this] { activate(); };
        star.onClick = [this] { change("_favorite"); };
        hide.onClick = [this] { change("_hidden"); };
        assign.onClick = assignment.onReturnKey = [this] { change("_category"); };
        paths.onClick = [this] { editPaths(); };
        scan.onClick = [this] { scanPlugins(); };
        status.setText(settings.containsKey("pluginInventory") ? "VST3 inventory loaded" : "Scan Plugins to discover VST3 bundles",
                       ju::dontSendNotification);
        paths.setTooltip("Manage additional VST3 search folders. Rescan to apply changes.");
        format.setTooltip("LV2 and JSFX hosting is unavailable.");
        assign.setTooltip("Enter a new category or clear the field to restore the original.");
    }

    ~Browser() override { stopTimer(); rows.setModel(nullptr); }

    std::function<void(const ju::String&)> scanStatus;
    std::function<void()> dismiss;
    std::function<void(const Entry&)> choose;
    std::function<bool(const Entry&)> allowed;
    std::function<ju::File()> root;
    std::vector<Entry> builtins;
    std::function<std::vector<Entry>()> sampleSource;
    ju::TextButton note, overlap, locate { "Locate WAV" }, refreshSamples { "Refresh Library" };
    Mode mode = Mode::management;

    void open(Mode next)
    {
        mode = next;
        const bool samples = mode == Mode::samples;
        for (auto* control : { &note, &overlap, &locate, &refreshSamples })
            control->setVisible(samples);
        for (auto* control : { &star, &hide, &assign, &scan, &paths })
            control->setVisible(!samples);
        for (ju::Component* control : std::initializer_list<ju::Component*> {
                &format, &favourites, &hidden, &assignment, &status })
            control->setVisible(!samples);
        search.setTextToShowWhenEmpty(samples ? "Search samples" : "Search plugins", ju::Colours::grey);
        apply.setButtonText(mode == Mode::effects ? "Add Effect" : "Select");
        apply.setVisible(mode != Mode::management);
        search.clear();
        format.setSelectedId(1, ju::dontSendNotification);
        favourites.setToggleState(false, ju::dontSendNotification);
        hidden.setToggleState(false, ju::dontSendNotification);
        category.clear(ju::dontSendNotification);
        reload();
        resized();
    }

    void visibilityChanged() override
    {
        // All workspace exits (including editor switches) cancel discovery.
        // Let the timer reap the worker once Tracktion finishes the current request.
        if (!isVisible() && worker && !cancelled)
            cancelScan();
    }

    void destination(ju::String name, bool available)
    {
        title.setText(ju::String(mode == Mode::effects ? "Effects" : mode == Mode::instrument
            ? "Instrument" : mode == Mode::samples ? "Drum sample" : "Plugin Management") + ju::String::fromUTF8(" — ") + name, ju::dontSendNotification);
        ready = available;
        apply.setEnabled(ready && selected() && (!allowed || allowed(*selected())));
    }

    void paint(ju::Graphics& g) override { g.fillAll(ju::Colour(0xff202020)); }

    void resized() override
    {
        auto area = getLocalBounds().reduced(5);
        auto header = area.removeFromTop(30);
        close.setBounds(header.removeFromRight(66).reduced(2));
        title.setBounds(header);
        auto filters = area.removeFromTop(32);
        const int unit = filters.getWidth() / 5;
        if (mode == Mode::samples)
        {
            category.setBounds(filters.removeFromRight(unit * 2).reduced(2));
            search.setBounds(filters.reduced(2));
            auto actions = area.removeFromBottom(32);
            for (auto* control : { &apply, &note, &overlap, &locate, &refreshSamples })
                control->setBounds(actions.removeFromLeft(unit).reduced(2));
            rows.setBounds(area);
            empty.setBounds(area);
            return;
        }
        format.setBounds(filters.removeFromLeft(unit * 3 / 4).reduced(2));
        favourites.setBounds(filters.removeFromRight(unit).reduced(1));
        hidden.setBounds(filters.removeFromRight(unit).reduced(1));
        category.setBounds(filters.removeFromRight(unit).reduced(2));
        search.setBounds(filters.reduced(2));
        auto bottom = area.removeFromBottom(32);
        scan.setBounds(bottom.removeFromLeft(unit).reduced(2));
        paths.setBounds(bottom.removeFromLeft(unit).reduced(2));
        status.setBounds(bottom);
        auto actions = area.removeFromBottom(32);
        if (apply.isVisible())
            apply.setBounds(actions.removeFromLeft(unit).reduced(2));
        star.setBounds(actions.removeFromLeft(unit).reduced(2));
        hide.setBounds(actions.removeFromLeft(unit * 3 / 4).reduced(2));
        assign.setBounds(actions.removeFromRight(unit).reduced(2));
        assignment.setBounds(actions.reduced(2));
        rows.setBounds(area);
        empty.setBounds(area);
    }

private:
    void reload()
    {
        rows.deselectAllRows();
        visible.clear();
        if (mode == Mode::samples)
        {
            entries = sampleSource();
            rebuildCategories();
            return;
        }
        entries = builtins;
        const auto directory = root();
        if (inventoryRoot != directory)
        {
            inventory.clear();
            unsupported.clear();
            appendInventory(inventory, settings, plugins.knownPluginList, directory, &unsupported);
            // Register relocated bundles once, outside the insertion path. Tracktion
            // resolves the plugin state against its list by class and filename.
            std::set<std::pair<int, ju::String>> registered;
            for (const auto& d : plugins.knownPluginList.getTypes())
                if (d.pluginFormatName == "VST3")
                    registered.emplace(d.uniqueId, d.fileOrIdentifier);
            for (const auto& item : inventory)
            {
                const auto& d = item.description;
                if (!registered.contains({ d.uniqueId, d.fileOrIdentifier })
                    && ju::File(d.fileOrIdentifier).isAChildOf(directory))
                    plugins.knownPluginList.addType(d);
            }
            inventoryRoot = directory;
        }
        entries.insert(entries.end(), inventory.begin(), inventory.end());
        if (!unsupported.isEmpty())
        {
            const auto message = classificationWarning();
            status.setText(message, ju::dontSendNotification);
            status.setTooltip(message);
        }
        rebuildCategories();
    }

    ju::String classificationWarning() const
    {
        return "Ambiguous or unsupported VST3 classes: " + unsupported.joinIntoString(", ");
    }

    void rebuildCategories()
    {
        const auto previous = category.getText();
        ju::StringArray groups;
        for (auto& item : entries)
        {
            if (mode != Mode::samples)
                item.restore(settings);
            if (item.belongsTo(mode))
                groups.addIfNotAlreadyThere(item.category);
        }
        groups.sort(true);
        category.clear(ju::dontSendNotification);
        category.addItem("All categories", 1);
        category.addItemList(groups, 2);
        category.setSelectedId(groups.indexOf(previous) + 2, ju::dontSendNotification);
        filter();
    }

    void filter()
    {
        rows.deselectAllRows();
        visible.clear();
        const auto type = format.getText();
        const auto group = category.getSelectedId() == 1 ? ju::String() : category.getText();
        const auto query = search.getText().trim();
        for (auto& item : entries)
            if (item.matches(mode, type, group, query, favourites.getToggleState(), hidden.getToggleState()))
                visible.push_back(&item);
        empty.setText(mode == Mode::samples ? "No matching samples"
                      : format.getSelectedId() >= 4 ? "Hosting unavailable for this format" : "No matching plugins",
                      ju::dontSendNotification);
        empty.setVisible(visible.empty());
        rows.updateContent();
        rows.repaint();
        selectedRowsChanged(-1);
    }

    ju::String getTooltipForRow(int row) override
    {
        return ju::isPositiveAndBelow(row, getNumRows()) ? visible[row]->description.fileOrIdentifier : ju::String{};
    }
    int getNumRows() override { return int(visible.size()); }
    Entry* selected()
    {
        const int i = rows.getSelectedRow();
        return ju::isPositiveAndBelow(i, getNumRows()) ? visible[i] : nullptr;
    }
    void selectedRowsChanged(int) override
    {
        auto* item = selected();
        apply.setEnabled(item && ready && (!allowed || allowed(*item)));
        for (auto* control : { &star, &hide, &assign })
            control->setEnabled(item && item->key != "instrument_1");
        star.setButtonText(item && item->favourite ? "Unfavorite" : "Favorite");
        hide.setButtonText(item && item->hidden ? "Unhide" : "Hide");
        assignment.setText(item ? item->category : ju::String(), false);
    }
    void paintListBoxItem(int i, ju::Graphics& g, int width, int height, bool active) override
    {
        if (!ju::isPositiveAndBelow(i, getNumRows()))
            return;
        const auto& e = *visible[i];
        if (active)
            g.fillAll(ju::Colour(0xff37597e));
        g.setColour(e.hidden ? ju::Colours::grey : ju::Colours::white);
        if (mode == Mode::samples)
        {
            g.drawText(e.name, 6, 0, width - 12, height, ju::Justification::centredLeft);
            return;
        }
        const auto label = e.native ? e.name : e.name + ju::String::fromUTF8("  —  ") + e.description.fileOrIdentifier;
        g.drawText((e.favourite ? "* " : "") + label, 6, 0, width / 2 - 8, height, ju::Justification::centredLeft);
        g.drawText((e.native ? "Native" : "VST3") + ju::String(e.instrument ? "  Instrument  " : "  Effect  ")
                   + e.category, width / 2, 0, width / 2, height, ju::Justification::centredLeft);
    }
    void activate()
    {
        if (auto* item = selected(); item && ready && mode != Mode::management && (!allowed || allowed(*item)))
            choose(*item);
    }
    void listBoxItemDoubleClicked(int, const ju::MouseEvent&) override { activate(); }
    void returnKeyPressed(int) override { activate(); }

    void change(ju::String suffix)
    {
        if (auto* item = selected(); item && item->key != "instrument_1")
        {
            auto key = item->key + suffix;
            if (suffix == "_category")
            {
                if (assignment.getText().trim().isEmpty())
                    settings.removeValue(key);
                else
                    settings.setValue(key, assignment.getText().trim());
            }
            else
                settings.setValue(key, !settings.getBoolValue(key));
            if (!settings.saveIfNeeded())
                status.setText("Could not save plugin organization", ju::dontSendNotification);
            reload();
        }
    }

    void editPaths()
    {
        ju::FileSearchPath extra(settings.getValue("extraVST3"));
        ju::PopupMenu menu;
        menu.addItem(1, "Add VST3 folder");
        for (int i = 0; i < extra.getNumPaths(); ++i)
            menu.addItem(i + 2, "Remove " + extra[i].getFullPathName());
        const auto result = menu.show();
        if (result == 1)
        {
            ju::FileChooser chooser("Add VST3 search folder", root());
            if (!chooser.browseForDirectory())
                return;
            extra.addIfNotAlreadyThere(chooser.getResult());
        }
        else if (result > 1)
            extra.remove(result - 2);
        else
            return;
        settings.setValue("extraVST3", extra.toString());
        status.setText(settings.saveIfNeeded() ? "Rescan to apply changes" : "Could not save search folders",
                       ju::dontSendNotification);
    }

    void cancelScan()
    {
        scanStatus("Cancelling scan");
        cancelled = true;
        worker->cancel();
        scan.setEnabled(false);
    }

    void scanPlugins()
    {
        if (worker)
            return cancelScan();
        scanStatus("Scanning plugins");
        ju::FileSearchPath locations(settings.getValue("extraVST3"));
        scanRoot = root();
        locations.add(scanRoot.getChildFile("Plugins/VST3"));
        locations.add(ju::File("/usr/lib/x86_64-linux-gnu/vst3"));
        worker = std::make_unique<Scan>(plugins);
        if (!worker->start(locations))
        {
            worker.reset();
            scanStatus({});
            status.setText("VST3 scanner unavailable", ju::dontSendNotification);
            return;
        }
        cancelled = false;
        scan.setButtonText("Cancel");
        paths.setEnabled(false);
        startTimerHz(5);
    }

    void timerCallback() override
    {
        if (worker->running())
        {
            const auto progress = worker->progress();
            status.setText(cancelled ? ju::String::fromUTF8("Cancelling…") : progress.message, ju::dontSendNotification);
            if (!cancelled)
                scanStatus(progress.summary);
            return;
        }
        stopTimer();
        ju::String result = "Scan cancelled";
        if (root() != scanRoot)
            result = "Resource root changed. Rescan plugins.";
        else if (!cancelled)
        {
            inventoryRoot = ju::File{};
            const auto count = saveInventory(settings, worker->found, scanRoot);
            result = ju::String(count) + " found, " + ju::String(worker->failures.size()) + " failed";
            if (!settings.saveIfNeeded())
                result = ju::String::fromUTF8("Could not save inventory — ") + result;
            if (!worker->failures.isEmpty())
                result += ju::String::fromUTF8(" — ") + worker->failures.joinIntoString(", ");
            reload();
            if (!unsupported.isEmpty())
                result += ju::String::fromUTF8(" — ") + classificationWarning();
        }
        worker.reset();
        scanStatus({});
        status.setText(result, ju::dontSendNotification);
        status.setTooltip(result);
        scan.setButtonText("Scan Plugins");
        scan.setEnabled(true);
        paths.setEnabled(true);
    }

    te::PluginManager& plugins;
    ju::PropertiesFile& settings;
    std::unique_ptr<Scan> worker;
    ju::File scanRoot, inventoryRoot;
    std::vector<Entry> inventory;
    ju::StringArray unsupported;
    bool cancelled = false, ready = false;
    std::vector<Entry> entries;
    std::vector<Entry*> visible;
    ju::Label title, status, empty;
    ju::TextEditor search, assignment;
    ju::ComboBox format, category;
    ju::ToggleButton favourites { "Favorites" }, hidden { "Show Hidden" };
    ju::TextButton close { "Close" }, apply, star, hide, assign { "Set category" },
                   scan { "Scan Plugins" }, paths { "Paths" };
    ju::ListBox rows;
};
}
