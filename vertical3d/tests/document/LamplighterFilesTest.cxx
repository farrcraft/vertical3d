/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Rig.h>
#include <api/asset/media/Loaders.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/weight/Influence.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/interchange/Imported.h>
#include <api/interchange/usd/Usd.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/material/Library.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/figure/Posed.h>
#include <vertical3d/tests/support/Headless.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace item = v3d::editor::scene::item;
namespace rig = v3d::animation::rig;
using v3d::editor::document::Document;

/** The frame the example renders, on which the lantern is highest. **/
constexpr int HIGHEST = 25;

/**
 * The lamplighter example, run on a project of its own whose renders are small, and read back.
 **/
struct Lamplighter final {
    explicit Lamplighter(const std::string& name) :
        scratch(name),
        figures([this](const std::string& path) { return scratch.project() / path; }, [](const std::string& message) { BOOST_ERROR(message); }) {
        Document made(boost::make_shared<v3d::log::Logger>(), scratch.project());
        made.scene()->renderSettings({ .size = glm::uvec2(96U, 72U), .samples = 2 });
        BOOST_REQUIRE(made.save().has_value());
        boost::filesystem::copy("data/scripts/examples/lamplighter", scratch.project() / "lamplighter", boost::filesystem::copy_options::recursive);
        const v3d::editor::headless::Ran ran = v3d::editor::headless::headlessHere("data/scripts/examples/lamplighter.ts", scratch.project());
        BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
        document = v3d::editor::headless::saved(scratch.project());
        figure = item::as<flat::Figure>(document->scene()->named("Lamplighter"));
        BOOST_REQUIRE(figure);
    }

    /** The attachment a slot shows in a skin, by its place among the figure's skins. **/
    const flat::Attachment& shown(const std::string& slot, std::size_t skin) const {
        const flat::Setup& setup = figure->setup();
        const auto on = std::ranges::find(setup.slots, slot, &flat::Slot::name);
        BOOST_REQUIRE_MESSAGE(on != setup.slots.end(), slot);
        const auto found = std::ranges::find_if(setup.attachments, [&](const flat::Attachment& each) {
            const auto& held = setup.skins.at(skin).attachments;
            return each.slot == on->id && each.name == on->shows && std::ranges::find(held, each.id) != held.end();
        });
        BOOST_REQUIRE_MESSAGE(found != setup.attachments.end(), slot << " shows nothing in skin " << skin);
        return *found;
    }

    /** Have the figure wear a skin, by its place among the skins. **/
    void wear(std::size_t skin) const {
        flat::Setup setup = figure->setup();
        setup.worn = setup.skins.at(skin).id;
        BOOST_REQUIRE(document->scene()->setup(figure->id(), setup).has_value());
    }

    /** The figure on a frame as the views show it, in the skin it wears. **/
    const v3d::editor::view::figure::Posed& posed(int frame) {
        document->scene()->frame(frame);
        const std::vector<v3d::editor::view::figure::Posed>& found = figures.of(*document->scene());
        BOOST_REQUIRE_EQUAL(found.size(), 1U);
        return found.front();
    }

    v3d::editor::headless::Scratch scratch;
    boost::shared_ptr<Document> document;
    boost::shared_ptr<flat::Figure> figure;
    v3d::editor::view::figure::Figures figures;
};

/** The furthest a point of one list is from the one in its place in another as long. **/
float furthest(const std::vector<glm::vec2>& found, const std::vector<glm::vec2>& wanted) {
    BOOST_REQUIRE_EQUAL(found.size(), wanted.size());
    float most = 0.0F;
    for (std::size_t each = 0; each < found.size(); each++) {
        most = std::max(most, glm::distance(found[each], wanted[each]));
    }
    return most;
}

/** The name of an image, whether a rig gives its file or the name it has in a file. **/
std::string imageOf(const rig::Rig& held, const rig::Part& part) {
    return boost::filesystem::path(held.images.at(part.image).texture).stem().string();
}

BOOST_AUTO_TEST_SUITE(lamplighter_files_test)

/**
 * The example makes a figure from its images alone. It has a slot of each blend mode, a sleeve that
 * two joints share the points of, a second skin with a mesh linked to that sleeve, and keys. The
 * project it saves has the whole timeline, though it renders one frame.
 **/
