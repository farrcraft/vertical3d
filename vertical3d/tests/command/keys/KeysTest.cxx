/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <vertical3d/src/command/Keys.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

/**
 * A scene holding one mesh with two curves: translation.x keyed on frames 1 and 10, and
 * scale.x keyed on frame 10 alone.
 **/
struct Keyed final {
    Keyed() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        mesh(boost::make_shared<v3d::editor::scene::item::Mesh>(boost::make_shared<v3d::brep::BRep>())) {
        scene->add(mesh);
        v3d::animation::Curve moving;
        moving.set(1.0F, 0.0F);
        moving.set(10.0F, 5.0F);
        v3d::animation::Curve growing;
        growing.set(10.0F, 2.0F);
        scene->curve(mesh->id(), "translation.x", moving);
        scene->curve(mesh->id(), "scale.x", growing);
    }

    /**
     * @return how a curve leaves each of its keys, in frame order
     **/
    std::vector<v3d::animation::Curve::Interpolation> interpolations(const char* path) const {
        std::vector<v3d::animation::Curve::Interpolation> found;
        for (const v3d::animation::Curve::Key& key : scene->curves(mesh->id()).at(path).keys()) {
            found.push_back(key.interpolation);
        }
        return found;
    }

    std::vector<float> frames(const char* path) const {
        std::vector<float> found;
        for (const v3d::animation::Curve::Key& key : scene->curves(mesh->id()).at(path).keys()) {
            found.push_back(key.frame);
        }
        return found;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh;
};

BOOST_AUTO_TEST_CASE(keys_move_test) {
    const Keyed keyed;
    const v3d::editor::scene::Curves before = keyed.scene->curves(keyed.mesh->id());

    // a key on frame 10 moves on every curve of its item, keeping its values
    const boost::shared_ptr<v3d::editor::command::Keys> command =
        v3d::editor::command::Keys::shift(keyed.scene, { { .item = keyed.mesh->id(), .frame = 10.0F } }, 3.0F);
    BOOST_CHECK(!command->empty());
    BOOST_CHECK_EQUAL(command->count(), 1U);
    BOOST_CHECK_EQUAL(command->name(), "move keys");
    command->redo();
    BOOST_CHECK(keyed.frames("translation.x") == std::vector<float>({ 1.0F, 13.0F }));
    BOOST_CHECK(keyed.frames("scale.x") == std::vector<float>({ 13.0F }));
    BOOST_CHECK_EQUAL(keyed.scene->curves(keyed.mesh->id()).at("scale.x").keys()[0].value, 2.0F);

    command->undo();
    BOOST_CHECK(keyed.scene->curves(keyed.mesh->id()) == before);
}

BOOST_AUTO_TEST_CASE(keys_remove_test) {
    const Keyed keyed;

    // a key on frame 10 goes from every curve, and a curve left with none goes too
    const boost::shared_ptr<v3d::editor::command::Keys> command =
        v3d::editor::command::Keys::remove(keyed.scene, { { .item = keyed.mesh->id(), .frame = 10.0F } });
    BOOST_CHECK_EQUAL(command->name(), "delete keys");
    command->redo();
    BOOST_CHECK(keyed.frames("translation.x") == std::vector<float>({ 1.0F }));
    BOOST_CHECK(!keyed.scene->curves(keyed.mesh->id()).contains("scale.x"));

    command->undo();
    BOOST_CHECK(keyed.frames("scale.x") == std::vector<float>({ 10.0F }));
    BOOST_CHECK(keyed.frames("translation.x") == std::vector<float>({ 1.0F, 10.0F }));
}

BOOST_AUTO_TEST_CASE(keys_replace_test) {
    const Keyed keyed;
    v3d::animation::Curve reshaped = keyed.scene->curves(keyed.mesh->id()).at("translation.x");
    reshaped.set(10.0F, 8.0F);
    reshaped.slopes(1.0F, { .in = 0.5F, .out = 0.5F });

    // the one curve takes the new keys, and the others are left alone
    const boost::shared_ptr<v3d::editor::command::Keys> command =
        v3d::editor::command::Keys::replace(keyed.scene, keyed.mesh->id(), "translation.x", reshaped);
    BOOST_CHECK_EQUAL(command->name(), "edit curve");
    BOOST_CHECK(!command->empty());
    command->redo();
    BOOST_CHECK(keyed.scene->curves(keyed.mesh->id()).at("translation.x") == reshaped);
    BOOST_CHECK(keyed.frames("scale.x") == std::vector<float>({ 10.0F }));

    command->undo();
    BOOST_CHECK_EQUAL(keyed.scene->curves(keyed.mesh->id()).at("translation.x").keys()[1].value, 5.0F);

    // the same curve, a path with no curve, or an item the scene does not hold changes nothing
    BOOST_CHECK(v3d::editor::command::Keys::replace(keyed.scene, keyed.mesh->id(), "translation.x",
        keyed.scene->curves(keyed.mesh->id()).at("translation.x"))->empty());
    BOOST_CHECK(v3d::editor::command::Keys::replace(keyed.scene, keyed.mesh->id(), "translation.y", reshaped)->empty());
    BOOST_CHECK(v3d::editor::command::Keys::replace(keyed.scene, 99, "translation.x", reshaped)->empty());
}

BOOST_AUTO_TEST_CASE(keys_interpolate_test) {
    using Interpolation = v3d::animation::Curve::Interpolation;
    const Keyed keyed;
    const v3d::editor::scene::Curves before = keyed.scene->curves(keyed.mesh->id());

    // each interpolation is given to the one key named, which keeps its value and slopes
    std::vector<boost::shared_ptr<v3d::editor::command::Keys>> done;
    for (const Interpolation each : { Interpolation::Step, Interpolation::Linear, Interpolation::Bezier }) {
        const v3d::animation::Curve::Key held = keyed.scene->curves(keyed.mesh->id()).at("translation.x").keys()[0];
        const boost::shared_ptr<v3d::editor::command::Keys> command = v3d::editor::command::Keys::interpolate(keyed.scene,
            { { .item = keyed.mesh->id(), .path = "translation.x", .frame = 1.0F } }, each);
        BOOST_CHECK_EQUAL(command->name(), "interpolation");
        BOOST_CHECK_EQUAL(command->count(), 1U);
        // Bezier is a change only after another, since every key starts as one
        BOOST_REQUIRE(!command->empty());
        command->redo();
        done.push_back(command);
        BOOST_CHECK(keyed.interpolations("translation.x") == std::vector<Interpolation>({ each, Interpolation::Bezier }));
        const v3d::animation::Curve::Key now = keyed.scene->curves(keyed.mesh->id()).at("translation.x").keys()[0];
        BOOST_CHECK_EQUAL(now.value, held.value);
        BOOST_CHECK_EQUAL(now.out, held.out);
        BOOST_CHECK(keyed.interpolations("scale.x") == std::vector<Interpolation>({ Interpolation::Bezier }));
    }

    // undone in turn, each gives back the one before, and redone each gives back its own
    done[2]->undo();
    BOOST_CHECK(keyed.interpolations("translation.x")[0] == Interpolation::Linear);
    done[1]->undo();
    BOOST_CHECK(keyed.interpolations("translation.x")[0] == Interpolation::Step);
    done[0]->undo();
    BOOST_CHECK(keyed.scene->curves(keyed.mesh->id()) == before);
    done[0]->redo();
    BOOST_CHECK(keyed.interpolations("translation.x")[0] == Interpolation::Step);

    // a key with no path is every key its item has on the frame
    const boost::shared_ptr<v3d::editor::command::Keys> every = v3d::editor::command::Keys::interpolate(keyed.scene,
        { { .item = keyed.mesh->id(), .frame = 10.0F } }, Interpolation::Linear);
    BOOST_CHECK_EQUAL(every->count(), 1U);
    every->redo();
    BOOST_CHECK(keyed.interpolations("translation.x") == std::vector<Interpolation>({ Interpolation::Step, Interpolation::Linear }));
    BOOST_CHECK(keyed.interpolations("scale.x") == std::vector<Interpolation>({ Interpolation::Linear }));
    every->undo();
    BOOST_CHECK(keyed.interpolations("scale.x") == std::vector<Interpolation>({ Interpolation::Bezier }));

    // a key no curve has is not counted, and keys with the interpolation already change nothing
    const boost::shared_ptr<v3d::editor::command::Keys> missing = v3d::editor::command::Keys::interpolate(keyed.scene,
        { { .item = keyed.mesh->id(), .frame = 5.0F }, { .item = keyed.mesh->id(), .path = "scale.x", .frame = 1.0F }, { .item = 99, .frame = 1.0F } },
        Interpolation::Step);
    BOOST_CHECK_EQUAL(missing->count(), 0U);
    BOOST_CHECK(missing->empty());
    BOOST_CHECK(v3d::editor::command::Keys::interpolate(keyed.scene, { { .item = keyed.mesh->id(), .frame = 10.0F } }, Interpolation::Bezier)->empty());
}

BOOST_AUTO_TEST_CASE(keys_interpolation_names_test) {
    // each interpolation has a name a script gives, which gives it back
    for (const v3d::animation::Curve::Interpolation each : v3d::editor::command::INTERPOLATIONS) {
        BOOST_CHECK(v3d::editor::command::interpolationNamed(v3d::editor::command::name(each)) == std::optional(each));
    }
    BOOST_CHECK_EQUAL(std::string(v3d::editor::command::name(v3d::animation::Curve::Interpolation::Bezier)), "bezier");
    BOOST_CHECK(!v3d::editor::command::interpolationNamed("Bezier"));
    BOOST_CHECK(!v3d::editor::command::interpolationNamed(""));
}

BOOST_AUTO_TEST_CASE(keys_nothing_test) {
    const Keyed keyed;

    // a frame with no keys, or an item the scene does not hold, gives nothing to change
    BOOST_CHECK(v3d::editor::command::Keys::shift(keyed.scene, { { .item = keyed.mesh->id(), .frame = 4.0F } }, 1.0F)->empty());
    BOOST_CHECK(v3d::editor::command::Keys::remove(keyed.scene, { { .item = 99, .frame = 1.0F } })->empty());
    BOOST_CHECK_EQUAL(v3d::editor::command::Keys::remove(keyed.scene, {})->count(), 0U);
}

};  // namespace
