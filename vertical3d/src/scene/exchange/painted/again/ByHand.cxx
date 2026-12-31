/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ByHand.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Match.h"
#include "Paint.h"

namespace v3d::editor::scene::exchange::painted::again {

namespace {

/**
 * The index of the part of a name, which has to be a layer.
 **/
std::expected<std::size_t, v3d::type::Failure> placeOf(const std::vector<image::Part>& parts, const std::string& name) {
    const auto found = std::ranges::find(parts, name, &image::Part::name);
    if (found == parts.end()) {
        return v3d::type::fail("there is no part called " + name);
    }
    if (!found->layer) {
        return v3d::type::fail("the part " + name + " is no layer");
    }
    return static_cast<std::size_t>(found - parts.begin());
}

/**
 * The index of the layer matched to a part, or none.
 **/
std::optional<std::size_t> layerOf(const std::vector<Match>& matches, std::size_t part) {
    const auto found = std::ranges::find(matches, std::optional(part), &Match::part);
    return found == matches.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - matches.begin()));
}

/**
 * Leave a part with nothing that a later read could match to a layer of the file by its id or name.
 **/
void release(const std::vector<Layer>& layers, image::Part* part) {
    const auto taken = [&layers](const std::string& name) { return std::ranges::find(layers, name, &Layer::name) != layers.end(); };
    image::Layer left = part->layer.value_or(image::Layer());
    left.id.reset();
    if (taken(left.name)) {
        left.name = part->name;
    }
    while (taken(left.name)) {
        left.name += " (replaced)";
    }
    part->layer = left;
}

};  // namespace

/**
 **/
std::expected<ByHand::Done, v3d::type::Failure> ByHand::correct(const std::vector<Layer>& layers, std::vector<image::Part>* parts,
    std::vector<Match>* matches) const {
    const std::expected<std::size_t, v3d::type::Failure> own = placeOf(*parts, part);
    if (!own) {
        return std::unexpected(own.error());
    }
    const std::expected<std::size_t, v3d::type::Failure> other = from ? placeOf(*parts, *from) : own;
    if (!other) {
        return std::unexpected(other.error());
    }
    if (from && *own == *other) {
        return v3d::type::fail("the part " + part + " has its own layer already");
    }
    const std::optional<std::size_t> layer = layerOf(*matches, *other);
    if (!layer) {
        return v3d::type::fail("the file has no layer for the part " + (*parts)[*other].name);
    }
    if (!from) {
        (*matches)[*layer] = { .frame = layers[*layer].frame };
        release(layers, &(*parts)[*own]);
        return Done{ .layer = *layer, .released = (*parts)[*own].id };
    }
    const auto give = [&](std::size_t which, std::size_t to) {
        const image::Frame frame = (*parts)[to].layer.value_or(image::Layer()).frame;
        (*matches)[which] = { .part = to, .by = Match::By::Hand, .frame = joined(frame, layers[which].frame) };
    };
    const std::optional<std::size_t> traded = layerOf(*matches, *own);
    give(*layer, *own);
    if (traded) {
        give(*traded, *other);
        return Done{ .layer = *layer };
    }
    release(layers, &(*parts)[*other]);
    return Done{ .layer = *layer, .released = (*parts)[*other].id };
}

/**
 **/
bool supersedes(const Scene& scene, std::int64_t part, std::int64_t later) {
    // a document id is never given twice and only grows, so it tells what was made first
    std::map<unsigned int, std::int64_t> first;
    for (const Scene::Showed& each : scene.showing(part)) {
        const auto [held, added] = first.emplace(each.figure->id(), each.attachment);
        held->second = std::min(held->second, each.attachment);
    }
    const std::vector<Scene::Showed> showed = scene.showing(later);
    return !showed.empty() && std::ranges::all_of(showed, [&](const Scene::Showed& each) {
        const auto held = first.find(each.figure->id());
        const item::flat::Attachment* const attachment = each.figure->setup().attachment(each.attachment);
        return held != first.end() && later > held->second && attachment != nullptr && attachment->images().size() == 1;
    });
}

};  // namespace v3d::editor::scene::exchange::painted::again
