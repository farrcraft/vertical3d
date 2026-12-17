/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/scene/Placement.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Curves.h>
#include <moya/libmoya/scene/build/Lens.h>
#include <moya/libmoya/scene/build/Light.h>
#include <moya/libmoya/scene/build/Mesh.h>
#include <moya/libmoya/scene/build/Output.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <moya/libmoya/scene/build/Picture.h>

#include <array>
#include <optional>
#include <string>

#include <boost/test/unit_test.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace scene = v3d::moya::scene;
namespace build = v3d::moya::scene::build;

/** The value a builder gives a parameter, or none when it leaves the parameter out. **/
std::optional<scene::Value> given(const build::Parameters & parameters, const std::string & name) {
    for (const auto & [parameter, value] : parameters) {
        if (parameter == name) {
            return value;
        }
    }
    return std::nullopt;
}

BOOST_AUTO_TEST_CASE(moya_scene_builders_a_point_light_is_a_sphere_of_no_radius_test) {
    const build::Light point { .type = build::Light::Type::Point,
        .from = glm::vec3(1.0F, 2.0F, 3.0F),
        .to = glm::vec3(5.0F, 0.0F, 0.0F),
        .colour = glm::vec3(0.5F),
        .intensity = 2.0F };
    const build::Parameters parameters = point.parameters();
    BOOST_TEST(point.kind() == "sphereLight");
    BOOST_TEST((given(parameters, "radius") == scene::Value::number(0.0F)));
    BOOST_TEST((given(parameters, "normalize") == scene::Value::integer(1)));
    BOOST_TEST((given(parameters, "intensity") == scene::Value::number(8.0F)));
    BOOST_TEST((given(parameters, "colour") == scene::Value::colour(glm::vec3(0.5F))));
    BOOST_TEST(!given(parameters, "coneAngle"));
    // a point light has no direction, so it looks down z wherever it is told to shine
    BOOST_TEST((point.placement() == scene::aimed(glm::vec3(1.0F, 2.0F, 3.0F), glm::vec3(1.0F, 2.0F, 4.0F))));
}

BOOST_AUTO_TEST_CASE(moya_scene_builders_a_spot_light_takes_its_cone_in_degrees_test) {
    const build::Light spot { .type = build::Light::Type::Spot,
        .from = glm::vec3(0.0F),
        .to = glm::vec3(1.0F, 0.0F, 0.0F),
        .intensity = 1.0F,
        .cone = 1.0F,
        .delta = 0.25F };
    const build::Parameters parameters = spot.parameters();
    BOOST_TEST(spot.kind() == "sphereLight");
    BOOST_TEST((given(parameters, "intensity") == scene::Value::number(4.0F)));
    BOOST_TEST((given(parameters, "coneAngle") == scene::Value::number(glm::degrees(1.0F))));
    BOOST_TEST((given(parameters, "coneSoftness") == scene::Value::number(0.25F)));
    BOOST_TEST((spot.placement() == scene::aimed(glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F))));

    // a delta wider than the cone softens all of it, and a cone of nothing none of it
    const build::Light wide { .type = build::Light::Type::Spot, .cone = 0.5F, .delta = 2.0F };
    BOOST_TEST((given(wide.parameters(), "coneSoftness") == scene::Value::number(1.0F)));
    const build::Light shut { .type = build::Light::Type::Spot, .cone = 0.0F, .delta = 2.0F };
    BOOST_TEST((given(shut.parameters(), "coneSoftness") == scene::Value::number(0.0F)));
}

BOOST_AUTO_TEST_CASE(moya_scene_builders_a_distant_light_keeps_its_intensity_test) {
    const build::Light distant { .type = build::Light::Type::Distant, .from = glm::vec3(0.0F, 1.0F, 0.0F), .to = glm::vec3(0.0F), .intensity = 3.0F };
    const build::Parameters parameters = distant.parameters();
    BOOST_TEST(distant.kind() == "distantLight");
    BOOST_TEST((given(parameters, "intensity") == scene::Value::number(3.0F)));
    BOOST_TEST((given(parameters, "angle") == scene::Value::number(0.0F)));
    BOOST_TEST(!given(parameters, "radius"));
    BOOST_TEST((distant.placement() == scene::aimed(glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(0.0F))));
}

