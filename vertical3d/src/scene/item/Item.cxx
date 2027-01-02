/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Item.h"

#include <api/type/Transform.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <glm/ext/quaternion_float.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::item {

namespace {

/**
 * The six orders, each beside its name, in the order the enumeration lists them.
 **/
constexpr std::array<std::pair<Item::Order, std::string_view>, 6> NAMED{ {
{ Item::Order::XYZ, "XYZ" }, { Item::Order::XZY, "XZY" }, { Item::Order::YXZ, "YXZ" },
{ Item::Order::YZX, "YZX" }, { Item::Order::ZXY, "ZXY" }, { Item::Order::ZYX, "ZYX" } } };

};  // namespace

/**
 **/
Item::Item() :
    id_(nextId()),
    selected_(false),
    documentId_(0) {
}

/**
 **/
Item::~Item() {
}

/**
 **/
unsigned int Item::nextId() noexcept {
    static std::atomic<unsigned int> last{ 0 };  // process-wide: a run-unique id counter, so ids stay unique whichever scene holds an item
    return ++last;
}

/**
 **/
unsigned int Item::id() const noexcept {
    return id_;
}

/**
 **/
const v3d::type::Transform& Item::placement() const noexcept {
    return placement_;
}

/**
 **/
void Item::placement(const v3d::type::Transform& placement) noexcept {
    placement_ = placement;
    changed();
}

/**
 **/
const std::string& Item::name() const noexcept {
    return name_;
}

/**
 **/
void Item::name(const std::string& name) {
    name_ = name;
    changed();
}

/**
 **/
glm::vec3 Item::translation() const noexcept {
    return placement_.position;
}

/**
 **/
void Item::translation(const glm::vec3& translation) noexcept {
    placement_.position = translation;
    changed();
}

/**
 **/
glm::quat Item::rotation() const noexcept {
    return placement_.rotation;
}

/**
 **/
void Item::rotation(const glm::quat& rotation) noexcept {
    placement_.rotation = rotation;
    changed();
}

/**
 **/
glm::vec3 Item::scale() const noexcept {
    return placement_.scale;
}

/**
 **/
void Item::scale(const glm::vec3& scale) noexcept {
    placement_.scale = scale;
    changed();
}

/**
 **/
void Item::translate(const glm::vec3& offset) noexcept {
    placement_.position += offset;
    changed();
}

/**
 **/
Item::Order Item::order() const noexcept {
    return order_;
}

/**
 **/
void Item::order(Order order) noexcept {
    order_ = order;
    changed();
}

/**
 **/
glm::mat4 Item::matrix() const {
    return placement_.matrix();
}

/**
 **/
std::int64_t Item::documentId() const noexcept {
    return documentId_;
}

/**
 **/
void Item::documentId(std::int64_t id) noexcept {
    documentId_ = id;
}

/**
 **/
std::uint64_t Item::revision() const noexcept {
    return changes_;
}

/**
 **/
void Item::changed() noexcept {
    changes_++;
}

/**
 **/
const Item::Shown& Item::shown() const noexcept {
    return shown_;
}

/**
 **/
void Item::shown(const Shown& shown) noexcept {
    shown_ = shown;
    changed();
}

/**
 **/
const Item::Numbers& Item::constraints() const noexcept {
    return constraints_;
}

/**
 **/
void Item::constraints(const Numbers& numbers) {
    constraints_ = numbers;
    changed();
}

/**
 **/
bool Item::selected() const noexcept {
    return selected_;
}

/**
 **/
void Item::selected(bool selected) noexcept {
    selected_ = selected;
}

/**
 **/
std::string name(Item::Kind kind) {
    switch (kind) {
        case Item::Kind::Mesh:
            return "Mesh";
        case Item::Kind::Camera:
            return "Camera";
        case Item::Kind::Light:
            return "Light";
        case Item::Kind::Group:
            return "Group";
        case Item::Kind::Curve:
            return "Curve";
        case Item::Kind::Joint:
            return "Joint";
        case Item::Kind::Joint2D:
            return "2D Joint";
        case Item::Kind::Figure:
            return "Figure";
        case Item::Kind::Lattice:
            return "Lattice";
    }
    return std::string();
}

/**
 **/
std::string_view name(Item::Order order) noexcept {
    for (const auto& [each, named] : NAMED) {
        if (each == order) {
            return named;
        }
    }
    return std::string_view();
}

/**
 **/
std::optional<Item::Order> orderNamed(std::string_view text) noexcept {
    for (const auto& [each, named] : NAMED) {
        if (named == text) {
            return each;
        }
    }
    return std::nullopt;
}

};  // namespace v3d::editor::scene::item
