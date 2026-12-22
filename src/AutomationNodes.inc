// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

        static constexpr const char* transactionName = "Edit automation nodes";
        using Parameter = MixerStrip::Parameter;
        struct Node
        {
            double time;
            float value;
            bool operator==(const Node&) const = default;
        };
        using Nodes = std::vector<Node>;
        struct CopiedNode { double offset, position; float native; };
        std::vector<CopiedNode> clipboard;
        Parameter source = MixerStrip::gain;
        Nodes selected, preview;
        std::optional<AutomationDestination> target;
        std::optional<te::TimeRange> viewport;
        std::optional<double> cursor;
        ju::TextButton mode { "DRAW" }, clearButton { "Clear Envelope" };
        enum class Gesture { none, draw, box, move };
        Gesture gesture = Gesture::none;
        ju::Point<int> anchor, pointer;
        Node grabbed {};
        bool dragged = false;

        ju::Label nodeTime, nodeValue;

        void refreshFields()
        {
            const auto& nodes = preview.empty() ? selected : preview;
            const bool single = nodes.size() == 1 && scaleParameter.has_value();
            const bool enabled = single && gesture == Gesture::none && editable();
            for (auto* field : { &nodeTime, &nodeValue })
            {
                if (!enabled && field->isBeingEdited())
                    field->hideEditor(true);
                field->setEnabled(enabled);
                if (field->isBeingEdited())
                    continue;
                ju::String text;
                if (single)
                {
                    const auto node = nodes.front();
                    const bool pan = *scaleParameter == Parameter::balance;
                    text = field == &nodeTime ? ju::String(node.time, 6) + " s"
                        : ju::String(mixerDisplayValue(*scaleParameter, node.value), pan ? 0 : 1)
                            + (pan ? " %" : " dB");
                }
                field->setText(text, ju::dontSendNotification);
            }
        }

        static std::optional<double> parseNumber(ju::String text, const ju::String& unit)
        {
            text = text.trim();
            if (text.endsWithIgnoreCase(unit))
                text = text.dropLastCharacters(unit.length()).trimEnd();
            if (text.startsWithChar('+'))
            {
                text = text.substring(1);
                if (text.startsWithChar('-'))
                    return {};
            }
            const auto* begin = text.toRawUTF8();
            const auto* end = begin + std::strlen(begin);
            double number = 0;
            const auto parsed = std::from_chars(begin, end, number);
            if (parsed.ec != std::errc() || parsed.ptr != end || !std::isfinite(number))
                return {};
            return number;
        }

        bool editNumber(bool time, const ju::String& text)
        {
            if (!editable() || gesture != Gesture::none || selected.size() != 1 || !scaleParameter)
                return false;
            const auto parsed = parseNumber(text, time ? "s" : *scaleParameter == Parameter::balance ? "%" : "dB");
            if (!parsed)
                return false;
            const double number = *parsed;
            auto node = selected.front();
            if (time)
            {
                if (!inside(number))
                    return false;
                node.time = snap(number);
                auto& curve = owner.mixerAutomationParameter(*target)->getCurve();
                for (int i = 0; i < curve.getNumPoints(); ++i)
                {
                    const auto other = curve.getPointTime(i).inSeconds();
                    if ((other < selected.front().time && node.time <= other)
                        || (other > selected.front().time && node.time >= other))
                        return false;
                }
            }
            else
            {
                if (number < scale.getMinimum() || number > scale.getMaximum())
                    return false;
                node.value = nativeAt(scale.valueToProportionOfLength(number));
            }
            return node != selected.front() && commit(Operation::move, { node });
        }

        void resetSelection()
        {
            selected.clear();
            preview.clear();
            gesture = Gesture::none;
            cursor.reset();
            refreshFields();
            repaint();
        }

        void syncTarget()
        {
            if (gesture != Gesture::none && !owner.ordinaryTransport())
                resetSelection();
            if (target != owner.displayedAutomation || viewport != owner.timeSelection)
            {
                resetSelection();
                target = owner.displayedAutomation;
                viewport = owner.timeSelection;
            }
            if (target)
                configureScale(std::get<Parameter>(target->parameter));
        }

        bool editable() const
        {
            return owner.autoEditing && target && target == owner.displayedAutomation
                && viewport == owner.timeSelection && owner.validAutomationWindow()
                && owner.ordinaryTransport() && !owner.edit->isRendering() && owner.mixerAutomationParameter(*target);
        }

        ju::Rectangle<int> graph() const
        {
            return getLocalBounds().withTrimmedLeft(parameters.getWidth()).reduced(10, 14)
                .withTrimmedBottom(22).withTrimmedLeft(64);
        }

        double snap(double seconds) const
        {
            return owner.snapSeconds(seconds, {}, true);
        }

        double timeAt(int x) const
        {
            return viewport->getStart().inSeconds() + viewport->getLength().inSeconds()
                * (x - graph().getX()) / graph().getWidth();
        }

        double position(float native)
        {
            return scale.valueToProportionOfLength(ju::jlimit(scale.getMinimum(), scale.getMaximum(),
                mixerDisplayValue(*scaleParameter, native)));
        }

        float nativeAt(double proportion)
        {
            const auto raw = scale.proportionOfLengthToValue(ju::jlimit(0.0, 1.0, proportion));
            const auto value = static_cast<float>(std::round(raw / scale.getInterval()) * scale.getInterval());
            return *scaleParameter == MixerStrip::balance ? value / 100.0f : te::decibelsToVolumeFaderPosition(value);
        }

        ju::Point<float> point(Node node)
        {
            const auto area = graph();
            return { static_cast<float>(area.getX() + area.getWidth()
                         * (node.time - viewport->getStart().inSeconds()) / viewport->getLength().inSeconds()),
                     static_cast<float>(area.getBottom() - area.getHeight() * position(node.value)) };
        }

        bool inside(double time) const
        {
            return time >= viewport->getStart().inSeconds() && time <= viewport->getEnd().inSeconds();
        }

        static Node read(te::AutomationCurve& curve, int i)
        {
            return { curve.getPointTime(i).inSeconds(), curve.getPointValue(i) };
        }

        bool contains(Node node) const
        {
            // Box selection, group moves and paste retain native time order.
            const auto it = std::lower_bound(selected.begin(), selected.end(), node.time,
                [](Node n, double time) { return n.time < time; });
            return it != selected.end() && *it == node;
        }

        // Only mutate on release. Native removePoint maintains curve attachment
        // even when the last point disappears. No viewport boundary points.
        enum class Operation { insert, move, erase, paste, clear };
        bool commit(Operation operation, Nodes nodes = {})
        {
            if (!editable() || (nodes.empty() && operation != Operation::erase && operation != Operation::clear))
                return false;
            auto& curve = owner.mixerAutomationParameter(*target)->getCurve();
            for (auto node : nodes)
                if (!inside(node.time))
                    return false;
            std::vector<int> remove;
            size_t matched = 0;
            for (int i = 0; i < curve.getNumPoints(); ++i)
            {
                const auto existing = read(curve, i);
                if (operation == Operation::clear)
                    remove.push_back(i);
                else if (!inside(existing.time))
                    continue;
                else if (operation == Operation::paste)
                {
                    if (existing.time >= nodes.front().time && existing.time <= nodes.back().time)
                        remove.push_back(i);
                }
                else if (operation != Operation::insert && contains(existing))
                {
                    ++matched;
                    remove.push_back(i);
                }
                else
                {
                    const auto next = std::lower_bound(nodes.begin(), nodes.end(), existing.time - 1.e-9,
                        [](Node n, double time) { return n.time < time; });
                    if (next != nodes.end() && std::abs(next->time - existing.time) < 1.e-9)
                        return false;
                }
            }
            if ((operation == Operation::move || operation == Operation::erase) && matched != selected.size())
                return false;
            if (nodes.empty() && remove.empty())
                return false;
            auto& history = owner.edit->getUndoManager();
            history.beginNewTransaction(transactionName);
            const bool changed = owner.editMixerCurve(*target, [&](auto& native) {
                for (auto i = remove.rbegin(); i != remove.rend(); ++i)
                    native.removePoint(*i);
                for (auto node : nodes)
                    native.addPoint(te::TimePosition::fromSeconds(node.time), node.value, 0.0f);
            });
            history.beginNewTransaction();
            if (changed)
                selected = std::move(nodes);
            repaint();
            return changed;
        }

        void confirmClear()
        {
            const auto destination = target;
            auto* project = owner.edit.get();
            if (editable() && ju::AlertWindow::showOkCancelBox(ju::MessageBoxIconType::WarningIcon,
                    "Clear Envelope?", "Delete all nodes for this parameter, including those outside the time window?",
                    "Clear Envelope", "Cancel", this)
                && project == owner.edit.get() && destination == target)
                commit(Operation::clear);
        }

        bool canApply(UniversalAction action) const
        {
            if (!editable() || gesture != Gesture::none)
                return false;
            if (action == UniversalAction::paste)
                return !clipboard.empty() && cursor && inside(snap(*cursor)) && inside(snap(*cursor) + clipboard.back().offset);
            return (action == UniversalAction::copy || action == UniversalAction::remove) && !selected.empty();
        }

        void apply(UniversalAction action)
        {
            if (!canApply(action))
                return;
            if (action == UniversalAction::copy)
            {
                source = *scaleParameter;
                clipboard.clear();
                for (auto node : selected)
                    clipboard.push_back({ node.time - selected.front().time, position(node.value), node.value });
            }
            else if (action == UniversalAction::paste)
            {
                cursor = snap(*cursor);
                Nodes nodes;
                const bool sameScale = source == *scaleParameter
                    || (source >= MixerStrip::fx1Send && *scaleParameter >= MixerStrip::fx1Send);
                for (auto node : clipboard)
                    nodes.push_back({ *cursor + node.offset, sameScale ? node.native : nativeAt(node.position) });
                commit(Operation::paste, std::move(nodes));
            }
            else
                commit(Operation::erase);
            owner.updateControls();
        }

        void mouseDown(const ju::MouseEvent& event) override
        {
            syncTarget();
            if (!editable() || !event.mods.isLeftButtonDown() || event.getNumberOfClicks() > 1
                || graph().isEmpty() || !graph().expanded(5).contains(event.getPosition()))
                return;
            anchor = pointer = event.getPosition();
            dragged = false;
            cursor = snap(timeAt(anchor.x));
            auto& curve = owner.mixerAutomationParameter(*target)->getCurve();
            float nearest = 7.0f;
            gesture = mode.getToggleState() ? Gesture::box : Gesture::draw;
            for (int i = 0; i < curve.getNumPoints(); ++i)
            {
                const auto node = read(curve, i);
                if (!inside(node.time))
                    continue;
                const auto distance = point(node).getDistanceFrom(anchor.toFloat());
                if (distance < nearest)
                {
                    nearest = distance;
                    grabbed = node;
                    gesture = Gesture::move;
                }
            }
            if (gesture != Gesture::move)
                selected.clear();
            else if (!contains(grabbed))
                selected = { grabbed };
            updatePreview(anchor);
        }

        void updatePreview(ju::Point<int> current)
        {
            pointer = current;
            dragged = dragged || pointer.getDistanceFrom(anchor) >= 4;
            preview.clear();
            if (gesture == Gesture::box && dragged)
            {
                selected.clear();
                auto& curve = owner.mixerAutomationParameter(*target)->getCurve();
                const ju::Rectangle<int> box(anchor, pointer);
                for (int i = 0; i < curve.getNumPoints(); ++i)
                {
                    const auto node = read(curve, i);
                    if (inside(node.time) && box.expanded(1).contains(point(node).roundToInt()))
                        selected.push_back(node);
                }
            }
            else if (gesture == Gesture::draw)
            {
                cursor = snap(timeAt(pointer.x));
                if (inside(*cursor))
                    preview.push_back({ *cursor, nativeAt(double(graph().getBottom() - pointer.y) / graph().getHeight()) });
            }
            else if (gesture == Gesture::move && dragged)
            {
                const auto delta = pointer - anchor;
                const auto dt = delta.x == 0 ? 0.0 : snap(grabbed.time + viewport->getLength().inSeconds()
                    * delta.x / graph().getWidth()) - grabbed.time;
                auto dy = -double(delta.y) / graph().getHeight();
                for (auto node : selected)
                {
                    const auto y = position(node.value);
                    dy = ju::jlimit(-y, 1.0 - y, dy);
                }
                for (auto node : selected)
                    preview.push_back({ node.time + dt, dy == 0.0 ? node.value : nativeAt(position(node.value) + dy) });
                if (!inside(preview.front().time) || !inside(preview.back().time))
                    preview.clear();
            }
            refreshFields();
            repaint();
        }

        void mouseDrag(const ju::MouseEvent& event) override
        {
            if (gesture != Gesture::none && editable() && !graph().isEmpty())
                updatePreview(event.getPosition());
        }

        void mouseUp(const ju::MouseEvent& event) override
        {
            if (gesture == Gesture::none)
                return;
            if (editable() && !graph().isEmpty())
            {
                updatePreview(event.getPosition());
                if (gesture == Gesture::draw && !preview.empty())
                    commit(Operation::insert, preview);
                else if (gesture == Gesture::move)
                {
                    if (dragged && !preview.empty() && preview != selected)
                        commit(Operation::move, preview);
                    else if (!dragged && !mode.getToggleState())
                    {
                        selected = { grabbed };
                        commit(Operation::erase);
                    }
                }
            }
            gesture = Gesture::none;
            preview.clear();
            owner.updateControls();
            repaint();
        }
