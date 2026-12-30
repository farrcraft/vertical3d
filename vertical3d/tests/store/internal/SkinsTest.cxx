/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Primitives.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::store::scenes {
namespace {

using v3d::editor::scene::deform::Skinning;
using v3d::editor::scene::deform::Stack;

/**
 * A mesh, which is item 1, with a dual quaternion skin of id 3, whose groups arm and hand follow
 * the joint of id 2, and a group spare that follows nothing. The joint is after the mesh.
 **/
boost::shared_ptr<v3d::editor::scene::Scene> bound() {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::brep::BRep> plane = v3d::brep::plane();
    for (const char* const group : { "arm", "hand", "spare" }) {
        BOOST_REQUIRE(v3d::brep::weight::addGroup(*plane, group).has_value());
    }
    scene->add(item(plane));
    scene->add(boost::make_shared<v3d::editor::scene::item::Joint>());
    // no number of the first is one a decimal writes exactly
    const glm::mat4 matrix(glm::vec4(0.1F, -1.7F, 0.3F, 0.0F), glm::vec4(0.7F, 0.9F, -0.123F, 0.0F), glm::vec4(1e-7F, 2.1F, 0.6F, 0.0F),
        glm::vec4(-3.3F, 1234.567F, 0.2F, 1.0F));
    Stack stack;
    stack.add({ .id = 3, .name = "Skin", .kind = scene->kinds().named("skin"), .skinning = { .method = Skinning::Method::DualQuaternion,
        .binds = { { .group = "hand", .joint = 2, .matrix = matrix }, { .group = "arm", .joint = 2 } } } });
    scene->nextDocumentId(4);
    BOOST_REQUIRE(scene->deformers(scene->items()[0]->id(), stack));
    return scene;
}

/**
 * What the first item's first deformer follows.
 **/
Skinning skinning(const v3d::editor::scene::Scene& scene) {
    return scene.mesh(scene.items().at(0)->id())->deformers().deformers().at(0).skinning;
}

/**
 * Why a document is refused, or nothing when it is read.
 **/
std::string refusal(const Scratch& scratch) {
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    const std::expected<void, v3d::type::Failure> read = store.read(scratch.path(), &scene);
    return read ? std::string() : read.error().reason;
}

/**
 * A skin reads back with its method and its binds, whose matrices are the same to the last bit. A
 * change to it writes its item's row again.
 **/
BOOST_AUTO_TEST_CASE(store_saves_a_skin_test) {
    const Scratch scratch("skins");
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = bound();
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    BOOST_CHECK(skinning(read) == skinning(*scene));
    BOOST_CHECK_EQUAL(skinning(read).binds.size(), 2U);

    Stack stack = scene->mesh(scene->items()[0]->id())->deformers();
    BOOST_REQUIRE(stack.follow(3, { .binds = { { .group = "spare", .joint = 2 } } }));
    BOOST_CHECK(!stack.follow(4, {}));
    BOOST_REQUIRE(scene->deformers(scene->items()[0]->id(), stack));
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(store.written().geometries, 0U);
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    BOOST_CHECK(skinning(read) == skinning(*scene));
}

/**
 * A skin a build saved before it could be bound follows nothing, and the first write to its
 * document gives it the form this build writes.
 **/
BOOST_AUTO_TEST_CASE(store_reads_a_skin_of_version_1_test) {
    const Scratch scratch("skins_version_1");
    v3d::editor::store::Scene writer(logger());
    BOOST_REQUIRE(writer.write(scratch.path(), *bound()).has_value());
    alter(scratch, "UPDATE deformers SET type_version = 1, payload = json_remove(payload, '$.skinning')");

    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    const std::expected<void, v3d::type::Failure> read = store.read(scratch.path(), &scene);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read.has_value() ? std::string() : read.error().reason));
    BOOST_CHECK(skinning(scene) == Skinning());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM deformers WHERE type_version = 2 AND payload ->> '$.skinning.method' = 'linear'"), 1);
    BOOST_CHECK_EQUAL(refusal(scratch), "");
}

/**
 * A skin that follows what the document does not hold is refused, and the reason names it.
 **/
BOOST_AUTO_TEST_CASE(store_refuses_a_damaged_skin_test) {
    struct Damage final {
        const char* said;
        const char* sql;
    };
    const std::vector<Damage> damages = {
        { "deformer 3 of item 1: its payload has no skinning", "json_remove(payload, '$.skinning')" },
        { "its skinning is not an object", "json_set(payload, '$.skinning', 1)" },
        { "its payload has no method", "json_remove(payload, '$.skinning.method')" },
        { "its method is not one this build reads", "json_set(payload, '$.skinning.method', 'mixed')" },
        { "its binds are not a list", "json_set(payload, '$.skinning.binds', 'arm')" },
        { "a bind of it is not an object", "json_set(payload, '$.skinning.binds[1]', 'arm')" },
        { "its payload has no joint", "json_remove(payload, '$.skinning.binds[1].joint')" },
        { "a bind of it is not a weight group, a joint and a matrix", "json_set(payload, '$.skinning.binds[1].joint', 'arm')" },
        { "a bind of it is not a weight group, a joint and a matrix", "json_remove(payload, '$.skinning.binds[0].matrix[11]')" },
        { "it binds the weight group arm to what is not a joint", "json_set(payload, '$.skinning.binds[1].joint', 1)" },
        { "it binds the weight group arm to what is not a joint", "json_set(payload, '$.skinning.binds[1].joint', 9)" },
        { "it binds the weight group 'leg', which its geometry does not have", "json_set(payload, '$.skinning.binds[1].group', 'leg')" },
        { "it binds the weight group hand twice", "json_set(payload, '$.skinning.binds[1].group', 'hand')" },
    };
    v3d::editor::store::Scene store(logger());
    for (const Damage& damage : damages) {
        BOOST_TEST_CONTEXT(damage.sql) {
            const Scratch scratch("skin_damaged");
            BOOST_REQUIRE(store.write(scratch.path(), *bound()).has_value());
            BOOST_REQUIRE_EQUAL(refusal(scratch), "");
            alter(scratch, std::string("UPDATE deformers SET payload = ") + damage.sql);
            const std::string said = refusal(scratch);
            BOOST_CHECK_MESSAGE(said.find(damage.said) != std::string::npos, said);
        }
    }
}

};  // namespace
};  // namespace v3d::editor::store::scenes
