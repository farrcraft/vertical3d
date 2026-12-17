/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/osl/Attributes.h>
#include <moya/libmoya/kernel/osl/File.h>
#include <moya/libmoya/kernel/osl/Group.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/osl/Messages.h>
#include <moya/libmoya/kernel/osl/Point.h>
#include <moya/libmoya/kernel/osl/Scene.h>
#include <moya/libmoya/kernel/osl/Space.h>
#include <moya/libmoya/kernel/osl/Spaces.h>
#include <moya/libmoya/kernel/osl/State.h>
#include <moya/libmoya/kernel/osl/Texture.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/texture/Image.h>
#include <moya/libmoya/kernel/texture/Resident.h>
#include <moya/libmoya/kernel/texture/Texture.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace kernel = v3d::moya::kernel;
namespace osl = kernel::osl;

/** The type a message of one float is set with, as OSL encodes it. **/
constexpr std::uint64_t kFloatType = 11;

/** The type of a message of another kind. **/
constexpr std::uint64_t kOtherType = 12;

/**
 * Three images over one texture of 2 by 2 texels and one level. Its texels' reds are 1, 2, 3 and
 * 4, row after row from the top. The images are the texture alone, a UDIM grid of two columns
 * whose second tile is missing, and a UDIM grid of two columns with no tile found.
 **/
struct Held {
    std::vector<kernel::texture::Image> images { { .first = 0, .columns = 1, .rows = 1 }, { .first = 1, .columns = 2, .rows = 1 },
        { .first = 3, .columns = 2, .rows = 1 } };
    std::vector<std::uint32_t> tiles { 0U, 0U, kernel::texture::kNoTexture, kernel::texture::kNoTexture, kernel::texture::kNoTexture };
    std::vector<kernel::texture::Texture> textures { { .width = 2, .height = 2, .levels = 1 } };
    std::vector<glm::vec4> texels { { 1.0F, 0.0F, 0.0F, 1.0F }, { 2.0F, 0.0F, 0.0F, 1.0F }, { 3.0F, 0.0F, 0.0F, 1.0F }, { 4.0F, 0.0F, 0.0F, 1.0F } };
    std::vector<std::uint32_t> starts { 0U };

    kernel::texture::Resident view() {
        const auto count = [](const auto & values) { return static_cast<std::uint32_t>(values.size()); };
        return kernel::texture::Resident { .catalog = kernel::texture::Catalog { .images = { images.data(), count(images) },
                                               .tiles = { tiles.data(), count(tiles) },
                                               .textures = { textures.data(), count(textures) } },
            .texels = { texels.data(), count(texels) },
            .starts = { starts.data(), count(starts) } };
    }
};

/** A camera of 64 by 48 pixels at (1, 2, 3), looking down +z, with 90 degrees across. **/
kernel::camera::Camera camera() {
    kernel::camera::Camera out;
    out.toWorld = glm::mat4 { 1.0F };
    out.toWorld[3] = glm::vec4 { 1.0F, 2.0F, 3.0F, 1.0F };
    out.perspective = true;
    out.tanHalfFov = 1.0F;
    out.screen = glm::vec4 { -1.0F, 1.0F, -0.75F, 0.75F };
    out.resolution = glm::vec2 { 64.0F, 48.0F };
    out.near = 0.1F;
    out.far = 100.0F;
    out.open = 0.25F;
    out.close = 0.75F;
    return out;
}

/** The red a lookup of the closest texel reads at s and t, or -1 where it reads nothing. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the image, then the coordinate, s then t
float closest(const kernel::texture::Resident & texels, std::uint32_t image, float s, float t, osl::Wrap wrap = osl::Wrap::Periodic) {
    const osl::Lookup lookup { .s = s, .t = t, .swrap = wrap, .twrap = wrap, .closest = 1U };
    glm::vec4 out { -1.0F };
    std::uint32_t texture = 99U;
    return osl::textureAt(texels, image, lookup, out, texture) ? out.x : -1.0F;
}

/** A point transformed by a matrix, divided by its w. **/
glm::vec3 projected(const glm::mat4 & matrix, const glm::vec3 & point) {
    const glm::vec4 out = matrix * glm::vec4 { point, 1.0F };
    return glm::vec3 { out } / out.w;
}

