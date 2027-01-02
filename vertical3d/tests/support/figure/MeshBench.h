/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::test {

/**
 * A puppet whose regions become meshes that commands edit.
 **/
struct MeshBench : Puppet {
    v3d::editor::command::figure::Change::Subject subject(const std::string& slot, const std::string& region) const {
        return { .scene = scene, .figure = figure, .slot = slot, .region = region };
    }

    /**
     * Do a change, undo it and do it again, and check that each leaves the scene and the selected
     * points as it should.
     * @return what the change says
     **/
    std::string run(const v3d::editor::command::figure::Change::Made& made) const {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        const std::string before = look(*scene);
        const std::vector<v3d::brep::Index> chosen = selected();
        (*made)->redo();
        const std::string after = look(*scene);
        const std::vector<v3d::brep::Index> left = selected();
        (*made)->undo();
        BOOST_CHECK_EQUAL(look(*scene), before);
        BOOST_CHECK(selected() == chosen);
        (*made)->redo();
        BOOST_CHECK_EQUAL(look(*scene), after);
        BOOST_CHECK(selected() == left);
        return (*made)->said();
    }

    static std::string refused(const v3d::editor::command::figure::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    std::vector<v3d::brep::Index> selected() const {
        return scene->components().of(figure->id(), v3d::editor::scene::item::Component::Vertex);
    }

    void select(const std::vector<v3d::brep::Index>& points) const {
        scene->components().replace(figure->id(), v3d::editor::scene::item::Component::Vertex, points);
    }

    const v3d::editor::scene::item::flat::Attachment& attachment(const std::string& name) const {
        const auto& attachments = figure->setup().attachments;
        const auto found = std::ranges::find(attachments, name, &v3d::editor::scene::item::flat::Attachment::name);
        BOOST_REQUIRE(found != attachments.end());
        return *found;
    }

    const v3d::brep::BRep& geometry(const std::string& name) const {
        const auto held = attachment(name).geometry();
        BOOST_REQUIRE(held);
        return *held;
    }

    glm::vec2 place(const std::string& name, v3d::brep::Index point) const {
        return { geometry(name).vertex(point)->point() };
    }

    /**
     * The UV at a point of a mesh, whose corners all have one.
     **/
    glm::vec2 uv(const std::string& name, v3d::brep::Index point) const {
        const v3d::brep::BRep& mesh = geometry(name);
        const std::vector<glm::vec2>& uvs = *mesh.attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
        std::optional<glm::vec2> found;
        for (v3d::brep::Index half = 0; half < mesh.edgeCount(); half++) {
            if (mesh.edge(half)->vertex() == point) {
                BOOST_CHECK(!found || *found == uvs[half]);
                found = uvs[half];
            }
        }
        BOOST_REQUIRE(found.has_value());
        return *found;
    }
};

};  // namespace v3d::editor::test
