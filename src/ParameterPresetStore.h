// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

// Presets are app preferences. The project retains the parameter values and
// a separate snapshot for the editor's selected/modified indication.
class ParameterPresetStore
{
public:
    explicit ParameterPresetStore(ju::PropertiesFile& properties) : settings(properties) {}

    static ju::ValueTree create(const ju::String& type, const ju::String& id, const ju::String& name)
    {
        return { "Preset", { { "type", type }, { "id", id }, { "name", name } } };
    }

    static ju::ValueTree value(const ju::String& parameter, float number)
    {
        return { "Value", { { "parameter", parameter }, { "number", number } } };
    }

    ju::ValueTree read() const
    {
        auto root = ju::ValueTree::fromXml(settings.getValue(key));
        return root.hasType("SimpleDAWPresets") ? root : ju::ValueTree("SimpleDAWPresets");
    }

    bool saveNew(ju::ValueTree preset)
    {
        auto root = read();
        for (auto existing : root)
            if (existing["type"] == preset["type"]
                && existing["name"].toString().equalsIgnoreCase(preset["name"].toString()))
                return false;
        root.appendChild(preset, nullptr);
        const auto previous = settings.getValue(key);
        settings.setValue(key, root.toXmlString());
        if (settings.saveIfNeeded())
            return true;
        settings.setValue(key, previous);
        return false;
    }

private:
    static constexpr auto key = "parameterPresetsV1";
    ju::PropertiesFile& settings;
};
