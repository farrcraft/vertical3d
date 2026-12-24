/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/CudaLayouts.h>

#include <moya/libmoya/accel/Box.h>
#include <moya/libmoya/accel/Sweep.h>
#include <moya/libmoya/device/cuda/Placing.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/gpu/CudaLayout.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Group.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/slot/CutOuts.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/Sampled.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <set>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::device::gpu {

namespace {

/** How far from a key a sample's time may lie and still be held by it, as a share of a step. **/
constexpr float kOnKey = 1.0e-3F;

/** The most keys a moving instance is given, however fast it turns. **/
constexpr std::uint32_t kMostKeys = 4096;

/** A transformation by row, three rows of four, as OptiX's instance holds it. **/
void matrixInto(float (&out)[cuda::StructuresInput::Instance::kMatrix], const glm::mat4 & transform) {  // NOLINT(cppcoreguidelines-avoid-c-arrays) - OptiX's instances hold arrays
    // glm's matrices are indexed by column, then row
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 4; ++column) {
            out[(row * 4) + column] = transform[static_cast<glm::length_t>(column)][static_cast<glm::length_t>(row)];
        }
    }
}

/** How far two rotations turn from one another, in degrees. **/
float turnOf(const glm::quat & one, const glm::quat & other) {
    const float cosine = std::min(1.0F, std::fabs(glm::dot(one, other)));
    return glm::degrees(2.0F * std::acos(cosine));
}

};  // namespace

CudaLayout CudaLayouts::layout(const geometry::Prototypes & prototypes, const glm::vec3 * points, cuda::Building building, const CudaLayout * earlier,
    std::span<const std::uint32_t> rebuilt) {
    CudaLayouts layouts(prototypes, points, building, earlier, rebuilt);
    std::uint32_t count = 0;
    for (const geometry::Instance & instance : prototypes.instances) {
        count = std::max(count, instance.id + 1U);
    }
    layouts.out_.placings.resize(count);
    for (const geometry::Instance & instance : prototypes.instances) {
        cuda::Placing & placing = layouts.out_.placings[instance.id];
        placing.geometry = instance.kind == geometry::Prototype::Geometry ? instance.prototype : 0U;
        placing.figure = instance.figure;
        placing.order = instance.order;
        if (!instance.materials.empty()) {
            placing.cut = geometry::slot::CutOuts::listed(prototypes, instance) ? cuda::Cut::Out : cuda::Cut::Solid;
        }
    }
    layouts.reach(kWorld, kernel::geometry::kInstanceDepth, geometry::slot::CutOuts::kNone, false);
    layouts.out_.placed = layouts.scene(kWorld, kernel::geometry::kInstanceDepth) != kNothing;
    return std::move(layouts.out_);
}

CudaLayouts::CudaLayouts(const geometry::Prototypes & prototypes, const glm::vec3 * points, cuda::Building building, const CudaLayout * earlier,
    std::span<const std::uint32_t> rebuilt) : prototypes_(prototypes), cutOuts_(prototypes), points_(points), earlier_(earlier), rebuilt_(rebuilt.begin(), rebuilt.end()) {
    out_.input.open = prototypes.open;
    out_.input.close = prototypes.close;
    out_.input.building = building;
    // keys are spaced over the shutter, so a layout of another shutter keeps nothing
    if (earlier_ != nullptr && (earlier_->input.open != prototypes.open || earlier_->input.close != prototypes.close)) {
        earlier_ = nullptr;
    }
    if (earlier_ != nullptr) {
        for (std::uint32_t i = 0; i < earlier_->geometries.size(); ++i) {
            earlierGeometries_.emplace(earlier_->geometries[i], i);
        }
        for (std::uint32_t i = 0; i < earlier_->groups.size(); ++i) {
            earlierScenes_.emplace(earlier_->groups[i], i);
        }
    }
}

std::uint32_t CudaLayouts::keysOver(std::span<const float> times, float open, float close) {
    if (!(close > open) || times.size() < 2U) {
        return 1U;
    }
    const auto samples = static_cast<std::uint32_t>(times.size());
    for (std::uint32_t keys = 2; keys <= kKeysPerSample * samples; ++keys) {
        const float step = (close - open) / static_cast<float>(keys - 1U);
        const bool holds = std::all_of(times.begin(), times.end(), [&](float time) {
            if (time <= open || time >= close) {
                return true;
            }
            const float at = (time - open) / step;
            return std::fabs(at - std::round(at)) <= kOnKey;
        });
        if (holds) {
            return keys;
        }
    }
    return kKeysPerSample * samples;
}

