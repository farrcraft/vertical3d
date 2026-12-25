/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/store/Paths.h>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::store::entryOf;
using v3d::editor::store::fileOf;

BOOST_AUTO_TEST_SUITE(store_paths_test)

/**
 * A file in the project is named from its directory, and any other by its whole path, one in a
 * directory that only begins with the project's name included.
 **/
BOOST_AUTO_TEST_CASE(a_file_is_named_from_the_project_it_is_in) {
    const boost::filesystem::path project = boost::filesystem::temp_directory_path() / "v3d_paths";
    BOOST_CHECK_EQUAL(entryOf(project / "assets" / "arm.png", project), "assets/arm.png");
    BOOST_CHECK_EQUAL(entryOf(project / "assets" / "arm.png", project / ""), "assets/arm.png");
    BOOST_CHECK_EQUAL(entryOf(project / "assets" / ".." / "arm.png", project), "arm.png");
    const boost::filesystem::path beside = boost::filesystem::temp_directory_path() / "v3d_paths2" / "arm.png";
    BOOST_CHECK_EQUAL(entryOf(beside, project), beside.generic_string());
}

/**
 * A name reads back as the file it was made from, in the project or out of it.
 **/
BOOST_AUTO_TEST_CASE(a_name_reads_back_as_its_file) {
    const boost::filesystem::path project = boost::filesystem::temp_directory_path() / "v3d_paths";
    for (const boost::filesystem::path& file : { project / "assets" / "arm.png", boost::filesystem::temp_directory_path() / "arm.png" }) {
        BOOST_CHECK_EQUAL(fileOf(entryOf(file, project), project).generic_string(), file.generic_string());
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
