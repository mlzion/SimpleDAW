// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#pragma once

#include "ClipLock.h"

struct GridNote
{
    ju::ValueTree id;
    double start, length;
    int pitch, velocity;

    double end() const { return start + length; }
    bool operator==(const GridNote&) const = default;
};

class MidiNoteEditor
{
public:
    explicit MidiNoteEditor(te::MidiClip& target, std::vector<te::MidiClip*> linked = {})
        : clip(target), linkedClips(std::move(linked)) {}

    ju::Range<double> range() const
    {
        if (clip.isLooping())
        {
            const auto loop = clip.getLoopRangeBeats();
            return { loop.getStart().inBeats(), loop.getEnd().inBeats() };
        }
        const auto source = clip.getContentStartBeat();
        return { (clip.getStartBeat() - source).inBeats(), (clip.getEndBeat() - source).inBeats() };
    }

    std::vector<GridNote> notes() const
    {
        std::vector<GridNote> result;
        for (auto* note : clip.getSequence().getNotes())
            result.push_back({ note->state, note->getStartBeat().inBeats(), note->getLengthBeats().inBeats(),
                               note->getNoteNumber(), note->getVelocity() });
        return result;
    }

    bool valid(const GridNote& note) const
    {
        const auto limits = range();
        constexpr auto epsilon = 1.0e-8;
        return note.pitch >= 0 && note.pitch <= 127 && note.velocity >= 1 && note.velocity <= 127
            && note.start >= std::max(0.0, limits.getStart()) - epsilon
            && note.end() <= limits.getEnd() + epsilon && note.length >= minimumLength - epsilon;
    }

    std::vector<ju::ValueTree> insert(const std::vector<GridNote>& notes, const ju::String& label)
    {
        if (!writable() || notes.empty() || !std::all_of(notes.begin(), notes.end(), [this](const auto& note) { return valid(note); }))
            return {};
        auto& history = clip.edit.getUndoManager();
        history.beginNewTransaction(label);
        std::vector<ju::ValueTree> ids;
        auto& sequence = clip.getSequence();
        for (const auto& note : notes)
        {
            auto* added = add(sequence, note, history);
            for (auto* member : linkedClips)
                add(member->getSequence(), note, history);
            ids.push_back(added->state);
        }
        finish(history);
        return ids;
    }

    bool change(const std::vector<GridNote>& changes, const ju::String& label,
                const std::vector<GridNote>& additions = {}, const std::vector<ju::ValueTree>& removals = {})
    {
        if (!writable() || !std::all_of(additions.begin(), additions.end(), [this](const auto& note) { return valid(note); }))
            return false;
        auto& sequence = clip.getSequence();
        std::vector<std::pair<te::MidiNote*, GridNote>> pending;
        for (const auto& change : changes)
        {
            auto* note = sequence.getNoteFor(change.id);
            if (!note)
                return false;
            const bool timing = note->getStartBeat().inBeats() != change.start
                || note->getLengthBeats().inBeats() != change.length;
            if ((timing && !valid(change)) || change.pitch < 0 || change.pitch > 127
                || change.velocity < 1 || change.velocity > 127)
                return false;
            if (timing || note->getNoteNumber() != change.pitch || note->getVelocity() != change.velocity)
            {
                const auto matches = matchingNotes(*note);
                if (matches.empty())
                    return false;
                for (auto* match : matches)
                    pending.emplace_back(match, change);
            }
        }
        std::vector<std::pair<te::MidiList*, te::MidiNote*>> displaced;
        for (const auto& id : removals)
        {
            auto* note = sequence.getNoteFor(id);
            if (!note)
                return false;
            const auto matches = matchingNotes(*note);
            if (matches.empty())
                return false;
            displaced.emplace_back(&sequence, note);
            for (size_t i = 0; i < linkedClips.size(); ++i)
                displaced.emplace_back(&linkedClips[i]->getSequence(), matches[i + 1]);
        }
        if (pending.empty() && additions.empty() && displaced.empty())
            return false;
        auto& history = clip.edit.getUndoManager();
        history.beginNewTransaction(label);
        for (const auto& [list, note] : displaced)
            list->removeNote(*note, &history);
        for (const auto& [note, value] : pending)
            write(*note, value, history);
        for (const auto& note : additions)
        {
            add(sequence, note, history);
            for (auto* member : linkedClips)
                add(member->getSequence(), note, history);
        }
        finish(history);
        return true;
    }

    bool remove(const std::vector<ju::ValueTree>& ids, const ju::String& label)
    {
        if (!writable() || ids.empty())
            return false;
        auto& sequence = clip.getSequence();
        std::vector<std::pair<te::MidiList*, te::MidiNote*>> pending;
        for (const auto& id : ids)
        {
            auto* note = sequence.getNoteFor(id);
            if (!note)
                return false;
            const auto matches = matchingNotes(*note);
            if (matches.empty())
                return false;
            pending.emplace_back(&sequence, note);
            for (size_t i = 0; i < linkedClips.size(); ++i)
                pending.emplace_back(&linkedClips[i]->getSequence(), matches[i + 1]);
        }
        auto& history = clip.edit.getUndoManager();
        history.beginNewTransaction(label);
        for (const auto& [list, note] : pending)
            list->removeNote(*note, &history);
        finish(history);
        return true;
    }

    static constexpr double minimumLength = 1.0 / te::Edit::ticksPerQuarterNote;

private:
    bool writable() const { return !clipLock::locked(clip) && clipLock::writable(linkedClips); }

