/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Parameter.h>
#include <moya/libmoya/osl/Shader.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <expected>
#include <fstream>
#include <ios>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace {

namespace material = v3d::moya::material;
namespace osl = v3d::moya::osl;
namespace scene = v3d::moya::scene;

constexpr const char * kOpenPbr = "ND_open_pbr_surface_surfaceshader";

/** moya_osl, loaded from beside the suite. **/
const osl::Library & loaded() {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    return *library;
}

/** A directory of the system's temporary one, emptied. **/
boost::filesystem::path emptied(const std::string & name) {
    const boost::filesystem::path out = boost::filesystem::temp_directory_path() / name;
    boost::system::error_code ignored;
    boost::filesystem::remove_all(out, ignored);
    boost::filesystem::create_directories(out);
    return out;
}

void write(const boost::filesystem::path & file, const std::string & text) {
    std::ofstream(file.string(), std::ios::binary) << text;
}

/** Sets when a file was last written, as a number of hours from now. **/
void writtenAt(const boost::filesystem::path & file, int hours) {
    boost::filesystem::last_write_time(file, std::time(nullptr) + (static_cast<std::time_t>(hours) * 3600));
}

/** The text of a failure, or empty when there is none. **/
template <typename T>
std::string reasonOf(const std::expected<T, v3d::type::Failure> & given) {
    return given.has_value() ? std::string() : given.error().reason;
}

/**
 * An OSL node of a shader, and a material of an OpenPBR surface whose base colour the node's Cout
 * feeds.
 **/
scene::Handle fedMaterial(scene::Scene & scene, const std::string & shader, scene::Handle & node) {
    node = scene.create("shader", "pattern");
    scene.set(node, "shader", scene::Value::string(shader));
    scene.set(node, "language", scene::Value::string("osl"));
    const scene::Handle surface = scene.create("shader", "plastic");
    scene.set(surface, "shader", scene::Value::string(kOpenPbr));
    const scene::Handle connection = scene.create("connection", "base_color");
    scene.set(connection, "from", scene::Value::handle(node));
    scene.set(connection, "to", scene::Value::handle(surface));
    scene.set(connection, "input", scene::Value::string("base_color"));
    scene.set(connection, "output", scene::Value::string("Cout"));
    const scene::Handle out = scene.create("material", "fed");
    scene.set(out, "surface", scene::Value::handle(surface));
    return out;
}

void searching(scene::Scene & scene, const std::string & path) {
    const scene::Handle options = scene.create("options", "options");
    scene.set(options, "shaderSearchPath", scene::Value::string(path));
}