BOOST_AUTO_TEST_CASE(moya_scene_builders_an_orthographic_lens_has_no_field_of_view_test) {
    BOOST_TEST(build::Lens {}.parameters().empty());

    const build::Parameters perspective = build::Lens { .projection = build::Lens::Projection::Perspective,
        .fov = 40.0F,
        .screen = std::array<float, 4> { -1.5F, 1.5F, -1.0F, 1.0F },
        .clipping = glm::vec2(0.1F, 100.0F),
        .focus = build::Lens::Focus { .fstop = 2.8F, .focalLength = 0.05F, .focalDistance = 4.0F },
        .shutter = glm::vec2(0.0F, 0.5F) }.parameters();
    BOOST_TEST((given(perspective, "projection") == scene::Value::string("perspective")));
    BOOST_TEST((given(perspective, "fov") == scene::Value::number(40.0F)));
    BOOST_TEST((given(perspective, "screen") == scene::Value::floats({ -1.5F, 1.5F, -1.0F, 1.0F })));
    BOOST_TEST((given(perspective, "near") == scene::Value::number(0.1F)));
    BOOST_TEST((given(perspective, "far") == scene::Value::number(100.0F)));
    BOOST_TEST((given(perspective, "fstop") == scene::Value::number(2.8F)));
    BOOST_TEST((given(perspective, "focalLength") == scene::Value::number(0.05F)));
    BOOST_TEST((given(perspective, "focalDistance") == scene::Value::number(4.0F)));
    BOOST_TEST((given(perspective, "shutter") == scene::Value::floats({ 0.0F, 0.5F })));

    const build::Parameters orthographic = build::Lens { .projection = build::Lens::Projection::Orthographic, .fov = 40.0F }.parameters();
    BOOST_TEST((given(orthographic, "projection") == scene::Value::string("orthographic")));
    BOOST_TEST(!given(orthographic, "fov"));
}

BOOST_AUTO_TEST_CASE(moya_scene_builders_a_pixel_takes_its_samples_along_each_axis_multiplied_test) {
    BOOST_TEST(build::Picture {}.parameters().empty());

    const build::Parameters picture =
        build::Picture { .resolution = glm::ivec2(640, 480), .pixelAspect = 1.0F, .samples = glm::uvec2(3, 2), .denoise = false }.parameters();
    BOOST_TEST((given(picture, "resolution") == scene::Value::integers({ 640, 480 })));
    BOOST_TEST((given(picture, "pixelAspect") == scene::Value::number(1.0F)));
    BOOST_TEST((given(picture, "samples") == scene::Value::integer(6)));
    BOOST_TEST((given(picture, "denoise") == scene::Value::integer(0)));
    BOOST_TEST((given(build::Picture { .denoise = true }.parameters(), "denoise") == scene::Value::integer(1)));
}

BOOST_AUTO_TEST_CASE(moya_scene_builders_an_output_takes_its_format_from_its_file_test) {
    const auto format = [](const std::string & file, build::Output::Written written) {
        const build::Parameters output = build::Output { .file = file, .written = written }.parameters();
        BOOST_TEST((given(output, "file") == scene::Value::string(file)));
        return given(output, "format");
    };
    BOOST_TEST((format("beauty.png", build::Output::Written::File) == scene::Value::string("png")));
    BOOST_TEST((format("beauty.exr", build::Output::Written::File) == scene::Value::string("exr")));
    BOOST_TEST((format("beauty", build::Output::Written::File) == scene::Value::string("exr")));
    BOOST_TEST((format("beauty.png", build::Output::Written::Deep) == scene::Value::string("deepexr")));
    BOOST_TEST((format("beauty.png", build::Output::Written::Framebuffer) == scene::Value::string("framebuffer")));
}

