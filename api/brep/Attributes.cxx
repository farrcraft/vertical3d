/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Attributes.h"

#include <api/brep/weight/Influence.h>
#include <api/brep/weight/Lists.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "Index.h"
#include "Layer.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep {

namespace {

/**
 * Why a Weights attribute is refused when it is not the mesh's one set of weights.
 **/
const char* const MISPLACED = "a mesh has one attribute of weights, on its points and named weights";

/**
 * One blended value of a type: a weighted sum, or for a Bool or an Int, the value of the part
 * with the most weight. A list of influences is mixed.
 **/
template <typename T, typename Held>
T blended(const Held& held, const std::vector<Attributes::Weight>& from) {
    if constexpr (std::is_same_v<T, weight::Influences>) {
        return weight::mixed(held, from);
    } else if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, std::int32_t>) {
        const auto heaviest = std::max_element(from.begin(), from.end(),
            [](const Attributes::Weight& left, const Attributes::Weight& right) { return left.weight < right.weight; });
        return heaviest == from.end() ? T(0) : T(held[heaviest->part]);
    } else {
        T sum(0);
        for (const Attributes::Weight& share : from) {
            sum += held[share.part] * share.weight;
        }
        return sum;
    }
}

};  // namespace

/**
 **/
std::size_t Attributes::alternative(Type type) {
    switch (type) {
        case Type::Bool:
            return BOOLS;
        case Type::Int:
            return INTS;
        case Type::Float:
            return FLOATS;
        case Type::Float2:
        case Type::Uv:
            return PAIRS;
        case Type::Float3:
            return TRIPLES;
        case Type::Float4:
        case Type::Color:
            return QUADS;
        case Type::Weights:
            return LISTS;
    }
    return FLOATS;
}

/**
 **/
const char* Attributes::domainName(Domain domain) {
    switch (domain) {
        case Domain::Point:
            return "points";
        case Domain::Edge:
            return "edges";
        case Domain::Face:
            return "faces";
        case Domain::Corner:
            return "corners";
    }
    return "parts";
}

/**
 **/
const std::vector<Layer>& Attributes::layers() const noexcept {
    return layers_;
}

/**
 **/
const Layer* Attributes::find(std::string_view name) const {
    const auto found = std::find_if(layers_.begin(), layers_.end(), [name](const Layer& layer) { return layer.name == name; });
    return found == layers_.end() ? nullptr : &*found;
}

/**
 **/
Layer* Attributes::find(std::string_view name) {
    const auto found = std::find_if(layers_.begin(), layers_.end(), [name](const Layer& layer) { return layer.name == name; });
    return found == layers_.end() ? nullptr : &*found;
}

/**
 **/
const Layer* Attributes::first(Domain domain, Type type) const {
    const auto found = std::find_if(layers_.begin(), layers_.end(),
        [domain, type](const Layer& layer) { return layer.domain == domain && layer.type == type; });
    return found == layers_.end() ? nullptr : &*found;
}

/**
 **/
std::expected<Layer*, v3d::type::Failure> Attributes::add(std::string_view name, Domain domain, Type type, std::size_t count) {
    if (name.empty()) {
        return v3d::type::fail("an attribute needs a name");
    }
    if (Layer* existing = find(name); existing != nullptr) {
        if (existing->domain != domain || existing->type != type) {
            return v3d::type::fail("the mesh already has an attribute " + std::string(name) + " of another domain or type");
        }
        return existing;
    }
    if (type == Type::Weights && (name != WEIGHTS || domain != Domain::Point)) {
        return v3d::type::fail(MISPLACED);
    }
    layers_.push_back(Layer{ .name = std::string(name), .domain = domain, .type = type, .values = zeros(type, count) });
    return &layers_.back();
}

/**
 **/
bool Attributes::remove(std::string_view name) {
    const auto found = std::find_if(layers_.begin(), layers_.end(), [name](const Layer& layer) { return layer.name == name; });
    if (found == layers_.end()) {
        return false;
    }
    layers_.erase(found);
    return true;
}

/**
 **/