    std::vector<te::MidiNote*> matchingNotes(te::MidiNote& note) const
    {
        std::vector<te::MidiNote*> matches { &note };
        if (linkedClips.empty())
            return matches;

        // Equivalent notes can overlap exactly. Match the same occurrence within each sequence.
        int occurrence = 0;
        for (auto* candidate : clip.getSequence().getNotes())
        {
            if (candidate == &note)
                break;
            if (candidate->state.isEquivalentTo(note.state))
                ++occurrence;
        }

        for (auto* member : linkedClips)
        {
            auto remaining = occurrence;
            const auto& notes = member->getSequence().getNotes();
            const auto match = std::find_if(notes.begin(), notes.end(), [&](auto* other) {
                return other->state.isEquivalentTo(note.state) && remaining-- == 0;
            });
            if (match == notes.end())
                return {};
            matches.push_back(*match);
        }
        return matches;
    }

    static te::MidiNote* add(te::MidiList& sequence, const GridNote& note, ju::UndoManager& history)
    {
        auto* added = note.id.isValid()
            ? sequence.addNote(te::MidiNote(note.id), &history)
            : sequence.addNote(note.pitch, te::BeatPosition::fromBeats(note.start),
                               te::BeatDuration::fromBeats(note.length), note.velocity, 0, &history);
        write(*added, note, history);
        return added;
    }

    static void write(te::MidiNote& note, const GridNote& value, ju::UndoManager& history)
    {
        if (note.getStartBeat().inBeats() != value.start || note.getLengthBeats().inBeats() != value.length)
            note.setStartAndLength(te::BeatPosition::fromBeats(value.start),
                                   te::BeatDuration::fromBeats(value.length), &history);
        if (note.getNoteNumber() != value.pitch)
            note.setNoteNumber(value.pitch, &history);
        if (note.getVelocity() != value.velocity)
            note.setVelocity(value.velocity, &history);
    }

    void finish(ju::UndoManager& history)
    {
        history.beginNewTransaction();
        clip.edit.markAsChanged();
    }

    te::MidiClip& clip;
    std::vector<te::MidiClip*> linkedClips;
};

// Beat/pitch geometry is independent of clip storage and can also display drum rows.
struct NoteGrid
{
    static constexpr int keys = 62, ruler = 23, lane = 57, scroll = 15;
    double left = 0.0, scale = 112.0;
    int top = 48, row = 15;

    double beat(float x) const { return left + (x - keys) / scale; }
    float x(double beat) const { return static_cast<float>(keys + (beat - left) * scale); }
    int pitch(float y) const { return ju::jlimit(0, 127, 127 - top - static_cast<int>(std::floor((y - ruler) / row))); }
    int y(int pitch) const { return ruler + (127 - pitch - top) * row; }
    ju::Rectangle<float> bounds(const GridNote& note) const
    {
        return { x(note.start), static_cast<float>(y(note.pitch) + 1),
                 std::max(2.0f, x(note.end()) - x(note.start)), static_cast<float>(row - 2) };
    }
};

struct EditorScrollBar final : ju::ScrollBar, private ju::ScrollBar::Listener
{
    explicit EditorScrollBar(bool vertical) : ju::ScrollBar(vertical) { addListener(this); }
    std::function<void(double)> onMove;
    void scrollBarMoved(ju::ScrollBar*, double start) override
    {
        if (onMove)
            onMove(start);
    }
};

class PianoRoll final : public ju::Component, private ju::Timer
{
public:
    enum class Action { cut, remove, copy, paste, up, down, left, right, startMinus, startPlus, endMinus, endPlus };

    PianoRoll()
    {
        setTitle("Piano Roll");
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(false);
        for (auto* child : std::array<ju::Component*, 8> {
                &name, &close, &mode, &snap, &quantize, &velocity, &horizontal, &vertical })
            addAndMakeVisible(*child);
        close.setTitle("Close Piano Roll");
        close.setTooltip("Close Piano Roll");
        close.onClick = [this] { if (onClose) onClose(); };
        name.setMinimumHorizontalScale(0.75f);
        mode.setClickingTogglesState(true);
        mode.setTooltip("Switch between drawing notes and dragging a selection box");
        mode.onClick = [this] {
            cancelGesture();
            mode.setButtonText(mode.getToggleState() ? "SELECT" : "DRAW");
        };
        snap.addItemList({ "Snap None", "Snap 1/4", "Snap 1/8", "Snap 1/16", "Snap 1/32" }, 1);
        snap.setSelectedId(4, ju::dontSendNotification);
        snap.onChange = [this] { notify(); };
        quantize.onClick = [this] {
            if (clip && canMutate() && step() > 0)
            {
                auto changes = selectedNotes();
                for (auto& note : changes)
                    note.start = snapped(note.start);
                mutation().change(changes, "Quantize MIDI notes");
                notify();
            }
        };
        velocity.setName("Note velocity");
        velocity.setSliderStyle(ju::Slider::IncDecButtons);
        velocity.setScrollWheelEnabled(false);
        velocity.setTextBoxStyle(ju::Slider::TextBoxLeft, false, 38, 24);
        velocity.setRange(1.0, 127.0, 1.0);
        velocity.setTooltip("Set note velocity, or right-drag a note vertically");
        velocity.onValueChange = [this] {
            auto changes = selectedNotes();
            if (clip && canMutate() && changes.size() == 1)
            {
                changes.front().velocity = ju::roundToInt(velocity.getValue());
                if (mutation().change(changes, "Set MIDI velocity"))
                    rememberedVelocity = changes.front().velocity;
            }
            notify();
        };
        horizontal.onMove = [this](double start) { scrollTime(start - grid.left); };
        vertical.onMove = [this](double start) { grid.top = ju::roundToInt(start); repaint(); };
    }

    ~PianoRoll() override { stopAudition(); }

