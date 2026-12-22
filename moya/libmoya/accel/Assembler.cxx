/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/accel/Assembler.h>

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/accel/internal/Assemble.h>
#include <moya/libmoya/accel/internal/Hierarchies.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/scene/Change.h>
#include <moya/libmoya/scene/Kind.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::accel {

namespace {

/**
 * Whether an edit changes only which materials an instance lists, or only which slot each face of
 * a mesh is in. Either is read by shading and moves nothing, so no hierarchy holds it.
 **/
bool onlyMaterials(const scene::Scene & scene, const scene::Change & change) {
    if (change.what != scene::Change::What::Modified || change.parameters.empty()) {
        return false;
    }
    const std::string & kind = scene.schema().kind(change.handle.kind).name;
    const std::string_view held = kind == "instance" ? "material" : "slot";
    if (kind != "instance" && kind != "mesh" && kind != "subdivision") {
        return false;
    }
    return std::ranges::all_of(change.parameters, [&](const std::string & parameter) { return parameter == held; });
}

};  // namespace

Assembler::Assembler(device::CpuDevice & device, const v3d::colour::Config & config, const boost::shared_ptr<log::Logger> & logger) :
    device_(device), config_(config), logger_(logger), parts_(std::make_unique<internal::Hierarchies>()) {
}

Assembler::~Assembler() = default;

void Assembler::update(const scene::Scene & scene) {
    // the scene's index of every object that changed, whose cut geometry is made again
    std::set<std::uint32_t> changed;
    if (built_) {
        for (const scene::Change & change : scene.changes(version_)) {
            if (onlyMaterials(scene, change)) {
                continue;
            }
            changed.insert(change.handle.index);
            cache_.forget(change.handle.index);
        }
    }
    prototypes_ = geometry::gather(device_, config_, scene, logger_, cache_);
    internal::Hierarchies next;
    internal::Rebuilt rebuilt;
    Assembly out = internal::assembleKeeping(device_, prototypes_, *parts_, changed, cache_.made(), next, rebuilt);
    builtGeometries_ = std::move(rebuilt.geometries);
    builtGroups_ = std::move(rebuilt.groups);

    // what no prototype placed this time is dropped
    *parts_ = std::move(next);
    assembly_ = std::move(out);
    version_ = scene.version();
    built_ = true;
}

};  // namespace v3d::moya::accel
