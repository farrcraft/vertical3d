/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Primitives.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/requests/PointsPolygons.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Description.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/render/Delegate.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/render/RIBExportVisitor.h>
#include <vertical3d/src/render/SceneTranslator.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/figure/Paint.h>
#include <vertical3d/src/scene/figure/Pictures.h>
#include <vertical3d/src/scene/figure/Rendered.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/CutOut.h>
#include <vertical3d/tests/support/Headless.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_precision.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace item = v3d::editor::scene::item;
namespace moya = v3d::moya::scene;
namespace render = v3d::editor::render;
using v3d::editor::scene::figure::Paint;
using v3d::editor::scene::figure::Pictures;
using v3d::editor::scene::figure::Rendered;
using v3d::editor::test::CutOut;
using v3d::editor::test::half;
using v3d::editor::test::plain;

constexpr glm::u8vec4 RED(220U, 40U, 30U, 255U);
constexpr glm::u8vec4 GREEN(30U, 180U, 60U, 255U);
constexpr glm::u8vec4 BLUE(20U, 40U, 220U, 255U);

/**
 * A figure of a red body, a green arm before it whose image is half clear, and a blue hand before
 * both. The arm and the hand are on a joint that is turned. A scene camera looks along -z at it.
 **/
struct Puppet : CutOut {
    explicit Puppet(const std::string& name) :
        CutOut(name),
        arm(joint("arm", root)),
        pictures([this](const std::string& path) { return (project / path).generic_string(); }) {
        image("body.png", plain(RED));
        image("arm.png", half(GREEN));
        image("hand.png", plain(BLUE));
        arm->pose({ .own = { .translation = glm::vec2(0.4F, 0.3F), .rotation = 30.0F } });
        slot("body", *root, "body.png", { .size = glm::vec2(1.0F, 1.6F) });
        slot("arm", *arm, "arm.png", { .size = glm::vec2(1.2F, 0.8F) });
        slot("hand", *arm, "hand.png", { .translation = glm::vec2(0.4F, 0.1F), .size = glm::vec2(0.4F, 0.4F) });
        v3d::type::camera::Profile view("view");
        view.eye(glm::vec3(0.0F, 0.0F, 6.0F));
        view.lookat(glm::vec3(0.0F));
        view.fov(30.0F);
        view.clipping(glm::vec2(0.1F, 100.0F));
        camera = item::create_camera(view, item::Camera::Projection::Perspective);
        scene.add(camera);
        output.settings.size = glm::uvec2(96U, 96U);
        output.settings.samples = 2;
        output.materials = (project / "materials.mtlx").generic_string();
        scene.renderSettings(output.settings);
    }

    /**
     * Finds the images as an export does.
     **/
    v3d::editor::scene::figure::Surfaces::Locate images() {
        return [this](const std::string& path) { return pictures.of(path); };
    }

    /**
     * What the scene's camera sees at a frame.
     **/
    v3d::type::camera::Profile seen(int frame) const {
        return render::shotFrom(scene.evaluate(static_cast<float>(frame)), camera, v3d::type::camera::Profile("view"));
    }

    void blend(const std::string& name, flat::Blend mode) {
        flat::Setup setup = figure->setup();
        const auto found = std::ranges::find(setup.slots, name, &flat::Slot::name);
        BOOST_REQUIRE(found != setup.slots.end());
        found->blend = mode;
        BOOST_REQUIRE(scene.setup(figure->id(), setup).has_value());
    }

    /**
     * Put a clip before every slot but the first, which shows what is inside a square around its
     * joint.
     **/
    void clip(const flat::Joint& on, float side) {
        v3d::brep::build::Polygons square;
        square.points = { { -side, -side, 0.0F }, { side, -side, 0.0F }, { side, side, 0.0F }, { -side, side, 0.0F } };
        square.counts = { 4U };
        square.indices = { 0U, 1U, 2U, 3U };
        const auto built = v3d::brep::build::mesh(square, { .winding = v3d::brep::build::Winding::Clockwise, .weld = false });
        BOOST_REQUIRE(built.has_value());
        const std::int64_t first = scene.nextDocumentId();
        scene.nextDocumentId(first + 2);
        flat::Setup setup = figure->setup();
        setup.slots.insert(setup.slots.begin() + 1, flat::Slot{ .id = first, .name = "mask", .joint = on.documentId(), .shows = "mask" });
        setup.attachments.push_back({ .id = first + 1, .name = "mask", .slot = first, .shape = flat::outline::Clipping{ .geometry = built->mesh } });
        setup.skins.front().attachments.push_back(first + 1);
        const auto given = scene.setup(figure->id(), setup);
        BOOST_REQUIRE_MESSAGE(given.has_value(), (given.has_value() ? std::string() : given.error().reason));
    }

