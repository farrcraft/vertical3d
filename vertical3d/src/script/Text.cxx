/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Text.h"

#include <api/animation/Curve.h>
#include <api/brep/Index.h>
#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Parts.h>
#include <vertical3d/src/scene/Scene.h>

#include "Parameter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::script {

namespace {

/**
 * The letter that names each kind of part, in the order of Component.
 **/
constexpr std::array<char, 4> LETTERS{ 'v', 'e', 'f', 'h' };

/**
 * @return a value as a script writes it
 **/
std::string written(const boost::json::value& value) {
    if (value.is_double()) {
        std::array<char, 32> digits{};
        const std::to_chars_result result = std::to_chars(digits.data(), digits.data() + digits.size(), value.as_double());
        return result.ec == std::errc() ? std::string(digits.data(), result.ptr) : boost::json::serialize(value);
    }
    if (value.is_array()) {
        std::string list = "[";
        for (const boost::json::value& each : value.as_array()) {
            list += (list.size() > 1 ? ", " : "") + written(each);
        }
        return list + "]";
    }
    return boost::json::serialize(value);
}

/**
 * @return a number read from all of a text, or nothing when the text is not one
 **/
std::optional<v3d::brep::Index> index(std::string_view text) {
    v3d::brep::Index read = 0;
    const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), read);
    if (text.empty() || result.ec != std::errc() || result.ptr != text.data() + text.size()) {
        return std::nullopt;
    }
    return read;
}

};  // namespace

/**
 **/
std::string path(std::string_view command) {
    std::string made;
    for (std::size_t at = 0; at < command.size(); ++at) {
        if (command.substr(at, 2) == "::") {
            made += '.';
            ++at;
        } else {
            made += command[at];
        }
    }
    return made;
}

/**
 **/
std::string line(std::string_view command, const std::vector<Parameter>& parameters, const boost::json::object& values) {
    std::string listed;
    for (const Parameter& parameter : parameters) {
        if (const boost::json::value* value = values.if_contains(parameter.name)) {
            listed += (listed.empty() ? "" : ", ") + parameter.name + ": " + written(*value);
        }
    }
    return path(command) + (listed.empty() ? "()" : "({ " + listed + " })");
}

/**
 **/
std::optional<Part> part(std::string_view text) {
    if (text.empty() || text.back() != ']') {
        return std::nullopt;
    }
    const std::size_t open = text.rfind('[');
    if (open == std::string_view::npos || open < 3 || text[open - 2] != '.') {
        return std::nullopt;
    }
    const auto letter = std::find(LETTERS.begin(), LETTERS.end(), text[open - 1]);
    if (letter == LETTERS.end()) {
        return std::nullopt;
    }
    const std::string_view run = text.substr(open + 1, text.size() - open - 2);
    const std::size_t colon = run.find(':');
    const std::optional<v3d::brep::Index> first = index(run.substr(0, colon));
    const std::optional<v3d::brep::Index> last = colon == std::string_view::npos ? first : index(run.substr(colon + 1));
    if (!first || !last || *last < *first) {
        return std::nullopt;
    }
    return Part{ .item = std::string(text.substr(0, open - 2)), .kind = static_cast<scene::item::Component>(letter - LETTERS.begin()),
        .first = *first, .last = *last };
}

/**
 **/
std::string text(const Part& part) {
    std::string run = std::to_string(part.first);
    if (part.last != part.first) {
        run += ":" + std::to_string(part.last);
    }
    return part.item + "." + LETTERS[static_cast<std::size_t>(part.kind)] + "[" + run + "]";
}

/**
 **/
std::vector<std::string> names(const scene::Items& items) {
    std::vector<std::string> named;
    named.reserve(items.size());
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        named.push_back(item->name());
    }
    return named;
}

/**
 **/
std::vector<std::string> selectedParts(const scene::Scene& scene, const scene::Items& items) {
    std::vector<std::string> parts;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        for (std::size_t kind = 0; kind < LETTERS.size(); ++kind) {
            const std::vector<v3d::brep::Index> chosen = scene.components().of(item->id(), static_cast<scene::item::Component>(kind));
            for (std::size_t at = 0; at < chosen.size();) {
                std::size_t end = at;
                while (end + 1 < chosen.size() && chosen[end + 1] == chosen[end] + 1) {
                    ++end;
                }
                parts.push_back(text({ .item = item->name(), .kind = static_cast<scene::item::Component>(kind), .first = chosen[at], .last = chosen[end] }));
                at = end + 1;
            }
        }
    }
    return parts;
}

