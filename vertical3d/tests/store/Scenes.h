/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <api/database/Database.h>
#include <api/database/Statement.h>
#include <api/log/Logger.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>

/**
 * What the scene store's cases share: a document in the temporary directory, a scene of every
 * kind of item, the comparison of two items, and changing or querying a saved document directly.
 **/
namespace v3d::editor::store::scenes {

/**
 * Takes a document's tables for figures, images, constraints and the deformers' blobs out, as an
 * earlier build's document has none.
 **/
inline constexpr const char* DROP_FIGURES =
"DROP TABLE constraints; DROP TABLE deformer_buffers; DROP TABLE attachments; DROP TABLE slots; DROP TABLE skins; DROP TABLE image_parts; DROP TABLE images; ";

/**
 * A scene document in the temporary directory, removed before and after the test.
 **/
class Scratch final {
 public:
    explicit Scratch(const std::string& name) :
        path_(boost::filesystem::temp_directory_path() / ("v3d_store_" + name + ".v3d")) {
        boost::filesystem::remove(path_);
    }

    ~Scratch() {
        boost::system::error_code error;
        boost::filesystem::remove(path_, error);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    std::string path() const {
        return path_.string();
    }

 private:
    boost::filesystem::path path_;
};

inline boost::shared_ptr<v3d::log::Logger> logger() {
    return boost::make_shared<v3d::log::Logger>();
}

inline boost::shared_ptr<v3d::editor::scene::item::Mesh> item(const boost::shared_ptr<v3d::brep::BRep>& geometry) {
    return boost::make_shared<v3d::editor::scene::item::Mesh>(geometry);
}

/**
 * A scene of every kind, each placed and set away from its defaults: a cube, a camera, a light
 * and a cone, in that order.
 **/
inline boost::shared_ptr<v3d::editor::scene::Scene> everyKind() {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = item(v3d::brep::cube());
    cube->translation(glm::vec3(1.5F, -2.0F, 0.25F));
    cube->rotation(glm::angleAxis(0.7F, glm::normalize(glm::vec3(1.0F, 2.0F, 3.0F))));
    cube->scale(glm::vec3(2.0F, 0.5F, 3.0F));
    cube->name("Crate's lid");
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    camera->translation(glm::vec3(0.0F, 4.0F, -10.0F));
    camera->name("Camera");
    camera->lens({ .projection = v3d::editor::scene::item::Camera::Projection::Orthographic, .fov = 30.0F, .extent = 6.5F,
        .clipping = glm::vec2(0.5F, 250.0F) });
    scene->add(camera);

    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    light->name("Camera");
    light->rotation(glm::angleAxis(-0.3F, glm::vec3(1.0F, 0.0F, 0.0F)));
    light->emission({ .type = v3d::editor::scene::item::Light::Type::Spot, .colour = glm::vec3(1.0F, 0.5F, 0.25F),
        .intensity = 40.0F, .cone = 0.4F, .delta = 0.1F });
    scene->add(light);

    scene->add(item(v3d::brep::cone()));
    return scene;
}

/**
 * Whether two meshes hold the same parts, index for index.
 **/
inline void sameGeometry(const v3d::brep::BRep& left, const v3d::brep::BRep& right) {
    BOOST_REQUIRE_EQUAL(left.vertexCount(), right.vertexCount());
    BOOST_REQUIRE_EQUAL(left.edgeCount(), right.edgeCount());
    BOOST_REQUIRE_EQUAL(left.faceCount(), right.faceCount());
    for (v3d::brep::Index id = 0; id < left.vertexCount(); id++) {
        BOOST_CHECK(left.vertex(id)->point() == right.vertex(id)->point());
    }
    for (v3d::brep::Index id = 0; id < left.edgeCount(); id++) {
        BOOST_CHECK_EQUAL(left.edge(id)->vertex(), right.edge(id)->vertex());
        BOOST_CHECK_EQUAL(left.edge(id)->face(), right.edge(id)->face());
        BOOST_CHECK_EQUAL(left.edge(id)->pair(), right.edge(id)->pair());
        BOOST_CHECK_EQUAL(left.edge(id)->next(), right.edge(id)->next());
    }
    for (v3d::brep::Index id = 0; id < left.faceCount(); id++) {
        BOOST_CHECK(left.face(id)->normal() == right.face(id)->normal());
        BOOST_CHECK_EQUAL(left.face(id)->edge(), right.face(id)->edge());
    }
}

/**
 * Whether two meshes with the same parts hold the same slots and weight groups, and the same
 * attributes in the same order. An edge's number may differ between them, so a value on an edge is
 * compared through the half edges that name it.
 **/
inline void sameAttributes(const v3d::brep::BRep& left, const v3d::brep::BRep& right) {
    BOOST_REQUIRE_EQUAL(left.edgeCount(), right.edgeCount());
    BOOST_REQUIRE_EQUAL(left.fullEdgeCount(), right.fullEdgeCount());
    std::vector<v3d::brep::Index> numbered(right.fullEdgeCount(), 0);
    for (v3d::brep::Index id = 0; id < right.edgeCount(); id++) {
        numbered[right.edge(id)->fullEdge()] = left.edge(id)->fullEdge();
    }
    v3d::brep::Attributes expected = left.attributes();
    expected.select(v3d::brep::Domain::Edge, numbered);
    const std::vector<v3d::brep::Layer>& actual = right.attributes().layers();
    BOOST_REQUIRE_EQUAL(expected.layers().size(), actual.size());
    BOOST_CHECK(left.slots() == right.slots());
    BOOST_CHECK(left.groups() == right.groups());
    for (std::size_t place = 0; place < actual.size(); place++) {
        BOOST_TEST_CONTEXT("attribute " << expected.layers()[place].name) {
            BOOST_CHECK_EQUAL(expected.layers()[place].name, actual[place].name);
            BOOST_CHECK(expected.layers()[place] == actual[place]);
        }
    }
}

/**
 * Whether a figure holds the slots, attachments and skins of a setup, with the same geometry in
 * each attachment that has one.
 **/
inline void sameSetup(const v3d::editor::scene::item::flat::Figure& figure, const v3d::editor::scene::item::flat::Setup& right) {
    namespace flat = v3d::editor::scene::item::flat;
    const flat::Setup& left = figure.setup();
    flat::Setup actual = right;
    BOOST_REQUIRE_EQUAL(left.attachments.size(), actual.attachments.size());
    for (std::size_t place = 0; place < left.attachments.size(); place++) {
        const boost::shared_ptr<v3d::brep::BRep> expected = left.attachments[place].geometry();
        const boost::shared_ptr<v3d::brep::BRep> geometry = actual.attachments[place].geometry();
        if (geometry && expected) {
            sameGeometry(*expected, *geometry);
            sameAttributes(*expected, *geometry);
            actual.attachments[place].geometry(expected);
        }
    }
    BOOST_CHECK(left == actual);
}

/**
 * Whether two items are the same document item: kind, document id, name, placement, and what the
 * kind holds, all exactly. Their run ids differ, because a read makes new items.
 **/
inline void same(const boost::shared_ptr<v3d::editor::scene::item::Item>& left, const boost::shared_ptr<v3d::editor::scene::item::Item>& right) {
    BOOST_REQUIRE(left->kind() == right->kind());
    BOOST_CHECK_EQUAL(left->documentId(), right->documentId());
    BOOST_CHECK_EQUAL(left->name(), right->name());
    BOOST_CHECK(left->order() == right->order());
    BOOST_CHECK(left->translation() == right->translation());
    BOOST_CHECK(left->rotation() == right->rotation());
    BOOST_CHECK(left->scale() == right->scale());
    switch (left->kind()) {
        case v3d::editor::scene::item::Item::Kind::Mesh:
            sameGeometry(*v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(left)->geometry(),
                *v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(right)->geometry());
            sameAttributes(*v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(left)->geometry(),
                *v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(right)->geometry());
            BOOST_CHECK(v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(left)->materials() ==
                v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(right)->materials());
            break;
        case v3d::editor::scene::item::Item::Kind::Camera: {
            const v3d::editor::scene::item::Camera::Lens& expected = v3d::editor::scene::item::as<v3d::editor::scene::item::Camera>(left)->lens();
            const v3d::editor::scene::item::Camera::Lens& actual = v3d::editor::scene::item::as<v3d::editor::scene::item::Camera>(right)->lens();
            BOOST_CHECK(expected.projection == actual.projection);
            BOOST_CHECK_EQUAL(expected.fov, actual.fov);
            BOOST_CHECK_EQUAL(expected.extent, actual.extent);
            BOOST_CHECK(expected.clipping == actual.clipping);
            break;
        }
        case v3d::editor::scene::item::Item::Kind::Light: {
            const v3d::editor::scene::item::Light::Emission& expected = v3d::editor::scene::item::as<v3d::editor::scene::item::Light>(left)->emission();
            const v3d::editor::scene::item::Light::Emission& actual = v3d::editor::scene::item::as<v3d::editor::scene::item::Light>(right)->emission();
            BOOST_CHECK(expected.type == actual.type);
            BOOST_CHECK(expected.colour == actual.colour);
            BOOST_CHECK_EQUAL(expected.intensity, actual.intensity);
            BOOST_CHECK_EQUAL(expected.cone, actual.cone);
            BOOST_CHECK_EQUAL(expected.delta, actual.delta);
            break;
        }
        case v3d::editor::scene::item::Item::Kind::Group:
            // a group holds nothing but its placement
            break;
        case v3d::editor::scene::item::Item::Kind::Curve: {
            const v3d::editor::scene::item::Curve& expected = *v3d::editor::scene::item::as<v3d::editor::scene::item::Curve>(left);
            const v3d::editor::scene::item::Curve& actual = *v3d::editor::scene::item::as<v3d::editor::scene::item::Curve>(right);
            BOOST_CHECK(expected.style() == actual.style());
            BOOST_CHECK_EQUAL(expected.geometry()->resolution(), actual.geometry()->resolution());
            BOOST_REQUIRE_EQUAL(expected.geometry()->size(), actual.geometry()->size());
            for (std::size_t index = 0; index < expected.geometry()->size(); index++) {
                BOOST_CHECK(expected.geometry()->curve(index) == actual.geometry()->curve(index));
            }
            break;
        }
        case v3d::editor::scene::item::Item::Kind::Joint: {
            const v3d::editor::scene::item::Joint& expected = *v3d::editor::scene::item::as<v3d::editor::scene::item::Joint>(left);
            const v3d::editor::scene::item::Joint& actual = *v3d::editor::scene::item::as<v3d::editor::scene::item::Joint>(right);
            BOOST_CHECK(expected.rest().position == actual.rest().position);
            BOOST_CHECK(expected.rest().rotation == actual.rest().rotation);
            BOOST_CHECK(expected.rest().scale == actual.rest().scale);
            BOOST_CHECK_EQUAL(expected.length(), actual.length());
            BOOST_CHECK(expected.axis() == actual.axis());
            break;
        }
        case v3d::editor::scene::item::Item::Kind::Joint2D: {
            const v3d::editor::scene::item::flat::Joint& expected = *v3d::editor::scene::item::as<v3d::editor::scene::item::flat::Joint>(left);
            const v3d::editor::scene::item::flat::Joint& actual = *v3d::editor::scene::item::as<v3d::editor::scene::item::flat::Joint>(right);
            BOOST_CHECK(expected.pose() == actual.pose());
            BOOST_CHECK_EQUAL(expected.length(), actual.length());
            BOOST_CHECK_EQUAL(expected.givenName(), actual.givenName());
            break;
        }
        case v3d::editor::scene::item::Item::Kind::Figure:
            sameSetup(*v3d::editor::scene::item::as<v3d::editor::scene::item::flat::Figure>(left),
                v3d::editor::scene::item::as<v3d::editor::scene::item::flat::Figure>(right)->setup());
            break;
        case v3d::editor::scene::item::Item::Kind::Lattice:
            BOOST_CHECK(v3d::editor::scene::item::as<v3d::editor::scene::item::lattice::Lattice>(left)->cage() ==
                v3d::editor::scene::item::as<v3d::editor::scene::item::lattice::Lattice>(right)->cage());
            break;
    }
}

/**
 * Change a saved document directly, as a damaged file or a later build would.
 **/
inline void alter(const Scratch& scratch, const std::string& sql) {
    v3d::database::Database database;
    BOOST_REQUIRE(database.open(scratch.path(), v3d::database::Database::Mode::ReadWrite));
    BOOST_REQUIRE_MESSAGE(database.execute(sql), database.error());
}

/**
 * One integer a query on a saved document returns.
 **/
inline std::int64_t query(const Scratch& scratch, const std::string& sql) {
    v3d::database::Database database;
    BOOST_REQUIRE(database.open(scratch.path(), v3d::database::Database::Mode::ReadOnly));
    v3d::database::Statement statement = database.prepare(sql);
    BOOST_REQUIRE_MESSAGE(statement.valid(), database.error());
    BOOST_REQUIRE(statement.step() == v3d::database::Statement::Step::Row);
    return statement.integer(0);
}

};  // namespace v3d::editor::store::scenes
