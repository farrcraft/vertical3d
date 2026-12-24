/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Staged.h>
#include <moya/tests/support/Tracing.h>

#include <string>

#include <glm/vec3.hpp>

#include "SessionEdits.h"

namespace v3d::moya::tracing::cases::edits {
namespace {

/** A glass ball of a radius at a place, of a material. **/
scene::Handle ball(Staged & staged, const std::string & name, float radius, const glm::vec3 & centre, const scene::Handle & material) {
    const scene::Handle sphere = staged.made.create("sphere", name);
    staged.made.set(sphere, "radius", scene::Value::number(radius));
    staged.made.set(sphere, "zmin", scene::Value::number(-radius));
    staged.made.set(sphere, "zmax", scene::Value::number(radius));
    const scene::Handle out = instanced(staged.made, name, sphere, {}, moved(centre.x, centre.y, centre.z));
    staged.made.set(out, "material", scene::Value::handle(material));
    return out;
}

};  // namespace

scene::Handle found(const Staged & staged, const std::string & kind, const std::string & name) {
    return *staged.made.find(kind, name);
}

void cameraMoved(Staged & staged) {
    const scene::Handle camera = staged.made.value(staged.options, "camera").handleArray().front();
    staged.made.set(camera, "transform", scene::Value::matrix(moved(0.25F, 0.0F, -5.0F)));
}

void instanceMoved(Staged & staged) {
    staged.made.set(found(staged, "instance", "left"), "transform", scene::Value::matrix(moved(-0.25F, 0.25F, 0.0F)));
}

void geometryChanged(Staged & staged) {
    staged.made.set(found(staged, "mesh", "right"), "P",
        scene::Value::points({ { 0.0F, -1.0F, 0.0F }, { 0.5F, -1.0F, 0.0F }, { 0.5F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F } }));
}

void materialChanged(Staged & staged) {
    staged.made.set(found(staged, "shader", "red"), "base_color", scene::Value::colour(glm::vec3 { 0.1F, 0.8F, 0.1F }));
}

void facesPainted(Staged & staged) {
    staged.made.set(found(staged, "instance", "left"), "material", scene::Value::handles({ found(staged, "material", "red"), found(staged, "material", "blue") }));
    staged.made.set(found(staged, "mesh", "left"), "slot", scene::Value::integers({ 0, 1 }));
}

void faceMoved(Staged & staged) {
    staged.made.set(found(staged, "mesh", "left"), "slot", scene::Value::integers({ 1, 0 }));
}

void slotPainted(Staged & staged) {
    staged.made.set(found(staged, "instance", "left"), "material", scene::Value::handles({ found(staged, "material", "blue"), found(staged, "material", "red") }));
}

void lightChanged(Staged & staged) {
    staged.made.set(found(staged, "sphereLight", "bulb"), "intensity", scene::Value::number(4.0F));
}

void optionChanged(Staged & staged) {
    staged.made.set(staged.options, "frame", scene::Value::integer(2));
}

void outputAdded(Staged & staged) {
    const scene::Handle albedo = staged.made.create("channel", "albedo");
    staged.made.set(albedo, "sourceType", scene::Value::string("raw"));
    staged.made.set(albedo, "sourceName", scene::Value::string("albedo"));
    staged.made.set(albedo, "components", scene::Value::integer(3));
    const scene::Handle out = staged.made.create("output", "picture");
    staged.made.set(out, "file", scene::Value::string("picture.exr"));
    staged.made.set(out, "channels", scene::Value::handles({ albedo }));
}

void objectCreated(Staged & staged) {
    staged.quad("front", { { -1.0F, 0.0F, -0.5F }, { 1.0F, 0.0F, -0.5F }, { 1.0F, 1.0F, -0.5F }, { -1.0F, 1.0F, -0.5F } }, found(staged, "material", "blue"));
}

void objectRemoved(Staged & staged) {
    staged.made.remove(found(staged, "instance", "right"));
}

void resolutionChanged(Staged & staged) {
    staged.made.set(staged.options, "resolution", scene::Value::integers({ Staged::kSide / 2, Staged::kSide / 2 }));
}

void adaptive(Staged & staged) {
    staged.made.set(staged.options, "noiseThreshold", scene::Value::number(0.1F));
    staged.made.set(staged.options, "minSamples", scene::Value::integer(4));
}

void caustic(Staged & staged) {
    const scene::Handle glass = staged.material("glass", { { "transmission_weight", scene::Value::number(1.0F) }, { "specular_ior", scene::Value::number(1.5F) },
        { "specular_roughness", scene::Value::number(0.0F) } });
    staged.made.set(ball(staged, "ball", 0.3F, { 0.25F, 0.25F, -1.0F }, glass), "caster", scene::Value::integer(1));
    const scene::Handle prism = staged.material("prism",
        { { "transmission_weight", scene::Value::number(1.0F) }, { "specular_ior", scene::Value::number(1.5F) },
            { "transmission_dispersion_scale", scene::Value::number(1.0F) }, { "transmission_dispersion_abbe_number", scene::Value::number(20.0F) } });
    ball(staged, "prism", 0.2F, { -0.5F, -0.5F, -1.0F }, prism);
    staged.made.set(staged.options, "guiding", scene::Value::integer(1));
    staged.made.set(staged.options, "mnee", scene::Value::integer(1));
    staged.made.set(staged.options, "maxDepth", scene::Value::integer(6));
    staged.made.set(staged.options, "rouletteDepth", scene::Value::integer(7));
}

void unguided(Staged & staged) {
    staged.made.set(staged.options, "guiding", scene::Value::integer(0));
}

void guidingLimited(Staged & staged) {
    staged.made.set(staged.options, "guidingLimit", scene::Value::integer(4));
}

void unwalked(Staged & staged) {
    staged.made.set(staged.options, "mnee", scene::Value::integer(0));
}

void walksShortened(Staged & staged) {
    staged.made.set(staged.options, "mneeIterations", scene::Value::integer(2));
}

void casterUnmarked(Staged & staged) {
    staged.made.set(found(staged, "instance", "ball"), "caster", scene::Value::integer(0));
}

void undispersed(Staged & staged) {
    staged.made.set(found(staged, "shader", "prism"), "transmission_dispersion_scale", scene::Value::number(0.0F));
}

};  // namespace v3d::moya::tracing::cases::edits