    void refresh(te::MidiClip* target, bool canEdit, bool focused)
    {
        if (target != clip.get())
        {
            stopAudition();
            cancelGesture();
            clip = target;
            selected.clear();
            playbackCursor.reset();
            followResumeTime = 0.0;
            if (clip)
            {
                const auto model = MidiNoteEditor(*clip);
                grid.left = editCursor = model.range().getStart();
                const auto notes = model.notes();
                const auto middle = notes.empty() ? 60 : notes.front().pitch;
                grid.top = 127 - middle - pitchRows() / 2;
            }
        }
        editable = canEdit && clip;
        if (auditionTrack && clip
            && (auditionTrack.get() != clip->getTrack() || auditionChannel != clip->getMidiChannel()))
            stopAudition();
        if (!editable || (active && !focused))
        {
            stopAudition();
            if ((gesture != Gesture::box && gesture != Gesture::velocityBox) || (active && !focused))
                cancelGesture();
        }

        active = focused;
        if (!isVisible())
            return;
        name.setText(clip ? clipDisplayName(clip->getName()) : "Double-click a MIDI clip to edit it", ju::dontSendNotification);
        for (auto* child : std::array<ju::Component*, 4> {
                &mode, &snap, &horizontal, &vertical })
            child->setEnabled(clip != nullptr);
        const auto notes = selectedNotes();
        velocity.setEnabled(editable && notes.size() == 1);
        if (notes.size() == 1)
            velocity.setValue(notes.front().velocity, ju::dontSendNotification);
        quantize.setEnabled(editable && step() > 0 && notes.size() == 1);
        updateScrollbars();
        repaint();
    }

    void clearProject()
    {
        refresh(nullptr, false, false);
        clipboard.clear();
        rememberedVelocity = defaultVelocity;
    }

    bool canApply(Action action) const
    {
        if (!clip)
            return false;
        if (action == Action::copy)
            return (canAccessNotes ? canAccessNotes(true) : editable) && !selectedNotes().empty();
        if (!canMutate())
            return false;
        if (action == Action::paste)
            return !pasteNotes().empty();
        const auto notes = selectedNotes();
        if (action == Action::cut || action == Action::remove)
            return !notes.empty();
        const auto changes = actionChanges(action, notes);
        const MidiNoteEditor model(*clip);
        return !changes.empty() && changes != notes
            && std::all_of(changes.begin(), changes.end(), [&](const auto& note) {
                return action == Action::up || action == Action::down
                    ? ju::isPositiveAndBelow(note.pitch, 128) : model.valid(note);
            });
    }

    void apply(Action action)
    {
        if (!canApply(action))
            return;
        auto model = mutation();
        const auto notes = selectedNotes();
        if (action == Action::copy || action == Action::cut)
        {
            clipboard = notes;
            for (auto& note : clipboard)
                note.id = note.id.createCopy();
        }
        if (action == Action::cut || action == Action::remove)
        {
            std::vector<ju::ValueTree> ids;
            for (const auto& note : notes)
                ids.push_back(note.id);
            if (model.remove(ids, action == Action::cut ? "Cut MIDI notes" : "Delete MIDI notes"))
                selected.clear();
        }
        else if (action == Action::paste)
            selected = model.insert(pasteNotes(), "Paste MIDI notes");
        else if (action != Action::copy)
            model.change(actionChanges(action, notes), action >= Action::startMinus ? "Resize MIDI note" : "Move MIDI notes");
        notify();
    }

    std::function<void()> onFocus, onChange, onClose;
    std::function<bool(bool copying)> canAccessNotes;
    std::function<std::vector<te::MidiClip*>(te::MidiClip&)> linkedMembers;

private:
    friend class MainGui;

    enum class Gesture { none, draw, move, resizeStart, resizeEnd, box, velocityBox, velocity, rightVelocity };
    using G = NoteGrid;

    bool canMutate() const { return editable && (!canAccessNotes || canAccessNotes(false)); }

    MidiNoteEditor mutation() const
    {
        return MidiNoteEditor(*clip, linkedMembers ? linkedMembers(*clip) : std::vector<te::MidiClip*>{});
    }

    void notify() { if (onChange) onChange(); }
    double step() const { return snap.getSelectedId() <= 1 ? 0.0 : std::ldexp(1.0, 2 - snap.getSelectedId()); }
    double snapped(double beat) const
    {
        if (const auto increment = step(); increment > 0)
        {
            const auto origin = MidiNoteEditor(*clip).range().getStart();
            return origin + std::round((beat - origin) / increment) * increment;
        }
        return beat;
    }
    bool contains(const ju::ValueTree& id) const { return std::find(selected.begin(), selected.end(), id) != selected.end(); }
    std::vector<GridNote> selectedNotes() const
    {
        if (!clip || selected.empty())
            return {};
        const auto model = MidiNoteEditor(*clip);
        const auto range = model.range();
        auto notes = model.notes();
        std::erase_if(notes, [&](const auto& note) {
            return !contains(note.id) || note.start >= range.getEnd() || note.end() <= range.getStart();
        });
        return notes;
    }
    std::vector<GridNote> pasteNotes() const
    {
        auto notes = clipboard;
        if (notes.empty())
            return {};
        const auto earliest = std::min_element(notes.begin(), notes.end(),
            [](const auto& a, const auto& b) { return a.start < b.start; })->start;
        for (auto& note : notes)
        {
            note.start += editCursor - earliest;
            if (!MidiNoteEditor(*clip).valid(note))
                return {};
        }
        return notes;
    }

    std::vector<GridNote> actionChanges(Action action, std::vector<GridNote> notes) const
    {
        if (action >= Action::startMinus && notes.size() != 1)
            return {};
        const auto increment = step() > 0 ? step() : 1.0 / 96.0;
        for (auto& note : notes)
            switch (action)
            {
                case Action::up: ++note.pitch; break;
                case Action::down: --note.pitch; break;
                case Action::left: note.start -= increment; break;
                case Action::right: note.start += increment; break;
                case Action::startMinus: note.start -= increment; note.length += increment; break;
                case Action::startPlus: note.start += increment; note.length -= increment; break;
                case Action::endMinus: note.length -= increment; break;
                case Action::endPlus: note.length += increment; break;
                default: break;
            }
        return notes;
    }