void Attributes::grow(Domain domain) {
    for (Layer& layer : layers_) {
        if (layer.domain == domain) {
            std::visit([](auto& held) { held.push_back(typename std::decay_t<decltype(held)>::value_type{}); }, layer.values);
        }
    }
}

/**
 **/
void Attributes::select(Domain domain, const std::vector<Index>& kept) {
    for (Layer& layer : layers_) {
        if (layer.domain != domain) {
            continue;
        }
        std::visit([&kept](auto& held) {
            std::decay_t<decltype(held)> chosen;
            chosen.reserve(kept.size());
            for (const Index from : kept) {
                chosen.push_back(held[from]);
            }
            held = std::move(chosen);
        }, layer.values);
    }
}

/**
 **/
void Attributes::reset(Domain domain, std::size_t count) {
    for (Layer& layer : layers_) {
        if (layer.domain == domain) {
            layer.values = zeros(layer.type, count);
        }
    }
}

/**
 **/
void Attributes::copyPart(Domain domain, Index from, Index to) {
    for (Layer& layer : layers_) {
        if (layer.domain == domain) {
            std::visit([from, to](auto& held) { held[to] = held[from]; }, layer.values);
        }
    }
}

/**
 **/
void Attributes::blend(Domain domain, const std::vector<Blend>& blends) {
    for (Layer& layer : layers_) {
        if (layer.domain != domain) {
            continue;
        }
        std::visit([&blends](auto& held) {
            using T = std::decay_t<decltype(held)>::value_type;
            std::vector<T> made;
            made.reserve(blends.size());
            for (const Blend& one : blends) {
                made.push_back(blended<T>(held, one.from));
            }
            for (std::size_t entry = 0; entry < blends.size(); entry++) {
                held[blends[entry].into] = made[entry];
            }
        }, layer.values);
    }
}

/**
 **/
std::expected<void, v3d::type::Failure> Attributes::validate(const Counts& counts) const {
    for (const Layer& layer : layers_) {
        if (layer.values.index() != alternative(layer.type)) {
            return v3d::type::fail("attribute " + layer.name + " holds values of another type");
        }
        const std::size_t expected = counts[static_cast<std::size_t>(layer.domain)];
        if (layer.size() != expected) {
            return v3d::type::fail("attribute " + layer.name + " has " + std::to_string(layer.size()) + " values for " +
                std::to_string(expected) + " " + domainName(layer.domain));
        }
        if (layer.type == Type::Weights) {
            if (auto sound = weightsSound(layer); !sound) {
                return sound;
            }
        }
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Attributes::weightsSound(const Layer& layer) {
    if (layer.name != WEIGHTS || layer.domain != Domain::Point) {
        return v3d::type::fail(MISPLACED);
    }
    const auto& lists = std::get<std::vector<weight::Influences>>(layer.values);
    for (std::size_t point = 0; point < lists.size(); point++) {
        const weight::Influences& list = lists[point];
        for (std::size_t entry = 0; entry < list.size(); entry++) {
            if (entry > 0 && list[entry].group <= list[entry - 1].group) {
                return v3d::type::fail("the weight groups of vertex " + std::to_string(point) + " are not in order, each once");
            }
            const bool within = list[entry].weight > 0.0F && list[entry].weight <= 1.0F;
            if (!within) {
                return v3d::type::fail("a weight of vertex " + std::to_string(point) + " is not above 0 and at most 1");
            }
        }
    }
    return {};
}

/**
 **/
Values Attributes::zeros(Type type, std::size_t count) {
    switch (alternative(type)) {
        case BOOLS:
            return std::vector<bool>(count, false);
        case INTS:
            return std::vector<std::int32_t>(count, 0);
        case PAIRS:
            return std::vector<glm::vec2>(count, glm::vec2(0.0F));
        case TRIPLES:
            return std::vector<glm::vec3>(count, glm::vec3(0.0F));
        case QUADS:
            return std::vector<glm::vec4>(count, glm::vec4(0.0F));
        case LISTS:
            return std::vector<weight::Influences>(count);
        default:
            return std::vector<float>(count, 0.0F);
    }
}

};  // namespace v3d::brep
