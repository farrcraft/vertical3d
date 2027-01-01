/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Transfer.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Weld.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Named.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/figure/MeshBench.h>
#include <vertical3d/tests/support/Figures.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::test {

/**
 * A sleeve in two halves, which meet at the elbow. The upper half is the torso, from the body's
 * joint to the arm's a unit from it, and the lower is the wave, from the arm's joint for a unit
 * more. The points of each go up across it, a column at a time, so the edge they share has points 4
 * and 5 of the torso and points 0 and 1 of the wave. The torso is bound to both joints and the wave
 * to the arm alone.
 **/
struct Halves : MeshBench {
    using Points = std::vector<v3d::brep::Index>;

    /**
     * @param into the scene to make it in, which stays the caller's too, or a new one
     **/
    explicit Halves(const boost::shared_ptr<scene::Scene>& into = boost::make_shared<scene::Scene>()) :
        MeshBench{ Puppet(into) } {
        body->length(1.0F);
        arm->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
        arm->length(1.0F);
        run(command::figure::makeMesh(torso(), strip({ 0.0F, 0.5F, 1.0F }, 0.25F)));
        run(command::figure::bindRegion(torso(), { body, arm }));
        const std::vector<float> shares{ 0.0F, 0.2F, 0.5F };
        for (v3d::brep::Index column = 0; column < 3; column++) {
            run(command::figure::weighRegion(torso(), { .points = { column * 2, (column * 2) + 1 }, .joint = arm, .weight = shares[column] }));
        }
    }

    command::figure::Change::Subject torso() const {
        return subject("body", "torso");
    }

    command::figure::Change::Subject wave() const {
        return subject("arm", "wave");
    }

    static command::figure::Named upper() {
        return { .slot = "body", .region = "torso" };
    }

    static command::figure::Named lower() {
        return { .slot = "arm", .region = "wave" };
    }

    /**
     * Columns of two points at some places along x, which show the image from end to end.
     **/
    static command::figure::Tracing strip(const std::vector<float>& columns, float half) {
        command::figure::Tracing tracing;
        for (std::uint32_t column = 0; column < columns.size(); column++) {
            const float x = columns[column];
            const float along = (x - columns.front()) / (columns.back() - columns.front());
            tracing.points.insert(tracing.points.end(), { glm::vec2(x, -half), glm::vec2(x, half) });
            tracing.uvs.insert(tracing.uvs.end(), { glm::vec2(along, 0.0F), glm::vec2(along, 1.0F) });
            if (column > 0) {
                const std::uint32_t at = column * 2;
                tracing.triangles.insert(tracing.triangles.end(), { at - 2, at, at + 1, at - 2, at + 1, at - 1 });
            }
        }
        return tracing;
    }

    /** Make the lower half of some columns and bind it to the arm. **/
    void sleeve(const std::vector<float>& columns, float half = 0.25F) const {
        run(command::figure::makeMesh(wave(), strip(columns, half)));
        run(command::figure::bindRegion(wave(), { arm }));
    }

    /** Make the lower half with the upper half's edge, and weld it. **/
    void welded() const {
        sleeve({ 0.0F, 0.5F, 1.0F });
        run(command::figure::mesh::weld(wave(), upper(), {}));
    }

    const scene::item::flat::Mesh& shape(const std::string& name) const {
        return std::get<scene::item::flat::Mesh>(attachment(name).shape);
    }

    Points every(const std::string& name) const {
        Points points(geometry(name).vertexCount());
        std::iota(points.begin(), points.end(), v3d::brep::Index{ 0 });
        return points;
    }

    /** The weight a point of a mesh has on a joint. **/
    float on(const std::string& name, v3d::brep::Index point, const boost::shared_ptr<scene::item::flat::Joint>& joint) const {
        const std::vector<scene::item::flat::Mesh::Bind>& binds = shape(name).binds;
        const auto bind = std::ranges::find(binds, joint->documentId(), &scene::item::flat::Mesh::Bind::joint);
        return bind == binds.end() ? 0.0F : v3d::brep::weight::weightOf(geometry(name), point, *v3d::brep::weight::groupNamed(geometry(name), bind->group));
    }

    command::weight::Target target(const command::figure::Change::Subject& part) const {
        return { .scene = scene, .part = part };
    }

    /** Do a change of weights. **/
    static std::string done(const command::weight::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
        return (*made)->said();
    }

    static std::string refused(const command::weight::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }
    using MeshBench::refused;

    /** Where the engine draws the points of a slot at the current frame. **/
    std::vector<glm::vec2> drawn(const std::string& slot) {
        const scene::figure::Rigs::Made made = rigs.of(*scene, *figure);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        std::vector<v3d::animation::rig::Part> parts;
        v3d::animation::rig::parts((*made)->rig, (*made)->pose(*scene, scene->evaluate()), 0, &parts);
        const auto found = std::ranges::find_if(parts, [&](const v3d::animation::rig::Part& each) { return (*made)->rig.slots[each.slot].name == slot; });
        BOOST_REQUIRE(found != parts.end());
        return found->positions;
    }

    /**
     * How far two points that are in one place at rest come apart as the elbow turns, at the most.
     * @param pairs how many there are
     **/
    float gap(std::size_t pairs) {
        const auto stand = [this](float angle) { arm->pose({ .own = { .rotation = angle }, .rest = arm->pose().rest }); };
        const float was = arm->pose().own.rotation;
        stand(0.0F);
        const std::vector<glm::vec2> over = drawn("body");
        const std::vector<glm::vec2> under = drawn("arm");
        std::vector<std::pair<std::size_t, std::size_t>> met;
        for (std::size_t one = 0; one < over.size(); one++) {
            for (std::size_t other = 0; other < under.size(); other++) {
                if (glm::distance(over[one], under[other]) < 1.0e-5F) {
                    met.emplace_back(one, other);
                }
            }
        }
        BOOST_CHECK_EQUAL(met.size(), pairs);
        float most = 0.0F;
        for (int turn = -6; turn <= 6; turn++) {
            stand(static_cast<float>(turn) * 25.0F);
            const std::vector<glm::vec2> bent = drawn("body");
            const std::vector<glm::vec2> below = drawn("arm");
            for (const auto& [one, other] : met) {
                most = std::max(most, glm::distance(bent[one], below[other]));
            }
        }
        stand(was);
        return most;
    }

    /**
     * Check that the points of the lower half on the shared edge have the weights that are nearest
     * on the upper one, found by another function than a weld uses.
     **/
    void checkSeam(std::size_t pairs) {
        BOOST_CHECK_SMALL(gap(pairs), 1.0e-5F);
        v3d::brep::BRep wanted = geometry("wave");
        Points held = every("wave");
        std::erase_if(held, [this](v3d::brep::Index point) { return place("wave", point).x > 0.001F; });
        BOOST_CHECK_GE(held.size(), pairs);
        BOOST_REQUIRE(v3d::brep::weight::transfer(wanted, held, geometry("torso"), glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 0.0F, 0.0F)), {}).has_value());
        for (const v3d::brep::Index point : held) {
            for (v3d::brep::Index group = 0; group < geometry("wave").groups().size(); group++) {
                BOOST_CHECK_SMALL(v3d::brep::weight::weightOf(wanted, point, group) - v3d::brep::weight::weightOf(geometry("wave"), point, group), 1.0e-6F);
            }
        }
    }

    scene::figure::Rigs rigs;
};

};  // namespace v3d::editor::test