    /**
     * moya's scene of the figure as the interactive render makes it.
     **/
    std::string translated() {
        moya::Scene made(moya::kinds());
        render::SceneTranslator translator(&made, false, images());
        translator.update(scene, scene.evaluate(), seen(1), output);
        made.apply();
        BOOST_CHECK(translator.faults().empty());
        return moya::describe(made);
    }

    /**
     * moya's scene of the figure as its RIB client makes it of the export.
     **/
    std::string exported() {
        moya::Scene made(moya::kinds());
        v3d::moya::ri::SceneClient client(made, boost::make_shared<v3d::log::Logger>());
        client.frame([&made]() { made.apply(); });
        Rendered rendered(images());
        const auto shot = render::shoot(&client, scene, scene.evaluate(), seen(1), output, &rendered);
        BOOST_REQUIRE_MESSAGE(shot.has_value(), (shot.has_value() ? std::string() : shot.error().describe()));
        return moya::describe(made);
    }

    /**
     * The picture an interactive render of a frame ends on.
     **/
    boost::shared_ptr<v3d::image::Image> interactive(int frame) {
        scene.frame(frame);
        render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>(), images());
        delegate.render(scene, seen(frame), output.settings);
        constexpr std::chrono::milliseconds pause{ 10 };
        constexpr int tries = 6000;
        for (int attempt = 0; attempt < tries && delegate.status().state == render::Delegate::State::Rendering; attempt++) {
            std::this_thread::sleep_for(pause);
        }
        BOOST_REQUIRE(delegate.status().state == render::Delegate::State::Finished);
        return delegate.picture(render::Delegate::Channel::Beauty);
    }

    boost::shared_ptr<flat::Joint> arm;
    boost::shared_ptr<item::Camera> camera;
    Pictures pictures;
    render::RIBExportVisitor::Output output;
};

/**
 * The blocks of an export: a bracket for each, with its identifier, an at sign and the name of the
 * space it takes, and a P for its polygons.
 **/
class Blocks final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted attributeBegin() override {
        found_ += "(";
        return {};
    }
    v3d::rib::Accepted attributeEnd() override {
        found_ += ")";
        return {};
    }
    v3d::rib::Accepted attribute(const std::string& name, const v3d::rib::ParameterList& parameters) override {
        found_ += name == "identifier" ? parameters.string("name") : std::string();
        return {};
    }
    v3d::rib::Accepted coordSysTransform(const std::string& space) override {
        found_ += "@" + space;
        return {};
    }
    v3d::rib::Accepted pointsPolygons(const v3d::rib::requests::PointsPolygons& request, const v3d::rib::ParameterList& parameters) override {
        (void)request;
        (void)parameters;
        found_ += " P";
        return {};
    }

    const std::string& found() const {
        return found_;
    }

 private:
    std::string found_;
};

boost::shared_ptr<v3d::image::Image> read(const boost::filesystem::path& file) {
    const v3d::image::Decoded image = v3d::image::Factory().read(file.string());
    BOOST_REQUIRE_MESSAGE(image.has_value(), file.string());
    return *image;
}

