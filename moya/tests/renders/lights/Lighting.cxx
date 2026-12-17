/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/renders/lights/Lighting.h>

#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Tracing.h>
#include <OpenEXR/ImfEnvmap.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfRgba.h>
#include <OpenEXR/ImfRgbaFile.h>
#include <OpenEXR/ImfStandardAttributes.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing::lighting {

glm::mat4 flipped(const glm::mat4 & place) {
    return glm::rotate(place, glm::radians(180.0F), glm::vec3 { 1.0F, 0.0F, 0.0F });
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the samples, then the view
scene::Handle viewed(scene::Scene & scene, std::uint32_t samples, float distance, const glm::vec2 & centre, float half) {
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ kSide, kSide }));
    scene.set(options, "samples", scene::Value::integer(static_cast<std::int32_t>(samples)));
    scene.set(camera, "screen", scene::Value::floats({ centre.x - half, centre.x + half, centre.y - half, centre.y + half }));
    scene.set(camera, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -distance)));
    return options;
}

void plane(scene::Scene & scene) {
    const scene::Handle floor = scene.create("disk", "floor");
    scene.set(floor, "radius", scene::Value::number(100.0F));
    scene.declare(floor, scene::Declaration { .name = "Cs",
        .type = scene::Type::Colour,
        .count = scene::Declaration::kAny,
        .fallback = scene::Value::colours({}),
        .interpolation = scene::Interpolation::Constant });
    scene.set(floor, "Cs", scene::Value::colours({ glm::vec3 { 1.0F } }));
    // the disk faces +z in its own space, so it is turned to face the camera
    instanced(scene, "floor", floor, {}, flipped(glm::mat4(1.0F)));
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the radius, then the height
scene::Handle diskAbove(scene::Scene & scene, float radius, float height) {
    const scene::Handle disk = scene.create("diskLight", "key");
    scene.set(disk, "radius", scene::Value::number(radius));
    scene.set(disk, "transform", scene::Value::matrix(flipped(moved(0.0F, 0.0F, -height))));
    return disk;
}

film::Snapshot rendered(scene::Scene & scene) {
    scene.commit();
    scene.apply();
    device::CpuDevice device;
    return integrate::render(device, scene, {}, colour::Config()).value();
}

scene::Handle litPlane(scene::Scene & scene, const char * strategy, std::uint32_t samples, float half) {
    const scene::Handle options = viewed(scene, samples, 5.0F, glm::vec2 { 0.0F }, half);
    scene.set(options, "lightSampling", scene::Value::string(strategy));
    plane(scene);
    return options;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the radius, then the height
scene::Handle bulb(scene::Scene & scene, float radius, float height) {
    const scene::Handle sphere = scene.create("sphereLight", "bulb");
    scene.set(sphere, "radius", scene::Value::number(radius));
    scene.set(sphere, "normalize", scene::Value::integer(1));
    scene.set(sphere, "intensity", scene::Value::number(4.0F));
    scene.set(sphere, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -height)));
    return sphere;
}

void black(scene::Scene & scene, const scene::Handle & geometry) {
    scene.declare(geometry, scene::Declaration { .name = "Cs",
        .type = scene::Type::Colour,
        .count = scene::Declaration::kAny,
        .fallback = scene::Value::colours({}),
        .interpolation = scene::Interpolation::Constant });
    scene.set(geometry, "Cs", scene::Value::colours({ glm::vec3 { 0.0F } }));
}

scene::Handle square(scene::Scene & scene, const std::string & name, float half) {
    const glm::vec3 lowLeft { -half, -half, 0.0F };
    const glm::vec3 lowRight { half, -half, 0.0F };
    const glm::vec3 highRight { half, half, 0.0F };
    const glm::vec3 highLeft { -half, half, 0.0F };
    const glm::vec3 fanned { -0.6F * half, half, 0.0F };
    const scene::Handle out = mesh(scene, name, { lowLeft, lowRight, fanned, lowRight, highRight, fanned, lowLeft, fanned, highLeft });
    black(scene, out);
    return out;
}

scene::Handle glowing(scene::Scene & scene, const scene::Handle & geometry, const std::string & name) {
    const scene::Handle light = scene.create("meshLight", name);
    scene.set(light, "geometry", scene::Value::handle(geometry));
    return light;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the width, then the height
std::string imageFile(const std::string & name, std::uint32_t width, std::uint32_t height, const std::vector<glm::vec3> & texels, bool cube) {
    const std::string path = (boost::filesystem::temp_directory_path() / ("v3d_lights_" + name + ".exr")).string();
    Imf::Header header(static_cast<int>(width), static_cast<int>(height));
    if (cube) {
        Imf::addEnvmap(header, Imf::ENVMAP_CUBE);
    }
    Imf::RgbaOutputFile file(path.c_str(), header, Imf::WRITE_RGB);
    std::vector<Imf::Rgba> pixels;
    pixels.reserve(texels.size());
    for (const glm::vec3 & texel : texels) {
        pixels.emplace_back(texel.x, texel.y, texel.z, 1.0F);
    }
    file.setFrameBuffer(pixels.data(), 1, width);
    file.writePixels(static_cast<int>(height));
    return path;
}

scene::Handle sky(scene::Scene & scene, const std::string & path) {
    const scene::Handle dome = scene.create("domeLight", "sky");
    scene.set(dome, "texture", scene::Value::string(path));
    return dome;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the half width, then the radius
float sumInside(const film::Snapshot & snapshot, float half, const glm::vec2 & centre, float radius) {
    float sum = 0.0F;
    for (std::uint32_t y = 0; y < kSide; ++y) {
        for (std::uint32_t x = 0; x < kSide; ++x) {
            const float step = 2.0F * half / static_cast<float>(kSide);
            const glm::vec2 at { -half + ((static_cast<float>(x) + 0.5F) * step), half - ((static_cast<float>(y) + 0.5F) * step) };
            if (glm::distance(at, centre) < radius) {
                sum += film::luminance(snapshot, x, y).value;
            }
        }
    }
    return sum;
}

};  // namespace v3d::moya::tracing::lighting