// a point on the camera's axis is the middle of its raster, and of NDC, and each space's inverse
// undoes it
BOOST_AUTO_TEST_CASE(moya_oslstate_camera_spaces_test) {
    const kernel::camera::Camera seen = camera();
    const glm::vec3 ahead { 1.0F, 2.0F, 13.0F };
    const glm::vec3 raster = projected(osl::cameraSpace(seen, osl::CameraSpace::Raster, true), ahead);
    BOOST_TEST(raster.x == 32.0F, boost::test_tools::tolerance(1.0e-4F));
    BOOST_TEST(raster.y == 24.0F, boost::test_tools::tolerance(1.0e-4F));
    const glm::vec3 ndc = projected(osl::cameraSpace(seen, osl::CameraSpace::Ndc, true), ahead);
    BOOST_TEST(ndc.x == 0.5F, boost::test_tools::tolerance(1.0e-5F));
    BOOST_TEST(ndc.y == 0.5F, boost::test_tools::tolerance(1.0e-5F));
    const glm::vec3 local = projected(osl::cameraSpace(seen, osl::CameraSpace::Camera, true), ahead);
    BOOST_TEST(local.z == 10.0F, boost::test_tools::tolerance(1.0e-5F));
    for (const osl::CameraSpace space : { osl::CameraSpace::Camera, osl::CameraSpace::Screen, osl::CameraSpace::Ndc, osl::CameraSpace::Raster }) {
        const glm::vec3 back = projected(osl::cameraSpace(seen, space, false), projected(osl::cameraSpace(seen, space, true), ahead));
        BOOST_TEST(back.z == ahead.z, boost::test_tools::tolerance(1.0e-3F));
    }
}

// each attribute of the camera gives its values, of its kind
BOOST_AUTO_TEST_CASE(moya_oslstate_camera_attributes_test) {
    const kernel::camera::Camera seen = camera();
    const osl::CameraValue resolution = osl::cameraAttribute(seen, 1.0F, osl::CameraAttribute::Resolution);
    BOOST_TEST((resolution.kind == osl::Kind::Integer));
    BOOST_TEST(resolution.count == 2U);
    BOOST_TEST(resolution.integers[0] == 64);
    BOOST_TEST(resolution.integers[1] == 48);
    const osl::CameraValue fov = osl::cameraAttribute(seen, 1.0F, osl::CameraAttribute::Fov);
    BOOST_TEST(fov.floats[0] == 90.0F, boost::test_tools::tolerance(1.0e-5F));
    const osl::CameraValue projection = osl::cameraAttribute(seen, 1.0F, osl::CameraAttribute::Projection);
    BOOST_TEST((projection.kind == osl::Kind::Projection));
    BOOST_TEST(projection.perspective);
    const osl::CameraValue aspect = osl::cameraAttribute(seen, 2.0F, osl::CameraAttribute::PixelAspect);
    BOOST_TEST(aspect.floats[0] == 2.0F);
    const osl::CameraValue shutter = osl::cameraAttribute(seen, 1.0F, osl::CameraAttribute::Shutter);
    BOOST_TEST(shutter.count == 2U);
    BOOST_TEST(shutter.floats[0] == 0.25F);
    BOOST_TEST(shutter.floats[1] == 0.75F);
    const osl::CameraValue window = osl::cameraAttribute(seen, 1.0F, osl::CameraAttribute::ScreenWindow);
    BOOST_TEST(window.count == 4U);
    BOOST_TEST(window.floats[2] == -0.75F);
}