std::string text(const boost::filesystem::path& file) {
    std::ifstream stream(file.string(), std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
}

bool same(v3d::image::Image& one, v3d::image::Image& other) {
    const std::size_t bytes = static_cast<std::size_t>(one.width()) * one.height() * (one.bpp() / 8U);
    return one.width() == other.width() && one.height() == other.height() && one.bpp() == other.bpp() && std::memcmp(one.data(), other.data(), bytes) == 0;
}

/**
 * How many pixels of a picture are mostly blue, as the hand is.
 **/
std::size_t blue(const v3d::image::Image& picture) {
    const std::size_t channels = picture.bpp() / 8U;
    std::size_t count = 0;
    for (std::size_t at = 0; at < static_cast<std::size_t>(picture.width()) * picture.height() * channels; at += channels) {
        const unsigned char* const pixel = picture.data() + at;
        count += pixel[2] > 60 && pixel[2] > 2 * pixel[0] && pixel[2] > 2 * pixel[1] ? 1U : 0U;
    }
    return count;
}

/**
 * How often a text has another in it.
 **/
std::size_t occurrences(const std::string& whole, const std::string& part) {
    std::size_t count = 0;
    for (std::size_t at = whole.find(part); at != std::string::npos; at = whole.find(part, at + part.size())) {
        count++;
    }
    return count;
}

BOOST_AUTO_TEST_SUITE(figure_export_test)

/**
 * moya makes one scene of the RIB export and of the interactive render. The scene has two figures,
 * one of them lit, in a group that is moved and turned. It has parts of every blend mode, a clip, a
 * joint that renders do not show, and a mesh on a joint that is named as a part is.
 **/
BOOST_AUTO_TEST_CASE(a_figure_describes_as_the_translator_makes_it) {
    Puppet puppet("export_describes");
    puppet.blend("arm", flat::Blend::Screen);
    puppet.blend("hand", flat::Blend::Multiply);
    puppet.image("glow.png", half(GREEN));
    puppet.slot("glow", *puppet.arm, "glow.png", { .size = glm::vec2(0.5F) });
    puppet.blend("glow", flat::Blend::Additive);
    puppet.clip(*puppet.arm, 0.55F);
    const boost::shared_ptr<flat::Joint> hidden = puppet.joint("hidden", puppet.root);
    hidden->shown({ .renders = false });
    puppet.slot("unseen", *hidden, "body.png", { .size = glm::vec2(1.0F) });
    const boost::shared_ptr<item::Mesh> hat = boost::make_shared<item::Mesh>(v3d::brep::cube());
    hat->name("Figure hand");
    puppet.scene.add(hat);
    BOOST_REQUIRE(puppet.scene.parent(hat->id(), puppet.arm->id()));
    const boost::shared_ptr<item::Group> stage = boost::make_shared<item::Group>();
    stage->translation(glm::vec3(0.3F, -0.2F, 0.7F));
    stage->rotation(glm::quat(glm::radians(glm::vec3(10.0F, 25.0F, 5.0F))));
    puppet.scene.add(stage);
    BOOST_REQUIRE(puppet.scene.parent(puppet.figure->id(), stage->id()));

    // the slots of the fixture go to the figure it holds, so the second takes its place
    puppet.figure = boost::make_shared<flat::Figure>();
    puppet.figure->name("Other");
    puppet.scene.add(puppet.figure);
    BOOST_REQUIRE(puppet.scene.parent(puppet.figure->id(), stage->id()));
    puppet.slot("body", *puppet.joint("lone", puppet.figure), "body.png", { .size = glm::vec2(0.5F) });
    puppet.figure->lit(true);

    const std::string direct = puppet.translated();
    BOOST_TEST(direct == puppet.exported());
    BOOST_CHECK(direct.contains("instance \"Figure glow\""));
    BOOST_CHECK(direct.contains("instance \"Figure hand 2\""));
    BOOST_CHECK(direct.contains("instance \"Other body\""));
    BOOST_CHECK(!direct.contains("Figure unseen"));
}

/**
 * A figure's block holds a block for each part, in the draw order, and then those of its joints. A
 * part leaves the transformations around it for the world.
 **/
BOOST_AUTO_TEST_CASE(a_part_is_a_block_in_the_figures_block) {
    Puppet puppet("export_blocks");
    const boost::shared_ptr<item::Mesh> hat = boost::make_shared<item::Mesh>(v3d::brep::cube());
    hat->name("Hat");
    puppet.scene.add(hat);
    BOOST_REQUIRE(puppet.scene.parent(hat->id(), puppet.arm->id()));
    Blocks blocks;
    BOOST_REQUIRE(render::shoot(&blocks, puppet.scene, puppet.scene.evaluate(), puppet.seen(1), puppet.output).has_value());
    BOOST_CHECK_MESSAGE(blocks.found().ends_with(
        "(Figure(Figure body@world P)(Figure arm@world P)(Figure hand@world P)(root(arm(Hat P))))"), blocks.found());
}

/**
 * A headless run renders each frame of a keyed figure, and moya.exe's picture of a frame is the one
 * the interactive render of it ends on.
 **/
BOOST_AUTO_TEST_CASE(a_batch_renders_each_frame_of_a_figure) {
    Puppet puppet("export_batch");
    puppet.scene.timeline({ .start = 1, .end = 3, .frame = 1 });
    BOOST_REQUIRE(puppet.scene.curve(puppet.arm->id(), "rotation",
        v3d::animation::Curve({ { .frame = 1.0F, .value = 0.0F }, { .frame = 3.0F, .value = 80.0F } })));
    std::vector<boost::shared_ptr<v3d::image::Image>> wanted;
    for (int frame = 1; frame <= 3; frame++) {
        wanted.push_back(puppet.interactive(frame));
    }
    v3d::editor::store::Project project(boost::make_shared<v3d::log::Logger>(), puppet.project);
    // the scene is the fixture's, which outlives the project
    BOOST_REQUIRE(project.save(boost::shared_ptr<v3d::editor::scene::Scene>(boost::shared_ptr<void>(), &puppet.scene)).has_value());

    const v3d::editor::headless::Scratch scratch("export_batch");
    const v3d::editor::headless::Ran ran = v3d::editor::headless::headlessHere(scratch.script("render.batch();\n"), puppet.project);
    BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
    const std::string camera = "camera" + std::to_string(puppet.camera->documentId());
    std::vector<boost::shared_ptr<v3d::image::Image>> found;
    for (std::size_t frame = 0; frame < wanted.size(); frame++) {
        BOOST_TEST_CONTEXT("frame " << frame + 1) {
            found.push_back(read(puppet.project / "renders" / camera / (camera + ".000" + std::to_string(frame + 1) + ".png")));
            BOOST_CHECK(same(*found.back(), *wanted[frame]));
            BOOST_CHECK_GT(blue(*found.back()), 20U);
        }
    }
    BOOST_CHECK(!same(*found[0], *found[1]));
    BOOST_CHECK(!same(*found[1], *found[2]));
}

/**
 * A clip that moves away takes the parts it leaves nothing of out of the later frames. The
 * document of the batch still has their materials, and each frame's file names its own.
 **/
BOOST_AUTO_TEST_CASE(a_batchs_materials_are_those_of_every_frame) {
    Puppet puppet("export_clipped");
    puppet.output.settings.samples = 1;
    const boost::shared_ptr<flat::Joint> window = puppet.joint("window", puppet.root);
    puppet.clip(*window, 2.0F);
    puppet.scene.timeline({ .start = 1, .end = 2, .frame = 1 });
    BOOST_REQUIRE(puppet.scene.curve(window->id(), "translation.x",
        v3d::animation::Curve({ { .frame = 1.0F, .value = 0.0F }, { .frame = 2.0F, .value = 50.0F } })));

    render::Batch batch(boost::make_shared<v3d::log::Logger>(), boost::filesystem::path(V3D_MOYA));
    batch.processes(1);
    const auto jobs = batch.start(&puppet.scene, v3d::type::camera::Profile("view"), puppet.output.settings, puppet.project / "renders",
        [&puppet](const std::string& path) { return (puppet.project / path).generic_string(); });
    BOOST_REQUIRE_MESSAGE(jobs.has_value(), (jobs.has_value() ? std::string() : jobs.error().describe()));
    BOOST_REQUIRE_EQUAL(jobs->size(), 2U);
    BOOST_CHECK_EQUAL(batch.wait().failed, 0U);
    BOOST_CHECK_EQUAL(occurrences(text(puppet.project / "renders" / render::Batch::MATERIALS), "<surfacematerial "), 3U);
    BOOST_CHECK_EQUAL(occurrences(text((*jobs)[0].rib), "Bxdf "), 3U);
    BOOST_CHECK_EQUAL(occurrences(text((*jobs)[1].rib), "Bxdf "), 1U);
    BOOST_CHECK_GT(blue(*read((*jobs)[0].picture)), 20U);
    BOOST_CHECK_EQUAL(blue(*read((*jobs)[1].picture)), 0U);
}

/**
 * Each image is read once, and one that cannot be is a fault that names its file, once.
 **/
BOOST_AUTO_TEST_CASE(an_image_that_cannot_be_read_is_told_once) {
    Puppet puppet("export_lost");
    const Paint::Picture body = puppet.pictures.of("body.png").value_or(Paint::Picture());
    BOOST_CHECK_EQUAL(body.file, (puppet.project / "body.png").generic_string());
    BOOST_CHECK(!body.premultiplied);
    BOOST_CHECK(puppet.pictures.faults().empty());
    BOOST_CHECK(!puppet.pictures.of("lost.png").has_value());
    BOOST_CHECK(!puppet.pictures.of("lost.png").has_value());
    BOOST_REQUIRE_EQUAL(puppet.pictures.faults().size(), 1U);
    BOOST_CHECK(puppet.pictures.faults().front().contains("lost.png"));
    // without a function each path is as it is
    BOOST_CHECK(Pictures().of((puppet.project / "body.png").generic_string()).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