/** Declares and sets a primvar of a node. **/
void setInput(scene::Scene & scene, const scene::Handle & node, const std::string & name, const scene::Value & value) {
    scene.declare(node, scene::Declaration { .name = name, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
    scene.set(node, name, value);
}

/** The reports of a material compiled through the installed libraries. **/
std::vector<std::string> reportsOf(scene::Scene & scene, const scene::Handle & held) {
    scene.commit();
    scene.apply();
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    return material::compile(material::Library::installed().value(), scene, held, primvars).reports;
}

/** How many of the reports hold a text. **/
std::size_t mentioning(const std::vector<std::string> & reports, const std::string & text) {
    return static_cast<std::size_t>(std::ranges::count_if(reports, [&](const std::string & report) {
        return report.find(text) != std::string::npos;
    }));
}

// OSL's query gives each parameter's name, type, length, direction and default
BOOST_AUTO_TEST_CASE(moya_osl_query_reads_each_parameter_test) {
    const std::expected<osl::Shader, v3d::type::Failure> shader = osl::read(loaded(), V3D_MOYA_OSL_KINDS);
    BOOST_TEST_REQUIRE(shader.has_value(), reasonOf(shader));
    BOOST_TEST(shader->name == "kinds");
    BOOST_TEST(shader->kind == "shader");
    BOOST_TEST(shader->file == boost::filesystem::path(V3D_MOYA_OSL_KINDS));
    BOOST_TEST(!shader->oso.empty());
    BOOST_TEST(shader->parameters.size() == 10U);
    BOOST_TEST(shader->parameter("nothing") == nullptr);

    const osl::Parameter * floating = shader->parameter("f");
    BOOST_TEST_REQUIRE(floating != nullptr);
    BOOST_TEST(floating->written() == "float");
    BOOST_TEST(!floating->output);
    BOOST_TEST(floating->defaulted);
    BOOST_TEST(floating->floats == std::vector<float> { 0.5F }, boost::test_tools::per_element());

    const osl::Parameter * integer = shader->parameter("i");
    BOOST_TEST_REQUIRE(integer != nullptr);
    BOOST_TEST(integer->written() == "int");
    BOOST_TEST(integer->integers == std::vector<std::int32_t> { 3 }, boost::test_tools::per_element());

    const osl::Parameter * text = shader->parameter("s");
    BOOST_TEST_REQUIRE(text != nullptr);
    BOOST_TEST(text->written() == "string");
    BOOST_TEST(text->strings == std::vector<std::string> { "name" }, boost::test_tools::per_element());

    const osl::Parameter * colour = shader->parameter("c");
    BOOST_TEST_REQUIRE(colour != nullptr);
    BOOST_TEST(colour->written() == "color");
    BOOST_TEST(colour->floats == (std::vector<float> { 0.1F, 0.2F, 0.3F }), boost::test_tools::per_element());

    const osl::Parameter * point = shader->parameter("p");
    BOOST_TEST_REQUIRE(point != nullptr);
    BOOST_TEST(point->written() == "point");

    const osl::Parameter * matrix = shader->parameter("m");
    BOOST_TEST_REQUIRE(matrix != nullptr);
    BOOST_TEST(matrix->written() == "matrix");
    BOOST_TEST_REQUIRE(matrix->floats.size() == 16U);
    BOOST_TEST(matrix->floats[0] == 2.0F);
    BOOST_TEST(matrix->floats[1] == 0.0F);

    const osl::Parameter * array = shader->parameter("a");
    BOOST_TEST_REQUIRE(array != nullptr);
    BOOST_TEST(array->written() == "float[3]");
    BOOST_TEST(array->floats == (std::vector<float> { 1.0F, 2.0F, 3.0F }), boost::test_tools::per_element());

    const osl::Parameter * any = shader->parameter("any");
    BOOST_TEST_REQUIRE(any != nullptr);
    BOOST_TEST(any->length == osl::kAnyLength);
    BOOST_TEST(any->written() == "float[]");

    const osl::Parameter * out = shader->parameter("Cout");
    BOOST_TEST_REQUIRE(out != nullptr);
    BOOST_TEST(out->output);
    BOOST_TEST(out->written() == "color");

    const osl::Parameter * closure = shader->parameter("Cl");
    BOOST_TEST_REQUIRE(closure != nullptr);
    BOOST_TEST(closure->output);
    BOOST_TEST(closure->written() == "closure color");
}

// a source is compiled in memory, unless an .oso of its name beside it is newer, which is read
BOOST_AUTO_TEST_CASE(moya_osl_source_compiles_unless_a_newer_oso_is_beside_it_test) {
    const boost::filesystem::path directory = emptied("v3d_osl_sources");
    const boost::filesystem::path source = directory / "pick.osl";
    const boost::filesystem::path compiled = directory / "pick.oso";
    boost::filesystem::copy_file(V3D_MOYA_OSL_KINDS_SOURCE, source);

    const std::expected<osl::Shader, v3d::type::Failure> alone = osl::read(loaded(), source);
    BOOST_TEST_REQUIRE(alone.has_value(), reasonOf(alone));
    BOOST_TEST(alone->name == "kinds");
    BOOST_TEST(alone->file == source);
    BOOST_TEST(alone->parameters.size() == 10U);

    // an .oso of another shader, so that which file was read shows in the name
    boost::filesystem::copy_file(V3D_MOYA_OSL_CONSTANT, compiled);
    writtenAt(source, -2);
    writtenAt(compiled, -1);
    const std::expected<osl::Shader, v3d::type::Failure> newerOso = osl::read(loaded(), source);
    BOOST_TEST_REQUIRE(newerOso.has_value(), reasonOf(newerOso));
    BOOST_TEST(newerOso->name == "constant");
    BOOST_TEST(newerOso->file == compiled);

    writtenAt(source, -1);
    writtenAt(compiled, -2);
    const std::expected<osl::Shader, v3d::type::Failure> newerSource = osl::read(loaded(), source);
    BOOST_TEST_REQUIRE(newerSource.has_value(), reasonOf(newerSource));
    BOOST_TEST(newerSource->name == "kinds");
    BOOST_TEST(newerSource->file == source);

    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

// a source finds the files it includes in its own directory, and stdosl.h beside moya
BOOST_AUTO_TEST_CASE(moya_osl_source_includes_from_its_directory_test) {
    const boost::filesystem::path directory = emptied("v3d_osl_includes");
    write(directory / "half.h", "#define HALF 0.5\n");
    write(directory / "halved.osl", "#include \"half.h\"\nshader halved(float f = HALF, output color Cout = 0) { Cout = color(f) * M_PI; }\n");
    const std::expected<osl::Shader, v3d::type::Failure> shader = osl::read(loaded(), directory / "halved.osl");
    BOOST_TEST_REQUIRE(shader.has_value(), reasonOf(shader));
    const osl::Parameter * floating = shader->parameter("f");
    BOOST_TEST_REQUIRE(floating != nullptr);
    BOOST_TEST(floating->floats == std::vector<float> { 0.5F }, boost::test_tools::per_element());
    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

// a source that does not compile, a file that is not a compiled shader and a file that is not
// there are each refused, naming the file and the reason
BOOST_AUTO_TEST_CASE(moya_osl_shader_refusals_name_the_file_and_the_reason_test) {
    const boost::filesystem::path directory = emptied("v3d_osl_refusals");
    const boost::filesystem::path broken = directory / "broken.osl";
    write(broken, "shader broken(float f = ) {}\n");
    const std::expected<osl::Shader, v3d::type::Failure> uncompiled = osl::read(loaded(), broken);
    BOOST_TEST_REQUIRE(!uncompiled.has_value());
    const std::string compiling = broken.string() + " does not compile: ";
    BOOST_TEST(uncompiled.error().reason.find(compiling) == 0U, uncompiled.error().reason);
    BOOST_TEST(uncompiled.error().reason.size() > compiling.size(), uncompiled.error().reason);

    const boost::filesystem::path garbage = directory / "garbage.oso";
    write(garbage, "not a compiled shader\n");
    const std::expected<osl::Shader, v3d::type::Failure> unread = osl::read(loaded(), garbage);
    BOOST_TEST_REQUIRE(!unread.has_value());
    BOOST_TEST(unread.error().reason == garbage.string() + " is not a compiled shader: OSL cannot parse it", unread.error().reason);

    const boost::filesystem::path absent = directory / "absent.oso";
    const std::expected<osl::Shader, v3d::type::Failure> missing = osl::read(loaded(), absent);
    BOOST_TEST_REQUIRE(!missing.has_value());
    BOOST_TEST(missing.error().reason == absent.string() + " is not read", missing.error().reason);
    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

// a node's shader is the first directory's of the search path that holds one, its source before
// its .oso, or the file a path names. moya does not run it, so it is left out and reported
BOOST_AUTO_TEST_CASE(moya_osl_node_finds_its_shader_on_the_search_path_or_by_path_test) {
    const boost::filesystem::path first = emptied("v3d_osl_first");
    const boost::filesystem::path second = emptied("v3d_osl_second");
    boost::filesystem::copy_file(V3D_MOYA_OSL_CONSTANT, second / "pattern.oso");
    boost::filesystem::copy_file(V3D_MOYA_OSL_KINDS_SOURCE, first / "kinds.osl");
    boost::filesystem::copy_file(V3D_MOYA_OSL_CONSTANT, first / "kinds.oso");
    writtenAt(first / "kinds.osl", 0);
    writtenAt(first / "kinds.oso", -1);

    const auto reportsFor = [&](const std::string & shader) {
        scene::Scene scene(scene::kinds());
        searching(scene, "nowhere;" + first.string() + ";" + second.string());
        scene::Handle node;
        const scene::Handle held = fedMaterial(scene, shader, node);
        return reportsOf(scene, held);
    };
    const std::vector<std::string> named = reportsFor("pattern");
    BOOST_TEST(named.size() == 1U);
    BOOST_TEST(mentioning(named, "shader pattern is OSL's constant from " + (second / "pattern.oso").string() + ", which moya does not run") == 1U);

    // the first directory holds both, and its source is the newer
    const std::vector<std::string> source = reportsFor("kinds");
    BOOST_TEST(source.size() == 1U);
    BOOST_TEST(mentioning(source, "shader pattern is OSL's kinds from " + (first / "kinds.osl").string() + ", which moya does not run") == 1U);

    const std::vector<std::string> byPath = reportsFor(V3D_MOYA_OSL_KINDS);
    BOOST_TEST(byPath.size() == 1U);
    BOOST_TEST(mentioning(byPath, "shader pattern is OSL's kinds from " + boost::filesystem::path(V3D_MOYA_OSL_KINDS).string()) == 1U);

    boost::system::error_code ignored;
    boost::filesystem::remove_all(first, ignored);
    boost::filesystem::remove_all(second, ignored);
}

// each input is checked against the shader's parameters: one it does not have, an output, and a
// value of another type or length are each reported once
BOOST_AUTO_TEST_CASE(moya_osl_node_inputs_are_checked_against_the_shaders_parameters_test) {
    scene::Scene scene(scene::kinds());
    scene::Handle node;
    const scene::Handle held = fedMaterial(scene, V3D_MOYA_OSL_KINDS, node);
    setInput(scene, node, "f", scene::Value::number(0.25F));
    setInput(scene, node, "i", scene::Value::integer(2));
    setInput(scene, node, "s", scene::Value::string("other"));
    setInput(scene, node, "c", scene::Value::point(glm::vec3 { 1.0F }));
    setInput(scene, node, "m", scene::Value::matrix(glm::mat4(1.0F)));
    setInput(scene, node, "any", scene::Value::floats({ 1.0F, 2.0F, 3.0F, 4.0F, 5.0F }));
    setInput(scene, node, "nothing", scene::Value::number(1.0F));
    setInput(scene, node, "Cout", scene::Value::colour(glm::vec3 { 1.0F }));
    setInput(scene, node, "p", scene::Value::string("here"));
    setInput(scene, node, "a", scene::Value::floats({ 1.0F, 2.0F }));
    const std::vector<std::string> reports = reportsOf(scene, held);
    BOOST_TEST(reports.size() == 5U);
    BOOST_TEST(mentioning(reports, "shader pattern's nothing is not a parameter of OSL's kinds, so it is left out") == 1U);
    BOOST_TEST(mentioning(reports, "shader pattern's Cout is an output of OSL's kinds, so it is left out") == 1U);
    BOOST_TEST(mentioning(reports, "shader pattern's p is not a point, so it is left out") == 1U);
    BOOST_TEST(mentioning(reports, "shader pattern's a is not a float[3], so it is left out") == 1U);
    BOOST_TEST(mentioning(reports, "shader pattern is OSL's kinds from ") == 1U);
}

// a shader on the search path that is not a compiled shader, or a source that does not compile,
// is reported with the reason, once
BOOST_AUTO_TEST_CASE(moya_osl_node_whose_shader_is_not_read_is_reported_test) {
    const boost::filesystem::path directory = emptied("v3d_osl_unread");
    write(directory / "garbage.oso", "not a compiled shader\n");
    write(directory / "broken.osl", "shader broken(float f = ) {}\n");
    for (const char * shader : { "garbage", "broken" }) {
        scene::Scene scene(scene::kinds());
        searching(scene, directory.string());
        scene::Handle node;
        const scene::Handle held = fedMaterial(scene, shader, node);
        const std::vector<std::string> reports = reportsOf(scene, held);
        BOOST_TEST(reports.size() == 1U, shader);
        BOOST_TEST(mentioning(reports, "shader pattern's OSL shader is not read, because " + (directory / shader).string()) == 1U, shader);
    }
    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

};  // namespace
