/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Tags.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>

namespace v3d::editor::scene::exchange::painted {

namespace {

constexpr const char* const SPACES = " \t";

/**
 * A text without the spaces at its ends.
 **/
std::string trimmed(const std::string& text) {
    const std::size_t first = text.find_first_not_of(SPACES);
    return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(SPACES) - first + 1);
}

/**
 * A text with its ASCII capitals made small.
 **/
std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](char letter) { return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter; });
    return text;
}

/**
 * Take one tag into those of a name.
 *
 * @param tag what the brackets hold
 * @return whether it is a tag
 **/
bool take(const std::string& tag, Tags* tags) {
    const std::size_t colon = tag.find(':');
    const std::string word = lowered(trimmed(tag.substr(0, colon)));
    const std::string value = colon == std::string::npos ? std::string() : trimmed(tag.substr(colon + 1));
    if (word == "slot" || word == "skin") {
        std::optional<std::string>& taken = word == "slot" ? tags->slot : tags->skin;
        taken = taken.value_or(value);
    } else if (word == "mesh") {
        tags->mesh = true;
        tags->linked = tags->linked || !value.empty();
    } else if (word == "ignore") {
        tags->ignored = true;
    } else {
        return false;
    }
    return true;
}

/**
 * Give a tag without a value the name, or take it away when there is none.
 * @return whether it was taken away
 **/
bool nameless(const std::string& name, std::optional<std::string>* tag) {
    if (!*tag || !(*tag)->empty()) {
        return false;
    }
    if (name.empty()) {
        tag->reset();
        return true;
    }
    *tag = name;
    return false;
}

};  // namespace

/**
 **/
Tags Tags::of(const std::string& name) {
    Tags made{ .name = name };
    bool tagged = false;
    std::size_t from = 0;
    for (std::size_t close = made.name.find(']'); close != std::string::npos; close = made.name.find(']', from)) {
        const std::size_t open = made.name.rfind('[', close);
        if (open == std::string::npos || open < from || !take(made.name.substr(open + 1, close - open - 1), &made)) {
            from = close + 1;
            continue;
        }
        // the space before a tag goes with it when there is one after it as well
        const std::string after = made.name.substr(close + 1);
        std::string before = made.name.substr(0, open);
        if (!before.empty() && !after.empty() && before.back() == ' ' && after.front() == ' ') {
            before.pop_back();
        }
        from = before.size();
        made.name = before + after;
        tagged = true;
    }
    if (tagged) {
        made.name = trimmed(made.name);
    }
    const bool slotless = nameless(made.name, &made.slot);
    const bool skinless = nameless(made.name, &made.skin);
    made.unnamed = slotless || skinless;
    return made;
}

};  // namespace v3d::editor::scene::exchange::painted
