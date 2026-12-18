/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/material/Documents.h>
#include <moya/libmoya/material/Library.h>
#include <MaterialXCore/Document.h>

#include <expected>
#include <string>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>

namespace {

namespace material = v3d::moya::material;

constexpr const char * kOpenPbr = "ND_open_pbr_surface_surfaceshader";

/** The libraries installed beside the suite, which a case requires. **/
const material::Library & installed() {
    const std::expected<material::Library, v3d::type::Failure> & library = material::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value());
    return *library;
}

BOOST_AUTO_TEST_CASE(moya_material_library_the_libraries_beside_the_suite_define_the_standard_nodes_test) {
    const material::Library & library = installed();
    BOOST_TEST(library.defines("ND_add_float"));
    BOOST_TEST(library.defines("ND_image_color3"));
    BOOST_TEST(library.defines("ND_dielectric_bsdf"));
    BOOST_TEST(library.defines(kOpenPbr));
    BOOST_TEST(!library.defines("ND_no_such_node"));
}

// moya renders OpenPBR Surface 1.1.1, the version MaterialX defines as the default
BOOST_AUTO_TEST_CASE(moya_material_library_open_pbr_surface_is_version_1_1_1_test) {
    BOOST_TEST(installed().version(kOpenPbr) == "1.1.1");
}

// a definition gives the type of its output, and one not defined gives none
BOOST_AUTO_TEST_CASE(moya_material_library_a_definition_gives_its_output_type_test) {
    const material::Library & library = installed();
    BOOST_TEST(library.type(kOpenPbr) == "surfaceshader");
    BOOST_TEST(library.type("ND_chiang_hair_bsdf") == "BSDF");
    BOOST_TEST(library.type("ND_volume") == "volumeshader");
    BOOST_TEST(library.type("ND_anisotropic_vdf") == "VDF");
    BOOST_TEST(library.type("ND_no_such_node").empty());
}

BOOST_AUTO_TEST_CASE(moya_material_library_open_pbr_surface_resolves_to_its_node_graph_test) {
    BOOST_TEST(installed().graph(kOpenPbr) == "NG_open_pbr_surface_surfaceshader");
}

// the shader generators' implementations are not installed, so a node implemented in code has no
// graph, and an unknown one has none either
BOOST_AUTO_TEST_CASE(moya_material_library_a_node_implemented_in_code_has_no_graph_test) {
    const material::Library & library = installed();
    BOOST_TEST(library.graph("ND_add_float").empty());
    BOOST_TEST(library.graph("ND_no_such_node").empty());
    BOOST_TEST(library.version("ND_no_such_node").empty());
}

// a missing directory, and a directory holding a file that is not a MaterialX document, each give
// why there are no libraries
BOOST_AUTO_TEST_CASE(moya_material_library_a_directory_that_cannot_be_read_gives_why_test) {
    const boost::filesystem::path missing = boost::filesystem::temp_directory_path() / "v3d_moya_no_materialx_libraries";
    boost::filesystem::remove_all(missing);
    const std::expected<material::Library, v3d::type::Failure> absent = material::Library::read(missing);
    BOOST_TEST_REQUIRE(!absent.has_value());
    BOOST_TEST(absent.error().reason == "MaterialX's standard libraries are not in " + missing.string());

    const boost::filesystem::path broken = boost::filesystem::temp_directory_path() / "v3d_moya_broken_materialx_libraries";
    boost::filesystem::remove_all(broken);
    boost::filesystem::create_directories(broken);
    boost::filesystem::ofstream(broken / "broken.mtlx") << "<materialx version=";
    const std::expected<material::Library, v3d::type::Failure> invalid = material::Library::read(broken);
    boost::filesystem::remove_all(broken);
    BOOST_TEST_REQUIRE(!invalid.has_value());
    BOOST_TEST(invalid.error().reason.find((broken / "broken.mtlx").string() + " is not a valid MaterialX document") != std::string::npos, invalid.error().reason);
}

// a document that cannot be read gives MaterialX's reason
BOOST_AUTO_TEST_CASE(moya_material_library_a_document_that_cannot_be_read_gives_why_test) {
    const boost::filesystem::path missing = boost::filesystem::temp_directory_path() / "v3d_moya_no_such_document.mtlx";
    boost::filesystem::remove(missing);
    const std::expected<MaterialX::DocumentPtr, v3d::type::Failure> read = material::readDocument(installed(), missing.string());
    BOOST_TEST_REQUIRE(!read.has_value());
    BOOST_TEST(!read.error().reason.empty());
}

};  // namespace