BOOST_AUTO_TEST_CASE(the_lamplighter_example_makes_a_figure) {
    const Lamplighter made("lamplighter_scene");
    const v3d::editor::scene::Scene& scene = *made.document->scene();
    const flat::Setup& setup = made.figure->setup();
    BOOST_CHECK_EQUAL(setup.slots.size(), 11U);
    BOOST_CHECK_EQUAL(scene.images().size(), 13U);
    for (const flat::Blend blend : { flat::Blend::Additive, flat::Blend::Multiply, flat::Blend::Screen }) {
        BOOST_CHECK_EQUAL(std::ranges::count(setup.slots, blend, &flat::Slot::blend), 1);
    }
    BOOST_REQUIRE_EQUAL(setup.skins.size(), 2U);
    BOOST_CHECK_EQUAL(setup.skins[1].name, "winter");
    BOOST_CHECK_EQUAL(setup.skins[1].attachments.size(), 3U);

    const flat::Attachment& sleeve = made.shown("sleeve", 0);
    const flat::Mesh* const mesh = std::get_if<flat::Mesh>(&sleeve.shape);
    BOOST_REQUIRE(mesh);
    BOOST_CHECK_EQUAL(mesh->binds.size(), 2U);
    const auto* const weights = mesh->geometry->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    BOOST_REQUIRE(weights);
    std::size_t shared = 0;
    for (const v3d::brep::weight::Influences& influences : *weights) {
        float sum = 0.0F;
        for (const v3d::brep::weight::Influence& influence : influences) {
            sum += influence.weight;
        }
        BOOST_CHECK_SMALL(sum - 1.0F, 1e-5F);
        shared += influences.size() == 2U ? 1U : 0U;
    }
    BOOST_CHECK_EQUAL(shared, 6U);
    const flat::LinkedMesh* const linked = std::get_if<flat::LinkedMesh>(&made.shown("sleeve", 1).shape);
    BOOST_REQUIRE(linked);
    BOOST_CHECK_EQUAL(linked->source, sleeve.id);

    for (const char* const name : { "Spine", "Head", "Arm", "Forearm", "Lantern", "FarArm" }) {
        const boost::shared_ptr<item::Item> joint = scene.named(name);
        BOOST_REQUIRE_MESSAGE(joint, name);
        BOOST_CHECK_EQUAL(scene.curves(joint->id()).at("rotation").keys().size(), 5U);
    }
    BOOST_CHECK_EQUAL(scene.timeline().start, 1);
    BOOST_CHECK_EQUAL(scene.timeline().end, 49);
    BOOST_CHECK_EQUAL(scene.timeline().frame, HIGHEST);
}

/**
 * The example writes the scene in each format and renders one frame, which shows the figure's coat
 * and its lantern where the views have them.
 **/
BOOST_AUTO_TEST_CASE(the_lamplighter_example_exports_and_renders) {
    Lamplighter made("lamplighter_files");
    const boost::filesystem::path project = made.scratch.project();
    BOOST_CHECK(boost::filesystem::exists(project / "lamplighter.rib"));
    const v3d::interchange::Read stage =
        v3d::interchange::usd::read((project / "lamplighter.usda").string(), v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory);
    BOOST_REQUIRE_MESSAGE(stage, (stage ? std::string() : stage.error().describe()));
    // a mesh for each slot, the ground, the wall and the crate
    BOOST_CHECK_EQUAL(stage->scene.meshes.size(), 14U);

    std::vector<boost::filesystem::path> pictures;
    for (const boost::filesystem::directory_entry& each : boost::filesystem::recursive_directory_iterator(project / "renders")) {
        if (each.path().extension() == ".png") {
            pictures.push_back(each.path());
        }
    }
    BOOST_REQUIRE_EQUAL(pictures.size(), 1U);
    BOOST_CHECK(pictures.front().string().ends_with(".0025.png"));
    const v3d::image::Decoded picture = v3d::image::Factory().read(pictures.front().string());
    BOOST_REQUIRE(picture.has_value());

    const v3d::editor::scene::Scene& scene = *made.document->scene();
    const boost::shared_ptr<item::Camera> shot = item::as<item::Camera>(scene.named("Shot"));
    BOOST_REQUIRE(shot);
    const v3d::type::camera::Camera camera = v3d::editor::render::shotCamera(
        v3d::editor::render::shotFrom(scene.evaluate(), shot, v3d::type::camera::Profile("view")), scene.renderSettings());
    const v3d::editor::view::figure::Posed& posed = made.posed(HIGHEST);
    // the colour the picture has inside the part a slot shows, a little off its middle
    const auto at = [&](const std::string& slot) {
        const auto part = std::ranges::find_if(posed.parts, [&](const rig::Part& each) { return posed.rig->rig.slots[each.slot].name == slot; });
        BOOST_REQUIRE_MESSAGE(part != posed.parts.end(), slot);
        const glm::vec2 inside = glm::mix(part->positions[0], part->positions[2], 0.4F);
        int viewport[4] = { 0, 0, static_cast<int>((*picture)->width()), static_cast<int>((*picture)->height()) };
        const glm::ivec2 place(camera.project(glm::vec3(posed.world * glm::vec4(inside, 0.0F, 1.0F)), viewport));
        BOOST_REQUIRE(place.x >= 0 && place.y >= 0 && place.x < viewport[2] && place.y < viewport[3]);
        const std::size_t pixel = (static_cast<std::size_t>(place.y) * (*picture)->width()) + static_cast<std::size_t>(place.x);
        const unsigned char* const colour = (*picture)->data() + (pixel * ((*picture)->bpp() / 8U));
        return glm::ivec3(colour[0], colour[1], colour[2]);
    };
    const glm::ivec3 coat = at("coat");
    BOOST_CHECK_MESSAGE(coat.g > 2 * coat.r && coat.b > 2 * coat.r, "the coat is " << coat.r << ", " << coat.g << ", " << coat.b);
    const glm::ivec3 lantern = at("lantern");
    BOOST_CHECK_MESSAGE(lantern.r > lantern.g && lantern.g > lantern.b && lantern.r > 150, "the lantern is " << lantern.r << ", " << lantern.g << ", " << lantern.b);
}

