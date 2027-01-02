/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Match.h"

#include <api/image/Image.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <vector>

#include "Paint.h"
#include "Unmatched.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::exchange::painted::again {

namespace {

using Indices = std::vector<std::size_t>;

/**
 * Whether a layer and a part are alike, each by its index.
 **/
using Alike = std::function<bool(std::size_t layer, std::size_t part)>;

void take(std::size_t layer, std::size_t part, Match::By by, Unmatched* left, std::vector<Match>* matches) {
    (*matches)[layer].part = part;
    (*matches)[layer].by = by;
    std::erase(left->layers, layer);
    std::erase(left->parts, part);
}

/**
 * Match each layer that is like one part alone, when no other layer is like that part.
 **/
void takeAlike(const Alike& alike, Match::By by, Unmatched* left, std::vector<Match>* matches) {
    const Unmatched before = *left;
    for (const std::size_t layer : before.layers) {
        const auto like = [&](std::size_t part) { return alike(layer, part); };
        const auto found = std::ranges::find_if(before.parts, like);
        if (found != before.parts.end() && std::ranges::count_if(before.parts, like) == 1 &&
            std::ranges::count_if(before.layers, [&](std::size_t other) { return alike(other, *found); }) == 1) {
            take(layer, *found, by, left, matches);
        }
    }
}

/**
 * Match each layer whose paint is that of one part alone.
 **/
void takePainted(const std::vector<Layer>& layers, const Match::Pixels& pixels, Unmatched* left, std::vector<Match>* matches) {
    if (left->layers.empty() || left->parts.empty()) {
        return;
    }
    std::map<std::size_t, std::vector<std::byte>> painted;
    std::map<std::size_t, std::vector<std::byte>> kept;
    for (const std::size_t layer : left->layers) {
        painted[layer] = paintIn(*layers[layer].pixels);
    }
    for (const std::size_t part : left->parts) {
        const boost::shared_ptr<v3d::image::Image> picture = pixels(part);
        kept[part] = picture ? paintIn(*picture) : std::vector<std::byte>();
    }
    const auto samePaint = [&](std::size_t layer, std::size_t part) { return !kept.at(part).empty() && kept.at(part) == painted.at(layer); };
    takeAlike(samePaint, Match::By::Pixels, left, matches);
}

};  // namespace

/**
 **/
std::vector<Match> Match::of(const std::vector<image::Part>& parts, const std::vector<Layer>& layers, const Pixels& pixels) {
    std::vector<Match> matches(layers.size());
    Unmatched left;
    for (std::size_t each = 0; each < layers.size(); each++) {
        left.layers.push_back(each);
    }
    std::vector<image::Layer> before;
    before.reserve(parts.size());
    for (const image::Part& each : parts) {
        if (each.layer) {
            left.parts.push_back(before.size());
        }
        before.push_back(each.layer.value_or(image::Layer()));
    }
    const auto sameId = [&](std::size_t layer, std::size_t part) { return layers[layer].id && layers[layer].id == before[part].id; };
    const auto sameName = [&](std::size_t layer, std::size_t part) { return layers[layer].name == before[part].name; };

    for (const std::size_t layer : Indices(left.layers)) {
        const auto found = std::ranges::find_if(left.parts, [&](std::size_t part) { return sameId(layer, part) && sameName(layer, part); });
        if (found != left.parts.end()) {
            take(layer, *found, By::IdAndName, &left, &matches);
        }
    }
    takeAlike(sameName, By::Name, &left, &matches);
    bool renumbered = false;
    for (std::size_t each = 0; each < layers.size(); each++) {
        const Match& match = matches[each];
        renumbered = renumbered || (match.part && match.by == By::Name && layers[each].id != before[*match.part].id);
    }
    takePainted(layers, pixels, &left, &matches);
    if (!renumbered && left.layers.size() == 1 && left.parts.size() == 1 && sameId(left.layers.front(), left.parts.front())) {
        take(left.layers.front(), left.parts.front(), By::Id, &left, &matches);
    }
    for (std::size_t each = 0; each < layers.size(); each++) {
        const std::optional<std::size_t>& part = matches[each].part;
        matches[each].frame = part ? joined(before[*part].frame, layers[each].frame) : layers[each].frame;
    }
    return matches;
}

};  // namespace v3d::editor::scene::exchange::painted::again
