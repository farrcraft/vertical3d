/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Codec.h"

#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/Buffer.h>

#include <algorithm>
#include <string_view>
#include <type_traits>
#include <vector>

#include "CameraCodec.h"
#include "CurveCodec.h"
#include "FigureCodec.h"
#include "FlatJointCodec.h"
#include "GroupCodec.h"
#include "JointCodec.h"
#include "LatticeCodec.h"
#include "LightCodec.h"
#include "MeshCodec.h"

namespace v3d::editor::store::codec {

namespace {

using Number = std::underlying_type_t<scene::item::Item::Kind>;

/**
 * @return the codec of the kind numbered `number`, or null for a number past the last kind. The
 *         kinds are numbered from zero without a gap, so a walk up from zero meets every one
 **/
const Codec* codecNumbered(Number number) {
    static const MeshCodec mesh;
    static const CameraCodec camera;
    static const LightCodec light;
    static const GroupCodec group;
    static const CurveCodec curve;
    static const JointCodec joint;
    static const FlatJointCodec flat;
    static const FigureCodec figure;
    static const LatticeCodec lattice;
    switch (static_cast<scene::item::Item::Kind>(number)) {
        case scene::item::Item::Kind::Mesh:
            return &mesh;
        case scene::item::Item::Kind::Camera:
            return &camera;
        case scene::item::Item::Kind::Light:
            return &light;
        case scene::item::Item::Kind::Group:
            return &group;
        case scene::item::Item::Kind::Curve:
            return &curve;
        case scene::item::Item::Kind::Joint:
            return &joint;
        case scene::item::Item::Kind::Joint2D:
            return &flat;
        case scene::item::Item::Kind::Figure:
            return &figure;
        case scene::item::Item::Kind::Lattice:
            return &lattice;
    }
    return nullptr;
}

};  // namespace

/**
 **/
bool Codec::buffered() const noexcept {
    return false;
}

/**
 **/
std::vector<Buffer> Codec::buffers(const scene::item::Item& /*item*/) const {
    return {};
}

/**
 **/
const Codec& codecOf(scene::item::Item::Kind kind) {
    return *codecNumbered(static_cast<Number>(kind));
}

/**
 **/
const std::vector<const Codec*>& codecs() {
    static const std::vector<const Codec*> all = [] {
        std::vector<const Codec*> found;
        for (Number number = 0; const Codec* codec = codecNumbered(number); ++number) {
            found.push_back(codec);
        }
        return found;
    }();
    return all;
}

/**
 **/
const Codec* codecNamed(std::string_view name) {
    const std::vector<const Codec*>& all = codecs();
    const auto found = std::ranges::find_if(all, [name](const Codec* codec) { return codec->name() == name; });
    return found == all.end() ? nullptr : *found;
}

};  // namespace v3d::editor::store::codec
