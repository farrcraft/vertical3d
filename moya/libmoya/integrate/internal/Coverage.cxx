/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/Coverage.h>

#include <api/type/Failure.h>
#include <moya/libmoya/integrate/internal/Names.h>

#include <moya/libmoya/film/Covering.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/integrate/Covered.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/channel/Cryptomatte.h>
#include <moya/libmoya/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::moya::integrate::internal {

Coverage::Coverage(const glm::uvec2 & resolution, const std::vector<channel::Channel> & channels, const scene::Scene & scene,
    const geometry::Prototypes & prototypes) :
    pixels_(static_cast<std::size_t>(resolution.x) * resolution.y) {
    for (const channel::Channel & channel : channels) {
        if (const std::optional<channel::Cryptomatte> layer = channel::cryptomatteOf(channel)) {
            layers_.push_back(*layer);
            names_.push_back(namesOf(layer->names, scene, prototypes));
            std::vector<std::uint32_t> & ids = ids_.emplace_back();
            for (const std::string & name : names_.back()) {
                ids.push_back(name.empty() ? kernel::integrate::kUncovered : channel::idOf(name));
            }
        }
    }
    if (layers_.empty()) {
        return;
    }
    held_.resize(layers_.size() * pixels_);
    whole_.assign(pixels_, 0.0);
}

bool Coverage::none() const {
    return layers_.empty();
}

void Coverage::add(const std::vector<kernel::integrate::Covered> & records, std::uint32_t samples) {
    if (layers_.empty()) {
        return;
    }
    for (std::size_t pixel = 0; pixel < pixels_; ++pixel) {
        for (std::uint32_t sample = 0; sample < samples; ++sample) {
            const kernel::integrate::Covered & record = records[(pixel * samples) + sample];
            whole_[pixel] += record.weight;
            for (std::size_t layer = 0; layer < layers_.size(); ++layer) {
                std::uint32_t index = record.object;
                if (layers_[layer].names == channel::Cryptomatte::Names::Asset) {
                    index = record.asset;
                } else if (layers_[layer].names == channel::Cryptomatte::Names::Material) {
                    index = record.material;
                }
                if (index >= ids_[layer].size() || ids_[layer][index] == kernel::integrate::kUncovered) {
                    continue;
                }
                std::vector<Held> & held = held_[(layer * pixels_) + pixel];
                const std::uint32_t id = ids_[layer][index];
                const auto found = std::find_if(held.begin(), held.end(), [id](const Held & each) { return each.id == id; });
                if (found == held.end()) {
                    held.push_back(Held { .id = id, .weight = record.weight });
                } else {
                    found->weight += record.weight;
                }
            }
        }
    }
}

void Coverage::rank(std::size_t layer, std::size_t pixel, const std::vector<std::uint32_t> & offsets, film::Snapshot & snapshot) const {
    std::vector<Held> ranked = held_[(layer * pixels_) + pixel];
    std::sort(ranked.begin(), ranked.end(), [](const Held & left, const Held & right) {
        return left.weight != right.weight ? left.weight > right.weight : left.id < right.id;
    });
    for (std::uint32_t at = 0; at < layers_[layer].ranks; ++at) {
        const std::size_t first = (pixel * snapshot.stride) + offsets[at / channel::kRanksPerChannel] + (std::size_t { 2 } * (at % channel::kRanksPerChannel));
        float * const out = &snapshot.values[first];
        out[0] = 0.0F;
        out[1] = 0.0F;
        if (at < ranked.size() && whole_[pixel] != 0.0) {
            out[0] = channel::floatOf(ranked[at].id);
            out[1] = static_cast<float>(ranked[at].weight / whole_[pixel]);
        }
    }
}

void Coverage::into(film::Snapshot & snapshot) const {
    for (std::size_t layer = 0; layer < layers_.size(); ++layer) {
        const std::vector<std::string> channels = channel::rankChannelsOf(layers_[layer]);
        std::vector<std::uint32_t> offsets;
        offsets.reserve(channels.size());
        for (const std::string & channel : channels) {
            offsets.push_back(snapshot.offset(channel));
        }
        std::set<std::uint32_t> seen;
        for (std::size_t pixel = 0; pixel < pixels_; ++pixel) {
            rank(layer, pixel, offsets, snapshot);
            for (const Held & each : held_[(layer * pixels_) + pixel]) {
                seen.insert(each.id);
            }
        }
        std::vector<std::string> named;
        for (std::size_t i = 0; i < names_[layer].size(); ++i) {
            if (!names_[layer][i].empty() && seen.contains(ids_[layer][i])) {
                named.push_back(names_[layer][i]);
            }
        }
        snapshot.manifests[layers_[layer].name] = channel::manifestOf(named);
    }
}

void Coverage::into(film::State & state) const {
    state.coverage.clear();
    if (layers_.empty()) {
        return;
    }
    state.coverage.resize(pixels_);
    for (std::size_t pixel = 0; pixel < pixels_; ++pixel) {
        std::vector<film::Covering> & out = state.coverage[pixel];
        out.push_back(film::Covering { .layer = film::Covering::kWhole, .id = 0, .weight = whole_[pixel] });
        for (std::size_t layer = 0; layer < layers_.size(); ++layer) {
            for (const Held & held : held_[(layer * pixels_) + pixel]) {
                out.push_back(film::Covering { .layer = static_cast<std::uint32_t>(layer), .id = held.id, .weight = held.weight });
            }
        }
    }
}

std::expected<void, v3d::type::Failure> Coverage::restore(const film::State & state) {
    if (layers_.empty()) {
        return {};
    }
    if (state.coverage.size() != pixels_) {
        return v3d::type::fail("the checkpoint holds no Cryptomatte coverage for every pixel");
    }
    for (std::size_t pixel = 0; pixel < pixels_; ++pixel) {
        whole_[pixel] = 0.0;
        for (std::size_t layer = 0; layer < layers_.size(); ++layer) {
            held_[(layer * pixels_) + pixel].clear();
        }
        for (const film::Covering & entry : state.coverage[pixel]) {
            if (entry.layer == film::Covering::kWhole) {
                whole_[pixel] = entry.weight;
            } else if (entry.layer < layers_.size()) {
                held_[(entry.layer * pixels_) + pixel].push_back(Held { .id = entry.id, .weight = entry.weight });
            } else {
                return v3d::type::fail("the checkpoint's Cryptomatte coverage names a layer the render does not have");
            }
        }
    }
    return {};
}

};  // namespace v3d::moya::integrate::internal