    ju::Rectangle<int> canvas() const { return getLocalBounds().withTrimmedTop(headerHeight()); }
    int laneY() const { return std::max(G::ruler, canvas().getHeight() - G::scroll - G::lane); }
    int pitchRows() const { return std::max(1, (laneY() - G::ruler) / grid.row); }
    double visibleBeats() const { return std::max(1, getWidth() - G::keys - G::scroll) / grid.scale; }
    ju::Rectangle<int> noteArea() const { return { G::keys, G::ruler, std::max(0, getWidth() - G::keys - G::scroll), laneY() - G::ruler }; }
    void updateScrollbars()
    {
        if (!clip)
            return;
        const auto range = MidiNoteEditor(*clip).range();
        const auto width = visibleBeats();
        grid.left = ju::jlimit(range.getStart(), std::max(range.getStart(), range.getEnd() - width), grid.left);
        grid.top = ju::jlimit(0, std::max(0, 128 - pitchRows()), grid.top);
        horizontal.setRangeLimits(range.getStart(), std::max(range.getEnd(), range.getStart() + width), ju::dontSendNotification);
        horizontal.setCurrentRange(grid.left, width, ju::dontSendNotification);
        vertical.setRangeLimits(0, 128, ju::dontSendNotification);
        vertical.setCurrentRange(grid.top, pitchRows(), ju::dontSendNotification);
    }

    double beatsPerBar() const
    {
        const auto& meter = clip->edit.tempoSequence.getTimeSigAt(clip->getPosition().getStart());
        return std::max(0.25, 4.0 * meter.numerator.get() / meter.denominator.get());
    }

    void suspendFollow()
    {
        if (clip->edit.getTransport().isPlaying())
            followResumeTime = ju::Time::getMillisecondCounterHiRes() + 2000.0;
    }

    void scrollTime(double beats)
    {
        if (!clip)
            return;
        suspendFollow();
        grid.left += beats;
        updateScrollbars();
        repaint();
    }

    void scrollPitch(int rows)
    {
        grid.top += rows;
        updateScrollbars();
        repaint();
    }

    void updatePlayback(std::optional<te::TimePosition> position, bool follow, double now)
    {
        playbackCursor.reset();
        if (!position || !follow)
            followResumeTime = 0.0;
        if (!clip || !isVisible() || !position || !clip->getPosition().time.contains(*position)
            || clip->isMuted() || !clip->getTrack() || !clip->getTrack()->shouldBePlayed())
            return;

        const auto beat = clip->edit.tempoSequence.toBeats(*position);
        auto sourceBeat = (beat - clip->getContentStartBeat()).inBeats();
        if (clip->isLooping())
        {
            const auto loop = MidiNoteEditor(*clip).range();
            const auto length = loop.getLength();
            if (length <= 0.0)
                return;
            sourceBeat = (beat - clip->getStartBeat() + clip->getOffsetInBeats()).inBeats();
            sourceBeat = loop.getStart() + sourceBeat - length * std::floor(sourceBeat / length);
        }
        playbackCursor = sourceBeat;
        if (follow && now >= followResumeTime
            && (sourceBeat < grid.left || sourceBeat >= grid.left + visibleBeats()))
        {
            grid.left = sourceBeat - visibleBeats() * 0.1;
            updateScrollbars();
        }
    }

    void zoomSelection(double factor)
    {
        if (!clip)
            return;
        const auto notes = selectedNotes();
        auto beatCenter = editCursor;
        auto pitchCenter = grid.top + pitchRows() / 2;
        if (!notes.empty())
        {
            auto left = notes.front().start, right = left;
            auto lowest = notes.front().pitch, highest = lowest;
            for (const auto& note : notes)
            {
                left = std::min(left, note.start);
                right = std::max(right, note.start + note.length);
                lowest = std::min(lowest, note.pitch);
                highest = std::max(highest, note.pitch);
            }
            beatCenter = (left + right) / 2.0;
            pitchCenter = (lowest + highest) / 2;
        }

        grid.scale = ju::jlimit(18.0, 640.0, grid.scale * factor);
        grid.row = ju::jlimit(9, 30, grid.row + (factor > 1.0 ? 2 : -2));
        grid.left = playbackCursor.value_or(beatCenter) - visibleBeats() / 2.0;
        grid.top = pitchCenter - pitchRows() / 2;
        followResumeTime = 0.0;
        updateScrollbars();
        repaint();
    }

    static constexpr int headerHeight() { return 32; }

    void resized() override
    {
        auto area = getLocalBounds();
        auto header = area.removeFromTop(32);
        close.setBounds(header.removeFromRight(40).reduced(4, 3));
        header = header.reduced(5, 3);
        for (auto [control, width] : std::array<std::pair<ju::Component*, int>, 4> {{
                 { &mode, 64 }, { &snap, 104 }, { &quantize, 82 }, { &velocity, 86 } }})
            control->setBounds(header.removeFromLeft(width).reduced(2, 0));
        name.setBounds(header.reduced(5, 0));
        horizontal.setBounds(area.removeFromBottom(G::scroll).withTrimmedLeft(G::keys).withTrimmedRight(G::scroll));
        vertical.setBounds(area.removeFromRight(G::scroll).withTrimmedTop(G::ruler).withTrimmedBottom(G::lane));
        updateScrollbars();
    }

    float velocityY(int value) const { return static_cast<float>(laneY() + G::lane - 4 - (value - 1) * (G::lane - 8) / 126.0); }
    ju::Rectangle<float> velocityHandle(const GridNote& note) const
    {
        return { grid.x(note.start) - 4, velocityY(note.velocity) - 4, 8, 8 };
    }

