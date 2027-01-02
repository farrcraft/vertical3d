/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/PaintedFile.h>
#include <vertical3d/src/scene/exchange/painted/again/Follow.h>
#include <vertical3d/src/scene/exchange/painted/again/Match.h>
#include <vertical3d/src/scene/exchange/painted/again/Reading.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

namespace again = v3d::editor::scene::exchange::painted::again;
namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace image = v3d::editor::scene::image;
namespace painted = v3d::editor::scene::exchange::painted;
using again::Reading;

/**
 * A figure made from tagged.psd at 10 pixels to a unit, and the layers the file has, which a case
 * changes before it reads them again. The canvas has 48 pixels a side.
 **/
struct Desk {
    Desk() : project(boost::filesystem::temp_directory_path() / "v3d_painted_again") {
        boost::filesystem::remove_all(project);
        const boost::filesystem::path file = boost::filesystem::path(V3D_PAINTED_DATA) / "tagged.psd";
        document = boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(), project);
        BOOST_REQUIRE(document->createFigureFrom(file.string(), "Cat", 10.0F).has_value());
        const auto read = v3d::editor::document::PaintedFile::read(file);
        BOOST_REQUIRE(read.has_value());
        layers = read->layers;
        cat = v3d::editor::scene::item::as<flat::Figure>(document->scene()->named("Cat"));
        BOOST_REQUIRE(cat);
    }

    ~Desk() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    const image::File& record() const {
        return *document->scene()->images().front();
    }

    /**
     * Add a layer in front of the first one of a name. It is 4 pixels by 2, and has the pixels of
     * another.
     **/
    painted::Layer& added(const std::string& behind, const glm::ivec2& corner, const std::string& name) {
        const auto after = std::ranges::find(layers, behind, &painted::Layer::called);
        BOOST_REQUIRE(after != layers.end());
        painted::Layer made;
        made.name = name;
        made.called = name;
        made.frame = { .corner = corner, .size = glm::uvec2(4U, 2U) };
        made.pixels = after->pixels;
        return *layers.insert(after + 1, made);
    }

    Reading read(const glm::uvec2& canvas = glm::uvec2(48U)) const {
        std::vector<again::Match> matches = again::Match::of(record().parts, layers, [](std::size_t /*part*/) { return boost::shared_ptr<v3d::image::Image>(); });
        for (again::Match& each : matches) {
            each.image = "new.png";
        }
        return Reading::of(*document->scene(), record(), canvas, layers, matches);
    }

    /** The setup the figure is to have. **/
    static const flat::Setup& onlyOf(const Reading& reading) {
        BOOST_REQUIRE_EQUAL(reading.figures.size(), 1U);
        const flat::Setup& setup = reading.figures.front().second;
        const auto checked = setup.check();
        BOOST_REQUIRE_MESSAGE(checked.has_value(), (checked ? std::string() : checked.error().reason));
        return setup;
    }

    static std::string orderOf(const flat::Setup& setup) {
        std::string names;
        for (const flat::Slot& slot : setup.slots) {
            names += (names.empty() ? "" : ", ") + slot.name;
        }
        return names;
    }

    figure::Change::Subject subject(const std::string& slot, const std::string& region) const {
        return { .scene = document->scene(), .figure = cat, .slot = slot, .region = region };
    }

    static void run(const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    static image::Layer layerOf(const image::File& file, const std::string& part) {
        const auto found = std::ranges::find(file.parts, part, &image::Part::name);
        return found == file.parts.end() ? image::Layer() : found->layer.value_or(image::Layer());
    }

    /** The id of the part of a name. **/
    std::int64_t partOf(const std::string& name) const {
        return std::ranges::find(record().parts, name, &image::Part::name)->id;
    }

    boost::filesystem::path project;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<flat::Figure> cat;
    std::vector<painted::Layer> layers;
};

const flat::Slot& slotOf(const flat::Setup& setup, const std::string& name) {
    for (const flat::Slot& slot : setup.slots) {
        if (slot.name == name) {
            return slot;
        }
    }
    throw std::runtime_error("there is no slot " + name);
}

