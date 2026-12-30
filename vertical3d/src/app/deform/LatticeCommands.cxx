/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LatticeCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/lattice/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <algorithm>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::deform {

namespace {

using scene::item::lattice::Cage;
using scene::item::lattice::Counts;
using scene::item::lattice::Interpolation;
using scene::item::lattice::Lattice;

/**
 * The counts a command gives.
 * @param what what the command is called, which begins a refusal
 **/
std::expected<Counts, v3d::type::Failure> countsGiven(const script::Arguments& arguments, const std::string& what) {
    const std::vector<int> given = arguments.integers("counts");
    Counts counts{};
    if (given.size() != counts.size()) {
        return v3d::type::fail(what + ": the counts are three whole numbers, how many points there are along x, y and z");
    }
    std::ranges::copy(given, counts.begin());
    if (!Cage::valid(counts)) {
        return v3d::type::fail(what + ": a count is from " + std::to_string(Cage::LEAST) + " to " + std::to_string(Cage::MOST));
    }
    return counts;
}

/**
 * The interpolation a command names, or a new lattice's when it names none.
 * @param what what the command is called, which begins a refusal
 **/
std::expected<Interpolation, v3d::type::Failure> interpolationGiven(script::Arguments* arguments, const std::string& what) {
    if (!arguments->has("interpolation")) {
        return Cage().interpolation();
    }
    const std::string named = arguments->text("interpolation", []() { return std::string(); });
    if (const std::optional<Interpolation> found = scene::item::lattice::interpolationNamed(named)) {
        return *found;
    }
    std::string choices;
    for (const Interpolation each : scene::item::lattice::INTERPOLATIONS) {
        choices += (choices.empty() ? "" : " or ") + std::string(scene::item::lattice::name(each));
    }
    return v3d::type::fail(what + ": " + named + " is not " + choices);
}

/**
 * The points of a new lattice, at rest, from a command's counts and interpolation. What it leaves
 * out is what Cage gives a new lattice.
 * @param what what the command is called, which begins a refusal
 **/
std::expected<Cage, v3d::type::Failure> cageGiven(script::Arguments* arguments, const std::string& what) {
    const std::expected<Counts, v3d::type::Failure> counts = arguments->has("counts") ? countsGiven(*arguments, what) : Cage::INITIAL;
    return counts.and_then([&](const Counts& given) {
        return interpolationGiven(arguments, what).transform([&given](Interpolation interpolation) { return Cage(given, interpolation); });
    });
}

/**
 * The lattice a command's parameter names, or the one selected, which then fills it.
 * @param what what the command is called, which begins a refusal
 **/
std::expected<boost::shared_ptr<Lattice>, v3d::type::Failure> latticeGiven(const scene::Scene& scene, script::Arguments* arguments,
    std::string_view parameter, const std::string& what) {
    const std::vector<boost::shared_ptr<Lattice>> selected = scene.selected<Lattice>();
    if (!arguments->has(parameter) && selected.size() != 1) {
        return v3d::type::fail(what + ": one lattice is given or selected");
    }
    const std::string named = arguments->text(parameter, [&selected]() { return selected.front()->name(); });
    boost::shared_ptr<Lattice> lattice = scene::item::as<Lattice>(scene.named(named));
    if (!lattice) {
        return v3d::type::fail(what + ": there is no lattice called " + named);
    }
    return lattice;
}

};  // namespace

/**
 **/
LatticeCommands::LatticeCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void LatticeCommands::registerCommands(CommandTable* table) const {
    using script::Type;
    table->script("create::lattice", { { "counts", Type::Integers }, { "interpolation", Type::Text } },
        [this](script::Arguments* arguments) { return parts_.reporter.report(create(arguments)); });
    table->script("lattice::fit", { { "items", Type::Items }, { "counts", Type::Integers }, { "interpolation", Type::Text } },
        [this](script::Arguments* arguments) { return parts_.reporter.report(fit(arguments)); });
    table->script("lattice::use", { { "item", Type::Item }, { "deformer", Type::Text }, { "lattice", Type::Item } },
        [this](script::Arguments* arguments) { return parts_.reporter.report(use(arguments)); });
    table->script("lattice::resize", { { "item", Type::Item }, { "counts", Type::Integers } },
        [this](script::Arguments* arguments) { return parts_.reporter.report(resize(arguments)); });
    table->script("lattice::interpolate", { { "item", Type::Item }, { "interpolation", Type::Text } },
        [this](script::Arguments* arguments) { return parts_.reporter.report(interpolate(arguments)); });
}

/**
 **/
document::Outcome LatticeCommands::create(script::Arguments* arguments) const {
    return cageGiven(arguments, "create lattice").and_then([this](const Cage& cage) { return parts_.document->createLattice(cage); });
}

/**
 **/
document::Outcome LatticeCommands::fit(script::Arguments* arguments) const {
    const std::string what = "fit lattice";
    const boost::shared_ptr<scene::Scene>& scene = parts_.document->scene();
    return items(*scene, arguments, "items", what).and_then([&](const scene::Items& given) -> document::Outcome {
        scene::Meshes meshes;
        for (const boost::shared_ptr<scene::item::Item>& item : given) {
            const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
            if (!mesh) {
                return v3d::type::fail(what + ": " + item->name() + " is not a mesh");
            }
            if (std::ranges::find(meshes, mesh) == meshes.end()) {
                meshes.push_back(mesh);
            }
        }
        return cageGiven(arguments, what).and_then([&](const Cage& cage) { return parts_.document->deform(command::lattice::fit(scene, meshes, cage)); });
    });
}

/**
 **/
document::Outcome LatticeCommands::use(script::Arguments* arguments) const {
    const std::string what = "use lattice";
    const boost::shared_ptr<scene::Scene>& scene = parts_.document->scene();
    return mesh(*scene, arguments, what, "a deformer").and_then([&](const boost::shared_ptr<scene::item::Mesh>& item) {
        return latticeGiven(*scene, arguments, "lattice", what).and_then([&](const boost::shared_ptr<Lattice>& lattice) {
            const std::string deformer = arguments->has("deformer") ? arguments->text("deformer", []() { return std::string(); }) : std::string();
            return parts_.document->deform(command::lattice::use({ .scene = scene, .mesh = item, .deformer = deformer }, lattice));
        });
    });
}

/**
 **/
document::Outcome LatticeCommands::resize(script::Arguments* arguments) const {
    const std::string what = "resize lattice";
    const boost::shared_ptr<scene::Scene>& scene = parts_.document->scene();
    return latticeGiven(*scene, arguments, "item", what).and_then([&](const boost::shared_ptr<Lattice>& lattice) {
        Counts more = lattice->cage().counts();
        for (int& count : more) {
            count = std::min(count + 1, Cage::MOST);
        }
        const std::expected<Counts, v3d::type::Failure> counts = arguments->has("counts") ? countsGiven(*arguments, what) : more;
        return counts.and_then([&](const Counts& given) { return parts_.document->deform(command::lattice::resize(scene, lattice, given)); });
    });
}

/**
 **/
document::Outcome LatticeCommands::interpolate(script::Arguments* arguments) const {
    const std::string what = "interpolate lattice";
    const boost::shared_ptr<scene::Scene>& scene = parts_.document->scene();
    if (!arguments->has("interpolation")) {
        return v3d::type::fail(what + ": an interpolation is given, trilinear or bspline");
    }
    return latticeGiven(*scene, arguments, "item", what).and_then([&](const boost::shared_ptr<Lattice>& lattice) {
        return interpolationGiven(arguments, what).and_then(
            [&](Interpolation interpolation) { return parts_.document->deform(command::lattice::interpolate(scene, lattice, interpolation)); });
    });
}

};  // namespace v3d::editor::app::deform