    void paint(ju::Graphics& g) override
    {
        g.fillAll(ju::Colour(0xff252525));
        if (!clip)
            return;
        g.setOrigin(0, canvas().getY());
        const auto area = noteArea();
        const auto model = MidiNoteEditor(*clip);
        const auto limits = model.range();
        const auto notes = model.notes();
        g.setFont(ju::FontOptions(11.0f));
        for (int index = grid.top; index < 128 && grid.y(127 - index) < laneY(); ++index)
        {
            const int pitch = 127 - index;
            const auto y = grid.y(pitch);
            const auto height = std::min(grid.row, laneY() - y);
            const bool black = ju::MidiMessage::isMidiNoteBlack(pitch);
            g.setColour(ju::Colour(black ? 0xff202831 : 0xff2a3440));
            g.fillRect(G::keys, y, area.getWidth(), height);
            g.setColour(ju::Colour(black ? 0xff282b32 : 0xffdce0e4));
            g.fillRect(0, y, G::keys - 1, height - 1);
            if (pitch % 12 == 0)
            {
                g.setColour(ju::Colour(0xff202831));
                g.drawText(ju::MidiMessage::getMidiNoteName(pitch, true, true, 4),
                           4, y, G::keys - 8, height, ju::Justification::centredRight);
            }
        }

        {
            ju::Graphics::ScopedSaveState saved(g);
            g.reduceClipRegion(area.withTop(0).withBottom(laneY() + G::lane));
            const auto origin = limits.getStart();
            const auto bar = beatsPerBar();
            const auto subdivision = step() > 0 && step() * grid.scale >= 7 ? step() : 1.0;
            for (double beat = origin + std::floor((grid.left - origin) / subdivision) * subdivision;
                 beat <= std::min(limits.getEnd(), grid.left + visibleBeats()); beat += subdivision)
            {
                g.setColour(ju::Colour(0xff3d4a58));
                g.drawVerticalLine(ju::roundToInt(grid.x(beat)), G::ruler, static_cast<float>(laneY() + G::lane));
            }
            for (double index = std::ceil((grid.left - origin) / bar); origin + index * bar <= std::min(limits.getEnd(), grid.left + visibleBeats()); ++index)
            {
                const auto x = ju::roundToInt(grid.x(origin + index * bar));
                g.setColour(ju::Colour(0xff637589));
                g.drawVerticalLine(x, 0, static_cast<float>(laneY() + G::lane));
                g.setColour(ju::Colours::white);
                g.drawText(ju::String(static_cast<int>(index) + 1), x + 4, 0, 42, G::ruler, ju::Justification::centredLeft);
            }
            g.setColour(ju::Colour(0xff191e26).withAlpha(0.8f));
            const auto end = ju::roundToInt(grid.x(limits.getEnd()));
            if (end < area.getRight())
                g.fillRect(end, 0, area.getRight() - end, laneY() + G::lane);
            g.setColour(ju::Colour(0xff70859a));
            const auto editX = ju::roundToInt(grid.x(editCursor));
            g.drawVerticalLine(editX, 0, static_cast<float>(laneY() + G::lane));
            g.fillRect(editX - 3, laneY() + G::lane - 4, 7, 4);
            for (const bool selectedPass : { false, true })
                for (const auto& note : notes)
                    if (limits.contains(note.start) && contains(note.id) == selectedPass)
                        paintVelocity(g, previewFor(note));
        }

        g.setColour(ju::Colours::white);
        g.drawText("Velocity", 4, laneY(), G::keys - 8, G::lane, ju::Justification::centred);
        {
            ju::Graphics::ScopedSaveState saved(g);
            g.reduceClipRegion(area.withRight(std::min(area.getRight(), ju::roundToInt(grid.x(limits.getEnd())))));
            for (const auto& note : notes)
                if (note.end() > limits.getStart() && note.start < limits.getEnd())
                    paintNote(g, previewFor(note));
            if (gesture == Gesture::draw && !preview.empty())
                paintNote(g, preview.front());
            if (!box.isEmpty() && gesture == Gesture::box)
            {
                g.setColour(ju::Colours::white.withAlpha(0.15f));
                g.fillRect(box);
                g.setColour(ju::Colours::white);
                g.drawRect(box);
            }
        }
        if (!box.isEmpty() && gesture == Gesture::velocityBox)
        {
            g.setColour(ju::Colours::white.withAlpha(0.15f));
            g.fillRect(box);
            g.setColour(ju::Colours::white);
            g.drawRect(box);
        }
        if (playbackCursor)
        {
            ju::Graphics::ScopedSaveState saved(g);
            g.reduceClipRegion(area.withTop(0).withBottom(laneY() + G::lane));
            const auto x = grid.x(*playbackCursor);
            g.setColour(ju::Colour(0xffffc65b));
            g.fillRect(x - 0.75f, 0.0f, 1.5f, static_cast<float>(laneY() + G::lane));
            g.fillRect(x - 3.0f, 0.0f, 6.0f, 4.0f);
        }
        if (velocityReadout)
        {
            const auto bounds = velocityReadoutBounds();
            g.setColour(ju::Colour(0xff141b24));
            g.fillRoundedRectangle(bounds.toFloat(), 4.0f);
            g.setColour(ju::Colours::white);
            const auto& values = *velocityReadout;
            const auto text = values.low == values.high ? ju::String(values.value)
                : ju::String(values.low) + ju::String::fromUTF8("–") + ju::String(values.high);
            g.drawText(text, bounds, ju::Justification::centred);
        }
        if (active)
        {
            g.setOrigin(0, 0);
            g.setColour(ju::Colours::white);
            g.drawRect(getLocalBounds(), 2);
        }
    }