// a coordinate system is still, or moves between its keys, and a scene finds it by its name's hash
BOOST_AUTO_TEST_CASE(moya_oslstate_spaces_test) {
    std::vector<kernel::geometry::Key> keys(2);
    keys[0].time = 0.0F;
    keys[1].time = 1.0F;
    keys[1].translation = glm::vec3 { 4.0F, 0.0F, 0.0F };
    std::vector<osl::Space> spaces(2);
    spaces[0].name = 7U;
    spaces[0].still[3] = glm::vec4 { 0.0F, 5.0F, 0.0F, 1.0F };
    spaces[1].name = 9U;
    spaces[1].keys = 0U;
    spaces[1].keyCount = 2U;
    osl::Scene scene;
    scene.spaces = kernel::Array<osl::Space> { spaces.data(), 2U };
    scene.keys = kernel::Array<kernel::geometry::Key> { keys.data(), 2U };

    BOOST_TEST(scene.space(8U) == nullptr);
    const osl::Space * still = scene.space(7U);
    BOOST_TEST_REQUIRE(still != nullptr);
    BOOST_TEST(osl::spaceAt(*still, scene.keys.data, 0.5F, false)[3].y == 5.0F);
    BOOST_TEST(osl::spaceAt(*still, scene.keys.data, 0.5F, true)[3].y == -5.0F);
    const osl::Space * moving = scene.space(9U);
    BOOST_TEST_REQUIRE(moving != nullptr);
    BOOST_TEST(osl::spaceAt(*moving, scene.keys.data, 0.5F, false)[3].x == 2.0F, boost::test_tools::tolerance(1.0e-6F));
    BOOST_TEST(osl::spaceAt(*moving, scene.keys.data, 1.0F, true)[3].x == -4.0F, boost::test_tools::tolerance(1.0e-6F));
}

// a scene finds a primvar's number and an instance's name by their hashes
BOOST_AUTO_TEST_CASE(moya_oslstate_names_test) {
    std::vector<std::uint64_t> primvars { 11U, 12U, 13U };
    std::vector<std::uint64_t> instances { 0U, 21U };
    osl::Scene scene;
    scene.primvars = kernel::Array<std::uint64_t> { primvars.data(), 3U };
    scene.instances = kernel::Array<std::uint64_t> { instances.data(), 2U };
    std::uint32_t number = 99U;
    BOOST_TEST(scene.primvar(13U, number));
    BOOST_TEST(number == 2U);
    BOOST_TEST(!scene.primvar(14U, number));
    BOOST_TEST(scene.instanceName(1U) == 21U);
    BOOST_TEST(scene.instanceName(0U) == 0U);
    BOOST_TEST(scene.instanceName(5U) == 0U);
}

// a scene numbers a closure's label by its hash, one more than its place among the render's labels,
// and 0 for one they do not hold
BOOST_AUTO_TEST_CASE(moya_oslstate_labels_test) {
    std::vector<std::uint64_t> labels { 31U, 32U };
    osl::Scene scene;
    BOOST_TEST(scene.label(31U) == 0U);
    scene.labels = kernel::Array<std::uint64_t> { labels.data(), 2U };
    BOOST_TEST(scene.label(31U) == 1U);
    BOOST_TEST(scene.label(32U) == 2U);
    BOOST_TEST(scene.label(33U) == 0U);
}

// a scene finds a file's image by the hash of its name, and how many channels a texture holds
BOOST_AUTO_TEST_CASE(moya_oslstate_files_test) {
    std::vector<osl::File> files { { .name = 41U, .image = 3U }, { .name = 42U, .image = 0U } };
    std::vector<std::uint32_t> channels { 3U, 1U };
    osl::Scene scene;
    std::uint32_t image = 99U;
    BOOST_TEST(!scene.image(41U, image));
    BOOST_TEST(scene.channelsOf(0U) == 0U);
    scene.files = kernel::Array<osl::File> { files.data(), 2U };
    scene.channels = kernel::Array<std::uint32_t> { channels.data(), 2U };
    BOOST_TEST(scene.image(41U, image));
    BOOST_TEST(image == 3U);
    BOOST_TEST(scene.image(42U, image));
    BOOST_TEST(image == 0U);
    BOOST_TEST(!scene.image(43U, image));
    BOOST_TEST(scene.channelsOf(1U) == 1U);
    BOOST_TEST(scene.channelsOf(2U) == 0U);
}

