/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Attachment.h"

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <string_view>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item::flat {

namespace {

/**
 * A kind that shows images.
 **/
template <typename Shape>
concept Imaged = requires(Shape shape) { shape.images; };

/**
 * A kind with geometry of its own, whose weight groups can be bound to joints.
 **/
template <typename Shape>
concept Shaped = requires(Shape shape) { shape.geometry; };

/**
 * A kind that can be bound to joints.
 **/
template <typename Shape>
concept Bound = requires(Shape shape) { shape.binds; };

/**
 * What each kind is called, in the order of Attachment::Shape.
 **/
constexpr std::array<std::string_view, std::variant_size_v<Attachment::Shape>> KINDS = { "region", "mesh", "linked mesh", "clip", "bounding box", "point", "path" };

};  // namespace

/**
 **/
std::string_view Attachment::kind() const noexcept {
    return KINDS[shape.index()];
}

/**
 **/
const std::vector<std::int64_t>& Attachment::images() const {
    static const std::vector<std::int64_t> none;
    return *std::visit([](const auto& each) {
        if constexpr (Imaged<decltype(each)>) {
            return &each.images;
        } else {
            return &none;
        }
    }, shape);
}

/**
 **/
std::size_t Attachment::shown() const {
    return std::visit([](const auto& each) -> std::size_t {
        if constexpr (Imaged<decltype(each)>) {
            return each.shown;
        } else {
            return 0;
        }
    }, shape);
}

/**
 **/
boost::shared_ptr<v3d::brep::BRep> Attachment::geometry() const {
    return std::visit([](const auto& each) {
        if constexpr (Shaped<decltype(each)>) {
            return each.geometry;
        } else {
            return boost::shared_ptr<v3d::brep::BRep>();
        }
    }, shape);
}

/**
 **/
void Attachment::geometry(const boost::shared_ptr<v3d::brep::BRep>& geometry) {
    std::visit([&geometry](auto& each) {
        if constexpr (Shaped<decltype(each)>) {
            each.geometry = geometry;
        }
    }, shape);
}

/**
 **/
std::set<std::int64_t> Attachment::joints() const {
    std::set<std::int64_t> found;
    std::visit([&found](const auto& each) {
        if constexpr (Bound<decltype(each)>) {
            for (const auto& bind : each.binds) {
                found.insert(bind.joint);
            }
        }
    }, shape);
    return found;
}

/**
 **/
void Attachment::bindTo(const Renamed& other) {
    std::visit([&other](auto& each) {
        if constexpr (Bound<decltype(each)>) {
            for (auto& bind : each.binds) {
                bind.joint = other(bind.joint);
            }
        }
    }, shape);
    if (auto* const path = std::get_if<outline::Path>(&shape)) {
        for (std::vector<outline::Path::Influence>& control : path->influences) {
            for (outline::Path::Influence& each : control) {
                each.joint = other(each.joint);
            }
        }
    }
}

/**
 **/
void Attachment::unbind(const std::set<std::int64_t>& joints) {
    const auto gone = [&joints](const auto& each) { return joints.contains(each.joint); };
    std::visit([&gone](auto& each) {
        if constexpr (Bound<decltype(each)>) {
            std::erase_if(each.binds, gone);
        }
    }, shape);
    if (auto* const path = std::get_if<outline::Path>(&shape)) {
        for (std::vector<outline::Path::Influence>& control : path->influences) {
            std::erase_if(control, gone);
        }
    }
}

};  // namespace v3d::editor::scene::item::flat