    ju::Rectangle<int> velocityReadoutBounds() const
    {
        constexpr int width = 36, height = 21, gap = 6;
        const auto& readout = *velocityReadout;
        const auto note = grid.bounds(clicked).getSmallestIntegerContainer();
        const auto x = ju::jlimit(0, std::max(0, noteArea().getRight() - width), readout.pointer.x + gap);
        const auto bottom = laneY() + G::lane;
        auto bounds = ju::Rectangle<int>(x, ju::jlimit(0, bottom - height, readout.pointer.y - gap - height),
                                        width, height);
        if (bounds.intersects(note))
        {
            if (note.getY() >= height + gap)
                bounds.setY(note.getY() - gap - height);
            else if (note.getBottom() + gap + height <= bottom)
                bounds.setY(note.getBottom() + gap);
            else
                bounds.setX(G::keys - width - gap);
        }
        return bounds;
    }

    const GridNote& previewFor(const GridNote& note) const
    {
        const auto found = std::find_if(preview.begin(), preview.end(), [&](const auto& next) { return next.id == note.id; });
        return found == preview.end() ? note : *found;
    }

    void paintNote(ju::Graphics& g, const GridNote& note) const
    {
        const auto bounds = grid.bounds(note);
        g.setColour(ju::Colour(0xff387eb3).interpolatedWith(ju::Colour(0xff68b9ee), note.velocity / 127.0f));
        g.fillRoundedRectangle(bounds, 2);
        if (contains(note.id) || !note.id.isValid())
        {
            g.setColour(active ? ju::Colours::white : ju::Colour(0xffa9b8c5));
            g.drawRoundedRectangle(bounds.reduced(0.5f), 2, active ? 2.0f : 1.0f);
        }
    }

    void paintVelocity(ju::Graphics& g, const GridNote& note) const
    {
        const auto handle = velocityHandle(note);
        g.setColour(contains(note.id) ? ju::Colours::white : ju::Colour(0xff68b9ee));
        g.drawLine(handle.getCentreX(), handle.getCentreY(), handle.getCentreX(),
                   static_cast<float>(laneY() + G::lane - 3), 2);
        g.fillEllipse(handle);
    }

    void audition(int pitch, int strength)
    {
        if (clip && canMutate())
            if (auto* track = dynamic_cast<te::AudioTrack*>(clip->getTrack()))
            {
                stopAudition();
                clip->edit.getTransport().ensureContextAllocated();
                auditionTrack = track;
                auditionChannel = clip->getMidiChannel();
                track->playGuideNote(pitch, auditionChannel, strength, false, true, false);
                startTimer(120);
            }
    }

    Gesture resizeGesture(const ju::Rectangle<float>& bounds, ju::Point<int> point, ju::Range<double> limits) const
    {
        if (bounds.getWidth() < 14)
            return Gesture::move;
        if (point.x < bounds.getX() + 6 && bounds.getX() >= grid.x(limits.getStart()) - 0.01f)
            return Gesture::resizeStart;
        if (point.x >= bounds.getRight() - 6 && bounds.getRight() <= grid.x(limits.getEnd()) + 0.01f)
            return Gesture::resizeEnd;
        return Gesture::move;
    }

    void mouseMove(const ju::MouseEvent& event) override
    {
        auto cursorType = ju::MouseCursor::NormalCursor;
        const auto point = event.getPosition() - canvas().getPosition();
        if (clip && editable && noteArea().contains(point))
        {
            const auto model = MidiNoteEditor(*clip);
            const auto notes = model.notes();
            for (auto it = notes.rbegin(); it != notes.rend(); ++it)
            {
                const auto bounds = grid.bounds(*it);
                if (!bounds.contains(point.toFloat()))
                    continue;
                if (resizeGesture(bounds, point, model.range()) != Gesture::move)
                    cursorType = ju::MouseCursor::LeftRightResizeCursor;
                break;
            }
        }
        setMouseCursor(cursorType);
    }

    void mouseDown(const ju::MouseEvent& event) override
    {
        if (!event.mods.isLeftButtonDown() && !event.mods.isRightButtonDown())
            return;
        const auto focus = [this] {
            if (isShowing())
                grabKeyboardFocus();
            if (onFocus)
                onFocus();
        };
        cancelGesture();
        if (!clip)
            return;
        const auto point = event.getPosition() - canvas().getPosition();
        const auto right = event.mods.isRightButtonDown();
        if (!right)
            focus();
        const auto area = noteArea();
        const auto model = MidiNoteEditor(*clip);
        const auto limits = model.range();
        if (point.x < G::keys && point.y >= G::ruler && point.y < laneY() && !right)
        {
            audition(grid.pitch(static_cast<float>(point.y)), 96);
            return;
        }
        const bool inLane = point.y >= laneY() && point.y < laneY() + G::lane;
        if (point.x < G::keys || point.x >= area.getRight())
            return;
        if (!limits.contains(grid.beat(static_cast<float>(point.x))) && (!inLane || right))
            return;
        if (!right && !inLane && area.contains(point) && event.getNumberOfClicks() > 1)
            return;
        velocityFromLane = inLane;
        anchor = point;
        const auto beat = grid.beat(static_cast<float>(point.x));
        if (!right && limits.contains(beat))
        {
            editCursor = snapped(beat);
            if (editCursor >= limits.getEnd() && step() > 0.0)
                editCursor = std::max(limits.getStart(), editCursor - step());
        }
        auto notes = model.notes();
        if (inLane)
            std::stable_partition(notes.begin(), notes.end(), [this](const auto& note) { return !contains(note.id); });
        for (auto it = notes.rbegin(); it != notes.rend(); ++it)
        {
            const auto& note = *it;
            const auto bounds = grid.bounds(note);
            if (!(area.contains(point) && bounds.contains(point.toFloat()))
                && !(inLane && limits.contains(note.start)
                    && velocityHandle(note).expanded(3).withBottom(static_cast<float>(laneY() + G::lane))
                        .contains(point.toFloat())))
                continue;
            if (right)
                focus();
            // Resolve read-only clicks immediately. A later Stop must not
            // turn the release into a draw, delete or velocity gesture.
            if (!editable)
            {
                if (!right)
                    selected = { note.id };
                else if (contains(note.id))
                    std::erase(selected, note.id);
                else
                    selected.push_back(note.id);
                notify();
                return;
            }
            clicked = note;
            const bool wasSelected = contains(note.id);
            if (right)
            {
                gesture = Gesture::rightVelocity;
                originals = wasSelected ? selectedNotes() : std::vector<GridNote>{note};
            }
            else
            {
                if (!inLane && !wasSelected && mode.getToggleState())
                    selected = { note.id };
                gesture = inLane ? Gesture::velocity
                    : resizeGesture(bounds, point, limits);
                deleteOnClick = !inLane && !mode.getToggleState();
                originals = wasSelected ? selectedNotes() : std::vector<GridNote>{note};
                if (!inLane)
                {
                    audition(note.pitch, note.velocity);
                    lastAudition = note.pitch;
                }
            }
            notify();
            return;
        }
        if (right)
            return;
        if (inLane)
        {
            gesture = Gesture::velocityBox;
            selected.clear();
        }
        else if (area.contains(point))
        {
            selected.clear();
            gesture = !editable || mode.getToggleState() ? Gesture::box : Gesture::draw;
            if (gesture == Gesture::draw && editable)
                updatePreview(point, false);
        }
        notify();
    }