/** The attachment of a name in a slot, of the last skin that has one. **/
const flat::Attachment& shownIn(const flat::Setup& setup, const std::string& slot, const std::string& name) {
    const flat::Attachment* found = nullptr;
    for (const flat::Attachment& each : setup.attachments) {
        found = each.slot == slotOf(setup, slot).id && each.name == name ? &each : found;
    }
    if (found == nullptr) {
        throw std::runtime_error("the slot " + slot + " has no " + name);
    }
    return *found;
}

/**
 * Where a region has a pixel of the painting, in its joint's space.
 * @param frame the rectangle of the painting its image covers
 **/
glm::vec2 placeOf(const flat::Region& region, const image::Frame& frame, const glm::vec2& pixel) {
    const glm::vec2 along = (pixel - glm::vec2(frame.corner)) / glm::vec2(frame.size);
    const glm::vec2 from = glm::vec2(along.x - 0.5F, 0.5F - along.y) * region.size * region.scale;
    const float turn = glm::radians(region.rotation);
    return region.translation + glm::vec2((from.x * std::cos(turn)) - (from.y * std::sin(turn)), (from.x * std::sin(turn)) + (from.y * std::cos(turn)));
}

/** The pixel of the painting that each corner of a mesh shows, and where the corner is. **/
std::vector<glm::vec4> cornersOf(const flat::Mesh& mesh, const image::Frame& frame) {
    std::vector<glm::vec4> corners;
    const std::vector<glm::vec2>& uvs = *mesh.geometry->attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
    for (v3d::brep::Index each = 0; each < mesh.geometry->edgeCount(); each++) {
        const glm::vec2 pixel = glm::vec2(frame.corner) + (glm::vec2(uvs[each].x, 1.0F - uvs[each].y) * glm::vec2(frame.size));
        corners.emplace_back(pixel, glm::vec2(mesh.geometry->vertex(mesh.geometry->edge(each)->vertex())->point()));
    }
    return corners;
}

BOOST_AUTO_TEST_SUITE(painted_again_reading_test)

/**
 * A new layer has a slot in front of that of the layer behind it, or behind that of the one in
 * front when there is none behind. Two new ones keep their order.
 **/
BOOST_FIXTURE_TEST_CASE(a_new_layer_has_a_slot_beside_its_neighbour, Desk) {
    added("Coat", glm::ivec2(10, 20), "belt");
    added("belt", glm::ivec2(12, 20), "buckle").blend = flat::Blend::Screen;
    added("Hat", glm::ivec2(30, 2), "feather").visible = false;
    painted::Layer& sky = added("Background", glm::ivec2(0), "sky");
    std::swap(sky, layers.front());
    const Reading made = read();
    BOOST_CHECK_EQUAL(made.added, 4U);
    const flat::Setup& setup = onlyOf(made);
    BOOST_CHECK_EQUAL(orderOf(setup), "sky, Background, Coat, belt, buckle, Cape, torso, Hat, feather, Mouth");
    BOOST_CHECK_EQUAL(slotOf(setup, "belt").shows, "belt");
    BOOST_CHECK(slotOf(setup, "buckle").blend == flat::Blend::Screen);
    BOOST_CHECK_EQUAL(slotOf(setup, "feather").shows, "");
    BOOST_CHECK_EQUAL(made.file.parts.size(), record().parts.size() + 4);
    BOOST_CHECK(std::ranges::find(made.notes, "the layer belt is new. Cat has it in the slot belt, on the joint root") != made.notes.end());
    // the canvas's middle is at the joint, and the belt's at 12, 21
    const flat::Region& belt = std::get<flat::Region>(shownIn(setup, "belt", "belt").shape);
    BOOST_CHECK_LT(glm::distance(belt.translation, glm::vec2(-1.2F, 0.3F)), 1e-5F);
    BOOST_CHECK_LT(glm::distance(belt.size, glm::vec2(0.4F, 0.2F)), 1e-5F);
}

/**
 * A new layer lies on the figure where the painting has it beside its neighbour, wherever the
 * artist put that one, whether a region or a mesh shows it.
 **/
