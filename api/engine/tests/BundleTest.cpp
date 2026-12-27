/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/engine/Bundle.h>

#include <SDL3/SDL_stdinc.h>

#include <array>
#include <cstddef>
#include <optional>
#include <string>

#include <boost/test/unit_test.hpp>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace {

/** The variables that name Vulkan's drivers, by the loader's present name and its old one. **/
constexpr std::array<const char*, 2> NAMES{ "VK_DRIVER_FILES", "VK_ICD_FILENAMES" };

/**
 * A directory standing for a bundle's resources, and the process's environment with no driver
 * named in it. Both are put back when the case ends, since a machine may name its driver to every
 * suite.
 **/
struct Resources final {
    Resources() : root(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d-bundle-%%%%%%%%")) {
        for (std::size_t index = 0; index < NAMES.size(); index++) {
            if (const char* value = SDL_getenv_unsafe(NAMES[index]); value != nullptr) {
                before[index] = value;
                SDL_unsetenv_unsafe(NAMES[index]);
            }
        }
        boost::filesystem::create_directories(root);
    }

    ~Resources() {
        for (std::size_t index = 0; index < NAMES.size(); index++) {
            if (const std::optional<std::string>& value = before[index]; value.has_value()) {
                SDL_setenv_unsafe(NAMES[index], value->c_str(), 1);
            } else {
                SDL_unsetenv_unsafe(NAMES[index]);
            }
        }
        boost::system::error_code error;
        boost::filesystem::remove_all(root, error);
    }

    Resources(const Resources&) = delete;
    Resources& operator=(const Resources&) = delete;
    Resources(Resources&&) = delete;
    Resources& operator=(Resources&&) = delete;

    /** The directory as an app names it. **/
    std::string directory() const {
        return root.generic_string() + "/";
    }

    /** Puts a driver's manifest where a bundle holds one. **/
    void carryDriver() const {
        const boost::filesystem::path manifest(directory() + v3d::engine::BUNDLED_DRIVER);
        boost::filesystem::create_directories(manifest.parent_path());
        boost::filesystem::ofstream(manifest) << "{}";
    }

    /** What the environment names under a variable, or an empty string. **/
    static std::string named(const char* variable) {
        const char* value = SDL_getenv_unsafe(variable);
        return value == nullptr ? std::string() : std::string(value);
    }

    boost::filesystem::path root;
    std::array<std::optional<std::string>, NAMES.size()> before{};
};

BOOST_AUTO_TEST_SUITE(bundle_test)

/**
 * A bundle keeps its executables in Contents/MacOS and the files they read in Contents/Resources.
 **/
BOOST_AUTO_TEST_CASE(an_executable_in_a_bundle_reads_the_bundles_resources) {
    BOOST_CHECK_EQUAL(v3d::engine::bundleResources("/Applications/Vertical3D Editor.app/Contents/MacOS/vertical3d"),
                      "/Applications/Vertical3D Editor.app/Contents/Resources/");
}

/**
 * An app run from its build directory, and a program that only shares a directory's name with a
 * bundle's, have no bundle.
 **/
BOOST_AUTO_TEST_CASE(an_executable_outside_a_bundle_has_no_resources) {
    BOOST_CHECK_EQUAL(v3d::engine::bundleResources("/code/out/mac/demos/pong/pong"), "");
    BOOST_CHECK_EQUAL(v3d::engine::bundleResources("/code/MacOS/pong"), "");
    BOOST_CHECK_EQUAL(v3d::engine::bundleResources("/Pong.app/Contents/Helpers/pong"), "");
    BOOST_CHECK_EQUAL(v3d::engine::bundleResources("pong"), "");
    BOOST_CHECK_EQUAL(v3d::engine::bundleResources(""), "");
}

/**
 * A bundle's programs are found from its resources, and any other app's are beside its files. A
 * path that names no directory is given back as it is.
 **/
BOOST_AUTO_TEST_CASE(an_apps_programs_are_found_from_its_files) {
    const std::string editor = "/Applications/Vertical3D Editor.app/Contents/";
    BOOST_CHECK_EQUAL(v3d::engine::programsPath(editor + "Resources/"), editor + "MacOS/");
    BOOST_CHECK_EQUAL(v3d::engine::programsPath(v3d::engine::bundleResources(editor + "MacOS/vertical3d")), editor + "MacOS/");

    for (const char* beside : { "/app/lib/vertical3d/", "C:\\Program Files\\Vertical3D\\", "/code/Resources/", "" }) {
        BOOST_CHECK_EQUAL(v3d::engine::programsPath(beside), beside);
    }
}

/**
 * An app that carries a driver names it to the loader, so it draws with the driver it shipped
 * with, however it was started.
 **/
BOOST_AUTO_TEST_CASE(an_app_that_carries_a_driver_names_it_to_the_loader) {
    const Resources resources;
    resources.carryDriver();

    BOOST_TEST(v3d::engine::useBundledDriver(resources.directory()).value());

    BOOST_CHECK_EQUAL(Resources::named("VK_DRIVER_FILES"), resources.directory() + v3d::engine::BUNDLED_DRIVER);
}

/**
 * An app with no driver of its own leaves the loader to find the machine's.
 **/
BOOST_AUTO_TEST_CASE(an_app_that_carries_no_driver_names_none) {
    const Resources resources;

    BOOST_TEST(!v3d::engine::useBundledDriver(resources.directory()).value());

    BOOST_CHECK_EQUAL(Resources::named("VK_DRIVER_FILES"), "");
}

/**
 * A user who names a driver, by either variable the loader reads, gets that one.
 **/
BOOST_AUTO_TEST_CASE(a_driver_the_user_names_is_kept) {
    for (const char* variable : NAMES) {
        const Resources resources;
        resources.carryDriver();
        SDL_setenv_unsafe(variable, "/opt/lvp_icd.json", 1);

        BOOST_TEST(!v3d::engine::useBundledDriver(resources.directory()).value());

        for (const char* each : NAMES) {
            BOOST_CHECK_EQUAL(Resources::named(each), each == variable ? "/opt/lvp_icd.json" : "");
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