float CudaLayouts::keyTime(std::uint32_t key, std::uint32_t keys, float open, float close) {
    if (keys < 2U) {
        return open;
    }
    if (key + 1U == keys) {
        return close;
    }
    return open + ((close - open) * static_cast<float>(key) / static_cast<float>(keys - 1U));
}

void CudaLayouts::place(CudaLayout & layout, const glm::vec3 * moving) {
    for (const auto & [geometry, first] : layout.movers) {
        cuda::StructuresInput::Geometry & held = layout.input.geometries[geometry];
        held.points.clear();
        for (std::uint32_t key = 0; key < held.keys; ++key) {
            held.points.push_back(moving + first + (static_cast<std::size_t>(key) * 3U * held.triangles));
        }
    }
}

cuda::StructuresInput::Srt CudaLayouts::srtOf(const kernel::geometry::Key & key) {
    cuda::StructuresInput::Srt out;
    // glm's matrices are indexed by column, then row
    out.scale[0] = key.scale[0][0];
    out.scale[1] = key.scale[1][1];
    out.scale[2] = key.scale[2][2];
    out.shear[0] = key.scale[1][0];
    out.shear[1] = key.scale[2][0];
    out.shear[2] = key.scale[2][1];
    out.rotation[0] = key.rotation.x;
    out.rotation[1] = key.rotation.y;
    out.rotation[2] = key.rotation.z;
    out.rotation[3] = key.rotation.w;
    out.translation[0] = key.translation.x;
    out.translation[1] = key.translation.y;
    out.translation[2] = key.translation.z;
    return out;
}

cuda::StructuresInput::Box CudaLayouts::boxOf(const accel::Box & box) {
    cuda::StructuresInput::Box out;
    out.lower[0] = box.lower.x;
    out.lower[1] = box.lower.y;
    out.lower[2] = box.lower.z;
    out.upper[0] = box.upper.x;
    out.upper[1] = box.upper.y;
    out.upper[2] = box.upper.z;
    return out;
}

const geometry::Group & CudaLayouts::group(std::uint32_t index) const {
    return index == kWorld ? prototypes_.world : prototypes_.groups[index];
}

