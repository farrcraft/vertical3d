/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Component.h"

#include <api/type/geometry/Bound2D.h>
#include <api/ui/Motion.h>
#include <api/ui/component/Type.h>

#include "Layout.h"

#include <algorithm>
#include <atomic>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::ui {

// in declaration order, so that no member is initialised from one that is not yet set
Component::Component(component::Type type) :
    parent_(nullptr),
    position_(0.0F, 0.0F),
    size_(0.0F, 0.0F),
    zIndex_(0),
    id_(nextId()),
    visible_(true),
    enabled_(true),
    pickable_(false),
    focusable_(false),
    focused_(false),
    clip_(false),
    type_(type) {
}

Component::~Component() {
    // a child an app still holds must not name this as its parent once this is gone
    for (const boost::shared_ptr<Component>& child : children_) {
        if (child) {
            disown(*child);
        }
    }
}

bool Component::visible() const {
    return visible_;
}

void Component::visible(bool vis) {
    visible_ = vis;
}

unsigned int Component::id() const {
    return id_;
}

void Component::position(const glm::vec2& pos) {
    position_ = pos;
}

void Component::size(const glm::vec2& s) {
    size_ = s;
}

glm::vec2 Component::position() const {
    return position_;
}

glm::vec2 Component::size() const {
    return size_;
}

unsigned int Component::depth() const {
    return zIndex_;
}

void Component::depth(unsigned int index) {
    zIndex_ = index;
}

Layout& Component::layout() noexcept {
    return layout_;
}

const Layout& Component::layout() const noexcept {
    return layout_;
}

void Component::add(const boost::shared_ptr<Component>& child) {
    if (!child || child->parent_ != nullptr) {
        return;
    }
    child->parent_ = this;
    children_.push_back(child);
}

void Component::adopt(Component& item) noexcept {
    if (item.parent_ == nullptr && &item != this) {
        item.parent_ = this;
    }
}

void Component::disown(Component& item) noexcept {
    if (item.parent_ == this) {
        item.parent_ = nullptr;
    }
}

const std::vector<boost::shared_ptr<Component>>& Component::children() const noexcept {
    return children_;
}

Component* Component::parent() const noexcept {
    return parent_;
}

bool Component::pickable() const {
    return pickable_;
}

void Component::pickable(bool pick) {
    pickable_ = pick;
}

bool Component::focusable() const {
    return focusable_;
}

void Component::focusable(bool takes) {
    focusable_ = takes;
}

bool Component::focused() const {
    return focused_;
}

void Component::focused(bool on) {
    focused_ = on;
}

bool Component::clip() const {
    return clip_;
}

void Component::clip(bool cut) {
    clip_ = cut;
}

bool Component::enabled() const {
    return enabled_;
}

void Component::enabled(bool on) {
    enabled_ = on;
}

v3d::type::geometry::Bound2D Component::bound() const {
    v3d::type::geometry::Bound2D bound({.position = position_, .size = size_});
    return bound;
}

std::string_view Component::style() const {
    return style_;
}

void Component::style(const std::string& str) {
    style_ = str;
}

std::string_view Component::name() const {
    return name_;
}

void Component::name(const std::string& str) {
    name_ = str;
}
component::Type Component::type() const {
    return type_;
}

bool usable(const Component& component) noexcept {
    for (const Component* each = &component; each != nullptr; each = each->parent()) {
        if (!each->enabled()) {
            return false;
        }
    }
    return true;
}

bool accepts(const Component& component) noexcept {
    for (const Component* each = &component; each != nullptr; each = each->parent()) {
        if (!each->visible() || !each->enabled()) {
            return false;
        }
    }
    return true;
}

bool inDrawOrder(const std::vector<boost::shared_ptr<Component>>& components) noexcept {
    unsigned int deepest = 0;
    for (const boost::shared_ptr<Component>& component : components) {
        if (!component) {
            continue;
        }
        if (component->depth() < deepest) {
            return false;
        }
        deepest = component->depth();
    }
    return true;
}

std::vector<boost::shared_ptr<Component>> ordered(const std::vector<boost::shared_ptr<Component>>& components) {
    // a null entry has no depth to sort by and nothing to draw, so it is left out
    std::vector<boost::shared_ptr<Component>> sorted;
    sorted.reserve(components.size());
    std::copy_if(components.begin(), components.end(), std::back_inserter(sorted),
        [](const boost::shared_ptr<Component>& component) { return component != nullptr; });
    std::stable_sort(sorted.begin(), sorted.end(),
        [](const boost::shared_ptr<Component>& first, const boost::shared_ptr<Component>& second) {
            return first->depth() < second->depth();
        });
    return sorted;
}

Motion& Component::motion() noexcept {
    return motion_;
}

std::string_view Component::tooltip() const noexcept {
    return tooltip_;
}

void Component::tooltip(const std::string& text) {
    tooltip_ = text;
}

unsigned int Component::nextId() noexcept {
    static std::atomic<unsigned int> next{0};  // process-wide: a counter of ids unique across the run
    return next++;
}

};  // end namespace v3d::ui