// a shader's lookup reads the texel its coordinate names, with t running down the texture, wraps
// as it asks, and reads zero outside the texture where it wraps to black
BOOST_AUTO_TEST_CASE(moya_oslstate_texture_test) {
    Held held;
    const kernel::texture::Resident texels = held.view();
    BOOST_TEST(closest(texels, 0U, 0.25F, 0.25F) == 1.0F);
    BOOST_TEST(closest(texels, 0U, 0.75F, 0.25F) == 2.0F);
    BOOST_TEST(closest(texels, 0U, 0.25F, 0.75F) == 3.0F);
    BOOST_TEST(closest(texels, 0U, 1.75F, 0.75F) == 4.0F);
    BOOST_TEST(closest(texels, 0U, 1.75F, 0.75F, osl::Wrap::Black) == 0.0F);
    BOOST_TEST(closest(texels, 0U, 1.75F, 0.75F, osl::Wrap::Clamp) == 4.0F);
    BOOST_TEST(closest(texels, 0U, -0.25F, 0.25F, osl::Wrap::Mirror) == 1.0F);
    BOOST_TEST(closest(texels, 3U, 0.25F, 0.25F) == -1.0F);
    BOOST_TEST(closest(texels, 0U, std::numeric_limits<float>::quiet_NaN(), 0.25F) == -1.0F);

    // a filtered lookup with no footprint reads the first level, bilinearly
    const osl::Lookup middle { .s = 0.5F, .t = 0.5F };
    glm::vec4 out { -1.0F };
    std::uint32_t texture = 99U;
    BOOST_TEST(osl::textureAt(texels, 0U, middle, out, texture));
    BOOST_TEST(out.x == 2.5F);
    BOOST_TEST(texture == 0U);
}

// a UDIM image reads the tile its coordinate's whole parts name, at the coordinate's fractions,
// and nothing of a tile not found or outside its grid
BOOST_AUTO_TEST_CASE(moya_oslstate_texture_udim_test) {
    Held held;
    const kernel::texture::Resident texels = held.view();
    BOOST_TEST(closest(texels, 1U, 0.75F, 0.25F) == 2.0F);
    BOOST_TEST(closest(texels, 1U, 1.25F, 0.25F) == -1.0F);
    BOOST_TEST(closest(texels, 1U, 2.25F, 0.25F) == -1.0F);
    BOOST_TEST(closest(texels, 1U, 0.25F, 1.25F) == -1.0F);
    BOOST_TEST(closest(texels, 1U, -0.25F, 0.25F) == -1.0F);
    float s = 0.75F;
    float t = 0.25F;
    std::uint32_t texture = 99U;
    BOOST_TEST(osl::tileOf(texels.catalog, 1U, s, t, texture));
    BOOST_TEST(texture == 0U);
}

// gettextureinfo() reads an image's texture, or of a UDIM image asked of with no coordinate, none
// while any of its tiles is found
BOOST_AUTO_TEST_CASE(moya_oslstate_texture_info_test) {
    Held held;
    const kernel::texture::Catalog catalog = held.view().catalog;
    std::uint32_t texture = 99U;
    BOOST_TEST(osl::infoTexture(catalog, 0U, false, 0.0F, 0.0F, texture));
    BOOST_TEST(texture == 0U);
    BOOST_TEST(osl::infoTexture(catalog, 1U, false, 0.0F, 0.0F, texture));
    BOOST_TEST(texture == kernel::texture::kNoTexture);
    BOOST_TEST(!osl::infoTexture(catalog, 2U, false, 0.0F, 0.0F, texture));
    BOOST_TEST(osl::infoTexture(catalog, 1U, true, 0.5F, 0.5F, texture));
    BOOST_TEST(texture == 0U);
    BOOST_TEST(!osl::infoTexture(catalog, 1U, true, 1.5F, 0.5F, texture));
    BOOST_TEST(!osl::infoTexture(catalog, 3U, false, 0.0F, 0.0F, texture));
}