BOOST_FIXTURE_TEST_CASE(a_new_layer_goes_where_its_neighbour_went, Desk) {
    const image::Frame hat = layers[std::ranges::find(layers, "Hat", &painted::Layer::called) - layers.begin()].frame;
    added("Hat", glm::ivec2(30, 2), "feather");
    for (const float up : { 0.5F, -0.5F }) {
        BOOST_TEST_CONTEXT("a scale of " << up) {
            run(figure::placeRegion(subject("Hat", "Hat"),
                { .translation = glm::vec2(3.0F, -1.0F), .rotation = 30.0F, .scale = glm::vec2(2.0F, up) }));
            const flat::Region held = std::get<flat::Region>(shownIn(cat->setup(), "Hat", "Hat").shape);
            const auto check = [&](const flat::Setup& setup) {
                const flat::Region& feather = std::get<flat::Region>(shownIn(setup, "feather", "feather").shape);
                const image::Frame frame{ .corner = glm::ivec2(30, 2), .size = glm::uvec2(4U, 2U) };
                for (const glm::vec2& pixel : { glm::vec2(30.0F, 2.0F), glm::vec2(34.0F, 2.0F), glm::vec2(30.0F, 4.0F) }) {
                    BOOST_CHECK_LT(glm::distance(placeOf(feather, frame, pixel), placeOf(held, hat, pixel)), 1e-4F);
                }
            };
            check(onlyOf(read()));
            if (up < 0.0F) {
                run(figure::makeMesh(subject("Hat", "Hat"), {}));
                check(onlyOf(read()));
            }
        }
    }
}

/**
 * A slot tag puts a new layer in the slot of that name, which keeps what it shows, at the layer's
 * place on that slot's joint. The skin tag gives it a new skin.
 **/
BOOST_FIXTURE_TEST_CASE(the_tags_of_a_new_layer_choose_its_slot_and_skin, Desk) {
    const boost::shared_ptr<flat::Joint> root = v3d::editor::scene::item::as<flat::Joint>(document->scene()->children(cat->id()).front());
    BOOST_REQUIRE(document->createJoint(root, glm::vec2(2.0F, 0.5F)).has_value());
    const boost::shared_ptr<flat::Joint> tip = v3d::editor::scene::item::as<flat::Joint>(document->scene()->selection().front());
    flat::Pose pose = tip->pose();
    pose.rest = { .translation = glm::vec2(2.0F, 0.5F), .rotation = 90.0F };
    tip->pose(pose);
    flat::Setup setup = cat->setup();
    setup.slots.push_back({ .id = document->scene()->nextDocumentId(), .name = "paw", .joint = tip->documentId() });
    document->scene()->nextDocumentId(setup.slots.back().id + 1);
    BOOST_REQUIRE(document->scene()->setup(cat->id(), setup).has_value());

    added("Hat", glm::ivec2(22, 23), "claw").slot = "paw";
    painted::Layer& open = added("Hat", glm::ivec2(0), "Yawn");
    open.slot = "Mouth";
    open.blend = flat::Blend::Additive;
    painted::Layer& hat = added("Closed", glm::ivec2(1), "Hat");
    hat.skin = "winter";
    const Reading made = read();
    const flat::Setup& given = onlyOf(made);
    BOOST_CHECK_EQUAL(orderOf(given), "Background, Coat, Cape, torso, Hat, Mouth, paw");
    // the claw's middle is that of the canvas, seen from the turned joint
    const flat::Region& claw = std::get<flat::Region>(shownIn(given, "paw", "claw").shape);
    BOOST_CHECK_LT(glm::distance(claw.translation, glm::vec2(-0.5F, 2.0F)), 1e-5F);
    BOOST_CHECK_CLOSE(claw.rotation, -90.0F, 1e-3F);
    BOOST_CHECK_EQUAL(slotOf(given, "paw").shows, "claw");
    BOOST_CHECK_EQUAL(slotOf(given, "Mouth").shows, "Closed");
    BOOST_CHECK(slotOf(given, "Mouth").blend == flat::Blend::Normal);
    const flat::Skin* const winter = given.skin("winter");
    BOOST_REQUIRE(winter != nullptr);
    BOOST_CHECK(winter->attachments == std::vector<std::int64_t>{ shownIn(given, "Hat", "Hat").id });
    BOOST_CHECK_EQUAL(given.shown().name, "red");
    for (const char* const note : { "the layer Yawn is in the slot Mouth, which has another blend mode",
        "the layer Yawn does not show, since the slot Mouth shows Closed", "the layer Hat does not show, since the figure wears the skin red" }) {
        BOOST_CHECK_MESSAGE(std::ranges::find(made.notes, note) != made.notes.end(), note);
    }
}

/**
 * A new layer of a name that a slot has gets a slot with a number, and one that is tagged as a mesh
 * is a mesh at its place.
 **/