    void updatePreview(ju::Point<int> point, bool dragged)
    {
        if (!clip)
            return;
        const auto model = MidiNoteEditor(*clip);
        const auto limits = model.range();
        if (gesture == Gesture::velocityBox)
        {
            box = ju::Rectangle<int>(anchor, point).expanded(1)
                .getIntersection(noteArea().withY(laneY()).withHeight(G::lane));
            selected.clear();
            for (const auto& note : model.notes())
                if (limits.contains(note.start))
                {
                    const auto handle = velocityHandle(note);
                    const auto stem = ju::Rectangle<float>(handle.getCentreX() - 1, handle.getCentreY(), 2,
                        static_cast<float>(laneY() + G::lane - 3) - handle.getCentreY());
                    if (handle.intersects(box.toFloat()) || stem.intersects(box.toFloat()))
                        selected.push_back(note.id);
                }
            return;
        }
        if (gesture == Gesture::box)
        {
            const auto gridBounds = noteArea().withRight(
                std::min(noteArea().getRight(), ju::roundToInt(grid.x(limits.getEnd()))));
            box = ju::Rectangle<int>(anchor, point).expanded(1).getIntersection(gridBounds);
            selected.clear();
            for (const auto& note : model.notes())
                if (!contains(note.id) && note.end() > limits.getStart() && note.start < limits.getEnd()
                    && grid.bounds(note).intersects(box.toFloat()))
                    selected.push_back(note.id);
            return;
        }
        if (!editable)
            return;
        preview = originals;
        bool timingChanged = false;
        const auto raw = grid.beat(static_cast<float>(point.x));
        if (gesture == Gesture::draw)
        {
            const auto start = std::max(0.0, step() > 0
                ? limits.getStart() + std::floor((grid.beat(static_cast<float>(anchor.x)) - limits.getStart()) / step()) * step()
                : editCursor);
            const auto length = dragged ? std::max(step(), snapped(raw) - start) : rememberedLength;
            preview = {{ {}, start, std::min(limits.getEnd() - start, std::max(MidiNoteEditor::minimumLength, length)),
                         grid.pitch(static_cast<float>(anchor.y)), rememberedVelocity }};
        }
        else if (gesture == Gesture::move || gesture == Gesture::resizeStart || gesture == Gesture::resizeEnd)
        {
            auto shift = (point.x - anchor.x) / grid.scale;
            if (step() > 0.0)
                shift = std::round(shift / step()) * step();
            auto pitches = gesture == Gesture::move
                ? grid.pitch(static_cast<float>(point.y)) - grid.pitch(static_cast<float>(anchor.y)) : 0;
            double lower = -std::numeric_limits<double>::infinity(), upper = -lower;
            for (const auto& note : originals)
            {
                const auto minimum = std::min(note.length, MidiNoteEditor::minimumLength);
                if (gesture == Gesture::move || gesture == Gesture::resizeStart)
                    lower = std::max(lower, std::max(0.0, limits.getStart()) - note.start);
                if (gesture == Gesture::move || gesture == Gesture::resizeEnd)
                    upper = std::min(upper, limits.getEnd() - note.end());
                if (gesture == Gesture::resizeStart)
                    upper = std::min(upper, note.length - minimum);
                if (gesture == Gesture::resizeEnd)
                    lower = std::max(lower, minimum - note.length);
                pitches = std::clamp(pitches, -note.pitch, 127 - note.pitch);
            }
            shift = std::clamp(shift, std::min(0.0, lower), std::max(0.0, upper));
            timingChanged = shift != 0.0;
            for (auto& note : preview)
            {
                if (gesture != Gesture::resizeEnd)
                    note.start += shift;
                if (gesture == Gesture::resizeStart)
                    note.length -= shift;
                if (gesture == Gesture::resizeEnd)
                    note.length += shift;
                note.pitch += pitches;
            }
        }
        else if (gesture == Gesture::velocity || gesture == Gesture::rightVelocity)
        {
            const auto dy = anchor.y - point.y;
            auto delta = velocityFromLane ? ju::roundToInt(dy * 126.0 / (G::lane - 8)) : dy;
            for (const auto& note : originals)
                delta = std::clamp(delta, 1 - note.velocity, 127 - note.velocity);
            for (auto& note : preview)
                note.velocity += delta;
        }
        if (!std::all_of(preview.begin(), preview.end(), [&](const auto& note) {
                if (gesture == Gesture::velocity || gesture == Gesture::rightVelocity || (gesture == Gesture::move && !timingChanged))
                    return note.pitch >= 0 && note.pitch <= 127;
                return model.valid(note);
            }))
            preview.clear();
        if ((gesture == Gesture::velocity || gesture == Gesture::rightVelocity) && !preview.empty())
        {
            const auto [low, high] = std::minmax_element(preview.begin(), preview.end(),
                [](const auto& a, const auto& b) { return a.velocity < b.velocity; });
            velocityReadout = VelocityReadout { previewFor(clicked).velocity, point, low->velocity, high->velocity };
        }
        if (gesture == Gesture::move && !preview.empty())
        {
            const auto& note = previewFor(clicked);
            if (note.pitch != lastAudition)
            {
                audition(note.pitch, note.velocity);
                lastAudition = note.pitch;
            }
        }
    }