BOOST_AUTO_TEST_CASE(moya_scene_builders_a_mesh_and_curves_take_their_points_test) {
    const scene::Value points = scene::Value::points({ glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) });
    const build::Parameters mesh = build::Mesh { .points = points, .vertices = { 3 }, .indices = { 0, 1, 2 } }.parameters();
    BOOST_TEST((given(mesh, "P") == points));
    BOOST_TEST((given(mesh, "vertices") == scene::Value::integers({ 3 })));
    BOOST_TEST((given(mesh, "indices") == scene::Value::integers({ 0, 1, 2 })));
    BOOST_TEST(std::string(build::Mesh {}.kind()) == "mesh");
    BOOST_TEST(!given(mesh, "scheme"));

    const build::Parameters linear = build::Curves { .points = points, .vertices = { 3 } }.parameters();
    BOOST_TEST((given(linear, "P") == points));
    BOOST_TEST((given(linear, "type") == scene::Value::string("linear")));
    BOOST_TEST((given(linear, "wrap") == scene::Value::string("nonperiodic")));
    BOOST_TEST((given(linear, "basis") == scene::Value::string("bezier")));
    BOOST_TEST(!given(linear, "width"));
    BOOST_TEST(!given(linear, "constantWidth"));
    BOOST_TEST((given(linear, "profile") == scene::Value::string("flat")));

    const build::Parameters cubic = build::Curves { .points = points,
        .vertices = { 3 },
        .cubic = true,
        .periodic = true,
        .basis = "catmull-rom",
        .widths = { 0.1F, 0.2F },
        .constantWidth = 0.5F,
        .round = true }.parameters();
    BOOST_TEST((given(cubic, "profile") == scene::Value::string("round")));
    BOOST_TEST((given(cubic, "type") == scene::Value::string("cubic")));
    BOOST_TEST((given(cubic, "wrap") == scene::Value::string("periodic")));
    BOOST_TEST((given(cubic, "basis") == scene::Value::string("catmull-rom")));
    BOOST_TEST((given(cubic, "width") == scene::Value::floats({ 0.1F, 0.2F })));
    BOOST_TEST((given(cubic, "constantWidth") == scene::Value::number(0.5F)));
}

BOOST_AUTO_TEST_CASE(moya_scene_builders_a_subdivided_mesh_holds_its_scheme_and_tags_test) {
    const scene::Value points = scene::Value::points({ glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) });
    const build::Mesh mesh { .points = points,
        .vertices = { 3 },
        .indices = { 0, 1, 2 },
        .subdivision = build::Mesh::Subdivision { .scheme = "loop",
            .creases = { 0, 1 },
            .creaseLengths = { 2 },
            .creaseSharpness = { 2.0F },
            .corners = { 2 },
            .cornerSharpness = { 3.0F },
            .holes = { 0 },
            .boundary = "edges" } };
    BOOST_TEST(std::string(mesh.kind()) == "subdivision");
    const build::Parameters made = mesh.parameters();
    BOOST_TEST((given(made, "P") == points));
    BOOST_TEST((given(made, "scheme") == scene::Value::string("loop")));
    BOOST_TEST((given(made, "creases") == scene::Value::integers({ 0, 1 })));
    BOOST_TEST((given(made, "creaseLengths") == scene::Value::integers({ 2 })));
    BOOST_TEST((given(made, "creaseSharpness") == scene::Value::floats({ 2.0F })));
    BOOST_TEST((given(made, "corners") == scene::Value::integers({ 2 })));
    BOOST_TEST((given(made, "cornerSharpness") == scene::Value::floats({ 3.0F })));
    BOOST_TEST((given(made, "holes") == scene::Value::integers({ 0 })));
    BOOST_TEST((given(made, "boundary") == scene::Value::string("edges")));
}

};  // namespace