BOOST_FIXTURE_TEST_CASE(a_new_layer_can_share_a_name_and_be_a_mesh, Desk) {
    painted::Layer coat = *std::ranges::find(layers, "Coat", &painted::Layer::called);
    coat.name = "Coat again";
    coat.frame.corner += glm::ivec2(10, 0);
    layers.insert(std::ranges::find(layers, "Closed", &painted::Layer::called) + 1, coat);
    run(figure::placeRegion(subject("Mouth", "Closed"), { .translation = glm::vec2(0.0F) }));
    const Reading made = read();
    const flat::Setup& setup = onlyOf(made);
    BOOST_CHECK_EQUAL(setup.slots.back().name, "Coat.001");
    const flat::Mesh& first = std::get<flat::Mesh>(shownIn(setup, "Coat", "Coat").shape);
    const flat::Mesh& second = std::get<flat::Mesh>(shownIn(setup, "Coat.001", "Coat.001").shape);
    BOOST_REQUIRE_EQUAL(first.geometry->vertexCount(), second.geometry->vertexCount());
    // the mouth moved to the middle of the canvas, and the coat along with it
    const image::Frame mouth = std::ranges::find(layers, "Closed", &painted::Layer::called)->frame;
    const glm::vec2 middle = glm::vec2(mouth.corner) + (glm::vec2(mouth.size) / 2.0F) - 24.0F;
    const glm::vec2 moved = glm::vec2(1.0F, 0.0F) - (glm::vec2(middle.x, -middle.y) / 10.0F);
    for (v3d::brep::Index each = 0; each < first.geometry->vertexCount(); each++) {
        BOOST_CHECK_LT(glm::distance(glm::vec2(first.geometry->vertex(each)->point()) + moved, glm::vec2(second.geometry->vertex(each)->point())), 1e-4F);
    }
    BOOST_CHECK_EQUAL(made.file.parts.back().name, "Coat.001");
}

/**
 * The figure that shows the most of a file gets its new layers, and one with a layer of it does
 * not. A copy that shows as much gets them too.
 **/
BOOST_FIXTURE_TEST_CASE(the_figures_that_show_the_file_get_its_new_layers, Desk) {
    BOOST_REQUIRE(document->duplicate({ cat }).has_value());
    BOOST_REQUIRE(document->duplicate({ cat }).has_value());
    const boost::shared_ptr<flat::Figure> less = v3d::editor::scene::item::as<flat::Figure>(document->scene()->selection().front());
    flat::Setup setup = less->setup();
    setup.withoutSlots([](const flat::Slot& slot) { return slot.name != "Hat"; });
    BOOST_REQUIRE(document->scene()->setup(less->id(), setup).has_value());
    added("Hat", glm::ivec2(30, 2), "feather");
    const Reading made = read();
    BOOST_REQUIRE_EQUAL(made.figures.size(), 2U);
    BOOST_CHECK(made.figures[0].first != less && made.figures[1].first != less);
    BOOST_CHECK_EQUAL(made.added, 1U);

    BOOST_REQUIRE(document->remove({ made.figures[0].first, made.figures[1].first, less }).has_value());
    const Reading none = read();
    BOOST_CHECK(none.figures.empty());
    BOOST_CHECK_EQUAL(none.notes.back(), "no figure shows the file, so nothing shows its new layers");
}

/**
 * A layer that is gone leaves its part and what shows it, and is said once. One that comes back
 * takes its part again. A tag that hides a layer from the figure makes it missing too.
 **/
BOOST_FIXTURE_TEST_CASE(a_layer_that_is_gone_is_missing_until_it_is_back, Desk) {
    const painted::Layer hat = *std::ranges::find(layers, "Hat", &painted::Layer::called);
    std::erase_if(layers, [](const painted::Layer& each) { return each.called == "Hat"; });
    const Reading made = read(glm::uvec2(50U, 48U));
    BOOST_CHECK(made.figures.empty());
    BOOST_CHECK_EQUAL(made.missing, 1U);
    BOOST_TEST(made.notes == (std::vector<std::string>{
        "the canvas has 50 by 48 pixels, and had 48 by 48. A layer's place is measured from its top left corner",
        "the layer Hat is missing. The part Hat keeps the picture it had" }), boost::test_tools::per_element());
    const image::Layer lost = layerOf(made.file, "Hat");
    BOOST_CHECK(lost.missing);
    BOOST_CHECK(!lost.image.empty() && lost.image != "new.png");

    BOOST_REQUIRE(document->scene()->replace(made.file).has_value());
    const Reading still = read(glm::uvec2(50U, 48U));
    BOOST_CHECK_EQUAL(still.missing, 0U);
    BOOST_CHECK(still.notes.empty());
    layers.push_back(hat);
    const Reading back = read(glm::uvec2(50U, 48U));
    BOOST_CHECK_EQUAL(back.added, 0U);
    BOOST_CHECK(!layerOf(back.file, "Hat").missing);
}