/**
 * A game that loads the example's glTF export plays the figure the editor draws. On each frame and
 * in both skins, it has the same parts in the same order, with the same colours, images and points.
 **/
BOOST_AUTO_TEST_CASE(a_game_plays_the_figure_the_views_draw) {
    Lamplighter made("lamplighter_game");
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager manager(made.scratch.project().string(), logger);
    v3d::asset::media::registerLoaders(manager, logger);
    const boost::shared_ptr<v3d::asset::media::kind::Rig> loaded = manager.load<v3d::asset::media::kind::Rig>("lamplighter.glb").value_or(nullptr);
    BOOST_REQUIRE(loaded);
    BOOST_REQUIRE_EQUAL(loaded->figures().size(), 1U);
    const rig::Rig& game = *loaded->figures().front().rig;
    BOOST_REQUIRE_EQUAL(loaded->figures().front().clips.size(), 1U);
    const rig::Clip& clip = loaded->figures().front().clips.front();
    BOOST_REQUIRE_EQUAL(game.skins.size(), 2U);

    const float rate = made.document->scene()->timeline().rate;
    std::vector<rig::Part> parts;
    for (const int frame : { 1, 7, 13, 20, HIGHEST, 31, 40, 49 }) {
        for (std::size_t skin = 0; skin < game.skins.size(); skin++) {
            BOOST_TEST_CONTEXT("frame " << frame << " in skin " << game.skins[skin].name) {
                rig::Pose pose = rig::rest(game);
                rig::sample(game, clip, static_cast<float>(frame) / rate, &pose);
                rig::parts(game, pose, skin, &parts);
                made.wear(skin);
                const v3d::editor::view::figure::Posed& view = made.posed(frame);
                BOOST_REQUIRE_EQUAL(parts.size(), 11U);
                BOOST_REQUIRE_EQUAL(view.parts.size(), parts.size());
                for (std::size_t each = 0; each < parts.size(); each++) {
                    const rig::Part& played = parts[each];
                    const rig::Part& drawn = view.parts[each];
                    BOOST_TEST_CONTEXT(game.slots[played.slot].name) {
                        BOOST_CHECK_EQUAL(game.slots[played.slot].name, view.rig->rig.slots[drawn.slot].name);
                        BOOST_CHECK_EQUAL(imageOf(game, played), imageOf(view.rig->rig, drawn));
                        BOOST_CHECK(played.blend == drawn.blend);
                        BOOST_CHECK(played.indices == drawn.indices);
                        BOOST_CHECK_SMALL(glm::distance(played.colour, drawn.colour), 1e-5F);
                        BOOST_CHECK_SMALL(furthest(played.uvs, drawn.uvs), 1e-5F);
                        BOOST_CHECK_SMALL(furthest(played.positions, drawn.positions), 2e-5F);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
