/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace v3d::moya::tracing::stages {

/**
 * A reference scene written in USD, as <name>.usda beside <name>.rib in its directory of data/, and
 * how the scene each makes differs.
 **/
struct Stage {
    std::string name;

    /**
     * Each USD object's name and the RIB scene's name for the same object. A name of a kind, as
     * `meshLight "/glow"`, renames that object alone, where USD gives two objects one prim's path.
     **/
    std::vector<std::pair<std::string, std::string>> names;

    /**
     * Each difference and its reason, by the RIB scene's names. An object alone, as
     * `instance "Sphere 1"`, is one only one scene has. An object and a parameter, as
     * `instance "Sphere 1" doubleSided`, is a parameter the two give different values.
     **/
    std::map<std::string, std::string> differences;
};

/**
 * Each stage makes the scene its RIB file makes. A stage of a path scene renders as its RIB file
 * does, and a stage of a compositing scene writes products that hold what its RIB file's render
 * holds.
 **/
void holdEach(const std::vector<Stage> & stages);

/**
 * Each group of stages, held to their RIB files by the case of the group. Each is defined beside
 * its case.
 **/
const std::vector<Stage> & causticsStages();
const std::vector<Stage> & compositingStages();
const std::vector<Stage> & guidingStages();
const std::vector<Stage> & materialsStages();
const std::vector<Stage> & pathsStages();
const std::vector<Stage> & raytraceStages();
const std::vector<Stage> & referenceStages();
const std::vector<Stage> & volumesStages();

};  // namespace v3d::moya::tracing::stages
