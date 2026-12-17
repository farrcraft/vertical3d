/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Tracing.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace geometry = v3d::moya::geometry;
namespace material = v3d::moya::material;
namespace scene = v3d::moya::scene;

/** A node of language osl that names a shader. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node's name, then its shader's
scene::Handle oslNode(scene::Scene & scene, const std::string & name, const std::string & shader) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(shader));
    scene.set(out, "language", scene::Value::string("osl"));
    return out;
}

/** A shader search path of one directory of the system's temporary one, made empty. **/
boost::filesystem::path emptySearchPath(scene::Scene & scene, const std::string & name) {
    const boost::filesystem::path out = boost::filesystem::temp_directory_path() / name;
    boost::system::error_code ignored;
    boost::filesystem::remove_all(out, ignored);
    boost::filesystem::create_directories(out);
    const scene::Handle options = scene.create("options", "options");
    scene.set(options, "shaderSearchPath", scene::Value::string(out.string()));
    return out;
}

/** How many of the reports hold a text. **/
std::size_t mentioning(const std::vector<std::string> & reports, const std::string & text) {
    return static_cast<std::size_t>(std::ranges::count_if(reports, [&](const std::string & report) {
        return report.find(text) != std::string::npos;
    }));
}

// an OSL node whose shader is not on the search path, by name or by path, is reported once and
// left out, and the input it feeds keeps its own value
BOOST_AUTO_TEST_CASE(moya_material_osl_a_shader_not_found_is_reported_once_test) {
    for (const char * shader : { "absent", "absent.oso" }) {
        scene::Scene scene(scene::kinds());
        const boost::filesystem::path directory = emptySearchPath(scene, "v3d_osl_absent");
        const scene::Handle pattern = oslNode(scene, "pattern", shader);
        const scene::Handle surface = scene.create("shader", "plastic");
        scene.set(surface, "shader", scene::Value::string("ND_open_pbr_surface_surfaceshader"));
        scene.declare(surface, scene::Declaration { .name = "base_color", .type = scene::Type::Colour, .fallback = scene::Value::colour(glm::vec3 { 1.0F }) });
        scene.set(surface, "base_color", scene::Value::colour(glm::vec3 { 0.25F }));
        for (const char * input : { "base_color", "specular_color" }) {
            const scene::Handle connection = scene.create("connection", input);
            scene.set(connection, "from", scene::Value::handle(pattern));
            scene.set(connection, "to", scene::Value::handle(surface));
            scene.set(connection, "input", scene::Value::string(input));
        }
        const scene::Handle held = scene.create("material", "fed");
        scene.set(held, "surface", scene::Value::handle(surface));
        scene.commit();
        scene.apply();

        std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
        const material::Compiled compiled = material::compile(material::Library::installed().value(), scene, held, primvars);
        BOOST_TEST((compiled.material.surface.baseColour == glm::vec3 { 0.25F }));
        BOOST_TEST(compiled.reports.size() == 1U, shader);
        BOOST_TEST(mentioning(compiled.reports, std::string("shader pattern names the OSL shader ") + shader + ", which is not found on the shader search path") == 1U,
            shader);
        boost::system::error_code ignored;
        boost::filesystem::remove_all(directory, ignored);
    }
}

// a material whose surface or displacement is an OSL node says why through the gather's reports,
// and its surface keeps the fallback colour of a surface that is not compiled
BOOST_AUTO_TEST_CASE(moya_material_osl_a_terminal_is_reported_by_the_gather_test) {
    scene::Scene scene(scene::kinds());
    const boost::filesystem::path directory = emptySearchPath(scene, "v3d_osl_terminal");
    const scene::Handle surface = oslNode(scene, "skin", "absentsurface");
    scene.declare(surface, scene::Declaration { .name = "Cs", .type = scene::Type::Colour, .fallback = scene::Value::colour(glm::vec3 { 1.0F }) });
    scene.set(surface, "Cs", scene::Value::colour(glm::vec3 { 0.5F, 0.25F, 0.125F }));
    const scene::Handle held = scene.create("material", "skinned");
    scene.set(held, "surface", scene::Value::handle(surface));
    scene.set(held, "displacement", scene::Value::handle(oslNode(scene, "bumps", "absentbumps")));
    const scene::Handle square = scene.create("mesh", "square");
    scene.set(square, "P", scene::Value::points({ { -1.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }));
    scene.set(square, "vertices", scene::Value::integers({ 4 }));
    scene.set(square, "indices", scene::Value::integers({ 0, 1, 2, 3 }));
    const scene::Handle placed = instanced(scene, "placed", square, {}, glm::mat4(1.0F));
    scene.set(placed, "material", scene::Value::handle(held));
    scene.commit();
    scene.apply();

    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    BOOST_TEST(mentioning(prototypes.reports, "shader skin names the OSL shader absentsurface, which is not found") == 1U);
    BOOST_TEST(mentioning(prototypes.reports, "shader bumps names the OSL shader absentbumps, which is not found") == 1U);
    const bool fallback = std::ranges::any_of(prototypes.materials, [](const kernel::surface::Material & each) {
        return each.coloured == 1U && each.colour == glm::vec3 { 0.5F, 0.25F, 0.125F } && each.layered == 0U;
    });
    BOOST_TEST(fallback);
    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

};  // namespace
};  // namespace v3d::moya::tracing