bool CudaLayouts::left(const geometry::Instance & instance) {
    return instance.kind == geometry::Prototype::Volume || instance.visibility == 0U;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the group and its room, then the list
void CudaLayouts::reach(std::uint32_t from, std::uint32_t room, std::uint32_t around, bool drawn) {
    if (!reached_.insert(std::make_tuple(from, room, around, drawn)).second) {
        return;
    }
    for (const std::uint32_t index : group(from).instances) {
        const geometry::Instance & instance = prototypes_.instances[index];
        if (left(instance)) {
            continue;
        }
        const std::uint32_t list = cutOuts_.within(index, around);
        const bool part = drawn || instance.figure != 0;
        if (instance.kind == geometry::Prototype::Geometry) {
            if (part || cutOuts_.reaches(instance.prototype, list)) {
                filtered_.insert(instance.prototype);
            }
            if (part) {
                drawn_.insert(instance.prototype);
            }
        } else if (room > 1U) {
            reach(instance.prototype, room - 1U, list, part);
        }
    }
}

std::vector<float> CudaLayouts::timesOf(const geometry::Geometry & held) const {
    std::vector<float> out;
    for (const kernel::geometry::Sampled * sampled : { &held.points, &held.widths, &held.quadric, &held.controls }) {
        if (sampled->samples > 1U) {
            const auto first = prototypes_.times.begin() + sampled->times;
            out.insert(out.end(), first, first + sampled->samples);
        }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

std::uint32_t CudaLayouts::keysOf(const geometry::Geometry & held) const {
    return keysOver(timesOf(held), prototypes_.open, prototypes_.close);
}

cuda::StructuresInput::Geometry CudaLayouts::shapeOf(std::uint32_t index, const geometry::Geometry & held) const {
    cuda::StructuresInput::Geometry out;
    out.boxes = held.form != kernel::geometry::primitive::Form::Triangles;
    out.anyHit = !out.boxes && filtered_.contains(index);
    out.keys = keysOf(held);
    if (out.boxes) {
        out.primitives = held.count;
    } else {
        out.triangles = held.count;
    }
    return out;
}

bool CudaLayouts::alike(const cuda::StructuresInput::Geometry & one, const cuda::StructuresInput::Geometry & other) {
    return one.boxes == other.boxes && one.anyHit == other.anyHit && one.keys == other.keys;
}

std::uint32_t CudaLayouts::geometryOf(std::uint32_t index) {
    if (const auto found = geometries_.find(index); found != geometries_.end()) {
        return found->second;
    }
    const geometry::Geometry & held = prototypes_.geometries[index];
    std::uint32_t out = kNothing;
    if (held.count > 0U) {
        out = static_cast<std::uint32_t>(out_.input.geometries.size());
        out_.geometries.push_back(held.id);
        cuda::StructuresInput::Geometry shape = shapeOf(index, held);
        const cuda::StructuresInput::Geometry * was = nullptr;
        std::uint32_t from = cuda::kNew;
        bool updates = false;
        if (const auto found = earlierGeometries_.find(held.id); earlier_ != nullptr && found != earlierGeometries_.end()) {
            from = found->second;
            was = &earlier_->input.geometries[from];
            updates = out_.input.building == cuda::Building::Updating && earlier_->input.building == cuda::Building::Updating;
        }
        if (was != nullptr && alike(*was, shape)) {
            if (!rebuilt_.contains(held.id)) {
                shape.kept = from;
                out_.input.geometries.push_back(std::move(shape));
                geometries_.emplace(index, out);
                return out;
            }
            if (updates && !shape.boxes && was->triangles == shape.triangles) {
                shape.updated = from;
            }
        }
        out_.input.geometries.push_back(std::move(shape));
        fill(out_.input.geometries.back(), held);
    }
    geometries_.emplace(index, out);
    return out;
}

void CudaLayouts::fill(cuda::StructuresInput::Geometry & out, const geometry::Geometry & held) {
    const float open = prototypes_.open;
    const float close = prototypes_.close;
    if (!out.boxes) {
        if (held.points.samples <= 1U) {
            out.points.push_back(points_ + held.points.first);
            return;
        }
        const auto geometry = static_cast<std::uint32_t>(out_.input.geometries.size() - 1U);
        out_.movers.emplace_back(geometry, static_cast<std::uint32_t>(out_.moving.size()));
        for (std::uint32_t key = 0; key < out.keys; ++key) {
            const float time = keyTime(key, out.keys, open, close);
            for (std::uint32_t point = 0; point < held.count * 3U; ++point) {
                out_.moving.push_back(kernel::geometry::sampleAt(held.points, prototypes_.points.data(), prototypes_.times.data(), point, time));
            }
        }
        return;
    }
    const accel::Sweep sweep = accel::sweepOf(prototypes_, held);
    out.boxed.reserve(static_cast<std::size_t>(held.count) * out.keys);
    for (std::uint32_t key = 0; key < out.keys; ++key) {
        float begin = open;
        float end = close;
        if (out.keys > 1U) {
            begin = keyTime(key == 0U ? 0U : key - 1U, out.keys, open, close);
            end = keyTime(key + 1U == out.keys ? key : key + 1U, out.keys, open, close);
        }
        for (std::uint32_t primitive = 0; primitive < held.count; ++primitive) {
            out.boxed.push_back(boxOf(sweep(primitive, begin, end).swept()));
        }
    }
}

void CudaLayouts::keysInto(cuda::StructuresInput::Instance & out, const geometry::Instance & instance) {
    const float open = prototypes_.open;
    const float close = prototypes_.close;
    const auto count = static_cast<std::uint32_t>(instance.keys.size());
    std::vector<float> times;
    times.reserve(count);
    for (const kernel::geometry::Key & key : instance.keys) {
        times.push_back(key.time);
    }
    std::uint32_t keys = keysOver(times, open, close);
    if (keys < 2U) {
        matrixInto(out.matrix, kernel::geometry::transformAt(instance.keys.data(), count, open));
        return;
    }
    std::vector<kernel::geometry::Key> at;
    for (;;) {
        at.clear();
        float turn = 0.0F;
        for (std::uint32_t key = 0; key < keys; ++key) {
            at.push_back(kernel::geometry::keyAt(instance.keys.data(), count, keyTime(key, keys, open, close)));
            if (key > 0U) {
                // OptiX interpolates a quaternion's parts, so neighbours lie in one hemisphere
                // and it turns the shortest way, as moya does
                if (glm::dot(at[key - 1U].rotation, at[key].rotation) < 0.0F) {
                    at[key].rotation = -at[key].rotation;
                }
                turn = std::max(turn, turnOf(at[key - 1U].rotation, at[key].rotation));
            }
        }
        if (turn <= kTurn || keys >= kMostKeys) {
            break;
        }
        const auto split = static_cast<std::uint32_t>(std::ceil(turn / kTurn));  // checked: a turn is 0 to 180 degrees, so 1 to 9
        keys = std::min(kMostKeys, ((keys - 1U) * split) + 1U);
    }
    out.srt = static_cast<std::uint32_t>(out_.input.srts.size());
    out.srts = keys;
    for (const kernel::geometry::Key & key : at) {
        out_.input.srts.push_back(srtOf(key));
    }
}

std::uint32_t CudaLayouts::scene(std::uint32_t from, std::uint32_t room) {
    if (const auto found = scenes_.find(std::make_pair(from, room)); found != scenes_.end()) {
        return found->second;
    }
    cuda::StructuresInput::Scene placing;
    for (const std::uint32_t index : group(from).instances) {
        const geometry::Instance & instance = prototypes_.instances[index];
        if (left(instance)) {
            continue;
        }
        cuda::StructuresInput::Instance placed { .prototype = kNothing, .id = instance.id, .mask = instance.visibility };
        if (instance.kind == geometry::Prototype::Geometry) {
            placed.prototype = geometryOf(instance.prototype);
            placed.solid = !instance.materials.empty() && !geometry::slot::CutOuts::listed(prototypes_, instance) && !drawn_.contains(instance.prototype);
        } else if (room > 1U) {
            placed.prototype = scene(instance.prototype, room - 1U);
            placed.scene = true;
        }
        if (placed.prototype == kNothing) {
            continue;
        }
        if (instance.moves()) {
            keysInto(placed, instance);
        } else {
            matrixInto(placed.matrix, instance.transform);
        }
        placing.instances.push_back(placed);
    }
    std::uint32_t out = kNothing;
    if (!placing.instances.empty()) {
        const std::pair<std::uint32_t, std::uint32_t> key { group(from).id, room };
        placing.kept = keptScene(key, placing);
        out_.groups.push_back(key);
        out = static_cast<std::uint32_t>(out_.input.scenes.size());
        out_.input.scenes.push_back(std::move(placing));
    }
    scenes_.emplace(std::make_pair(from, room), out);
    return out;
}

bool CudaLayouts::same(const cuda::StructuresInput::Srt & one, const cuda::StructuresInput::Srt & other) {
    const auto equal = [](std::span<const float> left, std::span<const float> right) {
        return std::equal(left.begin(), left.end(), right.begin(), right.end());
    };
    return equal(one.scale, other.scale) && equal(one.shear, other.shear) && equal(one.rotation, other.rotation) &&
        equal(one.translation, other.translation);
}

bool CudaLayouts::alike(const cuda::StructuresInput::Instance & one, const cuda::StructuresInput::Instance & other) {
    return one.scene == other.scene && one.id == other.id && one.mask == other.mask && one.solid == other.solid && one.srts == other.srts &&
        std::equal(std::begin(one.matrix), std::end(one.matrix), std::begin(other.matrix));
}

std::uint32_t CudaLayouts::keptScene(std::pair<std::uint32_t, std::uint32_t> key, const cuda::StructuresInput::Scene & placing) const {
    const auto found = earlierScenes_.find(key);
    if (found == earlierScenes_.end()) {
        return cuda::kNew;
    }
    const cuda::StructuresInput & was = earlier_->input;
    const std::vector<cuda::StructuresInput::Instance> & before = was.scenes[found->second].instances;
    if (before.size() != placing.instances.size()) {
        return cuda::kNew;
    }
    for (std::size_t i = 0; i < before.size(); ++i) {
        const cuda::StructuresInput::Instance & now = placing.instances[i];
        const cuda::StructuresInput::Instance & then = before[i];
        const std::uint32_t kept = now.scene ? out_.input.scenes[now.prototype].kept : out_.input.geometries[now.prototype].kept;
        if (kept != then.prototype || !alike(now, then)) {
            return cuda::kNew;
        }
        for (std::uint32_t srt = 0; srt < now.srts; ++srt) {
            if (!same(out_.input.srts[now.srt + srt], was.srts[then.srt + srt])) {
                return cuda::kNew;
            }
        }
    }
    return found->second;
}

};  // namespace v3d::moya::device::gpu