    void mouseDrag(const ju::MouseEvent& event) override
    {
        if (gesture != Gesture::none && (gestureDragged || event.getDistanceFromDragStart() >= 4))
        {
            gestureDragged = true;
            updatePreview(event.getPosition() - canvas().getPosition(), true);
            notify();
        }
    }

    void mouseUp(const ju::MouseEvent& event) override
    {
        if (!clip || gesture == Gesture::none)
        {
            cancelGesture();
            return;
        }
        const bool dragged = gestureDragged || event.getDistanceFromDragStart() >= 4;
        if (!dragged && canMutate() && deleteOnClick)
        {
            if (mutation().remove({ clicked.id }, "Delete MIDI note"))
                std::erase(selected, clicked.id);
            stopAudition();
            cancelGesture();
            notify();
            return;
        }
        if (dragged)
            updatePreview(event.getPosition() - canvas().getPosition(), true);
        if (canMutate() && !preview.empty())
        {
            auto model = mutation();
            if (gesture == Gesture::draw)
            {
                selected = model.insert(preview, "Draw MIDI note");
                if (!selected.empty())
                {
                    if (dragged)
                        rememberedLength = preview.front().length;
                    audition(preview.front().pitch, preview.front().velocity);
                }
            }
            else if (dragged)
            {
                const bool adjustingVelocity = gesture == Gesture::velocity || gesture == Gesture::rightVelocity;
                const auto label = adjustingVelocity ? "Set MIDI velocity"
                    : (gesture == Gesture::resizeStart || gesture == Gesture::resizeEnd) ? "Resize MIDI notes" : "Move MIDI notes";
                if (model.change(preview, label) && adjustingVelocity)
                    rememberedVelocity = previewFor(clicked).velocity;
            }
        }
        if (!dragged && gesture == Gesture::rightVelocity)
        {
            if (contains(clicked.id))
                std::erase(selected, clicked.id);
            else
                selected.push_back(clicked.id);
        }
        if (!dragged && (gesture == Gesture::move || gesture == Gesture::resizeStart
            || gesture == Gesture::resizeEnd
            || (gesture == Gesture::velocity && event.getNumberOfClicks() == 1)))
            selected = { clicked.id };
        cancelGesture();
        notify();
    }

    void mouseWheelMove(const ju::MouseEvent&, const ju::MouseWheelDetails& wheel) override
    {
        if (!clip)
            return;
        stopAudition();
        cancelGesture();
        if (wheel.deltaY != 0)
            scrollPitch(-ju::roundToInt(wheel.deltaY * 12));
        else if (wheel.deltaX != 0)
            scrollTime(-wheel.deltaX * visibleBeats());
    }

    void timerCallback() override { stopAudition(); }

    void stopAudition()
    {
        stopTimer();
        if (auditionTrack)
        {
            auditionTrack->turnOffGuideNotes(auditionChannel);
            auditionTrack = nullptr;
        }
    }

    void focusLost(FocusChangeType) override
    {
        stopAudition();
        cancelGesture();
        repaint();
    }

    bool keyPressed(const ju::KeyPress& key) override
    {
        if (key != ju::KeyPress::escapeKey || gesture == Gesture::none)
            return false;
        stopAudition();
        cancelGesture();
        repaint();
        return true;
    }

    void visibilityChanged() override
    {
        if (!isVisible())
        {
            stopAudition();
            cancelGesture();
            playbackCursor.reset();
            followResumeTime = 0.0;
        }
    }

    void cancelGesture()
    {
        gesture = Gesture::none;
        deleteOnClick = velocityFromLane = false;
        velocityReadout.reset();
        gestureDragged = false;
        originals.clear();
        preview.clear();
        clicked = {};
        box = {};
        lastAudition = -1;
    }

    te::MidiClip::Ptr clip;
    te::AudioTrack::Ptr auditionTrack;
    te::MidiChannel auditionChannel { 1 };
    bool editable = false, active = false;
    NoteGrid grid;
    Gesture gesture = Gesture::none;
    GridNote clicked {};
    ju::Point<int> anchor;
    ju::Rectangle<int> box;
    struct VelocityReadout { int value; ju::Point<int> pointer; int low, high; };
    std::optional<VelocityReadout> velocityReadout;
    std::optional<double> playbackCursor;
    double editCursor = 0.0, followResumeTime = 0.0, rememberedLength = 0.25;
    static constexpr int defaultVelocity = 96;
    int lastAudition = -1, rememberedVelocity = defaultVelocity;
    bool gestureDragged = false, deleteOnClick = false, velocityFromLane = false;
    std::vector<ju::ValueTree> selected;
    std::vector<GridNote> originals, preview, clipboard;
    ju::Label name;
    ju::TextButton close { "X" }, mode { "DRAW" }, quantize { "QUANTIZE" };
    ju::ComboBox snap;
    ju::Slider velocity;
    EditorScrollBar horizontal { false }, vertical { true };
};