// a message is set once, and read back by a later layer as the type it was set with
BOOST_AUTO_TEST_CASE(moya_oslstate_messages_test) {
    osl::Messages messages;
    const float value = 0.5F;
    BOOST_TEST(messages.set(1U, kFloatType, 0, &value, sizeof(value)));
    const float other = 0.25F;
    BOOST_TEST(!messages.set(1U, kFloatType, 1, &other, sizeof(other)));

    float read = 0.0F;
    BOOST_TEST(messages.get(1U, kFloatType, 1, &read, sizeof(read)));
    BOOST_TEST(read == 0.5F);
    read = 0.0F;
    BOOST_TEST(!messages.get(1U, kOtherType, 1, &read, sizeof(read)));
    BOOST_TEST(read == 0.0F);

    // a message set by a later layer is not read by an earlier one
    BOOST_TEST(messages.set(2U, kFloatType, 3, &value, sizeof(value)));
    BOOST_TEST(!messages.get(2U, kFloatType, 2, &read, sizeof(read)));

    // a name asked for before it is set cannot be set after
    BOOST_TEST(!messages.get(3U, kFloatType, 0, &read, sizeof(read)));
    BOOST_TEST(!messages.set(3U, kFloatType, 1, &value, sizeof(value)));
    BOOST_TEST(!messages.get(3U, kFloatType, 2, &read, sizeof(read)));
}

// a message the store has no room for is neither set nor recorded, and each value is aligned
BOOST_AUTO_TEST_CASE(moya_oslstate_messages_full_test) {
    osl::Messages messages;
    const std::uint8_t byte = 1U;
    BOOST_TEST(messages.set(1U, kOtherType, 0, &byte, 1U));
    const double wide = 2.0;
    BOOST_TEST(messages.set(2U, kFloatType, 0, &wide, sizeof(wide)));
    BOOST_TEST(messages.find(2U)->offset == 8U);

    const std::vector<std::uint8_t> large(osl::kMessageBytes, 0U);
    BOOST_TEST(!messages.set(3U, kOtherType, 0, large.data(), osl::kMessageBytes));
    BOOST_TEST(messages.find(3U) == nullptr);

    for (std::uint64_t name = 4U; name < 4U + osl::kMessages - 2U; ++name) {
        BOOST_TEST(messages.set(name, kOtherType, 0, &byte, 1U));
    }
    BOOST_TEST(messages.count == osl::kMessages);
    BOOST_TEST(!messages.set(100U, kOtherType, 0, &byte, 1U));
    std::uint8_t read = 0U;
    BOOST_TEST(!messages.get(101U, kOtherType, 0, &read, 1U));
    BOOST_TEST(messages.find(101U) == nullptr);
}

// a point's closures are allocated aligned from its memory, and none past it
BOOST_AUTO_TEST_CASE(moya_oslstate_allocate_test) {
    alignas(16) std::uint8_t memory[64] {};
    osl::State state;
    BOOST_TEST(state.allocate(4U, 4U) == nullptr);
    state.closures = memory;
    state.capacity = sizeof(memory);
    BOOST_TEST(state.allocate(3U, 1U) == static_cast<void *>(memory));
    BOOST_TEST(state.allocate(8U, 16U) == static_cast<void *>(memory + 16));
    BOOST_TEST(state.used == 24U);
    BOOST_TEST(state.allocate(40U, 8U) == static_cast<void *>(memory + 24));
    BOOST_TEST(state.allocate(1U, 1U) == nullptr);
    BOOST_TEST(state.used == 64U);
}

// an input of floats is given as its own bits, and one of integers as the whole number nearest it,
// held within an int's range, and 0 for a value that is not finite
BOOST_AUTO_TEST_CASE(moya_oslstate_user_values_test) {
    const float value = 2.5F;
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    BOOST_TEST(osl::userValue(value, false) == bits);
    const auto whole = [](float from) {
        const std::uint32_t given = osl::userValue(from, true);
        std::int32_t out = 0;
        std::memcpy(&out, &given, sizeof(out));
        return out;
    };
    BOOST_TEST(whole(2.5F) == 3);
    BOOST_TEST(whole(-2.5F) == -3);
    BOOST_TEST(whole(1.4F) == 1);
    BOOST_TEST(whole(std::numeric_limits<float>::quiet_NaN()) == 0);
    BOOST_TEST(whole(std::numeric_limits<float>::infinity()) == 0);
    BOOST_TEST(whole(1.0e20F) == 2147483520);
    BOOST_TEST(whole(-1.0e20F) == -2147483520);
}

