/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/stages/Stages.h>

#include <set>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::stages::causticsStages;
using v3d::moya::tracing::stages::compositingStages;
using v3d::moya::tracing::stages::guidingStages;
using v3d::moya::tracing::stages::materialsStages;
using v3d::moya::tracing::stages::pathsStages;
using v3d::moya::tracing::stages::raytraceStages;
using v3d::moya::tracing::stages::referenceStages;
using v3d::moya::tracing::stages::Stage;
using v3d::moya::tracing::stages::volumesStages;

/** Every stage of every case. **/
std::vector<const std::vector<Stage> *> everyFamily() {
    return { &causticsStages(), &compositingStages(), &guidingStages(), &materialsStages(), &pathsStages(), &raytraceStages(), &referenceStages(), &volumesStages() };
}

/**
 * Every USD file in the suite's data is a stage of a case below, so that none goes unchecked.
 *
 * Passes before the change: the stages are new fixtures, and the case holds that each is checked.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_every_stage_is_held_to_its_rib_file_test) {
    std::set<std::string> held;
    for (const std::vector<Stage> * family : everyFamily()) {
        for (const Stage & stage : *family) {
            BOOST_TEST(held.insert(stage.name).second, stage.name << " is held twice");
            BOOST_TEST(boost::filesystem::exists("data/" + stage.name + ".rib"), stage.name << " has no RIB file");
        }
    }
    for (const boost::filesystem::directory_entry & entry : boost::filesystem::directory_iterator("data")) {
        if (entry.path().extension() == ".usda") {
            BOOST_TEST(held.contains(entry.path().stem().string()), entry.path().filename().string() << " is held to nothing");
        }
    }
}

};  // namespace