/**
 **/
std::optional<std::string> resolve(const scene::Scene& scene, const std::vector<std::string>& names, scene::Items* items) {
    scene::Items found;
    for (const std::string& name : names) {
        const boost::shared_ptr<scene::item::Item> item = scene.named(name);
        if (!item) {
            return "there is no item called " + name;
        }
        if (std::find(found.begin(), found.end(), item) == found.end()) {
            found.push_back(item);
        }
    }
    *items = std::move(found);
    return std::nullopt;
}

/**
 **/
std::vector<std::string> keyNames(const scene::Scene& scene, const std::vector<scene::FrameKey>& keys) {
    std::vector<std::string> made;
    for (const scene::FrameKey& key : keys) {
        if (const boost::shared_ptr<scene::item::Item> item = scene.item(key.item)) {
            std::array<char, 32> digits{};
            const std::to_chars_result written = std::to_chars(digits.data(), digits.data() + digits.size(), key.frame);
            made.push_back(item->name() + "@" + std::string(digits.data(), written.ptr));
        }
    }
    return made;
}

/**
 **/
std::optional<std::string> resolveKeys(const scene::Scene& scene, const std::vector<std::string>& names, std::vector<scene::FrameKey>* keys) {
    std::vector<scene::FrameKey> found;
    for (const std::string& name : names) {
        const std::size_t at = name.rfind('@');
        float frame = 0.0F;
        bool formed = at != std::string::npos && at > 0;
        if (formed) {
            const char* end = name.data() + name.size();
            const std::from_chars_result read = std::from_chars(name.data() + at + 1, end, frame);
            formed = read.ec == std::errc() && read.ptr == end && std::isfinite(frame);
        }
        if (!formed) {
            return name + " does not name a key, as Cube@12 does";
        }
        const std::string itemName = name.substr(0, at);
        const boost::shared_ptr<scene::item::Item> item = scene.named(itemName);
        if (!item) {
            return "there is no item called " + itemName;
        }
        const std::vector<float> frames = scene.keyedFrames({ item });
        const auto keyed = std::find_if(frames.begin(), frames.end(),
            [frame](float each) { return std::fabs(each - frame) <= v3d::animation::Curve::SAME_FRAME; });
        if (keyed == frames.end()) {
            return itemName + " has no key on frame " + name.substr(at + 1);
        }
        found.push_back({ .item = item->id(), .frame = *keyed });
    }
    *keys = std::move(found);
    return std::nullopt;
}

/**
 **/
std::optional<std::string> refusal(const scene::Scene& scene, const std::vector<std::string>& parts, scene::item::Component kind) {
    for (const std::string& each : parts) {
        const std::optional<Part> named = part(each);
        if (!named) {
            return each + " does not name parts, as Cube.f[2] or Cube.v[0:3] does";
        }
        if (named->kind != kind) {
            return each + " is not of the kind of part written ." + LETTERS[static_cast<std::size_t>(kind)];
        }
        const boost::shared_ptr<scene::item::Item> item = scene.named(named->item);
        if (!item) {
            return "there is no item called " + named->item;
        }
        if (!scene::item::hasKind(*item, named->kind)) {
            return named->item + " has no parts of the kind " + each + " names";
        }
        for (v3d::brep::Index index = named->first; index <= named->last; ++index) {
            if (!scene::item::holds(*item, named->kind, index)) {
                return named->item + " has no part " + std::to_string(index) + " of the kind " + each + " names";
            }
        }
    }
    return std::nullopt;
}

/**
 **/
std::optional<std::string> select(scene::Scene* scene, const std::vector<std::string>& parts, scene::item::Component kind) {
    if (std::optional<std::string> problem = refusal(*scene, parts, kind)) {
        return problem;
    }
    scene->deselect();
    for (const std::string& each : parts) {
        const Part named = *part(each);
        const boost::shared_ptr<scene::item::Item> item = scene->named(named.item);
        item->selected(true);
        for (v3d::brep::Index index = named.first; index <= named.last; ++index) {
            scene->components().select(item->id(), named.kind, index, true);
        }
    }
    return std::nullopt;
}

};  // namespace v3d::editor::script
