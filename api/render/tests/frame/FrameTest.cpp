/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <boost/make_shared.hpp>

using v3d::render::realtime::frame::Frame;
using Node = v3d::render::realtime::frame::Frame::Node;

namespace {

// stand-ins for targets. The ordering compares only their addresses. The values differ so that
// the compiler cannot merge the two into one address
const int sceneTarget = 1;
const int shadowTarget = 2;

Node node(const void* writes, const std::vector<const void*>& reads = {}) {
    Node made;
    made.writes = writes;
    made.reads = reads;
    return made;
}

BOOST_AUTO_TEST_SUITE(frame_test)

/**
 * A frame starts with no passes. The engine adds the pass it draws through.
 **/
BOOST_AUTO_TEST_CASE(frame_starts_empty) {
    const v3d::render::realtime::frame::Frame frame;

    BOOST_CHECK_EQUAL(frame.passes().size(), 0);
}

/**
 * Asking for a pass by name twice gives the same pass rather than a second one, so several
 * parts of an app can submit into one pass without co-ordinating.
 **/
BOOST_AUTO_TEST_CASE(passes_are_created_once_and_kept_in_order) {
    v3d::render::realtime::frame::Frame frame;

    const boost::shared_ptr<v3d::render::realtime::frame::Pass> scene = frame.pass("scene");
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> overlay = frame.pass("overlay");
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> again = frame.pass("scene");

    BOOST_CHECK_EQUAL(frame.passes().size(), 2);
    BOOST_CHECK(scene == again);
    BOOST_CHECK_EQUAL(frame.passes()[0]->name(), "scene");
    BOOST_CHECK_EQUAL(frame.passes()[1]->name(), "overlay");
}

/**
 * A removed pass is no longer in the frame, and the others keep their order.
 **/
BOOST_AUTO_TEST_CASE(a_removed_pass_leaves_the_frame) {
    v3d::render::realtime::frame::Frame frame;
    frame.pass("left");
    frame.pass("right");
    frame.pass("ui");

    BOOST_CHECK(frame.remove("right"));

    BOOST_REQUIRE_EQUAL(frame.passes().size(), 2);
    BOOST_CHECK_EQUAL(frame.passes()[0]->name(), "left");
    BOOST_CHECK_EQUAL(frame.passes()[1]->name(), "ui");
}

/**
 * Removing a name the frame does not hold changes nothing.
 **/
BOOST_AUTO_TEST_CASE(removing_an_unknown_pass_changes_nothing) {
    v3d::render::realtime::frame::Frame frame;
    frame.pass("scene");

    BOOST_CHECK(!frame.remove("missing"));
    BOOST_CHECK_EQUAL(frame.passes().size(), 1);
}

/**
 * Asking for a removed name again makes a new pass at the end, so a pass can be moved last.
 **/
BOOST_AUTO_TEST_CASE(a_pass_asked_for_after_removal_is_new_and_last) {
    v3d::render::realtime::frame::Frame frame;
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> first = frame.pass("ui");
    first->keepColour();
    frame.pass("view");

    frame.remove("ui");
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> again = frame.pass("ui");

    BOOST_CHECK(again != first);
    BOOST_CHECK(again->clears());
    BOOST_REQUIRE_EQUAL(frame.passes().size(), 2);
    BOOST_CHECK_EQUAL(frame.passes()[1]->name(), "ui");
}

/**
 * A pass clears by default, so a frame whose first pass was never configured still starts
 * from a known image rather than from whatever was last presented.
 **/
BOOST_AUTO_TEST_CASE(a_pass_clears_by_default) {
    v3d::render::realtime::frame::Pass pass("colour");

    BOOST_CHECK(pass.clears());
    BOOST_CHECK(!pass.depth());

    pass.keepColour();
    BOOST_CHECK(!pass.clears());

    pass.clearColour(glm::vec4(1.0F, 0.0F, 0.0F, 1.0F));
    BOOST_CHECK(pass.clears());
    BOOST_CHECK_EQUAL(pass.clearColour().r, 1.0F);
}

/**
 * Items come back in submission order. A pass sorts only when it is configured to, so an
 * unsorted pass never reorders its items.
 **/
BOOST_AUTO_TEST_CASE(items_keep_submission_order) {
    v3d::render::realtime::frame::Pass pass("colour");

    v3d::render::realtime::frame::DrawItem first;
    first.key.layer = 5;
    first.vertices = 6;
    pass.submit(first);

    v3d::render::realtime::frame::DrawItem second;
    second.key.layer = 1;
    second.vertices = 3;
    pass.submit(second);

    BOOST_REQUIRE_EQUAL(pass.items().size(), 2);
    BOOST_CHECK_EQUAL(pass.items()[0].key.layer, 5);
    BOOST_CHECK_EQUAL(pass.items()[1].key.layer, 1);
}

/**
 * Resetting a frame empties the queues but keeps the passes and how they were configured,
 * because the engine builds them once and draws with them every frame after that.
 **/
BOOST_AUTO_TEST_CASE(reset_empties_the_queues_and_keeps_the_passes) {
    v3d::render::realtime::frame::Frame frame;

    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = frame.pass("colour");
    pass->clearColour(glm::vec4(0.0F, 1.0F, 0.0F, 1.0F));
    pass->submit(v3d::render::realtime::frame::DrawItem());
    pass->submit(v3d::render::realtime::frame::DrawItem());

    BOOST_CHECK_EQUAL(pass->items().size(), 2);

    frame.reset();

    BOOST_CHECK_EQUAL(frame.passes().size(), 1);
    BOOST_CHECK_EQUAL(pass->items().size(), 0);
    BOOST_CHECK_EQUAL(pass->clearColour().g, 1.0F);
}

/**
 * The scene set a pass names is per frame, since it was allocated for one frame in flight, so a
 * reset drops it along with the items.
 **/
BOOST_AUTO_TEST_CASE(reset_drops_the_scene_set) {
    v3d::render::realtime::frame::Pass pass("lit");
    int placeholder = 0;
    pass.scene(reinterpret_cast<VkDescriptorSet>(&placeholder));

    pass.reset();

    BOOST_CHECK(pass.scene() == VK_NULL_HANDLE);
}

/**
 * A draw item defaults to one instance, since every draw is at least that.
 **/
BOOST_AUTO_TEST_CASE(a_draw_item_defaults_to_one_instance) {
    const v3d::render::realtime::frame::DrawItem item;

    BOOST_CHECK_EQUAL(item.instances, 1);
    BOOST_CHECK_EQUAL(item.vertices, 0);
    BOOST_CHECK(!item.pipeline.valid());
    BOOST_CHECK(!item.material.valid());
    BOOST_CHECK(!item.record);
}

/**
 * A pass draws through the identity until an app gives it a camera. A 2D pass needs nothing
 * more, because a canvas carries its own projection in a push constant and reads nothing at set 0.
 **/
BOOST_AUTO_TEST_CASE(a_pass_has_an_identity_camera_until_it_is_given_one) {
    v3d::render::realtime::frame::Pass pass("scene");

    BOOST_CHECK_EQUAL(pass.view()[3][3], 1.0F);
    BOOST_CHECK_EQUAL(pass.view()[3][0], 0.0F);
    BOOST_CHECK_EQUAL(pass.projection()[3][0], 0.0F);

    glm::mat4 view(1.0F);
    view[3][0] = 4.0F;
    glm::mat4 projection(1.0F);
    projection[3][1] = 7.0F;
    pass.camera(view, projection);

    BOOST_CHECK_EQUAL(pass.view()[3][0], 4.0F);
    BOOST_CHECK_EQUAL(pass.projection()[3][1], 7.0F);
}

/**
 * A pass records in submission order unless it is configured to sort. 2D content is drawn in
 * painter's order, and the key groups by pipeline and material within a layer. Sorting a
 * canvas's batches would therefore put a panel over the text drawn on it.
 **/
BOOST_AUTO_TEST_CASE(a_pass_records_in_submission_order_by_default) {
    v3d::render::realtime::frame::Pass pass("overlay");

    v3d::render::realtime::frame::DrawItem panel;
    panel.material = v3d::render::realtime::resource::MaterialHandle(9);
    panel.vertices = 6;
    pass.submit(panel);

    v3d::render::realtime::frame::DrawItem text;
    text.material = v3d::render::realtime::resource::MaterialHandle(2);
    text.vertices = 12;
    pass.submit(text);

    BOOST_CHECK(!pass.sorts());

    std::vector<const v3d::render::realtime::frame::DrawItem*> ordered;
    pass.ordered(&ordered);

    BOOST_REQUIRE_EQUAL(ordered.size(), 2);
    BOOST_CHECK_EQUAL(ordered[0]->key.material, 9);
    BOOST_CHECK_EQUAL(ordered[1]->key.material, 2);
}

/**
 * A sorted pass hands the recorder its items grouped by the key: layer first, then pipeline,
 * then material. The recorder can then skip rebinding between adjacent items.
 **/
BOOST_AUTO_TEST_CASE(a_sorted_pass_records_in_key_order) {
    v3d::render::realtime::frame::Pass pass("scene");
    pass.sort(true);

    v3d::render::realtime::frame::DrawItem overlay;
    overlay.key.layer = 1;
    overlay.pipeline = v3d::render::realtime::resource::PipelineHandle(0);
    pass.submit(overlay);

    v3d::render::realtime::frame::DrawItem second;
    second.key.layer = 0;
    second.pipeline = v3d::render::realtime::resource::PipelineHandle(3);
    second.material = v3d::render::realtime::resource::MaterialHandle(1);
    pass.submit(second);

    v3d::render::realtime::frame::DrawItem first;
    first.key.layer = 0;
    first.pipeline = v3d::render::realtime::resource::PipelineHandle(3);
    first.material = v3d::render::realtime::resource::MaterialHandle(0);
    pass.submit(first);

    BOOST_CHECK(pass.sorts());

    std::vector<const v3d::render::realtime::frame::DrawItem*> ordered;
    pass.ordered(&ordered);

    BOOST_REQUIRE_EQUAL(ordered.size(), 3);
    BOOST_CHECK_EQUAL(ordered[0]->key.material, 0);
    BOOST_CHECK_EQUAL(ordered[1]->key.material, 1);
    BOOST_CHECK_EQUAL(ordered[2]->key.layer, 1);
}

/**
 * Equal keys keep the order they were submitted in. A run of quads sharing a pipeline and a
 * material depends on it. They differ only in where they are on the screen, and the later one
 * stays on top.
 **/
BOOST_AUTO_TEST_CASE(sorting_a_pass_is_stable) {
    v3d::render::realtime::frame::Pass pass("scene");
    pass.sort(true);

    for (uint32_t index = 0; index < 4; index++) {
        v3d::render::realtime::frame::DrawItem item;
        item.firstIndex = index;
        pass.submit(item);
    }

    std::vector<const v3d::render::realtime::frame::DrawItem*> ordered;
    pass.ordered(&ordered);

    BOOST_REQUIRE_EQUAL(ordered.size(), 4);
    for (uint32_t index = 0; index < 4; index++) {
        BOOST_CHECK_EQUAL(ordered[index]->firstIndex, index);
    }
}

/**
 * Sorting is per pass, so an app can hold a sorted scene pass and an unsorted ui pass in one
 * frame, as a game that draws an overlay over a 3D world does.
 **/
BOOST_AUTO_TEST_CASE(sorting_is_configured_per_pass) {
    v3d::render::realtime::frame::Frame frame;

    const boost::shared_ptr<v3d::render::realtime::frame::Pass> scene = frame.pass("scene");
    scene->depth(true);
    scene->sort(true);

    const boost::shared_ptr<v3d::render::realtime::frame::Pass> overlay = frame.pass("overlay");

    BOOST_CHECK(scene->depth());
    BOOST_CHECK(scene->sorts());
    BOOST_CHECK(!overlay->depth());
    BOOST_CHECK(!overlay->sorts());
}

/**
 * A pass reading a target is recorded after the pass drawing into it, even when the reader was
 * created first. WindowRenderer's colour pass is such a reader, and WindowRenderer creates it
 * before an app adds any pass.
 **/
BOOST_AUTO_TEST_CASE(a_reader_is_recorded_after_a_writer_created_later) {
    const std::vector<Node> nodes{node(nullptr, {&sceneTarget}), node(&sceneTarget)};
    BOOST_CHECK(Frame::order(nodes) == (std::vector<std::size_t>{1, 0}));
}

/**
 * Passes that no read orders keep the order they were created in. Passes into one target
 * keep it whatever else moves. An overlay created after the colour pass still draws over it
 * once the scene the colour pass reads has been moved in front of both.
 **/
BOOST_AUTO_TEST_CASE(passes_the_reads_do_not_order_keep_their_order) {
    const std::vector<Node> independent{node(&sceneTarget), node(&shadowTarget), node(nullptr)};
    BOOST_CHECK(Frame::order(independent) == (std::vector<std::size_t>{0, 1, 2}));

    // colour reads the scene, the overlay draws over colour, and the scene comes last
    const std::vector<Node> overlay{node(nullptr, {&sceneTarget}), node(nullptr), node(&sceneTarget)};
    BOOST_CHECK(Frame::order(overlay) == (std::vector<std::size_t>{2, 0, 1}));
}

/**
 * A chain of three: the shadow is drawn before the scene that reads it, and the scene before
 * the grade that reads that, whatever order they were made in.
 **/
BOOST_AUTO_TEST_CASE(a_chain_is_recorded_in_the_order_it_reads) {
    const std::vector<Node> nodes{node(nullptr, {&sceneTarget}), node(&sceneTarget, {&shadowTarget}), node(&shadowTarget)};
    BOOST_CHECK(Frame::order(nodes) == (std::vector<std::size_t>{2, 1, 0}));
}

/**
 * A pass reading the target it draws into is reading that target's previous frame, so it waits
 * for no other pass drawing into it, and passes into the target keep their order.
 **/
BOOST_AUTO_TEST_CASE(reading_your_own_target_orders_nothing) {
    const std::vector<Node> nodes{node(&sceneTarget, {&sceneTarget}), node(&sceneTarget)};
    BOOST_CHECK(Frame::order(nodes) == (std::vector<std::size_t>{0, 1}));
}

/**
 * Two passes that each read what the other draws have no valid order, so ordering them throws
 * rather than recording a pass that reads a target nothing has drawn into yet.
 **/
BOOST_AUTO_TEST_CASE(a_cycle_throws) {
    const std::vector<Node> nodes{node(&sceneTarget, {&shadowTarget}), node(&shadowTarget, {&sceneTarget})};
    BOOST_CHECK_THROW(Frame::order(nodes), std::runtime_error);
}

/**
 * ordered() is order() over the frame's passes, and an empty target is nothing to read.
 **/
BOOST_AUTO_TEST_CASE(a_frame_with_no_reads_records_as_created) {
    Frame frame;
    frame.pass("first");
    frame.pass("second");
    frame.pass("second")->reads(boost::shared_ptr<v3d::render::realtime::frame::RenderTarget>());

    const std::vector<boost::shared_ptr<v3d::render::realtime::frame::Pass>> ordered = frame.ordered();
    BOOST_REQUIRE_EQUAL(ordered.size(), 2U);
    BOOST_CHECK_EQUAL(ordered[0]->name(), "first");
    BOOST_CHECK_EQUAL(ordered[1]->name(), "second");
    BOOST_CHECK(frame.pass("second")->reads().empty());
}

/**
 * The key groups by what an item binds, so a pass reads the pipeline and material from the
 * handles. A caller who set the key's fields otherwise, or not at all, sorts the same. A slot
 * past sixteen bits groups at the end rather than wrapping to the front.
 **/
BOOST_AUTO_TEST_CASE(a_pass_keys_an_item_by_what_it_binds) {
    v3d::render::realtime::frame::Pass pass("scene");

    v3d::render::realtime::frame::DrawItem told;
    told.pipeline = v3d::render::realtime::resource::PipelineHandle(4);
    told.material = v3d::render::realtime::resource::MaterialHandle(7);
    told.key.pipeline = 1;
    told.key.material = 1;
    pass.submit(told);

    v3d::render::realtime::frame::DrawItem far;
    far.material = v3d::render::realtime::resource::MaterialHandle(0x10001);
    pass.submit(far);

    BOOST_CHECK_EQUAL(pass.items()[0].key.pipeline, 4);
    BOOST_CHECK_EQUAL(pass.items()[0].key.material, 7);
    BOOST_CHECK_EQUAL(pass.items()[1].key.material, 0xFFFF);
    BOOST_CHECK_EQUAL(pass.items()[1].key.pipeline, 0xFFFF);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
