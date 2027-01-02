/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/osl/library/Module.h>

#include <expected>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>

#ifndef _WIN32
#include <dlfcn.h>
#endif

namespace {

namespace osl = v3d::moya::osl;

// moya_osl is beside the suite, where moya's run-time directory is
BOOST_AUTO_TEST_CASE(moya_osl_library_opens_test) {
    const std::expected<osl::Library, v3d::type::Failure> library = osl::Library::open();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    BOOST_TEST(library->module().version == osl::library::kModuleVersion);
}

#ifndef _WIN32
// a host holds OpenEXR and OpenImageIO too, and one platform binds some of a library's calls to the
// host's copy when the library exports its own, so moya_osl exports its table alone. The name
// looked for is a function of OpenEXR's, which moya_osl links through OpenImageIO
BOOST_AUTO_TEST_CASE(moya_osl_library_exports_its_table_alone_test) {
    const std::string path = osl::Library::path();
    void * const library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    BOOST_REQUIRE_MESSAGE(library != nullptr, path);
    BOOST_TEST(dlsym(library, osl::library::kModuleEntry) != nullptr);
    BOOST_TEST(dlsym(library, "exr_get_library_version") == nullptr);
    dlclose(library);
}
#endif

// a shading system made through moya_osl loads a shader oslc compiled
BOOST_AUTO_TEST_CASE(moya_osl_shader_loads_test) {
    const std::expected<osl::Library, v3d::type::Failure> library = osl::Library::open();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    std::expected<osl::ShadingSystem, v3d::type::Failure> system = osl::ShadingSystem::make(*library);
    BOOST_TEST_REQUIRE(system.has_value(), (system.has_value() ? std::string() : system.error().reason));
    const std::expected<void, v3d::type::Failure> loaded = system->load("constant", V3D_MOYA_OSL_CONSTANT);
    BOOST_TEST(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
}

// a file that is not an .oso is refused with OSL's reason, and a file that is not there is not read
BOOST_AUTO_TEST_CASE(moya_osl_shader_refused_test) {
    const std::expected<osl::Library, v3d::type::Failure> library = osl::Library::open();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    std::expected<osl::ShadingSystem, v3d::type::Failure> system = osl::ShadingSystem::make(*library);
    BOOST_TEST_REQUIRE(system.has_value(), (system.has_value() ? std::string() : system.error().reason));

    // the shader's source is OSL, and not the compiled form OSL loads
    const std::string source = V3D_MOYA_OSL_CONSTANT_SOURCE;
    const std::expected<void, v3d::type::Failure> text = system->load("constant", source);
    BOOST_TEST_REQUIRE(!text.has_value());
    BOOST_TEST(text.error().reason.find(source + " is not loaded: ") == 0U, text.error().reason);
    BOOST_TEST(text.error().reason.size() > (source + " is not loaded: ").size(), text.error().reason);

    const std::string absent = (v3d::moya::runtimeDirectory() / "absent.oso").string();
    const std::expected<void, v3d::type::Failure> missing = system->load("absent", absent);
    BOOST_TEST_REQUIRE(!missing.has_value());
    BOOST_TEST(missing.error().reason == absent + " is not read", missing.error().reason);
}

// a library that cannot be loaded is refused, naming its file
BOOST_AUTO_TEST_CASE(moya_osl_library_refused_test) {
    const boost::filesystem::path elsewhere = v3d::moya::runtimeDirectory() / "absent_osl.dll";
    const std::expected<osl::Library, v3d::type::Failure> library = osl::Library::open(elsewhere);
    BOOST_TEST_REQUIRE(!library.has_value());
    BOOST_TEST(library.error().reason.find("the OSL library " + elsewhere.string() + " cannot be loaded: ") == 0U, library.error().reason);
}

};  // namespace