// an output of floats is read as its bits, and one of integers as the integer's value
BOOST_AUTO_TEST_CASE(moya_oslstate_output_values_test) {
    BOOST_TEST(osl::outputValue(osl::userValue(0.75F, false), false) == 0.75F);
    BOOST_TEST(osl::outputValue(osl::userValue(-7.0F, true), true) == -7.0F);
    BOOST_TEST(osl::outputValue(osl::userValue(-7.0F, true), false) != -7.0F);
}

// a group runs only from as many inputs as it takes, into room for its outputs and its flattened
// closures. Its group data fits on its callable's stack, and the callable is its own
BOOST_AUTO_TEST_CASE(moya_oslstate_runnable_test) {
    std::vector<osl::Group> held(2U);
    held[0] = osl::Group { .callable = osl::kFirstGroupCallable, .groupdata = osl::kGroupDataBytes, .inputs = 0U, .inputCount = 2U, .outputs = 0U, .outputCount = 2U };
    held[1] = osl::Group { .callable = osl::kFirstGroupCallable + 1U, .groupdata = 16U, .inputs = 2U, .inputCount = 0U, .outputs = 2U, .outputCount = 0U, .closures = 1U };
    std::vector<std::uint32_t> integers { 0U, 1U };
    std::vector<osl::Groups::Output> outputs { osl::Groups::Output { .floats = 3U }, osl::Groups::Output { .floats = 1U, .integer = 1U } };
    osl::Groups groups;
    groups.groups = kernel::Array<osl::Group> { held.data(), 2U };
    groups.integerInputs = kernel::Array<std::uint32_t> { integers.data(), 2U };
    groups.outputs = kernel::Array<osl::Groups::Output> { outputs.data(), 2U };
    BOOST_TEST(groups.floats(held[0]) == 4U);
    BOOST_TEST(groups.floats(held[1]) == kernel::bsdf::kFlattenedFloats);
    BOOST_TEST(groups.runnable(0U, 2U, 4U) == &groups.groups[0]);
    BOOST_TEST(groups.runnable(0U, 1U, 4U) == nullptr);
    BOOST_TEST(groups.runnable(0U, 2U, 3U) == nullptr);
    BOOST_TEST(groups.runnable(1U, 0U, kernel::bsdf::kFlattenedFloats) == &groups.groups[1]);
    BOOST_TEST(groups.runnable(1U, 0U, kernel::bsdf::kFlattenedFloats - 1U) == nullptr);
    BOOST_TEST(groups.runnable(2U, 0U, 4U) == nullptr);
    held[1].callable = osl::kFlattenCallable;
    BOOST_TEST(groups.runnable(1U, 0U, kernel::bsdf::kFlattenedFloats) == nullptr);
    held[0].groupdata = osl::kGroupDataBytes + 1U;
    BOOST_TEST(groups.runnable(0U, 2U, 4U) == nullptr);
}

// the point OSL reads of a shading point on no geometry holds its ray's kinds as ray types, its
// side and its instance, and no geometry
BOOST_AUTO_TEST_CASE(moya_oslstate_point_test) {
    const kernel::surface::Surfaces surfaces;
    kernel::surface::ShadingPoint point;
    point.position = glm::vec3 { 1.0F, 2.0F, 3.0F };
    point.ray = kernel::geometry::kShadowRay;
    point.front = false;
    point.instance = 4U;
    const osl::Point shadow = osl::pointOf(surfaces, point);
    BOOST_TEST(shadow.rayType == osl::kShadowRay);
    BOOST_TEST(shadow.backfacing == 1U);
    BOOST_TEST(shadow.instance == 4U);
    BOOST_TEST(shadow.geometry == osl::kNone);
    BOOST_TEST(shadow.position[2] == 3.0F);
    point.ray = kernel::geometry::kIndirectRay;
    point.front = true;
    point.instance = kernel::geometry::kNoPrimitive;
    const osl::Point indirect = osl::pointOf(surfaces, point);
    BOOST_TEST(indirect.rayType == 0U);
    BOOST_TEST(indirect.backfacing == 0U);
    BOOST_TEST(indirect.instance == osl::kNone);
    BOOST_TEST(osl::pointOf(surfaces, point, osl::kGlossyRay).rayType == osl::kGlossyRay);
}

};  // namespace