/**
 * When a frame grows, a region that shows it is made larger along its own axes and a mesh gets
 * other UVs, and each pixel of the painting stays where it was. A linked mesh whose image did not
 * grow as its source's did is named, and so is a sequence.
 **/
BOOST_FIXTURE_TEST_CASE(what_shows_a_grown_layer_keeps_its_paint_in_place, Desk) {
    run(figure::placeRegion(subject("Hat", "Hat"), { .translation = glm::vec2(3.0F, -1.0F), .rotation = 30.0F, .scale = glm::vec2(2.0F, -0.5F) }));
    run(figure::linkMesh(subject("Coat", "Coat"), document->project(), { .slot = "Cape", .name = "lining" }));
    flat::Setup setup = cat->setup();
    for (flat::Attachment& each : setup.attachments) {
        if (auto* const linked = std::get_if<flat::LinkedMesh>(&each.shape)) {
            linked->images = { partOf("Hat") };
        } else if (each.name == "Closed") {
            std::get<flat::Region>(each.shape).images.push_back(partOf("Hat"));
        }
    }
    const flat::Setup before = setup;
    const image::Frame hat = std::ranges::find(layers, "Hat", &painted::Layer::called)->frame;
    const image::Frame coat = std::ranges::find(layers, "Coat", &painted::Layer::called)->frame;
    const image::Frame wider{ .corner = hat.corner - glm::ivec2(3, 1), .size = hat.size + glm::uvec2(5U, 8U) };
    const image::Frame longer{ .corner = coat.corner - glm::ivec2(2, 6), .size = coat.size + glm::uvec2(2U, 7U) };
    const std::map<std::int64_t, again::Growth> grown{ { partOf("Hat"), { .before = hat, .after = wider } }, { partOf("Coat"), { .before = coat, .after = longer } } };
    std::vector<std::string> notes;
    again::follow(grown, &setup, &notes);

    const flat::Region& was = std::get<flat::Region>(shownIn(before, "Hat", "Hat").shape);
    const flat::Region& is = std::get<flat::Region>(shownIn(setup, "Hat", "Hat").shape);
    BOOST_CHECK(is.size != was.size);
    BOOST_CHECK(is.scale == was.scale);
    for (const glm::vec2& pixel : { glm::vec2(hat.corner), glm::vec2(0.0F, 7.0F), glm::vec2(40.0F, 9.0F) }) {
        BOOST_CHECK_LT(glm::distance(placeOf(is, wider, pixel), placeOf(was, hat, pixel)), 1e-4F);
    }
    const flat::Mesh& held = std::get<flat::Mesh>(shownIn(before, "Coat", "Coat").shape);
    const flat::Mesh& given = std::get<flat::Mesh>(shownIn(setup, "Coat", "Coat").shape);
    BOOST_CHECK(held.geometry != given.geometry);
    const std::vector<glm::vec4> old = cornersOf(held, coat);
    const std::vector<glm::vec4> now = cornersOf(given, longer);
    BOOST_REQUIRE_EQUAL(old.size(), now.size());
    for (std::size_t each = 0; each < old.size(); each++) {
        BOOST_CHECK_LT(glm::distance(old[each], now[each]), 1e-4F);
    }
    BOOST_CHECK(std::get<flat::Region>(shownIn(before, "Mouth", "Closed").shape) == std::get<flat::Region>(shownIn(setup, "Mouth", "Closed").shape));
    BOOST_TEST(notes == (std::vector<std::string>{ "the region Closed of the slot Mouth stretches an image, since not all the images on its shape grew alike",
        "the linked mesh lining of the slot Cape stretches an image, since not all the images on its shape grew alike" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
